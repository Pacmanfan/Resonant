#include "coupling/MatterFabricator.h"

#include "coupling/BowlWater.h"
#include "coupling/ChladniPlate.h"
#include "coupling/FabricationRecord.h"
#include "coupling/SingingBowl.h"
#include "coupling/TrappingOptimization.h"
#include "simulation/JobPart.h"
#include "materials/Material.h"
#include "mechanics/Analyses.h"
#include "mechanics/ElasticMaterial.h"
#include "mechanics/PlateOutline.h"
#include "project/Project.h"
#include "visualization/ColorMap.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <chrono>
#include <future>
#include <cmath>
#include <iomanip>
#include <map>
#include <mutex>
#include <set>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;
namespace vis = visualization;

namespace {

constexpr double kPiValue = 3.14159265358979323846;

std::string number(double v, int digits = 4)
{
    std::ostringstream o;
    o << std::setprecision(digits) << v;
    return o.str();
}

json vecJson(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

Result<Vec3> vecOf(const json& j, const std::string& what)
{
    if (!j.is_array() || j.size() != 3)
        return Result<Vec3>::failure(what + " is not three numbers [x, y, z]");
    Vec3 v;
    for (int k = 0; k < 3; ++k) {
        if (!j[static_cast<size_t>(k)].is_number())
            return Result<Vec3>::failure(what + " is not three numbers [x, y, z]");
        v[k] = j[static_cast<size_t>(k)].get<double>();
        if (!std::isfinite(v[k]))
            return Result<Vec3>::failure(what + " is not finite");
    }
    return v;
}

// A number of an object, refused when it is there and not a finite number.
Result<double> numberOf(const json& object, const std::string& key, double fallback, const std::string& what)
{
    if (!object.is_object() || !object.contains(key))
        return fallback;
    const json& v = object[key];
    if (!v.is_number() || !std::isfinite(v.get<double>()))
        return Result<double>::failure(what + "." + key + " is not a number");
    return v.get<double>();
}

json quantity(const std::string& name, double value, const std::string& unit, const std::string& note = {})
{
    json q = {{"name", name}, {"value", value}, {"unit", unit}};
    if (!note.empty())
        q["note"] = note;
    return q;
}

vis::Metadata metadataFor(const std::string& solver, const std::string& result, vis::QuantityInfo q, const std::string& resolution,
                          bool series, const std::vector<std::string>& assumptions)
{
    vis::Metadata m;
    m.sourceSolver = solver;
    m.sourceResult = result;
    m.quantity = std::move(q);
    m.resolution = resolution;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.time.kind = series ? vis::TimeKind::Series : vis::TimeKind::Static;
    if (series)
        m.time.origin = "simulated time from the start of the experiment";
    m.declareUnknown("uncertainty", "a model's prediction: no uncertainty is propagated");
    m.assumptions = assumptions;
    return m;
}

// A scalar or vector field on a planar grid, one frame per time; `valid` (one per point, may be empty) masks
// the points where the values mean nothing (outside the plate, inside a source's near-source limit).
std::shared_ptr<const vis::FieldDataset> gridField(const std::string& id, const std::string& name, vis::Metadata metadata,
                                                   const vis::StructuredGrid& grid, int components, const std::vector<double>& times,
                                                   const std::vector<std::vector<std::vector<double>>>& frames,  // [frame][component][point]
                                                   const std::vector<std::uint8_t>& valid, const std::string& invalidReason)
{
    auto d = std::make_shared<vis::FieldDataset>();
    d->id = id;
    d->name = name;
    d->metadata = std::move(metadata);
    d->metadata.spacing = grid.maxSpacing();
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    d->association = vis::Association::Point;
    d->layout = components == 3 ? vis::ComponentLayout::vector() : vis::ComponentLayout::scalar();
    for (size_t f = 0; f < frames.size(); ++f) {
        vis::FieldFrame frame;
        frame.time = times[f];
        for (const auto& values : frames[f])
            frame.components.push_back(vis::ValueView::own(values));
        d->frames.push_back(std::move(frame));
    }
    if (!valid.empty()) {
        vis::Mask mask;
        mask.values = vis::ValueView::own(valid);
        mask.nonzeroIsValid = true;
        mask.reason = invalidReason;
        d->mask = std::move(mask);
    }
    return d;
}

// Lines (an outline, the arrays' elements, the targets) as a dataset the geometry technique draws.
std::shared_ptr<const vis::FieldDataset> linesDataset(const std::string& id, const std::string& name, const std::string& label,
                                                      const std::vector<std::array<Vec3, 2>>& segments, const std::string& solver,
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
    d->metadata = metadataFor(solver, result, {"geometry", label, "1"}, std::to_string(segments.size()) + " segments", false, {});
    d->metadata.interpolation = vis::Interpolation::None;  // the segments' ends: drawn, never interpolated
    vis::Geometry g = vis::Geometry::ofPoints(points);
    vis::Feature f;
    f.kind = vis::FeatureKind::Outline;
    f.id = id;
    f.label = label;
    f.segments = segments;
    g.features.push_back(std::move(f));
    d->geometry = std::make_shared<const vis::Geometry>(std::move(g));
    d->layout = vis::ComponentLayout::scalar();
    vis::FieldFrame frame;
    frame.components.push_back(vis::ValueView::own(std::vector<double>(points->size(), 0.0)));
    d->frames.push_back(std::move(frame));
    return d;
}

void circle(std::vector<std::array<Vec3, 2>>& segments, const Vec3& centre, double radius, const Vec3& normal, int pieces = 24)
{
    const Vec3 n = normal.normalized();
    const Vec3 a = (std::abs(n.x()) < 0.9 ? Vec3::UnitX() : Vec3::UnitY()).cross(n).normalized();
    const Vec3 b = n.cross(a);
    for (int i = 0; i < pieces; ++i) {
        const double t0 = 2 * kPiValue * i / pieces, t1 = 2 * kPiValue * (i + 1) / pieces;
        segments.push_back({centre + radius * (std::cos(t0) * a + std::sin(t0) * b), centre + radius * (std::cos(t1) * a + std::sin(t1) * b)});
    }
}

vis::Layer layerOf(const std::string& id, const std::string& name, vis::Technique technique, const std::string& dataset, double opacity = 1.0)
{
    vis::Layer l;
    l.id = id;
    l.name = name;
    l.technique = technique;
    l.dataset = dataset;
    l.opacity = opacity;
    return l;
}

// --- materials -------------------------------------------------------------------------------------------

Result<mechanics::ElasticMaterial> structuralMaterial(const std::string& asked, const Project* project)
{
    using R = Result<mechanics::ElasticMaterial>;
    // A material by its name, the letters' case ignored ("steel" is the library's "Steel").
    const auto lower = [](std::string t) {
        std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return t;
    };
    std::string name = asked;
    for (const std::string& n : matterStructuralMaterials(project))
        if (lower(n) == lower(asked)) {
            name = n;
            break;
        }
    if (project)
        if (const Material* m = project->materials.findByName(name))
            if (auto e = mechanics::elasticMaterialOf(*m))
                return e;
    static const MaterialLibrary examples = createExampleMaterialLibrary();
    if (const Material* m = examples.findByName(name))
        if (auto e = mechanics::elasticMaterialOf(*m)) {
            mechanics::ElasticMaterial material = e.take();
            material.provenance = "the example library's illustrative values (" + material.provenance + ")";
            return material;
        }
    if (name == "bell bronze")
        return SingingBowl::reference().material;
    std::string list;
    for (const std::string& n : matterStructuralMaterials(project))
        list += (list.empty() ? "" : ", ") + n;
    return R::failure("no material '" + asked + "' with mechanical properties (" + list + ")");
}

// --- Chladni ---------------------------------------------------------------------------------------------

Result<ChladniSpec> chladniSpecOf(const json& p, const Project* project)
{
    using R = Result<ChladniSpec>;
    ChladniSpec s;
    const json plate = p.value("plate", json::object());
    const std::string outline = plate.value("outline", std::string("rectangle"));
    auto num = [&](const json& o, const char* key, double fallback, const char* what) { return numberOf(o, key, fallback, what); };
    if (outline == "rectangle") {
        auto w = num(plate, "width", 0.3, "plate"), h = num(plate, "height", 0.2, "plate");
        if (!w || !h)
            return R::failure(!w ? w.message() : h.message());
        if (!(w.value() > 0.0 && h.value() > 0.0))
            return R::failure("the plate's width and height must be positive");
        s.plate.outline = mechanics::rectangleOutline(w.value(), h.value());
    } else if (outline == "disc") {
        auto r = num(plate, "radius", 0.15, "plate");
        if (!r || !(r.value() > 0.0))
            return R::failure("the disc's radius must be positive");
        s.plate.outline = mechanics::discOutline(r.value());
    } else if (outline == "triangle") {
        auto a = num(plate, "side", 0.3, "plate");
        if (!a || !(a.value() > 0.0))
            return R::failure("the triangle's side must be positive");
        s.plate.outline = mechanics::equilateralTriangleOutline(a.value());
    } else if (outline == "polygon") {
        auto r = num(plate, "radius", 0.15, "plate");
        const int sides = plate.value("sides", 6);
        if (!r || !(r.value() > 0.0) || sides < 3 || sides > 64)
            return R::failure("a regular polygon needs 3 to 64 sides and a positive circumradius");
        s.plate.outline = mechanics::regularPolygonOutline(sides, r.value());
    } else
        return R::failure("unknown plate outline '" + outline + "' (rectangle, disc, triangle, polygon)");
    auto thickness = num(plate, "thickness", 1e-3, "plate");
    if (!thickness || !(thickness.value() > 0.0))
        return R::failure("the plate's thickness must be positive");
    s.plate.thickness = thickness.value();
    const std::string edge = plate.value("edge", std::string("simply supported"));
    if (edge == "free")
        s.plate.edge = mechanics::EdgeCondition::Free;
    else if (edge == "simply supported")
        s.plate.edge = mechanics::EdgeCondition::SimplySupported;
    else if (edge == "clamped")
        s.plate.edge = mechanics::EdgeCondition::Clamped;
    else
        return R::failure("unknown edge '" + edge + "' (free, simply supported, clamped)");
    if (plate.value("centreClamp", false))
        s.plate.supports.push_back({Eigen::Vector2d::Zero(), true, "centre clamp"});
    if (s.plate.edge == mechanics::EdgeCondition::Free && s.plate.supports.empty())
        return R::failure("a free plate needs a support (the centre clamp): it would float");
    s.plate.divisions = std::clamp(plate.value("divisions", 10), 4, 40);
    auto material = structuralMaterial(p.value("material", std::string("Steel")), project);
    if (!material)
        return R::failure(material.message());
    s.plate.material = material.take();
    const json drive = p.value("drive", json::object());
    auto f = num(drive, "frequency", 0.0, "drive");
    if (!f)
        return R::failure(f.message());
    s.frequencyHz = f.value();
    const json point = drive.value("point", json::array({0.075, 0.03}));
    if (!point.is_array() || point.size() != 2 || !point[0].is_number() || !point[1].is_number())
        return R::failure("the drive point is not two numbers [x, y]");
    s.drivePoint = Eigen::Vector2d(point[0].get<double>(), point[1].get<double>());
    auto gamma = num(drive, "peakAcceleration", 60.0, "drive");
    auto force = num(drive, "force", 1.0, "drive");
    auto loss = num(drive, "lossFactor", 0.01, "drive");
    if (!gamma || !force || !loss)
        return R::failure(!gamma ? gamma.message() : !force ? force.message() : loss.message());
    s.targetPeakAcceleration = std::max(gamma.value(), 0.0);
    s.driveForce = force.value();
    s.lossFactor = loss.value();
    if (!(s.lossFactor > 0.0))
        return R::failure("the loss factor must be positive");
    const json grains = p.value("grains", json::object());
    s.grainCount = std::clamp(grains.value("count", 3000), 0, 200000);
    auto diameter = num(grains, "diameter", 3e-4, "grains"), density = num(grains, "density", 2650.0, "grains"),
         ratio = num(grains, "horizontalRatio", 1.0, "grains");
    if (!diameter || !density || !ratio || !(diameter.value() > 0.0) || !(density.value() > 0.0) || !(ratio.value() >= 0.0))
        return R::failure("the grains need a positive diameter and density and a non-negative horizontal ratio");
    s.grains.grainDiameter = diameter.value();
    s.grains.grainDensity = density.value();
    s.grains.horizontalRatio = ratio.value();
    s.grains.rim = grains.value("rim", true);
    s.seed = grains.value("seed", 1u);
    const json playback = p.value("playback", json::object());
    auto duration = num(playback, "duration", 20.0, "playback");
    if (!duration || !(duration.value() > 0.0))
        return R::failure("the duration must be positive");
    s.duration = duration.value();
    s.frames = std::clamp(playback.value("frames", 40), 1, 400);
    s.gridPoints = std::clamp(playback.value("gridPoints", 121), 21, 401);
    return s;
}

std::vector<std::array<Vec3, 2>> outlineSegments(const mechanics::PlateSpec& plate, double z)
{
    std::vector<std::array<Vec3, 2>> segments;
    if (plate.outline.shape == mechanics::PlateOutline::Shape::Disc) {
        circle(segments, Vec3(0.0, 0.0, z), plate.outline.radius, Vec3::UnitZ(), 72);
        return segments;
    }
    const auto& v = plate.outline.vertices;
    for (size_t i = 0; i < v.size(); ++i) {
        const auto& a = v[i];
        const auto& b = v[(i + 1) % v.size()];
        segments.push_back({Vec3(a.x(), a.y(), z), Vec3(b.x(), b.y(), z)});
    }
    return segments;
}

Result<MatterRun> runChladniExperiment(const MatterExperiment& e, const json& p, const Project* project)
{
    using R = Result<MatterRun>;
    auto spec = chladniSpecOf(p, project);
    if (!spec)
        return R::failure(spec.message());
    ChladniSpec s = spec.take();
    const json drive = p.value("drive", json::object());
    const int mode = drive.value("mode", 0);
    std::string frequencyNote = "stated";
    if (mode > 0) {
        auto modes = chladniPlateModes(e, project, mode);
        if (!modes)
            return R::failure(modes.message());
        if (static_cast<int>(modes.value().size()) < mode)
            return R::failure("the plate has fewer than " + std::to_string(mode) + " modes in the model");
        s.frequencyHz = modes.value()[static_cast<size_t>(mode - 1)];
        frequencyNote = "the plate model's mode " + std::to_string(mode);
    }
    if (!(s.frequencyHz > 0.0))
        return R::failure("the drive needs a positive frequency or a mode of the plate");
    s.grains.frequencyHz = s.frequencyHz;
    auto run = runChladni(s);
    if (!run)
        return R::failure(run.message());
    auto result = std::make_shared<const ChladniResult>(run.take());
    MatterRun out;
    out.kind = MatterExperimentKind::Chladni;
    const std::string solver = "coupling.chladni (triangular Kirchhoff plate, direct harmonic response; hop-diffusion grain transport)";
    const std::string source = "Chladni run at " + number(result->frequencyHz, 5) + " Hz";
    const double z = 0.5 * s.plate.thickness;
    // The peak acceleration over g on the plate: where it stays at or below one, grains stop.
    const PlateDeflectionGrid& g = result->grid;
    vis::StructuredGrid grid;
    grid.origin = Vec3(g.lower.x(), g.lower.y(), z);
    grid.axisU = Vec3(g.spacing * (g.nx - 1), 0.0, 0.0);
    grid.axisV = Vec3(0.0, g.spacing * (g.ny - 1), 0.0);
    grid.nu = g.nx;
    grid.nv = g.ny;
    grid.nw = 1;
    const double omega = 2 * kPiValue * result->frequencyHz;
    std::vector<double> gamma(g.w.size()), deflection(g.w.size());
    for (size_t i = 0; i < g.w.size(); ++i) {
        deflection[i] = std::abs(g.w[i]);
        gamma[i] = omega * omega * deflection[i] / s.grains.gravity;
    }
    const std::vector<std::string> assumptions = result->assumptions;
    auto accel = gridField("fabricator/chladni/acceleration", "peak acceleration of the plate / g",
                           metadataFor(solver, source, {"peak_acceleration_ratio", "peak acceleration of the plate / g", "1"},
                                       std::to_string(g.nx) + " x " + std::to_string(g.ny) + " samples of the plate's own interpolation",
                                       false, assumptions),
                           grid, 1, {0.0}, {{gamma}}, g.inside, "outside the plate");
    auto amp = gridField("fabricator/chladni/deflection", "deflection amplitude",
                         metadataFor(solver, source, {"deflection_amplitude", "deflection amplitude (peak)", "m"},
                                     std::to_string(g.nx) + " x " + std::to_string(g.ny) + " samples of the plate's own interpolation", false,
                                     assumptions),
                         grid, 1, {0.0}, {{deflection}}, g.inside, "outside the plate");
    out.fields.push_back({"fabricator/chladni/acceleration", accel});
    out.fields.push_back({"fabricator/chladni/deflection", amp});
    out.fields.push_back({"fabricator/chladni/outline", linesDataset("fabricator/chladni/outline", "plate outline", "the plate's outline",
                                                                 outlineSegments(s.plate, z), solver, source)});
    if (s.grainCount > 0) {
        auto grains = chladniGrains(result);
        if (!grains)
            return R::failure(grains.message());
        auto d = std::make_shared<vis::ParticleDataset>(grains.take());
        d->id = "fabricator/chladni/grains";
        out.particles.push_back({"fabricator/chladni/grains", d});
    }
    vis::Layer colour = layerOf("fabricator/chladni/acceleration", "Peak acceleration / g", vis::Technique::ColorMap, "fabricator/chladni/acceleration", 0.9);
    colour.scale.colorMap = "viridis";
    out.layers.push_back(colour);
    vis::Layer band = layerOf("fabricator/chladni/quiet-band", "Where the plate stays below one g", vis::Technique::Contours, "fabricator/chladni/acceleration");
    band.levels = {1.0};
    out.layers.push_back(band);
    out.layers.push_back(layerOf("fabricator/chladni/outline", "Plate outline", vis::Technique::Geometry, "fabricator/chladni/outline"));
    if (s.grainCount > 0) {
        // Grains of a few tenths of a millimetre would vanish on a plate a thousand times larger: they are drawn
        // enlarged, to a three-hundredth of the plate's larger side, and the layer says so.
        const Vec3 extent = grid.axisU + grid.axisV;
        const double real = 0.5 * s.grains.grainDiameter;
        const double drawn = std::max(real, std::max(std::abs(extent.x()), std::abs(extent.y())) / 300.0);
        vis::Layer grains = layerOf("fabricator/chladni/grains", "Grains", vis::Technique::Particles, "fabricator/chladni/grains");
        grains.glyphScale = drawn;
        grains.scale.colorMap = "gray";  // drawn in light grey, as sand (the colour is not a quantity)
        if (drawn > 1.01 * real) {
            char name[96];
            std::snprintf(name, sizeof name, "Grains (drawn %.0f times their size)", drawn / real);
            grains.name = name;
        }
        out.layers.push_back(grains);
    }
    out.camera = "top";
    out.startTime = 0.0;
    out.endTime = result->frames.empty() ? 0.0 : result->frames.back().time;
    out.timeScale = "simulated time from the start of the drive";
    out.bounds.extend(grid.origin);
    out.bounds.extend(grid.origin + grid.axisU + grid.axisV);
    // The summary.
    json q = json::array();
    q.push_back(quantity("drive frequency", result->frequencyHz, "Hz", frequencyNote));
    if (mode > 0)
        q.push_back(quantity("mode", mode, "1", "in the plate model's order of frequency"));
    // The plate (RES-VMF-058: Demo W shows the material beside the pattern).
    q.push_back(quantity("plate thickness", s.plate.thickness, "m"));
    q.push_back(quantity("Young's modulus", s.plate.material.youngsModulus, "Pa", s.plate.material.name));
    q.push_back(quantity("density", s.plate.material.density, "kg/m^3", s.plate.material.name));
    q.push_back(quantity("Poisson's ratio", s.plate.material.poissonsRatio, "1", s.plate.material.name));
    q.push_back(quantity("drive force (peak)", result->driveForce, "N", s.targetPeakAcceleration > 0.0 ? "scaled to the stated peak acceleration" : "stated"));
    q.push_back(quantity("largest peak acceleration / g", result->gammaMax, "1"));
    q.push_back(quantity("plate area below one g", result->quietAreaFraction, "1", "where grains stop"));
    q.push_back(quantity("plate area in the nodal band", result->bandAreaFraction, "1", "a uniform layer's share"));
    if (!result->frames.empty()) {
        const ChladniFrame& last = result->frames.back();
        q.push_back(quantity("grains in the nodal band at the end", last.collected, "1"));
        q.push_back(quantity("grains below one g at the end", last.atRest, "1"));
    }
    q.push_back(quantity("grains lost over a free edge", result->lost, "1"));
    q.push_back(quantity("input power", result->power.input, "W", "the force's, equal to the plate's damping dissipation"));
    q.push_back(quantity("grains' power / input power", result->couplingError, "1",
                         result->couplingError > s.couplingBound ? "above the stated bound: the one-way coupling is not valid" : "within the stated bound"));
    out.summary = {{"title", "Chladni plate"},
                   {"model", solver},
                   {"fidelity", result->fidelity},
                   {"quantities", q},
                   {"labels", json::array({"simulated", "grains moved by the computed deflection; none placed on a nodal line"})},
                   {"validity", result->validity},
                   {"withinValidity", result->withinValidity},
                   {"notCalculated",
                    json::array({"grain-grain collisions and the layer's thickness", "rolling and sliding below one g",
                                 "air drag and the air streaming that carries light powders to antinodes", "the grains' load on the plate (one-way coupling)"})},
                   {"assumptions", result->assumptions},
                   {"notes", result->notes}};
    return out;
}

// --- the bowl ----------------------------------------------------------------------------------------

using DryModes = std::shared_ptr<const SingingBowlModes>;

// A bowl's dry modes, calculated once per configuration in this process (RES-VMF-056): a bowl's second and third
// harmonics share one eigensolution, and a run that needs modes another run is calculating waits for them. At most
// two bowls are kept; nothing is stored with the project.
Result<DryModes> dryModesOf(const SingingBowl& bowl, JobContext* context)
{
    static std::mutex mutex;
    static std::vector<std::pair<std::string, std::shared_future<DryModes>>> cache;  // newest last
    std::ostringstream key;
    key << std::setprecision(17) << bowl.toJson().dump() << '|' << bowl.material.density << '|' << bowl.material.youngsModulus << '|'
        << bowl.material.poissonsRatio << '|' << bowl.elementsAlong << '|' << bowl.elementsAround << '|' << bowl.elementsThrough;
    std::promise<DryModes> promise;
    std::shared_future<DryModes> pending;
    {
        std::lock_guard lock(mutex);
        for (const auto& [k, modes] : cache)
            if (k == key.str())
                pending = modes;
        if (!pending.valid()) {
            cache.emplace_back(key.str(), promise.get_future().share());
            if (cache.size() > 2)
                cache.erase(cache.begin());
        }
    }
    const auto compute = [&]() -> Result<DryModes> {
        auto dry = singingBowlModes(bowl, 24, context);
        if (!dry)
            return Result<DryModes>::failure(dry.message());
        return DryModes(std::make_shared<const SingingBowlModes>(dry.take()));
    };
    if (pending.valid()) {
        while (pending.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready)
            if (isCancelled(context))
                return Result<DryModes>::failure("cancelled");
        if (DryModes modes = pending.get())
            return modes;
        return compute();  // the run that was calculating them failed or stopped
    }
    auto computed = compute();
    promise.set_value(computed ? computed.value() : nullptr);
    if (!computed) {
        std::lock_guard lock(mutex);
        cache.erase(std::remove_if(cache.begin(), cache.end(), [&](const auto& e) { return e.first == key.str(); }), cache.end());
    }
    return computed;
}

Result<MatterRun> runBowlExperiment(const json& p, const Project* project, JobContext* context)
{
    using R = Result<MatterRun>;
    SingingBowl bowl = SingingBowl::reference();
    const json b = p.value("bowl", json::object());
    for (const char* key : {"rimRadius", "height", "baseRadius", "bottomThickness", "rimThickness", "lossFactor"}) {
        auto v = numberOf(b, key, 0.0, "bowl");
        if (!v)
            return R::failure(v.message());
    }
    bowl.rimRadius = b.value("rimRadius", bowl.rimRadius);
    bowl.height = b.value("height", bowl.height);
    bowl.baseRadius = b.value("baseRadius", bowl.baseRadius);
    bowl.bottomThickness = b.value("bottomThickness", bowl.bottomThickness);
    bowl.rimThickness = b.value("rimThickness", bowl.rimThickness);
    bowl.lossFactor = b.value("lossFactor", bowl.lossFactor);
    bowl.elementsAlong = std::clamp(b.value("elementsAlong", bowl.elementsAlong), 4, 64);
    bowl.elementsAround = std::clamp(b.value("elementsAround", bowl.elementsAround) / 8 * 8, 16, 128);
    const std::string materialName = p.value("material", std::string("bell bronze"));
    auto material = structuralMaterial(materialName, project);
    if (!material)
        return R::failure(material.message());
    bowl.material = material.take();
    if (Status st = bowl.validate(); !st)
        return R::failure(st.message());
    BowlWaterSettings settings;
    const json water = p.value("water", json::object());
    auto fill = numberOf(water, "fillDepth", 0.04, "water");
    if (!fill)
        return R::failure(fill.message());
    settings.fillDepth = fill.value();
    settings.water.surface = water.value("surface", settings.water.surface);
    const json drive = p.value("drive", json::object());
    settings.harmonic = drive.value("harmonic", 2);
    auto rim = numberOf(drive, "rimAmplitude", 0.0, "drive"), fraction = numberOf(drive, "onsetFraction", 0.8, "drive");
    if (!rim || !fraction)
        return R::failure(!rim ? rim.message() : fraction.message());
    auto dryShared = dryModesOf(bowl, context);
    if (!dryShared)
        return R::failure(dryShared.message());
    const SingingBowlModes& dryModes = *dryShared.value();
    // The thresholds first; then the drive (stated, or a fraction of the first onset).
    settings.rimAmplitude = 0.0;
    auto thresholds = bowlWater(bowl, dryModes, settings, context);
    if (!thresholds)
        return R::failure(thresholds.message());
    const double onset = std::min(thresholds.value().faradayOnsetRim, thresholds.value().steepnessOnsetRim);
    settings.rimAmplitude = rim.value() > 0.0 ? rim.value() : fraction.value() * onset;
    if (!(settings.rimAmplitude > 0.0))
        return R::failure("the rim's amplitude must be positive");
    auto computed = bowlWater(bowl, dryModes, settings, context);
    if (!computed)
        return R::failure(computed.message());
    const BowlWater& w = computed.value();
    MatterRun out;
    out.kind = MatterExperimentKind::Bowl;
    const std::string solver = "coupling.bowl-water (revolved 20-node wall; linear capillary-gravity waves; potential-flow added mass)";
    const std::string source = "singing mode (" + std::to_string(w.driven.n) + ", 0) at " + number(w.driven.wetFrequency, 5) + " Hz with water";
    // The water surface: eta(r, theta, t) = Re[X_w eta_n(r) cos(n theta) e^{j omega t}] over the waterline's disc, on
    // rings around the axis. The waves are short (a few millimetres or less) and live near the wall: within four decay
    // lengths of the waterline the rings are a sixth of a wavelength apart (RES-VMF-056); inside, where the waves are
    // below about two percent of their amplitude at the waterline, they are coarser. Each sample is the model's own
    // eta_n(r) (interpolated between its sixteen samples per wavelength).
    const json playback = p.value("playback", json::object());
    const int aroundWater = std::clamp(playback.value("around", 180), 36, 720);
    const int frames = std::clamp(playback.value("frames", 48), 2, 400);
    const double periods = std::max(playback.value("periods", 3.0), 0.25);
    const double R0 = w.waterlineRadius;
    const auto elevationAt = [&](double r) -> std::complex<double> {
        if (w.radius.empty())
            return 0.0;
        if (r <= w.radius.front())
            return w.elevation.front();
        for (size_t k = 1; k < w.radius.size(); ++k)
            if (r <= w.radius[k]) {
                const double t = (r - w.radius[k - 1]) / (w.radius[k] - w.radius[k - 1]);
                return (1.0 - t) * w.elevation[k - 1] + t * w.elevation[k];
            }
        return w.elevation.back();
    };
    std::vector<double> radii;
    {
        const double fine = w.wavelength / 6.0;
        const double band = std::min(R0, 4.0 * w.decayLength);
        const int inner = std::clamp(static_cast<int>(std::ceil((R0 - band) / 0.002)), 0, 200);
        for (int i = 1; i <= inner; ++i)
            radii.push_back((R0 - band) * i / inner);
        const int outer = std::clamp(static_cast<int>(std::ceil(band / fine)), 4, 2000);
        for (int i = 1; i <= outer; ++i)
            radii.push_back(R0 - band + band * i / outer);
    }
    auto surfacePoints = std::make_shared<std::vector<Vec3>>();
    std::vector<std::complex<double>> phasor;
    surfacePoints->push_back(Vec3(0.0, 0.0, w.fillDepth));
    phasor.push_back(w.waterlineAmplitude * elevationAt(0.0) * (w.driven.n == 0 ? 1.0 : 0.0));
    for (double r : radii)
        for (int a = 0; a < aroundWater; ++a) {
            const double th = 2 * kPiValue * a / aroundWater;
            surfacePoints->push_back(Vec3(r * std::cos(th), r * std::sin(th), w.fillDepth));
            phasor.push_back(w.waterlineAmplitude * elevationAt(r) * std::cos(w.driven.n * th));
        }
    vis::CellMesh disc;
    for (int a = 0; a < aroundWater; ++a)
        disc.addCell(vis::CellType::Triangle, {0u, static_cast<std::uint32_t>(1 + a), static_cast<std::uint32_t>(1 + (a + 1) % aroundWater)});
    for (size_t k = 1; k < radii.size(); ++k) {
        const auto at = [&](size_t ring, int a) { return static_cast<std::uint32_t>(1 + ring * aroundWater + static_cast<size_t>((a + aroundWater) % aroundWater)); };
        for (int a = 0; a < aroundWater; ++a)
            disc.addCell(vis::CellType::Quad, {at(k - 1, a), at(k - 1, a + 1), at(k, a + 1), at(k, a)});
    }
    disc.points = surfacePoints;
    const double f = w.frequency > 0.0 ? w.frequency : w.driven.wetFrequency;
    std::vector<double> times;
    auto surface = std::make_shared<vis::FieldDataset>();
    surface->id = "fabricator/bowl/surface";
    surface->name = "water surface elevation";
    surface->metadata = metadataFor(solver, source, {"surface_elevation", "water surface elevation", "m"},
                                    std::to_string(radii.size()) + " rings x " + std::to_string(aroundWater) + " aroundWater; a sixth of a wavelength apart within " +
                                        number(std::min(R0, 4.0 * w.decayLength) * 1e3, 3) + " mm of the waterline",
                                    true, w.assumptions);
    surface->metadata.spacing = w.wavelength / 6.0;
    surface->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(disc)));
    surface->association = vis::Association::Point;
    surface->layout = vis::ComponentLayout::scalar();
    for (int k = 0; k < frames; ++k) {
        const double t = periods / f * k / (frames - 1);
        times.push_back(t);
        const std::complex<double> rot = std::polar(1.0, 2 * kPiValue * f * t);
        std::vector<double> eta(phasor.size());
        for (size_t i = 0; i < phasor.size(); ++i)
            eta[i] = (phasor[i] * rot).real();
        vis::FieldFrame frame;
        frame.time = t;
        frame.components.push_back(vis::ValueView::own(std::move(eta)));
        surface->frames.push_back(std::move(frame));
    }
    out.fields.push_back({"fabricator/bowl/surface", surface});
    // The bowl's inner surface: its meridian revolved (parallels and meridians), and the waterline.
    std::vector<std::array<Vec3, 2>> wall;
    const auto meridian = bowl.meridian();
    const int around = 36;
    for (size_t m = 0; m < meridian.size(); m += 4)
        if (meridian[m][0] > 0.0)
            circle(wall, Vec3(0.0, 0.0, meridian[m][1]), meridian[m][0], Vec3::UnitZ(), around);
    circle(wall, Vec3(0.0, 0.0, meridian.back()[1]), meridian.back()[0], Vec3::UnitZ(), around);
    for (int a = 0; a < around; a += 3) {
        const double th = 2 * kPiValue * a / around;
        for (size_t m = 1; m < meridian.size(); ++m) {
            const auto at = [&](size_t k) { return Vec3(meridian[k][0] * std::cos(th), meridian[k][0] * std::sin(th), meridian[k][1]); };
            wall.push_back({at(m - 1), at(m)});
        }
    }
    out.fields.push_back({"fabricator/bowl/wall", linesDataset("fabricator/bowl/wall", "bowl wall", "the bowl's inner surface", wall, solver, source)});
    // The wall's motion (RES-VMF-056): the driven mode's radial displacement on the inner surface,
    // Re[X_w u_r(s) / u_r(waterline) cos(n theta) e^{j omega t}], in the water's phase reference, at the water's times.
    if (!w.wall.empty()) {
        const int around = 72;
        auto points = std::make_shared<std::vector<Vec3>>();
        std::vector<double> shape;  // the amplitude at each point: X_w u_r / u_r(waterline) cos(n theta)
        std::vector<std::vector<std::uint32_t>> ringPoints;
        for (const BowlWallRing& ring : w.wall) {
            std::vector<std::uint32_t> ids;
            if (ring.r < 1e-9) {
                ids.push_back(static_cast<std::uint32_t>(points->size()));
                points->push_back(Vec3(0.0, 0.0, ring.z));
                shape.push_back(0.0);  // the pole: no cos n theta motion for n >= 2
            } else
                for (int a = 0; a < around; ++a) {
                    const double th = 2 * kPiValue * a / around;
                    ids.push_back(static_cast<std::uint32_t>(points->size()));
                    points->push_back(Vec3(ring.r * std::cos(th), ring.r * std::sin(th), ring.z));
                    shape.push_back(w.waterlineAmplitude * ring.radial * std::cos(w.driven.n * th));
                }
            ringPoints.push_back(std::move(ids));
        }
        vis::CellMesh mesh;
        for (size_t k = 1; k < ringPoints.size(); ++k) {
            const auto& lo = ringPoints[k - 1];
            const auto& hi = ringPoints[k];
            for (int a = 0; a < around; ++a) {
                const int b = (a + 1) % around;
                if (lo.size() == 1)
                    mesh.addCell(vis::CellType::Triangle, {lo[0], hi[size_t(a)], hi[size_t(b)]});
                else if (hi.size() > 1)
                    mesh.addCell(vis::CellType::Quad, {lo[size_t(a)], lo[size_t(b)], hi[size_t(b)], hi[size_t(a)]});
            }
        }
        mesh.points = points;
        auto d = std::make_shared<vis::FieldDataset>();
        d->id = "fabricator/bowl/wall-motion";
        d->name = "wall radial displacement";
        d->metadata = metadataFor(solver, source, {"radial_displacement", "the wall's radial displacement (outward)", "m"},
                                  std::to_string(w.wall.size()) + " rings of the mode's nodes x " + std::to_string(around) + " around", true,
                                  w.assumptions);
        d->metadata.spacing = 2 * kPiValue * bowl.rimRadius / around;
        d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(mesh)));
        d->association = vis::Association::Point;
        d->layout = vis::ComponentLayout::scalar();
        for (double t : times) {
            const double c = std::cos(2 * kPiValue * f * t);
            std::vector<double> u(shape.size());
            for (size_t i = 0; i < shape.size(); ++i)
                u[i] = shape[i] * c;
            vis::FieldFrame frame;
            frame.time = t;
            frame.components.push_back(vis::ValueView::own(std::move(u)));
            d->frames.push_back(std::move(frame));
        }
        out.fields.push_back({"fabricator/bowl/wall-motion", d});
    }
    // Opaque: a translucent layer does not hide what is behind it from the depth test, and the wall below the waterline
    // would be drawn over the water.
    vis::Layer colour = layerOf("fabricator/bowl/surface", "Water surface elevation", vis::Technique::ColorMap, "fabricator/bowl/surface", 1.0);
    colour.scale.colorMap = "blue-white-red";
    colour.scale.scaling = vis::Scaling::Symmetric;
    out.layers.push_back(colour);
    if (!w.wall.empty()) {
        vis::Layer moving = layerOf("fabricator/bowl/wall-motion", "Wall's radial displacement (the singing mode)", vis::Technique::ColorMap,
                                    "fabricator/bowl/wall-motion", 1.0);
        moving.scale.colorMap = "blue-white-red";
        moving.scale.scaling = vis::Scaling::Symmetric;
        out.layers.push_back(moving);
    }
    if (w.wall.empty())  // the wall's lines when its motion is not drawn (they stay a dataset of the run)
        out.layers.push_back(layerOf("fabricator/bowl/wall", "Bowl wall", vis::Technique::Geometry, "fabricator/bowl/wall", 0.8));
    out.startTime = 0.0;
    out.endTime = times.back();
    out.timeScale = "simulated time over the singing mode's periods (the steady state)";
    out.bounds.extend(Vec3(-bowl.rimRadius, -bowl.rimRadius, 0.0));
    out.bounds.extend(Vec3(bowl.rimRadius, bowl.rimRadius, bowl.height));
    out.camera = "oblique";  // the wall and the water both in sight
    json q = json::array();
    q.push_back(quantity("singing mode", w.driven.n, "1", "(n, 0): 2n nodal meridians"));
    q.push_back(quantity("dry frequency", w.driven.dryFrequency, "Hz"));
    q.push_back(quantity("frequency with water", w.driven.wetFrequency, "Hz"));
    q.push_back(quantity("added modal mass / dry modal mass", w.driven.addedMass, "1"));
    q.push_back(quantity("fill depth", w.fillDepth, "m"));
    q.push_back(quantity("waterline radius", w.waterlineRadius, "m"));
    q.push_back(quantity("water mass", w.mass, "kg"));
    q.push_back(quantity("surface wavelength", w.wavelength, "m", "capillary-gravity waves at the singing frequency"));
    q.push_back(quantity("decay length", w.decayLength, "m"));
    q.push_back(quantity("rim amplitude", w.rimAmplitude, "m", rim.value() > 0.0 ? "stated" : number(fraction.value(), 3) + " of the first onset"));
    q.push_back(quantity("waterline amplitude", w.waterlineAmplitude, "m"));
    q.push_back(quantity("peak acceleration at the waterline / g", w.gamma, "1"));
    q.push_back(quantity("wave steepness k A", w.steepness, "1", "the linear model's stated limit " + number(settings.steepnessLimit, 2)));
    q.push_back(quantity("Faraday onset (rim amplitude)", w.faradayOnsetRim, "m"));
    q.push_back(quantity("steepness onset (rim amplitude)", w.steepnessOnsetRim, "m"));
    q.push_back(quantity("input power", w.powerInput, "W"));
    q.push_back(quantity("power into the waves", w.powerWaves, "W"));
    q.push_back(quantity("power in the boundary layer", w.powerBoundaryLayer, "W"));
    q.push_back(quantity("power in the wall", w.powerWall, "W"));
    out.summary = {{"title", "Spouting bowl"},
                   {"model", solver},
                   {"fidelity", "Level 2 reduced-order (Prompt 40 stage 3b)"},
                   {"quantities", q},
                   {"labels", json::array({"simulated", "regime: " + w.regime, "first onset: " + w.firstOnset})},
                   {"validity", json::array({"linear waves: k A " + number(w.steepness, 3) + " against the stated limit " + number(settings.steepnessLimit, 2)})},
                   {"withinValidity", w.steepness <= settings.steepnessLimit && w.rimAmplitude < w.faradayOnsetRim},
                   {"notCalculated",
                    json::array({"droplets, jets, wave breaking and surface fracture (Level 3: no fluid dynamics in Resonant)",
                                 "the Faraday waves' pattern above their onset (only the threshold)",
                                 "the wall's change of shape (its motion is the colour of its surface, not a deformation)"})},
                   {"assumptions", w.assumptions}};
    return out;
}

