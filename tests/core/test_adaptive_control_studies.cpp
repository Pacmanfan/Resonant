// The control study kinds (REQ-CHAT-20261128-127, RES-ADS-015..019): a PID loop around a
// lumped plant with its metrics, its linear stability and its scope, the operating
// constraints, and the linearization study.
#include "coupling/AdaptiveStudies.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {
// A mass of 1 kg on a spring of 20 N/m with a damper of 0.4 N s/m, position-controlled.
json loopStudy()
{
    return {{"kind", "closed-loop"},
            {"plant", {{"model", {{"type", "duffing"}, {"mass", 1.0}, {"damping", 0.4}, {"stiffness", 20.0}}}}},
            {"sensor", {{"sampleRateHz", 200.0}, {"noiseRms", 1e-5}, {"seed", 3}}},
            {"controller", {{"kp", 60.0}, {"ki", 120.0}, {"kd", 6.0}, {"outputMin", -50.0}, {"outputMax", 50.0}, {"derivativeFilterTime", 0.01}}},
            {"actuator", {{"minimum", -50.0}, {"maximum", 50.0}, {"timeConstant", 0.01}, {"holdingPower", 0.1}}},
            {"setpoint", {{0.0, 0.0}, {0.5, 0.1}}},
            {"duration", 6.0},
            {"controlSampleTime", 0.005},
            {"samples", 600}};
}
}  // namespace

TEST(AdaptiveControlStudies, APidLoopReportsItsSignalsMetricsAndLinearStabilityWithItsScope)
{
    auto run = runAdaptiveStudy(loopStudy());
    ASSERT_TRUE(run) << run.message();
    const json& r = run.value();
    const json& m = r.at("metrics");
    // Integral action: no steady-state error on a step; the step metrics are those of this step.
    EXPECT_TRUE(m.at("stepMetricsValid").get<bool>());
    EXPECT_LT(std::abs(m.at("steadyStateError").get<double>()), 1e-4);
    EXPECT_GT(m.at("riseTime").get<double>(), 0.0);
    EXPECT_GT(m.at("settlingTime").get<double>(), m.at("riseTime").get<double>());
    EXPECT_LT(m.at("overshoot").get<double>(), 0.5);
    EXPECT_NEAR(r.at("series").at("output").back().get<double>(), 0.1, 1e-3);
    // In the steady state the actuator holds k x = 2 N: the effort and the energy account say so.
    EXPECT_NEAR(r.at("series").at("actuator").back().get<double>(), 20.0 * 0.1, 0.02);
    EXPECT_NEAR(m.at("controlEnergy").get<double>(), 0.1 * 6.0, 1e-6);  // the holding power for 6 s
    // True output, measurement and command are separate series.
    for (const char* key : {"setpoint", "output", "measured", "command", "actuator", "error", "saturated", "safetyState"})
        EXPECT_EQ(r.at("series").at(key).size(), r.at("series").at("time").size()) << key;
    // The linearized loop: stable, with margins and the statement of what they cover.
    const json& s = r.at("stability");
    EXPECT_TRUE(s.at("stable").get<bool>());
    EXPECT_LT(s.at("spectralRadius").get<double>(), 1.0);
    EXPECT_TRUE(s.at("operatingPointIsEquilibrium").get<bool>());
    EXPECT_GT(s.at("phaseMarginDeg").get<double>(), 20.0);
    EXPECT_GT(s.at("delayMargin").get<double>(), 0.005);
    EXPECT_NE(s.at("scope").get<std::string>().find("lineariz"), std::string::npos);
    EXPECT_NE(r.at("provenance").get<std::string>().find("no hardware"), std::string::npos);
    // A delay beyond the delay margin: the linear analysis says unstable, and the simulated error grows.
    json late = loopStudy();
    late["computationDelay"] = 1.5 * s.at("delayMargin").get<double>();
    late["controller"]["outputMin"] = nullptr;  // without limits, so that the growth is the linear loop's
    late["controller"]["outputMax"] = nullptr;
    late["actuator"] = {{"timeConstant", 0.01}};
    late["duration"] = 3.0;
    auto unstable = runAdaptiveStudy(late);
    if (unstable) {  // the growth may also end the integration: either way it is reported, not hidden
        EXPECT_FALSE(unstable.value().at("stability").at("stable").get<bool>());
        EXPECT_GT(unstable.value().at("metrics").at("rmsError").get<double>(), 10.0 * m.at("rmsError").get<double>());
        bool warned = false;
        for (const json& w : unstable.value().at("warnings"))
            warned = warned || w.get<std::string>().find("unstable") != std::string::npos;
        EXPECT_TRUE(warned);
    } else {
        EXPECT_NE(unstable.message().find("non-finite"), std::string::npos);
    }
    // The result's study reproduces it.
    auto again = runAdaptiveStudy(r.at("study"));
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().at("series").at("output"), r.at("series").at("output"));
}

