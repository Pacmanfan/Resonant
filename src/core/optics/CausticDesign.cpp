#include "optics/CausticDesign.h"

#include "optics/ImageFile.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace resonant::optics {

using nlohmann::json;
using V2 = Eigen::Vector2d;

namespace {

Vec3 vec(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key) || !j.at(key).is_array() || j.at(key).size() != 3)
        return fallback;
    return Vec3(j.at(key)[0].get<double>(), j.at(key)[1].get<double>(), j.at(key)[2].get<double>());
}

json arr(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

struct ElementFrame {
    Vec3 center, w, up;
    double width = 0.1, height = 0.1, thickness = 0.005;
};

ElementFrame frameOf(const json& e)
{
    ElementFrame f;
    f.center = vec(e, "center", Vec3::Zero());
    f.w = vec(e, "normal", Vec3::UnitZ()).normalized();
    f.up = vec(e, "up", Vec3::UnitY());
    f.width = e.value("width", 0.1);
    f.height = e.value("height", f.width);
    f.thickness = e.value("thickness", 0.005);
    return f;
}

// The base plane of the designed face, in the frame the scene gives it.
OpticalSurface designedBase(const DesignSpec& s)
{
    const ElementFrame f = frameOf(s.element);
    const Vec3 c = s.reflective ? f.center : Vec3(f.center + 0.5 * f.thickness * f.w);
    return OpticalSurface::plane(c, f.w, f.up, f.width, f.height);
}

// The source's irradiance on the aperture's cells (n x n over the designed face), relative.
std::vector<double> sourceDensity(const OpticalSource& src, const OpticalSurface& base, int n)
{
    std::vector<double> d(std::size_t(n) * n, 1.0);
    const Vec3 axis = src.direction.normalized();
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const double x = -0.5 * base.width() + (i + 0.5) * base.width() / n, y = -0.5 * base.height() + (j + 0.5) * base.height() / n;
            const Vec3 p = base.toWorld(Vec3(x, y, 0));
            double v = 1.0;
            switch (src.kind) {
            case SourceKind::Directional:
            case SourceKind::Laser: {
                const double radius = src.kind == SourceKind::Laser ? src.waist : src.beamRadius;
                if ((src.kind == SourceKind::Laser || src.profile == "gaussian") && radius > 0) {
                    const Vec3 r = (p - src.position) - (p - src.position).dot(axis) * axis;
                    v = std::exp(-2 * r.squaredNorm() / (radius * radius));
                }
                break;
            }
            case SourceKind::Sun:
            case SourceKind::Extended:
                break;
            case SourceKind::Point:
            case SourceKind::Spotlight:
            case SourceKind::Led: {
                const Vec3 r = p - src.position;
                const double dist2 = r.squaredNorm(), cosSurface = std::abs(r.normalized().dot(base.normal()));
                const double cosAxis = r.normalized().dot(axis);
                double intensity = 1.0;
                if (src.kind == SourceKind::Point)
                    intensity = std::acos(std::clamp(cosAxis, -1.0, 1.0)) <= src.halfAngle ? 1.0 : 0.0;
                else
                    intensity = cosAxis > 0 ? std::pow(cosAxis, src.exponent) : 0.0;
                v = dist2 > 0 ? intensity * cosSurface / dist2 : 0.0;
                break;
            }
            }
            d[std::size_t(j) * n + i] = v;
        }
    return d;
}

json limitationList(const DesignResult& r)
{
    json l = json::array();
    l.push_back(geometricOpticsStatement());
    l.push_back("The transport map and the surface are computed for the source's central direction and its mean wavelength; the "
                "source's angular extent and spectrum blur the image, as the forward traces show.");
    l.push_back("The surface's normals are integrated in the least-squares sense (rms slope mismatch " +
                std::to_string(r.surface.slopeResidual) + "); the forward trace measures what the integrated surface does.");
    l.push_back(std::string("Fresnel losses") + (r.spec.reflective ? ", the coating's angle-dependent reflectance" : " and internal reflections") +
                " are not in the design model; the forward trace includes them, and the correction iterations compensate part of them.");
    l.push_back("A continuous surface cannot leave a dark cell completely dark between bright ones: the contrast reached is measured, "
                "not assumed.");
    if (r.surface.invalidNodes > 0)
        l.push_back(std::to_string(r.surface.invalidNodes) + " surface nodes could not be given the wanted normal (no " +
                    (r.spec.reflective ? std::string("reflection") : std::string("refraction")) + " sends their ray to its target point).");
    if (r.surface.limitedSlopes > 0)
        l.push_back(std::to_string(r.surface.limitedSlopes) + " node slopes were limited to the maximum slope.");
    l.push_back("Manufacturing (tolerances, tooling, polishing) is out of scope (RES-COPT-009).");
    return l;
}
}  // namespace