// --- the acoustic experiments ------------------------------------------------------------------------

// The slice plane: its two in-plane axes and normal.
Result<std::array<int, 3>> planeAxes(const std::string& plane)
{
    if (plane == "xz")
        return std::array<int, 3>{0, 2, 1};
    if (plane == "xy")
        return std::array<int, 3>{0, 1, 2};
    if (plane == "yz")
        return std::array<int, 3>{1, 2, 0};
    return Result<std::array<int, 3>>::failure("unknown plane '" + plane + "' (xz, xy, yz)");
}

std::vector<std::array<Vec3, 2>> targetMarks(const AssemblyTarget& t)
{
    std::vector<std::array<Vec3, 2>> s;
    for (const Vec3& x : t.positions) {
        for (int a = 0; a < 3; ++a) {
            Vec3 d = Vec3::Zero();
            d[a] = t.tolerance;
            s.push_back({x - d, x + d});
        }
        circle(s, x, t.tolerance, Vec3::UnitZ(), 16);
    }
    return s;
}

// The settings of a sculptor or assembly experiment, as runAssembly takes them.
Result<AssemblySettings> acousticSettings(MatterExperimentKind kind, const json& p, const MatterFabricatorWorkspace& workspace)
{
    using R = Result<AssemblySettings>;
    const bool sculptor = kind == MatterExperimentKind::Sculptor;
    // The targets: two patterns (the sculptor), or the workspace's target design (the assembly).
    AssemblyTarget target;
    std::optional<AssemblyTarget> reconfigured;
    if (sculptor) {
        auto from = TargetDesign::fromJson(p.value("from", json::object()));
        auto to = TargetDesign::fromJson(p.value("to", json::object()));
        if (!from || !to)
            return R::failure(!from ? "the first pattern: " + from.message() : "the second pattern: " + to.message());
        auto a = from.value().target(), b = to.value().target();
        if (!a || !b)
            return R::failure(!a ? "the first pattern: " + a.message() : "the second pattern: " + b.message());
        target = a.take();
        if (b.value().positions.size() != target.positions.size())
            return R::failure("the second pattern has " + std::to_string(b.value().positions.size()) + " positions, the first " +
                              std::to_string(target.positions.size()) + ": a reconfiguration keeps the particles");
        reconfigured = b.take();
    } else {
        const std::string id = p.value("target", std::string());
        std::optional<TargetDesign> design;
        if (const TargetDesign* t = workspace.target(id))
            design = *t;
        else if (p.contains("targetDesign")) {
            auto inline_ = TargetDesign::fromJson(p["targetDesign"]);
            if (!inline_)
                return R::failure("the target design: " + inline_.message());
            design = inline_.take();
        } else
            return R::failure(id.empty() ? "the assembly names no target design" : "the workspace has no target design '" + id + "'");
        auto t = design->target();
        if (!t)
            return R::failure("the target design '" + design->id + "': " + t.message());
        target = t.take();
        const json turn = p.value("reconfigure", json::object());
        const double angle = turn.value("angle", 0.0), scale = turn.value("scale", 1.0);
        if (angle != 0.0 || scale != 1.0) {
            auto axis = vecOf(turn.value("axis", json::array({0.0, 0.0, 1.0})), "the reconfiguration's axis");
            if (!axis || !(axis.value().norm() > 0.0))
                return R::failure("the reconfiguration needs an axis");
            reconfigured = transformedTarget(target, axis.value().normalized(), angle * kPiValue / 180.0, scale);
            reconfigured->name = target.name + ", turned " + number(angle, 3) + " degrees";
        }
    }
    // The arrays, the medium and the particle, parsed as the trapping adapter parses them (one source).
    json config = {{"arrays", p.value("arrays", json::object())},
                   {"medium", p.value("medium", std::string("air"))},
                   {"particle", p.value("particle", json::object())},
                   {"tolerance", target.tolerance}};
    config["targets"] = json::array();
    for (const Vec3& x : target.positions)
        config["targets"].push_back(vecJson(x));
    auto problem = TrappingDesignProblem::fromConfiguration(config);
    if (!problem)
        return R::failure(problem.message());
    const TrappingDesignProblem& tp = problem.value();
    AssemblySettings a;
    a.setup = tp.setup;
    a.particle = tp.particle;
    a.material = tp.material;
    a.fluid = tp.fluid;
    a.gravity = tp.gravity;
    a.target = target;
    a.reconfigured = reconfigured;
    const double lambda = a.setup.medium.soundSpeed / a.setup.frequencyHz;
    // The start: a disordered cloud the field can capture.
    const json start = p.value("start", json::object());
    Aabb box;
    for (const Vec3& x : target.positions)
        box.extend(x);
    if (reconfigured)
        for (const Vec3& x : reconfigured->positions)
            box.extend(x);
    Vec3 lower = box.min - Vec3(0.5 * lambda, 0.5 * lambda, 0.25 * lambda), upper = box.max + Vec3(0.5 * lambda, 0.5 * lambda, 0.25 * lambda);
    if (start.contains("lower")) {
        auto v = vecOf(start["lower"], "the start's lower corner");
        if (!v)
            return R::failure(v.message());
        lower = v.value();
    }
    if (start.contains("upper")) {
        auto v = vecOf(start["upper"], "the start's upper corner");
        if (!v)
            return R::failure(v.message());
        upper = v.value();
    }
    a.cloudLower = lower;
    a.cloudUpper = upper;
    a.startSeparation = start.value("separation", 0.0);
    a.startDraws = std::clamp(start.value("draws", 20), 1, 200);
    a.seed = start.value("seed", 1u);
    const json program = p.value("program", json::object());
    a.captureTime = program.value("captureTime", a.captureTime);
    a.moveTime = program.value("moveTime", a.moveTime);
    a.holdTime = program.value("holdTime", a.holdTime);
    a.reconfigureTime = program.value("reconfigureTime", a.reconfigureTime);
    a.rampDownTime = program.value("rampDownTime", a.rampDownTime);
    a.offTime = program.value("offTime", a.offTime);
    a.updateRate = program.value("updateRate", a.updateRate);
    a.framesPerSecond = std::clamp(program.value("framesPerSecond", 200), 10, 2000);
    // The region: the arrays' aperture across, up to two element radii from their planes.
    double lateral = 0.0, axial = 0.5 * (a.setup.arrays.front().centre - a.setup.arrays.back().centre).norm();
    const double halfGap = axial;
    for (const PhasedArray& arr : a.setup.arrays) {
        lateral = std::max(lateral, 0.5 * std::max(arr.rows, arr.columns) * arr.pitch);
        axial = std::min(axial, halfGap - 2.0 * arr.elementRadius);
    }
    a.regionLower = -Vec3(lateral, lateral, axial);
    a.regionUpper = Vec3(lateral, lateral, axial);
    // A stated region (VMA-1: 16 mm across, 15 mm from the centre plane) within that.
    if (const json region = p.value("region", json::object()); !region.empty()) {
        auto lo = vecOf(region.value("lower", json()), "the region's lower corner");
        auto hi = vecOf(region.value("upper", json()), "the region's upper corner");
        if (!lo || !hi)
            return R::failure(!lo ? lo.message() : hi.message());
        if ((lo.value().array() >= hi.value().array()).any() || (lo.value().array() < a.regionLower.array()).any() ||
            (hi.value().array() > a.regionUpper.array()).any())
            return R::failure("the region must be a box inside the arrays' aperture and clear of the elements (within +-" + number(lateral * 1e3) +
                              " mm across and +-" + number(axial * 1e3) + " mm along the axis)");
        a.regionLower = lo.value();
        a.regionUpper = hi.value();
    }
    if (Status st = a.validate(); !st)
        return R::failure(st.message());
    return a;
}

