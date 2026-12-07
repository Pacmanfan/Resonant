#include "LumaDesign.h"

#include "ChoiceCatalog.h"
#include "DesignWorkflow.h"
#include "LumaConditions.h"
#include "SourcePresets.h"
#include "TargetPipeline.h"

#include "foundation/Id.h"
#include "foundation/Time.h"
#include "laboratory/Sha256.h"
#include "optics/ImageMetrics.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticsFidelity.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

static_assert(std::endian::native == std::endian::little, "the package's .f64 grids are little-endian");

namespace {

double advancedNumber(const json& advanced, const char* key, double fallback)
{
    const auto it = advanced.find(key);
    return it != advanced.end() && it->is_number() ? it->get<double>() : fallback;
}

std::string designFiles(const std::string& id, const char* name)
{
    return "designs/" + id + "/" + name;
}

std::string bytesOf(const std::vector<double>& v)
{
    std::string s(v.size() * sizeof(double), '\0');
    std::memcpy(s.data(), v.data(), s.size());
    return s;
}

std::vector<double> doublesOf(const std::string& bytes)
{
    std::vector<double> v(bytes.size() / sizeof(double));
    std::memcpy(v.data(), bytes.data(), v.size() * sizeof(double));
    return v;
}

std::string materialName(const std::string& id)
{
    if (id == kCustomMaterial)
        return "your own material";
    for (const auto& m : optics::referenceOpticalMaterials())
        if (m.id == id)
            return m.name;
    return id;
}

bool collimatedKind(optics::SourceKind k)
{
    return k == optics::SourceKind::Sun || k == optics::SourceKind::Directional || k == optics::SourceKind::Laser;
}

json arr(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

// The method of this version: the engine's caustic design.
class TransportDesignMethod final : public DesignMethod {
public:
    std::string id() const override { return "transport"; }
    std::string name() const override { return "Optimal-transport caustic design"; }
    std::string description() const override
    {
        return "Maps the light arriving on the optic onto the target by L2 optimal transport, shapes the surface whose normals realise "
               "that mapping (Snell's law or the law of reflection, least-squares integration with optional smoothing and a slope "
               "limit), then corrects the mapping in rounds, each checked by a forward simulation, and keeps the round the goal "
               "rates best. Built on the shared optical engine's round API (CausticDesign: prepareDesign, designRound, "
               "correctDistribution, designScore).";
    }
    std::string unsupported(const DesignTask& p) const override
    {
        if (p.conditions.size() >= 2)
            return "it designs an optic for one light condition (the multi-condition method designs for several)";
        if (p.spec.target.surface.shape() != optics::SurfaceShape::Plane)
            return "the transport design aims at a flat projection surface";
        if (p.spec.source.kind == optics::SourceKind::Extended)
            return "light from every direction cannot be mapped onto a target";
        if (!p.spec.reflective && !collimatedKind(p.spec.source.kind))
            return "the refractive transport design needs parallel light (sunlight, a laser or a collimated beam)";
        return {};
    }
    Result<optics::DesignResult> solve(const DesignTask& task, const optics::TraceControl& control, const DesignRoundCallback& onRound) const override;
};

// The rounds on the engine's round API: the flat element's trace, then per round the transport
// and surface (designRound), the forward trace of that surface, its score (designScore), and the
// correction of the distribution for the next round (correctDistribution). The best round is the
// design. Every number comes from the engine's tracer.
Result<optics::DesignResult> TransportDesignMethod::solve(const DesignTask& task, const optics::TraceControl& control,
                                                          const DesignRoundCallback& onRound) const
{
    using R = Result<optics::DesignResult>;
    const auto start = std::chrono::steady_clock::now();
    auto prepared = optics::prepareDesign(task.spec);
    if (!prepared)
        return R::failure(prepared.message());
    const optics::DesignProblem& problem = prepared.value();
    optics::DesignResult out;
    out.spec = problem.spec;
    out.target = problem.target;
    out.alignment = problem.alignment;
    const optics::DesignSpec& spec = out.spec;
    const optics::DesignSettings& st = spec.settings;
    const double traces = double(st.corrections + 2);
    int traced = 0;
    auto cancelled = [&] { return control.cancelled && control.cancelled(); };
    auto traceScene = [&](const optics::OpticalScene& scene) -> Result<optics::TraceResult> {
        optics::OpticalScene s = scene;
        s.settings = problem.trace;
        auto c = optics::compile(s);
        if (!c)
            return Result<optics::TraceResult>::failure(c.message());
        optics::TraceControl tc;
        tc.cancelled = control.cancelled;
        if (control.progress)
            tc.progress = [&, done = traced](double f) { control.progress((done + std::clamp(f, 0.0, 1.0)) / traces); };
        ++traced;
        optics::TraceResult t = optics::trace(c.value(), tc);
        if (t.cancelled)
            return Result<optics::TraceResult>::failure("cancelled");
        return t;
    };
    auto efficiencyOf = [&](const optics::TraceResult& t) {
        const auto it = t.ledger.onTarget.find(spec.target.id);
        return t.ledger.incident > 0 && it != t.ledger.onTarget.end() ? it->second / t.ledger.incident : 0.0;
    };

    out.initialScene = spec.scene(nullptr);
    out.initialScene.settings = problem.trace;
    auto initialCompiled = optics::compile(out.initialScene);
    if (!initialCompiled)
        return R::failure("the design's scene: " + initialCompiled.message());
    auto t0 = traceScene(out.initialScene);
    if (!t0)
        return R::failure(t0.message());
    out.initialTrace = t0.take();
    const optics::Raster T = out.target.raster();
    out.initialMetrics = optics::compareImages(out.initialRaster(), T, out.target.mask);
    out.initialEfficiency = efficiencyOf(out.initialTrace);

    optics::Raster effective = T;
    double bestScore = -1e300;
    optics::HeightField previous;
    for (int k = 0; k <= st.corrections; ++k) {
        if (cancelled())
            return R::failure("cancelled");
        const auto t1 = std::chrono::steady_clock::now();
        auto round = optics::designRound(problem, effective, k > 0 ? &previous : nullptr, control.cancelled);
        if (!round)
            return R::failure(round.message());
        previous = round.value().surface.field;
        optics::OpticalScene scene = spec.scene(&round.value().surface.field);
        auto traced_ = traceScene(scene);
        if (!traced_)
            return R::failure(traced_.message());
        const optics::Raster result = optics::irradianceRaster(traced_.value(), spec.target.id);
        const optics::ImageComparison m = optics::compareImages(result, T, out.target.mask);
        const double eff = efficiencyOf(traced_.value());
        const double score = optics::designScore(st, m, eff);
        out.iterations.push_back({{"iteration", k},
                                  {"transport", round.value().map.summary()},
                                  {"surface", round.value().surface.summary()},
                                  {"metrics", m.toJson()},
                                  {"efficiency", eff},
                                  {"score", score},
                                  {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count()}});
        const bool best = score > bestScore;
        if (onRound) {
            DesignRoundPreview preview;
            preview.round = k + 1;
            preview.rounds = st.corrections + 1;
            preview.field = round.value().surface.field;
            preview.target = T;
            preview.result = result;
            preview.width = spec.target.surface.width();
            preview.height = spec.target.surface.height();
            preview.metrics = m;
            preview.efficiency = eff;
            preview.best = best;
            onRound(preview);
        }
        if (best) {
            bestScore = score;
            out.best = k;
            out.transport = round.value().map;
            out.surface = round.value().surface;
            out.finalScene = scene;
            out.finalScene.settings = problem.trace;
            out.finalTrace = traced_.take();
            out.finalMetrics = m;
            out.finalEfficiency = eff;
        }
        if (k == st.corrections || !optics::correctDistribution(effective, T, result, st.correctionGamma))
            break;
    }

    // The solver's report.
    optics::CompiledScene finalCompiled;
    if (auto c = optics::compile(out.finalScene))
        finalCompiled = c.take();
    const double thickness = spec.reflective ? 0.0 : spec.element.value("thickness", 0.0);
    json constraints = {
        {"maxSlope", {{"limit", st.maxSlope}, {"value", out.surface.maxSlope}, {"met", st.maxSlope <= 0 || out.surface.maxSlope <= st.maxSlope * 1.0001}}},
        {"maxSag", {{"limit", st.maxSag}, {"value", out.surface.sag}, {"met", st.maxSag <= 0 || out.surface.sag <= st.maxSag}}}};
    json limitations = json::array();
    if (out.surface.limitedSlopes > 0)
        limitations.push_back(std::to_string(out.surface.limitedSlopes) + " of the surface's normals were limited to the maximum slope, so "
                              "those parts send their light short of where the target wants it.");
    if (!constraints["maxSag"]["met"].get<bool>())
        limitations.push_back("The surface's relief exceeds the relief limit; it is reported, not enforced.");
    if (out.surface.invalidNodes > 0)
        limitations.push_back(std::to_string(out.surface.invalidNodes) + " surface nodes had no valid normal and were filled from their neighbours.");
    out.report = {
        {"format", "lumaforge.design-report"},
        {"version", 1},
        {"design", spec.id},
        {"name", spec.name},
        {"kind", spec.reflective ? "reflective" : "refractive"},
        {"method",
         {{"id", id()},
          {"name", name()},
          {"transport", "L2 optimal transport between the source's irradiance on the aperture and the target (the engine's TransportMap)"},
          {"surface", "normals from the vector form of " + std::string(spec.reflective ? "the law of reflection" : "Snell's law") +
                          ", least-squares integration (the engine's SurfaceDesign)"},
          {"correction", "forward-validated: the distribution given to the transport is multiplied by (target / result)^" +
                             std::to_string(st.correctionGamma) + " between rounds (the engine's correctDistribution)"},
          {"alignment", out.alignment.toJson()},
          {"designWavelength", problem.wavelength}}},
        {"target",
         {{"description", out.target.description},
          {"grid", {out.target.nx, out.target.ny}},
          {"size", {spec.target.surface.width(), spec.target.surface.height()}},
          {"litFraction", out.target.litFraction()}}},
        {"source", spec.source.toJson()},
        {"sourceModel", spec.source.model()},
        {"element",
         {{"initial", out.initialScene.elements.empty() ? json::object() : out.initialScene.elements.at(0)},
          {"final",
           {{"nodes", {out.surface.field.nx, out.surface.field.ny}},
            {"sag", out.surface.sag},
            {"maxSlope", out.surface.maxSlope},
            {"slopeResidual", out.surface.slopeResidual},
            {"baseThickness", thickness},
            {"maxThickness", thickness + out.surface.field.maxZ()}}}}},
        {"forward",
         {{"initial", {{"trace", out.initialTrace.summary(initialCompiled.value())}, {"metrics", out.initialMetrics.toJson()}, {"efficiency", out.initialEfficiency}}},
          {"final", {{"trace", out.finalTrace.summary(finalCompiled)}, {"metrics", out.finalMetrics.toJson()}, {"efficiency", out.finalEfficiency}}}}},
        {"convergence", {{"iterations", out.iterations}, {"best", out.best}}},
        {"sampling",
         {{"fidelity", optics::toString(st.fidelity)},
          {"rays", out.finalTrace.rays},
          {"seed", st.seed},
          {"targetGrid", {out.target.nx, out.target.ny}},
          {"transportGrid", {problem.transportCells, problem.transportCells}},
          {"surfaceNodes", {problem.surface.nodesX, problem.surface.nodesY}}}},
        {"energy", {{"initial", out.initialTrace.ledger.toJson()}, {"final", out.finalTrace.ledger.toJson()}}},
        {"constraints", constraints},
        {"settings", st.toJson()},
        {"limitations", limitations},
        {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()}};
    if (control.progress)
        control.progress(1.0);
    return out;
}

// One optic for several illumination conditions: the shared engine's multi-condition design
// (optics/MultiConditionDesign). The aperture is divided into bands, one per condition; every
// round designs each band for its condition and traces the one assembled element under every
// condition. Returned as the project's own condition's design result (its trace, target and the
// shared surface); the report holds every condition's outcome and the separation matrix.
class MultiConditionDesignMethod final : public DesignMethod {
public:
    std::string id() const override { return "multi-condition"; }
    std::string name() const override { return "Shared-aperture design for several lights"; }
    std::string description() const override
    {
        return "Designs one optic that shows a different picture under each light condition: the aperture is shared in bands, each "
               "band is shaped by optimal transport for its own light, and every round traces the one assembled surface under every "
               "condition and corrects the bands jointly. The pictures separate because each light direction sends its band's light "
               "into the window; built on the shared optical engine's multi-condition design (MultiConditionDesign).";
    }
    std::string unsupported(const DesignTask& p) const override
    {
        if (p.conditions.size() < 2 || p.conditionSpecs.size() != p.conditions.size())
            return "it designs one optic for several light conditions; this design has one";
        if (p.spec.target.surface.shape() != optics::SurfaceShape::Plane)
            return "the multi-condition design aims at a flat projection surface";
        for (const optics::DesignSpec& d : p.conditionSpecs) {
            if (d.source.kind == optics::SourceKind::Extended)
                return "light from every direction cannot be mapped onto a target";
            if (!d.reflective && !collimatedKind(d.source.kind))
                return "the refractive multi-condition design needs parallel light (sunlight, a laser or a collimated beam)";
        }
        return {};
    }
    Result<optics::DesignResult> solve(const DesignTask& task, const optics::TraceControl& control, const DesignRoundCallback&) const override
    {
        using R = Result<optics::DesignResult>;
        const auto start = std::chrono::steady_clock::now();
        optics::MultiConditionSpec spec;
        spec.id = "lumaforge-multi-condition";
        spec.name = task.spec.name;
        spec.conditions = task.conditions;
        spec.designs = task.conditionSpecs;
        spec.axis = "auto";
        spec.joint = true;
        spec.sweepSteps = 0;  // the transitions are a study of their own (not needed for the design)
        spec.sweepWide = 0;
        auto mc = optics::runMultiConditionDesign(spec, control);
        if (!mc)
            return R::failure(mc.message());
        const optics::MultiConditionResult& m = mc.value();
        auto prepared = optics::prepareDesign(task.spec);
        if (!prepared)
            return R::failure(prepared.message());
        optics::DesignResult out;
        out.spec = prepared.value().spec;
        out.target = m.conditions.front().target;
        out.alignment = prepared.value().alignment;
        out.finalScene = m.conditions.front().scene;
        out.finalTrace = m.conditions.front().trace;
        out.finalMetrics = m.conditions.front().metrics;
        out.finalEfficiency = m.conditions.front().efficiency;
        // The unshaped element under the project's own light: the starting point the analysis compares with.
        out.initialScene = out.spec.scene(nullptr);
        out.initialScene.settings = prepared.value().trace;
        auto flat = optics::compile(out.initialScene);
        if (!flat)
            return R::failure("the design's scene: " + flat.message());
        optics::TraceControl tc;
        tc.cancelled = control.cancelled;
        out.initialTrace = optics::trace(flat.value(), tc);
        if (out.initialTrace.cancelled)
            return R::failure("cancelled");
        out.initialMetrics = optics::compareImages(out.initialRaster(), out.target.raster(), out.target.mask);
        const auto onTarget = out.initialTrace.ledger.onTarget.find(out.spec.target.id);
        out.initialEfficiency = out.initialTrace.ledger.incident > 0 && onTarget != out.initialTrace.ledger.onTarget.end()
                                    ? onTarget->second / out.initialTrace.ledger.incident
                                    : 0.0;
        out.surface.field = m.field;
        out.surface.sag = m.sag;
        out.surface.maxSlope = m.maxSlope;
        out.best = m.best;
        for (const nlohmann::json& r : m.rounds) {
            const nlohmann::json first = r.value("conditions", nlohmann::json::array()).empty() ? nlohmann::json::object()
                                                                                                 : r["conditions"][0];
            out.iterations.push_back({{"iteration", r.value("round", 0)},
                                      {"metrics", first.value("metrics", nlohmann::json::object())},
                                      {"efficiency", first.value("efficiency", 0.0)},
                                      {"score", r.value("score", 0.0)},
                                      {"seconds", r.value("seconds", 0.0)},
                                      {"conditions", r.value("conditions", nlohmann::json::array())}});
        }
        out.report = m.report;
        out.report["separation"] = m.separation;
        out.report["targetSimilarity"] = m.targetSimilarity;
        out.report["seamStep"] = m.seamStep;
        out.report["seconds"] = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        out.report["sampling"] = {{"fidelity", optics::toString(task.spec.settings.fidelity)},
                                  {"rays", out.finalTrace.rays},
                                  {"seed", task.spec.settings.seed},
                                  {"targetGrid", {out.target.nx, out.target.ny}}};
        return out;
    }
};

int defaultCorrections(const std::string& quality)
{
    return quality == "preview" ? 1 : (quality == "validation" ? 3 : 2);
}

}  // namespace

const std::vector<const DesignMethod*>& designMethods()
{
    static const TransportDesignMethod transport;
    static const MultiConditionDesignMethod multiCondition;
    static const std::vector<const DesignMethod*> list = {&transport, &multiCondition};
    return list;
}

const DesignMethod* findDesignMethod(const std::string& id)
{
    for (const DesignMethod* m : designMethods())
        if (m->id() == id)
            return m;
    return nullptr;
}

json designMethodsJson()
{
    json list = json::array();
    for (const DesignMethod* m : designMethods())
        list.push_back({{"id", m->id()}, {"name", m->name()}, {"description", m->description()}});
    return list;
}

GoalSettings goalSettings(const LumaProject& p)
{
    GoalSettings g;
    const std::string& goal = p.design.goal;
    if (goal == "best-image") {
        g.weightNcc = 1.0;
        g.weightSsim = 1.0;
        g.weightRmse = 1.0;
        g.weightEfficiency = 0.0;
    } else if (goal == "best-brightness") {
        g.weightNcc = 0.5;
        g.weightSsim = 0.0;
        g.weightRmse = 0.0;
        g.weightEfficiency = 2.0;
    } else if (goal == "simplest") {
        g.weightNcc = 1.0;
        g.weightSsim = 0.0;
        g.weightRmse = 0.0;
        g.weightEfficiency = 0.5;
        g.smoothing = 0.3;
        g.maxSlope = 0.25;
    }
    const json& a = p.design.advanced;
    g.weightNcc = advancedNumber(a, "weightNcc", g.weightNcc);
    g.weightSsim = advancedNumber(a, "weightSsim", g.weightSsim);
    g.weightRmse = advancedNumber(a, "weightRmse", g.weightRmse);
    g.weightEfficiency = advancedNumber(a, "weightEfficiency", g.weightEfficiency);
    g.smoothing = advancedNumber(a, "smoothing", g.smoothing);
    g.maxSlope = advancedNumber(a, "maxSlope", g.maxSlope);
    g.maxSag = advancedNumber(a, "maxSag", g.maxSag);
    return g;
}

bool designableArchitecture(const std::string& architecture)
{
    return architecture == "single-freeform" || architecture == "reflective";
}

std::string effectiveDesignArchitecture(const LumaProject& p)
{
    if (isReflective(p))
        return "reflective";
    return p.design.architecture == "recommended" ? recommendArchitecture(p).architecture : p.design.architecture;
}

std::string designInputHash(const LumaProject& p)
{
    json design = toJson(p.design);
    design.erase("quality");
    json j = {{"target", toJson(p.target)}, {"light", toJson(p.light)}, {"projection", toJson(p.projection)}, {"design", design}};
    if (!p.target.image.empty())
        if (const auto blob = p.blobs.find(p.target.image); blob != p.blobs.end())
            j["targetFile"] = resonant::laboratory::sha256Hex(blob->second);
    return resonant::laboratory::sha256Hex(j.dump());
}

Result<DesignTask> designTask(const LumaProject& p, const DesignOptions& o)
{
    using R = Result<DesignTask>;
    DesignTask pr;
    pr.quality = o.quality.empty() ? p.design.quality : o.quality;
    const auto fidelity = optics::fidelityFromString(fidelityOfQuality(pr.quality));
    if (!fidelity || std::find(qualityLevels().begin(), qualityLevels().end(), pr.quality) == qualityLevels().end())
        return R::failure("unknown quality '" + pr.quality + "'");
    pr.goal = p.design.goal;
    pr.architecture = effectiveDesignArchitecture(p);
    if (!designableArchitecture(pr.architecture))
        return R::failure("this version designs one shaped surface (a single-surface refractive optic or a mirror), not a '" + pr.architecture +
                          "' architecture");
    auto screen = screenFrame(p);
    if (!screen)
        return R::failure(screen.message());
    if (screen.value().shape != "plane")
        return R::failure("this version designs for a flat projection surface");
    auto blank = blankAssembly(p);
    if (!blank)
        return R::failure(blank.message());
    const optics::AssemblyComponent& c = blank.value().components.front();

    ApertureFrame aperture;
    if (c.kind == "mirror") {
        aperture.width = c.width;
        aperture.height = c.height / std::sqrt(2.0);
        aperture.front = -0.5 * aperture.height - 1e-3;
    } else {
        aperture.width = c.width;
        aperture.height = c.height;
        aperture.front = -0.5 * c.thickness;
    }
    auto source = buildSource(p.light, aperture);
    if (!source)
        return R::failure(source.message());
    auto target = processTarget(p, 256);
    if (!target)
        return R::failure(target.message());
    if (!target.value().hasDistribution)
        return R::failure("the target is dark everywhere: " + target.value().problem);

    optics::DesignSpec& s = pr.spec;
    s.id = "lumaforge-design";
    s.name = p.info.name;
    s.reflective = c.kind == "mirror";
    s.ambient = "air";
    s.media = projectMedia(p);  // a custom material's constant medium
    s.source = source.take();
    s.fillElement = false;  // LumaForge's own light, as the forward simulation has it
    if (s.reflective)
        s.element = {{"type", "mirror"}, {"id", c.id},       {"coating", c.material}, {"center", arr(c.position)},
                     {"normal", arr(c.axis)}, {"up", arr(c.up)}, {"width", c.width},     {"height", c.height}};
    else  // the engine designs the face its normal points to: the exit face, along the light
        s.element = {{"type", "plate"},          {"id", c.id},          {"medium", c.material}, {"center", arr(c.position)},
                     {"normal", arr(-c.axis)},   {"up", arr(c.up)},     {"width", c.width},     {"height", c.height},
                     {"thickness", c.thickness}};
    const ScreenFrame& sf = screen.value();
    s.target.id = "image";
    s.target.name = "The intended image";
    s.target.absorbs = true;
    s.target.surface = optics::OpticalSurface::plane(sf.center, sf.normal, sf.up, sf.imageWidth, sf.imageHeight);
    const ProcessedTarget& t = target.value();
    // A floor of 2 % of the peak keeps the transport well posed (every cell may receive a little
    // light), as in the engine's own examples; the lit part (the mask) is taken before it.
    s.distribution = {{"kind", "values"},
                      {"nx", t.fitted.nx},
                      {"ny", t.fitted.ny},
                      {"values", t.fitted.v},
                      {"processing", {{"floor", std::clamp(advancedNumber(p.design.advanced, "floor", 0.02), 0.0, 0.5)}}}};

    optics::DesignSettings& st = s.settings;
    st.fidelity = *fidelity;
    st.seed = std::uint64_t(std::max(1.0, advancedNumber(p.design.advanced, "seed", 1.0)));
    int corrections = o.corrections >= 0 ? o.corrections : int(advancedNumber(p.design.advanced, "corrections", defaultCorrections(pr.quality)));
    if (o.refine)
        corrections += 2;
    st.corrections = std::clamp(corrections, 0, 10);
    const GoalSettings g = goalSettings(p);
    st.weightNcc = g.weightNcc;
    st.weightSsim = g.weightSsim;
    st.weightRmse = g.weightRmse;
    st.weightEfficiency = g.weightEfficiency;
    st.smoothing = g.smoothing;
    st.maxSlope = g.maxSlope;
    st.maxSag = g.maxSag;

    pr.inputHash = designInputHash(p);
    const std::vector<IlluminationConditionSettings> extra = extraConditions(p);
    if (!extra.empty()) {
        // Condition 0 is the project's own light and target; each further one is stated alone
        // (the same optic, projection and settings) and the multi-condition method joins them.
        pr.conditions.push_back({"light", conditionName(p, 0), advancedNumber(p.design.advanced, "conditionWeight", 1.0)});
        for (std::size_t k = 1; k <= extra.size(); ++k) {
            auto conditionTask = designTask(conditionProject(p, k), o);
            if (!conditionTask)
                return R::failure("light condition '" + conditionName(p, k) + "': " + conditionTask.message());
            pr.conditions.push_back({extra[k - 1].id, conditionName(p, k), extra[k - 1].weight});
            pr.conditionSpecs.push_back(conditionTask.value().spec);
        }
    }
    pr.notes.push_back("The target: " + t.description + ", " + std::to_string(t.fitted.nx) + " x " + std::to_string(t.fitted.ny) +
                       " cells over the intended image; the design samples it on the quality's grid.");
    pr.notes.push_back("The light: " + s.source.model() + ".");
    pr.notes.push_back(s.reflective ? "The optic: a " + materialName(c.material) + " mirror whose face is shaped."
                                    : "The optic: a " + materialName(c.material) + " plate whose exit face is shaped; the light enters its flat face.");
    if (!pr.conditions.empty()) {
        pr.conditionSpecs.insert(pr.conditionSpecs.begin(), pr.spec);
        std::string names;
        for (std::size_t k = 0; k < pr.conditions.size(); ++k)
            names += (k == 0 ? "" : k + 1 == pr.conditions.size() ? " and " : ", ") + pr.conditions[k].name;
        pr.notes.push_back("One optic for " + std::to_string(pr.conditions.size()) + " light conditions (" + names +
                           "): its aperture is shared, each condition's picture formed by its own band.");
    }
    return pr;
}

Result<optics::OpticalAssembly> designedAssembly(const LumaProject& p, const optics::HeightField& field)
{
    using R = Result<optics::OpticalAssembly>;
    auto blank = blankAssembly(p);
    if (!blank)
        return R::failure(blank.message());
    optics::OpticalAssembly a = blank.take();
    optics::AssemblyComponent& c = a.components.front();
    optics::HeightField f = field;
    if (std::abs(f.width - c.width) > 1e-9 || std::abs(f.height - c.height) > 1e-9)
        return R::failure("the designed surface does not fit the optic");
    optics::AssemblyFace& face = c.kind == "mirror" ? c.front : c.back;
    face.shape = "height-field";
    face.field = std::move(f);
    a.name = c.kind == "mirror" ? "Designed mirror" : "Designed optic";
    c.name = c.kind == "mirror" ? "Designed mirror (" + materialName(c.material) + ")" : "Designed optic (" + materialName(c.material) + ")";
    if (Status s = a.validate(); !s)
        return R::failure(s.message());
    return a;
}

namespace {

// A multi-condition design's checks (DesignOutcome::conditions): condition 0 is the validation
// already traced; each further condition is a forward simulation of the designed project under
// that condition's light, compared with the condition's own target on the design's grid.
Result<std::vector<ConditionCheck>> checkConditions(const DesignOutcome& out, const LumaProject& designed, const ScreenImage& first,
                                                    const SceneOptions& so, const std::function<bool()>& cancelled,
                                                    const std::function<void(double)>& progress)
{
    using R = Result<std::vector<ConditionCheck>>;
    const std::size_t K = out.problem.conditions.size();
    const json solver = out.design.report.value("conditions", json::array());
    std::vector<ConditionCheck> checks(K);
    std::vector<optics::TargetDistribution> targets(K);
    for (std::size_t k = 0; k < K; ++k) {
        if (k == 0) {
            targets[k] = out.design.target;
        } else {
            auto prepared = optics::prepareDesign(out.problem.conditionSpecs[k]);
            if (!prepared)
                return R::failure("light condition '" + out.problem.conditions[k].name + "': " + prepared.message());
            targets[k] = prepared.value().target;
        }
    }
    for (std::size_t k = 0; k < K; ++k) {
        ConditionCheck& c = checks[k];
        c.id = out.problem.conditions[k].id;
        c.name = out.problem.conditions[k].name;
        c.weight = out.problem.conditions[k].weight;
        if (k < solver.size()) {
            c.share = solver[k].value("share", 0.0);
            c.ownFraction = solver[k].value("ownFraction", -1.0);
        }
        c.target = targets[k].raster();
        c.mask = targets[k].mask;
        ScreenImage screen = first;
        double incident = out.validation.ledger.incident;
        if (k > 0) {
            if (cancelled && cancelled())
                return R::failure("cancelled");
            auto prepared = prepareSimulation(conditionProject(designed, k), so);
            if (!prepared)
                return R::failure("light condition '" + c.name + "': " + prepared.message());
            optics::TraceControl tc;
            tc.cancelled = cancelled;
            if (progress)
                tc.progress = [&, k](double f) { progress((double(k - 1) + std::clamp(f, 0.0, 1.0)) / double(K - 1)); };
            const optics::TraceResult t = optics::trace(prepared.value().compiled, tc);
            if (t.cancelled)
                return R::failure("cancelled");
            const optics::IrradianceMap* map = t.map("screen");
            if (!map || map->cells() == 0)
                return R::failure("light condition '" + c.name + "': no irradiance on the projection surface");
            screen = screenImageOf(prepared.value().built, *map);
            incident = t.ledger.incident;
        }
        c.validated = k == 0 ? out.validated : imageRegion(screen, out.design.target.nx, out.design.target.ny);
        c.metrics = optics::compareImages(c.validated, c.target, c.mask);
        double inImage = 0;
        const double cell = screen.imageWidth / c.validated.nx * screen.imageHeight / c.validated.ny;
        for (double v : c.validated.v)
            inImage += v * cell;
        c.efficiency = incident > 0 ? inImage / incident : 0.0;
        for (std::size_t j = 0; j < K; ++j)
            c.ncc.push_back(optics::compareImages(c.validated, targets[j].raster()).ncc);
    }
    if (progress)
        progress(1.0);
    return checks;
}

}  // namespace

void addConditionAnalysis(DesignAnalysis& a, const std::vector<ConditionCheck>& checks)
{
    auto rate = [](double v, double good, double fair) { return v >= good ? "good" : v >= fair ? "fair" : "poor"; };
    char buf[64];
    double worstSeparation = 1.0;
    std::string worst = "good", worstName;
    for (std::size_t k = 0; k < checks.size(); ++k) {
        const ConditionCheck& c = checks[k];
        double other = -1.0;
        for (std::size_t j = 0; j < c.ncc.size(); ++j)
            if (j != k)
                other = std::max(other, c.ncc[j]);
        worstSeparation = std::min(worstSeparation, c.metrics.ncc - other);
        std::snprintf(buf, sizeof buf, "%.2f", c.metrics.ncc);
        const std::string r = rate(c.metrics.ncc, 0.8, 0.6);
        if ((r == "poor") || (r == "fair" && worst == "good")) {
            worst = r;
            worstName = c.name;
        }
        // "The picture under your light", "... under the sun 12° below": the name within a sentence.
        std::string within = k == 0 ? std::string("your light") : c.name;
        if (within.rfind("The ", 0) == 0)
            within[0] = 't';
        a.lines.push_back({"condition-" + c.id, "The picture under " + within, c.metrics.ncc, buf, r,
                           "How closely the optic's picture under this light matches its own target (1 is identical), from LumaForge's own "
                           "forward simulation of the one designed optic under this light."});
    }
    std::snprintf(buf, sizeof buf, "%.2f", worstSeparation);
    a.lines.push_back({"separation", "Separation of the pictures", worstSeparation, buf, rate(worstSeparation, 0.3, 0.15),
                       "How much more each picture resembles its own target than any other condition's target (the smallest such margin); "
                       "a small margin means one picture shows through another."});
    a.limitations.push_back("The optic shares its aperture between " + std::to_string(checks.size()) +
                            " light conditions: each picture is formed by its own band of the optic, so it is dimmer and coarser than a design "
                            "for one light would be, and the pictures separate only as far as the light directions differ.");
    if (worst != "good" && (a.verdict == "good" || (a.verdict == "fair" && worst == "poor"))) {
        a.verdict = worst;
        std::string within = worstName == "Your light" ? std::string("your light") : worstName;
        if (within.rfind("The ", 0) == 0)
            within[0] = 't';
        a.headline = "The picture under " + within + " is " + worst + ": see each light condition below.";
    }
}

Result<DesignOutcome> calculateDesign(const LumaProject& p, const DesignOptions& o, const DesignControl& control)
{
    using R = Result<DesignOutcome>;
    const auto start = std::chrono::steady_clock::now();
    auto report = [&](double f, const std::string& stage) {
        if (control.progress)
            control.progress(std::clamp(f, 0.0, 1.0), stage);
    };
    auto cancelled = [&] { return control.cancelled && control.cancelled(); };
    report(0.0, "Stating the design problem");
    auto problem = designTask(p, o);
    if (!problem)
        return R::failure(problem.message());
    const DesignMethod* method = nullptr;
    if (!o.method.empty()) {
        method = findDesignMethod(o.method);
        if (!method)
            return R::failure("unknown design method '" + o.method + "'");
        if (const std::string why = method->unsupported(problem.value()); !why.empty())
            return R::failure(method->name() + ": " + why);
    } else {
        std::string why;
        for (const DesignMethod* m : designMethods()) {
            why = m->unsupported(problem.value());
            if (why.empty()) {
                method = m;
                break;
            }
        }
        if (!method)
            return R::failure("no design method can solve this problem: " + why);
    }

    DesignOutcome out;
    out.problem = problem.take();
    out.method = method->id();
    const int traces = out.problem.spec.settings.corrections + 2;
    const int rounds = out.problem.spec.settings.corrections + 1;
    optics::TraceControl tc;
    tc.cancelled = control.cancelled;
    tc.progress = [&](double f) {
        const int k = std::min(traces - 1, int(f * traces));
        report(0.8 * f, k == 0 ? std::string("Tracing the unshaped optic: the starting point")
                               : "Round " + std::to_string(k) + " of " + std::to_string(rounds) +
                                     ": mapping the light onto the target, shaping the surface, checking it by a forward simulation");
    };
    auto design = method->solve(out.problem, tc, control.round);
    if (!design)
        return R::failure(design.message());
    out.design = design.take();
    if (cancelled())
        return R::failure("cancelled");

    // The independent validation: LumaForge's own scene of the designed optic.
    auto assembly = designedAssembly(p, out.design.surface.field);
    if (!assembly)
        return R::failure(assembly.message());
    out.assembly = assembly.take();
    LumaProject designed = p;
    designed.assembly = out.assembly.toJson();
    SceneOptions so;
    so.quality = out.problem.quality;
    so.seed = out.problem.spec.settings.seed + 7919;  // other rays than the solver's
    // The intended image (the middle two thirds of the recorded region) gets at least the target
    // grid's cells, so the comparison is not limited by the screen's sampling.
    so.resolution = std::min(1024, int(std::ceil(1.5 * std::max(out.design.target.nx, out.design.target.ny))));
    auto prepared = prepareSimulation(designed, so);
    if (!prepared)
        return R::failure("the designed optic cannot be simulated: " + prepared.message());
    out.validationScene = prepared.take();
    report(0.8, "Checking the design: an independent forward simulation of the designed optic");
    optics::TraceControl vc;
    vc.cancelled = control.cancelled;
    vc.progress = [&](double f) { report(0.8 + 0.13 * f, "Checking the design: an independent forward simulation of the designed optic"); };
    out.validation = optics::trace(out.validationScene.compiled, vc);
    if (out.validation.cancelled || cancelled())
        return R::failure("cancelled");
    const optics::IrradianceMap* map = out.validation.map("screen");
    if (!map || map->cells() == 0)
        return R::failure("the validation produced no irradiance on the projection surface");
    const ScreenImage screen = screenImageOf(out.validationScene.built, *map);
    out.validated = imageRegion(screen, out.design.target.nx, out.design.target.ny);
    out.analysis = analyseDesign(p, out.design, screen, out.validation.ledger);

    if (out.problem.conditions.size() >= 2) {
        // Every condition's own check: the one designed optic under that condition's light.
        auto checks = checkConditions(out, designed, screen, so, control.cancelled,
                                      [&](double f) { report(0.86 + 0.07 * f, "Checking every light condition: a forward simulation of the optic under each light"); });
        if (!checks)
            return R::failure(checks.message());
        out.conditions = checks.take();
        addConditionAnalysis(out.analysis, out.conditions);
    }

    if (o.sensitivity) {
        report(0.93, "Testing the tolerance: the light turned or moved, the surface nearer and further");
        auto s = sensitivityAnalysis(designed, out.design.targetRaster(), control.cancelled,
                                     [&](double f) { report(0.93 + 0.07 * f, "Testing the tolerance: the light turned or moved, the surface nearer and further"); });
        if (!s) {
            if (cancelled())
                return R::failure("cancelled");
            out.analysis.limitations.push_back("The tolerance could not be traced: " + s.message() + ".");
        } else {
            addSensitivity(out.analysis, s.take());
        }
    }
    out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    report(1.0, "Done");
    return out;
}

Result<json> recordDesign(LumaProject& project, const DesignOutcome& o)
{
    using R = Result<json>;
    if (o.problem.inputHash != designInputHash(project))
        return R::failure("the configuration changed while the design was calculated; calculate it again");
    const json previousAssembly = project.assembly;
    project.assembly = o.assembly.toJson();
    auto run = recordSimulation(project, o.validationScene, o.validation);
    if (!run) {
        project.assembly = previousAssembly;
        return R::failure(run.message());
    }

    int count = 0;
    for (json& h : project.history) {
        if (!h.is_object() || h.value("kind", std::string()) != "design")
            continue;
        ++count;
        // The newest design keeps its files.
        if (h.contains("files")) {
            for (auto it = h["files"].begin(); it != h["files"].end(); ++it)
                if (it->is_string())
                    project.blobs.erase(it->get<std::string>());
            h["files"] = json::object();
            h["filesReleased"] = true;
        }
    }
    const std::string id = "design-" + std::to_string(count + 1) + "-" + resonant::Id::generate().str().substr(0, 8);

    const optics::DesignResult& d = o.design;
    const optics::Raster T = d.targetRaster();
    const optics::Raster predicted = d.finalRaster();
    const optics::Raster difference = optics::differenceMap(o.validated, T);
    json files = {{"target", designFiles(id, "target.f64")},         {"predicted", designFiles(id, "predicted.f64")},
                  {"validated", designFiles(id, "validated.f64")},   {"difference", designFiles(id, "difference.f64")},
                  {"heights", designFiles(id, "heights.f64")},       {"report", designFiles(id, "report.json")}};
    project.blobs[files["target"]] = bytesOf(T.v);
    project.blobs[files["predicted"]] = bytesOf(predicted.v);
    project.blobs[files["validated"]] = bytesOf(o.validated.v);
    project.blobs[files["difference"]] = bytesOf(difference.v);
    project.blobs[files["heights"]] = bytesOf(d.surface.field.z);
    project.blobs[files["report"]] = d.report.dump(1);

    json conditionsJson = json::array();
    for (std::size_t k = 0; k < o.conditions.size(); ++k) {
        const ConditionCheck& cc = o.conditions[k];
        json item = {{"id", cc.id},
                     {"name", cc.name},
                     {"weight", cc.weight},
                     {"share", cc.share},
                     {"ncc", cc.metrics.ncc},
                     {"ssim", cc.metrics.ssim},
                     {"efficiency", cc.efficiency},
                     {"ownFraction", cc.ownFraction},
                     {"nccAgainst", cc.ncc}};
        if (k > 0) {
            const std::string prefix = "condition-" + std::to_string(k) + "-";
            item["files"] = {{"target", designFiles(id, (prefix + "target.f64").c_str())}, {"validated", designFiles(id, (prefix + "validated.f64").c_str())}};
            project.blobs[item["files"]["target"]] = bytesOf(cc.target.v);
            project.blobs[item["files"]["validated"]] = bytesOf(cc.validated.v);
            files[prefix + "target"] = item["files"]["target"];
            files[prefix + "validated"] = item["files"]["validated"];
        }
        conditionsJson.push_back(item);
    }

    const optics::AssemblyComponent& c = o.assembly.components.front();
    const double base = c.kind == "mirror" ? 0.0 : c.thickness;
    json iterations = json::array();
    for (const json& it : d.iterations)
        iterations.push_back({{"iteration", it.value("iteration", 0)},
                              {"ncc", it.value("metrics", json::object()).value("ncc", 0.0)},
                              {"ssim", it.value("metrics", json::object()).value("ssim", 0.0)},
                              {"efficiency", it.value("efficiency", 0.0)},
                              {"score", it.value("score", 0.0)},
                              {"seconds", it.value("seconds", 0.0)}});
    json entry = {
        {"kind", "design"},
        {"id", id},
        {"createdUtc", resonant::utcNowIso8601()},
        {"method", o.method},
        {"architecture", o.problem.architecture},
        {"quality", o.problem.quality},
        {"fidelity", optics::toString(o.problem.spec.settings.fidelity)},
        {"goal", o.problem.goal},
        {"seed", o.problem.spec.settings.seed},
        {"inputHash", o.problem.inputHash},
        {"validated", true},
        {"simulation", run.value().value("id", std::string())},
        {"settings", o.problem.spec.settings.toJson()},
        {"grid", {T.nx, T.ny}},
        {"image", {o.validationScene.built.screen.imageWidth, o.validationScene.built.screen.imageHeight}},
        {"surface",
         {{"component", c.id},
          {"face", c.kind == "mirror" ? "front" : "back"},
          {"described", c.kind == "mirror" ? "the mirror's face" : "the plate's exit face (the light enters the flat face)"},
          {"nodes", {d.surface.field.nx, d.surface.field.ny}},
          {"size", {d.surface.field.width, d.surface.field.height}},
          {"sag", d.surface.sag},
          {"maxSlope", d.surface.maxSlope},
          {"slopeResidual", d.surface.slopeResidual},
          {"limitedSlopes", d.surface.limitedSlopes},
          {"baseThickness", base},
          {"maxThickness", base + d.surface.field.maxZ()}}},
        {"solver",
         {{"rounds", iterations},
          {"best", d.best},
          {"initialEfficiency", d.initialEfficiency},
          {"finalEfficiency", d.finalEfficiency},
          {"constraints", d.report.value("constraints", json::object())},
          {"sampling", d.report.value("sampling", json::object())}}},
        {"analysis", o.analysis.toJson()},
        {"conditions", conditionsJson},
        {"notes", o.problem.notes},
        {"seconds", o.seconds},
        {"files", files},
    };
    project.history.push_back(entry);
    return entry;
}

const json* latestDesign(const LumaProject& project)
{
    for (auto it = project.history.rbegin(); it != project.history.rend(); ++it)
        if (it->is_object() && it->value("kind", std::string()) == "design")
            return &*it;
    return nullptr;
}

const json* findDesign(const LumaProject& project, const std::string& id)
{
    for (const json& h : project.history)
        if (h.is_object() && h.value("kind", std::string()) == "design" && h.value("id", std::string()) == id)
            return &h;
    return nullptr;
}

bool designCurrent(const LumaProject& project, const json& design)
{
    return design.value("inputHash", std::string()) == designInputHash(project);
}

Result<DesignImages> designImages(const LumaProject& project, const json& design, int condition)
{
    using R = Result<DesignImages>;
    json files = design.value("files", json::object());
    if (condition > 0) {
        const json conditions = design.value("conditions", json::array());
        if (std::size_t(condition) >= conditions.size())
            return R::failure("the design has no light condition " + std::to_string(condition));
        const json own = conditions[std::size_t(condition)].value("files", json::object());
        if (files.empty() || own.empty())
            return R::failure("only the newest design keeps its images; calculate again to see this one");
        files["target"] = own.value("target", std::string());
        files["validated"] = own.value("validated", std::string());
    }
    if (files.empty())
        return R::failure("only the newest design keeps its images; calculate again to see this one");
    DesignImages img;
    const json grid = design.value("grid", json::array());
    const json image = design.value("image", json::array());
    const json surface = design.value("surface", json::object());
    if (grid.size() != 2 || image.size() != 2)
        return R::failure("the design's grid is not recorded");
    img.nx = grid[0].get<int>();
    img.ny = grid[1].get<int>();
    img.width = image[0].get<double>();
    img.height = image[1].get<double>();
    const json nodes = surface.value("nodes", json::array({0, 0}));
    const json size = surface.value("size", json::array({0.0, 0.0}));
    img.surfaceNx = nodes[0].get<int>();
    img.surfaceNy = nodes[1].get<int>();
    img.surfaceWidth = size[0].get<double>();
    img.surfaceHeight = size[1].get<double>();
    const std::size_t cells = std::size_t(img.nx) * std::size_t(img.ny);
    for (auto [key, target, count] : {std::tuple{"target", &img.target, cells},
                                      std::tuple{"predicted", &img.predicted, cells},
                                      std::tuple{"validated", &img.validated, cells},
                                      std::tuple{"difference", &img.difference, cells},
                                      std::tuple{"heights", &img.heights, std::size_t(img.surfaceNx) * std::size_t(img.surfaceNy)}}) {
        if (condition > 0 && (std::string(key) == "predicted" || std::string(key) == "difference"))
            continue;  // the solver's own trace and the difference are recorded for the project's light
        const std::string path = files.value(key, std::string());
        const auto blob = project.blobs.find(path);
        if (blob == project.blobs.end())
            return R::failure(std::string("the design's ") + key + " grid '" + path + "' is missing from the project");
        if (blob->second.size() != count * sizeof(double))
            return R::failure(std::string("the design's ") + key + " grid does not match its size");
        *target = doublesOf(blob->second);
    }
    if (condition > 0) {
        // The difference as for the project's light: the picture scaled to the target's total, minus the target.
        double st = 0, sv = 0;
        for (std::size_t i = 0; i < cells; ++i) {
            st += img.target[i];
            sv += img.validated[i];
        }
        img.difference.resize(cells);
        for (std::size_t i = 0; i < cells; ++i)
            img.difference[i] = (sv > 0 ? img.validated[i] * st / sv : 0.0) - img.target[i];
    }
    return img;
}

std::vector<std::string> describeDesign(const json& design)
{
    std::vector<std::string> lines;
    const json a = design.value("analysis", json::object());
    if (a.contains("headline"))
        lines.push_back(a.value("headline", std::string()));
    for (const json& l : a.value("lines", json::array())) {
        const std::string id = l.value("id", std::string());
        if (id == "ncc" || id == "ssim" || id == "efficiency" || id == "contrast" || id == "edgeSharpness" || id == "placement")
            lines.push_back(l.value("label", std::string()) + ": " + l.value("shown", std::string()) +
                            (l.value("rating", std::string()).empty() ? std::string() : " (" + l.value("rating", std::string()) + ")"));
    }
    const json s = design.value("surface", json::object());
    char buf[200];
    std::snprintf(buf, sizeof buf, "Surface relief %.2f mm, steepest slope %.0f°, %d x %d heights.", 1000.0 * s.value("sag", 0.0),
                  std::atan(s.value("maxSlope", 0.0)) * 180.0 / M_PI, s.value("nodes", json::array({0, 0}))[0].get<int>(),
                  s.value("nodes", json::array({0, 0}))[1].get<int>());
    lines.push_back(buf);
    return lines;
}

}  // namespace lumaforge