json DesignSettings::toJson() const
{
    return {{"fidelity", optics::toString(fidelity)},
            {"targetCells", targetCells},
            {"transportCells", transportCells},
            {"nodes", nodes},
            {"rays", rays},
            {"seed", seed},
            {"corrections", corrections},
            {"correctionGamma", correctionGamma},
            {"surfaceIterations", surfaceIterations},
            {"smoothing", smoothing},
            {"maxSlope", maxSlope},
            {"maxSag", maxSag},
            {"weights", {{"ncc", weightNcc}, {"ssim", weightSsim}, {"rmse", weightRmse}, {"efficiency", weightEfficiency}}},
            {"transport", transport.toJson()}};
}

Result<DesignSettings> DesignSettings::fromJson(const json& j)
{
    using R = Result<DesignSettings>;
    DesignSettings s;
    if (j.is_null())
        return s;
    if (!j.is_object())
        return R::failure("design settings are an object");
    if (j.contains("fidelity")) {
        auto f = fidelityFromString(j.value("fidelity", std::string()));
        if (!f)
            return R::failure("a design's fidelity is preview, standard or high");
        s.fidelity = *f;
    }
    s.targetCells = j.value("targetCells", 0);
    s.transportCells = j.value("transportCells", 0);
    s.nodes = j.value("nodes", 0);
    s.rays = j.value("rays", std::uint64_t(0));
    s.seed = j.value("seed", std::uint64_t(1));
    s.corrections = j.value("corrections", s.corrections);
    s.correctionGamma = j.value("correctionGamma", s.correctionGamma);
    s.surfaceIterations = j.value("surfaceIterations", s.surfaceIterations);
    s.smoothing = j.value("smoothing", 0.0);
    s.maxSlope = j.value("maxSlope", 0.0);
    s.maxSag = j.value("maxSag", 0.0);
    if (j.contains("weights")) {
        const json& w = j.at("weights");
        s.weightNcc = w.value("ncc", 0.0);
        s.weightSsim = w.value("ssim", 0.0);
        s.weightRmse = w.value("rmse", 0.0);
        s.weightEfficiency = w.value("efficiency", 0.0);
    }
    s.transport = TransportSettings::fromJson(j.value("transport", json::object()));
    if (s.targetCells < 0 || s.targetCells > 2048 || s.transportCells < 0 || s.transportCells > 1024 || s.nodes < 0 || s.nodes > 4097)
        return R::failure("a design's grids are 0 (the fidelity's) or up to 2048 target cells, 1024 transport cells and 4097 nodes");
    if (s.corrections < 0 || s.corrections > 20 || !(s.correctionGamma > 0 && s.correctionGamma <= 1.5))
        return R::failure("a design has 0 to 20 corrections with a gamma in (0, 1.5]");
    if (s.surfaceIterations < 1 || s.surfaceIterations > 200 || s.smoothing < 0 || s.maxSlope < 0 || s.maxSag < 0)
        return R::failure("a design's surface iterations are 1 to 200 and its smoothing and limits not negative");
    return s;
}

json DesignSpec::toJson() const
{
    json j = {{"format", "resonant.caustic-design"},
            {"version", 1},
            {"id", id},
            {"name", name},
            {"kind", reflective ? "reflective" : "refractive"},
            {"ambient", ambient},
            {"media", media},
            {"source", source.toJson()},
            {"fillElement", fillElement},
            {"element", element},
            {"target", target.toJson()},
            {"distribution", distribution},
            {"settings", settings.toJson()}};
    if (!targets.is_null()) {
        j["targets"] = targets;
        j["selected"] = selected;
    }
    return j;
}