Result<MatterRun> runAcousticExperiment(MatterExperimentKind kind, const json& p, const MatterFabricatorWorkspace& workspace, JobContext* context)
{
    using R = Result<MatterRun>;
    const bool sculptor = kind == MatterExperimentKind::Sculptor;
    const std::string prefix = sculptor ? "fabricator/sculptor/" : "fabricator/assembly/";
    auto settings = acousticSettings(kind, p, workspace);
    if (!settings)
        return R::failure(settings.message());
    const AssemblySettings& a = settings.value();
    const AssemblyTarget& target = a.target;
    const std::optional<AssemblyTarget>& reconfigured = a.reconfigured;
    const double lambda = a.setup.medium.soundSpeed / a.setup.frequencyHz;
    auto run = runAssembly(a, context);
    if (!run)
        return R::failure(run.message());
    auto shared = std::make_shared<const AssemblyRun>(run.take());
    const AssemblyRun& r = *shared;
    MatterRun out;
    out.kind = kind;
    out.assembly = shared;
    const std::string solver = "coupling.assembly (phased arrays of point sources; Gor'kov radiation force; particle dynamics with drag and Hertz contact)";
    const std::string source = std::string(sculptor ? "sculptor" : "assembly") + " run of " + std::to_string(target.positions.size()) + " particles";
    // The particles.
    auto trajectories = particleTrajectories(r.run);
    if (!trajectories)
        return R::failure(trajectories.message());
    auto particles = std::make_shared<vis::ParticleDataset>(trajectories.take());
    particles->id = prefix + "particles";
    out.particles.push_back({prefix + "particles", particles});
    // The targets, the arrays' elements.
    out.fields.push_back({prefix + "targets", linesDataset(prefix + "targets", "targets", "the target positions and tolerances", targetMarks(target), solver, source)});
    if (reconfigured)
        out.fields.push_back({prefix + "reconfigured", linesDataset(prefix + "reconfigured", "reconfigured targets", "the reconfigured target positions",
                                                                    targetMarks(*reconfigured), solver, source)});
    std::vector<std::array<Vec3, 2>> elements;
    for (const PhasedArray& arr : a.setup.arrays)
        for (const Vec3& x : arr.elementPositions())
            circle(elements, x, arr.elementRadius, arr.facing, 12);
    out.fields.push_back({prefix + "arrays", linesDataset(prefix + "arrays", "array elements", "the arrays' elements", elements, solver, source)});
    // The field on a plane through the workspace, at evenly spaced instants of the program (the drive designed
    // at each update): the pressure amplitude, Gor'kov's potential and the radiation force on the particle.
    const json view = p.value("field", json::object());
    auto axes = planeAxes(view.value("plane", std::string("xz")));
    if (!axes)
        return R::failure(axes.message());
    const int iu = axes.value()[0], iv = axes.value()[1], in = axes.value()[2];
    const int points = std::clamp(view.value("points", 41), 11, 161);
    const int frames = std::clamp(view.value("frames", 40), 1, 400);
    vis::StructuredGrid grid;
    grid.origin = a.regionLower;
    grid.origin[in] = view.value("offset", 0.0);
    grid.axisU = Vec3::Zero();
    grid.axisV = Vec3::Zero();
    grid.axisU[iu] = a.regionUpper[iu] - a.regionLower[iu];
    grid.axisV[iv] = a.regionUpper[iv] - a.regionLower[iv];
    grid.nu = grid.nv = points;
    grid.nw = 1;
    auto model = RadiationForceModel::create(a.particle, a.fluid, a.setup.frequencyHz);
    if (!model)
        return R::failure(model.message());
    const FieldSchedule& schedule = *r.schedule;
    const double end = r.run->times.empty() ? 0.0 : r.run->times.back();
    std::vector<double> times;
    for (int k = 0; k < frames; ++k)
        times.push_back(frames == 1 ? 0.0 : end * k / (frames - 1));
    for (const auto& [name, at] : r.phases)
        times.push_back(at);
    std::sort(times.begin(), times.end());
    times.erase(std::unique(times.begin(), times.end(), [](double x, double y) { return std::abs(x - y) < 1e-12; }), times.end());
    const size_t count = grid.pointCount();
    std::vector<std::uint8_t> valid(count, 1);
    std::vector<std::vector<std::vector<double>>> pressure, potential, force;
    std::vector<double> kept;
    size_t lastField = static_cast<size_t>(-1);
    for (double t : times) {
        if (isCancelled(context))
            return R::failure("cancelled");
        const size_t index = schedule.indexAt(t);
        if (index == lastField)
            continue;  // the field did not change: the frame before shows it
        lastField = index;
        const acoustics::FieldEvaluator& field = *schedule.fields[index];
        std::vector<double> pa(count), u(count), fx(count), fy(count), fz(count);
        for (int j = 0; j < points; ++j)
            for (int i = 0; i < points; ++i) {
                const size_t k = grid.index(i, j, 0);
                const RadiationSample s = model.value().sample(field, grid.point(i, j, 0));
                if (s.nearSource)
                    valid[k] = 0;
                pa[k] = std::sqrt(2.0 * s.meanSquarePressure);
                u[k] = s.potential;
                fx[k] = s.force.x();
                fy[k] = s.force.y();
                fz[k] = s.force.z();
            }
        kept.push_back(t);
        pressure.push_back({pa});
        potential.push_back({u});
        force.push_back({fx, fy, fz});
    }
    const std::string resolution = std::to_string(points) + " x " + std::to_string(points) + " samples on the " +
                                   view.value("plane", std::string("xz")) + " plane";
    out.fields.push_back({prefix + "pressure", gridField(prefix + "pressure", "pressure amplitude",
                                                         metadataFor(solver, source, {"acoustic_pressure_amplitude", "acoustic pressure amplitude (peak)", "Pa"},
                                                                     resolution, kept.size() > 1, r.assumptions),
                                                         grid, 1, kept, pressure, valid, "inside a source's near-source limit")});
    out.fields.push_back({prefix + "potential", gridField(prefix + "potential", "Gor'kov potential",
                                                          metadataFor(solver, source, {"gorkov_potential", "Gor'kov potential of the particle", "J"},
                                                                      resolution, kept.size() > 1, r.assumptions),
                                                          grid, 1, kept, potential, valid, "inside a source's near-source limit")});
    out.fields.push_back({prefix + "force", gridField(prefix + "force", "radiation force",
                                                      metadataFor(solver, source, {"radiation_force", "acoustic radiation force on the particle", "N"},
                                                                  resolution, kept.size() > 1, r.assumptions),
                                                      grid, 3, kept, force, valid, "inside a source's near-source limit")});
    vis::Layer colour = layerOf(prefix + "pressure", "Pressure amplitude", vis::Technique::ColorMap, prefix + "pressure", 0.55);
    colour.scale.colorMap = "viridis";
    out.layers.push_back(colour);
    vis::Layer glyphs = layerOf(prefix + "force", "Radiation force", vis::Technique::Glyphs, prefix + "force", 0.9);
    glyphs.stride = std::max(1, points / 14);
    out.layers.push_back(glyphs);
    out.layers.push_back(layerOf(prefix + "arrays", "Array elements", vis::Technique::Geometry, prefix + "arrays", 0.6));
    out.layers.push_back(layerOf(prefix + "targets", "Targets", vis::Technique::Geometry, prefix + "targets"));
    if (reconfigured)
        out.layers.push_back(layerOf(prefix + "reconfigured", "Reconfigured targets", vis::Technique::Geometry, prefix + "reconfigured", 0.7));
    vis::Layer beads = layerOf(prefix + "particles", "Particles", vis::Technique::Particles, prefix + "particles");
    beads.quantity.component = "speed";
    beads.glyphScale = a.particle.radius;  // drawn at their size
    out.layers.push_back(beads);
    out.startTime = 0.0;
    out.endTime = end;
    out.marks = r.phases;
    out.timeScale = "simulated time from the start of the program";
    {
        const std::string plane = view.value("plane", std::string("xz"));
        out.camera = plane == "xy" ? "top" : plane == "yz" ? "right" : "front";  // facing the plane the field is drawn on
    }
    out.bounds.extend(a.regionLower);
    out.bounds.extend(a.regionUpper);
    // The summary.
    const AssemblyMetrics& m = r.metrics;
    json q = json::array();
    q.push_back(quantity("frequency", a.setup.frequencyHz, "Hz"));
    q.push_back(quantity("wavelength", lambda, "m"));
    q.push_back(quantity("elements", static_cast<double>(a.setup.elementCount()), "1"));
    q.push_back(quantity("particles", m.particles, "1"));
    q.push_back(quantity("placed within the tolerance", m.placed, "1", "at the end of the hold"));
    q.push_back(quantity("mean position error", m.meanError, "m"));
    q.push_back(quantity("largest position error", m.largestError, "m"));
    q.push_back(quantity("assembly time", m.assemblyTime, "s", m.assemblyTime < 0.0 ? "not assembled" : "from the start of the move"));
    q.push_back(quantity("geometric deviation", m.geometricDeviation, "m", "RMS after the best rigid alignment"));
    q.push_back(quantity("collisions", static_cast<double>(m.collisions), "1"));
    q.push_back(quantity("particles lost", m.lost, "1"));
    q.push_back(quantity("weakest trap stiffness", m.weakestStiffness, "N/m"));
    q.push_back(quantity("smallest holding ratio", m.smallestHoldingRatio, "1", "holding force / buoyant weight"));
    q.push_back(quantity("peak pressure at the targets", m.peakPressure, "Pa"));
    q.push_back(quantity("control energy", m.controlEnergy, "J", "the radiated acoustic power over the program, not the electrical input"));
    q.push_back(quantity("dissipation", m.dissipation, "J", "drag and contact"));
    if (m.reconfigured) {
        q.push_back(quantity("placed after the reconfiguration", m.reconfiguredPlaced, "1"));
        q.push_back(quantity("largest error after the reconfiguration", m.reconfiguredLargestError, "m"));
    }
    q.push_back(quantity("stability after the field is off", m.stabilityTime, "s",
                         m.stabilityTime < 0.0 ? "stays for the computed time" : "when the first particle leaves its tolerance"));
    const FabricationRecord record = fabricationRecord(r);
    out.summary = {{"title", sculptor ? "Acoustic matter sculptor" : "Three-dimensional assembly"},
                   {"model", solver},
                   {"fidelity", "Level 2 reduced-order (Prompt 40 stages 4b and 5)"},
                   {"quantities", q},
                   {"labels", json::array({"simulated", r.verdict, "structure: " + r.label, "consolidation: none modelled"})},
                   {"validity", json::array({"the radiation model was checked on every field (Gor'kov's small-particle limit, no travelling wave)"})},
                   {"withinValidity", true},
                   {"notCalculated",
                    json::array({"acoustic streaming and convection of the carrier", "transducer directivity and crosstalk (point sources)",
                                 "secondary radiation forces and hydrodynamic interaction between particles",
                                 "any consolidation: the arrangement is not bonded"})},
                   {"assumptions", r.assumptions},
                   {"record", record.toJson()}};
    return out;
}

}  // namespace

