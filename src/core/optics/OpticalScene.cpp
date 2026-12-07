#include "optics/OpticalScene.h"

#include "materials/Material.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

namespace resonant::optics {

using nlohmann::json;

namespace {
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

Vec3 vec(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key))
        return fallback;
    const json& a = j.at(key);
    if (!a.is_array() || a.size() != 3 || !a[0].is_number() || !a[1].is_number() || !a[2].is_number())
        return Vec3::Constant(kNaN);
    return Vec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>());
}

// A face of a plate: flat, or a height field measured along the face's outward normal.
Result<HeightField> faceField(const json& face, double width, double height)
{
    using R = Result<HeightField>;
    const std::string shape = face.is_object() ? face.value("shape", std::string("flat")) : std::string("flat");
    if (shape == "flat")
        return HeightField::flat(2, 2, width, height);
    if (shape != "height-field")
        return R::failure("a plate face is flat or a height-field");
    HeightField f;
    f.nx = face.value("nx", 2);
    f.ny = face.value("ny", 2);
    f.width = width;
    f.height = height;
    if (f.nx < 2 || f.ny < 2 || f.nx > 4097 || f.ny > 4097)
        return R::failure("a plate face's height field has 2 to 4097 nodes per side");
    f.z = face.value("heights", std::vector<double>());
    if (f.z.empty())
        f.z.assign(std::size_t(f.nx) * f.ny, 0.0);
    if (f.z.size() != std::size_t(f.nx) * f.ny)
        return R::failure("a plate face's heights must number nx * ny");
    for (double z : f.z)
        if (!std::isfinite(z))
            return R::failure("a plate face's heights must be finite");
    return f;
}

// Where a face meets an edge wall, in the wall's local (x, y): the face's nodes along that edge,
// so that Catmull-Rom between them is the face's own edge curve (Catmull-Rom reads the same
// either way along a row of nodes).
std::vector<double> edgeProfile(const HeightField& f, const OpticalSurface& face, const OpticalSurface& wall)
{
    const Mat3& a = face.axes();
    const Vec3 n = wall.normal();
    const bool alongY = std::abs(a.col(0).dot(n)) > std::abs(a.col(1).dot(n));  // the edge is at x = +-width/2
    const int count = alongY ? f.ny : f.nx;
    std::vector<std::pair<double, double>> s;
    for (int m = 0; m < count; ++m) {
        double x, y;
        if (alongY) {
            x = (a.col(0).dot(n) > 0 ? 0.5 : -0.5) * f.width;
            y = -0.5 * f.height + f.height * m / (count - 1);
        } else {
            x = -0.5 * f.width + f.width * m / (count - 1);
            y = (a.col(1).dot(n) > 0 ? 0.5 : -0.5) * f.height;
        }
        const Vec3 p = wall.toLocal(face.toWorld(Vec3(x, y, f.at(x, y))));
        s.push_back({p.x(), p.y()});
    }
    if (s.front().first > s.back().first)
        std::reverse(s.begin(), s.end());
    std::vector<double> h;
    for (const auto& q : s)
        h.push_back(q.second);
    return h;
}

bool isFlat(const HeightField& f)
{
    return std::all_of(f.z.begin(), f.z.end(), [](double z) { return z == 0.0; });
}
}  // namespace

// --- targets ----------------------------------------------------------------------------------

int OpticalTarget::cell(const SurfaceHit& hit) const
{
    if (surface.shape() == SurfaceShape::Mesh)
        return hit.triangle;
    const double fx = (hit.x + 0.5 * surface.width()) / surface.width();
    const double fy = (hit.y + 0.5 * surface.height()) / surface.height();
    if (!(fx >= 0 && fx <= 1 && fy >= 0 && fy <= 1))
        return -1;
    const int i = std::min(int(fx * nx), nx - 1), j = std::min(int(fy * ny), ny - 1);
    return j * nx + i;
}