Result<DesignSpec> DesignSpec::fromJson(const json& j, const std::string& baseDirectory)
{
    using R = Result<DesignSpec>;
    if (!j.is_object())
        return R::failure("a design is a JSON object");
    DesignSpec s;
    s.baseDirectory = baseDirectory;
    s.id = j.value("id", s.id);
    s.name = j.value("name", s.id);
    const std::string kind = j.value("kind", std::string("refractive"));
    if (kind != "refractive" && kind != "reflective")
        return R::failure("a design is refractive or reflective");
    s.reflective = kind == "reflective";
    s.ambient = j.value("ambient", s.ambient);
    s.media = j.value("media", json::array());
    auto src = OpticalSource::fromJson(j.value("source", json::object()));
    if (!src)
        return R::failure("the design's source: " + src.message());
    s.source = src.take();
    s.fillElement = j.value("fillElement", true);
    s.element = j.value("element", json::object());
    const std::string type = s.element.value("type", std::string());
    if (s.reflective ? type != "mirror" : type != "plate")
        return R::failure(s.reflective ? "a reflective design's element is a mirror" : "a refractive design's element is a plate");
    const ElementFrame f = frameOf(s.element);
    if (!(f.width > 0 && f.height > 0) || (!s.reflective && !(f.thickness > 0)) || !f.center.allFinite() || !f.w.allFinite())
        return R::failure("the design's element needs a centre, a normal, a positive width, height (and thickness)");
    auto t = OpticalTarget::fromJson(j.value("target", json::object()));
    if (!t)
        return R::failure("the design's target: " + t.message());
    s.target = t.take();
    if (s.target.surface.shape() != SurfaceShape::Plane)
        return R::failure("a design's target is a plane");
    s.distribution = j.value("distribution", json::object());
    if (j.contains("targets")) {
        // Named alternatives, one of them selected (Demonstration B's three images).
        const json& targets = j.at("targets");
        const std::string selected = j.value("selected", std::string());
        if (!targets.is_object() || !targets.contains(selected))
            return R::failure("a design's \"selected\" names one of its \"targets\"");
        s.distribution = targets.at(selected);
        s.targets = targets;
        s.selected = selected;
    }
    auto st = DesignSettings::fromJson(j.value("settings", json::object()));
    if (!st)
        return R::failure(st.message());
    s.settings = st.take();
    return s;
}

OpticalScene DesignSpec::scene(const HeightField* field) const
{
    OpticalScene sc;
    sc.id = id;
    sc.name = name;
    sc.ambient = ambient;
    sc.media = media;
    json e = element;
    e["id"] = e.value("id", std::string(reflective ? "mirror" : "lens"));
    if (reflective) {
        const ElementFrame f = frameOf(element);
        json surface = {{"shape", field ? "height-field" : "plane"}, {"center", arr(f.center)}, {"normal", arr(f.w)}, {"up", arr(f.up)},
                        {"width", f.width}, {"height", f.height}};
        if (field) {
            surface["nx"] = field->nx;
            surface["ny"] = field->ny;
            surface["heights"] = field->z;
        }
        e = {{"type", "mirror"}, {"id", e["id"]}, {"coating", element.value("coating", std::string("aluminium"))}, {"surface", surface},
             {"twoSided", false}};
    } else if (field) {
        e["front"] = {{"shape", "height-field"}, {"nx", field->nx}, {"ny", field->ny}, {"heights", field->z}};
    }
    sc.elements = json::array({e});
    sc.sources = {source};
    sc.targets = {target};
    return sc;
}

Raster irradianceRaster(const TraceResult& trace, const std::string& target)
{
    const IrradianceMap* m = trace.map(target);
    Raster r;
    if (!m)
        return r;
    r = Raster(m->nx, m->ny);
    r.v = m->power;
    return r;
}

Raster DesignResult::initialRaster() const
{
    return irradianceRaster(initialTrace, spec.target.id);
}

Raster DesignResult::finalRaster() const
{
    return irradianceRaster(finalTrace, spec.target.id);
}

double designScore(const DesignSettings& s, const ImageComparison& m, double efficiency)
{
    return s.weightNcc * m.ncc + s.weightSsim * m.ssim - s.weightRmse * m.rmse + s.weightEfficiency * efficiency;
}

