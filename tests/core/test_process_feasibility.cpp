// Fabrication processes and feasibility (REQ-CHAT-20261206-023, RES-OFAB-002, -004): the generic
// family templates are nominal and say so; each of the five classifications arises from its
// cause; alternatives are found; the three resolutions are kept apart; profiles round-trip
// through JSON; the as-made relief closes what the process cannot resolve.
#include "fabrication/ProcessFeasibility.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::fabrication;

namespace {

constexpr double kPi = 3.14159265358979323846;

MicroRelief grating(std::size_t period, std::size_t raised, double dx, double depth, std::size_t nx = 96, std::size_t ny = 8)
{
    MicroRelief r;
    r.nx = nx;
    r.ny = ny;
    r.dx = r.dy = dx;
    r.levels = {0.0, depth};
    r.height.resize(nx * ny);
    for (std::size_t j = 0; j < ny; ++j)
        for (std::size_t i = 0; i < nx; ++i)
            r.height[i + nx * j] = i % period < raised ? depth : 0.0;
    return r;
}

const FeasibilityCheck* check(const ProcessAssessment& a, const std::string& id)
{
    for (const FeasibilityCheck& c : a.checks)
        if (c.id == id)
            return &c;
    return nullptr;
}

ProcessProfile characterized()
{
    // A machine whose characterization showed 40 µm features where its family promises 30 µm.
    ProcessProfile p = *findProcessProfile(genericProcessProfiles(), "fiber-laser");
    p.id = "bench-fiber-laser";
    p.name = "Bench fiber laser";
    p.minFeature.demonstrated = {40e-6, "demonstrated", "test coupon 2026-12-01"};
    p.minGap.demonstrated = {40e-6, "demonstrated", "test coupon 2026-12-01"};
    p.maxDepth.demonstrated = {50e-6, "demonstrated", "test coupon 2026-12-01"};
    return p;
}

}  // namespace

TEST(ProcessFeasibility, TheGenericTemplatesAreNominalAndSaySo)
{
    const auto& list = genericProcessProfiles();
    ASSERT_EQ(list.size(), 10u);
    for (const char* id : {"fiber-laser", "uv-laser", "co2-laser", "ultrashort-laser", "photolithography", "greyscale-lithography",
                           "two-photon", "resin-printing", "diamond-turning", "replication-casting"}) {
        const ProcessProfile* p = findProcessProfile(list, id);
        ASSERT_NE(p, nullptr) << id;
        EXPECT_EQ(p->minFeature.nominal.basis, "nominal") << id;
        EXPECT_FALSE(p->minFeature.demonstrated.known()) << id;
        EXPECT_NE(p->minFeature.nominal.source.find("generic family template"), std::string::npos) << id;
        EXPECT_NE(p->limitations.back().find("nothing is demonstrated"), std::string::npos) << id;
        EXPECT_GT(p->minFeature.nominal.value, 0.0) << id;
        EXPECT_GT(p->maxDepth.nominal.value, p->depthStep.nominal.value) << id;
        // REQ-CHAT-20261206-027: every template states its type, minimum depth, repeatability,
        // roughness and output formats; nothing is characterized.
        EXPECT_FALSE(p->type.empty()) << id;
        EXPECT_TRUE(p->minDepth.nominal.known()) << id;
        EXPECT_TRUE(p->depthRepeatability.nominal.known()) << id;
        EXPECT_TRUE(p->roughness.nominal.known()) << id;
        EXPECT_FALSE(p->outputFormats.empty()) << id;
        EXPECT_EQ(p->calibrationStatus, "uncharacterized") << id;
        EXPECT_TRUE(p->device.empty() && p->material.empty()) << id;
    }
    // Conventional resin printing is not two-photon writing, and says so.
    const ProcessProfile* resin = findProcessProfile(list, "resin-printing");
    EXPECT_GE(resin->minFeature.nominal.value, 50 * findProcessProfile(list, "two-photon")->minFeature.nominal.value);
    EXPECT_NE(resin->limitations.front().find("distinct from two-photon"), std::string::npos);
    EXPECT_EQ(findProcessProfile(list, "replication-casting")->type, "replication");
    EXPECT_EQ(findProcessProfile(list, "no-such-process"), nullptr);
}

