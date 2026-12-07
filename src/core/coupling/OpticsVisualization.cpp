#include "coupling/OpticsVisualization.h"

#include "coupling/ComputingFullWave.h"
#include "optics/SpectralColour.h"
#include "visualization/DatasetJson.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>

namespace resonant::coupling {

using nlohmann::json;
namespace vis = resonant::visualization;
namespace op = resonant::optics;

namespace {

constexpr double kPiOptics = 3.14159265358979323846;
const std::string kSolver = "optics.trace (geometric optics, Monte Carlo ray tracing)";

using Segments = std::vector<std::array<Vec3, 2>>;

// What a view draws: one scene and its trace, chosen from the run.
struct Traced {
    const op::OpticalScene* scene = nullptr;  // when the run has the scene document
    const op::CompiledScene* compiled = nullptr;
    const op::TraceResult* trace = nullptr;
    const op::ColorImage* colour = nullptr;  // a chromatic study's spectral picture
    std::optional<op::CompiledScene> own;    // compiled here
    std::string label;                       // "the design's final trace", ...
    // The distribution the shown design was made for, and the target it is on (REQ-CHAT-20261206-009).
    const op::TargetDistribution* intended = nullptr;
    std::string intendedOn;
    json shows = json::object();             // the same as ids: {"case": final | initial | forward | spatial, "condition", "variant"}
};

std::string number(double v, int digits = 4)
{
    char b[48];
    std::snprintf(b, sizeof b, "%.*g", digits, v);
    return b;
}

json quantity(const std::string& name, double value, const std::string& unit)
{
    return {{"name", name}, {"value", value}, {"unit", unit}};
}

vis::Metadata metadataFor(const std::string& result, vis::QuantityInfo q, const std::string& resolution, std::vector<std::string> assumptions = {})
{
    vis::Metadata m;
    m.sourceSolver = kSolver;
    m.sourceResult = result;
    m.quantity = std::move(q);
    m.resolution = resolution;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.time.kind = vis::TimeKind::Static;
    m.declareUnknown("uncertainty", "Monte Carlo noise: each cell's relative error is in the result's maps (relativeError)");
    m.assumptions = std::move(assumptions);
    return m;
}

vis::Layer layerOf(const std::string& id, const std::string& name, vis::Technique t, double opacity = 1.0, const std::string& map = "viridis")
{
    vis::Layer l;
    l.id = id;
    l.name = name;
    l.technique = t;
    l.dataset = id;
    l.opacity = opacity;
    l.scale.colorMap = map;
    return l;
}

// Lines (outlines, arrows) as a dataset the geometry technique draws.
std::shared_ptr<const vis::FieldDataset> outlineDataset(const std::string& id, const std::string& name, const Segments& segments,
                                                        const std::string& result)
{
    auto points = std::make_shared<std::vector<Vec3>>();
    for (const auto& s : segments) {
        points->push_back(s[0]);
        points->push_back(s[1]);
    }
    if (points->empty())
        points->push_back(Vec3::Zero());
    auto d = std::make_shared<vis::FieldDataset>();
    d->id = id;
    d->name = name;
    d->metadata = metadataFor(result, {"geometry", name, "1"}, std::to_string(segments.size()) + " segments");
    d->metadata.interpolation = vis::Interpolation::None;
    vis::Geometry g = vis::Geometry::ofPoints(points);
    vis::Feature f;
    f.kind = vis::FeatureKind::Outline;
    f.id = id;
    f.label = name;
    f.segments = segments;
    g.features.push_back(std::move(f));
    d->geometry = std::make_shared<const vis::Geometry>(std::move(g));
    d->layout = vis::ComponentLayout::scalar();
    vis::FieldFrame frame;
    frame.components.push_back(vis::ValueView::own(std::vector<double>(points->size(), 0.0)));
    d->frames.push_back(std::move(frame));
    return d;
}

// A scalar at the points of a structured grid.
std::shared_ptr<const vis::FieldDataset> gridDataset(const std::string& id, const std::string& name, vis::Metadata metadata,
                                                     const vis::StructuredGrid& grid, std::vector<double> values)
{
    auto d = std::make_shared<vis::FieldDataset>();
    d->id = id;
    d->name = name;
    d->metadata = std::move(metadata);
    d->metadata.spacing = grid.maxSpacing();
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    d->association = vis::Association::Point;
    d->layout = vis::ComponentLayout::scalar();
    vis::FieldFrame frame;
    frame.components.push_back(vis::ValueView::own(std::move(values)));
    d->frames.push_back(std::move(frame));
    return d;
}

// A scalar on the cells of a mesh (lines or quads), or at its points.
std::shared_ptr<const vis::FieldDataset> meshDataset(const std::string& id, const std::string& name, vis::Metadata metadata, vis::CellMesh mesh,
                                                     std::vector<double> values, vis::Association association)
{
    auto d = std::make_shared<vis::FieldDataset>();
    d->id = id;
    d->name = name;
    d->metadata = std::move(metadata);
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(mesh)));
    d->association = association;
    d->layout = vis::ComponentLayout::scalar();
    vis::FieldFrame frame;
    frame.components.push_back(vis::ValueView::own(std::move(values)));
    d->frames.push_back(std::move(frame));
    return d;
}

void rectangle(Segments& s, const Vec3& c, const Vec3& u, const Vec3& v)  // half-axes
{
    const Vec3 p[4] = {c - u - v, c + u - v, c + u + v, c - u + v};
    for (int i = 0; i < 4; ++i)
        s.push_back({p[i], p[(i + 1) % 4]});
}

void circle(Segments& s, const Vec3& c, double r, const Vec3& normal, int pieces = 32)
{
    const Vec3 n = normal.normalized();
    const Vec3 a = (std::abs(n.x()) < 0.9 ? Vec3::UnitX() : Vec3::UnitY()).cross(n).normalized();
    const Vec3 b = n.cross(a);
    for (int i = 0; i < pieces; ++i) {
        const double t0 = 2 * kPiOptics * i / pieces, t1 = 2 * kPiOptics * (i + 1) / pieces;
        s.push_back({c + r * (std::cos(t0) * a + std::sin(t0) * b), c + r * (std::cos(t1) * a + std::sin(t1) * b)});
    }
}

void arrow(Segments& s, const Vec3& from, const Vec3& direction, double length)
{
    const Vec3 d = direction.normalized();
    const Vec3 tip = from + length * d;
    s.push_back({from, tip});
    const Vec3 side = (std::abs(d.x()) < 0.9 ? Vec3::UnitX() : Vec3::UnitY()).cross(d).normalized();
    const Vec3 side2 = d.cross(side);
    for (const Vec3& w : {side, Vec3(-side), side2, Vec3(-side2)})
        s.push_back({tip, tip - 0.15 * length * d + 0.06 * length * w});
}

