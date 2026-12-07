#include "LumaStudies.h"

#include "ChoiceCatalog.h"
#include "LumaAnalysis.h"
#include "LumaConditions.h"
#include "LumaDesign.h"
#include "LumaScene.h"
#include "SimulationRecord.h"
#include "SourcePresets.h"

#include "optics/ImageMetrics.h"
#include "optics/IrradianceQuality.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticalMedium.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

namespace {

std::string fixed(double v, int digits)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.*f", digits, v);
    return b;
}

std::string materialLabel(const std::string& id)
{
    if (const Choice* c = findChoice(materialChoices(), id))
        return c->label;
    return id;
}

// The newest design's target on its grid: what every study compares with.
struct StudyTarget {
    optics::Raster target;
    std::vector<unsigned char> mask;
    double width = 0, height = 0;
    bool current = false;
};

Result<StudyTarget> studyTarget(const LumaProject& project)
{
    using R = Result<StudyTarget>;
    const json* design = latestDesign(project);
    if (!design)
        return R::failure("calculate a design first: the studies trace the designed optic and compare it with the design's target");
    auto images = designImages(project, *design);
    if (!images)
        return R::failure(images.message());
    StudyTarget t;
    t.target = optics::Raster(images.value().nx, images.value().ny);
    t.target.v = images.value().target;
    t.width = images.value().width;
    t.height = images.value().height;
    t.current = designCurrent(project, *design);
    double peak = 0;
    for (double v : t.target.v)
        peak = std::max(peak, v);
    t.mask.resize(t.target.v.size());
    for (std::size_t i = 0; i < t.target.v.size(); ++i)
        t.mask[i] = t.target.v[i] >= 0.5 * peak ? 1 : 0;
    return t;
}

struct Traced {
    optics::Raster picture;
    optics::ImageComparison metrics;
    double efficiency = 0, shift = 0;
};

// The project (its optic as it is) traced with `change` applied to its scene, compared with the target.
Result<Traced> traceAgainst(const LumaProject& project, const StudyTarget& t, const std::string& quality,
                            const std::function<void(optics::OpticalScene&)>& change, const std::function<bool()>& cancelled,
                            const std::function<void(double)>& progress)
{
    using R = Result<Traced>;
    SceneOptions so;
    so.quality = quality;
    so.resolution = std::min(1024, int(std::ceil(1.5 * std::max(t.target.nx, t.target.ny))));
    auto built = buildScene(project, so);
    if (!built)
        return R::failure(built.message());
    BuiltScene& b = built.value();
    if (change)
        change(b.scene);
    auto compiled = optics::compile(b.scene);
    if (!compiled)
        return R::failure(compiled.message());
    optics::TraceControl tc;
    tc.cancelled = cancelled;
    tc.progress = progress;
    const optics::TraceResult r = optics::trace(compiled.value(), tc);
    if (r.cancelled)
        return R::failure("cancelled");
    const optics::IrradianceMap* map = r.map("screen");
    if (!map || map->cells() == 0)
        return R::failure("no irradiance on the projection surface");
    const ScreenImage screen = screenImageOf(b, *map);
    Traced out;
    out.picture = imageRegion(screen, t.target.nx, t.target.ny);
    out.metrics = optics::compareImages(out.picture, t.target, t.mask);
    const optics::IrradianceQuality q = optics::assessIrradiance(out.picture, t.target, t.mask);
    out.shift = std::hypot(q.shiftX * screen.imageWidth / t.target.nx, q.shiftY * screen.imageHeight / t.target.ny);
    double inImage = 0;
    const double cell = screen.imageWidth / t.target.nx * screen.imageHeight / t.target.ny;
    for (double v : out.picture.v)
        inImage += v * cell;
    out.efficiency = r.ledger.incident > 0 ? inImage / r.ledger.incident : 0.0;
    return out;
}

bool collimated(const LumaProject& p) { return p.light.preset == "sunlight" || p.light.preset == "laser"; }

}  // namespace

// --- Sweeps -------------------------------------------------------------------------------------