// Feasible: 10 µm lines of 0.6 µm depth by photolithography.
TEST(ProcessFeasibility, AReliefWithinEveryLimitIsFeasible)
{
    const ReliefInspection in = inspectRelief(grating(20, 10, 1e-6, 0.6e-6));
    const ProcessAssessment a =
        assessRelief(in, *findProcessProfile(genericProcessProfiles(), "photolithography"), genericProcessProfiles(), 0.01);
    EXPECT_EQ(a.classification, "feasible") << a.summary;
    EXPECT_TRUE(a.reasons.empty()) << a.reasons.front();
    EXPECT_TRUE(a.alternatives.empty());
    EXPECT_NEAR(a.designResolution, 10e-6, 1e-15);
    EXPECT_NEAR(a.processResolution, 1e-6, 1e-15);
    EXPECT_EQ(a.demonstratedResolution, 0.0);
    ASSERT_NE(check(a, "feature"), nullptr);
    EXPECT_EQ(check(a, "feature")->basis, "nominal");
    ASSERT_NE(check(a, "levels"), nullptr);
    EXPECT_EQ(check(a, "levels")->result, "pass");
    // Vertical steps are not judged as walls steeper than the process makes.
    EXPECT_EQ(check(a, "slope")->result, "pass");
    EXPECT_EQ(a.toJson()["resolutions"]["design"], a.designResolution);
}

// Feasible with reduced performance: every check passes, the simulated as-made loss is 20 %.
TEST(ProcessFeasibility, ASimulatedLossMakesItFeasibleWithReducedPerformance)
{
    const ReliefInspection in = inspectRelief(grating(20, 10, 1e-6, 0.6e-6));
    const ProcessAssessment a =
        assessRelief(in, *findProcessProfile(genericProcessProfiles(), "photolithography"), genericProcessProfiles(), 0.2);
    EXPECT_EQ(a.classification, "feasible-reduced");
    ASSERT_EQ(a.reasons.size(), 1u);
    EXPECT_NE(a.reasons[0].find("20.0 %"), std::string::npos) << a.reasons[0];
    EXPECT_EQ(a.toJson()["opticalLoss"], 0.2);
}

// Experimental: 35 µm features are within the family's nominal 30 µm but beyond the 40 µm this
// machine demonstrated.
TEST(ProcessFeasibility, BeyondTheDemonstratedButWithinTheNominalIsExperimental)
{
    const ReliefInspection in = inspectRelief(grating(14, 7, 5e-6, 10e-6, 140, 8));
    ASSERT_NEAR(in.smallestFeature, 35e-6, 1e-15);
    const ProcessProfile bench = characterized();
    std::vector<ProcessProfile> library = genericProcessProfiles();
    library.push_back(bench);
    const ProcessAssessment a = assessRelief(in, bench, library);
    EXPECT_EQ(a.classification, "experimental") << a.summary;
    ASSERT_NE(check(a, "feature"), nullptr);
    EXPECT_EQ(check(a, "feature")->result, "beyond-demonstrated");
    EXPECT_NE(check(a, "feature")->explanation.find("demonstrated only 40 µm"), std::string::npos) << check(a, "feature")->explanation;
    EXPECT_NEAR(a.processResolution, 30e-6, 1e-15);
    EXPECT_NEAR(a.demonstratedResolution, 40e-6, 1e-15);
    // Depth: within the demonstrated 50 µm, judged on it.
    EXPECT_EQ(check(a, "depth")->basis, "demonstrated");
    // The generic fiber laser (nominal only) would make it: an alternative.
    EXPECT_NE(std::find(a.alternatives.begin(), a.alternatives.end(), "fiber-laser"), a.alternatives.end());
}