std::vector<double> OpticalTarget::cellAreas() const
{
    if (surface.shape() == SurfaceShape::Mesh)
        return surface.triangleAreas();
    std::vector<double> a(std::size_t(nx) * ny, 0.0);
    const double w = surface.width(), h = surface.height();
    const double dx = w / nx, dy = h / ny;
    const bool flatRect = surface.shape() == SurfaceShape::Plane && surface.aperture() == "rectangle";
    if (flatRect) {
        std::fill(a.begin(), a.end(), dx * dy);
        return a;
    }
    // Integrate the surface element over each cell (sub-samples): dA = dx dy / (n . w), within
    // the aperture.
    constexpr int s = 6;
    const Vec3 w3 = surface.normal();
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            double sum = 0;
            for (int b = 0; b < s; ++b)
                for (int c = 0; c < s; ++c) {
                    const double x = -0.5 * w + (i + (c + 0.5) / s) * dx, y = -0.5 * h + (j + (b + 0.5) / s) * dy;
                    if (!surface.inside(x, y))
                        continue;
                    const double cosine = std::abs(surface.normalAt(x, y).dot(w3));
                    sum += cosine > 1e-6 ? 1.0 / cosine : 1e6;
                }
            a[std::size_t(j) * nx + i] = sum * dx * dy / (s * s);
        }
    return a;
}

json OpticalTarget::toJson() const
{
    json b = json::array();
    for (const auto& [lo, hi] : bands)
        b.push_back({lo, hi});
    json j = {{"id", id}, {"name", name}, {"surface", surface.toJson()}, {"absorbs", absorbs}, {"bands", b}};
    if (surface.shape() != SurfaceShape::Mesh) {
        j["nx"] = nx;
        j["ny"] = ny;
    }
    return j;
}

Result<OpticalTarget> OpticalTarget::fromJson(const json& j)
{
    using R = Result<OpticalTarget>;
    if (!j.is_object())
        return R::failure("a target is an object");
    OpticalTarget t;
    t.id = j.value("id", std::string("screen"));
    t.name = j.value("name", t.id);
    if (j.contains("surface")) {
        auto s = OpticalSurface::fromJson(j.at("surface"));
        if (!s)
            return R::failure("target '" + t.id + "': " + s.message());
        t.surface = s.take();
    }
    t.absorbs = j.value("absorbs", true);
    t.nx = j.value("nx", t.nx);
    t.ny = j.value("ny", j.value("nx", t.ny));
    if (t.surface.shape() == SurfaceShape::Mesh) {
        t.nx = int(t.surface.triangleCount());
        t.ny = 1;
    } else if (t.nx < 1 || t.ny < 1 || t.nx > 4096 || t.ny > 4096) {
        return R::failure("target '" + t.id + "': the grid has 1 to 4096 cells per side");
    }
    for (const json& b : j.value("bands", json::array())) {
        if (!b.is_array() || b.size() != 2 || !(b[0].get<double>() < b[1].get<double>()))
            return R::failure("target '" + t.id + "': a band is [lowest, highest] wavelength (m)");
        t.bands.push_back({b[0].get<double>(), b[1].get<double>()});
    }
    return t;
}

// --- settings ---------------------------------------------------------------------------------

std::uint64_t TraceSettings::effectiveRays() const
{
    return rays > 0 ? rays : fidelityPreset(fidelity).rays;
}

std::uint64_t TraceSettings::effectivePaths() const
{
    return recordPaths > 0 ? recordPaths : fidelityPreset(fidelity).recordedPaths;
}

json TraceSettings::toJson() const
{
    return {{"fidelity", toString(fidelity)}, {"rays", rays},         {"seed", seed},
            {"maxDepth", maxDepth},           {"minRelativePower", minRelativePower}, {"recordPaths", recordPaths},
            {"bilinearDeposit", bilinearDeposit}, {"threads", threads}, {"targetResolution", targetResolution}};
}

