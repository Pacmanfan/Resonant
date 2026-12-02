// Distributed physical systems, stage 4 (RES-DPS-021..025, REQ-CHAT-20261128-176): field-programmable
// materials in the nodes of a network, through the explicit chain control input -> material state ->
// constitutive response -> network response, with their costs and limits, and the comparison of
// coordinated against independently chosen material states. The expectations are closed forms (the
// open-to-short stiffness ratio 1 / (1 - k31^2), the resistive shunt's loss peak, a mass on its
// suspension, the membrane's impedance, the first-order transition) computed here, or energy balances.
#include "coupling/DistributedMaterials.h"
#include "coupling/DistributedNetwork.h"
#include "coupling/FpcmMechanisms.h"
#include "distributed/DistributedSystem.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <cmath>
#include <string_view>

using namespace resonant;
using namespace resonant::distributed;
using namespace resonant::coupling;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex J(0.0, 1.0);
constexpr double kL = 20e-3, kW = 10e-3, kT = 0.5e-3;  // the strip

Quantity q(double value, std::string unit) { return Quantity{value, std::move(unit)}; }

fpcm::FieldResponsiveMaterial shuntedLayer(const std::string& law = "first-order")
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt-shunted";
    m.name = "PZT-5A strip with a programmable shunt";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = "piezoelectric.shunt-stiffness";
    m.state = {{"electricField", "Electric field", "V/m", materialstate::VariableClass::Reversible, ""}};
    m.controls = {{"shunt", "shunt-impedance", "-", "the programmable circuit across the electrodes"}};
    m.transition.kind = law;
    if (law == "first-order")
        m.transition.parameters["tau"] = matter::SourcedValue{2e-3, "s", "assumed", "illustrative: the switch network settling", std::nullopt, {}};
    m.parameters["d31"] = matter::SourcedValue{-171e-12, "C/N", "literature", "PZT-5A nominal", 12e-12, {}};
    fpcm::Limit v;
    v.quantity = "electric-potential";
    v.unit = "V";
    v.validatedMin = -50.0;
    v.validatedMax = 50.0;
    v.documentedMin = -200.0;
    v.documentedMax = 200.0;
    v.hardMin = -300.0;
    v.hardMax = 300.0;
    v.source = "illustrative: a 0.5 mm layer";
    m.envelope.limits = {v};
    return m;
}

PortModel piezoMount(double mass, double stiffness, double damping)
{
    return PortModel{"mechanical.piezo-shunted",
                     {{"mass", q(mass, "kg")}, {"stiffness", q(stiffness, "N/m")}, {"damping", q(damping, "N s/m")},
                      {"layer-length", q(kL, "m")}, {"layer-width", q(kW, "m")}, {"layer-thickness", q(kT, "m")}},
                     "pzt-shunted", ""};
}

Node massNode(const std::string& id, Vec3 x, PortModel port, bool driven = false)
{
    Node n;
    n.identity.id = id;
    n.kind = NodeKind::MaterialRegion;
    n.position = x;
    n.interfaces = {{"mount", "mount", Domain::Mechanical, "mount", {0, 0, 0}, {1, 0, 0}, std::nullopt, port}};
    n.control.sensors = {{"x", "displacement", "m", "mount", "", std::nullopt}};
    if (driven)
        n.control.actuators = {{"shaker", "force", "N", "mount", std::nullopt, 10.0, false, 0.0}};
    return n;
}

PhysicalCoupling spring(const std::string& a, const std::string& b, double k)
{
    PhysicalCoupling c;
    c.identity.id = a + "-" + b;
    c.mechanism = Mechanism::MechanicalConnection;
    c.from = {a, "mount"};
    c.to = {b, "mount"};
    c.model = "mechanical.spring";
    c.parameters = {{"stiffness", q(k, "N/m")}};
    return c;
}

NetworkOptions withMaterial()
{
    NetworkOptions o;
    o.materials["pzt-shunted"] = shuntedLayer();
    return o;
}

FpcmShunt resistance(double r) { return FpcmShunt{"resistance", 0.0, r}; }

const PortState& portOf(const NetworkSolution& s, std::string_view id)
{
    for (const auto& p : s.ports)
        if (p.id == id)
            return p;
    throw std::runtime_error("no port");
}

}  // namespace