// A surface's outline and a few lines across it (a mesh: its triangles' edges, at most about 3000).
void surfaceLines(Segments& s, const op::OpticalSurface& surface)
{
    if (surface.shape() == op::SurfaceShape::Mesh) {
        const TriangleMesh m = surface.tessellate(0);
        const std::size_t n = m.triangleCount(), stride = std::max<std::size_t>(1, n / 1000);
        for (std::size_t t = 0; t < n; t += stride)
            for (int e = 0; e < 3; ++e) {
                const auto& a = m.positions[m.indices[3 * t + e]];
                const auto& b = m.positions[m.indices[3 * t + (e + 1) % 3]];
                s.push_back({a.cast<double>(), b.cast<double>()});
            }
        return;
    }
    const int n = 9;
    const TriangleMesh m = surface.tessellate(n);
    if (m.positions.size() < std::size_t(n) * n)
        return;
    auto p = [&](int i, int j) -> Vec3 { return m.positions[std::size_t(j) * n + i].cast<double>(); };
    for (int j = 0; j < n; j += 2)
        for (int i = 0; i + 1 < n; ++i)
            s.push_back({p(i, j), p(i + 1, j)});
    for (int i = 0; i < n; i += 2)
        for (int j = 0; j + 1 < n; ++j)
            s.push_back({p(i, j), p(i, j + 1)});
}

void extendBy(Aabb& box, const Segments& s)
{
    for (const auto& seg : s) {
        box.extend(seg[0]);
        box.extend(seg[1]);
    }
}

int intOption(const json& o, const char* key, int fallback)
{
    return o.contains(key) && o[key].is_number() ? int(o[key].get<double>()) : fallback;
}

double numberOption(const json& o, const char* key, double fallback)
{
    return o.contains(key) && o[key].is_number() ? o[key].get<double>() : fallback;
}

Status traced(const OpticsRunObjects& run, const json& options, const MaterialLibrary* materials, Traced& t)
{
    using R = Status;
    const std::string which = options.value("case", std::string("final"));
    if (which != "final" && which != "initial")
        return R::failure("case: \"final\" or \"initial\"");
    auto ofDesign = [&](const op::DesignResult& d, const std::string& what) {
        t.scene = which == "initial" ? &d.initialScene : &d.finalScene;
        t.trace = which == "initial" ? &d.initialTrace : &d.finalTrace;
        t.label = what + (which == "initial" ? ": the trace before the design (the element as given)" : ": the trace of the designed element");
        t.shows = {{"case", which}};
        t.intended = &d.target;
        t.intendedOn = d.spec.target.id;
    };
    if (run.chromatic) {
        const auto& cases = run.chromatic->cases;
        const std::string variant = options.value("variant", std::string("base"));
        const op::ChromaticStudyCase* chosen = nullptr;
        for (const auto& c : cases)
            if (c.id == variant)
                chosen = &c;
        if (!chosen)
            return R::failure("variant: none named '" + variant + "' in the chromatic study");
        ofDesign(chosen->design, "chromatic study, case '" + chosen->id + "'");
        t.shows["variant"] = chosen->id;
        if (which == "final" && chosen->chromatic.combined.width > 0)
            t.colour = &chosen->chromatic.combined;
    } else if (run.design) {
        ofDesign(*run.design, "caustic design");
    } else if (run.multiCondition) {
        const auto& conditions = run.multiCondition->conditions;
        if (conditions.empty())
            return R::failure("the multi-condition design has no condition");
        std::size_t k = 0;
        if (options.contains("condition")) {
            const json& c = options["condition"];
            bool found = false;
            for (std::size_t i = 0; i < conditions.size(); ++i)
                if ((c.is_string() && conditions[i].id == c.get<std::string>()) || (c.is_number() && double(i) == c.get<double>())) {
                    k = i;
                    found = true;
                }
            if (!found)
                return R::failure("condition: none named " + c.dump() + " in the design");
        }
        if (which == "initial")
            return R::failure("case: a multi-condition design is shown under its conditions, with the designed element");
        t.scene = &conditions[k].scene;
        t.trace = &conditions[k].trace;
        t.label = "multi-condition design under the condition '" + conditions[k].id + "'";
        t.shows = {{"case", "final"}, {"condition", conditions[k].id}};
        if (k < run.multiCondition->spec.designs.size()) {
            t.intended = &conditions[k].target;
            t.intendedOn = run.multiCondition->spec.designs[k].target.id;
        }
    } else if (run.spatial) {
        if (which == "initial")
            return R::failure("case: a spatial design is shown with the designed element");
        t.scene = &run.spatial->scene;
        t.trace = &run.spatial->trace;
        t.label = "spatial design: the trace in three dimensions";
        t.shows = {{"case", "spatial"}};
    } else if (run.scene && run.trace) {
        t.compiled = &*run.scene;
        t.trace = &*run.trace;
        t.label = "forward simulation";
        t.shows = {{"case", "forward"}};
    } else {
        return R::failure("the run '" + run.operation + "' holds no trace to show: an analysis, sweep or comparison is shown through the run it reads");
    }
    if (!t.compiled) {
        auto c = op::compile(*t.scene, materials);
        if (!c)
            return R::failure("the run's scene: " + c.message());
        t.own = c.take();
        t.compiled = &*t.own;
    }
    return Status::success();
}

// The layout: elements, targets, sources, volumes and probes.
struct Layout {
    Segments elements, targets, sources, volumes;
    Aabb box;
};

Layout layoutOf(const op::CompiledScene& scene)
{
    Layout l;
    for (const auto& b : scene.boundaries)
        surfaceLines(l.elements, b.surface);
    for (const auto& t : scene.targets) {
        if (t.surface.shape() == op::SurfaceShape::Mesh)
            surfaceLines(l.targets, t.surface);
        else {
            const Mat3& a = t.surface.axes();
            rectangle(l.targets, t.surface.center(), 0.5 * t.surface.width() * a.col(0), 0.5 * t.surface.height() * a.col(1));
        }
    }
    extendBy(l.box, l.elements);
    extendBy(l.box, l.targets);
    const double size = l.box.isValid() ? l.box.size().norm() : 0.5;
    for (const auto& s : scene.sources) {
        const Vec3 d = s.direction.normalized();
        if (s.kind == op::SourceKind::Directional || s.kind == op::SourceKind::Sun || s.kind == op::SourceKind::Laser) {
            const Vec3 up = (s.up - s.up.dot(d) * d).normalized();
            const Vec3 side = up.cross(d);
            if (s.apertureShape == "disc" || s.kind == op::SourceKind::Laser)
                circle(l.sources, s.position, s.kind == op::SourceKind::Laser && s.apertureWidth <= 0 ? 2 * s.waist : 0.5 * s.apertureWidth, d);
            else
                rectangle(l.sources, s.position, 0.5 * s.apertureWidth * side, 0.5 * s.apertureHeight * up);
        } else {
            circle(l.sources, s.position, 0.01 * size, d, 16);
        }
        arrow(l.sources, s.position, d, 0.2 * size);
    }
    for (const auto& v : scene.volumes) {
        const Vec3 lo = v.lower(), hi = v.upper();
        const Vec3 c[8] = {{lo.x(), lo.y(), lo.z()}, {hi.x(), lo.y(), lo.z()}, {hi.x(), hi.y(), lo.z()}, {lo.x(), hi.y(), lo.z()},
                           {lo.x(), lo.y(), hi.z()}, {hi.x(), lo.y(), hi.z()}, {hi.x(), hi.y(), hi.z()}, {lo.x(), hi.y(), hi.z()}};
        for (int i = 0; i < 4; ++i) {
            l.volumes.push_back({c[i], c[(i + 1) % 4]});
            l.volumes.push_back({c[4 + i], c[4 + (i + 1) % 4]});
            l.volumes.push_back({c[i], c[4 + i]});
        }
    }
    for (const auto& p : scene.probes)
        for (const Vec3& n : {Vec3(Vec3::UnitX()), Vec3(Vec3::UnitY()), Vec3(Vec3::UnitZ())})
            circle(l.volumes, p.position, std::max(p.radius, 1e-4), n, 16);
    extendBy(l.box, l.sources);
    extendBy(l.box, l.volumes);
    return l;
}

