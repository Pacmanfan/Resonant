// Field-programmable computational networks and programmable operations (Prompt 37, sections 5 and
// 10; REQ-CHAT-20261128-166, RES-PHC-082..086): what the materials can change against the shunt law's
// closed forms (Y^E / (1 - k31^2 C^T / (C^T + C_s)), the loss factor's maximum, the strips' A sqrt(rho Y),
// the coupling coefficient of a 2 x 2 stiffness matrix), the network-response stage against the
// resonator's own peak, the class of a response from its asymptotes (receptance flat then -40 dB per
// decade, mobility +20 then -20), the realized weights of two inputs against the inverted dynamic
// stiffness, the feasibility of filters inside and outside the states' reach, and switching sequences
// whose revisits reproduce their keys and responses.
#include "computing/ComputingDesign.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/ComputingReconfiguration.h"
#include "coupling/ComputingRequests.h"
#include "coupling/FpcmMechanisms.h"
#include "mechanics/PiezoelectricMaterials.h"

#include "ProgrammableComputingFixture.h"

#include <gtest/gtest.h>

#include <Eigen/Dense>

#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;
using namespace programmable_computing_test;
using C = std::complex<double>;

namespace {

constexpr double kPi = std::numbers::pi;

computing::PhysicalComputingDesign read(const json& j)
{
    auto d = computing::designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    for (const auto& i : computing::validateDesign(d.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

// The strips of the fixture's region: two cells 15 mm x 10 mm x 0.5 mm of the shunted PZT-5A.
struct Strips {
    double Y = 0.0, k2 = 0.0, CT = 0.0, rho = 0.0;
    double geometry = 2.0 * 0.01 * 0.5e-3 / 0.015;  // two strips: w t / L each (m)
    double stiffness(double shuntCapacitance) const { return Y / (1.0 - k2 * CT / (CT + shuntCapacitance)) * geometry; }
    double open() const { return Y / (1.0 - k2) * geometry; }
    double shorted() const { return Y * geometry; }
};
Strips strips(const fpcm::Workspace& w)
{
    auto k = fpcmPiezoConstants(*w.material("pzt-shunted"));
    EXPECT_TRUE(k) << k.message();
    auto b = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value());
    EXPECT_TRUE(b);
    Strips s;
    s.Y = k.value().youngsModulus;
    s.k2 = k.value().k31Squared;
    s.CT = k.value().eps33T * 0.015 * 0.01 / 0.5e-3;
    s.rho = b.value().density;
    return s;
}

// The largest receptance of one mass on a spring with a damper: omega^2 = k / m - c^2 / (2 m^2).
double receptancePeakHz(double k, double m, double c) { return std::sqrt(k / m - c * c / (2.0 * m * m)) / (2.0 * kPi); }

const json* changeOf(const json& r, const char* id)
{
    for (const json& c : r["changes"])
        if (c["id"] == id)
            return &c;
    return nullptr;
}

// Two resonators on one programmed device: r1 on the shunted strips to the ground, r2 a fixed
// mass-resonator, joined by a fixed spring; forces on both, r1's displacement and velocity read.
// Configurations of the same network: receptance (short), mobility (short), both forces (short),
// receptance (open).
constexpr double kM1 = 1.0, kC1 = 125.0, kM2 = 0.5, kK2 = 2.0e7, kK12 = 5.0e6;
json twoResonatorDesign(const fpcm::Workspace& w)
{
    json d = computing::exampleDesignJson();
    const std::string rev = revisionOf(w, "pzt-shunted");
    d["devices"].push_back(
        {{"id", "pair"},
         {"backend", "mechanical.lumped-network"},
         {"network",
          {{"nodes",
            {{{"id", "r1"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", kM1}, {"damping", kC1}}}},
             {{"id", "r2"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", kM2}, {"stiffness", kK2}}}}}},
           {"couplings", {{{"id", "k12"}, {"kind", "spring"}, {"from", "r1"}, {"to", "r2"}, {"parameters", {{"stiffness", kK12}}}}}},
           {"inputs", {{{"id", "f1"}, {"node", "r1"}, {"quantity", "force"}}, {{"id", "f2"}, {"node", "r2"}, {"quantity", "force"}}}},
           {"outputs", {{{"id", "x1"}, {"node", "r1"}, {"quantity", "displacement"}}, {{"id", "v1"}, {"node", "r1"}, {"quantity", "velocity"}}}}}},
         {"encodings", {{{"kind", "amplitude"}, {"channels", {"f1", "f2"}}}}},
         {"programmableElements",
          {{{"id", "r1-strips"}, {"target", "r1"}, {"parameter", "stiffness"}, {"region", "strips"}, {"geometry", "axial-strip"}, {"materialRevision", rev}}}}});
    auto config = [&](const char* id, const char* shunt, std::vector<std::string> inputs, std::vector<std::string> outputs) {
        d["configurations"].push_back({{"id", id},
                                       {"device", "pair"},
                                       {"activeInputs", inputs},
                                       {"activeOutputs", outputs},
                                       {"materialStates", {{{"region", "strips"}, {"shunt", {{"kind", shunt}}}, {"materialRevision", rev}}}}});
    };
    config("receptance", "short", {"f1"}, {"x1"});
    config("mobility", "short", {"f1"}, {"v1"});
    config("both", "short", {"f1", "f2"}, {"x1"});
    config("receptance-open", "open", {"f1"}, {"x1"});
    return d;
}

}  // namespace

TEST(ComputingReconfiguration, WhatTheMaterialsCanChangeIsComputedFromTheirMechanism)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strips s = strips(w);
    // One mass on the strips: the element is the resonator's own spring to the ground.
    const auto tunable = read(tunableDesign(w));
    auto r = programmableChanges(tunable, w, "tunable");
    ASSERT_TRUE(r) << r.message();
    const json& t = r.value();
    EXPECT_EQ(t["programmable"], true);
    ASSERT_EQ(t["changes"].size(), 10u);
    const json& e = t["elements"][0];
    // Local stiffness: Y^E w t / L summed (short) to Y^E / (1 - k31^2) (open); on the declared bank's end, C_s = 50 nF.
    EXPECT_NEAR(e["stiffness"]["from"].get<double>(), s.shorted(), 1e-9 * s.shorted());
    EXPECT_NEAR(e["stiffness"]["to"].get<double>(), s.open(), 1e-9 * s.open());
    EXPECT_NEAR(e["stiffnessOnTheBank"]["to"].get<double>(), s.stiffness(5e-8), 1e-9 * s.open());
    // The effective coupling of the shunted element: k31^2 open, k31^2 C^T / (C^T + C_s) on the bank.
    EXPECT_NEAR(e["effectiveCoupling"]["open"].get<double>(), s.k2, 1e-12);
    EXPECT_NEAR(e["effectiveCoupling"]["bankMax"].get<double>(), s.k2 * s.CT / (s.CT + 5e-8), 1e-12);
    // The largest loss factor of a resistive shunt: k31^2 / (2 sqrt(1 - k31^2)), at the lowest mode with the cells short-circuited.
    const double f0 = std::sqrt(s.shorted() / kTunableMass) / (2.0 * kPi);
    EXPECT_NEAR(e["damping"]["frequencyHz"].get<double>(), f0, 1e-6 * f0);
    EXPECT_NEAR(e["damping"]["cellLossFactor"].get<double>(), s.k2 / (2.0 * std::sqrt(1.0 - s.k2)), 1e-9);
    EXPECT_NEAR(e["damping"]["resistance"].get<double>(), 1.0 / (std::sqrt(1.0 - s.k2) * 2.0 * kPi * f0 * s.CT), 1e-6);
    // The strips' wave impedance A sqrt(rho Y_eff).
    EXPECT_NEAR(e["waveImpedance"]["from"].get<double>(), 0.01 * 0.5e-3 * std::sqrt(s.rho * s.Y), 1e-9);
    EXPECT_NEAR(e["waveImpedance"]["ratio"].get<double>(), std::sqrt(1.0 / (1.0 - s.k2)), 1e-12);
    // The resonance moves by sqrt(1 / (1 - k31^2)).
    const json* res = changeOf(t, "resonant-frequencies");
    ASSERT_TRUE(res);
    EXPECT_EQ((*res)["supported"], "yes");
    EXPECT_NEAR((*res)["range"]["shifts"][0]["from"].get<double>(), f0, 1e-9 * f0);
    EXPECT_NEAR((*res)["range"]["shifts"][0]["ratio"].get<double>(), std::sqrt(1.0 / (1.0 - s.k2)), 1e-9);
    // What the mechanism cannot do is said, not approximated.
    EXPECT_EQ((*changeOf(t, "material-anisotropy"))["supported"], "no");
    EXPECT_NE((*changeOf(t, "material-anisotropy"))["reason"].get<std::string>().find("interface"), std::string::npos);
    EXPECT_EQ((*changeOf(t, "orientation-response"))["supported"], "no");
    EXPECT_EQ((*changeOf(t, "local-stiffness"))["supported"], "yes");
    EXPECT_EQ((*changeOf(t, "local-damping"))["supported"], "partly");
    EXPECT_EQ((*changeOf(t, "electromechanical-coupling"))["supported"], "partly");
    // The resonator's own spring is a support to the ground; no coupling path is programmed.
    EXPECT_EQ((*changeOf(t, "boundary-conditions"))["supported"], "partly");
    EXPECT_EQ((*changeOf(t, "coupling-paths"))["supported"], "no");

    // Two resonators joined by the strips: the path's coupling coefficient K12 / sqrt(K11 K22).
    const auto pair = read(programmableDesign(w));
    auto p = programmableChanges(pair, w, "mech-programmable");
    ASSERT_TRUE(p) << p.message();
    const json* path = changeOf(p.value(), "coupling-paths");
    ASSERT_TRUE(path);
    EXPECT_EQ((*path)["supported"], "partly");
    auto coefficient = [](double k) { return k / std::sqrt((4.0e4 + k) * (5.7e4 + k)); };
    EXPECT_NEAR((*path)["range"][0]["couplingCoefficient"]["from"].get<double>(), coefficient(s.shorted()), 1e-12);
    EXPECT_NEAR((*path)["range"][0]["couplingCoefficient"]["to"].get<double>(), coefficient(s.open()), 1e-12);
    EXPECT_EQ((*changeOf(p.value(), "boundary-conditions"))["supported"], "no");
    // Without the materials a programmed device is not assessed.
    EXPECT_FALSE(runComputingRequest(tunable, {{"kind", "programmability"}, {"device", "tunable"}}));
}

TEST(ComputingReconfiguration, TheChainEndsInTheNetworksResponseStageByStage)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strips s = strips(w);
    const auto d = read(tunableDesign(w));
    auto r = runComputingRequest(d, {{"kind", "program"}, {"configuration", "t-c1"}}, nullptr, &w);
    ASSERT_TRUE(r) << r.message();
    const json& p = r.value()["result"];
    ASSERT_EQ(p["mapping"].size(), 5u);
    for (const json& stage : p["mapping"])
        EXPECT_TRUE(stage["calculated"].get<bool>()) << stage.dump();
    EXPECT_EQ(p["mapping"][4]["stage"], "network response");
    // The network the 4 nF shunt programs: its mode and its largest response, against the closed forms.
    const double k = s.stiffness(4.0e-9);
    const json& net = p["network"];
    EXPECT_EQ(net["configurationKey"], p["configurationKey"]);
    EXPECT_NEAR(net["modes"][0]["undampedHz"].get<double>(), std::sqrt(k / kTunableMass) / (2.0 * kPi), 1e-9 * std::sqrt(k));
    EXPECT_NEAR(net["modes"][0]["dampingRatio"].get<double>(), kTunableDamping / (2.0 * std::sqrt(k * kTunableMass)), 1e-9);
    const double peak = receptancePeakHz(k, kTunableMass, kTunableDamping);
    EXPECT_NEAR(net["largestResponses"][0]["frequencyHz"].get<double>(), peak, 1e-5 * peak);
    EXPECT_NEAR(net["largestResponses"][0]["magnitude"].get<double>(), 1.0 / std::abs(C(k - std::pow(2.0 * kPi * peak, 2) * kTunableMass, 2.0 * kPi * peak * kTunableDamping)),
                1e-6 / k);
    // A resistive shunt has no network without a frequency: the stage says so instead of substituting one.
    json j = tunableDesign(w);
    j["configurations"].push_back({{"id", "t-lossy"},
                                   {"device", "tunable"},
                                   {"materialStates", {{{"region", "strips"}, {"shunt", {{"kind", "resistance"}, {"resistance", 1e4}}}, {"materialRevision", revisionOf(w, "pzt-shunted")}}}}});
    auto lossy = runComputingRequest(read(j), {{"kind", "program"}, {"configuration", "t-lossy"}, {"frequency", 1000.0}}, nullptr, &w);
    ASSERT_TRUE(lossy) << lossy.message();
    EXPECT_TRUE(lossy.value()["result"]["network"]["calculated"].get<bool>());
    EXPECT_EQ(lossy.value()["result"]["network"]["frequencyHz"], 1000.0);
}

TEST(ComputingReconfiguration, OneNetworkPerformsSeveralOperationsAndSeveralConfigurationsOne)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strips s = strips(w);
    json j = twoResonatorDesign(w);
    j["task"]["operations"].push_back({{"id", "mix"},
                                       {"kind", "interference-combination"},
                                       {"inputs", {"a", "b"}},
                                       {"outputs", {"s"}},
                                       {"parameters", {{"frequency", 900.0}}},
                                       {"precision", {{"metric", "absolute-error"}, {"tolerance", 0.05}}},
                                       {"references", {"analytical"}}});
    const auto d = read(j);
    auto r = operationProfile(d, &w, "mix", "pair");
    ASSERT_TRUE(r) << r.message();
    const json& prof = r.value();
    for (const char* part : {"task", "mechanism", "materialFamily", "structure", "inputEncodings", "controlVariables", "operatingRange", "outputMeasurement",
                             "decoder", "digitalReference", "fidelity", "limitations"})
        EXPECT_TRUE(prof.contains(part)) << part;
    EXPECT_EQ(prof["materialFamily"][0]["mechanism"], "piezoelectric.shunt-stiffness");
    std::map<std::string, json> byId;
    for (const json& row : prof["configurations"])
        byId[row["configuration"]] = row;
    // The receptance of r1 is flat at the low end and falls at 40 dB per decade: a low-pass.
    const json& rec = byId["receptance"]["responses"][0];
    EXPECT_EQ(rec["class"], "low-pass");
    EXPECT_NEAR(rec["lowSlopeDbPerDecade"].get<double>(), 0.0, 0.5);
    EXPECT_NEAR(rec["highSlopeDbPerDecade"].get<double>(), -40.0, 0.5);
    // The mobility of the same node in the same network rises at 20 and falls at 20 dB per decade: a band-pass.
    const json& mob = byId["mobility"]["responses"][0];
    EXPECT_EQ(mob["class"], "band-pass");
    EXPECT_NEAR(mob["lowSlopeDbPerDecade"].get<double>(), 20.0, 0.5);
    EXPECT_NEAR(mob["highSlopeDbPerDecade"].get<double>(), -20.0, 0.5);
    // Two forces: the weights the configuration realizes at 900 Hz, against the inverted dynamic stiffness.
    const double om = 2.0 * kPi * 900.0, k1 = s.shorted();
    Eigen::Matrix2cd D;
    D << C(k1 + kK12 - om * om * kM1, om * kC1), C(-kK12, 0.0), C(-kK12, 0.0), C(kK2 + kK12 - om * om * kM2, 0.0);
    const Eigen::Matrix2cd H = D.inverse();
    const json& weights = byId["both"]["interference"]["weights"];
    ASSERT_EQ(weights.size(), 2u);
    for (int i = 0; i < 2; ++i) {
        const C h(weights[i]["transfer"][0].get<double>(), weights[i]["transfer"][1].get<double>());
        EXPECT_NEAR(std::abs(h - H(0, i)), 0.0, 1e-9 * std::abs(H(0, i))) << i;
    }
    // Several configurations, one operation: the open state is the same low-pass, its resonance higher.
    const json& recOpen = byId["receptance-open"]["responses"][0];
    EXPECT_EQ(recOpen["class"], "low-pass");
    EXPECT_GT(recOpen["largest"]["frequencyHz"].get<double>(), rec["largest"]["frequencyHz"].get<double>());
    EXPECT_NE(byId["receptance"]["configurationKey"], byId["receptance-open"]["configurationKey"]);
}

TEST(ComputingReconfiguration, AnOperationIsAssessedFeasibleOnlyWithinWhatTheMaterialStatesReach)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strips s = strips(w);
    json j = tunableDesign(w);
    auto filter = [&](const char* id, double centre, double tolerance) {
        j["task"]["operations"].push_back({{"id", id},
                                           {"kind", "frequency-selective-filter"},
                                           {"inputs", {"x"}},
                                           {"outputs", {"y"}},
                                           {"parameters", {{"filterType", "band-pass"}, {"centerFrequency", centre}, {"bandwidth", 20.0}}},
                                           {"precision", {{"metric", "relative-rms"}, {"tolerance", tolerance}}},
                                           {"references", {"analytical"}}});
    };
    // The reach: the receptance peaks of the short-circuited and the open strips.
    const double lo = receptancePeakHz(s.shorted(), kTunableMass, kTunableDamping), hi = receptancePeakHz(s.open(), kTunableMass, kTunableDamping);
    filter("inside", 0.5 * (lo + hi), 1e-6);
    filter("outside", 2.0 * hi, 1e-6);
    filter("generous", 0.5 * (lo + hi), 100.0);
    const auto d = read(j);
    auto inside = operationProfile(d, &w, "inside", "tunable");
    ASSERT_TRUE(inside) << inside.message();
    const json& f = inside.value()["feasibility"];
    EXPECT_NEAR(f["reach"]["fromHz"].get<double>(), lo, 1e-5 * lo);
    EXPECT_NEAR(f["reach"]["toHz"].get<double>(), hi, 1e-5 * hi);
    EXPECT_EQ(f["verdict"], "reachable") << f.dump();
    auto outside = operationProfile(d, &w, "outside", "tunable");
    ASSERT_TRUE(outside) << outside.message();
    EXPECT_EQ(outside.value()["feasibility"]["verdict"], "not-reachable");
    auto generous = operationProfile(d, &w, "generous", "tunable");
    ASSERT_TRUE(generous) << generous.message();
    EXPECT_EQ(generous.value()["feasibility"]["verdict"], "achieved");
    EXPECT_FALSE(generous.value()["feasibility"]["achievedBy"].empty());
    // A combination of two inputs on a device with one input is not realizable, whatever its materials.
    auto combine = operationProfile(d, &w, "combine", "tunable");
    ASSERT_TRUE(combine) << combine.message();
    EXPECT_EQ(combine.value()["feasibility"]["verdict"], "not-realizable");
    // Through the request entry, and refused without the materials.
    auto viaRequest = runComputingRequest(d, {{"kind", "operation-profile"}, {"operation", "inside"}, {"device", "tunable"}}, nullptr, &w);
    ASSERT_TRUE(viaRequest) << viaRequest.message();
    EXPECT_EQ(viaRequest.value()["result"]["feasibility"]["verdict"], "reachable");
    EXPECT_FALSE(runComputingRequest(d, {{"kind", "operation-profile"}, {"operation", "inside"}, {"device", "tunable"}}));
}

TEST(ComputingReconfiguration, SwitchingBetweenConfigurationsIsReproducibleAndItsTransientIsComputed)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strips s = strips(w);
    const auto d = read(tunableDesign(w));
    SwitchingOptions o;
    o.switchEnergyPerCell = 2e-6;
    o.amplitude = 1.0;
    auto r = switchConfigurations(d, &w, {"t-open", "t-short", "t-open", "t-c1", "t-short"}, o);
    ASSERT_TRUE(r) << r.message();
    const json& x = r.value();
    EXPECT_TRUE(x["reproducible"].get<bool>());
    ASSERT_EQ(x["steps"].size(), 5u);
    EXPECT_EQ(x["steps"][2]["revisit"]["of"], 0);
    EXPECT_TRUE(x["steps"][2]["revisit"]["sameKey"].get<bool>());
    EXPECT_TRUE(x["steps"][2]["revisit"]["sameResponse"].get<bool>());
    EXPECT_EQ(x["steps"][4]["revisit"]["of"], 1);
    // Every switch changes both strips' shunts: two cells, twice the stated energy.
    const json& sw = x["steps"][1]["switch"];
    EXPECT_EQ(sw["cellCount"], 2);
    EXPECT_NEAR(sw["controlEnergy"]["value"].get<double>(), 4e-6, 1e-18);
    // The transient under the drive at the target's (damped) mode: its steady amplitude is the target's phasor, |1 / (k - m w^2 + j w c)|.
    const double k = s.shorted(), sigma = kTunableDamping / (2.0 * kTunableMass), om = std::sqrt(k / kTunableMass - sigma * sigma);
    const double expected = 1.0 / std::abs(C(k - om * om * kTunableMass, om * kTunableDamping));
    EXPECT_NEAR(sw["transient"]["steady"]["after"]["predicted"].get<double>(), expected, 1e-6 * expected);
    EXPECT_NEAR(sw["transient"]["steady"]["after"]["measured"].get<double>(), expected, 0.02 * expected);
    EXPECT_TRUE(sw["transient"]["cost"]["settlingTime"].is_number());
    // The response of each step is its own network's: the open strips' mode.
    EXPECT_NEAR(x["steps"][0]["response"]["modes"][0]["undampedHz"].get<double>(), std::sqrt(s.open() / kTunableMass) / (2.0 * kPi), 1e-6);
    // One device only.
    const auto pair = read(programmableDesign(w));
    EXPECT_FALSE(switchConfigurations(pair, &w, {"prog-open", "coupled"}, o));
}
