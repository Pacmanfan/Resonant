// LumaForge's inverse design (REQ-CHAT-20261206-016, RES-LUMA-012..014): the feasibility check
// before the calculation, the design problem stated from the project, the solver on the shared
// engine's round API, the independent forward validation, the analysis and its tolerance traces,
// the record in the project, and the service's operations. Every design here runs the engine at
// preview fidelity; the thresholds are those such a design reaches, well above the unshaped blank.
#include "DesignFeasibility.h"
#include "DesignWorkflow.h"
#include "LumaAnalysis.h"
#include "LumaDesign.h"
#include "LumaFabrication.h"
#include "LumaForgeService.h"
#include "LumaProject.h"
#include "LumaScene.h"
#include "SimulationRecord.h"
#include "TargetPipeline.h"

#include "optics/ImageMetrics.h"
#include "optics/SurfaceDesign.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>

namespace fs = std::filesystem;
using nlohmann::json;
using namespace lumaforge;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.14159265358979323846;

struct TempDir {
    fs::path path;
    TempDir()
    {
        path = fs::temp_directory_path() / ("lumaforge-design-" + std::to_string(std::random_device()()));
        fs::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

// A word lit by sunlight through a PMMA plate, 0.5 m from a 200 x 100 mm image, at preview.
LumaProject textProject()
{
    LumaProject p = LumaProject::create("Design");
    p.target.kind = "text";
    p.target.text = "LUMA";
    p.target.height = 0.1;
    p.projection.distance = 0.5;
    p.design.quality = "preview";
    return p;
}

bool hasIssue(const DesignFeasibility& f, const std::string& id, const std::string& severity = "blocker")
{
    for (const FeasibilityIssue& i : f.issues)
        if (i.id == id && i.severity == severity)
            return true;
    return false;
}

const FeasibilityIssue* issue(const DesignFeasibility& f, const std::string& id)
{
    for (const FeasibilityIssue& i : f.issues)
        if (i.id == id)
            return &i;
    return nullptr;
}

std::set<std::string> lineIds(const DesignAnalysis& a)
{
    std::set<std::string> ids;
    for (const MetricLine& l : a.lines)
        ids.insert(l.id);
    return ids;
}

json ok(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump();
    return reply.value("result", json());
}

}  // namespace

// ---- Feasibility ----

TEST(LumaFeasibility, AnOrdinarySetupIsReadyAndItsBendsFollowSnellsLaw)
{
    const LumaProject p = textProject();
    const DesignFeasibility f = assessFeasibility(p);
    EXPECT_EQ(f.verdict, "ready") << f.toJson().dump(1);
    EXPECT_TRUE(f.canCalculate());
    EXPECT_EQ(f.architecture, "single-freeform");
    EXPECT_EQ(f.method, "transport");
    ASSERT_TRUE(f.hasAssessment);
    EXPECT_EQ(f.target.verdict, "achievable");
    // PMMA near 550 nm, and the exit face's limit: 90° minus the critical angle.
    EXPECT_NEAR(f.refractiveIndex, 1.49, 0.01);
    EXPECT_NEAR(f.bendLimit, 0.5 * kPi - std::asin(1.0 / f.refractiveIndex), 1e-12);
    // The largest bend: the optic's edge to the image's opposite edge.
    const double W = 0.2, H = 0.1, w = 0.1, h = 0.05, d = 0.5;
    EXPECT_NEAR(f.largestBend, std::atan(std::hypot(0.5 * (W + w), 0.5 * (H + h)) / d), 1e-12);
    EXPECT_NEAR(f.typicalBend, std::atan(std::hypot(0.5 * (W - w), 0.5 * (H - h)) / d), 1e-12);
    // The slope that bends light by the largest bend, checked with the engine's Snell's law: light
    // along +z inside the plate leaves a face of that slope at the largest bend.
    const double s = f.steepestSlope, n = f.refractiveIndex;
    const Vec3 outward = Vec3(-s, 0, 1).normalized();
    const auto out = optics::refractDirection(Vec3::UnitZ(), -outward, n, 1.0);
    ASSERT_TRUE(out.has_value());
    EXPECT_NEAR(std::acos(out->dot(Vec3::UnitZ())), f.largestBend, 1e-9);
    EXPECT_GT(out->x(), 0.0);
    const json j = f.toJson();
    EXPECT_TRUE(j.value("canCalculate", false));
    EXPECT_TRUE(j.contains("target"));
}

TEST(LumaFeasibility, ImpossibleSetupsAreRefusedWithTheirReasonAndTheChangeThatHelps)
{
    LumaProject none = textProject();
    none.target.kind = "none";
    DesignFeasibility f = assessFeasibility(none);
    EXPECT_EQ(f.verdict, "impossible");
    ASSERT_TRUE(hasIssue(f, "target"));
    EXPECT_EQ(issue(f, "target")->fixes.front().change.value("stage", 0), 1);

    LumaProject ambient = textProject();
    ambient.light.preset = "ambient";
    f = assessFeasibility(ambient);
    EXPECT_FALSE(f.canCalculate());
    ASSERT_TRUE(hasIssue(f, "light"));
    EXPECT_NE(issue(f, "light")->why.find("étendue"), std::string::npos);
    EXPECT_EQ(issue(f, "light")->fixes.front().change["settings"].value("preset", std::string()), "sunlight");

    // A lamp: the refractive design needs parallel light; a mirror accepts it.
    LumaProject lamp = textProject();
    lamp.light.preset = "flashlight";
    f = assessFeasibility(lamp);
    ASSERT_TRUE(hasIssue(f, "light"));
    EXPECT_EQ(issue(f, "light")->fixes.front().change["settings"].value("architecture", std::string()), "reflective");
    lamp.design.architecture = "reflective";
    lamp.design.material = "aluminium";
    f = assessFeasibility(lamp);
    EXPECT_FALSE(hasIssue(f, "light")) << f.toJson().dump(1);
    EXPECT_TRUE(f.canCalculate()) << f.summary;

    LumaProject compound = textProject();
    compound.design.architecture = "compound";
    f = assessFeasibility(compound);
    ASSERT_TRUE(hasIssue(f, "architecture"));
    EXPECT_EQ(issue(f, "architecture")->fixes.front().change["settings"].value("architecture", std::string()), "single-freeform");

    LumaProject curved = textProject();
    curved.projection.preset = "curved-surface";
    f = assessFeasibility(curved);
    EXPECT_TRUE(hasIssue(f, "surface"));

    LumaProject metal = textProject();
    metal.design.material = "aluminium";
    f = assessFeasibility(metal);
    ASSERT_TRUE(hasIssue(f, "material"));
    EXPECT_EQ(issue(f, "material")->fixes.front().change["settings"].value("material", std::string()), "pmma");

    // A 2 m image 0.2 m away needs bends beyond what light leaving PMMA can take.
    LumaProject wide = textProject();
    wide.projection.size = 2.0;
    wide.target.width = 2.0;
    wide.target.height = 1.0;
    wide.projection.distance = 0.2;
    f = assessFeasibility(wide);
    ASSERT_TRUE(hasIssue(f, "bend")) << f.toJson().dump(1);
    EXPECT_GT(f.typicalBend, f.bendLimit);
    EXPECT_EQ(issue(f, "bend")->fixes.size(), 2u);
    EXPECT_NE(f.summary.find("cannot be calculated"), std::string::npos);

    // A bend close to the limit is a warning, with a steep surface.
    LumaProject near = textProject();
    near.projection.distance = 0.12;
    f = assessFeasibility(near);
    EXPECT_TRUE(f.canCalculate());
    EXPECT_TRUE(hasIssue(f, "slope", "warning")) << f.toJson().dump(1);
    EXPECT_EQ(f.verdict, "limited");
}

// ---- The design problem ----

TEST(LumaDesign, TheProblemIsTheProjectsOwnSetupAndTheGoalSetsTheObjectives)
{
    LumaProject p = textProject();
    auto task = designTask(p);
    ASSERT_TRUE(task) << task.message();
    const optics::DesignSpec& s = task.value().spec;
    EXPECT_FALSE(s.reflective);
    EXPECT_FALSE(s.fillElement);  // LumaForge's own light, as its forward simulation has it
    EXPECT_EQ(s.source.kind, optics::SourceKind::Sun);
    // The engine designs the face its normal points to: the plate's exit face, along the light.
    EXPECT_EQ(s.element.value("type", std::string()), "plate");
    EXPECT_EQ(s.element["normal"], json::array({0.0, 0.0, 1.0}));
    EXPECT_DOUBLE_EQ(s.element.value("width", 0.0), 0.1);
    EXPECT_DOUBLE_EQ(s.element.value("thickness", 0.0), 0.008);
    // The target is the intended image on the projection surface.
    EXPECT_NEAR(s.target.surface.width(), 0.2, 1e-12);
    EXPECT_NEAR(s.target.surface.height(), 0.1, 1e-12);
    EXPECT_NEAR(s.target.surface.center().z(), 0.5, 1e-12);
    EXPECT_EQ(s.distribution.value("kind", std::string()), "values");
    EXPECT_DOUBLE_EQ(s.distribution["processing"].value("floor", 0.0), 0.02);
    EXPECT_EQ(s.settings.fidelity, optics::Fidelity::Preview);
    EXPECT_EQ(s.settings.corrections, 1);
    EXPECT_EQ(task.value().inputHash, designInputHash(p));

    // Quality, refinement and the goal.
    DesignOptions o;
    o.quality = "validation";
    o.refine = true;
    EXPECT_EQ(designTask(p, o).value().spec.settings.corrections, 5);
    EXPECT_EQ(designTask(p, o).value().spec.settings.fidelity, optics::Fidelity::High);
    p.design.goal = "best-brightness";
    EXPECT_GT(goalSettings(p).weightEfficiency, goalSettings(p).weightNcc);
    p.design.goal = "simplest";
    EXPECT_GT(goalSettings(p).smoothing, 0.0);
    EXPECT_GT(goalSettings(p).maxSlope, 0.0);
    EXPECT_GT(designTask(p).value().spec.settings.maxSlope, 0.0);
    // Advanced values replace the goal's, and are checked.
    p.design.advanced["weightSsim"] = 2.5;
    p.design.advanced["corrections"] = 4;
    EXPECT_DOUBLE_EQ(designTask(p).value().spec.settings.weightSsim, 2.5);
    EXPECT_EQ(designTask(p).value().spec.settings.corrections, 4);
    EXPECT_TRUE(validateDesignAdvanced(p.design));
    p.design.advanced["weightSsim"] = 11.0;
    EXPECT_FALSE(validateDesignAdvanced(p.design));
    p.design.advanced["weightSsim"] = 1.0;
    p.design.advanced["corrections"] = 11;
    EXPECT_FALSE(validateDesignAdvanced(p.design));
    p.design.advanced["corrections"] = 1;
    p.design.advanced["maxSlope"] = -0.1;
    EXPECT_FALSE(validateDesignAdvanced(p.design));

    // A mirror: the reflective face looks at the light and the screen.
    LumaProject m = textProject();
    m.projection.preset = "reflective";
    m.design.material = "aluminium";
    auto mirror = designTask(m);
    ASSERT_TRUE(mirror) << mirror.message();
    EXPECT_TRUE(mirror.value().spec.reflective);
    EXPECT_EQ(mirror.value().architecture, "reflective");
    EXPECT_NEAR(mirror.value().spec.target.surface.center().y(), 0.5, 1e-12);
}

// ---- Calculation, validation and record ----

TEST(LumaDesign, ARefractiveDesignOfAWordIsValidatedByAnIndependentTraceAndRecorded)
{
    LumaProject p = textProject();
    std::vector<DesignRoundPreview> rounds;
    double last = 0;
    std::vector<std::string> stages;
    DesignControl control;
    control.progress = [&](double f, const std::string& stage) {
        EXPECT_GE(f, last - 1e-12);
        last = f;
        if (stages.empty() || stages.back() != stage)
            stages.push_back(stage);
    };
    control.round = [&](const DesignRoundPreview& r) { rounds.push_back(r); };
    auto outcome = calculateDesign(p, {}, control);
    ASSERT_TRUE(outcome) << outcome.message();
    const DesignOutcome& o = outcome.value();
    EXPECT_DOUBLE_EQ(last, 1.0);
    EXPECT_GE(stages.size(), 5u);  // problem, baseline, rounds, validation, tolerance, done
    EXPECT_EQ(o.method, "transport");

    // The rounds were reported as they happened, each with its surface and its trace.
    ASSERT_EQ(rounds.size(), 2u);
    EXPECT_EQ(rounds[0].round, 1);
    EXPECT_EQ(rounds[1].rounds, 2);
    EXPECT_TRUE(rounds[0].best);
    EXPECT_GT(rounds[0].field.maxZ(), 0.0);
    EXPECT_EQ(rounds[0].result.v.size(), rounds[0].target.v.size());
    EXPECT_GT(rounds[0].metrics.ncc, 0.7);

    // The independent validation: the project's own scene with the designed face, other rays.
    const DesignAnalysis& a = o.analysis;
    EXPECT_NE(o.validation.settings.seed, o.design.spec.settings.seed);
    EXPECT_EQ(o.validationScene.built.assembly.components.front().back.shape, "height-field");
    EXPECT_TRUE(o.validationScene.built.assembly.components.front().front.isFlat());
    EXPECT_GT(a.metrics.ncc, 0.8) << a.toJson().dump(1);
    EXPECT_GT(a.metrics.ncc, a.blankMetrics.ncc + 0.3);
    EXPECT_GT(a.metrics.ssim, 0.55);
    EXPECT_GT(a.metrics.contrast, 4.0);
    EXPECT_NEAR(a.metrics.ncc, o.design.finalMetrics.ncc, 0.1);  // the solver's own trace agrees
    EXPECT_GT(a.efficiency, 0.8);
    EXPECT_LT(a.outside, 0.1);
    EXPECT_LT(a.ledgerClosure, 1e-9);
    EXPECT_TRUE(a.verdict == "good" || a.verdict == "fair") << a.verdict;
    EXPECT_TRUE(a.binary);
    for (const char* id : {"ncc", "ssim", "psnr", "rmse", "efficiency", "contrast", "edgeSharpness", "coverage", "uniformity", "placement",
                           "size", "energy", "robustness"})
        EXPECT_TRUE(lineIds(a).count(id)) << id;
    for (const MetricLine& l : a.lines)
        EXPECT_FALSE(l.meaning.empty()) << l.id;
    // The validated image is the middle of the recorded screen.
    const optics::IrradianceMap* map = o.validation.map("screen");
    ASSERT_NE(map, nullptr);
    const ScreenImage screen = screenImageOf(o.validationScene.built, *map);
    EXPECT_EQ(imageRegion(screen, o.design.target.nx, o.design.target.ny).v, o.validated.v);
    EXPECT_GE(map->nx, int(1.5 * o.design.target.nx));
    // Tolerance: the light turned, the surface nearer and further.
    ASSERT_EQ(a.sensitivity.size(), 3u);
    EXPECT_EQ(a.sensitivity[0].id, "light-angle");
    EXPECT_GT(a.sensitivity[0].shift, 0.002);  // 0.5° at 0.5 m moves the image by about 4 mm
    EXPECT_LT(a.sensitivity[0].shift, 0.008);
    EXPECT_GT(a.sensitivity[2].spread, a.sensitivity[1].spread);  // further: larger
    EXPECT_FALSE(a.limitations.empty());

    // The record.
    EXPECT_TRUE(p.assembly.empty() || p.assembly.value("components", json::array()).empty());
    auto entry = recordDesign(p, o);
    ASSERT_TRUE(entry) << entry.message();
    const json& e = entry.value();
    EXPECT_EQ(e.value("kind", std::string()), "design");
    EXPECT_TRUE(e.value("validated", false));
    EXPECT_EQ(e["surface"].value("face", std::string()), "back");
    EXPECT_NEAR(e["surface"].value("sag", 0.0), o.design.surface.sag, 1e-15);
    EXPECT_EQ(e["analysis"].value("verdict", std::string()), a.verdict);
    auto assembly = projectAssembly(p);
    ASSERT_TRUE(assembly);
    EXPECT_FALSE(isBlank(assembly.value()));
    EXPECT_EQ(assembly.value().components.front().back.field.z, o.design.surface.field.z);
    const json* run = latestSimulation(p);
    ASSERT_NE(run, nullptr);
    EXPECT_EQ(run->value("id", std::string()), e.value("simulation", std::string()));
    EXPECT_FALSE(run->value("blank", true));
    EXPECT_TRUE(simulationCurrent(p, *run));
    EXPECT_TRUE(designCurrent(p, e));
    const WorkflowStatus status = evaluateWorkflow(p);
    EXPECT_TRUE(status.stages[4].complete);
    auto images = designImages(p, e);
    ASSERT_TRUE(images) << images.message();
    EXPECT_EQ(images.value().validated, o.validated.v);
    EXPECT_EQ(images.value().heights, o.design.surface.field.z);
    EXPECT_EQ(images.value().target.size(), images.value().difference.size());
    EXPECT_FALSE(describeDesign(e).empty());

    // Step 6 makes the designed plate: its geometry is the designed optic, not the blank.
    auto geometry = generateGeometry(p);
    ASSERT_TRUE(geometry) << geometry.message();
    EXPECT_FALSE(geometry.value().source.blank);
    EXPECT_TRUE(geometry.value().summary().value("geometryValid", false)) << geometry.value().summary().dump(1);

    // The designed optic itself forms the image: a fresh simulation of the project, other rays.
    SceneOptions fresh;
    fresh.quality = "preview";
    fresh.seed = 99;
    fresh.resolution = int(1.5 * o.design.target.nx) + 1;
    auto prepared = prepareSimulation(p, fresh);
    ASSERT_TRUE(prepared) << prepared.message();
    const optics::TraceResult t = optics::trace(prepared.value().compiled);
    const ScreenImage freshScreen = screenImageOf(prepared.value().built, *t.map("screen"));
    const optics::ImageComparison again = optics::compareImages(imageRegion(freshScreen, o.design.target.nx, o.design.target.ny),
                                                                o.design.targetRaster(), o.design.target.mask);
    EXPECT_GT(again.ncc, 0.75);

    // A changed configuration makes the design out of date; the optic stays as designed.
    p.target.text = "LUMEN";
    EXPECT_FALSE(designCurrent(p, e));
    EXPECT_FALSE(evaluateWorkflow(p).stages[4].complete);
    EXPECT_FALSE(isBlank(projectAssembly(p).value()));
}

TEST(LumaDesign, AnOutcomeIsNotRecordedWhenTheConfigurationChangedMeanwhileAndCancellingChangesNothing)
{
    LumaProject p = textProject();
    DesignOptions o;
    o.sensitivity = false;
    auto outcome = calculateDesign(p, o);
    ASSERT_TRUE(outcome) << outcome.message();
    EXPECT_TRUE(outcome.value().analysis.sensitivity.empty());
    LumaProject changed = p;
    changed.light.parameters["tilt"] = 0.1;
    auto refused = recordDesign(changed, outcome.value());
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("changed"), std::string::npos);
    EXPECT_TRUE(changed.history.empty());
    EXPECT_TRUE(changed.assembly.empty() || changed.assembly.value("components", json::array()).empty());