TEST(DistributedMaterials, TheChainRunsFromTheCommandThroughTheMaterialToTheNetwork)
{
    // One mass on a shunted strip, driven by a force: its displacement is F / (k_s + k_layer - w^2 m + j w c),
    // with k_layer = Y_eff w t / L and Y_eff from the shunt: open is stiffer than short by 1 / (1 - k31^2).
    const double m = 0.05, ks = 2e6, c = 4.0, f = 2500.0, w = 2 * kPi * f;
    System s;
    s.identity.id = "one";
    s.nodes = {massNode("M", {0, 0, 0}, piezoMount(m, ks, c), true)};
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    auto k = fpcmPiezoConstants(shuntedLayer());
    ASSERT_TRUE(k.ok()) << k.message();
    NetworkOptions o = withMaterial();
    std::map<std::string, double> layer;
    for (const char* kind : {"open", "short"}) {
        o.shunts["M.mount"] = FpcmShunt{kind, 0.0, 0.0};
        auto solved = solveNetwork(s, f, {{"M/shaker", Complex(2.0, 0.0)}}, o);
        ASSERT_TRUE(solved.ok()) << solved.message();
        const auto& p = portOf(solved.value(), "M.mount");
        layer[kind] = p.layerStiffness;
        const double Y = k.value().youngsModulus / (std::string(kind) == "open" ? 1.0 - k.value().k31Squared : 1.0);
        EXPECT_NEAR(p.layerStiffness, Y * kW * kT / kL, 1e-9 * p.layerStiffness) << kind;
        const Complex u = 2.0 / (ks + Y * kW * kT / kL - w * w * m + J * w * c);
        EXPECT_LT(std::abs(solved.value().y(0) - u), 1e-10 * std::abs(u)) << kind;
        EXPECT_EQ(p.material, "pzt-shunted");
    }
    EXPECT_NEAR(layer["open"] / layer["short"], 1.0 / (1.0 - k.value().k31Squared), 1e-12);
    // The chain, link by link.
    o.shunts["M.mount"] = FpcmShunt{"open", 0.0, 0.0};
    MaterialObjective objective;
    objective.output = "M/x";
    objective.sense = "minimize";
    auto chain = materialChain(s, "M.mount", FpcmShunt{"short", 0.0, 0.0}, f, {{"M/shaker", Complex(2.0, 0.0)}}, o, objective);
    ASSERT_TRUE(chain.ok()) << chain.message();
    const auto& ch = chain.value();
    ASSERT_EQ(ch.links.size(), 4u);
    EXPECT_EQ(ch.links[0].link, "control input");
    EXPECT_EQ(ch.links[1].link, "material state");
    EXPECT_EQ(ch.links[2].link, "constitutive response");
    EXPECT_EQ(ch.links[3].link, "network response");
    EXPECT_EQ(ch.actual.kind, "short");
    EXPECT_NEAR(ch.links[2].value, k.value().youngsModulus, 1e-6 * k.value().youngsModulus);
    EXPECT_NEAR(ch.switchingTime, 2e-3 * std::log(100.0), 1e-15);
    EXPECT_GT(ch.switchingLossBound, 0.0);  // the open layer carried a voltage when it was shorted
    EXPECT_TRUE(ch.reversible);
}

TEST(DistributedMaterials, AResistiveShuntTakesTheClosedFormLossAndItsPowerBalances)
{
    // At w R C^T sqrt(1 - k31^2) = 1 the layer's loss factor peaks at k31^2 / (2 sqrt(1 - k31^2)); what the
    // shunt takes plus the structural damper's loss is the power the force supplies.
    const double m = 0.05, ks = 2e6, c = 4.0, f = 2500.0, w = 2 * kPi * f;
    auto k = fpcmPiezoConstants(shuntedLayer());
    ASSERT_TRUE(k.ok());
    const double CT = k.value().eps33T * kW * kL / kT, k31 = k.value().k31Squared;
    const double R = 1.0 / (w * CT * std::sqrt(1.0 - k31));
    System s;
    s.identity.id = "one";
    s.nodes = {massNode("M", {0, 0, 0}, piezoMount(m, ks, c), true)};
    NetworkOptions o = withMaterial();
    o.shunts["M.mount"] = resistance(R);
    auto solved = solveNetwork(s, f, {{"M/shaker", Complex(2.0, 0.0)}}, o);
    ASSERT_TRUE(solved.ok()) << solved.message();
    const auto& p = portOf(solved.value(), "M.mount");
    EXPECT_NEAR(p.lossFactor, k31 / (2.0 * std::sqrt(1.0 - k31)), 1e-9);
    const double structural = 0.5 * c * w * w * std::norm(p.displacement);
    EXPECT_NEAR(solved.value().energy.mechanicalSupplied, p.shuntPower + structural, 1e-9 * solved.value().energy.mechanicalSupplied);
    EXPECT_GT(p.shuntPower, 0.0);
    EXPECT_GT(p.layerVoltage, 0.0);
    // The shunt power is what a nearby resistance gives less of: the optimum is a maximum of the loss factor.
    for (double factor : {0.5, 2.0}) {
        o.shunts["M.mount"] = resistance(R * factor);
        auto other = solveNetwork(s, f, {{"M/shaker", Complex(2.0, 0.0)}}, o);
        ASSERT_TRUE(other.ok());
        EXPECT_LT(portOf(other.value(), "M.mount").lossFactor, p.lossFactor);
    }
}

