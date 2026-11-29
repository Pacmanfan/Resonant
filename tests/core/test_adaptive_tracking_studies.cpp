// The resonance-tracking study kind (REQ-CHAT-20261128-126, RES-ADS-012..014): a simulated
// signal labelled synthetic with its tracking error against the model's truth, a supplied
// signal without one, and the refusals.
#include "coupling/AdaptiveStudies.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {
constexpr double kTwoPi = 6.28318530717958647692;

// A mode at 50 Hz, zeta = 0.02 (m = 1: k = (2 pi 50)^2, c = 2 zeta sqrt(k)), driven at 48 Hz.
json simulated(const char* method)
{
    const double k = std::pow(kTwoPi * 50.0, 2), c = 2 * 0.02 * std::sqrt(k);
    return {{"kind", "resonance-tracking"},
            {"tracker", {{"method", method}, {"windowSeconds", 0.5}, {"updateSeconds", 0.25}, {"minHz", 20.0}, {"maxHz", 120.0}, {"dampingRatio", 0.02}}},
            {"simulate",
             {{"model", {{"type", "duffing"}, {"mass", 1.0}, {"damping", c}, {"stiffness", k}}},
              {"excitation", {{"frequencyHz", 48.0}, {"amplitude", 1.0}}},
              {"duration", 4.0},
              {"sampleRateHz", 2000.0},
              {"noiseRms", 2e-7},
              {"seed", 4}}}};
}
}  // namespace

TEST(AdaptiveTrackingStudies, ASimulatedSignalIsLabelledSyntheticAndComparedWithTheModelsTruth)
{
    auto peak = runAdaptiveStudy(simulated("spectral-peak"));
    ASSERT_TRUE(peak) << peak.message();
    const json& r = peak.value();
    EXPECT_NE(r.at("provenance").get<std::string>().find("synthetic"), std::string::npos);
    EXPECT_NE(r.at("provenance").get<std::string>().find("not a measurement"), std::string::npos);
    EXPECT_EQ(r.at("trackedQuantity"), "response frequency");
    EXPECT_EQ(r.at("truth").at("quantity"), "response frequency");
    const json& e = r.at("estimates");
    ASSERT_EQ(e.at("frequencyHz").size(), 15u);  // (4 s - 0.5 s) / 0.25 s + 1
    EXPECT_NEAR(e.at("frequencyHz").back().get<double>(), 48.0, 0.01);  // the drive, not the 50 Hz mode
    EXPECT_EQ(e.at("state").back(), "locked");
    EXPECT_NEAR(r.at("metrics").at("meanLatency").get<double>(), 0.25, 1e-12);
    EXPECT_NEAR(r.at("metrics").at("updateRateHz").get<double>(), 4.0, 1e-9);
    // After the start-up transient (which rings at the mode's own frequency) the error is small.
    EXPECT_LT(std::abs(e.at("errorHz").back().get<double>()), 0.01);
    // The phase method on the same simulation reports the mode.
    auto phase = runAdaptiveStudy(simulated("phase"));
    ASSERT_TRUE(phase) << phase.message();
    EXPECT_EQ(phase.value().at("trackedQuantity"), "natural frequency");
    EXPECT_NEAR(phase.value().at("truth").at("frequencyHz").get<double>(), 50.0, 1e-6);
    EXPECT_NEAR(phase.value().at("estimates").at("frequencyHz").back().get<double>(), 50.0, 0.05);
    EXPECT_LT(std::abs(phase.value().at("estimates").at("errorHz").back().get<double>()), 0.05);
    // The same seed gives the same estimates; another seed, other noise.
    auto again = runAdaptiveStudy(r.at("study"));
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().at("estimates"), e);
    json other = simulated("spectral-peak");
    other["simulate"]["seed"] = 5;
    EXPECT_NE(runAdaptiveStudy(other).value().at("estimates").at("frequencyHz"), e.at("frequencyHz"));
}

TEST(AdaptiveTrackingStudies, ASuppliedSignalHasNoTruthAndInvalidStudiesAreRefused)
{
    std::vector<double> x;
    for (int i = 0; i < 4000; ++i)
        x.push_back(std::cos(kTwoPi * 77.0 * i / 2000.0));
    const json study = {{"kind", "resonance-tracking"},
                        {"tracker", {{"windowSeconds", 0.5}, {"minHz", 20.0}, {"maxHz", 200.0}}},
                        {"signal", {{"sampleRateHz", 2000.0}, {"response", x}}}};
    auto run = runAdaptiveStudy(study);
    ASSERT_TRUE(run) << run.message();
    EXPECT_TRUE(run.value().at("truth").is_null());
    EXPECT_FALSE(run.value().at("estimates").contains("errorHz"));
    EXPECT_TRUE(run.value().at("metrics").at("rmsErrorHz").is_null());
    EXPECT_NE(run.value().at("provenance").get<std::string>().find("supplied"), std::string::npos);
    EXPECT_NEAR(run.value().at("estimates").at("frequencyHz").back().get<double>(), 77.0, 1e-5);
    EXPECT_EQ(run.value().at("study").at("tracker").at("updateSeconds"), 0.25);  // the default written out

    const auto reason = [](json s) { return validateAdaptiveStudy(s).message(); };
    json bad = study;
    bad["simulate"] = json::object();
    EXPECT_NE(reason(bad).find("either"), std::string::npos);
    bad = study;
    bad["tracker"]["method"] = "phase";
    EXPECT_NE(reason(bad).find("damping ratio"), std::string::npos);
    bad["tracker"]["dampingRatio"] = 0.02;
    EXPECT_NE(reason(bad).find("needs an excitation"), std::string::npos);
    bad = study;
    bad["tracker"]["maxHz"] = 5000.0;
    EXPECT_NE(reason(bad).find("Nyquist"), std::string::npos);
    bad = study;
    bad["tracker"].erase("windowSeconds");
    EXPECT_NE(reason(bad).find("windowSeconds"), std::string::npos);
    bad = study;
    bad["signal"]["quantity"] = "pressure";
    EXPECT_NE(reason(bad).find("displacement, velocity or acceleration"), std::string::npos);
    // Noise alone: the study runs and says that no estimate is valid.
    json noise = simulated("spectral-peak");
    noise["simulate"].erase("excitation");
    noise["simulate"]["noiseRms"] = 1.0;
    auto none = runAdaptiveStudy(noise);
    ASSERT_TRUE(none) << none.message();
    EXPECT_EQ(none.value().at("metrics").at("valid"), 0);
    EXPECT_FALSE(none.value().at("warnings").empty());
}