TEST(AdaptiveControlStudies, DisturbancesSaturationAndOperatingConstraintsAreRecorded)
{
    // A constant 5 N disturbance from t = 2 s: integral action rejects it.
    json disturbed = loopStudy();
    disturbed["disturbance"] = {{"force", {{2.0, 5.0}}}};
    auto run = runAdaptiveStudy(disturbed);
    ASSERT_TRUE(run) << run.message();
    EXPECT_NEAR(run.value().at("series").at("output").back().get<double>(), 0.1, 2e-3);
    EXPECT_NEAR(run.value().at("series").at("actuator").back().get<double>(), 2.0 - 5.0, 0.05);
    // A setpoint the actuator cannot hold (k x = 20 N/m * 4 m = 80 N > 50 N): saturation is timed and the error remains.
    json far = loopStudy();
    far["plant"]["model"]["damping"] = 4.0;  // well damped, so that the run ends at rest
    far["setpoint"] = {{0.0, 0.0}, {0.5, 4.0}};
    auto limited = runAdaptiveStudy(far);
    ASSERT_TRUE(limited) << limited.message();
    EXPECT_GT(limited.value().at("metrics").at("saturationTime").get<double>(), 4.0);
    EXPECT_NEAR(limited.value().at("series").at("output").back().get<double>(), 50.0 / 20.0, 0.05);  // what 50 N can hold
    EXPECT_GT(limited.value().at("metrics").at("steadyStateError").get<double>(), 1.0);
    // An envelope on the output: leaving it faults the loop, the actuator goes to its safe value, the event is logged.
    json guarded = far;
    guarded["envelopes"] = {{{"signal", "output"}, {"maximum", 1.0}, {"holdoff", 0.05}}};
    auto faulted = runAdaptiveStudy(guarded);
    ASSERT_TRUE(faulted) << faulted.message();
    ASSERT_FALSE(faulted.value().at("events").empty());
    EXPECT_EQ(faulted.value().at("events")[0].at("state"), "fault");
    EXPECT_NEAR(faulted.value().at("series").at("actuator").back().get<double>(), 0.0, 1e-6);
    EXPECT_LT(std::abs(faulted.value().at("series").at("output").back().get<double>()), 0.5);  // released, it rings down towards rest
    // A sensor dropout with a measurement timeout: the sensor-invalid state is entered and left.
    json dropped = loopStudy();
    dropped["sensor"]["dropouts"] = {{2.0, 2.5}};
    dropped["measurementTimeout"] = 0.05;
    auto gap = runAdaptiveStudy(dropped);
    ASSERT_TRUE(gap) << gap.message();
    bool invalid = false, back = false;
    for (const json& e : gap.value().at("events")) {
        invalid = invalid || e.at("state") == "sensor-invalid";
        back = back || (invalid && e.at("state") == "normal");
    }
    EXPECT_TRUE(invalid);
    EXPECT_TRUE(back);
    bool hardware = false;
    for (const json& note : gap.value().at("notes"))
        hardware = hardware || note.get<std::string>().find("not a hardware safety function") != std::string::npos;
    EXPECT_TRUE(hardware);
    // Refusals.
    const auto reason = [](json s) { return validateAdaptiveStudy(s).message(); };
    json bad = loopStudy();
    bad["controller"]["type"] = "lqr";
    EXPECT_NE(reason(bad).find("PID"), std::string::npos);
    bad = loopStudy();
    bad["plant"]["controlledOutput"] = "x.temperature";
    EXPECT_NE(reason(bad).find("not a measurable output"), std::string::npos);
    bad = loopStudy();
    bad["controller"]["antiWindup"] = "hope";
    EXPECT_NE(reason(bad).find("clamp, back-calculation or none"), std::string::npos);
    bad = loopStudy();
    bad["actuator"]["hardwareChannel"] = 1;
    EXPECT_NE(reason(bad).find("no field 'hardwareChannel'"), std::string::npos);
    bad = loopStudy();
    bad.erase("controlSampleTime");
    EXPECT_NE(reason(bad).find("controlSampleTime"), std::string::npos);
}

TEST(AdaptiveControlStudies, TheLinearAnalysisGivesTheJacobianPolesAndRanks)
{
    // Duffing about the static deflection under a force F: k x0 + alpha x0^3 = F.
    const double m = 2.0, c = 0.3, k = 5.0, alpha = 7.0, x0 = 0.4, force = k * x0 + alpha * x0 * x0 * x0;
    const json study = {{"kind", "linear-analysis"},
                        {"model", {{"type", "duffing"}, {"mass", m}, {"damping", c}, {"stiffness", k}, {"cubic", alpha}}},
                        {"state", {x0, 0.0}},
                        {"input", {force}}};
    auto run = runAdaptiveStudy(study);
    ASSERT_TRUE(run) << run.message();
    const json& r = run.value();
    EXPECT_TRUE(r.at("equilibrium").get<bool>());
    const json& a = r.at("system").at("A");
    EXPECT_NEAR(a[0][1].get<double>(), 1.0, 1e-9);
    EXPECT_NEAR(a[1][0].get<double>(), -(k + 3 * alpha * x0 * x0) / m, 1e-6);
    EXPECT_NEAR(a[1][1].get<double>(), -c / m, 1e-8);
    EXPECT_NEAR(r.at("system").at("B")[1][0].get<double>(), 1.0 / m, 1e-9);
    EXPECT_TRUE(r.at("stable").get<bool>());
    EXPECT_TRUE(r.at("controllability").at("full").get<bool>());
    EXPECT_TRUE(r.at("observability").at("full").get<bool>());
    EXPECT_NEAR(r.at("poles")[0].at("real").get<double>(), -c / (2 * m), 1e-7);
    EXPECT_NE(r.at("scope").get<std::string>().find("local"), std::string::npos);
    // About a point that is not an equilibrium the result says so.
    json moving = study;
    moving["input"] = {0.0};
    auto off = runAdaptiveStudy(moving);
    ASSERT_TRUE(off);
    EXPECT_FALSE(off.value().at("equilibrium").get<bool>());
    EXPECT_FALSE(off.value().at("warnings").empty());
    json bad = study;
    bad["state"] = {1.0};
    EXPECT_FALSE(validateAdaptiveStudy(bad));
}
