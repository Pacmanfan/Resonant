// Nonlinear physical processing (Prompt 37, section 8; REQ-CHAT-20261128-169, RES-PHC-088..093): a
// hardening (Duffing) resonator's sweeps against its first harmonic balance - the jumps at the ends
// of the band where three steady amplitudes exist, the two responses reached from different initial
// states, the amplitude sweep's gain and linear operating range, the sensitivity to the cubic
// coefficient (the harmonic balance differentiated) - two coupled hardening resonators whose peaks
// move with the drive, the register of operations, and a bistable element whose linear stiffness a
// material state programs: its switching force against 2|k1|/3 sqrt(|k1|/3k3) of each state, and a
// pulse that switches the element in one state and not in the other.
#include "computing/ComputingDesign.h"
#include "coupling/ComputingNonlinear.h"
#include "coupling/ComputingNonlinearResponse.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/ComputingRequests.h"
#include "coupling/FpcmMechanisms.h"
#include "oscillators/Nonlinear.h"

#include "ProgrammableComputingFixture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
// A 100 Hz resonator, 1 % damping, its cubic spring a tenth of the linear one at 0.32 mm (illustrative).
constexpr double kM = 1.0, kF0 = 100.0, kZeta = 0.01, kScale = 1e-3;
const double kK = kM * std::pow(2.0 * kPi * kF0, 2), kC = 2.0 * kZeta * std::sqrt(kK * kM), kK3 = kK / (kScale * kScale);

json duffingDevice(const std::string& id, int coordinates)
{
    json nodes = json::array(), couplings = json::array();
    for (int i = 0; i < coordinates; ++i) {
        const std::string x = "x" + std::to_string(i + 1);
        nodes.push_back({{"id", x}, {"kind", "mass"}, {"parameters", {{"mass", kM}}}});
        couplings.push_back({{"id", "cubic" + std::to_string(i + 1)}, {"kind", "polynomial-spring"}, {"from", x}, {"parameters", {{"linear", kK}, {"cubic", kK3}}}});
        couplings.push_back({{"id", "loss" + std::to_string(i + 1)}, {"kind", "damper"}, {"from", x}, {"parameters", {{"damping", kC}}}});
    }
    if (coordinates == 2)
        couplings.push_back({{"id", "k12"}, {"kind", "spring"}, {"from", "x1"}, {"to", "x2"}, {"parameters", {{"stiffness", 0.3 * kK}}}});
    return {{"id", id},
            {"backend", "mechanical.nonlinear-network"},
            {"network",
             {{"nodes", nodes},
              {"couplings", couplings},
              {"inputs", json::array({{{"id", "push"}, {"node", "x1"}, {"quantity", "force"}}})},
              {"outputs", json::array({{{"id", "pos"}, {"node", "x1"}, {"quantity", "displacement"}}})}}}};
}