// A target's irradiance (W/m^2) on its own plane, at its cells' centres; null for a mesh target.
std::shared_ptr<const vis::FieldDataset> irradiancePlane(const std::string& id, const op::OpticalTarget& t, const op::IrradianceMap& m,
                                                         const std::string& result)
{
    if (m.layout != "grid" || m.nx < 2 || m.ny < 2 || t.surface.shape() == op::SurfaceShape::Mesh)
        return nullptr;
    const Mat3& a = t.surface.axes();
    const double dx = m.width / m.nx, dy = m.height / m.ny;
    vis::StructuredGrid g;
    g.origin = t.surface.toWorld(Vec3(-0.5 * m.width + 0.5 * dx, -0.5 * m.height + 0.5 * dy, 0.0));
    g.axisU = (m.width - dx) * a.col(0);
    g.axisV = (m.height - dy) * a.col(1);
    g.nu = m.nx;
    g.nv = m.ny;
    return gridDataset(id, "irradiance on '" + t.id + "'",
                       metadataFor(result, {"irradiance", "irradiance", "W/m^2"}, std::to_string(m.nx) + " x " + std::to_string(m.ny) + " target cells",
                                   {"the power of the rays that reached each cell over its area, at the cell's centre"}),
                       g, m.irradiance());
}

// The same map in the target's own frame, x and y in mm, for a heat map with axes.
std::shared_ptr<const vis::FieldDataset> heatmapOf(const std::string& id, const op::OpticalTarget& t, const op::IrradianceMap& m, const std::string& result)
{
    if (m.layout != "grid" || m.nx < 2 || m.ny < 2)
        return nullptr;
    const double dx = m.width / m.nx, dy = m.height / m.ny;
    vis::StructuredGrid g;
    g.origin = Vec3(1e3 * (-0.5 * m.width + 0.5 * dx), 1e3 * (-0.5 * m.height + 0.5 * dy), 0.0);
    g.axisU = Vec3(1e3 * (m.width - dx), 0, 0);
    g.axisV = Vec3(0, 1e3 * (m.height - dy), 0);
    g.nu = m.nx;
    g.nv = m.ny;
    vis::Metadata md = metadataFor(result, {"irradiance", "irradiance", "W/m^2"}, std::to_string(m.nx) + " x " + std::to_string(m.ny) + " target cells");
    md.frame = "target '" + t.id + "': x is x on the target (mm), y y on the target (mm)";
    md.interpolation = vis::Interpolation::Nearest;  // a cell-centred map: each cell's value over the whole cell
    return gridDataset(id, "irradiance on '" + t.id + "'", md, g, m.irradiance());
}

// The distribution a design was made for, on its target's grid: relative irradiance (peak 1), in the frame and cells
// of the irradiance heat map, so that the two are shown side by side (REQ-CHAT-20261206-009).
// The oblique view of a scene from the side the light reaches its target (REQ-CHAT-20261206-009): 60 degrees off the
// target's normal, turned 30 degrees aside so that the element, the light and the target are all in sight, on the
// side of the target's up that keeps that up towards the top of the picture (the viewport keeps world Z up). A
// picture formed on the target then reads as designed, neither mirrored nor upside down. The unit vector from the
// scene towards the eye.
Vec3 litSideOblique(const Vec3& normal, const Vec3& up)
{
    const Vec3 n = normal.normalized();
    const Vec3 u = (up - up.dot(n) * n).normalized();
    const Vec3 side = n.cross(u);
    const double theta = 60.0 * kPiOptics / 180.0, phi = 30.0 * kPiOptics / 180.0;
    Vec3 best = (std::cos(theta) * n + std::sin(theta) * (std::cos(phi) * u + std::sin(phi) * side)).normalized();
    double bestUp = -2.0;
    for (double s : {1.0, -1.0}) {
        const Vec3 e = (std::cos(theta) * n + std::sin(theta) * (s * std::cos(phi) * u + std::sin(phi) * side)).normalized();
        Vec3 pictureUp = Vec3::UnitZ() - Vec3::UnitZ().dot(e) * e;  // world Z on the picture plane
        if (pictureUp.squaredNorm() < 1e-12)
            continue;
        if (const double along = u.dot(pictureUp.normalized()); along > bestUp + 1e-12) {
            bestUp = along;
            best = e;
        }
    }
    return best;
}

std::shared_ptr<const vis::FieldDataset> intendedHeatmapOf(const std::string& id, const op::OpticalTarget& t, const op::TargetDistribution& d,
                                                           const std::string& result)
{
    if (d.nx < 2 || d.ny < 2 || d.values.size() != std::size_t(d.nx) * std::size_t(d.ny) || !(d.width > 0) || !(d.height > 0))
        return nullptr;
    const double dx = d.width / d.nx, dy = d.height / d.ny;
    vis::StructuredGrid g;
    g.origin = Vec3(1e3 * (-0.5 * d.width + 0.5 * dx), 1e3 * (-0.5 * d.height + 0.5 * dy), 0.0);
    g.axisU = Vec3(1e3 * (d.width - dx), 0, 0);
    g.axisV = Vec3(0, 1e3 * (d.height - dy), 0);
    g.nu = d.nx;
    g.nv = d.ny;
    vis::Metadata md = metadataFor(result, {"relative irradiance", "intended relative irradiance", "1"},
                                   std::to_string(d.nx) + " x " + std::to_string(d.ny) + " target cells",
                                   {"the target distribution the design was made for (peak 1): what was asked, not a result"});
    md.frame = "target '" + t.id + "': x is x on the target (mm), y y on the target (mm)";
    md.interpolation = vis::Interpolation::Nearest;
    return gridDataset(id, "the intended distribution on '" + t.id + "'", md, g, d.values);
}

const op::OpticalTarget* targetNamed(const op::CompiledScene& s, const std::string& id)
{
    for (const auto& t : s.targets)
        if (id.empty() || t.id == id)
            return &t;
    return nullptr;
}