    double last = 0;
    DesignControl control;
    control.progress = [&](double f, const std::string&) { last = f; };
    control.cancelled = [&] { return last > 0.3; };
    auto cancelled = calculateDesign(p, {}, control);
    ASSERT_FALSE(cancelled);
    EXPECT_EQ(cancelled.message(), "cancelled");
    EXPECT_LT(last, 0.6);
}

TEST(LumaDesign, AMirrorFormsARingAndAGreyTargetReportsItsRegions)
{
    LumaProject m = textProject();
    m.projection.preset = "reflective";
    m.design.material = "aluminium";
    m.target.kind = "pattern";
    m.target.pattern = "ring";
    m.target.height = 0.2;
    DesignOptions fast;
    fast.sensitivity = false;
    auto mirror = calculateDesign(m, fast);
    ASSERT_TRUE(mirror) << mirror.message();
    const DesignAnalysis& a = mirror.value().analysis;
    EXPECT_EQ(mirror.value().assembly.components.front().kind, "mirror");
    EXPECT_EQ(mirror.value().assembly.components.front().front.shape, "height-field");
    EXPECT_GT(a.metrics.ncc, 0.75) << a.toJson().dump(1);
    EXPECT_GT(a.metrics.ncc, a.blankMetrics.ncc + 0.5);
    EXPECT_GT(a.efficiency, 0.75);  // the aluminium's reflectance, little else

    LumaProject g = textProject();
    g.target.kind = "pattern";
    g.target.pattern = "soft-spot";
    g.target.mode = "grayscale";
    g.target.height = 0.2;
    auto grey = calculateDesign(g, fast);
    ASSERT_TRUE(grey) << grey.message();
    const DesignAnalysis& ga = grey.value().analysis;
    EXPECT_FALSE(ga.binary);
    const std::set<std::string> ids = lineIds(ga);
    EXPECT_FALSE(ids.count("contrast"));
    EXPECT_FALSE(ids.count("edgeSharpness"));
    EXPECT_TRUE(ids.count("region-bright"));
    EXPECT_TRUE(ids.count("region-dark"));
    EXPECT_GT(ga.metrics.ncc, 0.95);
    EXPECT_GT(ga.metrics.ncc, ga.blankMetrics.ncc);
    for (const optics::RegionError& r : ga.quality.regions)
        EXPECT_LT(r.meanAbsoluteError, 0.1) << r.name;
    EXPECT_EQ(ga.verdict, "good");
}