// --- kinds ----------------------------------------------------------------------------------------------

std::string_view toString(MatterExperimentKind kind)
{
    switch (kind) {
    case MatterExperimentKind::Chladni: return "chladni";
    case MatterExperimentKind::Bowl: return "bowl";
    case MatterExperimentKind::Sculptor: return "sculptor";
    case MatterExperimentKind::Assembly: return "assembly";
    }
    return "chladni";
}

std::optional<MatterExperimentKind> matterExperimentKindFromString(std::string_view text)
{
    for (MatterExperimentKind k : {MatterExperimentKind::Chladni, MatterExperimentKind::Bowl, MatterExperimentKind::Sculptor, MatterExperimentKind::Assembly})
        if (toString(k) == text)
            return k;
    return std::nullopt;
}

std::string matterExperimentTitle(MatterExperimentKind kind)
{
    switch (kind) {
    case MatterExperimentKind::Chladni: return "Chladni plate";
    case MatterExperimentKind::Bowl: return "Spouting bowl";
    case MatterExperimentKind::Sculptor: return "Acoustic matter sculptor";
    case MatterExperimentKind::Assembly: return "Three-dimensional assembly";
    }
    return {};
}

// --- target designs ----------------------------------------------------------------------------------------

Result<AssemblyTarget> TargetDesign::target() const
{
    using R = Result<AssemblyTarget>;
    if (!(tolerance > 0.0))
        return R::failure("the tolerance must be positive");
    AssemblyTarget t;
    if (kind == "line") {
        if (count < 1 || !(direction.norm() > 0.0) || !(length >= 0.0))
            return R::failure("a line needs at least one position, a direction and a non-negative length");
        const Vec3 d = direction.normalized() * (0.5 * length);
        t = count == 1 ? objectTarget(name, {centre}, tolerance) : lineTarget(centre - d, centre + d, count, tolerance);
    } else if (kind == "ring") {
        if (count < 2 || !(radius > 0.0) || !(normal.norm() > 0.0))
            return R::failure("a ring needs at least two positions, a positive radius and a normal");
        t = ringTarget(centre, radius, normal.normalized(), count, tolerance);
    } else if (kind == "square-lattice") {
        if (columns < 1 || rows < 1 || !(spacing > 0.0) || !(normal.norm() > 0.0))
            return R::failure("a square lattice needs columns, rows, a positive spacing and a normal");
        t = squareLatticeTarget(centre, spacing, columns, rows, normal.normalized(), tolerance);
    } else if (kind == "grid") {
        if (columns < 1 || rows < 1 || layers < 1 || !(spacing > 0.0))
            return R::failure("a grid needs columns, rows, layers and a positive spacing");
        t = gridTarget(centre, Vec3::Constant(spacing), columns, rows, layers, tolerance);
    } else if (kind == "object") {
        if (positions.empty())
            return R::failure("an object needs at least one position");
        t = objectTarget(name, positions, tolerance);
    } else
        return R::failure("unknown target kind '" + kind + "' (line, ring, square-lattice, grid, object)");
    if (!name.empty())
        t.name = name;
    if (Status s = t.validate(); !s)
        return R::failure(s.message());
    return t;
}