// The presentation picture: linear colour, exposed with a soft shoulder, a little bloom, sRGB.
OpticsPicture presentationPicture(const op::IrradianceMap& map, const op::CompiledScene& scene, const op::ColorImage* colour, double exposure,
                                  double bloom, json& notes)
{
    OpticsPicture out;
    int w = 0, h = 0;
    std::vector<double> rgb;  // linear, row 0 at the bottom
    auto fromImage = [&](const op::ColorImage& img) {
        w = img.width;
        h = img.height;
        rgb.assign(img.rgb.begin(), img.rgb.end());
    };
    if (colour && colour->width > 0) {
        fromImage(*colour);
        notes.push_back("the chromatic study's spectral picture: each wavelength's light in its own colour, as seen");
    } else if (!map.bands.empty() && !scene.sources.empty()) {
        fromImage(op::colourPicture(map, op::spectrumXyz(scene.sources.front().spectrum)));
        notes.push_back("the light recorded in wavelength bands, each in its colour, white-balanced to the source");
    } else {
        w = map.nx;
        h = map.ny;
        op::Rgb c{1, 1, 1};
        if (!scene.sources.empty()) {
            c = op::intoGamut(op::linearSrgb(op::spectrumXyz(scene.sources.front().spectrum)));
            const double top = std::max({c[0], c[1], c[2], 1e-12});
            for (double& x : c)
                x /= top;
        }
        const std::vector<double> e = map.irradiance();
        rgb.resize(std::size_t(w) * h * 3);
        for (std::size_t i = 0; i < e.size(); ++i)
            for (int k = 0; k < 3; ++k)
                rgb[3 * i + k] = std::max(e[i], 0.0) * c[k];
        notes.push_back("the irradiance in the colour of the source's spectrum (" + std::string(scene.sources.empty() ? "white" : "its sRGB colour") + ")");
    }
    if (w < 1 || h < 1 || rgb.size() != std::size_t(w) * h * 3)
        return out;
    // Exposure against a robust peak (the 99.7th percentile of the brightest channel), so a few hot cells do not darken the rest.
    std::vector<double> peaks;
    for (std::size_t i = 0; i < std::size_t(w) * h; ++i) {
        const double v = std::max({rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2]});
        if (v > 0)
            peaks.push_back(v);
    }
    double peak = 1.0;
    if (!peaks.empty()) {
        const std::size_t k = std::min(peaks.size() - 1, std::size_t(0.997 * double(peaks.size())));
        std::nth_element(peaks.begin(), peaks.begin() + std::ptrdiff_t(k), peaks.end());
        peak = std::max(peaks[k], 1e-300);
    }
    for (double& v : rgb)
        v /= peak;
    if (bloom > 0) {
        // A separable Gaussian of the light above half the peak, added back: the glow of a bright caustic.
        const double sigma = std::max(1.0, 0.015 * std::max(w, h));
        const int r = int(std::ceil(3 * sigma));
        std::vector<double> kernel(std::size_t(2 * r + 1));
        double sum = 0;
        for (int i = -r; i <= r; ++i)
            sum += kernel[std::size_t(i + r)] = std::exp(-0.5 * i * i / (sigma * sigma));
        for (double& k : kernel)
            k /= sum;
        std::vector<double> bright(rgb.size()), tmp(rgb.size(), 0.0), glow(rgb.size(), 0.0);
        for (std::size_t i = 0; i < rgb.size(); ++i)
            bright[i] = std::max(rgb[i] - 0.5, 0.0);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                for (int k = -r; k <= r; ++k) {
                    const int xx = std::clamp(x + k, 0, w - 1);
                    for (int c = 0; c < 3; ++c)
                        tmp[(std::size_t(y) * w + x) * 3 + c] += kernel[std::size_t(k + r)] * bright[(std::size_t(y) * w + xx) * 3 + c];
                }
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                for (int k = -r; k <= r; ++k) {
                    const int yy = std::clamp(y + k, 0, h - 1);
                    for (int c = 0; c < 3; ++c)
                        glow[(std::size_t(y) * w + x) * 3 + c] += kernel[std::size_t(k + r)] * tmp[(std::size_t(yy) * w + x) * 3 + c];
                }
        for (std::size_t i = 0; i < rgb.size(); ++i)
            rgb[i] += bloom * glow[i];
    }
    out.width = w;
    out.height = h;
    out.rgb.resize(rgb.size());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < 3; ++c) {
                const double linear = 1.0 - std::exp(-exposure * rgb[(std::size_t(y) * w + x) * 3 + c]);
                const double s = linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1 / 2.4) - 0.055;
                out.rgb[(std::size_t(h - 1 - y) * w + x) * 3 + c] = std::uint8_t(std::lround(255.0 * std::clamp(s, 0.0, 1.0)));
            }
    notes.push_back("exposure " + number(exposure, 3) + " against the 99.7th percentile, a soft shoulder (1 - exp(-exposure x)), bloom " + number(bloom, 3) +
                    ": a display of the result, not a measurement");
    return out;
}

}  // namespace

const std::vector<std::string>& opticsViews()
{
    static const std::vector<std::string> v{"engineering", "rays", "surface", "irradiance", "volume", "presentation"};
    return v;
}