computing::PhysicalComputingDesign read(const json& j)
{
    auto d = computing::designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    for (const auto& i : computing::validateDesign(d.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

computing::PhysicalComputingDesign duffingDesign()
{
    json j = {{"format", computing::kDesignFormat},
              {"version", 1},
              {"id", "duffing"},
              {"task", {{"id", "t"}, {"representations", json::array()}, {"operations", json::array()}}},
              {"devices", json::array({duffingDevice("one", 1), duffingDevice("two", 2)})},
              {"configurations", json::array({{{"id", "d1"}, {"device", "one"}}, {{"id", "d2"}, {"device", "two"}}})}};
    return read(j);
}

const oscillators::DuffingOscillator kDuffing{kM, kC, kK, kK3};

double nearestRoot(double force, double omega, double a)
{
    double best = 0.0;
    for (const auto& b : oscillators::duffingResponse(kDuffing, force, omega))
        if (best == 0.0 || std::abs(b.amplitude - a) < std::abs(best - a))
            best = b.amplitude;
    return best;
}

}  // namespace

TEST(ComputingNonlinearResponse, AHardeningResonatorJumpsWhereItsHarmonicBalanceHasThreeAmplitudes)
{
    const auto d = duffingDesign();
    NonlinearResponseOptions o;
    o.points = 61;
    o.noiseRms = 0.05;  // N, against a drive of about 8 N
    o.noiseTrials = 4;
    o.sensitivity = false;
    auto r = nonlinearResponse(d, "d1", o);
    ASSERT_TRUE(r) << r.message();
    const json& x = r.value();
    EXPECT_NEAR(x["linearizedModesHz"][0].get<double>(), std::sqrt(kK / kM - std::pow(kC / (2.0 * kM), 2)) / (2.0 * kPi), 1e-6 * kF0);
    ASSERT_EQ(x["frequencyResponse"].size(), 2u);
    const json& top = x["frequencyResponse"][1];
    const double step = (1.6 - 0.6) * kF0 / 60.0;
    // The band of three steady amplitudes; the up sweep falls off its upper end, the down sweep jumps up at its lower end.
    ASSERT_TRUE(top["harmonicBalance"]["threeAmplitudeBand"].is_object()) << top["harmonicBalance"].dump();
    const double lo = top["harmonicBalance"]["threeAmplitudeBand"]["fromHz"], hi = top["harmonicBalance"]["threeAmplitudeBand"]["toHz"];
    bool upJump = false, downJump = false;
    for (const json& j : top["jumps"]) {
        const double a = std::min(j["from"].get<double>(), j["to"].get<double>()), b = std::max(j["from"].get<double>(), j["to"].get<double>());
        if (j["sweep"] == "up") {
            upJump = true;
            EXPECT_GE(hi, a - step) << j.dump();
            EXPECT_LE(hi, b + step) << j.dump();
        } else {
            downJump = true;
            EXPECT_GE(lo, a - step) << j.dump();
            EXPECT_LE(lo, b + step) << j.dump();
        }
    }
    EXPECT_TRUE(upJump && downJump) << top["jumps"].dump();
    EXPECT_TRUE(top["hysteresis"]["present"].get<bool>());
    // Away from the band each sweep point is the harmonic balance's one amplitude.
    const json& up = top["up"];
    for (size_t k = 0; k < up["frequencyHz"].size(); ++k) {
        const double f = up["frequencyHz"][k], w = 2.0 * kPi * f;
        if (f > lo - step && f < hi + step)
            continue;
        const auto roots = oscillators::duffingResponse(kDuffing, top["level"].get<double>(), w);
        ASSERT_EQ(roots.size(), 1u) << f;
        EXPECT_NEAR(up["amplitude"][k].get<double>(), roots[0].amplitude, 0.02 * roots[0].amplitude) << f;
    }
    // The low level stays near the linear resonance: one response, no jump.
    EXPECT_FALSE(x["frequencyResponse"][0]["hysteresis"]["present"].get<bool>());
    EXPECT_NEAR(x["frequencyResponse"][0]["peak"]["shift"].get<double>(), 1.0, step / kF0 + 0.005);
    // Initial-condition dependence in the band: from rest the lower response, from a large state the upper one.
    const json& co = x["coexistence"];
    ASSERT_TRUE(co.contains("fromRest")) << co.dump();
    EXPECT_TRUE(co["initialConditionDependent"].get<bool>());
    const double wC = 2.0 * kPi * co["frequencyHz"].get<double>(), level = co["level"].get<double>();
    const auto roots = oscillators::duffingResponse(kDuffing, level, wC);
    ASSERT_EQ(roots.size(), 3u);
    EXPECT_NEAR(co["fromRest"]["amplitude"].get<double>(), roots.front().amplitude, 0.02 * roots.front().amplitude);
    EXPECT_NEAR(co["fromLarge"]["amplitude"].get<double>(), roots.back().amplitude, 0.02 * roots.back().amplitude);
    // Weak force noise leaves the upper response where it was: tolerated, and repeatable to its spread.
    EXPECT_EQ(co["noise"]["keptUpperState"], 4);
    EXPECT_LT(co["noise"]["spread"].get<double>(), 0.01 * roots.back().amplitude);
    // A single well driven periodically here: deterministic.
    EXPECT_LT(x["chaos"]["largestLyapunovExponent"].get<double>(), 0.0);
}

TEST(ComputingNonlinearResponse, TheTransferDepartsFromLinearAsItsHarmonicBalanceSays)
{
    const auto d = duffingDesign();
    NonlinearResponseOptions o;
    o.points = 21;
    o.sensitivity = true;
    o.noiseRms = 0.0;
    auto r = nonlinearResponse(d, "d1", o);
    ASSERT_TRUE(r) << r.message();
    const json& t = r.value()["transfer"];
    const double w = 2.0 * kPi * t["frequencyHz"].get<double>();
    // The linear gain |1 / (k - m w^2 + j w c)|.
    const double gl = 1.0 / std::hypot(kK - kM * w * w, kC * w);
    EXPECT_NEAR(t["linearGain"].get<double>(), gl, 1e-9 * gl);
    // Every point of the rising sweep is a harmonic-balance amplitude of its drive (the one nearest).
    double hbLimit = 0.0;
    bool hbWithin = true;
    for (size_t k = 0; k < t["up"]["drive"].size(); ++k) {
        const double F = t["up"]["drive"][k], a = t["up"]["amplitude"][k];
        const double hb = nearestRoot(F, w, a);
        EXPECT_NEAR(a, hb, 0.02 * hb) << F;
        hbWithin = hbWithin && std::abs(hb / F / gl - 1.0) <= 0.05;
        if (hbWithin)
            hbLimit = F;
    }
    // The linear operating range: the harmonic balance's own, to the drive grid.
    EXPECT_EQ(t["operatingRange"]["linearUpTo"].get<double>(), hbLimit);
    // The sensitivity of the steady amplitude to the cubic coefficient, against the harmonic balance's (+1 %).
    const json& s = r.value()["sensitivity"];
    const double F = r.value()["frequencyResponse"].back()["level"], a0 = s["amplitude"];
    oscillators::DuffingOscillator stiffer = kDuffing;
    stiffer.cubic *= 1.01;
    double a1 = 0.0;
    for (const auto& b : oscillators::duffingResponse(stiffer, F, w))
        if (a1 == 0.0 || std::abs(b.amplitude - a0) < std::abs(a1 - a0))
            a1 = b.amplitude;
    const double expected = (a1 / nearestRoot(F, w, a0) - 1.0) / 0.01;
    for (const json& row : s["rows"])
        if (row["parameter"] == "cubic1.cubic")
            EXPECT_NEAR(row["normalized"].get<double>(), expected, 0.1 * std::abs(expected) + 0.01) << s.dump();
}

TEST(ComputingNonlinearResponse, CoupledHardeningResonatorsMoveTheirPeaksWithTheDrive)
{
    const auto d = duffingDesign();
    NonlinearResponseOptions o;
    o.points = 61;
    o.fromHz = 80.0;
    o.toHz = 160.0;
    o.sensitivity = false;
    auto r = nonlinearResponse(d, "d2", o);
    ASSERT_TRUE(r) << r.message();
    const json& x = r.value();
    // The linearized modes: sqrt(k / m) and sqrt((k + 2 k12) / m), lightly damped.
    ASSERT_EQ(x["linearizedModesHz"].size(), 2u);
    EXPECT_NEAR(x["linearizedModesHz"][0].get<double>(), kF0, 0.01);
    EXPECT_NEAR(x["linearizedModesHz"][1].get<double>(), kF0 * std::sqrt(1.6), 0.02);
    const double step = 80.0 / 60.0;
    const json& low = x["frequencyResponse"][0]["modes"];
    const json& high = x["frequencyResponse"][1]["modes"];
    ASSERT_EQ(low.size(), 2u);
    for (int i = 0; i < 2; ++i)
        EXPECT_NEAR(low[i]["peakHz"].get<double>(), low[i]["linearHz"].get<double>(), step + 0.5) << i;
    // The symmetric mode is shared equally between the two coordinates at a low drive.
    EXPECT_NEAR(low[0]["share"][0].get<double>(), 0.5, 0.05);
    // At the high drive the lower peak has moved up (hardening).
    ASSERT_GE(high.size(), 1u);
    EXPECT_GT(high[0]["shift"].get<double>(), low[0]["shift"].get<double>() + step / kF0);
    // The request entry runs it too, and carries the register.
    auto viaRequest = runComputingRequest(d, {{"kind", "nonlinear-response"}, {"configuration", "d1"}, {"points", 11}, {"sensitivity", false}});
    ASSERT_TRUE(viaRequest) << viaRequest.message();
    EXPECT_EQ(viaRequest.value()["result"]["format"], "resonant.computing-nonlinear-response");
    EXPECT_EQ(viaRequest.value()["result"]["operations"], nonlinearOperations());
    // Every nonlinear operation states its task, implementation, reference and validation.
    for (const json& op : nonlinearOperations()) {
        for (const char* part : {"task", "physicalImplementation", "reference", "validation", "status"})
            EXPECT_FALSE(op[part].get<std::string>().empty()) << op.dump();
    }
}

TEST(ComputingNonlinearResponse, AMaterialStateProgramsTheThresholdOfABistableElement)
{
    using namespace programmable_computing_test;
    const fpcm::Workspace w = programmableMaterials();
    auto k = fpcmPiezoConstants(*w.material("pzt-shunted"));
    ASSERT_TRUE(k) << k.message();
    const double geometry = 2.0 * 0.01 * 0.5e-3 / 0.015;
    const double kShort = k.value().youngsModulus * geometry, kOpen = kShort / (1.0 - k.value().k31Squared);
    // A snap-through element of negative linear stiffness k1 in parallel with the strips: bistable while k1 + k_strips < 0.
    const double k1 = -1.0e8, k3 = 1.0e14, m = 1.0, c = 2000.0;
    const std::string rev = revisionOf(w, "pzt-shunted");
    json j = {{"format", computing::kDesignFormat},
              {"version", 1},
              {"id", "programmed-snap"},
              {"task",
               {{"id", "t"},
                {"representations", json::array({{{"id", "f"}, {"kind", "real-vector"}, {"length", 2}, {"unit", "N"}}, {{"id", "bit"}, {"kind", "symbols"}, {"length", 2}, {"alphabet", 2}}})},
                {"operations", json::array({{{"id", "gate"}, {"kind", "threshold"}, {"inputs", {"f"}}, {"outputs", {"bit"}}, {"parameters", {{"level", 1.0e3}}}}})}}},
              {"devices",
               json::array({{{"id", "snap"},
                             {"backend", "mechanical.nonlinear-network"},
                             {"network",
                              {{"nodes", json::array({{{"id", "x"}, {"kind", "mass"}, {"parameters", {{"mass", m}}}}})},
                               {"couplings", json::array({{{"id", "dome"}, {"kind", "polynomial-spring"}, {"from", "x"}, {"parameters", {{"linear", k1}, {"cubic", k3}}}},
                                                          {{"id", "strips"}, {"kind", "spring"}, {"from", "x"}},
                                                          {{"id", "loss"}, {"kind", "damper"}, {"from", "x"}, {"parameters", {{"damping", c}}}}})},
                               {"inputs", json::array({{{"id", "push"}, {"node", "x"}, {"quantity", "force"}}})},
                               {"outputs", json::array({{{"id", "pos"}, {"node", "x"}, {"quantity", "displacement"}}})}}},
                             {"programmableElements",
                              json::array({{{"id", "strip-spring"}, {"target", "strips"}, {"parameter", "stiffness"}, {"region", "strips"}, {"geometry", "axial-strip"},
                                            {"materialRevision", rev}}})}}})},
              {"configurations",
               json::array({{{"id", "s-open"}, {"device", "snap"}, {"materialStates", {{{"region", "strips"}, {"shunt", {{"kind", "open"}}}, {"materialRevision", rev}}}}},
                            {{"id", "s-short"}, {"device", "snap"}, {"materialStates", {{{"region", "strips"}, {"shunt", {{"kind", "short"}}}, {"materialRevision", rev}}}}}})}};
    const auto d = read(j);
    auto staticForce = [&](double ks) {
        const double a = std::abs(k1 + ks);
        return 2.0 * a / 3.0 * std::sqrt(a / (3.0 * k3));
    };
    std::map<std::string, double> pulse;
    for (const auto& [id, ks] : std::map<std::string, double>{{"s-open", kOpen}, {"s-short", kShort}}) {
        auto r = runComputingRequest(d, {{"kind", "characterize"}, {"configuration", id}, {"basinGrid", 3}, {"noiseTrials", 4}}, nullptr, &w);
        ASSERT_TRUE(r) << id << ": " << r.message();
        const json& c2 = r.value()["result"];
        ASSERT_EQ(c2["stableStates"].get<int>(), 2) << id;
        ASSERT_TRUE(c2["loop"]["switchUp"].is_number() && c2["pulseThreshold"].is_number()) << c2.dump().substr(0, 3000);
        // The quasi-static loop's switching force against the closed form of the material state's linear stiffness.
        EXPECT_NEAR(c2["loop"]["switchUp"].get<double>(), staticForce(ks), 0.05 * staticForce(ks)) << id;
        pulse[id] = c2["pulseThreshold"].get<double>();
        EXPECT_TRUE(r.value()["result"].contains("materialStates")) << id;
    }
    // The open strips stiffen the element less negative: a lower threshold.
    ASSERT_LT(pulse["s-open"], pulse["s-short"]);
    // A pulse between the two thresholds switches the element in one material state and not in the other.
    const double between = std::sqrt(pulse["s-open"] * pulse["s-short"]);
    std::map<std::string, int> state;
    for (const char* id : {"s-open", "s-short"}) {
        auto r = runComputingRequest(d, {{"kind", "operation"}, {"operation", "gate"}, {"configuration", id}, {"inputs", {{"f", {between, 0.0}}}}}, nullptr, &w);
        ASSERT_TRUE(r) << id << ": " << r.message();
        const json& run = r.value()["result"];
        state[id] = run["physical"]["trials"][0]["state"].get<int>();
        // The operation reports the material state it ran on, and realizes its state's threshold.
        EXPECT_EQ(run["materialState"]["configuration"], id);
        EXPECT_NEAR(run["realizedThreshold"].get<double>(), pulse[id], 1e-6 * pulse[id]);
    }
    EXPECT_NE(state["s-open"], state["s-short"]);
}