Result<TraceSettings> TraceSettings::fromJson(const json& j)
{
    using R = Result<TraceSettings>;
    TraceSettings s;
    if (!j.is_object())
        return R::failure("the settings are an object");
    if (j.contains("fidelity")) {
        const auto f = fidelityFromString(j.value("fidelity", std::string()));
        if (!f)
            return R::failure("the fidelity is preview, standard or high");
        s.fidelity = *f;
    }
    s.rays = j.value("rays", std::uint64_t(0));
    s.seed = j.value("seed", std::uint64_t(1));
    s.maxDepth = j.value("maxDepth", s.maxDepth);
    s.minRelativePower = j.value("minRelativePower", s.minRelativePower);
    s.recordPaths = j.value("recordPaths", std::uint64_t(0));
    s.bilinearDeposit = j.value("bilinearDeposit", false);
    s.threads = j.value("threads", 0);
    s.targetResolution = j.value("targetResolution", 0);
    if (s.rays > 2000000000ull)
        return R::failure("at most 2e9 rays per trace");
    if (s.maxDepth < 1 || s.maxDepth > 1000)
        return R::failure("the depth limit is 1 to 1000 interface events");
    if (!(s.minRelativePower >= 0 && s.minRelativePower < 1))
        return R::failure("the truncation threshold is in [0, 1)");
    if (s.targetResolution < 0 || s.targetResolution > 4096)
        return R::failure("the target resolution is 0 (each target's own) to 4096");
    return s;
}

// --- scene ------------------------------------------------------------------------------------

json OpticalScene::toJson() const
{
    json src = json::array(), tgt = json::array();
    for (const OpticalSource& s : sources)
        src.push_back(s.toJson());
    for (const OpticalTarget& t : targets)
        tgt.push_back(t.toJson());
    json out = {{"format", "resonant.optical-scene"},
            {"version", 1},
            {"id", id},
            {"name", name},
            {"ambient", ambient},
            {"media", media},
            {"elements", elements},
            {"sources", src},
            {"targets", tgt},
            {"settings", settings.toJson()}};
    if (!volumes.empty()) {
        json v = json::array();
        for (const OpticalVolume& vol : volumes)
            v.push_back(vol.toJson());
        out["volumes"] = v;
    }
    if (!probes.empty()) {
        json p = json::array();
        for (const OpticalProbe& probe : probes)
            p.push_back(probe.toJson());
        out["probes"] = p;
    }
    return out;
}

Result<OpticalScene> OpticalScene::fromJson(const json& j)
{
    using R = Result<OpticalScene>;
    if (!j.is_object())
        return R::failure("an optical scene is a JSON object");
    if (j.contains("format") && j.value("format", std::string()) != "resonant.optical-scene")
        return R::failure("not a resonant.optical-scene document");
    if (j.value("version", 1) != 1)
        return R::failure("unsupported optical scene version (this build reads version 1)");
    OpticalScene s;
    s.id = j.value("id", s.id);
    s.name = j.value("name", s.id);
    s.ambient = j.value("ambient", s.ambient);
    s.media = j.value("media", json::array());
    s.elements = j.value("elements", json::array());
    if (!s.media.is_array() || !s.elements.is_array())
        return R::failure("media and elements are arrays");
    for (const json& e : j.value("sources", json::array())) {
        auto src = OpticalSource::fromJson(e);
        if (!src)
            return R::failure(src.message());
        s.sources.push_back(src.take());
    }
    for (const json& e : j.value("targets", json::array())) {
        auto t = OpticalTarget::fromJson(e);
        if (!t)
            return R::failure(t.message());
        s.targets.push_back(t.take());
    }
    for (const json& e : j.value("volumes", json::array())) {
        auto v = OpticalVolume::fromJson(e);
        if (!v)
            return R::failure(v.message());
        s.volumes.push_back(v.take());
    }
    for (const json& e : j.value("probes", json::array())) {
        auto p = OpticalProbe::fromJson(e);
        if (!p)
            return R::failure(p.message());
        s.probes.push_back(p.take());
    }
    if (j.contains("settings")) {
        auto st = TraceSettings::fromJson(j.at("settings"));
        if (!st)
            return R::failure(st.message());
        s.settings = st.take();
    }
    return s;
}