Result<OpticsView> opticsView(const OpticsRunObjects& run, const std::string& view, const json& options, const MaterialLibrary* materials,
                              const std::string& prefix)
{
    using R = Result<OpticsView>;
    const auto& views = opticsViews();
    if (std::find(views.begin(), views.end(), view) == views.end())
        return R::failure("view: one of engineering, rays, surface, irradiance, volume, presentation");
    if (!options.is_null() && !options.is_object())
        return R::failure("options: an object");
    const json o = options.is_object() ? options : json::object();
    Traced t;  // holds a pointer into itself: never moved
    if (Status st = traced(run, o, materials, t); !st)
        return R::failure(st.message());
    const op::CompiledScene& scene = *t.compiled;
    const op::TraceResult& trace = *t.trace;
    const std::string result = run.operation + " (" + run.kind + "): " + t.label;

    OpticsView v;
    v.view = view;
    v.camera = "oblique";
    json notes = json::array(), quantities = json::array();
    const Layout layout = layoutOf(scene);
    v.bounds = layout.box;
    // Obliquely from the side the light reaches the (first) target, as the irradiance view faces it: what forms on
    // the screen reads as designed in every view of the scene, not mirrored (REQ-CHAT-20261206-009). The surface view
    // keeps the general oblique view of the element.
    if (view != "surface" && !scene.targets.empty()) {
        v.eyeDirection = litSideOblique(scene.targets.front().surface.normal(), scene.targets.front().surface.up());
        v.screenUp = scene.targets.front().surface.up();
    }
    auto add = [&](std::shared_ptr<const vis::FieldDataset> d) {
        v.fields.push_back({d->id, d});
        return d->id;
    };
    auto addOutline = [&](const std::string& what, const Segments& s, const std::string& name, double opacity = 1.0) {
        if (s.empty())
            return;
        const std::string id = add(outlineDataset(prefix + "/layout/" + what, name, s, result));
        v.layers.push_back(layerOf(id, name, vis::Technique::Geometry, opacity));
    };
    auto addIrradiance = [&](double opacity, const std::string& map) {
        for (std::size_t i = 0; i < scene.targets.size() && i < trace.maps.size(); ++i) {
            auto d = irradiancePlane(prefix + "/irradiance/" + scene.targets[i].id, scene.targets[i], trace.maps[i], result);
            if (!d)
                continue;
            const std::string id = add(d);
            v.layers.push_back(layerOf(id, "Irradiance on '" + scene.targets[i].id + "' (W/m^2)", vis::Technique::ColorMap, opacity, map));
        }
    };

    if (view == "engineering") {
        addIrradiance(0.9, "viridis");
        addOutline("elements", layout.elements, "Elements");
        addOutline("targets", layout.targets, "Targets");
        addOutline("sources", layout.sources, "Sources and their directions");
        addOutline("volumes", layout.volumes, "Volumes and probes");
        const json s = trace.summary(scene);
        v.summary["trace"] = s;
        const auto& l = trace.ledger;
        quantities.push_back(quantity("emitted power", l.incident, "W"));
        double onTargets = 0;
        for (const auto& [id, w] : l.onTarget)
            onTargets += w;
        quantities.push_back(quantity("power on the targets", onTargets, "W"));
        quantities.push_back(quantity("escaped forward", l.escapedForward, "W"));
        quantities.push_back(quantity("escaped backward", l.escapedBackward, "W"));
        quantities.push_back(quantity("truncated or lost", l.truncated + l.lost, "W"));
        quantities.push_back(quantity("rays traced", double(trace.rays), "1"));
        notes.push_back("the layout to scale: " + std::to_string(scene.boundaries.size()) + " surfaces, " + std::to_string(scene.targets.size()) +
                        " targets, " + std::to_string(scene.sources.size()) + " sources");
    } else if (view == "rays") {
        if (trace.paths.empty())
            return R::failure("the trace recorded no ray paths (its fidelity records none, or settings.recordPaths is 0)");
        const std::size_t most = std::size_t(std::max(intOption(o, "rays", 4000), 16));
        std::set<std::uint64_t> rays;
        std::set<long> wavelengths;
        for (const auto& p : trace.paths) {
            rays.insert(p.ray);
            wavelengths.insert(std::lround(p.wavelength * 1e10));  // to 0.1 nm
        }
        const bool spectral = wavelengths.size() > 1;
        // Whole rays, every stride-th, so that no more than `most` segments are drawn.
        const std::size_t stride = std::max<std::size_t>(1, (trace.paths.size() + most - 1) / most);
        std::map<std::uint64_t, std::size_t> order;
        for (std::uint64_t r : rays)
            order.emplace(r, order.size());
        auto points = std::make_shared<std::vector<Vec3>>();
        vis::CellMesh mesh;
        std::vector<double> values;
        std::size_t drawn = 0;
        for (const auto& p : trace.paths) {
            if (order[p.ray] % stride != 0)
                continue;
            const auto first = std::uint32_t(points->size());
            points->push_back(p.from);
            points->push_back((p.to - p.from).norm() > 1e-12 ? p.to : Vec3(p.from + Vec3(1e-6, 0, 0)));
            mesh.addCell(vis::CellType::Line, {first, first + 1});
            values.push_back(spectral ? p.wavelength * 1e9 : p.power);
            ++drawn;
        }
        mesh.points = points;
        const std::string id = prefix + "/rays";
        add(meshDataset(id, spectral ? "ray paths by wavelength" : "ray paths by power",
                        metadataFor(result, spectral ? vis::QuantityInfo{"wavelength", "wavelength", "nm"} : vis::QuantityInfo{"power", "power carried", "W"},
                                    std::to_string(drawn) + " of " + std::to_string(trace.paths.size()) + " recorded segments",
                                    {"recorded paths of a sample of the traced rays; escaped rays are drawn to the scene's extent"}),
                        std::move(mesh), std::move(values), vis::Association::Cell));
        v.layers.push_back(layerOf(id, spectral ? "Ray paths, by wavelength (nm)" : "Ray paths, by power (W)", vis::Technique::ColorMap));
        addOutline("elements", layout.elements, "Elements", 0.8);
        addOutline("targets", layout.targets, "Targets", 0.8);
        quantities.push_back(quantity("segments drawn", double(drawn), "1"));
        quantities.push_back(quantity("segments recorded", double(trace.paths.size()), "1"));
        quantities.push_back(quantity("rays recorded", double(rays.size()), "1"));
        notes.push_back("every " + std::to_string(stride) + (stride == 1 ? "" : "th") + " recorded ray, whole; coloured by " +
                        (spectral ? "wavelength" : "the power each segment carries"));
        for (const auto& p : trace.paths) {
            v.bounds.extend(p.from);
            if (p.end != 'e')
                v.bounds.extend(p.to);
        }
    } else if (view == "surface") {
        const op::OpticalBoundary* designed = nullptr;
        for (const auto& b : scene.boundaries)
            if (b.surface.shape() == op::SurfaceShape::HeightField && !designed)
                designed = &b;
        if (!designed)
            return R::failure("the run's scene has no freeform surface (a height field) to show");
        const op::OpticalSurface& s = designed->surface;
        const op::HeightField& f = s.field();
        const double sag = f.maxZ() - f.minZ(), size = std::max(f.width, f.height);
        double exaggeration = numberOption(o, "exaggeration", 0.0);
        if (!(exaggeration > 0))
            exaggeration = sag > 0 ? std::clamp(0.1 * size / sag, 1.0, 1e4) : 1.0;
        auto points = std::make_shared<std::vector<Vec3>>();
        vis::CellMesh mesh;
        std::vector<double> heights;
        const double mid = 0.5 * (f.maxZ() + f.minZ());
        for (int j = 0; j < f.ny; ++j)
            for (int i = 0; i < f.nx; ++i) {
                const double x = -0.5 * f.width + f.width * i / std::max(f.nx - 1, 1);
                const double y = -0.5 * f.height + f.height * j / std::max(f.ny - 1, 1);
                const double z = f.node(i, j);
                points->push_back(s.toWorld(Vec3(x, y, mid + exaggeration * (z - mid))));
                heights.push_back(1e3 * (z - f.minZ()));
            }
        for (int j = 0; j + 1 < f.ny; ++j)
            for (int i = 0; i + 1 < f.nx; ++i) {
                const auto a = std::uint32_t(j * f.nx + i);
                mesh.addCell(vis::CellType::Quad, {a, a + 1, a + 1 + std::uint32_t(f.nx), a + std::uint32_t(f.nx)});
            }
        mesh.points = points;
        const std::string id = prefix + "/surface/" + designed->id;
        add(meshDataset(id, "height of '" + designed->element + "' above its lowest point",
                        metadataFor(result, {"height", "surface height", "mm"}, std::to_string(f.nx) + " x " + std::to_string(f.ny) + " surface nodes",
                                    {"the heights as designed, drawn exaggerated " + number(exaggeration, 3) + " times along the surface's normal"}),
                        std::move(mesh), std::move(heights), vis::Association::Point));
        v.layers.push_back(layerOf(id, "Surface height (mm), exaggerated x" + number(exaggeration, 3), vis::Technique::ColorMap));
        addOutline("elements", layout.elements, "Elements", 0.6);
        double steepest = 0;
        for (int j = 0; j < f.ny; ++j)
            for (int i = 0; i + 1 < f.nx; ++i)
                steepest = std::max(steepest, std::abs(f.node(i + 1, j) - f.node(i, j)) / (f.width / std::max(f.nx - 1, 1)));
        for (int j = 0; j + 1 < f.ny; ++j)
            for (int i = 0; i < f.nx; ++i)
                steepest = std::max(steepest, std::abs(f.node(i, j + 1) - f.node(i, j)) / (f.height / std::max(f.ny - 1, 1)));
        quantities.push_back(quantity("sag (highest minus lowest)", 1e3 * sag, "mm"));
        quantities.push_back(quantity("steepest slope between nodes", steepest, "1"));
        quantities.push_back(quantity("nodes", double(f.nx) * f.ny, "1"));
        quantities.push_back(quantity("exaggeration", exaggeration, "1"));
        notes.push_back("the freeform face of '" + designed->element + "' (" + designed->id + "), " + number(1e3 * f.width, 4) + " x " +
                        number(1e3 * f.height, 4) + " mm");
        v.bounds = Aabb{};
        for (const auto& p : *points)
            v.bounds.extend(p);
    } else if (view == "irradiance") {
        addIrradiance(1.0, "viridis");
        addOutline("targets", layout.targets, "Targets");
        const op::OpticalTarget* shown = targetNamed(scene, o.value("target", std::string()));
        if (!shown)
            return R::failure("target: none named '" + o.value("target", std::string()) + "'");
        for (std::size_t i = 0; i < scene.targets.size() && i < trace.maps.size(); ++i) {
            const auto& m = trace.maps[i];
            quantities.push_back(quantity("power on '" + scene.targets[i].id + "'", m.total(), "W"));
            quantities.push_back(quantity("peak irradiance on '" + scene.targets[i].id + "'", m.peak(), "W/m^2"));
            quantities.push_back(quantity("mean irradiance on '" + scene.targets[i].id + "'", m.mean(), "W/m^2"));
            if (&scene.targets[i] == shown) {
                v.heatmap = heatmapOf(prefix + "/heatmap/" + shown->id, *shown, m, result);
                if (t.intended && t.intendedOn == shown->id)
                    v.intendedHeatmap = intendedHeatmapOf(prefix + "/intended/" + shown->id, *shown, *t.intended, result);
                // Seen from the side the light arrives from (the target's normal faces the element), its up as the
                // picture's up: a picture designed on the target reads as designed, not mirrored.
                v.camera = "facing the target";
                v.eyeDirection = shown->surface.normal();
                v.screenUp = shown->surface.up();
                v.bounds = Aabb{};
                const Mat3& a = shown->surface.axes();
                for (double sx : {-0.5, 0.5})
                    for (double sy : {-0.5, 0.5})
                        v.bounds.extend(shown->surface.center() + sx * shown->surface.width() * a.col(0) + sy * shown->surface.height() * a.col(1));
            }
        }
        if (v.heatmap)
            v.summary["heatmap"] = v.heatmap->id;
        if (v.intendedHeatmap) {
            v.summary["intendedHeatmap"] = v.intendedHeatmap->id;
            notes.push_back("beside it, the distribution the design was made for (relative, peak 1): what was asked, not a result");
        }
        notes.push_back("irradiance: the power of the rays reaching each cell over its area (W/m^2)");
    } else if (view == "volume") {
        if (trace.volumes.empty())
            return R::failure("the trace recorded no volume (a spatial design or a scene with volumes records one)");
        // Framed on the volumes themselves, where the light is concentrated, not on the whole layout
        // (REQ-CHAT-20261206-009); the layout's outlines stay drawn around them.
        v.bounds = Aabb{};
        for (std::size_t i = 0; i < trace.volumes.size(); ++i) {
            const op::FluenceGrid& g = trace.volumes[i];
            if (g.nx < 2 || g.ny < 2 || g.nz < 2)
                continue;
            vis::StructuredGrid grid;
            grid.origin = g.lower + 0.5 * g.cell;
            grid.axisU = Vec3((g.nx - 1) * g.cell.x(), 0, 0);
            grid.axisV = Vec3(0, (g.ny - 1) * g.cell.y(), 0);
            grid.axisW = Vec3(0, 0, (g.nz - 1) * g.cell.z());
            grid.nu = g.nx;
            grid.nv = g.ny;
            grid.nw = g.nz;
            std::vector<double> density(g.cells());
            for (std::size_t c = 0; c < g.cells(); ++c)
                density[c] = g.energyDensity(c);
            // The colour scale ends at the 99th percentile of the lit voxels' density, not at the single densest voxel:
            // where the light concentrates is then drawn bright and opaque, not a faint haze (REQ-CHAT-20261206-009).
            double top = 0.0;
            {
                std::vector<double> lit;
                for (double e : density)
                    if (e > 0.0)
                        lit.push_back(e);
                if (!lit.empty()) {
                    const auto at = lit.begin() + std::ptrdiff_t(0.99 * double(lit.size() - 1));
                    std::nth_element(lit.begin(), at, lit.end());
                    top = *at;
                }
            }
            const std::string id = add(gridDataset(prefix + "/volume/" + g.volume, "energy density in '" + g.volume + "'",
                                                   metadataFor(result, {"energy_density", "energy density", "J/m^3"},
                                                               std::to_string(g.nx) + " x " + std::to_string(g.ny) + " x " + std::to_string(g.nz) + " voxels",
                                                               {"the light's energy per volume from the rays' path lengths through each voxel"}),
                                                   grid, std::move(density)));
            vis::Layer layer = layerOf(id, "Energy density in '" + g.volume + "' (J/m^3)", vis::Technique::Volume);
            if (top > 0.0) {
                layer.scale.automaticRange = false;
                layer.scale.minimum = 0.0;
                layer.scale.maximum = top;
                notes.push_back("the volume's colour scale ends at the 99th percentile of the lit voxels' energy density (" +
                                number(top, 3) + " J/m^3): denser voxels are drawn in its top colour");
            }
            v.layers.push_back(std::move(layer));
            const long peak = g.peak();
            if (peak >= 0) {
                const int k = int(peak / (long(g.nx) * g.ny)), j = int((peak / g.nx) % g.ny), ii = int(peak % g.nx);
                const Vec3 c = g.cellCentre(ii, j, k);
                quantities.push_back(quantity("peak energy density in '" + g.volume + "'", g.energyDensity(std::size_t(peak)), "J/m^3"));
                v.summary["peaks"].push_back({{"volume", g.volume}, {"position", {c.x(), c.y(), c.z()}}});
            }
            quantities.push_back(quantity("energy held in '" + g.volume + "'", g.totalEnergy(), "J"));
            v.bounds.extend(g.lower);
            v.bounds.extend(g.lower + Vec3(g.nx * g.cell.x(), g.ny * g.cell.y(), g.nz * g.cell.z()));
        }
        if (v.layers.empty())
            return R::failure("the trace's volumes are not three-dimensional grids");
        addOutline("elements", layout.elements, "Elements", 0.7);
        addOutline("volumes", layout.volumes, "Volumes and probes", 0.7);
        notes.push_back("energy density: the light's energy per unit volume, for volume rendering");
    } else {  // presentation
        const op::OpticalTarget* shown = targetNamed(scene, o.value("target", std::string()));
        if (!shown)
            return R::failure("target: none named '" + o.value("target", std::string()) + "'");
        const std::size_t index = std::size_t(shown - scene.targets.data());
        if (index >= trace.maps.size())
            return R::failure("the trace has no map of the target '" + shown->id + "'");
        v.picture = presentationPicture(trace.maps[index], scene, t.colour, numberOption(o, "exposure", 1.6), numberOption(o, "bloom", 0.25), notes);
        if (v.picture.empty())
            return R::failure("the target '" + shown->id + "' has no grid to draw (a mesh target)");
        addIrradiance(1.0, "gray");
        if (!trace.paths.empty()) {
            json rayOptions = o;
            rayOptions["rays"] = 1500;
            auto rays = opticsView(run, "rays", rayOptions, materials, prefix);
            if (rays)
                for (auto& f : rays.value().fields)
                    if (f.first == prefix + "/rays") {
                        v.fields.push_back(f);
                        auto l = layerOf(f.first, "Ray paths (faint)", vis::Technique::ColorMap, 0.25, "gray");
                        v.layers.push_back(l);
                    }
        }
        addOutline("elements", layout.elements, "Elements", 0.5);
        v.summary["picture"] = {{"target", shown->id}, {"width", v.picture.width}, {"height", v.picture.height}};
        quantities.push_back(quantity("power on '" + shown->id + "'", trace.maps[index].total(), "W"));
    }
    v.summary["view"] = view;
    v.summary["title"] = view == "engineering" ? "Engineering view"
                         : view == "rays"      ? "Ray paths"
                         : view == "surface"   ? "Surface geometry"
                         : view == "irradiance" ? "Irradiance heat map"
                         : view == "volume"    ? "Volumetric view"
                                               : "Cinematic presentation";
    v.summary["case"] = t.label;
    v.summary["shows"] = t.shows;
    v.summary["notes"] = notes;
    v.summary["quantities"] = quantities;
    v.summary["camera"] = v.camera;
    if (v.eyeDirection.squaredNorm() > 0)
        v.summary["cameraFrom"] = {v.eyeDirection.x(), v.eyeDirection.y(), v.eyeDirection.z()};
    json ids = json::array();
    for (const auto& f : v.fields)
        ids.push_back(f.first);
    v.summary["datasets"] = ids;
    if (v.bounds.isValid())
        v.summary["bounds"] = {{"min", {v.bounds.min.x(), v.bounds.min.y(), v.bounds.min.z()}}, {"max", {v.bounds.max.x(), v.bounds.max.y(), v.bounds.max.z()}}};
    return v;
}