Result<DesignProblem> prepareDesign(const DesignSpec& specIn)
{
    using R = Result<DesignProblem>;
    DesignProblem p;
    p.spec = specIn;
    DesignSpec& spec = p.spec;
    const DesignSettings& st = spec.settings;
    const FidelityPreset& preset = fidelityPreset(st.fidelity);

    // 1-4: the target distribution on the target's grid, the source, the element.
    const double tw = spec.target.surface.width(), th = spec.target.surface.height();
    const int cells = st.targetCells > 0 ? st.targetCells : preset.targetResolution;
    spec.target.nx = tw >= th ? cells : std::max(2, int(std::lround(cells * tw / th)));
    spec.target.ny = th >= tw ? cells : std::max(2, int(std::lround(cells * th / tw)));
    auto td = makeTargetDistribution(spec.distribution, spec.target.nx, spec.target.ny, tw, th, spec.baseDirectory);
    if (!td)
        return R::failure("the target distribution: " + td.message());
    p.target = td.take();
    p.base = designedBase(spec);
    const OpticalSurface& base = p.base;
    const ElementFrame frame = frameOf(spec.element);
    const Vec3 d0 = spec.source.direction.normalized();
    const bool collimated = spec.source.kind == SourceKind::Directional || spec.source.kind == SourceKind::Sun || spec.source.kind == SourceKind::Laser;
    if (collimated && spec.fillElement && spec.source.kind != SourceKind::Laser) {
        // The light fills the element's aperture: a rectangle across the beam whose footprint is the element.
        const Vec3 vs = (frame.up - frame.up.dot(d0) * d0).normalized(), us = vs.cross(d0);
        const Mat3 ax = base.axes();
        spec.source.position = base.center() - 0.05 * d0;
        spec.source.up = frame.up;
        spec.source.apertureShape = "rectangle";
        spec.source.apertureWidth = frame.width * std::abs(us.dot(ax.col(0)));
        spec.source.apertureHeight = frame.height * std::abs(vs.dot(ax.col(1)));
    } else if (spec.fillElement && spec.source.kind == SourceKind::Point) {
        // A point source is aimed at the element, its cone just covering the element's corners.
        const Vec3 axis = (base.center() - spec.source.position).normalized();
        double half = 0;
        for (double sx : {-0.5, 0.5})
            for (double sy : {-0.5, 0.5}) {
                const Vec3 corner = base.toWorld(Vec3(sx * base.width(), sy * base.height(), 0));
                half = std::max(half, std::acos(std::clamp((corner - spec.source.position).normalized().dot(axis), -1.0, 1.0)));
            }
        spec.source.direction = axis;
        spec.source.halfAngle = std::min(1.02 * half, 3.14159265358979323846);
    }
    const Vec3 d = spec.source.direction.normalized();
    if (spec.reflective ? d.dot(frame.w) >= 0 : d.dot(frame.w) <= 0)
        return R::failure(spec.reflective ? "the light must reach the mirror's front (its direction against the mirror's normal)"
                                          : "the light must enter the plate's back face (its direction along the plate's normal)");
    p.trace.fidelity = st.fidelity;
    p.trace.rays = st.rays;
    p.trace.seed = st.seed;
    p.trace.targetResolution = 0;

    // The media's indices at the design wavelength.
    OpticalScene initial = spec.scene(nullptr);
    initial.settings = p.trace;
    auto compiled = compile(initial);
    if (!compiled)
        return R::failure("the design's scene: " + compiled.message());
    p.wavelength = spec.source.spectrum.meanWavelength();
    const double lambda = p.wavelength;
    SurfaceGeometry& g = p.geometry;
    g.reflective = spec.reflective;
    g.base = base;
    g.target = spec.target.surface;
    g.nOut = compiled.value().media[0].index(lambda).real();
    if (!spec.reflective) {
        const OpticalBoundary* front = nullptr;
        for (const OpticalBoundary& b : compiled.value().boundaries)
            if (b.id == compiled.value().boundaries.front().element + ".front")
                front = &b;
        if (!front)
            return R::failure("the plate has no front face");
        g.nIn = compiled.value().media[std::size_t(front->back)].index(lambda).real();
        const double nOutside = compiled.value().media[std::size_t(front->front)].index(lambda).real();
        g.nOut = nOutside;
        if (collimated) {
            auto inside = refractDirection(d, -frame.w, nOutside, g.nIn);
            if (!inside)
                return R::failure("the light cannot enter the plate");
            g.direction = *inside;
        } else {
            return R::failure("a refractive design needs a collimated source (directional, sun or laser) in this version");
        }
    } else {
        g.collimated = collimated;
        g.direction = d;
        g.point = spec.source.position;
    }
    g.collimated = collimated;
    p.alignment = alignAxes(g);

    p.transportCells = st.transportCells > 0 ? st.transportCells : preset.targetResolution;
    const int nodesLong = st.nodes > 0 ? st.nodes : preset.designResolution;
    SurfaceSettings& ss = p.surface;
    ss.nodesX = frame.width >= frame.height ? nodesLong : std::max(3, int(std::lround(nodesLong * frame.width / frame.height)));
    ss.nodesY = frame.height >= frame.width ? nodesLong : std::max(3, int(std::lround(nodesLong * frame.height / frame.width)));
    ss.iterations = st.surfaceIterations;
    ss.smoothing = st.smoothing;
    ss.maxSlope = st.maxSlope;
    p.source = sourceDensity(spec.source, base, p.transportCells);
    return p;
}