TEST(DistributedMaterials, AMembraneShuntRetunesAnAcousticScatterer)
{
    // A piston on a shunted strip in an acoustic network: its device impedance is
    // (c + j w m + (k + k_layer) / (j w)) / S^2, read back as p / (flow into the device).
    const double S = 4e-4, m = 2e-3, ks = 5e3, c = 0.02, f = 1200.0, w = 2 * kPi * f;
    System s;
    s.identity.id = "membrane";
    s.environment.properties = {{"density", q(1.204, "kg/m^3")}, {"sound-speed", q(343, "m/s")}};
    Node src;
    src.identity.id = "S";
    src.interfaces = {{"mouth", "aperture", Domain::Acoustic, "aperture", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt}};
    src.control.actuators = {{"driver", "volume-velocity", "m^3/s", "mouth", std::nullopt, 1e-3, false, 0.0}};
    Node mem;
    mem.identity.id = "P";
    mem.position = {0.5, 0, 0};
    mem.interfaces = {{"mouth", "piston", Domain::Acoustic, "aperture", {0, 0, 0}, {0, 0, 1}, std::nullopt,
                       PortModel{"acoustic.piezo-membrane",
                                 {{"area", q(S, "m^2")}, {"mass", q(m, "kg")}, {"stiffness", q(ks, "N/m")}, {"damping", q(c, "N s/m")},
                                  {"layer-length", q(kL, "m")}, {"layer-width", q(kW, "m")}, {"layer-thickness", q(kT, "m")}},
                                 "pzt-shunted", ""}}};
    s.nodes = {src, mem};
    PhysicalCoupling air;
    air.identity.id = "air";
    air.from = {"S", "mouth"};
    air.to = {"P", "mouth"};
    air.model = "acoustic.freefield.point";
    s.couplings = {air};
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    NetworkOptions o = withMaterial();
    for (const char* kind : {"open", "short"}) {
        o.shunts["P.mouth"] = FpcmShunt{kind, 0.0, 0.0};
        auto solved = solveNetwork(s, f, {{"S/driver", Complex(1e-4, 0.0)}}, o);
        ASSERT_TRUE(solved.ok()) << solved.message();
        const auto& p = portOf(solved.value(), "P.mouth");
        const Complex z = (c + J * w * m + (ks + p.layerStiffness) / (J * w)) / (S * S);
        EXPECT_LT(std::abs(p.pressure / p.deviceFlow - z), 1e-9 * std::abs(z)) << kind;
        EXPECT_GE(p.absorbed, 0.0);
    }
    // The material port is a scatterer like any other: the network's energy still balances.
    o.shunts["P.mouth"] = resistance(1e4);
    auto solved = solveNetwork(s, f, {{"S/driver", Complex(1e-4, 0.0)}}, o);
    ASSERT_TRUE(solved.ok());
    const auto& e = solved.value().energy;
    EXPECT_NEAR(e.injected, e.radiated + e.absorbed, 1e-12 * e.injected);
    EXPECT_NEAR(portOf(solved.value(), "P.mouth").shuntPower + 0.5 * c * std::norm(portOf(solved.value(), "P.mouth").deviceFlow / S),
                portOf(solved.value(), "P.mouth").absorbed, 1e-9 * portOf(solved.value(), "P.mouth").absorbed);
}