json opticsViewJson(const OpticsView& v, bool datasets)
{
    json out = v.summary;
    if (!v.picture.empty())
        out["picture"] = {{"width", v.picture.width}, {"height", v.picture.height}, {"encoding", "rgb8, rows from the top, base64"},
                          {"data", toBase64(v.picture.rgb)}};
    json items = json::array();
    for (const auto& [id, d] : v.fields) {
        json item{{"id", id}, {"title", d->name}, {"quantity", d->metadata.quantity.name}, {"unit", d->metadata.quantity.unit},
                  {"frame", d->metadata.frame}, {"assumptions", d->metadata.assumptions}};
        for (const auto& l : v.layers)
            if (l.dataset == id) {
                item["presentation"] = std::string(vis::toString(l.technique));
                item["layer"] = l.name;
            }
        if (datasets)
            item["dataset"] = vis::toJson(*d);
        items.push_back(std::move(item));
    }
    if (v.heatmap) {
        json item{{"id", v.heatmap->id}, {"title", v.heatmap->name}, {"quantity", "irradiance"}, {"unit", "W/m^2"}, {"frame", v.heatmap->metadata.frame},
                  {"presentation", "heatmap"}};
        if (datasets)
            item["dataset"] = vis::toJson(*v.heatmap);
        items.push_back(std::move(item));
    }
    if (v.intendedHeatmap) {
        json item{{"id", v.intendedHeatmap->id}, {"title", v.intendedHeatmap->name}, {"quantity", "intended relative irradiance"}, {"unit", "1"},
                  {"frame", v.intendedHeatmap->metadata.frame}, {"presentation", "heatmap (the intended distribution)"}};
        if (datasets)
            item["dataset"] = vis::toJson(*v.intendedHeatmap);
        items.push_back(std::move(item));
    }
    out["items"] = items;
    return out;
}

