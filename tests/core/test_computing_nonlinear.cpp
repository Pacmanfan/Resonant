// Nonlinear physical computing (REQ-CHAT-20261128-148, RES-PHC-031..035): a snap-through element
// as a threshold and a memory, characterized against closed forms (wells, barrier, static
// switching force), with its noise tolerance and initial-state dependence, and chaos told apart
// from a deterministic response by the largest Lyapunov exponent (Duffing-Holmes).
#include "computing/ComputingDesign.h"
#include "coupling/ComputingNonlinear.h"
#include "coupling/ComputingOperations.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant;
using namespace resonant::computing;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kMass = 0.01, kLinear = -100.0, kCubic = 1e7, kDamping = 0.8;  // damping ratio 0.28 in the wells: a clean snap

// The static switching force of x'' terms k1 x + k3 x^3 (k1 < 0): the largest restoring force on
// the way out of a well, 2 |k1| / 3 sqrt(|k1| / 3 k3).
double staticSwitchingForce() { return 2.0 * std::abs(kLinear) / 3.0 * std::sqrt(std::abs(kLinear) / (3.0 * kCubic)); }

json snapDevice(const std::string& id, double m, double k1, double k3, double c)
{
    return {{"id", id},
            {"backend", "mechanical.nonlinear-network"},
            {"network",
             {{"nodes", json::array({{{"id", "x"}, {"kind", "mass"}, {"parameters", {{"mass", m}}}}})},
              {"couplings", json::array({{{"id", "snap"}, {"kind", "polynomial-spring"}, {"from", "x"}, {"parameters", {{"linear", k1}, {"cubic", k3}}}},
                                         {{"id", "loss"}, {"kind", "damper"}, {"from", "x"}, {"parameters", {{"damping", c}}}}})},
              {"inputs", json::array({{{"id", "push"}, {"node", "x"}, {"quantity", "force"}}})},
              {"outputs", json::array({{{"id", "pos"}, {"node", "x"}, {"quantity", "displacement"}}})}}}};
}