Result<DesignRound> designRound(const DesignProblem& p, const Raster& distribution, const HeightField* previous,
                                const std::function<bool()>& cancelled)
{
    using R = Result<DesignRound>;
    const int n = p.transportCells;
    const Raster aligned = resampled(p.alignment.alignTarget(distribution), n, n);
    auto map = computeTransportMap(aligned.v, n, n, p.source, p.spec.settings.transport, cancelled);
    if (!map)
        return R::failure("the transport map: " + map.message());
    auto surface = constructSurface(map.value(), p.alignment, p.geometry, p.surface, previous);
    if (!surface)
        return R::failure("the surface: " + surface.message());
    DesignRound r;
    r.map = map.take();
    r.surface = surface.take();
    return r;
}

bool correctDistribution(Raster& effective, const Raster& T, const Raster& result, double gamma)
{
    double sumT = 0, sumR = 0;
    for (std::size_t c = 0; c < T.v.size(); ++c) {
        sumT += T.v[c];
        sumR += result.v[c];
    }
    if (!(sumR > 0))
        return false;
    const double eps = 0.02 * sumT / double(T.v.size());
    Raster ratio(T.nx, T.ny);
    for (std::size_t c = 0; c < T.v.size(); ++c)
        ratio.v[c] = (T.v[c] + eps) / (result.v[c] * sumT / sumR + eps);
    ratio = blurred(ratio, 0.7);
    for (std::size_t c = 0; c < T.v.size(); ++c)
        effective.v[c] *= std::pow(std::clamp(ratio.v[c], 0.25, 4.0), gamma);
    return true;
}