// --- design parameters ---------------------------------------------------------------------------

namespace {

std::optional<Vec3> vec3Of(const json& j)
{
    if (!j.is_array() || j.size() != 3 || !j[0].is_number() || !j[1].is_number() || !j[2].is_number())
        return std::nullopt;
    return Vec3(j[0].get<double>(), j[1].get<double>(), j[2].get<double>());
}

json arrayOf(const Vec3& v)
{
    auto clean = [](double x) { return std::abs(x) < 1e-14 ? 0.0 : x; };
    return {clean(v.x()), clean(v.y()), clean(v.z())};
}

double degreesBetween(const Vec3& a, const Vec3& b)
{
    return std::acos(std::clamp(a.normalized().dot(b.normalized()), -1.0, 1.0)) * 180.0 / kPiOptics;
}

// Rodrigues' rotation of v about the unit axis k by angle (rad).
Vec3 rotated(const Vec3& v, const Vec3& k, double angle)
{
    return v * std::cos(angle) + k.cross(v) * std::sin(angle) + k * k.dot(v) * (1 - std::cos(angle));
}

// The direction light arrives along at the element: through a plate's back face, onto a mirror's face.
std::optional<Vec3> incomingAxis(const json& doc)
{
    const json e = doc.value("element", json::object());
    auto n = vec3Of(e.value("normal", json()));
    if (!n)
        return std::nullopt;
    return (e.value("type", std::string("plate")) == "mirror" ? -1.0 : 1.0) * n->normalized();
}

}  // namespace

json opticsDesignParameters(const json& doc)
{
    json p = json::object();
    p["kind"] = doc.value("kind", std::string("refractive"));
    p["format"] = doc.value("format", std::string());
    if (doc.contains("element") && doc["element"].is_object()) {
        const json& e = doc["element"];
        const std::string key = e.value("type", std::string("plate")) == "mirror" ? "coating" : "medium";
        p["materialKey"] = key;
        if (e.contains(key))
            p["material"] = e[key];
        static const std::array<std::pair<const char*, const char*>, 3> sizes{{{"width", "elementWidth"}, {"height", "elementHeight"}, {"thickness", "elementThickness"}}};
        for (const auto& [k, name] : sizes)
            if (e.contains(k) && e[k].is_number())
                p[name] = e[k];
    }
    if (doc.contains("source") && doc["source"].is_object()) {
        const json& s = doc["source"];
        p["sourceKind"] = s.value("kind", std::string("directional"));
        if (s.contains("power"))
            p["sourcePower"] = s["power"];
        const json spec = s.value("spectrum", json::object());
        if (spec.value("kind", std::string()) == "monochromatic" && spec.contains("wavelength"))
            p["wavelength"] = spec["wavelength"];
        auto d = vec3Of(s.value("direction", json()));
        auto a = incomingAxis(doc);
        if (d && a)
            p["sourceTilt"] = degreesBetween(*d, *a);
    }
    if (doc.contains("target") && doc["target"].is_object() && doc["target"].contains("surface")) {
        const json& ts = doc["target"]["surface"];
        auto tc = vec3Of(ts.value("center", json())), tn = vec3Of(ts.value("normal", json()));
        auto ec = vec3Of(doc.value("element", json::object()).value("center", json()));
        if (tc && ec) {
            const Vec3 d = *tc - *ec;
            p["targetDistance"] = d.norm();
            if (tn && d.norm() > 0)
                p["targetTilt"] = degreesBetween(*tn, -d);
        }
        static const std::array<std::pair<const char*, const char*>, 2> sizes{{{"width", "targetWidth"}, {"height", "targetHeight"}}};
        for (const auto& [k, name] : sizes)
            if (ts.contains(k) && ts[k].is_number())
                p[name] = ts[k];
    }
    const json st = doc.value("settings", json::object());
    p["fidelity"] = st.value("fidelity", std::string("standard"));
    p["rays"] = st.value("rays", 0);
    p["nodes"] = st.value("nodes", 0);
    p["targetCells"] = st.value("targetCells", 0);
    p["surfaceIterations"] = st.value("surfaceIterations", 10);
    p["corrections"] = st.value("corrections", 2);
    return p;
}