json TargetDesign::toJson() const
{
    json j = {{"id", id}, {"name", name}, {"kind", kind}, {"centre", vecJson(centre)}, {"tolerance", tolerance}};
    if (kind == "line")
        j.update({{"count", count}, {"length", length}, {"direction", vecJson(direction)}});
    else if (kind == "ring")
        j.update({{"count", count}, {"radius", radius}, {"normal", vecJson(normal)}});
    else if (kind == "square-lattice")
        j.update({{"spacing", spacing}, {"columns", columns}, {"rows", rows}, {"normal", vecJson(normal)}});
    else if (kind == "grid")
        j.update({{"spacing", spacing}, {"columns", columns}, {"rows", rows}, {"layers", layers}});
    else {
        json p = json::array();
        for (const Vec3& x : positions)
            p.push_back(vecJson(x));
        j["positions"] = p;
    }
    return j;
}

Result<TargetDesign> TargetDesign::fromJson(const json& j)
{
    using R = Result<TargetDesign>;
    if (!j.is_object())
        return R::failure("a target design is an object");
    TargetDesign t;
    t.id = j.value("id", std::string());
    t.name = j.value("name", t.id);
    t.kind = j.value("kind", t.kind);
    for (auto [key, field] : {std::pair<const char*, Vec3*>{"centre", &t.centre}, {"direction", &t.direction}, {"normal", &t.normal}})
        if (j.contains(key)) {
            auto v = vecOf(j[key], std::string("the target's ") + key);
            if (!v)
                return R::failure(v.message());
            *field = v.value();
        }
    for (auto [key, field] : {std::pair<const char*, double*>{"length", &t.length}, {"radius", &t.radius}, {"spacing", &t.spacing}, {"tolerance", &t.tolerance}}) {
        auto v = numberOf(j, key, *field, "the target");
        if (!v)
            return R::failure(v.message());
        *field = v.value();
    }
    t.count = j.value("count", t.count);
    t.columns = j.value("columns", t.columns);
    t.rows = j.value("rows", t.rows);
    t.layers = j.value("layers", t.layers);
    if (j.contains("positions")) {
        const json& list = j["positions"];
        if (!list.is_array())
            return R::failure("the target's positions are not a list");
        for (const json& x : list) {
            auto v = vecOf(x, "a target position");
            if (!v)
                return R::failure(v.message());
            t.positions.push_back(v.value());
        }
    }
    if (auto built = t.target(); !built)
        return R::failure(built.message());
    return t;
}