std::vector<SweepParameter> sweepParameters(const LumaProject& project)
{
    std::vector<SweepParameter> out;
    const double d = project.projection.distance;
    out.push_back({"distance", "Projection distance", "m", 1.0, 0.7 * d, 1.3 * d, d, false,
                   "The projection surface moved nearer or further; the picture is compared over the same rectangle, so this shows how far "
                   "the picture stays sharp (its depth of focus)."});
    if (project.light.preset == "sunlight") {
        const double tilt = project.light.parameters.value("tilt", 0.0);
        const double deg = M_PI / 180.0;
        out.push_back({"light-angle", "Sun's angle", "°", deg, tilt - 10 * deg, tilt + 10 * deg, tilt, false,
                       "The sunlight's angle changed (the sun moving in the sky, or the optic turned): the picture slides and changes."});
    }
    if (project.light.preset == "laser") {
        const double lambda = project.light.parameters.value("wavelength", 532e-9);
        out.push_back({"wavelength", "Laser wavelength", "nm", 1e-9, 450e-9, 650e-9, lambda, false,
                       "Another laser colour: the material's refractive index changes with the wavelength, so the picture scales and "
                       "blurs. A mirror reflects every colour alike."});
    }
    if (!isReflective(project))
        out.push_back({"material", "Optic material", "", 1.0, 0, 0, 0, true,
                       "The same shape made in another material: a different refractive index bends the light more or less, so the picture "
                       "grows or shrinks and blurs."});
    return out;
}

std::vector<double> sweepValues(double from, double to, int steps)
{
    std::vector<double> v;
    steps = std::clamp(steps, 1, 24);
    for (int k = 0; k < steps; ++k)
        v.push_back(steps == 1 ? from : from + (to - from) * k / (steps - 1));
    return v;
}

json SweepResult::toJson() const
{
    json pts = json::array();
    for (const SweepPoint& p : points)
        pts.push_back({{"value", p.value}, {"label", p.label}, {"ncc", p.ncc}, {"ssim", p.ssim}, {"efficiency", p.efficiency}, {"shift", p.shift}});
    return {{"parameter", {{"id", parameter.id}, {"label", parameter.label}, {"unit", parameter.unit}, {"current", parameter.current}}},
            {"quality", quality},
            {"grid", {target.nx, target.ny}},
            {"image", {width, height}},
            {"points", pts},
            {"notes", notes}};
}

Result<SweepResult> runSweep(const LumaProject& project, const std::string& parameter, const std::vector<double>& values,
                             const std::vector<std::string>& materials, const std::string& quality, const StudyControl& control)
{
    using R = Result<SweepResult>;
    const std::vector<SweepParameter> params = sweepParameters(project);
    const auto found = std::find_if(params.begin(), params.end(), [&](const SweepParameter& p) { return p.id == parameter; });
    if (found == params.end())
        return R::failure("'" + parameter + "' cannot be swept for this project (" + [&] {
                   std::string ids;
                   for (const SweepParameter& p : params)
                       ids += (ids.empty() ? "" : ", ") + p.id;
                   return ids;
               }() + ")");
    if (std::find(qualityLevels().begin(), qualityLevels().end(), quality) == qualityLevels().end())
        return R::failure("unknown quality '" + quality + "'");
    const std::size_t count = found->categorical ? materials.size() : values.size();
    if (count == 0 || count > 24)
        return R::failure("a sweep has 1 to 24 points");
    auto target = studyTarget(project);
    if (!target)
        return R::failure(target.message());
    const StudyTarget& t = target.value();

    SweepResult out;
    out.parameter = *found;
    out.quality = quality;
    out.target = t.target;
    out.width = t.width;
    out.height = t.height;
    if (!t.current)
        out.notes.push_back("The settings changed after the newest design was calculated: the sweep traces the designed optic as it is.");
    LumaProject base = conditionProject(project, 0);
    for (std::size_t k = 0; k < count; ++k) {
        if (control.cancelled && control.cancelled())
            return R::failure("cancelled");
        LumaProject p = base;
        SweepPoint point;
        if (parameter == "distance") {
            point.value = values[k];
            if (!(point.value >= 0.01 && point.value <= 100.0))
                return R::failure("a projection distance from 0.01 to 100 m");
            p.projection.distance = point.value;
            point.label = fixed(point.value, 3) + " m";
        } else if (parameter == "light-angle" || parameter == "wavelength") {
            point.value = values[k];
            p.light.parameters[parameter == "light-angle" ? "tilt" : "wavelength"] = point.value;
            point.label = parameter == "light-angle" ? fixed(point.value * 180.0 / M_PI, 1) + "°" : fixed(point.value * 1e9, 0) + " nm";
        } else {  // material
            const std::string& id = materials[k];
            const Choice* c = findChoice(materialChoices(), id);
            if (!c || c->group != "transparent")
                return R::failure("'" + id + "' is not a clear material");
            p.design.material = id;
            if (p.assembly.contains("components") && !p.assembly["components"].empty())
                p.assembly["components"][0]["material"] = id;
            point.label = materialLabel(id);
        }
        if (control.progress)
            control.progress(double(k) / count, "Tracing " + out.parameter.label + " " + point.label);
        auto traced = traceAgainst(p, t, quality, {}, control.cancelled, [&](double f) {
            if (control.progress)
                control.progress((k + std::clamp(f, 0.0, 1.0)) / count, "Tracing " + out.parameter.label + " " + point.label);
        });
        if (!traced)
            return R::failure(point.label + ": " + traced.message());
        point.ncc = traced.value().metrics.ncc;
        point.ssim = traced.value().metrics.ssim;
        point.efficiency = traced.value().efficiency;
        point.shift = traced.value().shift;
        point.picture = std::move(traced.value().picture);
        out.points.push_back(std::move(point));
    }
    out.notes.push_back("Each point is a forward simulation of the designed optic by the optical engine at " + quality +
                        " quality, compared with the design's target (geometric optics: no diffraction or interference).");
    if (control.progress)
        control.progress(1.0, "Done");
    return out;
}