Result<DesignResult> runDesign(const DesignSpec& specIn, const TraceControl& control)
{
    using R = Result<DesignResult>;
    const auto start = std::chrono::steady_clock::now();
    auto prepared = prepareDesign(specIn);
    if (!prepared)
        return R::failure(prepared.message());
    const DesignProblem& problem = prepared.value();
    DesignResult out;
    out.spec = problem.spec;
    out.target = problem.target;
    out.alignment = problem.alignment;
    const DesignSpec& spec = out.spec;
    const DesignSettings& st = spec.settings;
    const double tw = spec.target.surface.width(), th = spec.target.surface.height();
    const ElementFrame frame = frameOf(spec.element);
    const SurfaceGeometry& g = problem.geometry;
    const SurfaceSettings& ss = problem.surface;
    const int n = problem.transportCells;
    const double lambda = problem.wavelength;
    const TraceSettings& ts = problem.trace;

    // Progress over the whole design: the flat element's trace and one per round, each its share.
    const double traces = double(st.corrections + 2);
    int traced = 0;
    auto traceScene = [&](const OpticalScene& sc) -> Result<TraceResult> {
        OpticalScene s = sc;
        s.settings = ts;
        auto c = compile(s);
        if (!c)
            return Result<TraceResult>::failure(c.message());
        TraceControl tc;
        tc.cancelled = control.cancelled;
        if (control.progress)
            tc.progress = [&, done = traced](double f) { control.progress((done + std::clamp(f, 0.0, 1.0)) / traces); };
        ++traced;
        TraceResult t = trace(c.value(), tc);
        if (t.cancelled)
            return Result<TraceResult>::failure("cancelled");
        return t;
    };
    auto efficiencyOf = [&](const TraceResult& t) {
        return t.ledger.incident > 0 ? (t.ledger.onTarget.count(spec.target.id) ? t.ledger.onTarget.at(spec.target.id) : 0.0) / t.ledger.incident : 0.0;
    };

    out.initialScene = spec.scene(nullptr);
    out.initialScene.settings = ts;
    auto compiled = compile(out.initialScene);
    if (!compiled)
        return R::failure("the design's scene: " + compiled.message());

    // 5-7: the flat element's forward trace.
    auto t0 = traceScene(out.initialScene);
    if (!t0)
        return R::failure(t0.message());
    out.initialTrace = t0.take();
    const Raster T = out.target.raster();
    out.initialMetrics = compareImages(out.initialRaster(), T, out.target.mask);
    out.initialEfficiency = efficiencyOf(out.initialTrace);

    // 8-11: transport, surface, forward validation, correction.
    Raster effective = T;  // the distribution handed to the transport, corrected each round
    double bestScore = -1e300;
    HeightField previous;
    for (int k = 0; k <= st.corrections; ++k) {
        if (control.cancelled && control.cancelled())
            return R::failure("cancelled");
        const auto t1 = std::chrono::steady_clock::now();
        auto round = designRound(problem, effective, k > 0 ? &previous : nullptr, control.cancelled);
        if (!round)
            return R::failure(round.message());
        previous = round.value().surface.field;
        OpticalScene sc = spec.scene(&round.value().surface.field);
        auto tr = traceScene(sc);
        if (!tr)
            return R::failure(tr.message());
        const Raster result = irradianceRaster(tr.value(), spec.target.id);
        const ImageComparison m = compareImages(result, T, out.target.mask);
        const double eff = efficiencyOf(tr.value());
        const double sc0 = designScore(st, m, eff);
        out.iterations.push_back({{"iteration", k},
                                  {"transport", round.value().map.summary()},
                                  {"surface", round.value().surface.summary()},
                                  {"metrics", m.toJson()},
                                  {"efficiency", eff},
                                  {"score", sc0},
                                  {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count()}});
        if (sc0 > bestScore) {
            bestScore = sc0;
            out.best = k;
            out.transport = std::move(round.value().map);
            out.surface = std::move(round.value().surface);
            out.finalScene = sc;
            out.finalScene.settings = ts;
            out.finalTrace = tr.take();
            out.finalMetrics = m;
            out.finalEfficiency = eff;
        }
        if (k == st.corrections)
            break;
        // Correct the distribution handed to the transport: more where the result fell short.
        if (!correctDistribution(effective, T, result, st.correctionGamma))
            break;
    }

    // 12: the report.
    const auto& ledger0 = out.initialTrace.ledger;
    const auto& ledger1 = out.finalTrace.ledger;
    const double thickness = spec.reflective ? 0.0 : frame.thickness;
    json constraints = json::object();
    constraints["maxSlope"] = {{"limit", st.maxSlope}, {"value", out.surface.maxSlope}, {"met", st.maxSlope <= 0 || out.surface.maxSlope <= st.maxSlope * 1.0001}};
    constraints["maxSag"] = {{"limit", st.maxSag}, {"value", out.surface.sag}, {"met", st.maxSag <= 0 || out.surface.sag <= st.maxSag}};
    CompiledScene finalCompiled;
    if (auto c = compile(out.finalScene))
        finalCompiled = c.take();
    out.report = {
        {"format", "resonant.design-report"},
        {"version", 1},
        {"design", spec.id},
        {"name", spec.name},
        {"kind", spec.reflective ? "reflective" : "refractive"},
        {"method",
         {{"transport", "L2 optimal transport between the source's irradiance on the aperture and the target, back-and-forth method"},
          {"surface", "normals from the vector form of " + std::string(spec.reflective ? "the law of reflection" : "Snell's law") +
                          ", least-squares (Poisson) integration alternated with the rays' exit points"},
          {"correction", "forward-validated: the distribution given to the transport is multiplied by (target / result)^" +
                             std::to_string(st.correctionGamma) + " (ratio limited to [0.25, 4], blurred 0.7 cells)"},
          {"alignment", out.alignment.toJson()},
          {"designWavelength", lambda},
          {"indices", {{"in", g.nIn}, {"out", g.nOut}}}}},
        {"target",
         {{"description", out.target.description},
          {"grid", {out.target.nx, out.target.ny}},
          {"size", {tw, th}},
          {"litFraction", out.target.litFraction()},
          {"distribution", spec.distribution}}},
        {"source", spec.source.toJson()},
        {"sourceModel", spec.source.model()},
        {"element",
         {{"initial", out.initialScene.elements.at(0)},
          {"final",
           {{"surface", spec.reflective ? "mirror" : "the plate's front (exit) face"},
            {"nodes", {out.surface.field.nx, out.surface.field.ny}},
            {"sag", out.surface.sag},
            {"maxSlope", out.surface.maxSlope},
            {"slopeResidual", out.surface.slopeResidual},
            {"baseThickness", thickness},
            {"maxThickness", thickness + out.surface.field.maxZ()}}}}},
        {"forward",
         {{"initial", {{"trace", out.initialTrace.summary(compiled.value())}, {"metrics", out.initialMetrics.toJson()}, {"efficiency", out.initialEfficiency}}},
          {"final", {{"trace", out.finalTrace.summary(finalCompiled)}, {"metrics", out.finalMetrics.toJson()}, {"efficiency", out.finalEfficiency}}}}},
        {"improvement",
         {{"ncc", {out.initialMetrics.ncc, out.finalMetrics.ncc}},
          {"ssim", {out.initialMetrics.ssim, out.finalMetrics.ssim}},
          {"rmse", {out.initialMetrics.rmse, out.finalMetrics.rmse}},
          {"maskPower", {out.initialMetrics.maskPower, out.finalMetrics.maskPower}},
          {"contrast", {out.initialMetrics.contrast, out.finalMetrics.contrast}}}},
        {"convergence", {{"iterations", out.iterations}, {"best", out.best}}},
        {"sampling",
         {{"fidelity", optics::toString(st.fidelity)},
          {"rays", out.finalTrace.rays},
          {"seed", st.seed},
          {"targetGrid", {out.target.nx, out.target.ny}},
          {"transportGrid", {n, n}},
          {"surfaceNodes", {ss.nodesX, ss.nodesY}}}},
        {"energy", {{"initial", ledger0.toJson()}, {"final", ledger1.toJson()}}},
        {"constraints", constraints},
        {"settings", st.toJson()},
        {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()}};
    out.report["limitations"] = limitationList(out);
    if (control.progress)
        control.progress(1.0);
    return out;
}

