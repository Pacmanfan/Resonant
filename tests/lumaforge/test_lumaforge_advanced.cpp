// LumaForge's advanced functionality (REQ-CHAT-20261206-019, RES-LUMA-010, RES-LUMA-012,
// RES-LUMA-013, RES-LUMA-020, RES-LUMA-022): one optic designed for several light conditions and
// checked under each, further lights in a scene, a material of the user's own, the experiment
// workspace's sweeps, the robustness analysis, the colour analysis and the propagation models.
// Every study traces the designed optic with the shared engine at preview fidelity.
#include "LumaConditions.h"
#include "LumaDesign.h"
#include "LumaForgeService.h"
#include "LumaProject.h"
#include "LumaScene.h"
#include "LumaStudies.h"
#include "PropagationModels.h"
#include "SimulationRecord.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <random>
#include <set>

namespace fs = std::filesystem;
using nlohmann::json;
using namespace lumaforge;
namespace optics = resonant::optics;

namespace {

constexpr double kDeg = 3.14159265358979323846 / 180.0;

struct TempDir {
    fs::path path;
    TempDir()
    {
        path = fs::temp_directory_path() / ("lumaforge-advanced-" + std::to_string(std::random_device()()));
        fs::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

json ok(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump().substr(0, 600);
    return reply.value("result", json());
}

// A word lit by sunlight through a PMMA plate, 0.5 m from a 200 x 100 mm image, at preview.
LumaProject textProject(const std::string& text = "LUMA")
{
    LumaProject p = LumaProject::create("Advanced");
    p.target.kind = "text";
    p.target.text = text;
    p.target.height = 0.1;
    p.projection.distance = 0.5;
    p.design.quality = "preview";
    return p;
}

// Two lights, two pictures: the sun 12° above and 12° below the optic's axis, a ring and a bar.
LumaProject twoConditionProject()
{
    LumaProject p = LumaProject::create("Two images");
    p.target.kind = "pattern";
    p.target.pattern = "ring";
    p.target.width = p.target.height = 0.2;
    p.projection.size = 0.2;
    p.projection.distance = 0.5;
    p.design.quality = "preview";
    p.light.parameters["tilt"] = 12.0 * kDeg;
    IlluminationConditionSettings c;
    c.id = "low-sun";
    c.name = "The sun 12° lower";
    c.light = {{"tilt", -12.0 * kDeg}};
    c.target.kind = "pattern";
    c.target.pattern = "line";
    p.design.advanced["conditions"] = json::array({c.toJson()});
    return p;
}

const MetricLine* line(const DesignAnalysis& a, const std::string& id)
{
    for (const MetricLine& l : a.lines)
        if (l.id == id)
            return &l;
    return nullptr;
}

}  // namespace

TEST(LumaConditions, FurtherConditionsAreCheckedAndEachIsTheProjectWithItsLightAndTarget)
{
    LumaProject p = twoConditionProject();
    ASSERT_TRUE(validateDesignAdvanced(p.design)) << validateDesignAdvanced(p.design).message();
    ASSERT_EQ(extraConditions(p).size(), 1u);
    EXPECT_TRUE(hasConditions(p));
    EXPECT_EQ(conditionName(p, 0), "Your light");
    EXPECT_EQ(conditionName(p, 1), "The sun 12° lower");
    const LumaProject c0 = conditionProject(p, 0), c1 = conditionProject(p, 1);
    EXPECT_FALSE(c0.design.advanced.contains("conditions"));
    EXPECT_EQ(c0.target.pattern, "ring");
    EXPECT_EQ(c1.target.pattern, "line");
    EXPECT_DOUBLE_EQ(c1.target.width, p.target.width);
    EXPECT_NEAR(c1.light.parameters.value("tilt", 0.0), -12.0 * kDeg, 1e-12);
    EXPECT_NEAR(c0.light.parameters.value("tilt", 0.0), 12.0 * kDeg, 1e-12);

    // Refused, each with its reason.
    auto refused = [&](const json& conditions, const std::string& words) {
        DesignSettings d = p.design;
        d.advanced["conditions"] = conditions;
        const Status s = validateDesignAdvanced(d);
        EXPECT_FALSE(s) << conditions.dump();
        EXPECT_NE(s.message().find(words), std::string::npos) << s.message();
    };
    refused(json::object(), "list");
    refused(json::array({{{"id", ""}, {"target", {{"kind", "text"}, {"text", "A"}}}}}), "id");
    refused(json::array({{{"id", "a"}, {"target", {{"kind", "image"}, {"image", "x.png"}}}}}), "picture");
    refused(json::array({{{"id", "a"}, {"light", {{"tilt", "up"}}}, {"target", {{"kind", "text"}, {"text", "A"}}}}}), "number");
    refused(json::array({{{"id", "a"}, {"weight", 50}, {"target", {{"kind", "text"}, {"text", "A"}}}}}), "weight");
    json four = json::array();
    for (int k = 0; k < 4; ++k)
        four.push_back({{"id", "c" + std::to_string(k)}, {"target", {{"kind", "text"}, {"text", "A"}}}});
    refused(four, "at most 3");
    refused(json::array({{{"id", "a"}, {"target", {{"kind", "text"}, {"text", "A"}}}}, {{"id", "a"}, {"target", {{"kind", "text"}, {"text", "B"}}}}}),
            "two conditions");

    // The design problem: one spec per condition, the multi-condition method chosen.
    auto task = designTask(p);
    ASSERT_TRUE(task) << task.message();
    ASSERT_EQ(task.value().conditions.size(), 2u);
    ASSERT_EQ(task.value().conditionSpecs.size(), 2u);
    EXPECT_EQ(task.value().conditions[1].id, "low-sun");
    EXPECT_GT(task.value().conditionSpecs[0].source.direction.y(), -1.0);
    EXPECT_NE(task.value().conditionSpecs[0].source.direction.y(), task.value().conditionSpecs[1].source.direction.y());
    EXPECT_FALSE(findDesignMethod("transport")->unsupported(task.value()).empty());
    EXPECT_TRUE(findDesignMethod("multi-condition")->unsupported(task.value()).empty());
    // A different condition is a different design input.
    LumaProject q = p;
    q.design.advanced["conditions"][0]["light"]["tilt"] = -15.0 * kDeg;
    EXPECT_NE(designInputHash(p), designInputHash(q));
}

TEST(LumaConditions, OneOpticShowsEachConditionsPictureUnderItsOwnLight)
{
    const LumaProject p = twoConditionProject();
    DesignOptions o;
    o.sensitivity = false;
    auto outcome = calculateDesign(p, o);
    ASSERT_TRUE(outcome) << outcome.message();
    const DesignOutcome& d = outcome.value();
    EXPECT_EQ(d.method, "multi-condition");
    ASSERT_EQ(d.conditions.size(), 2u);
    for (std::size_t k = 0; k < 2; ++k) {
        const ConditionCheck& c = d.conditions[k];
        std::printf("condition %zu %s: ncc %.3f ssim %.3f eff %.3f share %.2f own %.2f against [%.3f %.3f]\n", k, c.name.c_str(), c.metrics.ncc,
                    c.metrics.ssim, c.efficiency, c.share, c.ownFraction, c.ncc[0], c.ncc[1]);
        // Each picture resembles its own target far more than the other's.
        EXPECT_GT(c.metrics.ncc, 0.6) << c.name;
        EXPECT_GT(c.ncc[k] - c.ncc[1 - k], 0.25) << c.name;
        EXPECT_GT(c.efficiency, 0.1) << c.name;
        EXPECT_NEAR(c.share, 0.5, 0.2) << c.name;
    }
    const MetricLine* separation = line(d.analysis, "separation");
    ASSERT_NE(separation, nullptr);
    EXPECT_GT(separation->value, 0.25);
    EXPECT_NE(line(d.analysis, "condition-light"), nullptr);
    EXPECT_NE(line(d.analysis, "condition-low-sun"), nullptr);

    // Recorded with each condition's pictures; the second condition's images load.
    LumaProject recorded = p;
    auto entry = recordDesign(recorded, d);
    ASSERT_TRUE(entry) << entry.message();
    ASSERT_EQ(entry.value()["conditions"].size(), 2u);
    EXPECT_EQ(entry.value().value("method", std::string()), "multi-condition");
    auto second = designImages(recorded, entry.value(), 1);
    ASSERT_TRUE(second) << second.message();
    optics::Raster V(second.value().nx, second.value().ny), T(second.value().nx, second.value().ny);
    V.v = second.value().validated;
    T.v = second.value().target;
    EXPECT_NEAR(optics::compareImages(V, T).ncc, d.conditions[1].metrics.ncc, 0.05);
    EXPECT_FALSE(designImages(recorded, entry.value(), 2));
}

TEST(LumaMaterials, AMaterialOfYourOwnIsAConstantMediumThatTheDesignAndTheTraceUse)
{
    LumaProject p = textProject();
    p.design.material = kCustomMaterial;
    p.design.advanced["customMaterial"] = {{"name", "Casting resin"}, {"index", 1.56}, {"absorption", 2.0}};
    ASSERT_TRUE(validateDesignAdvanced(p.design));
    auto m = customMaterial(p.design.advanced["customMaterial"]);
    ASSERT_TRUE(m);
    EXPECT_EQ(m.value().name, "Casting resin");
    EXPECT_NEAR(m.value().extinction(), 2.0 * 550e-9 / (4 * 3.14159265358979323846), 1e-15);
    auto medium = projectMedium(p);
    ASSERT_TRUE(medium);
    // One index at every wavelength: no dispersion.
    EXPECT_NEAR(medium.value().index(450e-9).real(), 1.56, 1e-12);
    EXPECT_NEAR(medium.value().index(650e-9).real(), 1.56, 1e-12);
    // Without values: n = 1.5.
    LumaProject plain = textProject();
    plain.design.material = kCustomMaterial;
    EXPECT_NEAR(projectMedium(plain).value().index(550e-9).real(), 1.5, 1e-12);
    // Refused values.
    for (const json& bad : {json{{"index", 0.9}}, json{{"index", 3.5}}, json{{"absorption", -1}}, json("resin")}) {
        DesignSettings d = p.design;
        d.advanced["customMaterial"] = bad;
        EXPECT_FALSE(validateDesignAdvanced(d)) << bad.dump();
    }

    // The scene declares the medium and the engine traces the plate in it.
    auto built = buildScene(p);
    ASSERT_TRUE(built) << built.message();
    ASSERT_EQ(built.value().scene.media.size(), 1u);
    EXPECT_EQ(built.value().scene.media[0].value("id", std::string()), "custom");
    auto compiled = optics::compile(built.value().scene);
    ASSERT_TRUE(compiled) << compiled.message();
    // The design problem states it too, and a higher index bends more: the feasibility's index follows.
    auto task = designTask(p);
    ASSERT_TRUE(task) << task.message();
    ASSERT_EQ(task.value().spec.media.size(), 1u);
    EXPECT_NEAR(task.value().spec.media[0].value("n", 0.0), 1.56, 1e-12);
    bool named = false;
    for (const std::string& n : task.value().notes)
        named = named || n.find("your own material") != std::string::npos;
    EXPECT_TRUE(named);
}

TEST(LumaLights, FurtherLightsShineTogetherWithTheFirst)
{
    LumaProject p = textProject();
    p.light.preset = "laser";
    p.light.sources = json::array({{{"preset", "laser"}, {"parameters", {{"wavelength", 650e-9}, {"power", 0.002}}}}});
    auto built = buildScene(p);
    ASSERT_TRUE(built) << built.message();
    ASSERT_EQ(built.value().scene.sources.size(), 2u);
    EXPECT_EQ(built.value().scene.sources[1].id, "light-2");
    EXPECT_NEAR(built.value().scene.sources[1].power, 0.002, 1e-12);
    auto prepared = prepareSimulation(p);
    ASSERT_TRUE(prepared) << prepared.message();
    const optics::TraceResult r = optics::trace(prepared.value().compiled);
    // Both lights' power is emitted: 5 mW + 2 mW.
    EXPECT_NEAR(r.ledger.incident, 0.007, 0.0005);
    // An invalid further light is refused with its place.
    p.light.sources = json::array({{{"preset", "laser"}, {"parameters", {{"wavelength", 9.0}}}}});
    auto refused = buildScene(p);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("light.sources[0]"), std::string::npos) << refused.message();
}

class LumaStudiesTest : public ::testing::Test {
protected:
    static void SetUpTestSuite()
    {
        LumaProject p = textProject();
        DesignOptions o;
        o.sensitivity = false;
        auto outcome = calculateDesign(p, o);
        ASSERT_TRUE(outcome) << outcome.message();
        ASSERT_TRUE(recordDesign(p, outcome.value()));
        designed_ = new LumaProject(p);
    }
    static void TearDownTestSuite()
    {
        delete designed_;
        designed_ = nullptr;
    }
    static LumaProject* designed_;
};
LumaProject* LumaStudiesTest::designed_ = nullptr;

TEST_F(LumaStudiesTest, ASweepTracesTheDesignedOpticAtEachValueAndTheDesignedPointIsTheBest)
{
    ASSERT_NE(designed_, nullptr);
    const LumaProject& p = *designed_;
    const std::vector<SweepParameter> params = sweepParameters(p);
    std::set<std::string> ids;
    for (const SweepParameter& sp : params)
        ids.insert(sp.id);
    EXPECT_EQ(ids, (std::set<std::string>{"distance", "light-angle", "material"}));

    auto r = runSweep(p, "distance", {0.35, 0.5, 0.65});
    ASSERT_TRUE(r) << r.message();
    ASSERT_EQ(r.value().points.size(), 3u);
    for (const SweepPoint& pt : r.value().points)
        std::printf("distance %s: ncc %.3f eff %.3f shift %.4f\n", pt.label.c_str(), pt.ncc, pt.efficiency, pt.shift);
    // The design's own distance gives the sharpest picture; away from it the picture blurs.
    EXPECT_GT(r.value().points[1].ncc, 0.85);
    EXPECT_GT(r.value().points[1].ncc, r.value().points[0].ncc + 0.05);
    EXPECT_GT(r.value().points[1].ncc, r.value().points[2].ncc + 0.05);
    EXPECT_EQ(r.value().points[1].picture.nx, r.value().target.nx);

    // The sun's angle: the picture slides away as the sun moves.
    auto angle = runSweep(p, "light-angle", {0.0, 3.0 * kDeg});
    ASSERT_TRUE(angle) << angle.message();
    EXPECT_GT(angle.value().points[1].shift, angle.value().points[0].shift + 0.01);

    // Another material: a higher index bends more and the picture changes.
    auto material = runSweep(p, "material", {}, {"pmma", "polycarbonate"});
    ASSERT_TRUE(material) << material.message();
    EXPECT_GT(material.value().points[0].ncc, material.value().points[1].ncc + 0.02);
    EXPECT_EQ(material.value().points[1].label, "Polycarbonate");

    // Refused: an unknown parameter, a metal, too many points, no design.
    EXPECT_FALSE(runSweep(p, "wavelength", {500e-9}));
    EXPECT_FALSE(runSweep(p, "material", {}, {"aluminium"}));
    EXPECT_FALSE(runSweep(p, "distance", std::vector<double>(30, 0.5)));
    EXPECT_EQ(sweepValues(0.3, 0.7, 30).size(), 24u);
    EXPECT_FALSE(runSweep(textProject(), "distance", {0.5}));
}

TEST_F(LumaStudiesTest, TheRobustnessAnalysisTracesEveryChangeAgainstTheUnchangedOptic)
{
    ASSERT_NE(designed_, nullptr);
    auto r = robustnessAnalysis(*designed_);
    ASSERT_TRUE(r) << r.message();
    const RobustnessResult& rr = r.value();
    std::set<std::string> ids, groups;
    for (const RobustnessCase& c : rr.cases) {
        ids.insert(c.id);
        groups.insert(c.group);
        std::printf("%-20s ncc %.3f drop %+.3f %s\n", c.id.c_str(), c.ncc, c.drop, c.rating.c_str());
        EXPECT_NEAR(c.drop, rr.nominalNcc - c.ncc, 1e-12);
    }
    EXPECT_EQ(groups, (std::set<std::string>{"light", "placement", "manufacture", "material"}));
    for (const char* id : {"light-left", "light-right", "light-up", "distance-nearer", "distance-further", "optic-tilted", "optic-moved",
                           "relief-shallower", "relief-deeper", "ripple", "index-higher"})
        EXPECT_TRUE(ids.count(id)) << id;
    EXPECT_GT(rr.nominalNcc, 0.85);
    // A 1 mm sideways move of the optic moves the picture by about 1 mm, and changes the picture little.
    for (const RobustnessCase& c : rr.cases) {
        if (c.id == "optic-moved") {
            EXPECT_LT(c.drop, 0.1);
        }
        // A 0.5° turn of the light moves the picture by about L tan(0.5°) = 4.4 mm.
        if (c.id == "light-left") {
            EXPECT_NEAR(c.shift, 0.5 * std::tan(0.5 * kDeg), 0.003);
        }
    }
    EXPECT_FALSE(rr.summary.empty());
    EXPECT_TRUE(rr.verdict == "good" || rr.verdict == "fair" || rr.verdict == "poor");
}

TEST_F(LumaStudiesTest, TheColourAnalysisSeparatesTheChannelsByTheMaterialsDispersion)
{
    ASSERT_NE(designed_, nullptr);
    auto r = colourAnalysis(*designed_);
    ASSERT_TRUE(r) << r.message();
    const ColourStudy& c = r.value();
    ASSERT_EQ(c.chromatic.channels.size(), 3u);
    // PMMA's index falls from blue to red.
    EXPECT_GT(c.chromatic.channels[2].index, c.chromatic.channels[0].index);
    EXPECT_GT(c.chromatic.abbe, 40.0);
    EXPECT_LT(c.chromatic.abbe, 70.0);
    for (const auto& ch : c.chromatic.channels)
        EXPECT_GT(ch.toTarget.ncc, 0.6) << ch.wavelength;
    EXPECT_GT(c.chromatic.combined.width, 0);
    EXPECT_GT(c.chromatic.whiteLight.width, 0);
    const json j = c.toJson();
    EXPECT_EQ(j["channels"].size(), 3u);
    EXPECT_EQ(j.value("material", std::string()), "pmma");

    // A design out of date is refused, as is a project with no design.
    LumaProject changed = *designed_;
    changed.projection.distance = 0.6;
    EXPECT_FALSE(colourAnalysis(changed));
    EXPECT_FALSE(colourAnalysis(textProject()));
}

TEST(LumaPropagation, TheGeometricModelRunsAndWaveModelsAreDeclaredWithTheirReason)
{
    const auto& models = propagationModels();
    ASSERT_GE(models.size(), 2u);
    EXPECT_EQ(models.front().id, "geometric");
    EXPECT_TRUE(models.front().available);
    for (std::size_t k = 1; k < models.size(); ++k) {
        EXPECT_FALSE(models[k].available) << models[k].id;
        EXPECT_FALSE(models[k].unavailableReason.empty()) << models[k].id;
    }
    EXPECT_NE(findPropagationModel("scalar-wave"), nullptr);
    EXPECT_EQ(findPropagationModel("nonsense"), nullptr);

    // The estimate: lambda L / patch against the detail's size.
    LumaProject p = textProject();
    const DiffractionEstimate e = diffractionEstimate(p);
    EXPECT_NEAR(e.blur, e.wavelength * e.distance / e.patch, 1e-15);
    EXPECT_NEAR(e.ratio, e.blur / e.feature, 1e-12);
    EXPECT_EQ(e.regime, "geometric");
    EXPECT_GT(e.coherence, 0.0);
    EXPECT_TRUE(e.toJson().value("estimate", false));
    // Far away, a fine grid and a small optic: diffraction dominates.
    p.projection.distance = 20.0;
    p.design.quality = "validation";
    p.design.advanced["opticWidth"] = 0.02;
    p.design.advanced["opticHeight"] = 0.02;
    p.light.preset = "laser";
    p.light.parameters = json::object();
    const DiffractionEstimate far = diffractionEstimate(p);
    EXPECT_EQ(far.regime, "wave");
    EXPECT_NE(far.summary.find("speckle"), std::string::npos);
}

TEST(LumaAdvancedService, TheServiceSetsConditionsAndRunsTheStudies)
{
    TempDir dir;
    LumaForgeService service;
    ok(service.call("project.new", {{"name", "Studies"}}));
    ok(service.call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "LUMA"}}}}));
    ok(service.call("workflow.update", {{"stage", 3}, {"settings", {{"distance", 0.5}}}}));
    ok(service.call("workflow.update", {{"stage", 5}, {"settings", {{"quality", "preview"}}}}));

    // Conditions: listed, set, refused, cleared.
    json c = ok(service.call("conditions.get"));
    ASSERT_EQ(c["conditions"].size(), 1u);
    EXPECT_EQ(c["conditions"][0].value("name", std::string()), "Your light");
    const json second = {{"id", "low"}, {"name", "Low sun"}, {"light", {{"tilt", 0.2}}}, {"target", {{"kind", "text"}, {"text", "MOON"}}}};
    c = ok(service.call("conditions.set", {{"conditions", json::array({second})}}));
    ASSERT_EQ(c["conditions"].size(), 2u);
    EXPECT_EQ(c["conditions"][1]["target"].value("text", std::string()), "MOON");
    EXPECT_FALSE(service.call("conditions.set", {{"conditions", json::array({{{"id", "x"}, {"light", {{"tilt", 2.0}}}, {"target", {{"kind", "text"}, {"text", "A"}}}}})}})
                     .value("ok", true));
    EXPECT_FALSE(service.call("conditions.set", {{"conditions", json::array({{{"id", "x"}, {"light", {{"nonsense", 1.0}}}, {"target", {{"kind", "text"}, {"text", "A"}}}}})}})
                     .value("ok", true));
    ok(service.call("conditions.set", {{"conditions", json::array()}}));
    EXPECT_EQ(ok(service.call("conditions.get"))["conditions"].size(), 1u);

    // Studies need a design.
    EXPECT_FALSE(service.call("study.robustness").value("ok", true));
    ok(service.call("design.run", {{"sensitivity", false}}));
    const json params = ok(service.call("study.parameters"));
    EXPECT_GE(params.size(), 3u);
    const json sweep = ok(service.call("study.sweep", {{"parameter", "distance"}, {"from", 0.45}, {"to", 0.55}, {"steps", 2},
                                                       {"path", (dir.path / "sweep").string()}, {"record", true}}));
    ASSERT_EQ(sweep["points"].size(), 2u);
    EXPECT_TRUE(fs::exists(dir.path / "sweep" / "point-2.png"));
    EXPECT_TRUE(fs::exists(dir.path / "sweep" / "target.png"));
    EXPECT_FALSE(service.call("study.sweep", {{"parameter", "material"}}).value("ok", true));  // no materials given
    const json colour = ok(service.call("study.colour", {{"path", (dir.path / "colour").string()}}));
    EXPECT_EQ(colour["channels"].size(), 3u);
    EXPECT_TRUE(fs::exists(dir.path / "colour" / "colours.png"));
    const json studies = ok(service.call("study.list"));
    ASSERT_EQ(studies.size(), 1u);
    EXPECT_EQ(studies[0].value("study", std::string()), "sweep");
    const json models = ok(service.call("propagation.models"));
    EXPECT_GE(models["models"].size(), 2u);
    EXPECT_EQ(models["diffraction"].value("regime", std::string()), "geometric");
    EXPECT_FALSE(service.call("design.images", {{"condition", 1}}).value("ok", true));  // a design for one light
}