PhysicalComputingDesign design()
{
    json task = {{"id", "t"},
                 {"representations", json::array({{{"id", "f"}, {"kind", "real-vector"}, {"length", 6}, {"unit", "N"}}, {{"id", "bit"}, {"kind", "symbols"}, {"length", 6}, {"alphabet", 2}}})},
                 {"operations", json::array({{{"id", "gate"}, {"kind", "threshold"}, {"inputs", {"f"}}, {"outputs", {"bit"}}, {"parameters", {{"level", staticSwitchingForce()}}}},
                                             {{"id", "store"}, {"kind", "hysteretic-memory"}, {"inputs", {"f"}}, {"outputs", {"bit"}}, {"parameters", {{"level", staticSwitchingForce()}}}}})}};
    json j = {{"format", kDesignFormat},
              {"version", 1},
              {"id", "nonlinear"},
              {"task", task},
              {"devices", json::array({snapDevice("snap", kMass, kLinear, kCubic, kDamping), snapDevice("holmes", 1.0, -1.0, 1.0, 0.3)})},
              {"configurations", json::array({{{"id", "c"}, {"device", "snap"}}, {{"id", "h"}, {"device", "holmes"}}})}};
    auto d = designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    for (const auto& i : validateDesign(d.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

}  // namespace

TEST(ComputingNonlinear, TheSnapThroughElementHasTwoStatesABarrierAndASwitchingForce)
{
    const auto d = design();
    NonlinearCharacterizationOptions o;
    o.noiseRms = 0.01;
    o.noiseTrials = 20;
    o.basinGrid = 5;
    auto r = characterizeNonlinear(d, "c", o);
    ASSERT_TRUE(r) << r.message();
    const json& c = r.value();
    // Wells at +-sqrt(|k1| / k3), the barrier at 0 (a saddle).
    ASSERT_EQ(c["stableStates"].get<int>(), 2);
    const double well = std::sqrt(std::abs(kLinear) / kCubic);
    EXPECT_NEAR(c["equilibria"][0]["displacement"].get<double>(), -well, 1e-9);
    EXPECT_NEAR(c["equilibria"][1]["displacement"].get<double>(), well, 1e-9);
    EXPECT_NEAR(c["equilibria"][2]["displacement"].get<double>(), 0.0, 1e-12);
    EXPECT_FALSE(c["equilibria"][2]["stable"].get<bool>());
    EXPECT_EQ(c["equilibria"][2]["classification"], "saddle");
    // A well's eigenvalues: -c/2m +- j sqrt(2|k1|/m - (c/2m)^2).
    const double decay = kDamping / (2.0 * kMass), wd = std::sqrt(2.0 * std::abs(kLinear) / kMass - decay * decay);
    const json& ev = c["equilibria"][0]["eigenvalues"];
    EXPECT_NEAR(ev[0][0].get<double>(), -decay, 1e-6);
    EXPECT_NEAR(std::abs(ev[0][1].get<double>()), wd, 1e-6 * wd);
    // The slow loop switches near the static force and back at its negative: the hysteresis.
    const double fc = staticSwitchingForce();
    EXPECT_NEAR(c["loop"]["switchUp"].get<double>() / fc, 1.0, 0.05);
    EXPECT_NEAR(c["loop"]["switchDown"].get<double>() / -fc, 1.0, 0.05);
    EXPECT_NEAR(c["loop"]["width"].get<double>() / (2.0 * fc), 1.0, 0.05);
    // A pulse's threshold, and its sensitivity: the static force scales as |k1|^{3/2} k3^{-1/2}.
    ASSERT_FALSE(c["pulseThreshold"].is_null());
    for (const auto& s : c["sensitivity"]) {
        if (s["parameter"] == "snap.linear") {
            EXPECT_NEAR(s["normalized"].get<double>(), 1.5, 0.15);
        }
        if (s["parameter"] == "snap.cubic") {
            EXPECT_NEAR(s["normalized"].get<double>(), -0.5, 0.1);
        }
    }
    // Noise: never below 80 % of the threshold, always above 120 %; in between the noise decides.
    const json& curve = c["noiseTolerance"]["curve"];
    EXPECT_EQ(curve.front()["switchingProbability"].get<double>(), 0.0);
    EXPECT_EQ(curve.back()["switchingProbability"].get<double>(), 1.0);
    // Initial states: both wells are reached from the grid.
    EXPECT_GT(c["initialStates"]["fractions"][0].get<double>(), 0.0);
    EXPECT_GT(c["initialStates"]["fractions"][1].get<double>(), 0.0);
}

TEST(ComputingNonlinear, ABistableElementComputesAThresholdAndHoldsABit)
{
    const auto d = design();
    const double fc = staticSwitchingForce();
    OperationRequest q;
    q.operation = "gate";
    q.configuration = "c";
    q.inputs = {{"f", {0.3 * fc, 0.6 * fc, 0.9 * fc, 1.3 * fc, 1.8 * fc, 2.5 * fc}}};
    auto r = runComputingOperation(d, q);
    ASSERT_TRUE(r) << r.message();
    // A pulse below the threshold leaves the element where it was; above it, it snaps.
    EXPECT_EQ(r.value()["physical"]["states"], json({0, 0, 0, 1, 1, 1}));
    EXPECT_EQ(r.value()["reference"]["states"], json({0, 0, 0, 1, 1, 1}));
    EXPECT_DOUBLE_EQ(r.value()["comparison"]["agreement"].get<double>(), 1.0);
    // The pulse's realized threshold lies near the static force (the pulse lasts ten well periods).
    EXPECT_NEAR(r.value()["realizedThreshold"].get<double>() / fc, 1.0, 0.1);
    EXPECT_LT(r.value()["energy"]["ledgerResidual"].get<double>(), 1e-5);
    EXPECT_EQ(r.value()["physical"]["record"]["computation"], "reduced-order");
    // A memory: set, hold under small pulses of either sign, reset, hold, set again.
    q.operation = "store";
    q.inputs = {{"f", {1.6 * fc, 0.4 * fc, -0.4 * fc, -1.6 * fc, 0.3 * fc, 2.0 * fc}}};
    auto m = runComputingOperation(d, q);
    ASSERT_TRUE(m) << m.message();
    EXPECT_EQ(m.value()["physical"]["states"], json({1, 1, 1, 0, 0, 1}));
    EXPECT_EQ(m.value()["reference"]["states"], json({1, 1, 1, 0, 0, 1}));
    // A linear backend refuses the nonlinear operations; nothing is substituted.
    EXPECT_EQ(executedOperations("mechanical.lumped-network").end(),
              std::find(executedOperations("mechanical.lumped-network").begin(), executedOperations("mechanical.lumped-network").end(), "threshold"));
}

TEST(ComputingNonlinear, ChaosIsToldApartFromADeterministicResponse)
{
    // Duffing-Holmes, x'' + 0.3 x' - x + x^3 = g cos(1.2 t): chaotic at g = 0.5 (Guckenheimer and
    // Holmes), periodic inside one well at g = 0.2.
    const auto d = design();
    auto model = buildNonlinearModel(d, "h");
    ASSERT_TRUE(model) << model.message();
    auto chaotic = largestLyapunovExponent(model.value().network, 0, 0.5, 1.2, 400.0, 100.0, {1.0});
    auto periodic = largestLyapunovExponent(model.value().network, 0, 0.2, 1.2, 400.0, 100.0, {1.0});
    ASSERT_TRUE(chaotic && periodic);
    EXPECT_GT(chaotic.value(), 0.05);
    EXPECT_LT(periodic.value(), 0.0);
    NonlinearCharacterizationOptions o;
    o.driveAmplitude = 0.5;
    o.driveFrequencyHz = 1.2 / (2.0 * kPi);
    o.basinGrid = 3;
    o.lyapunovPeriods = 300.0;
    auto c = characterizeNonlinear(d, "h", o);
    ASSERT_TRUE(c) << c.message();
    EXPECT_EQ(c.value()["chaos"]["regime"], "chaotic");
    EXPECT_GT(c.value()["chaos"]["predictionHorizon"]["seconds"].get<double>(), 0.0);
    o.driveAmplitude = 0.2;
    auto p = characterizeNonlinear(d, "h", o);
    ASSERT_TRUE(p);
    EXPECT_EQ(p.value()["chaos"]["regime"], "deterministic (non-chaotic)");
}