Result<json> withOpticsDesignParameters(const json& document, const json& parameters)
{
    using R = Result<json>;
    if (!document.is_object() || !parameters.is_object())
        return R::failure("a document and parameters, both objects");
    json doc = document;
    auto positive = [&](const char* key) -> Result<double> {
        const json& v = parameters[key];
        if (!v.is_number() || !(v.get<double>() > 0) || !std::isfinite(v.get<double>()))
            return Result<double>::failure(std::string(key) + ": a positive number");
        return v.get<double>();
    };
    auto whole = [&](const char* key) -> Result<long long> {
        const json& v = parameters[key];
        if (!v.is_number() || v.get<double>() < 0 || v.get<double>() != std::floor(v.get<double>()) || v.get<double>() > 1e12)
            return Result<long long>::failure(std::string(key) + ": a whole number, 0 or more");
        return static_cast<long long>(v.get<double>());
    };
    const bool hasElement = doc.contains("element") && doc["element"].is_object();
    const bool hasSource = doc.contains("source") && doc["source"].is_object();
    const bool hasTarget = doc.contains("target") && doc["target"].is_object() && doc["target"].contains("surface");
    for (const auto& [key, value] : parameters.items()) {
        if (key == "kind" || key == "format" || key == "materialKey")
            continue;
        if (key == "material") {
            if (!hasElement)
                return R::failure("material: the document has no element");
            if (!value.is_string() && !value.is_object())
                return R::failure("material: a catalogue id or a medium");
            const std::string k = doc["element"].value("type", std::string("plate")) == "mirror" ? "coating" : "medium";
            doc["element"][k] = value;
        } else if (key == "elementWidth" || key == "elementHeight" || key == "elementThickness") {
            if (!hasElement)
                return R::failure(key + ": the document has no element");
            auto v = positive(key.c_str());
            if (!v)
                return R::failure(v.message());
            doc["element"][key == "elementWidth" ? "width" : key == "elementHeight" ? "height" : "thickness"] = v.value();
        } else if (key == "sourceKind" || key == "sourcePower" || key == "wavelength" || key == "sourceTilt") {
            if (!hasSource)
                return R::failure(key + ": the document has no single source (a multi-condition design's conditions have theirs)");
            json& s = doc["source"];
            if (key == "sourceKind") {
                if (!value.is_string())
                    return R::failure("sourceKind: a source kind");
                s["kind"] = value;
            } else if (key == "sourcePower") {
                auto v = positive("sourcePower");
                if (!v)
                    return R::failure(v.message());
                s["power"] = v.value();
            } else if (key == "wavelength") {
                auto v = positive("wavelength");
                if (!v)
                    return R::failure(v.message());
                if (s.value("spectrum", json::object()).value("kind", std::string("monochromatic")) != "monochromatic")
                    return R::failure("wavelength: the source's spectrum is not one wavelength; edit its spectrum in the scene editor");
                s["spectrum"] = {{"kind", "monochromatic"}, {"wavelength", v.value()}};
            } else {
                if (!value.is_number() || value.get<double>() < 0 || value.get<double>() >= 90)
                    return R::failure("sourceTilt: degrees from 0 to below 90");
                auto a = incomingAxis(doc);
                auto d = vec3Of(s.value("direction", json()));
                if (!a || !d)
                    return R::failure("sourceTilt: the element's normal and the source's direction are needed");
                // Keep the plane of incidence: tilt within the plane of the axis and the current direction (or the element's up).
                Vec3 across = *d - d->dot(*a) * *a;
                if (across.norm() < 1e-9) {
                    auto up = vec3Of(doc["element"].value("up", json()));
                    across = up ? Vec3(-(*up)) : Vec3(Vec3::UnitY());
                    across -= across.dot(*a) * *a;
                }
                const double t = value.get<double>() * kPiOptics / 180.0;
                s["direction"] = arrayOf(std::cos(t) * *a + std::sin(t) * across.normalized());
            }
        } else if (key == "targetDistance" || key == "targetTilt" || key == "targetWidth" || key == "targetHeight") {
            if (!hasTarget)
                return R::failure(key + ": the document has no target surface (a spatial design's targets are its parts)");
            json& ts = doc["target"]["surface"];
            if (key == "targetWidth" || key == "targetHeight") {
                auto v = positive(key.c_str());
                if (!v)
                    return R::failure(v.message());
                ts[key == "targetWidth" ? "width" : "height"] = v.value();
                continue;
            }
            auto tc = vec3Of(ts.value("center", json()));
            auto ec = hasElement ? vec3Of(doc["element"].value("center", json())) : std::nullopt;
            if (!tc || !ec || (*tc - *ec).norm() <= 0)
                return R::failure(key + ": the element's and the target's centres are needed, apart");
            const Vec3 along = (*tc - *ec).normalized();
            if (key == "targetDistance") {
                auto v = positive("targetDistance");
                if (!v)
                    return R::failure(v.message());
                ts["center"] = arrayOf(*ec + v.value() * along);
            } else {
                if (!value.is_number() || value.get<double>() < 0 || value.get<double>() >= 90)
                    return R::failure("targetTilt: degrees from 0 to below 90");
                auto n = vec3Of(ts.value("normal", json()));
                auto up = vec3Of(ts.value("up", json()));
                if (!n || !up)
                    return R::failure("targetTilt: the target's normal and up are needed");
                Vec3 axis = up->cross(*n);
                if (axis.norm() < 1e-12)
                    return R::failure("targetTilt: the target's up lies along its normal");
                axis.normalize();
                // Start from facing the element, then turn about the target's horizontal axis.
                const Vec3 facing = -along;
                Vec3 newUp = *up - up->dot(facing) * facing;
                if (newUp.norm() < 1e-12)
                    return R::failure("targetTilt: the target's up lies along the line to the element");
                newUp.normalize();
                const Vec3 horizontal = newUp.cross(facing).normalized();
                const double t = value.get<double>() * kPiOptics / 180.0;
                ts["normal"] = arrayOf(rotated(facing, horizontal, t));
                ts["up"] = arrayOf(rotated(newUp, horizontal, t));
            }
        } else if (key == "fidelity") {
            if (!value.is_string() || (value != "preview" && value != "standard" && value != "high"))
                return R::failure("fidelity: preview, standard or high");
            doc["settings"]["fidelity"] = value;
        } else if (key == "rays" || key == "nodes" || key == "targetCells" || key == "surfaceIterations" || key == "corrections") {
            auto v = whole(key.c_str());
            if (!v)
                return R::failure(v.message());
            if (v.value() == 0 && (key == "rays" || key == "nodes" || key == "targetCells")) {
                if (doc.contains("settings") && doc["settings"].is_object())
                    doc["settings"].erase(key);  // the fidelity's
            } else
                doc["settings"][key] = v.value();
        } else {
            return R::failure("an unknown design parameter: " + key);
        }
    }
    return doc;
}

}  // namespace resonant::coupling