// --- experiments --------------------------------------------------------------------------------------------

json matterExperimentDefaults(MatterExperimentKind kind)
{
    switch (kind) {
    case MatterExperimentKind::Chladni:
        // A simply supported steel plate, 300 x 200 x 1 mm, driven at its fifth mode (2, 2): a cross.
        return {{"plate", {{"outline", "rectangle"}, {"width", 0.3}, {"height", 0.2}, {"radius", 0.15}, {"side", 0.3}, {"sides", 6},
                           {"thickness", 1e-3}, {"edge", "simply supported"}, {"centreClamp", false}, {"divisions", 10}}},
                {"material", "Steel"},
                {"drive", {{"mode", 5}, {"frequency", 0.0}, {"point", {0.075, 0.03}}, {"peakAcceleration", 60.0}, {"lossFactor", 0.01}}},
                {"grains", {{"count", 3000}, {"diameter", 3e-4}, {"density", 2650.0}, {"horizontalRatio", 1.0}, {"rim", true}, {"seed", 1}}},
                {"playback", {{"duration", 20.0}, {"frames", 40}, {"gridPoints", 121}}}};
    case MatterExperimentKind::Bowl:
        // The reference bowl (180 mm across, 75 mm deep, bell bronze) holding 40 mm of water, its (2, 0) mode
        // driven at 0.8 of the first nonlinear onset.
        return {{"bowl", {{"rimRadius", 0.09}, {"height", 0.075}, {"baseRadius", 0.025}, {"bottomThickness", 0.0035}, {"rimThickness", 0.0045},
                          {"lossFactor", 0.001}, {"elementsAlong", 24}, {"elementsAround", 64}}},
                {"material", "bell bronze"},
                {"water", {{"fillDepth", 0.04}, {"surface", "inextensible"}}},
                {"drive", {{"harmonic", 2}, {"rimAmplitude", 0.0}, {"onsetFraction", 0.8}}},
                {"playback", {{"periods", 3.0}, {"frames", 48}, {"around", 180}}}};
    case MatterExperimentKind::Sculptor:
        // The reference levitator (two opposed 6 x 6 arrays at 40 kHz, 60 mm apart) at its rated 3 Pa: three
        // expanded polystyrene beads captured into a line and reconfigured into a ring.
        return {{"arrays", {{"frequency", 40e3}, {"separation", 0.06}, {"elementsPerSide", 6}, {"pitch", 0.0105}, {"amplitude", 3.0}}},
                {"medium", "air"},
                {"particle", {{"material", "expanded polystyrene"}, {"radius", 0.5e-3}}},
                {"from", {{"id", "line"}, {"name", "line"}, {"kind", "line"}, {"centre", {0.0, 0.0, 0.0}}, {"count", 3}, {"length", 0.012},
                          {"direction", {1.0, 0.0, 0.0}}, {"tolerance", 0.5e-3}}},
                {"to", {{"id", "ring"}, {"name", "ring"}, {"kind", "ring"}, {"centre", {0.0, 0.0, 0.0}}, {"count", 3}, {"radius", 0.004},
                        {"normal", {0.0, 0.0, 1.0}}, {"tolerance", 0.5e-3}}},
                {"start", {{"seed", 1}, {"draws", 20}}},
                {"program", {{"captureTime", 0.02}, {"moveTime", 0.3}, {"holdTime", 0.1}, {"reconfigureTime", 0.2}, {"rampDownTime", 0.02},
                             {"offTime", 0.05}, {"updateRate", 1000.0}, {"framesPerSecond", 200}}},
                {"field", {{"plane", "xz"}, {"offset", 0.0}, {"points", 41}, {"frames", 40}}}};
    case MatterExperimentKind::Assembly:
        // The target design named, assembled on the reference levitator at its rated drive.
        return {{"arrays", {{"frequency", 40e3}, {"separation", 0.06}, {"elementsPerSide", 6}, {"pitch", 0.0105}, {"amplitude", 3.0}}},
                {"medium", "air"},
                {"particle", {{"material", "expanded polystyrene"}, {"radius", 0.5e-3}}},
                {"target", ""},
                {"reconfigure", {{"axis", {0.0, 0.0, 1.0}}, {"angle", 0.0}, {"scale", 1.0}}},
                {"start", {{"seed", 1}, {"draws", 20}}},
                {"program", {{"captureTime", 0.02}, {"moveTime", 0.3}, {"holdTime", 0.1}, {"reconfigureTime", 0.2}, {"rampDownTime", 0.02},
                             {"offTime", 0.05}, {"updateRate", 1000.0}, {"framesPerSecond", 200}}},
                {"field", {{"plane", "xz"}, {"offset", 0.0}, {"points", 41}, {"frames", 40}}}};
    }
    return json::object();
}