// Not supported: 2 µm features by a CO2 laser; the processes that would make it are offered.
TEST(ProcessFeasibility, AFailedLimitIsNotSupportedAndAlternativesAreOffered)
{
    const ReliefInspection in = inspectRelief(grating(4, 2, 1e-6, 0.5e-6));
    const ProcessAssessment a =
        assessRelief(in, *findProcessProfile(genericProcessProfiles(), "co2-laser"), genericProcessProfiles());
    EXPECT_EQ(a.classification, "not-supported");
    EXPECT_EQ(check(a, "feature")->result, "fail");
    EXPECT_FALSE(a.reasons.empty());
    EXPECT_NE(a.summary.find("Not supported by the selected process"), std::string::npos) << a.summary;
    for (const char* id : {"photolithography", "two-photon"})
        EXPECT_NE(std::find(a.alternatives.begin(), a.alternatives.end(), id), a.alternatives.end()) << id;
    for (const char* id : {"co2-laser", "fiber-laser", "diamond-turning"})
        EXPECT_EQ(std::find(a.alternatives.begin(), a.alternatives.end(), id), a.alternatives.end()) << id;

    // A continuous relief on a process of discrete levels only.
    MicroRelief wave = grating(20, 10, 1e-6, 0.6e-6);
    wave.levels.clear();
    for (std::size_t k = 0; k < wave.height.size(); ++k)
        wave.height[k] = 0.3e-6 * (1.0 + std::sin(2.0 * 3.141592653589793 * static_cast<double>(k % wave.nx) / 20.0));
    const ProcessAssessment c =
        assessRelief(inspectRelief(wave), *findProcessProfile(genericProcessProfiles(), "photolithography"), genericProcessProfiles());
    EXPECT_EQ(c.classification, "not-supported");
    EXPECT_EQ(check(c, "continuous")->result, "fail");
    EXPECT_NE(std::find(c.alternatives.begin(), c.alternatives.end(), "greyscale-lithography"), c.alternatives.end());
}

// Insufficient data: a profile that does not state its minimum feature.
TEST(ProcessFeasibility, AnUnknownLimitIsInsufficientData)
{
    ProcessProfile p = *findProcessProfile(genericProcessProfiles(), "uv-laser");
    p.id = "new-machine";
    p.minFeature = ProcessLimit{};
    const ProcessAssessment a = assessRelief(inspectRelief(grating(40, 20, 1e-6, 1e-6)), p, genericProcessProfiles());
    EXPECT_EQ(a.classification, "insufficient-data");
    EXPECT_EQ(check(a, "feature")->result, "unknown");
    EXPECT_NE(check(a, "feature")->explanation.find("unknown"), std::string::npos);
    EXPECT_EQ(a.processResolution, 0.0);
}

TEST(ProcessFeasibility, ProfilesRoundTripThroughJsonAndBadOnesAreRefused)
{
    const ProcessProfile bench = characterized();
    auto back = processProfileFromJson(bench.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), bench.toJson());
    EXPECT_EQ(back.value().minFeature.demonstrated.source, "test coupon 2026-12-01");

    nlohmann::json bad = bench.toJson();
    bad["minFeature"]["demonstrated"]["basis"] = "guessed";
    EXPECT_FALSE(processProfileFromJson(bad));
    bad = bench.toJson();
    bad["maxDepth"]["nominal"]["value"] = -1.0;
    EXPECT_FALSE(processProfileFromJson(bad));
    bad = bench.toJson();
    bad.erase("id");
    EXPECT_FALSE(processProfileFromJson(bad));
    bad = bench.toJson();
    bad["maxLevels"] = "many";
    EXPECT_FALSE(processProfileFromJson(bad));
    // A value given without its basis is nominal; a missing limit is unknown.
    auto minimal = processProfileFromJson({{"id", "x"}, {"minFeature", {{"nominal", {{"value", 5e-6}}}}}});
    ASSERT_TRUE(minimal) << minimal.message();
    EXPECT_EQ(minimal.value().minFeature.nominal.basis, "nominal");
    EXPECT_FALSE(minimal.value().maxDepth.nominal.known());
}