TEST(LumaDesign, TheSimplestGoalGivesAGentlerSurfaceWithANearlyAsGoodImage)
{
    DesignOptions fast;
    fast.sensitivity = false;
    LumaProject balanced = textProject();
    LumaProject simplest = textProject();
    simplest.design.goal = "simplest";
    auto a = calculateDesign(balanced, fast);
    auto b = calculateDesign(simplest, fast);
    ASSERT_TRUE(a) << a.message();
    ASSERT_TRUE(b) << b.message();
    const double limit = goalSettings(simplest).maxSlope;
    EXPECT_LE(b.value().design.surface.maxSlope, limit * 1.0001);
    EXPECT_LT(b.value().design.surface.maxSlope, a.value().design.surface.maxSlope);
    EXPECT_GT(b.value().analysis.metrics.ncc, a.value().analysis.metrics.ncc - 0.03)
        << b.value().analysis.metrics.ncc << " vs " << a.value().analysis.metrics.ncc;
    EXPECT_GT(b.value().analysis.metrics.ncc, 0.8);
}

// ---- The analysis's pieces ----

TEST(LumaAnalysis, TheImageRegionIsTheMiddleOfTheRecordedScreen)
{
    // A 30 x 15 screen over 1.5 times a 20 x 10 cell image: the image is cells 5..24 by 2.5..12.5.
    ScreenImage s;
    s.nx = 30;
    s.ny = 15;
    s.width = 0.3;
    s.height = 0.15;
    s.imageWidth = 0.2;
    s.imageHeight = 0.1;
    s.irradiance.assign(std::size_t(s.nx) * std::size_t(s.ny), 0.0);
    for (int j = 0; j < s.ny; ++j)
        for (int i = 0; i < s.nx; ++i)
            s.irradiance[std::size_t(j) * s.nx + i] = i >= 5 && i < 25 ? 1.0 + i : 0.0;
    const optics::Raster r = imageRegion(s, 20, 10);
    for (int j = 0; j < 10; ++j)
        for (int i = 0; i < 20; ++i)
            EXPECT_NEAR(r.at(i, j), 6.0 + i, 1e-12) << i << "," << j;
    const optics::Raster half = imageRegion(s, 10, 5);
    EXPECT_NEAR(half.at(0, 0), 6.5, 1e-12);  // two cells averaged
}