Status writeDesignOutputs(const DesignResult& r, const std::string& folder)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec)
        return Status::failure("cannot create '" + folder + "'");
    const Raster T = r.targetRaster(), R0 = r.initialRaster(), R1 = r.finalRaster();
    double sumT = 0, sum1 = 0, sum0 = 0, peak1 = 0;
    for (std::size_t k = 0; k < T.v.size(); ++k) {
        sumT += T.v[k];
        sum1 += R1.v[k];
        sum0 += R0.v[k];
    }
    // The results scaled to the target's total, shown on the target's scale; brighter cells clip.
    Raster s0 = R0, s1 = R1;
    for (std::size_t k = 0; k < T.v.size(); ++k) {
        s0.v[k] *= sum0 > 0 ? sumT / sum0 : 0.0;
        s1.v[k] *= sum1 > 0 ? sumT / sum1 : 0.0;
        peak1 = std::max(peak1, s1.v[k]);
    }
    const double white = *std::max_element(T.v.begin(), T.v.end());
    Raster heights(r.surface.field.nx, r.surface.field.ny);
    heights.v = r.surface.field.z;
    const double hmax = r.surface.field.maxZ();
    for (auto [name, status] : {std::pair<const char*, Status>{"target.png", writeGrayPng((fs::path(folder) / "target.png").string(), T, white)},
                                {"initial.png", writeGrayPng((fs::path(folder) / "initial.png").string(), s0, white)},
                                {"final.png", writeGrayPng((fs::path(folder) / "final.png").string(), s1, white)},
                                {"difference.png", writeDivergingPng((fs::path(folder) / "difference.png").string(), differenceMap(R1, T), 0.5 * white)},
                                {"surface.png", writeGrayPng((fs::path(folder) / "surface.png").string(), heights, hmax > 0 ? hmax : 1.0)}})
        if (!status)
            return Status::failure(std::string(name) + ": " + status.message());
    std::ofstream f(fs::path(folder) / "report.json");
    if (!f)
        return Status::failure("cannot write the report in '" + folder + "'");
    f << r.report.dump(1) << "\n";
    return Status::success();
}

}  // namespace resonant::optics