MatterExperiment defaultMatterExperiment(MatterExperimentKind kind)
{
    MatterExperiment e;
    e.id = std::string(toString(kind));
    e.name = matterExperimentTitle(kind);
    e.kind = kind;
    e.parameters = matterExperimentDefaults(kind);
    return e;
}

json MatterExperiment::effectiveParameters() const
{
    json p = matterExperimentDefaults(kind);
    p.merge_patch(parameters);
    return p;
}

json MatterExperiment::toJson() const
{
    return {{"id", id}, {"name", name}, {"kind", std::string(toString(kind))}, {"parameters", parameters}};
}

Result<MatterExperiment> MatterExperiment::fromJson(const json& j)
{
    using R = Result<MatterExperiment>;
    if (!j.is_object())
        return R::failure("an experiment is an object");
    MatterExperiment e;
    e.id = j.value("id", std::string());
    const std::string kind = j.value("kind", std::string());
    auto k = matterExperimentKindFromString(kind);
    if (!k)
        return R::failure("unknown experiment kind '" + kind + "' (chladni, bowl, sculptor, assembly)");
    e.kind = *k;
    e.name = j.value("name", matterExperimentTitle(e.kind));
    e.parameters = j.value("parameters", json::object());
    if (!e.parameters.is_object())
        return R::failure("an experiment's parameters are an object");
    return e;
}