TEST(LumaAnalysis, AToleranceDropAddsItsLineAndAdvice)
{
    DesignAnalysis a;
    a.metrics.ncc = 0.9;
    addSensitivity(a, {{"light-angle", "The light turned by 0.5°", 0.6, 0.9, 0.004, 1.0, ""},
                       {"distance-nearer", "The projection surface 5 % nearer", 0.88, 0.9, 0.001, 0.98, ""}});
    ASSERT_EQ(a.sensitivity.size(), 2u);
    EXPECT_NE(a.sensitivity[0].summary.find("4.0 mm"), std::string::npos) << a.sensitivity[0].summary;
    ASSERT_FALSE(a.lines.empty());
    EXPECT_EQ(a.lines.back().id, "robustness");
    EXPECT_NEAR(a.lines.back().value, 0.3, 1e-12);
    EXPECT_EQ(a.lines.back().rating, "poor");
    ASSERT_FALSE(a.suggestions.empty());
    EXPECT_EQ(a.suggestions.back().id, "tolerance");
}

// ---- The service ----

TEST(LumaDesign, TheServiceDesignsAndServesTheResultsAndThePackageKeepsThem)
{
    TempDir dir;
    LumaForgeService service;
    ok(service.call("project.new", {{"name", "Designed"}}));
    ok(service.call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "LUMA"}}}}));
    ok(service.call("workflow.update", {{"stage", 3}, {"settings", {{"distance", 0.5}}}}));
    ok(service.call("workflow.update", {{"stage", 5}, {"settings", {{"quality", "preview"}}}}));

    const json f = ok(service.call("design.feasibility"));
    EXPECT_TRUE(f.value("canCalculate", false)) << f.dump(1);
    const json methods = ok(service.call("design.methods"));
    ASSERT_EQ(methods["methods"].size(), 2u);
    EXPECT_EQ(methods["methods"][0].value("id", std::string()), "transport");
    EXPECT_EQ(methods["methods"][1].value("id", std::string()), "multi-condition");  // phase 7
    EXPECT_TRUE(methods["objectives"].contains("weightNcc"));
    EXPECT_TRUE(ok(service.call("design.list")).empty());
    EXPECT_EQ(service.call("design.get")["error"].value("code", std::string()), "not-found");

    const json run = ok(service.call("design.run", {{"sensitivity", false}}));
    EXPECT_TRUE(run.value("current", false));
    const std::string id = run["design"].value("id", std::string());
    EXPECT_FALSE(run["description"].empty());
    EXPECT_TRUE(service.modified());
    const json list = ok(service.call("design.list"));
    ASSERT_EQ(list.size(), 1u);
    EXPECT_TRUE(list[0].value("current", false));
    EXPECT_EQ(ok(service.call("design.get"))["design"].value("id", std::string()), id);
    EXPECT_FALSE(ok(service.call("assembly.get")).value("blank", true));

    const json images = ok(service.call("design.images", {{"path", (dir.path / "images").string()}, {"values", true}}));
    EXPECT_EQ(images["written"].size(), 5u);
    for (const char* name : {"target.png", "validated.png", "predicted.png", "difference.png", "surface.png"})
        EXPECT_TRUE(fs::exists(dir.path / "images" / name)) << name;
    EXPECT_EQ(images["validated"].size(), std::size_t(images.value("nx", 0) * images.value("ny", 0)));
    const json report = ok(service.call("design.report", {{"path", (dir.path / "report.json").string()}}));
    EXPECT_EQ(report.value("format", std::string()), "lumaforge.design-report");
    EXPECT_TRUE(fs::exists(dir.path / "report.json"));

    // The package keeps the design and its grids.
    const fs::path file = dir.path / "designed.lumaforge";
    ok(service.call("project.save", {{"path", file.string()}}));
    LumaForgeService other;
    ok(other.call("project.open", {{"path", file.string()}}));
    const json again = ok(other.call("design.get"));
    EXPECT_EQ(again["design"].value("id", std::string()), id);
    EXPECT_TRUE(again.value("current", false));
    EXPECT_EQ(ok(other.call("design.images", {{"values", true}}))["validated"], images["validated"]);
    EXPECT_TRUE(ok(other.call("workflow.status"))["stages"][4].value("complete", false));

    // A second design releases the first one's grids; an impossible setup is refused.
    ok(service.call("design.run", {{"sensitivity", false}, {"corrections", 0}}));
    const json both = ok(service.call("design.list"));
    ASSERT_EQ(both.size(), 2u);
    EXPECT_FALSE(both[0].value("hasFiles", true));
    EXPECT_TRUE(both[1].value("hasFiles", false));
    EXPECT_EQ(service.call("design.images", {{"id", id}})["error"].value("code", std::string()), "failed-precondition");
    ok(service.call("workflow.update", {{"stage", 2}, {"settings", {{"preset", "ambient"}}}}));
    const json refused = service.call("design.run");
    EXPECT_EQ(refused["error"].value("code", std::string()), "failed-precondition");
    EXPECT_NE(refused["error"].value("message", std::string()).find("cannot be calculated"), std::string::npos);
    EXPECT_FALSE(ok(service.call("design.list"))[1].value("current", true));
}