// The as-made relief: runs narrower than the process resolves are closed, depths rounded to its
// step and clipped to its maximum.
TEST(ProcessFeasibility, TheAsMadeReliefLosesWhatTheProcessCannotMake)
{
    ProcessProfile p = *findProcessProfile(genericProcessProfiles(), "uv-laser");  // 10 µm features and gaps
    // Raised runs of 2 µm (narrower) and gaps of 18 µm (wider): every raised run disappears.
    MicroRelief r = grating(20, 2, 1e-6, 1e-6);
    AsMade made = asMadeRelief(r, p);
    ASSERT_EQ(made.changes.size(), 1u);
    // (The run at the grid's edge is cut by it: its width is unknown, it is kept.)
    for (std::size_t i = 2; i + 20 < r.nx; ++i)
        EXPECT_EQ(made.relief.at(i, 3), 0.0) << i;
    // Runs of 12 µm stay.
    r = grating(24, 12, 1e-6, 1e-6);
    made = asMadeRelief(r, p);
    EXPECT_TRUE(made.changes.empty());
    EXPECT_EQ(made.relief.height, r.height);

    // Steps of 2 µm over 1 µm samples on a process of 45° walls: each step's foot keeps a flank
    // falling 1 µm a sample; the tops and the floor between the flanks are unchanged.
    ProcessProfile wedge = p;
    wedge.minFeature = wedge.minGap = ProcessLimit{};
    wedge.maxSlope.nominal.value = 45.0 * kPi / 180.0;
    r = grating(24, 12, 1e-6, 2e-6);
    made = asMadeRelief(r, wedge);
    ASSERT_EQ(made.changes.size(), 1u);
    EXPECT_TRUE(made.relief.levels.empty());
    for (std::size_t i = 0; i < 12; ++i)
        EXPECT_NEAR(made.relief.at(24 + i, 3), 2e-6, 1e-18) << i;  // a top
    EXPECT_NEAR(made.relief.at(36, 3), 1e-6, 1e-15);              // the foot after it
    EXPECT_NEAR(made.relief.at(37, 3), 0.0, 1e-15);
    EXPECT_NEAR(made.relief.at(47, 3), 1e-6, 1e-15);              // the foot before the next top
    EXPECT_NEAR(made.relief.at(42, 3), 0.0, 1e-15);
    // Walls the process makes steeply enough are left alone.
    wedge.maxSlope.nominal.value = 70.0 * kPi / 180.0;
    r = grating(24, 12, 1e-6, 1e-6);
    EXPECT_TRUE(asMadeRelief(r, wedge).changes.empty());

    // A continuous ramp of 1.5 µm on a process with a 0.5 µm depth step and a 1 µm maximum depth.
    ProcessProfile coarse = p;
    coarse.minFeature = coarse.minGap = ProcessLimit{};
    coarse.depthStep.nominal.value = 0.5e-6;
    coarse.maxDepth.nominal.value = 1e-6;
    MicroRelief ramp = grating(4, 2, 1e-6, 1e-6, 16, 2);
    ramp.levels.clear();
    for (std::size_t i = 0; i < 16; ++i)
        ramp.height[i] = ramp.height[i + 16] = 0.1e-6 * static_cast<double>(i);
    made = asMadeRelief(ramp, coarse);
    EXPECT_EQ(made.changes.size(), 2u);
    for (std::size_t i = 0; i < 16; ++i) {
        const double expected = std::min(1e-6, 0.5e-6 * std::round(0.2 * static_cast<double>(i)));
        EXPECT_NEAR(made.relief.at(i, 0), expected, 1e-18) << i;
    }
}