TEST(DistributedMaterials, TransitionsTakeTheirTimeAndLawsWithoutAModelAreRefused)
{
    const fpcm::FieldResponsiveMaterial m = shuntedLayer();
    // First order on the conductance: after one tau, 1 - 1/e of the way.
    auto at = actualShunt(m, resistance(1e3), resistance(1e5), 2e-3);
    ASSERT_TRUE(at.ok()) << at.message();
    const double g = 1e-3 + (1e-5 - 1e-3) * (1.0 - std::exp(-1.0));
    EXPECT_NEAR(at.value().resistance, 1.0 / g, 1e-9 / g);
    EXPECT_EQ(actualShunt(m, FpcmShunt{"open", 0, 0}, FpcmShunt{"short", 0, 0}, 1e-3).value().kind, "open");
    EXPECT_EQ(actualShunt(m, FpcmShunt{"open", 0, 0}, FpcmShunt{"short", 0, 0}, 2e-3).value().kind, "short");
    EXPECT_FALSE(actualShunt(shuntedLayer("hysteresis"), resistance(1e3), resistance(1e5), 1.0).ok());
    EXPECT_FALSE(actualShunt(shuntedLayer("threshold"), resistance(1e3), resistance(1e5), 1.0).ok());
    // The network follows the material along the transition.
    System s;
    s.identity.id = "one";
    s.nodes = {massNode("M", {0, 0, 0}, piezoMount(0.05, 2e6, 4.0), true)};
    MaterialObjective objective;
    objective.output = "M/x";
    auto history = switchingHistory(s, "M.mount", resistance(1e3), resistance(1e6), 0.02, 21, 2500.0, {{"M/shaker", Complex(2.0, 0.0)}},
                                    withMaterial(), objective);
    ASSERT_TRUE(history.ok()) << history.message();
    const auto& h = history.value();
    EXPECT_NEAR(h.front().actual.resistance, 1e3, 1e-6);
    EXPECT_NEAR(h.back().actual.resistance, 1.0 / (1e-6 + (1e-3 - 1e-6) * std::exp(-10.0)), 1.0);
    EXPECT_NE(h.front().objective, h.back().objective);
}

TEST(DistributedMaterials, LimitsAndUncertaintyAreCarriedThroughTheChain)
{
    System s;
    s.identity.id = "one";
    s.nodes = {massNode("M", {0, 0, 0}, piezoMount(0.05, 2e6, 4.0), true)};
    NetworkOptions o = withMaterial();
    MaterialObjective objective;
    objective.output = "M/x";
    // A strong drive near resonance puts the open layer's voltage outside its validated range.
    auto chain = materialChain(s, "M.mount", FpcmShunt{"open", 0, 0}, 2800.0, {{"M/shaker", Complex(10.0, 0.0)}}, o, objective);
    ASSERT_TRUE(chain.ok()) << chain.message();
    EXPECT_GT(chain.value().layerVoltage, 50.0);
    EXPECT_NE(chain.value().voltageEnvelope, std::string(fpcm::toString(fpcm::Envelope::Validated)));
    EXPECT_FALSE(chain.value().warnings.empty());
    // d31's uncertainty, through the whole chain to the displacement.
    o.shunts["M.mount"] = FpcmShunt{"open", 0, 0};
    auto spread = objectiveSpread(s, 2500.0, {{"M/shaker", Complex(2.0, 0.0)}}, o, objective, 200, 7);
    ASSERT_TRUE(spread.ok()) << spread.message();
    EXPECT_GT(spread.value().standardDeviation, 0.0);
    EXPECT_LE(spread.value().lower, spread.value().nominal * 1.001);
    EXPECT_GE(spread.value().upper, spread.value().nominal * 0.999);
    ASSERT_EQ(spread.value().varied.size(), 1u);
    // A port without its material, or a material where none belongs, is refused; the project resolves it.
    System bare = s;
    bare.nodes[0].interfaces[0].port->material.clear();
    EXPECT_FALSE(bare.validate().ok());
    System extra = s;
    extra.nodes[0].interfaces[0].port = PortModel{"mechanical.lumped", {{"mass", q(1, "kg")}, {"stiffness", q(1, "N/m")}, {"damping", q(0, "N s/m")}}, "pzt-shunted", ""};
    EXPECT_FALSE(extra.validate().ok());
    EXPECT_FALSE(solveNetwork(s, 2500.0, {}, NetworkOptions{}).ok());  // the material is not given
    auto project = Project::createNew("materials");
    EXPECT_FALSE(networkMaterials(s, *project).ok());
    EXPECT_FALSE(unresolvedReferences(s, *project).empty());
    fpcm::Workspace ws;
    ws.materials = {shuntedLayer()};
    ASSERT_TRUE(ws.validate().ok()) << ws.validate().message();
    fpcm::storeWorkspace(*project, ws);
    ASSERT_TRUE(fpcm::workspaceOf(*project).ok()) << fpcm::workspaceOf(*project).message();
    auto found = networkMaterials(s, *project);
    ASSERT_TRUE(found.ok()) << found.message();
    EXPECT_EQ(found.value().count("pzt-shunted"), 1u);
    const auto unresolved = unresolvedReferences(s, *project);
    EXPECT_TRUE(unresolved.empty()) << (unresolved.empty() ? std::string() : unresolved.front());
}