// --- Robustness ---------------------------------------------------------------------------------

json RobustnessResult::toJson() const
{
    json list = json::array();
    for (const RobustnessCase& c : cases)
        list.push_back({{"id", c.id}, {"label", c.label}, {"group", c.group}, {"ncc", c.ncc}, {"efficiency", c.efficiency},
                        {"shift", c.shift}, {"drop", c.drop}, {"rating", c.rating}});
    return {{"quality", quality}, {"nominalNcc", nominalNcc}, {"nominalEfficiency", nominalEfficiency}, {"cases", list},
            {"worstDrop", worstDrop}, {"worst", worst}, {"verdict", verdict}, {"summary", summary}};
}

Result<RobustnessResult> robustnessAnalysis(const LumaProject& project, const std::string& quality, const StudyControl& control)
{
    using R = Result<RobustnessResult>;
    if (std::find(qualityLevels().begin(), qualityLevels().end(), quality) == qualityLevels().end())
        return R::failure("unknown quality '" + quality + "'");
    auto target = studyTarget(project);
    if (!target)
        return R::failure(target.message());
    const StudyTarget& t = target.value();
    const LumaProject base = conditionProject(project, 0);
    auto assembly = optics::OpticalAssembly::fromJson(base.assembly);
    if (!assembly || assembly.value().components.empty())
        return R::failure("the project has no optic to study");
    const optics::AssemblyComponent& optic = assembly.value().components.front();
    const bool mirror = optic.kind == "mirror";

    using SceneChange = std::function<void(optics::OpticalScene&)>;
    using OpticChange = std::function<bool(optics::AssemblyComponent&)>;  // false: not applicable
    struct Case {
        std::string id, label, group;
        OpticChange optic;
        SceneChange scene;
    };
    std::vector<Case> cases;
    const double deg = M_PI / 180.0;
    auto turnLight = [](double angle, Vec3 axis) -> SceneChange {
        return [angle, axis](optics::OpticalScene& s) {
            const Eigen::AngleAxisd turn(angle, axis);
            s.sources.front().direction = (turn * s.sources.front().direction).normalized();
            s.sources.front().up = (turn * s.sources.front().up).normalized();
        };
    };
    if (collimated(base)) {
        cases.push_back({"light-left", "The light turned 0.5° to one side", "light", {}, turnLight(0.5 * deg, Vec3::UnitY())});
        cases.push_back({"light-right", "The light turned 0.5° to the other side", "light", {}, turnLight(-0.5 * deg, Vec3::UnitY())});
        cases.push_back({"light-up", "The light turned 0.5° upwards", "light", {}, turnLight(0.5 * deg, Vec3::UnitX())});
    } else {
        cases.push_back({"light-moved", "The lamp moved 2 mm sideways", "light", {},
                         [](optics::OpticalScene& s) { s.sources.front().position += Vec3(0.002, 0, 0); }});
    }
    for (const auto& [id, label, factor] : {std::tuple{"distance-nearer", "The projection surface 5 % nearer", 0.95},
                                            std::tuple{"distance-further", "The projection surface 5 % further", 1.05}}) {
        cases.push_back({id, label, "placement", {}, [factor = factor](optics::OpticalScene& s) {
                             optics::OpticalTarget& screen = s.targets.front();
                             const optics::OpticalSurface& f = screen.surface;
                             screen.surface = f.shape() == optics::SurfaceShape::Plane
                                                  ? optics::OpticalSurface::plane(f.center() * factor, f.normal(), f.up(), f.width(), f.height())
                                                  : f;
                         }});
    }
    cases.push_back({"optic-tilted", "The optic tilted 0.5°", "placement",
                     [deg](optics::AssemblyComponent& c) {
                         const Eigen::AngleAxisd turn(0.5 * deg, Vec3::UnitX());
                         c.axis = (turn * c.axis).normalized();
                         c.up = (turn * c.up).normalized();
                         return true;
                     },
                     {}});
    cases.push_back({"optic-moved", "The optic moved 1 mm sideways", "placement",
                     [](optics::AssemblyComponent& c) {
                         c.position += Vec3(0.001, 0, 0);
                         return true;
                     },
                     {}});
    auto shaped = [mirror](optics::AssemblyComponent& c) -> optics::AssemblyFace& { return mirror ? c.front : c.back; };
    for (const auto& [id, label, factor] : {std::tuple{"relief-shallower", "The relief 3 % shallower", 0.97},
                                            std::tuple{"relief-deeper", "The relief 3 % deeper", 1.03}}) {
        cases.push_back({id, label, "manufacture",
                         [shaped, factor = factor](optics::AssemblyComponent& c) {
                             optics::AssemblyFace& f = shaped(c);
                             if (f.shape != "height-field" || f.field.z.empty())
                                 return false;
                             const double z0 = f.field.minZ();
                             for (double& z : f.field.z)
                                 z = z0 + factor * (z - z0);
                             return true;
                         },
                         {}});
    }
    cases.push_back({"ripple", "A 2 µm ripple of 5 mm period (tool marks)", "manufacture",
                     [shaped](optics::AssemblyComponent& c) {
                         optics::AssemblyFace& f = shaped(c);
                         if (f.shape != "height-field" || f.field.z.empty() || f.field.nx < 2)
                             return false;
                         const double dx = f.field.width / (f.field.nx - 1);
                         for (int j = 0; j < f.field.ny; ++j)
                             for (int i = 0; i < f.field.nx; ++i)
                                 f.field.z[std::size_t(j) * f.field.nx + i] += 2e-6 * std::sin(2.0 * M_PI * (-0.5 * f.field.width + i * dx) / 5e-3);
                         return true;
                     },
                     {}});
    if (!mirror) {
        auto medium = projectMedium(base);
        if (medium) {
            const double n = medium.value().index(550e-9).real() + 0.01;
            const double k = medium.value().index(550e-9).imag();
            const std::string id = optic.material;
            cases.push_back({"index-higher", "The refractive index 0.01 higher", "material", {}, [n, k, id](optics::OpticalScene& s) {
                                 json media = json::array();
                                 for (const json& m : s.media)
                                     if (m.value("id", std::string()) != id)
                                         media.push_back(m);
                                 media.push_back({{"id", id}, {"n", n}, {"k", k}});
                                 s.media = media;
                             }});
        }
    }

    RobustnessResult out;
    out.quality = quality;
    const double steps = double(cases.size() + 1);
    auto report = [&](double f, const std::string& stage) {
        if (control.progress)
            control.progress(std::clamp(f, 0.0, 1.0), stage);
    };
    auto nominal = traceAgainst(base, t, quality, {}, control.cancelled, [&](double f) { report(f / steps, "Tracing the optic as designed"); });
    if (!nominal)
        return R::failure(nominal.message());
    out.nominalNcc = nominal.value().metrics.ncc;
    out.nominalEfficiency = nominal.value().efficiency;
    for (std::size_t k = 0; k < cases.size(); ++k) {
        if (control.cancelled && control.cancelled())
            return R::failure("cancelled");
        const Case& c = cases[k];
        LumaProject p = base;
        if (c.optic) {
            optics::OpticalAssembly a = assembly.value();
            if (!c.optic(a.components.front()))
                continue;
            if (Status s = a.validate(); !s)
                return R::failure(c.label + ": " + s.message());
            p.assembly = a.toJson();
        }
        auto traced = traceAgainst(p, t, quality, c.scene, control.cancelled,
                                   [&](double f) { report((k + 1 + f) / steps, "Tracing: " + c.label); });
        if (!traced)
            return R::failure(c.label + ": " + traced.message());
        RobustnessCase rc;
        rc.id = c.id;
        rc.label = c.label;
        rc.group = c.group;
        rc.ncc = traced.value().metrics.ncc;
        rc.efficiency = traced.value().efficiency;
        rc.shift = traced.value().shift;
        rc.drop = out.nominalNcc - rc.ncc;
        rc.rating = rc.drop <= 0.05 ? "good" : rc.drop <= 0.15 ? "fair" : "poor";
        if (out.cases.empty() || rc.drop > out.worstDrop) {
            out.worstDrop = rc.drop;
            out.worst = rc.label;
        }
        out.cases.push_back(rc);
    }
    out.verdict = out.worstDrop <= 0.05 ? "good" : out.worstDrop <= 0.15 ? "fair" : "poor";
    out.summary = out.verdict == "good"
                      ? "The optic tolerates every change traced: the similarity falls by at most " + fixed(std::max(0.0, out.worstDrop), 2) + "."
                      : "The most sensitive change: " + out.worst + " (the similarity falls by " + fixed(out.worstDrop, 2) + ", from " +
                            fixed(out.nominalNcc, 2) + ").";
    if (!t.current)
        out.summary += " The settings changed after the newest design: the designed optic is traced as it is.";
    report(1.0, "Done");
    return out;
}