// --- the workspace -------------------------------------------------------------------------------------------

const MatterExperiment* MatterFabricatorWorkspace::experiment(const std::string& id) const
{
    for (const MatterExperiment& e : experiments)
        if (e.id == id)
            return &e;
    return nullptr;
}

const TargetDesign* MatterFabricatorWorkspace::target(const std::string& id) const
{
    for (const TargetDesign& t : targets)
        if (t.id == id)
            return &t;
    return nullptr;
}

Status MatterFabricatorWorkspace::put(const MatterExperiment& e)
{
    if (e.id.empty())
        return Status::failure("an experiment needs an id");
    for (MatterExperiment& x : experiments)
        if (x.id == e.id) {
            x = e;
            return Status::success();
        }
    experiments.push_back(e);
    return Status::success();
}

Status MatterFabricatorWorkspace::put(const TargetDesign& t)
{
    if (t.id.empty())
        return Status::failure("a target design needs an id");
    if (auto built = t.target(); !built)
        return Status::failure(built.message());
    for (TargetDesign& x : targets)
        if (x.id == t.id) {
            x = t;
            return Status::success();
        }
    targets.push_back(t);
    return Status::success();
}

bool MatterFabricatorWorkspace::removeExperiment(const std::string& id)
{
    const auto before = experiments.size();
    experiments.erase(std::remove_if(experiments.begin(), experiments.end(), [&](const MatterExperiment& e) { return e.id == id; }), experiments.end());
    return experiments.size() != before;
}

bool MatterFabricatorWorkspace::removeTarget(const std::string& id)
{
    const auto before = targets.size();
    targets.erase(std::remove_if(targets.begin(), targets.end(), [&](const TargetDesign& t) { return t.id == id; }), targets.end());
    return targets.size() != before;
}

Status MatterFabricatorWorkspace::validate() const
{
    std::set<std::string> ids;
    for (const MatterExperiment& e : experiments) {
        if (e.id.empty() || !ids.insert("e:" + e.id).second)
            return Status::failure("experiment ids must be unique and not empty ('" + e.id + "')");
    }
    for (const TargetDesign& t : targets) {
        if (t.id.empty() || !ids.insert("t:" + t.id).second)
            return Status::failure("target design ids must be unique and not empty ('" + t.id + "')");
        if (auto built = t.target(); !built)
            return Status::failure("the target design '" + t.id + "': " + built.message());
    }
    return Status::success();
}

json MatterFabricatorWorkspace::toJson() const
{
    json e = json::array(), t = json::array();
    for (const MatterExperiment& x : experiments)
        e.push_back(x.toJson());
    for (const TargetDesign& x : targets)
        t.push_back(x.toJson());
    return {{"format", kMatterFabricatorFormat}, {"version", 1}, {"experiments", e}, {"targets", t}};
}

Result<MatterFabricatorWorkspace> MatterFabricatorWorkspace::fromJson(const json& doc)
{
    using R = Result<MatterFabricatorWorkspace>;
    if (!doc.is_object() || doc.value("format", std::string()) != kMatterFabricatorFormat)
        return R::failure("the project's matter-fabricator data has an unknown format");
    if (doc.value("version", 1) != 1)
        return R::failure("the project's matter-fabricator data has an unknown version");
    MatterFabricatorWorkspace w;
    const json experiments = doc.value("experiments", json::array());
    for (const json& e : experiments) {
        auto parsed = MatterExperiment::fromJson(e);
        if (!parsed)
            return R::failure(parsed.message());
        w.experiments.push_back(parsed.take());
    }
    const json targets = doc.value("targets", json::array());
    for (const json& t : targets) {
        auto parsed = TargetDesign::fromJson(t);
        if (!parsed)
            return R::failure(parsed.message());
        w.targets.push_back(parsed.take());
    }
    if (Status s = w.validate(); !s)
        return R::failure(s.message());
    return w;
}

Result<MatterFabricatorWorkspace> matterFabricatorWorkspaceOf(const Project& project)
{
    if (!project.extensions.contains(kMatterFabricatorExtension))
        return MatterFabricatorWorkspace{};
    return MatterFabricatorWorkspace::fromJson(project.extensions[kMatterFabricatorExtension]);
}

void storeMatterFabricatorWorkspace(Project& project, const MatterFabricatorWorkspace& workspace)
{
    if (workspace.experiments.empty() && workspace.targets.empty()) {
        project.extensions.erase(kMatterFabricatorExtension);
        return;
    }
    project.extensions[kMatterFabricatorExtension] = workspace.toJson();
}

// --- the catalog ------------------------------------------------------------------------------------------------

std::vector<std::string> matterStructuralMaterials(const Project* project)
{
    std::vector<std::string> names;
    const auto add = [&](const MaterialLibrary& library) {
        for (const Material& m : library.materials())
            if (mechanics::elasticMaterialOf(m) && std::find(names.begin(), names.end(), m.name()) == names.end())
                names.push_back(m.name());
    };
    if (project)
        add(project->materials);
    add(createExampleMaterialLibrary());
    if (std::find(names.begin(), names.end(), "bell bronze") == names.end())
        names.push_back("bell bronze");
    return names;
}

json matterFabricatorCatalog(const Project* project)
{
    json kinds = json::array();
    for (MatterExperimentKind k : {MatterExperimentKind::Chladni, MatterExperimentKind::Bowl, MatterExperimentKind::Sculptor, MatterExperimentKind::Assembly})
        kinds.push_back({{"kind", std::string(toString(k))}, {"title", matterExperimentTitle(k)}, {"defaults", matterExperimentDefaults(k)}});
    return {{"kinds", kinds},
            {"materials", matterStructuralMaterials(project)},
            {"outlines", json::array({"rectangle", "disc", "triangle", "polygon"})},
            {"edges", json::array({"free", "simply supported", "clamped"})},
            {"particleMaterials", json::array({"expanded polystyrene", "polystyrene", "silica"})},
            {"media", json::array({"air", "water"})},
            {"targetKinds", json::array({"line", "ring", "square-lattice", "grid", "object"})},
            {"planes", json::array({"xz", "xy", "yz"})}};
}

Result<std::vector<double>> chladniPlateModes(const MatterExperiment& experiment, const Project* project, int count)
{
    using R = Result<std::vector<double>>;
    if (experiment.kind != MatterExperimentKind::Chladni)
        return R::failure("only a Chladni plate has plate modes");
    auto spec = chladniSpecOf(experiment.effectiveParameters(), project);
    if (!spec)
        return R::failure(spec.message());
    auto plate = mechanics::buildPlate(spec.value().plate);
    if (!plate)
        return R::failure(plate.message());
    const auto system = mechanics::assemble(plate.value().model);
    auto modal = mechanics::solveModal(plate.value().model, system, std::clamp(count, 1, 40));
    if (!modal)
        return R::failure(modal.message());
    std::vector<double> f;
    for (const auto& m : modal.value().modes)
        if (m.frequencyHz > 1e-3)  // a free plate's rigid motions are not modes to drive
            f.push_back(m.frequencyHz);
    return f;
}

std::shared_ptr<const vis::FieldDataset> targetMarksDataset(const std::string& id, const AssemblyTarget& target)
{
    return linesDataset(id, target.name.empty() ? "targets" : target.name, "the target positions and tolerances", targetMarks(target),
                        "coupling.matter-fabricator (target design)", "target design " + target.name);
}

// --- running -----------------------------------------------------------------------------------------------------

Result<AssemblySettings> matterAssemblySettings(const MatterExperiment& experiment, const MatterFabricatorWorkspace& workspace)
{
    if (experiment.kind != MatterExperimentKind::Sculptor && experiment.kind != MatterExperimentKind::Assembly)
        return Result<AssemblySettings>::failure("only the sculptor and the assembly run the assembly model");
    return acousticSettings(experiment.kind, experiment.effectiveParameters(), workspace);
}

Result<MatterRun> runMatterExperiment(const MatterExperiment& experiment, const MatterFabricatorWorkspace& workspace, const Project* project,
                                      JobContext* context)
{
    const auto started = std::chrono::steady_clock::now();
    const json p = experiment.effectiveParameters();
    Result<MatterRun> r = Result<MatterRun>::failure("unknown experiment");
    switch (experiment.kind) {
    case MatterExperimentKind::Chladni: r = runChladniExperiment(experiment, p, project); break;
    case MatterExperimentKind::Bowl: r = runBowlExperiment(p, project, context); break;
    case MatterExperimentKind::Sculptor:
    case MatterExperimentKind::Assembly: r = runAcousticExperiment(experiment.kind, p, workspace, context); break;
    }
    if (!r)
        return Result<MatterRun>::failure(experiment.name + ": " + r.message());
    MatterRun run = r.take();
    run.experiment = experiment.id;
    run.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    run.summary["experiment"] = experiment.id;
    run.summary["kind"] = std::string(toString(experiment.kind));
    run.summary["seconds"] = run.seconds;
    for (const auto& [id, d] : run.fields)
        if (Status s = d->validate(); !s)
            return Result<MatterRun>::failure(experiment.name + ": the dataset '" + id + "': " + s.message());
    for (const auto& [id, d] : run.particles)
        if (Status s = d->validate(); !s)
            return Result<MatterRun>::failure(experiment.name + ": the dataset '" + id + "': " + s.message());
    // Each colour map keeps one range over the whole run (its smallest and largest value over every frame): a colour
    // means the same value at every time, and a colour bar of the range states what every frame shows (RES-VMF-057).
    for (vis::Layer& layer : run.layers) {
        if (layer.technique != vis::Technique::ColorMap || !layer.scale.automaticRange)
            continue;
        const auto field = std::find_if(run.fields.begin(), run.fields.end(), [&](const auto& f) { return f.first == layer.dataset; });
        if (field == run.fields.end())
            continue;
        auto range = vis::resolve(layer.scale, *field->second);
        if (!range)
            continue;
        layer.scale.automaticRange = false;
        layer.scale.minimum = range.value().minimum;
        layer.scale.maximum = range.value().maximum;
    }
    return run;
}

}  // namespace resonant::coupling