int CompiledScene::medium(const std::string& id) const
{
    for (std::size_t i = 0; i < mediumIds.size(); ++i)
        if (mediumIds[i] == id)
            return int(i);
    return -1;
}

OpticalBoundary* CompiledScene::boundary(const std::string& id)
{
    for (OpticalBoundary& b : boundaries)
        if (b.id == id)
            return &b;
    return nullptr;
}

Result<CompiledScene> compile(const OpticalScene& scene, const MaterialLibrary* library)
{
    using R = Result<CompiledScene>;
    CompiledScene c;
    c.sources = scene.sources;
    c.targets = scene.targets;
    c.volumes = scene.volumes;
    c.probes = scene.probes;
    c.settings = scene.settings;
    if (c.sources.empty())
        return R::failure("the scene has no light source");

    // Media: named on first use.
    std::map<std::string, json> declared;
    for (const json& m : scene.media) {
        if (!m.is_object() || !m.contains("id"))
            return R::failure("a medium is {\"id\": .., and \"reference\", \"material\" or \"n\"}");
        declared[m.at("id").get<std::string>()] = m;
    }
    std::string error;
    auto mediumIndex = [&](const std::string& id) -> int {
        if (const int k = c.medium(id); k >= 0)
            return k;
        Result<OpticalMedium> m = Result<OpticalMedium>::failure("");
        if (const auto d = declared.find(id); d != declared.end()) {
            const json& def = d->second;
            if (def.contains("reference")) {
                m = OpticalMedium::fromReference(def.at("reference").get<std::string>());
            } else if (def.contains("material")) {
                const Material* mat = library ? library->find(Id(def.at("material").get<std::string>()))
                                              : nullptr;
                if (!mat && library)
                    mat = library->findByName(def.at("material").get<std::string>());
                if (!mat)
                    m = Result<OpticalMedium>::failure("medium '" + id + "': no such library material");
                else
                    m = OpticalMedium::fromMaterial(*mat);
            } else if (def.contains("n")) {
                m = OpticalMedium::constant(id, def.value("n", 1.0), def.value("k", 0.0));
            } else {
                m = Result<OpticalMedium>::failure("medium '" + id + "' names no reference, material or n");
            }
        } else if (id == "vacuum") {
            m = OpticalMedium::vacuum();
        } else {
            m = OpticalMedium::fromReference(id);
        }
        if (!m) {
            error = m.message().empty() ? "unknown medium '" + id + "'" : m.message();
            return -1;
        }
        c.media.push_back(m.take());
        c.mediumIds.push_back(id);
        return int(c.media.size()) - 1;
    };
    if (mediumIndex(scene.ambient) != 0)
        return R::failure("the ambient medium: " + error);

    std::set<std::string> ids;
    auto addBoundary = [&](OpticalBoundary b) { c.boundaries.push_back(std::move(b)); };
    for (const json& e : scene.elements) {
        if (!e.is_object())
            return R::failure("an element is an object");
        const std::string type = e.value("type", std::string());
        const std::string id = e.value("id", type + "-" + std::to_string(ids.size() + 1));
        if (!ids.insert(id).second)
            return R::failure("two elements are named '" + id + "'");
        const std::string around = e.value("surrounding", scene.ambient);
        const int outside = mediumIndex(around);
        if (outside < 0)
            return R::failure("element '" + id + "': " + error);
        if (type == "plate") {
            const int inside = mediumIndex(e.value("medium", std::string("pmma")));
            if (inside < 0)
                return R::failure("element '" + id + "': " + error);
            const Vec3 center = vec(e, "center", Vec3::Zero()), normal = vec(e, "normal", Vec3::UnitZ()), up = vec(e, "up", Vec3::UnitY());
            const double width = e.value("width", 0.1), height = e.value("height", width), t = e.value("thickness", 0.01);
            if (!center.allFinite() || !normal.allFinite() || !up.allFinite() || normal.norm() < 1e-12)
                return R::failure("plate '" + id + "': it needs a finite centre, normal and up vector");
            if (!(width > 0 && height > 0 && t > 0))
                return R::failure("plate '" + id + "': it needs a positive width, height and thickness");
            auto ff = faceField(e.value("front", json::object()), width, height);
            if (!ff)
                return R::failure("plate '" + id + "': " + ff.message());
            auto bf = faceField(e.value("back", json::object()), width, height);
            if (!bf)
                return R::failure("plate '" + id + "': " + bf.message());
            HeightField front = ff.take(), back = bf.take();
            if (t + front.minZ() + back.minZ() <= 0)
                return R::failure("plate '" + id + "': its faces cross (thickness + lowest heights <= 0)");
            const Vec3 w = normal.normalized();
            OpticalBoundary b;
            b.element = id;
            b.front = outside;
            b.back = inside;
            b.id = id + ".front";
            b.surface = isFlat(front) ? OpticalSurface::plane(center + 0.5 * t * w, w, up, width, height)
                                      : OpticalSurface::heightField(center + 0.5 * t * w, w, up, front);
            const Mat3 frontAxes = b.surface.axes();
            const OpticalSurface frontFace = b.surface;
            addBoundary(b);
            b.id = id + ".back";
            b.surface = isFlat(back) ? OpticalSurface::plane(center - 0.5 * t * w, -w, up, width, height)
                                     : OpticalSurface::heightField(center - 0.5 * t * w, -w, up, back);
            const OpticalSurface backFace = b.surface;
            addBoundary(b);
            // Four flat edges, each a rectangle spanning both faces' bounds (no crack where a face
            // rises between its nodes above its highest node), clipped to the curves where the
            // faces meet it (no wall standing above a face that is lower at the edge).
            const double top = 0.5 * t + std::max(0.0, front.upperBound()), bottom = -0.5 * t - std::max(0.0, back.upperBound());
            const Vec3 u = frontAxes.col(0), v = frontAxes.col(1);
            const Vec3 mid = center + 0.5 * (top + bottom) * w;
            const double span = top - bottom;
            const struct {
                const char* name;
                Vec3 n;
                double offset, length;
            } edges[] = {{".edge+u", u, 0.5 * width, height}, {".edge-u", -u, 0.5 * width, height},
                         {".edge+v", v, 0.5 * height, width}, {".edge-v", -v, 0.5 * height, width}};
            for (const auto& edge : edges) {
                b.id = id + edge.name;
                b.surface = OpticalSurface::plane(mid + edge.offset * edge.n, edge.n, w, edge.length, span);
                if (!isFlat(front) || !isFlat(back))
                    b.surface.setProfile(edgeProfile(front, frontFace, b.surface), edgeProfile(back, backFace, b.surface));
                addBoundary(b);
            }
        } else if (type == "lens") {
            const int inside = mediumIndex(e.value("medium", std::string("n-bk7")));
            if (inside < 0)
                return R::failure("element '" + id + "': " + error);
            const Vec3 center = vec(e, "center", Vec3::Zero()), axis = vec(e, "axis", Vec3::UnitZ()), up = vec(e, "up", Vec3::UnitY());
            const double d = e.value("diameter", 0.025), t = e.value("thickness", 0.005);
            const double r1 = e.value("frontRadius", 0.0), r2 = e.value("backRadius", 0.0);
            if (!center.allFinite() || !axis.allFinite() || axis.norm() < 1e-12 || !(d > 0 && t > 0))
                return R::failure("lens '" + id + "': it needs a centre, an axis, a positive diameter and thickness");
            auto sag = [&](double r) { return r == 0.0 ? 0.0 : (r > 0 ? 1 : -1) * (std::abs(r) - std::sqrt(std::max(r * r - 0.25 * d * d, 0.0))); };
            if ((r1 != 0 && std::abs(r1) < 0.5 * d) || (r2 != 0 && std::abs(r2) < 0.5 * d))
                return R::failure("lens '" + id + "': a face's radius is smaller than the half-diameter");
            if (t - sag(r1) - sag(r2) <= 0)
                return R::failure("lens '" + id + "': its faces meet inside the aperture (edge thickness <= 0)");
            const Vec3 w = axis.normalized();
            OpticalBoundary b;
            b.element = id;
            b.front = outside;
            b.back = inside;
            b.id = id + ".front";
            b.surface = r1 == 0.0 ? OpticalSurface::plane(center + 0.5 * t * w, w, up, d, d, "disc")
                                  : OpticalSurface::sphere(center + 0.5 * t * w, w, up, -r1, d, d, "disc");
            addBoundary(b);
            b.id = id + ".back";
            b.surface = r2 == 0.0 ? OpticalSurface::plane(center - 0.5 * t * w, -w, up, d, d, "disc")
                                  : OpticalSurface::sphere(center - 0.5 * t * w, -w, up, -r2, d, d, "disc");
            addBoundary(b);
        } else if (type == "mirror" || type == "absorber" || type == "surface") {
            if (!e.contains("surface"))
                return R::failure("element '" + id + "' needs a surface");
            auto s = OpticalSurface::fromJson(e.at("surface"));
            if (!s)
                return R::failure("element '" + id + "': " + s.message());
            OpticalBoundary b;
            b.id = id;
            b.element = id;
            b.surface = s.take();
            if (type == "surface") {
                b.front = mediumIndex(e.value("front", scene.ambient));
                b.back = b.front >= 0 ? mediumIndex(e.value("back", scene.ambient)) : -1;
                if (b.front < 0 || b.back < 0)
                    return R::failure("element '" + id + "': " + error);
            } else {
                b.front = b.back = outside;
                b.kind = type;
                if (type == "mirror") {
                    b.coating = mediumIndex(e.value("coating", std::string("aluminium")));
                    if (b.coating < 0)
                        return R::failure("element '" + id + "': " + error);
                    b.twoSided = e.value("twoSided", false);
                }
            }
            addBoundary(b);
        } else {
            return R::failure("element '" + id + "': unknown type '" + type + "' (plate, lens, mirror, surface, absorber)");
        }
    }
    for (const OpticalTarget& t : c.targets)
        if (!ids.insert(t.id).second)
            return R::failure("a target and an element share the name '" + t.id + "'");
    for (const OpticalVolume& v : c.volumes)
        if (!ids.insert(v.id).second)
            return R::failure("the name '" + v.id + "' is used twice (volumes, targets and elements)");
    for (const OpticalProbe& p : c.probes)
        if (!ids.insert(p.id).second)
            return R::failure("the name '" + p.id + "' is used twice (probes, volumes, targets and elements)");
    if (c.settings.targetResolution > 0)
        for (OpticalTarget& t : c.targets)
            if (t.surface.shape() != SurfaceShape::Mesh)
                t.nx = t.ny = c.settings.targetResolution;

    // The scene's size: the box around every element, target and source.
    Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
    auto grow = [&](const Vec3& p, double r) {
        lo = lo.cwiseMin(p - Vec3::Constant(r));
        hi = hi.cwiseMax(p + Vec3::Constant(r));
    };
    for (const OpticalBoundary& b : c.boundaries)
        grow(b.surface.center(), 0.5 * std::hypot(b.surface.width(), b.surface.height()));
    for (const OpticalTarget& t : c.targets)
        grow(t.surface.center(), 0.5 * std::hypot(t.surface.width(), t.surface.height()));
    for (const OpticalSource& s : c.sources)
        grow(s.position, 0.5 * std::hypot(s.apertureWidth, s.apertureHeight));
    for (const OpticalVolume& v : c.volumes)
        grow(v.center, 0.5 * v.size.norm());
    for (const OpticalProbe& p : c.probes)
        grow(p.position, p.radius);
    c.extent = std::max((hi - lo).norm(), 1e-3);
    return c;
}

}  // namespace resonant::optics
