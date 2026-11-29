// The nonlinear resonance study kinds (REQ-CHAT-20261128-124, RES-ADS-007..009): sweeps with
// hysteresis, jumps, the branch and its bifurcations in one result; the stability study.
#include "coupling/AdaptiveStudies.h"
#include "oscillators/Nonlinear.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {
constexpr double kTwoPi = 6.28318530717958647692;

json sweepStudy()
{
    return {{"kind", "nonlinear-frequency-sweep"},
            {"model", {{"type", "duffing"}, {"mass", 1.0}, {"damping", 0.05}, {"stiffness", 1.0}, {"cubic", 0.5}}},
            {"force", 0.08},
            {"frequencyHz", {{"from", 0.8 / kTwoPi}, {"to", 1.6 / kTwoPi}, {"points", 41}}},
            {"tolerance", 1e-4}};
}
}  // namespace

TEST(AdaptiveResponseStudies, AFrequencySweepReportsHysteresisJumpsTheBranchAndItsBifurcations)
{
    auto run = runAdaptiveStudy(sweepStudy());
    ASSERT_TRUE(run) << run.message();
    const json& r = run.value();
    const json& c = r.at("curves");
    for (const char* name : {"up", "down", "linear", "branch"})
        ASSERT_TRUE(c.contains(name)) << name;
    EXPECT_EQ(c.at("up").at("frequencyHz").size(), 41u);
    EXPECT_GT(c.at("up").at("frequencyHz")[1].get<double>(), c.at("up").at("frequencyHz")[0].get<double>());
    EXPECT_LT(c.at("down").at("frequencyHz")[1].get<double>(), c.at("down").at("frequencyHz")[0].get<double>());
    // The hardening resonance: the up sweep's peak lies above the linear one, in frequency.
    const json& m = r.at("metrics");
    EXPECT_NEAR(m.at("linear.peakFrequencyHz").get<double>(), 1.0 / kTwoPi, 0.011 / kTwoPi);
    EXPECT_GT(m.at("up.peakFrequencyHz").get<double>(), 1.15 / kTwoPi);
    EXPECT_LT(m.at("up.peakAmplitude").get<double>(), m.at("linear.peakAmplitude").get<double>());
    EXPECT_LT(m.at("down.peakAmplitude").get<double>(), m.at("up.peakAmplitude").get<double>());
    // Hysteresis between the two saddle-node frequencies of the branch.
    ASSERT_TRUE(r.at("hysteresis").at("present").get<bool>());
    ASSERT_EQ(r.at("bifurcations").size(), 2u);
    const double upper = r.at("bifurcations")[0].at("frequencyHz").get<double>(), lower = r.at("bifurcations")[1].at("frequencyHz").get<double>();
    EXPECT_EQ(r.at("bifurcations")[0].at("kind"), "saddle-node");
    EXPECT_FALSE(r.at("bifurcations")[0].at("evidence").get<std::string>().empty());
    const double resolution = 0.02 / kTwoPi;
    EXPECT_NEAR(r.at("hysteresis").at("from").get<double>(), lower, 1.5 * resolution);
    EXPECT_NEAR(r.at("hysteresis").at("to").get<double>(), upper, 1.5 * resolution);
    // One jump per sweep, each labelled as an observation.
    ASSERT_EQ(r.at("jumps").size(), 2u);
    EXPECT_EQ(r.at("jumps")[0].at("sweep"), "up");
    EXPECT_NEAR(0.5 * (r.at("jumps")[0].at("from").get<double>() + r.at("jumps")[0].at("to").get<double>()), upper, 1.5 * resolution);
    EXPECT_NE(r.at("jumps")[0].at("note").get<std::string>().find("not a bifurcation"), std::string::npos);
    // The branch has stable and unstable points, and states what its stability means.
    int stable = 0, unstable = 0;
    for (const json& s : c.at("branch").at("stable"))
        (s.get<bool>() ? stable : unstable) += 1;
    EXPECT_GT(stable, 20);
    EXPECT_GT(unstable, 5);
    EXPECT_TRUE(c.at("branch").at("complete").get<bool>());
    EXPECT_NE(r.at("stabilityScope").get<std::string>().find("local"), std::string::npos);
    EXPECT_TRUE(r.at("warnings").empty());
    // The result's own study repeats it.
    auto again = runAdaptiveStudy(r.at("study"));
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().at("curves").at("up"), c.at("up"));
    EXPECT_EQ(again.value().at("bifurcations"), r.at("bifurcations"));
}