TEST(DistributedMaterials, CoordinatedMaterialStatesAgainstIndependentlyChosenOnes)
{
    // A driven source mass, two shunted nodes beside it and a protected mass beyond them. The network
    // objective is the protected mass's displacement (minimize). Independently, each shunted node takes the
    // resistance that gives ITS OWN shunt the most power; jointly, the states that quiet the protected mass.
    System s;
    s.identity.id = "chain";
    s.nodes = {massNode("S", {0, 0, 0}, PortModel{"mechanical.lumped", {{"mass", q(0.08, "kg")}, {"stiffness", q(3e6, "N/m")}, {"damping", q(5, "N s/m")}}, "", ""}, true),
               massNode("A", {0.1, 0, 0}, piezoMount(0.05, 1e6, 2.0)), massNode("B", {0.2, 0, 0}, piezoMount(0.05, 1e6, 2.0)),
               massNode("P", {0.3, 0, 0}, PortModel{"mechanical.lumped", {{"mass", q(0.06, "kg")}, {"stiffness", q(2e6, "N/m")}, {"damping", q(3, "N s/m")}}, "", ""})};
    s.couplings = {spring("S", "A", 4e6), spring("A", "B", 4e6), spring("B", "P", 4e6)};
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    const double f = 4000.0;
    std::vector<FpcmShunt> candidates{FpcmShunt{"open", 0, 0}, FpcmShunt{"short", 0, 0}};
    for (double r : {300.0, 1e3, 3e3, 1e4, 3e4, 1e5})
        candidates.push_back(resistance(r));
    std::vector<MaterialChoice> choices{{"A.mount", candidates}, {"B.mount", candidates}};
    MaterialObjective quiet;
    quiet.output = "P/x";
    quiet.sense = "minimize";
    auto cmp = compareMaterialCoordination(s, f, {{"S/shaker", Complex(1.0, 0.0)}}, withMaterial(), choices, quiet);
    ASSERT_TRUE(cmp.ok()) << cmp.message();
    const auto& c = cmp.value();
    EXPECT_EQ(c.evaluations, 64);
    // Measured when written (4 kHz): open-open 5.8e-9 m, independent 2.5e-9 m, cooperative 1.4e-9 m.
    EXPECT_LT(c.cooperativeObjective, 0.7 * c.independentObjective);
    EXPECT_LT(c.independentObjective, c.initialObjective);
    EXPECT_GT(c.improvement, 0.0);
    // The exhaustive search found the best joint state: no single node's change improves it.
    NetworkOptions o = withMaterial();
    for (size_t i = 0; i < c.ports.size(); ++i)
        o.shunts[c.ports[i]] = c.cooperative[i];
    for (size_t i = 0; i < choices.size(); ++i)
        for (const auto& candidate : candidates) {
            NetworkOptions t = o;
            t.shunts[choices[i].port] = candidate;
            auto solved = solveNetwork(s, f, {{"S/shaker", Complex(1.0, 0.0)}}, t);
            ASSERT_TRUE(solved.ok());
            EXPECT_GE(objectiveValue(solved.value(), quiet), c.cooperativeObjective * (1.0 - 1e-12));
        }
    ASSERT_EQ(c.chains.size(), 2u);
    for (const auto& ch : c.chains)
        EXPECT_EQ(ch.links.size(), 4u);
    // For energy capture the same comparison measures what the shunts take together.
    MaterialObjective capture;
    capture.kind = "shunt-power";
    auto harvest = compareMaterialCoordination(s, f, {{"S/shaker", Complex(1.0, 0.0)}}, withMaterial(), choices, capture);
    ASSERT_TRUE(harvest.ok()) << harvest.message();
    // Measured when written: independent 14.5 uW, cooperative 19.5 uW: two selfish harvesters take less together.
    EXPECT_GT(harvest.value().cooperativeObjective, 1.2 * harvest.value().independentObjective);
    EXPECT_EQ(harvest.value().unit, "W");
}