// The checks of REQ-CHAT-20261206-027: the shallowest step, the edges' placement, the depth's
// scatter and the heat beside a cut are judged when the profile states them, listed when it does
// not; the material and the roughness when the caller states them; another material's
// demonstrated values are set aside.
TEST(ProcessFeasibility, TheSecondaryLimitsTheMaterialAndTheRoughnessAreJudged)
{
    const ReliefInspection in = inspectRelief(grating(20, 10, 1e-6, 0.6e-6));
    const auto& list = genericProcessProfiles();
    ProcessProfile litho = *findProcessProfile(list, "photolithography");
    ProcessAssessment a = assessRelief(in, litho, list);
    for (const char* id : {"min-depth", "repeatability", "positioning", "thermal"})
        ASSERT_NE(check(a, id), nullptr) << id;
    EXPECT_EQ(check(a, "positioning")->result, "pass");
    EXPECT_NEAR(check(a, "positioning")->required, 2e-6, 1e-15);  // a fifth of 10 µm
    EXPECT_TRUE(a.unstated.empty());

    // A heat-affected zone wider than half the gap bridges it: not supported.
    ProcessProfile hot = litho;
    hot.id = "hot";
    hot.heatAffected = ProcessLimit{{8e-6, "nominal", "test"}, {}};
    a = assessRelief(in, hot, list);
    EXPECT_EQ(check(a, "thermal")->result, "fail");
    EXPECT_EQ(a.classification, "not-supported");

    // A profile that states no positioning: listed, not judged, still feasible.
    ProcessProfile quiet = litho;
    quiet.positioning = ProcessLimit{};
    a = assessRelief(in, quiet, list);
    EXPECT_EQ(check(a, "positioning"), nullptr);
    ASSERT_EQ(a.unstated.size(), 1u);
    EXPECT_NE(a.unstated[0].find("Edge placement"), std::string::npos);
    EXPECT_EQ(a.classification, "feasible");
    EXPECT_EQ(a.toJson()["unstated"].size(), 1u);

    // The material: known to the process, or to be characterized.
    a = assessRelief(in, litho, list, -1.0, {"fused silica", 0.0});
    EXPECT_EQ(check(a, "material")->result, "pass");
    a = assessRelief(in, litho, list, -1.0, {"PMMA", 0.0});
    EXPECT_EQ(check(a, "material")->result, "unknown");
    EXPECT_EQ(a.classification, "insufficient-data");
    EXPECT_NE(check(a, "material")->explanation.find("characterize it on PMMA"), std::string::npos);

    // The roughness the optics tolerates against the process's.
    a = assessRelief(in, litho, list, -1.0, {"", 1e-9});
    EXPECT_EQ(check(a, "roughness")->result, "fail");
    a = assessRelief(in, litho, list, -1.0, {"", 20e-9});
    EXPECT_EQ(check(a, "roughness")->result, "pass");

    // A profile characterized on PMMA lends nothing to polycarbonate.
    ProcessProfile bench = characterized();
    bench.material = "PMMA";
    bench.materials.push_back("PMMA");
    bench.materials.push_back("polycarbonate");
    const ReliefInspection coarse = inspectRelief(grating(14, 7, 5e-6, 10e-6, 140, 8));
    a = assessRelief(coarse, bench, list, -1.0, {"PMMA", 0.0});
    EXPECT_EQ(check(a, "depth")->basis, "demonstrated");
    a = assessRelief(coarse, bench, list, -1.0, {"polycarbonate", 0.0});
    EXPECT_EQ(check(a, "depth")->basis, "nominal");
    EXPECT_EQ(check(a, "feature")->result, "pass");  // the 40 µm demonstrated on PMMA no longer applies
    bool said = false;
    for (const std::string& r : a.reasons)
        said = said || r.find("measured on PMMA, not on polycarbonate") != std::string::npos;
    EXPECT_TRUE(said);

    // The new fields round-trip.
    bench.calibrationStatus = "characterized";
    bench.measuredPerformance = nlohmann::json::array({{{"quantity", "minFeature"}, {"value", 40e-6}}});
    auto back = processProfileFromJson(bench.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), bench.toJson());
    nlohmann::json bad = bench.toJson();
    bad["calibrationStatus"] = "probably";
    EXPECT_FALSE(processProfileFromJson(bad));
}