TEST(AdaptiveResponseStudies, AnAmplitudeSweepAndRefusals)
{
    json s = {{"kind", "nonlinear-amplitude-sweep"},
              {"model", {{"type", "duffing"}, {"mass", 1.0}, {"damping", 0.05}, {"stiffness", 1.0}, {"cubic", 0.5}}},
              {"frequencyHz", 1.2 / kTwoPi},
              {"force", {{"from", 0.01}, {"to", 0.26}, {"points", 26}}},
              {"tolerance", 1e-4}};
    auto run = runAdaptiveStudy(s);
    ASSERT_TRUE(run) << run.message();
    EXPECT_TRUE(run.value().at("hysteresis").at("present").get<bool>());
    ASSERT_EQ(run.value().at("bifurcations").size(), 2u);
    EXPECT_GT(run.value().at("bifurcations")[0].at("force").get<double>(), run.value().at("bifurcations")[1].at("force").get<double>());
    EXPECT_EQ(run.value().at("curves").at("up").at("force").size(), 26u);

    const auto reason = [](json study) { return validateAdaptiveStudy(study).message(); };
    json bad = sweepStudy();
    bad["frequencyHz"] = 1.0;
    EXPECT_NE(reason(bad).find("{from, to, points}"), std::string::npos);
    bad = sweepStudy();
    bad["frequencyHz"]["points"] = 4000;
    EXPECT_NE(reason(bad).find("3 to 400"), std::string::npos);
    bad = sweepStudy();
    bad["sweeps"] = {"sideways"};
    EXPECT_NE(reason(bad).find("'up' or 'down'"), std::string::npos);
    bad = sweepStudy();
    bad["sweeps"] = json::array();
    bad["branch"] = false;
    EXPECT_NE(reason(bad).find("no sweep and no branch"), std::string::npos);
    bad = sweepStudy();
    bad.erase("force");
    EXPECT_NE(reason(bad).find("'force'"), std::string::npos);
    bad = sweepStudy();
    bad["observe"] = "elsewhere";
    EXPECT_NE(reason(bad).find("elsewhere"), std::string::npos);
}

TEST(AdaptiveResponseStudies, TheStabilityStudyListsEquilibriaWithTheirLocalClassification)
{
    const json study = {{"kind", "stability"},
                        {"model",
                         {{"type", "network"},
                          {"coordinates", {{{"name", "x"}, {"mass", 1.0}}}},
                          {"dampers", {{{"mechanism", "viscous"}, {"from", "x"}, {"coefficient", 0.3}}}},
                          {"elements", {{{"kind", "polynomial-stiffness"}, {"name", "snap"}, {"from", "x"}, {"parameters", {{"linear", -2.0}, {"cubic", 0.5}}}}}}}},
                        {"guesses", {{-2.5}, {0.2}, {1.5}}}};
    auto run = runAdaptiveStudy(study);
    ASSERT_TRUE(run) << run.message();
    const json& e = run.value().at("equilibria");
    ASSERT_EQ(e.size(), 3u);
    EXPECT_EQ(e[1].at("classification"), "saddle");
    EXPECT_TRUE(e[0].at("stable").get<bool>());
    // A well oscillates at sqrt(8 k - c^2) / 2 rad/s.
    ASSERT_EQ(e[2].at("oscillationFrequenciesHz").size(), 1u);
    EXPECT_NEAR(e[2].at("oscillationFrequenciesHz")[0].get<double>(), 0.5 * std::sqrt(16.0 - 0.09) / kTwoPi, 1e-6);
    EXPECT_EQ(run.value().at("metrics").at("stable"), 2);
    EXPECT_NE(run.value().at("stabilityScope").get<std::string>().find("basin"), std::string::npos);
    json bad = study;
    bad["guesses"] = {{1.0, 2.0}};
    EXPECT_FALSE(validateAdaptiveStudy(bad));
    // The default guess is the origin: the hilltop here.
    json origin = study;
    origin.erase("guesses");
    auto top = runAdaptiveStudy(origin);
    ASSERT_TRUE(top);
    EXPECT_EQ(top.value().at("equilibria").size(), 1u);
    EXPECT_FALSE(top.value().at("equilibria")[0].at("stable").get<bool>());
}
