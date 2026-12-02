// Programmed networks (Prompt 37, REQ-CHAT-20261128-165, RES-PHC-060..063): the strips' stiffness
// from the material state (short: Y^E, open: Y^E / (1 - k31^2), resistive: complex), the programmed
// network's resonance and transfer against their closed forms, a resistive shunt resolved at each
// frequency, the resonant piston path against the three-coordinate network and the power balance,
// a two-dimensional array against the Kronecker sum of its chains, and an operation of the
// library on a programmed device reporting its material state and control conditions.
#include "acoustics/Medium.h"
#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/FpcmMechanisms.h"
#include "manipulators/Helmholtz.h"
#include "mechanics/PiezoelectricMaterials.h"

#include "ProgrammableComputingFixture.h"

#include <gtest/gtest.h>

#include <Eigen/Dense>

#include <algorithm>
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
constexpr double kMass = 1.0, kDamping = 2.0;  // the resonator's mass (kg) and own damper (N s/m), illustrative

// One mass whose spring to the ground is the two shunted strips, in three material states.
json resonatorDesign(const fpcm::Workspace& w, double resistance)
{
    json d = exampleDesignJson();
    const std::string rev = revisionOf(w, "pzt-shunted");
    d["devices"].push_back({{"id", "programmed-resonator"},
                            {"backend", "mechanical.lumped-network"},
                            {"network",
                             {{"nodes", {{{"id", "r"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", kMass}, {"damping", kDamping}}}}}},
                              {"inputs", {{{"id", "f"}, {"node", "r"}, {"quantity", "force"}}}},
                              {"outputs", {{{"id", "x"}, {"node", "r"}, {"quantity", "displacement"}}}}}},
                            {"encodings", {{{"kind", "amplitude"}, {"channels", {"f"}}}}},
                            {"programmableElements",
                             {{{"id", "r-strips"}, {"target", "r"}, {"parameter", "stiffness"}, {"region", "strips"}, {"geometry", "axial-strip"},
                               {"materialRevision", rev}}}}});
    auto config = [&](const char* id, json shunt) {
        d["configurations"].push_back(
            {{"id", id}, {"device", "programmed-resonator"}, {"materialStates", {{{"region", "strips"}, {"shunt", shunt}, {"materialRevision", rev}}}}});
    };
    config("r-open", {{"kind", "open"}});
    config("r-short", {{"kind", "short"}});
    config("r-resistive", {{"kind", "resistance"}, {"resistance", resistance}});
    d["task"]["operations"].push_back({{"id", "select-programmed"},
                                       {"kind", "frequency-selective-filter"},
                                       {"inputs", {"x"}},
                                       {"outputs", {"y"}},
                                       {"parameters", {{"filterType", "band-pass"}, {"centerFrequency", 1000.0}, {"bandwidth", 50.0}}},
                                       {"precision", {{"metric", "relative-rms"}, {"tolerance", 0.05}}},
                                       {"references", {"analytical", "simulated"}}});
    return d;
}

computing::PhysicalComputingDesign read(const json& j)
{
    auto d = computing::designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    for (const auto& i : computing::validateDesign(d.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

struct Strip {
    double Y = 0.0, k2 = 0.0, CT = 0.0, rho = 0.0;
};
Strip strip(const fpcm::Workspace& w)
{
    auto k = fpcmPiezoConstants(*w.material("pzt-shunted"));
    EXPECT_TRUE(k) << k.message();
    auto b = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value());
    EXPECT_TRUE(b);
    return {k.value().youngsModulus, k.value().k31Squared, k.value().eps33T * 0.015 * 0.01 / 0.5e-3, b.value().density};
}

constexpr double kGeometry = 2.0 * 0.01 * 0.5e-3 / 0.015;  // two strips: w t / L each (m)

}  // namespace

TEST(ComputingProgrammable, TheStripsStiffnessComesFromTheMaterialStateStageByStage)
{
    const fpcm::Workspace w = programmableMaterials();
    const auto d = read(resonatorDesign(w, 1e3));
    const Strip s = strip(w);
    auto shorted = programConfiguration(d, w, "r-short"), open = programConfiguration(d, w, "r-open");
    ASSERT_TRUE(shorted) << shorted.message();
    ASSERT_TRUE(open) << open.message();
    const ProgrammedElement& e = shorted.value().elements.at(0);
    EXPECT_NEAR(e.value.real(), s.Y * kGeometry, 1e-9 * s.Y * kGeometry);
    EXPECT_EQ(e.value.imag(), 0.0);
    EXPECT_NEAR(open.value().elements.at(0).value.real(), s.Y / (1.0 - s.k2) * kGeometry, 1e-9 * s.Y * kGeometry);
    EXPECT_FALSE(shorted.value().frequencyDependent());
    // The strips' own dynamics are reported: their first longitudinal resonance and their mass.
    EXPECT_NEAR(e.longitudinalResonanceHz, std::sqrt(s.Y / s.rho) / (2.0 * 0.015), 1e-6 * e.longitudinalResonanceHz);
    EXPECT_NEAR(e.stripMass, s.rho * 0.03 * 0.01 * 0.5e-3, 1e-12);
    // Every stage is in the chain: the setting's state, the constitutive response, the strip.
    ASSERT_EQ(e.chain.size(), 2u);
    EXPECT_EQ(e.chain[0]["state"]["shunt"]["kind"], "short");
    EXPECT_EQ(e.chain[0]["constitutive"]["properties"][0]["property"], "mechanical.stiffness");
    EXPECT_NEAR(e.chain[1]["strip"]["stiffness"][0].get<double>(), 0.5 * s.Y * kGeometry, 1e-9 * s.Y * kGeometry);
    const json j = shorted.value().toJson();
    EXPECT_EQ(j["stages"].size(), 5u);
    EXPECT_EQ(j["configurationKey"], computing::configurationKey(computing::normalizeDesign(d).value(), *d.configuration("r-short")));
}

TEST(ComputingProgrammable, TheProgrammedNetworkResonatesAndRespondsAsItsStiffnessSays)
{
    const fpcm::Workspace w = programmableMaterials();
    const auto d = read(resonatorDesign(w, 1e3));
    const Strip s = strip(w);
    auto resolved = resolveMaterialConfiguration(d, w);
    ASSERT_TRUE(resolved) << resolved.message();
    EXPECT_TRUE(computing::validateDesign(resolved.value().design).empty());
    for (const auto& [id, k] : std::map<std::string, double>{{"r-short", s.Y * kGeometry}, {"r-open", s.Y / (1.0 - s.k2) * kGeometry}}) {
        auto model = buildComputingModel(resolved.value().design, id);
        ASSERT_TRUE(model) << model.message();
        auto modes = computingModes(model.value());
        ASSERT_TRUE(modes) << modes.message();
        EXPECT_NEAR(modes.value().front().undampedHz, std::sqrt(k / kMass) / (2.0 * kPi), 1e-9 * std::sqrt(k / kMass)) << id;
        // H(omega; q, c) = 1 / (k - omega^2 m + j omega c), with the configuration's own key.
        const double f0 = std::sqrt(k / kMass) / (2.0 * kPi);
        const std::vector<double> f = {0.9 * f0, f0, 1.1 * f0};
        auto t = programmedTransfer(d, w, id, "f", "x", f);
        ASSERT_TRUE(t) << t.message();
        EXPECT_EQ(t.value().configurationKey, resolved.value().materials[id]["configurationKey"].get<std::string>());
        EXPECT_EQ(t.value().record.configurationKey, t.value().configurationKey);
        EXPECT_EQ(t.value().unit, "m per N");
        for (size_t i = 0; i < f.size(); ++i) {
            const double om = 2.0 * kPi * f[i];
            const C expected = 1.0 / C(k - om * om * kMass, om * kDamping);
            EXPECT_NEAR(std::abs(t.value().values[i] - expected), 0.0, 1e-9 * std::abs(expected)) << id << " " << f[i];
        }
    }
    // The shift between the two states is the shunt's: sqrt(1 / (1 - k31^2)).
    auto open = buildComputingModel(resolved.value().design, "r-open"), shorted = buildComputingModel(resolved.value().design, "r-short");
    const double ratio = computingModes(open.value()).value().front().undampedHz / computingModes(shorted.value()).value().front().undampedHz;
    EXPECT_NEAR(ratio, std::sqrt(1.0 / (1.0 - s.k2)), 1e-9);
}

TEST(ComputingProgrammable, AResistiveShuntIsResolvedAtEachFrequencyAndNeverInTime)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strip s = strip(w);
    const double f0 = std::sqrt(s.Y * kGeometry / kMass) / (2.0 * kPi);
    const double R = 1.0 / (2.0 * kPi * f0 * s.CT);  // omega R C^T = 1 near the resonance
    const auto d = read(resonatorDesign(w, R));
    auto withoutFrequency = resolveMaterialConfiguration(d, w);  // no frequency-independent network exists: it is left out, and said
    ASSERT_TRUE(withoutFrequency) << withoutFrequency.message();
    EXPECT_TRUE(withoutFrequency.value().unresolved.contains("r-resistive"));
    EXPECT_EQ(withoutFrequency.value().design.configuration("r-resistive"), nullptr);
    auto refused = programConfiguration(d, w, "r-resistive");
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("depends on the frequency"), std::string::npos);
    const std::vector<double> f = {0.95 * f0, f0, 1.05 * f0, 1.1 * f0};
    auto t = programmedTransfer(d, w, "r-resistive", "f", "x", f);
    ASSERT_TRUE(t) << t.message();
    for (size_t i = 0; i < f.size(); ++i) {
        auto at = programConfiguration(d, w, "r-resistive", f[i]);
        ASSERT_TRUE(at) << at.message();
        const C k = at.value().elements[0].value;
        EXPECT_GT(k.imag(), 0.0);
        // The loss factor of a resistive shunt is at most k31^2 / (2 sqrt(1 - k31^2)).
        EXPECT_LE(k.imag() / k.real(), s.k2 / (2.0 * std::sqrt(1.0 - s.k2)) * (1.0 + 1e-9));
        const double om = 2.0 * kPi * f[i];
        const C expected = 1.0 / (k - om * om * kMass + C(0.0, om * kDamping));
        EXPECT_NEAR(std::abs(t.value().values[i] - expected), 0.0, 1e-9 * std::abs(expected)) << f[i];
    }
    const auto& as = t.value().record.assumptions;
    EXPECT_TRUE(std::any_of(as.begin(), as.end(), [](const std::string& text) { return text.find("evaluated at each frequency") != std::string::npos; }));
    // An operation needs one network for all its analyses: refused, with the reason.
    OperationRequest request;
    request.operation = "select-programmed";
    request.configuration = "r-resistive";
    request.timeDomain = false;
    auto op = runProgrammedOperation(d, w, request);
    ASSERT_FALSE(op);
    EXPECT_NE(op.message().find("frequency"), std::string::npos) << op.message();
}

TEST(ComputingProgrammable, APistonPathCouplesTwoCavitiesAsItsThreeCoordinateNetworkSays)
{
    json j = exampleDesignJson();
    j["devices"].push_back(
        {{"id", "piston-pair"},
         {"backend", "acoustic.helmholtz-network"},
         {"network",
          {{"nodes",
            {{{"id", "A"},
              {"kind", "helmholtz-resonator"},
              {"parameters", {{"cavityRadius", 0.03}, {"cavityLength", 0.05}, {"neckRadius", 0.008}, {"neckLength", 0.02}}}},
             {{"id", "B"}, {"kind", "acoustic-cavity"}, {"parameters", {{"volume", 1e-4}}}}}},
           {"couplings",
            {{{"id", "p"}, {"kind", "acoustic-piston"}, {"from", "A"}, {"to", "B"},
              {"parameters", {{"radius", 0.01}, {"mass", 0.02}, {"stiffness", 3e5}, {"damping", 0.5}}}}}},
           {"inputs", {{{"id", "mouth"}, {"node", "A"}, {"quantity", "pressure"}}}},
           {"outputs", {{{"id", "pA"}, {"node", "A"}, {"quantity", "pressure"}}, {{"id", "pB"}, {"node", "B"}, {"quantity", "pressure"}}}}}},
         {"encodings", {{{"kind", "amplitude"}, {"channels", {"mouth"}}}}}});
    j["configurations"].push_back({{"id", "piston"}, {"device", "piston-pair"}});
    const auto d = read(j);
    ModelOptions o;
    o.viscous = false;
    auto model = buildComputingModel(d, "piston", o);
    ASSERT_TRUE(model) << model.message();
    // The closed form: q1 the volume in through A's neck, q2 the piston's volume from A to B.
    const acoustics::Medium air;
    manipulators::HelmholtzSpec a;
    a.cavityRadius = 0.03;
    a.cavityLength = 0.05;
    a.neckRadius = 0.008;
    a.neckLength = 0.02;
    a.density = air.density;
    a.soundSpeed = air.soundSpeed;
    a.viscosity = 0.0;
    const double S = kPi * 0.01 * 0.01;
    const double M1 = air.density * manipulators::helmholtzEffectiveLength(a) / a.neckArea();
    const double M2 = 0.02 / (S * S) + air.density * manipulators::connectorEffectiveLength(0.01, 0.0, 0.03, 0.0) / S;
    const double KA = air.density * air.soundSpeed * air.soundSpeed / a.volume(), KB = air.density * air.soundSpeed * air.soundSpeed / 1e-4;
    const double Kp = 3e5 / (S * S), Rp = 0.5 / (S * S);
    const double fp = std::sqrt((Kp + KA + KB) / M2) / (2.0 * kPi);  // near the piston path's own resonance
    const std::vector<double> f = {0.5 * fp, 0.9 * fp, fp, 1.1 * fp};
    auto tr = computingTransfer(model.value(), f);
    ASSERT_TRUE(tr) << tr.message();
    for (size_t i = 0; i < f.size(); ++i) {
        const double om = 2.0 * kPi * f[i];
        Eigen::Matrix2cd Z;
        Z << C(KA - om * om * M1, om * manipulators::helmholtzRadiationResistance(a, f[i])), C(-KA, 0.0), C(-KA, 0.0),
            C(KA + KB + Kp - om * om * M2, om * Rp);
        const Eigen::Vector2cd q = Z.fullPivLu().solve(Eigen::Vector2cd(1.0, 0.0));
        const C pA = KA * (q(0) - q(1)), pB = KB * q(1);
        EXPECT_NEAR(std::abs(tr.value().H[i](0, 0) - pA), 0.0, 1e-9 * std::abs(pA)) << f[i];
        EXPECT_NEAR(std::abs(tr.value().H[i](1, 0) - pB), 0.0, 1e-9 * std::abs(pB)) << f[i];
    }
    // The power balance holds with the suspension's loss as a mechanism of its own.
    computing::HarmonicSet drive;
    drive.frequencyHz = fp;
    drive.channels = {{"mouth", C(1.0, 0.0)}};
    auto h = computingHarmonic(model.value(), drive);
    ASSERT_TRUE(h) << h.message();
    EXPECT_LT(h.value().balanceResidual, 1e-9);
    EXPECT_GT(h.value().dissipated.at("suspension"), 0.0);
}

TEST(ComputingProgrammable, ATwoDimensionalArrayHasTheModesOfItsChainsKroneckerSum)
{
    // A 3 x 3 array of equal resonators (m, k0 to the ground) joined to their four neighbours by
    // springs kc: omega^2 = (k0 + kc (l_i + l_j)) / m, l in {0, 1, 3} (the path Laplacian of three).
    const double m = 0.1, k0 = 4.0e4, kc = 2.0e3;
    json j = exampleDesignJson();
    json nodes = json::array(), couplings = json::array();
    auto id = [](int r, int c) { return "n" + std::to_string(r) + std::to_string(c); };
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) {
            nodes.push_back({{"id", id(r, c)}, {"kind", "mass-resonator"}, {"parameters", {{"mass", m}, {"stiffness", k0}}}});
            if (c < 2)
                couplings.push_back({{"id", "h" + id(r, c)}, {"kind", "spring"}, {"from", id(r, c)}, {"to", id(r, c + 1)}, {"parameters", {{"stiffness", kc}}}});
            if (r < 2)
                couplings.push_back({{"id", "v" + id(r, c)}, {"kind", "spring"}, {"from", id(r, c)}, {"to", id(r + 1, c)}, {"parameters", {{"stiffness", kc}}}});
        }
    j["devices"].push_back({{"id", "array"},
                            {"backend", "mechanical.lumped-network"},
                            {"network",
                             {{"nodes", nodes},
                              {"couplings", couplings},
                              {"inputs", {{{"id", "f"}, {"node", "n00"}, {"quantity", "force"}}}},
                              {"outputs", {{{"id", "x"}, {"node", "n22"}, {"quantity", "displacement"}}}}}}});
    j["configurations"].push_back({{"id", "grid"}, {"device", "array"}});
    const auto d = read(j);
    auto model = buildComputingModel(d, "grid");
    ASSERT_TRUE(model) << model.message();
    auto modes = computingModes(model.value());
    ASSERT_TRUE(modes) << modes.message();
    ASSERT_EQ(modes.value().size(), 9u);
    std::vector<double> expected;
    for (double li : {0.0, 1.0, 3.0})
        for (double lj : {0.0, 1.0, 3.0})
            expected.push_back(std::sqrt((k0 + kc * (li + lj)) / m) / (2.0 * kPi));
    std::sort(expected.begin(), expected.end());
    for (size_t i = 0; i < 9; ++i)
        EXPECT_NEAR(modes.value()[i].undampedHz, expected[i], 1e-9 * expected[i]) << i;
}

TEST(ComputingProgrammable, AnOperationOnAProgrammedDeviceReportsItsMaterialStateAndControls)
{
    const fpcm::Workspace w = programmableMaterials();
    const auto d = read(resonatorDesign(w, 1e3));
    for (const char* id : {"r-open", "r-short"}) {
        OperationRequest request;
        request.operation = "select-programmed";
        request.configuration = id;
        request.timeDomain = false;
        auto run = runProgrammedOperation(d, w, request);
        ASSERT_TRUE(run) << run.message();
        const json& ms = run.value()["materialState"];
        EXPECT_EQ(ms["configuration"], id);
        EXPECT_EQ(ms["controlConditions"][0]["shunt"]["kind"], std::string(id) == "r-open" ? "open" : "short");
        EXPECT_EQ(ms["programmed"]["elements"][0]["id"], "r-strips");
        EXPECT_EQ(ms["configurationKey"], computing::configurationKey(computing::normalizeDesign(d).value(), *d.configuration(id)));
    }
    // The catalog states the strips and the piston as executed, with their references.
    EXPECT_EQ(computing::findKind(computing::CatalogSection::ProgrammableGeometry, "axial-strip")->status, "implemented");
    EXPECT_EQ(computing::findKind(computing::CatalogSection::Coupling, "acoustic-piston")->status, "implemented");
}