// --- Colour -------------------------------------------------------------------------------------

json ColourStudy::toJson() const
{
    json channels = json::array();
    for (const optics::ChromaticChannel& c : chromatic.channels)
        channels.push_back({{"wavelength", c.wavelength},
                            {"index", c.index},
                            {"ncc", c.toTarget.ncc},
                            {"efficiency", c.efficiency},
                            {"radius", c.radius},
                            {"scale", c.scale},
                            {"centroid", {c.centroid.x(), c.centroid.y()}}});
    return {{"material", material},
            {"channels", channels},
            {"reference", chromatic.reference},
            {"lateralColour", chromatic.lateralColour},
            {"predictedLateralColour", chromatic.predictedLateralColour},
            {"centroidSpread", chromatic.centroidSpread},
            {"blur", chromatic.blur},
            {"abbe", chromatic.abbe},
            {"whiteNcc", chromatic.whiteToTarget.ncc},
            {"whiteEfficiency", chromatic.whiteEfficiency},
            {"image", {width, height}},
            {"notes", notes}};
}

Result<ColourStudy> colourAnalysis(const LumaProject& project, const std::string& quality, const StudyControl& control)
{
    using R = Result<ColourStudy>;
    const json* design = latestDesign(project);
    if (!design)
        return R::failure("calculate a design first: the colour analysis traces the designed optic");
    if (!designCurrent(project, *design))
        return R::failure("the settings changed after the newest design: calculate it again before analysing its colour");
    const LumaProject base = conditionProject(project, 0);
    DesignOptions o;
    o.quality = quality;
    auto task = designTask(base, o);
    if (!task)
        return R::failure(task.message());
    auto prepared = optics::prepareDesign(task.value().spec);
    if (!prepared)
        return R::failure(prepared.message());
    auto assembly = optics::OpticalAssembly::fromJson(project.assembly);
    if (!assembly || assembly.value().components.empty())
        return R::failure("the project has no designed optic");
    const optics::AssemblyComponent& c = assembly.value().components.front();
    const optics::AssemblyFace& face = c.kind == "mirror" ? c.front : c.back;
    if (face.shape != "height-field")
        return R::failure("the optic has no designed surface");

    // The design as the engine's chromatic analysis reads it: its spec, target and final scene
    // (the designed face in the design's own frame).
    optics::DesignResult d;
    d.spec = prepared.value().spec;
    d.target = prepared.value().target;
    d.alignment = prepared.value().alignment;
    d.finalScene = d.spec.scene(&face.field);
    d.finalScene.settings = prepared.value().trace;

    optics::ChromaticSettings settings;
    settings.trace = prepared.value().trace;
    settings.bands = quality == "preview" ? 8 : 16;
    optics::TraceControl tc;
    tc.cancelled = control.cancelled;
    tc.progress = [&](double f) {
        if (control.progress)
            control.progress(std::clamp(f, 0.0, 1.0), "Tracing the designed optic at 630, 532 and 450 nm and under white light");
    };
    auto chroma = optics::analyseChromatic(d, settings, tc);
    if (!chroma)
        return R::failure(chroma.message());
    ColourStudy out;
    out.chromatic = chroma.take();
    out.target = d.targetRaster();
    out.width = d.spec.target.surface.width();
    out.height = d.spec.target.surface.height();
    out.material = c.material;
    if (c.kind == "mirror")
        out.notes.push_back("A mirror reflects every colour by the same law: its colours differ only by the coating's reflectance.");
    else if (c.material == kCustomMaterial)
        out.notes.push_back("Your own material has one refractive index at every wavelength: the colours fall together (no dispersion is "
                            "modelled for it).");
    else
        out.notes.push_back("The refractive index of " + materialLabel(c.material) +
                            " falls from blue to red, so the red picture is bent less than the blue one: the difference is the lateral colour.");
    out.notes.push_back("Each colour is a forward simulation of the designed optic by the optical engine (geometric optics); the white "
                        "picture is traced under a 5778 K (sunlight) spectrum from 380 to 780 nm.");
    if (control.progress)
        control.progress(1.0, "Done");
    return out;
}

}  // namespace lumaforge
