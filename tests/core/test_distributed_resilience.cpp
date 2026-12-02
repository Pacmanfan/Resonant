// Distributed physical systems, stage 5 (RES-DPS-026..031, REQ-CHAT-20261128-177): faults and their
// detection, isolation and recovery in a run; node criticality recalculated on the network operator;
// network energy ledgers on the accounting framework; centralized, decentralized and independent
// optimization; emergence assessed against isolated nodes. The expectations are closed forms (the
// focusing optimum sum A_i |H_i| and its sums without a node, the coherent and incoherent sums), the
// accounting framework's own balance, or properties of the injected faults.
#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedNetwork.h"
#include "coupling/DistributedOptimization.h"
#include "coupling/DistributedResilience.h"
#include "distributed/DistributedSystem.h"

#include <gtest/gtest.h>

#include <cmath>
#include <string_view>

using namespace resonant;
using namespace resonant::distributed;
using namespace resonant::coupling;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kRho = 1.204, kC = 343.0;

Quantity q(double value, std::string unit) { return Quantity{value, std::move(unit)}; }

PolicyDeclaration policy(const std::string& law, const std::string& kind, double rate, std::vector<MessageKind> sends = {})
{
    PolicyDeclaration p;
    p.id = law;
    p.kind = kind;
    p.controlLaw = law;
    p.updateRateHz = rate;
    p.sends = std::move(sends);
    p.failureBehaviour = "holds its last command";
    return p;
}

Node node(const std::string& id, Vec3 x, double maximum, bool mic = true)
{
    Node n;
    n.identity.id = id;
    n.position = x;
    n.interfaces = {{"mouth", "aperture", Domain::Acoustic, "aperture", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt},
                    {"radio", "port", Domain::Information, "port", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt}};
    if (maximum > 0.0)
        n.control.actuators = {{"driver", "volume-velocity", "m^3/s", "mouth", std::nullopt, maximum, false, 0.0}};
    if (mic) {
        SensorCharacteristics c;
        c.sampleRateHz = 48000.0;
        c.noiseRms = 1e-4;
        n.control.sensors = {{"mic", "pressure", "Pa", "mouth", "", c}};
    }
    return n;
}

PhysicalCoupling air(const std::string& a, const std::string& b)
{
    PhysicalCoupling c;
    c.identity.id = a + "-" + b;
    c.from = {a, "mouth"};
    c.to = {b, "mouth"};
    c.model = "acoustic.freefield.point";
    return c;
}

const std::vector<MessageKind> kAll{MessageKind::Measurement, MessageKind::StateEstimate, MessageKind::Synchronization,
                                    MessageKind::ObjectiveUpdate, MessageKind::ControlProposal, MessageKind::ConfigurationUpdate,
                                    MessageKind::HealthStatus, MessageKind::FaultNotification, MessageKind::Acknowledgment};

// Four emitters (E1 close to the target), a target T and a controller C; radios from every node to every other.
System network(const std::string& architecture = "centralized")
{
    System s;
    s.identity.id = "resilient";
    s.environment.properties = {{"density", q(kRho, "kg/m^3")}, {"sound-speed", q(kC, "m/s")}};
    Node t = node("T", {0.0, 2.0, 0.0}, 1e-3);
    t.control.policy = policy("pilot", "fixed-rule", 50.0, {MessageKind::Measurement});
    s.nodes = {t, node("E1", {0.05, 1.6, 0.0}, 2e-3), node("E2", {-0.6, 0.0, 0.0}, 2e-3), node("E3", {0.3, 0.0, 0.1}, 2e-3),
               node("E4", {0.8, 0.0, -0.1}, 2e-3)};
    for (size_t i = 1; i < s.nodes.size(); ++i)
        s.nodes[i].control.policy = policy("hold", "fixed-rule", 20.0, {MessageKind::HealthStatus});
    Node c;
    c.identity.id = "C";
    c.position = {0, -1, 0};
    c.interfaces = {{"radio", "port", Domain::Information, "port", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt}};
    c.control.policy = policy("phase-stepping", "cooperative-rule", 20.0);
    s.nodes.push_back(c);
    const std::vector<std::string> acoustic{"T", "E1", "E2", "E3", "E4"};
    for (size_t i = 0; i < acoustic.size(); ++i)
        for (size_t j = i + 1; j < acoustic.size(); ++j)
            s.couplings.push_back(air(acoustic[i], acoustic[j]));
    for (const auto& n : s.nodes) {
        InformationChannel ch;
        ch.identity.id = "radio-" + n.identity.id;
        ch.from = n.identity.id;
        for (const auto& m : s.nodes)
            if (m.identity.id != n.identity.id)
                ch.to.push_back(m.identity.id);
        ch.carries = kAll;
        ch.latency = q(2e-3, "s");
        ch.bandwidth = q(250e3, "Hz");
        ch.energyPerBit = q(50e-9, "J");
        s.channels.push_back(ch);
    }
    Coordination co;
    co.architecture = architecture;
    co.central = "C";
    co.target = "T";
    s.coordination = co;
    return s;
}

std::map<std::string, int> columns(const NetworkSolution& s)
{
    std::map<std::string, int> c;
    for (size_t k = 0; k < s.inputs.size(); ++k)
        c[s.inputs[k].id] = static_cast<int>(k);
    return c;
}

bool contains(const std::vector<std::string>& lines, std::string_view part)
{
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; });
}

}  // namespace

TEST(DistributedResilience, AFailedNodeIsRecalculatedAndItsLossAndCompensationAreTheClosedForms)
{
    const System s = network();
    auto base = solveNetwork(s, 1000.0, {});
    ASSERT_TRUE(base.ok()) << base.message();
    const auto col = columns(base.value());
    double full = 0.0;
    std::map<std::string, double> share;
    for (const char* e : {"E1", "E2", "E3", "E4"}) {
        share[e] = 0.5 * 2e-3 * std::abs(base.value().H(0, col.at(std::string(e) + "/driver")));
        full += share[e];
    }
    auto report = analyzeResilience(s, 1000.0, "T/mic", 0.5);
    ASSERT_TRUE(report.ok()) << report.message();
    const auto& r = report.value();
    EXPECT_NEAR(r.optimum, full, 1e-12 * full);
    for (const auto& c : r.nodes) {
        // Rigid velocity sources do not scatter: without a node the optimum is the sum of the others.
        EXPECT_NEAR(c.optimumWithout, full - share[c.node], 1e-9 * full) << c.node;
        EXPECT_NEAR(c.lossFraction, 1.0 - std::pow((full - share[c.node]) / full, 2), 1e-9) << c.node;
        EXPECT_EQ(c.compensable, full / (full - share[c.node]) <= 2.0) << c.node;
        // The others' extra amplitude costs power, but the failed node's own share is saved: the balance is reported, not assumed.
        EXPECT_NEAR(c.additionalControlPower, c.powerCompensated - c.powerWith, 1e-15) << c.node;
        EXPECT_GT(c.powerCompensated, 0.0) << c.node;
        EXPECT_TRUE(c.synchronizationConnected);
    }
    // E1, close to the target, carries more than half of the focus: the others cannot replace it.
    EXPECT_GT(share["E1"], 0.5 * full);
    EXPECT_TRUE(contains(r.critical, "E1"));
    EXPECT_EQ(r.critical.size(), 1u);
    EXPECT_TRUE(contains(r.assumptions, "not verified physical reliability"));
    // A hub whose loss splits the synchronization graph.
    System star = s;
    star.channels.clear();
    for (const char* leaf : {"T", "E2", "E3", "E4", "C"}) {
        InformationChannel ch;
        ch.identity.id = std::string("sync-") + leaf;
        ch.from = "E1";
        ch.to = {leaf};
        ch.carries = {MessageKind::Synchronization};
        star.channels.push_back(ch);
    }
    auto hub = analyzeResilience(star, 1000.0, "T/mic", 0.5);
    ASSERT_TRUE(hub.ok()) << hub.message();
    for (const auto& c : hub.value().nodes)
        EXPECT_EQ(c.synchronizationConnected, c.node != "E1") << c.node;
}

TEST(DistributedResilience, AShutdownIsDetectedIsolatedReconfiguredAroundAndRecovered)
{
    System s = network();
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 24.0;
    for (const char* e : {"E1", "E2", "E3", "E4"})
        o.initialCommands[std::string(e) + "/driver"] = Complex(2e-3, 0.0);
    o.faults = {{4.0, 12.0, "node-shutdown", "E3", "", 0.0}};
    auto run = runCoordination(s, o);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto& r = run.value();
    ASSERT_FALSE(r.detections.empty());
    EXPECT_EQ(r.detections[0].node, "E3");
    EXPECT_NEAR(r.detections[0].latency, 3.0 / 20.0 + 0.1, 0.1);  // three of its 50 ms health periods, and the next law run
    EXPECT_TRUE(contains(r.decisions, "E3 silent: isolated"));
    EXPECT_TRUE(contains(r.decisions, "reconfigures"));
    EXPECT_TRUE(contains(r.decisions, "E3: restarts"));
    EXPECT_TRUE(contains(r.decisions, "E3 is heard again: reintegrated"));
    EXPECT_TRUE(contains(r.faultLog, "node-shutdown of E3 begins"));
    // After the recovery the four focus again.
    EXPECT_GT(r.finalEfficiency, 0.95);
    // While it was down, the others were stepped without it: the focus of three.
    const size_t mid = static_cast<size_t>(std::lround(11.5 / o.epoch));
    EXPECT_LT(std::pow(r.targetTrue[mid] / r.optimum[mid], 2), 0.85);
}

TEST(DistributedResilience, FaultsChangeTheRunAsTheirModelsSay)
{
    System s = network();
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 1.0;
    for (const char* e : {"E1", "E2", "E3", "E4"})
        o.initialCommands[std::string(e) + "/driver"] = Complex(2e-3, 0.0);
    s.nodes.back().control.policy = policy("hold", "fixed-rule", 20.0);  // no controller: the faults alone
    auto base = solveNetwork(s, 1000.0, {});
    ASSERT_TRUE(base.ok());
    const auto col = columns(base.value());
    Complex all = 0.0, withoutE2 = 0.0;
    for (const char* e : {"E1", "E2", "E3", "E4"}) {
        all += 2e-3 * base.value().H(0, col.at(std::string(e) + "/driver"));
        if (std::string(e) != "E2")
            withoutE2 += 2e-3 * base.value().H(0, col.at(std::string(e) + "/driver"));
    }
    const auto at = [&](const CoordinationRecord& r, double t) { return r.targetTrue[static_cast<size_t>(std::lround(t / o.epoch))]; };
    // An actuator failure silences the node: the field is the others' sum.
    o.faults = {{0.5, 1e9, "actuator-failure", "E2", "", 0.0}};
    auto a = runCoordination(s, o);
    ASSERT_TRUE(a.ok()) << a.message();
    EXPECT_NEAR(at(a.value(), 0.25), std::abs(all), 1e-9 * std::abs(all));
    EXPECT_NEAR(at(a.value(), 0.75), std::abs(withoutE2), 1e-9 * std::abs(all));
    // Reduced authority scales its contribution.
    o.faults = {{0.5, 1e9, "reduced-authority", "E2", "", 0.25}};
    auto b = runCoordination(s, o);
    ASSERT_TRUE(b.ok());
    const Complex e2 = 2e-3 * base.value().H(0, col.at("E2/driver"));
    EXPECT_NEAR(at(b.value(), 0.75), std::abs(withoutE2 + 0.25 * e2), 1e-9 * std::abs(all));
    // A degraded coupling is gone from the physics: E2 no longer reaches the target.
    o.faults = {{0.5, 1e9, "coupling-degradation", "T-E2", "", 0.0}};
    auto c = runCoordination(s, o);
    ASSERT_TRUE(c.ok());
    EXPECT_NEAR(at(c.value(), 0.75), std::abs(withoutE2), 1e-9 * std::abs(all));
    // A lost channel and a delayed one, in the channel statistics.
    o.faults = {{0.0, 1e9, "communication-loss", "", "radio-T", 0.0}};
    auto d = runCoordination(s, o);
    ASSERT_TRUE(d.ok());
    EXPECT_EQ(d.value().channels.at("radio-T").delivered, 0);
    EXPECT_GT(d.value().channels.at("radio-T").lost, 0);
    o.faults = {{0.0, 1e9, "delayed-information", "", "radio-T", 0.2}};
    auto e = runCoordination(s, o);
    ASSERT_TRUE(e.ok());
    EXPECT_GT(e.value().channels.at("radio-T").meanLatency, 0.2);
    // A controller pushed past its stability bound diverges, as the loop analysis says.
    o.duration = 2.0;
    o.synchronization = "reference";
    o.referenceClock = "C";
    o.synchronizationPeriod = 0.1;
    for (auto& n : s.nodes)
        n.control.clock.offset = 50e-6;
    s.nodes.back().control.clock.offset = 0.0;
    o.faults = {{0.0, 1e9, "controller-instability", "E4", "", 2.5}};
    auto f = runCoordination(s, o);
    ASSERT_TRUE(f.ok());
    EXPECT_FALSE(delayedCorrectionStability(2.5, 0).stable);
    EXPECT_GT(std::abs(f.value().nodes[4].clockOffset.back()), 1e-3);
    EXPECT_LT(std::abs(f.value().nodes[3].clockOffset.back()), 1e-6);
    // An unknown fault is refused.
    o.faults = {{0.5, 1e9, "gremlins", "E4", "", 0.0}};
    EXPECT_FALSE(runCoordination(s, o).ok());
}

TEST(DistributedResilience, TheNetworkLedgerBooksEveryTransferOnceAndBalances)
{
    // A source, a resonator that is the useful target, and a duct pair; and a mechanical chain.
    System s;
    s.identity.id = "ledger";
    s.environment.properties = {{"density", q(kRho, "kg/m^3")}, {"sound-speed", q(kC, "m/s")}};
    Node src = node("S", {0, 0, 0}, 1e-3, false);
    Node res = node("H", {0.8, 0, 0}, 0.0, false);
    res.interfaces[0].port = PortModel{"acoustic.helmholtz", {{"cavity-radius", q(0.04, "m")}, {"cavity-length", q(0.06, "m")},
                                                              {"neck-radius", q(0.01, "m")}, {"neck-length", q(0.02, "m")}}, "", ""};
    Node a = node("A", {0, 1, 0}, 1e-3, false);
    a.interfaces[0].port = PortModel{"acoustic.impedance", {{"resistance", q(kRho * kC / 2e-3, "Pa s/m^3")}, {"reactance", q(0, "Pa s/m^3")}}, "", ""};
    Node b = node("B", {0.5, 1, 0}, 0.0, false);
    b.interfaces[0].port = PortModel{"acoustic.impedance", {{"resistance", q(3e5, "Pa s/m^3")}, {"reactance", q(-1e5, "Pa s/m^3")}}, "", ""};
    s.nodes = {src, res, a, b};
    s.couplings = {air("S", "H")};
    PhysicalCoupling duct;
    duct.identity.id = "tube";
    duct.mechanism = Mechanism::AcousticWaveguide;
    duct.from = {"A", "mouth"};
    duct.to = {"B", "mouth"};
    duct.model = "acoustic.duct.plane-wave";
    duct.parameters = {{"length", q(0.5, "m")}, {"area", q(2e-3, "m^2")}};
    s.couplings.push_back(duct);
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    auto solved = solveNetwork(s, 365.0, {{"S/driver", Complex(1e-3, 0)}, {"A/driver", Complex(5e-4, 0)}});
    ASSERT_TRUE(solved.ok()) << solved.message();
    NetworkLedgerOptions lo;
    lo.useful = {"H.mouth"};
    const auto ledger = networkLedger(solved.value(), lo);
    ASSERT_TRUE(ledger.validate().ok()) << ledger.validate().message();
    const auto st = energyStatement(solved.value(), lo);
    EXPECT_EQ(st.balance, accounting::CheckStatus::Verified);
    EXPECT_NEAR(st.residual, 0.0, 1e-12 * st.entering);
    EXPECT_NEAR(st.entering, solved.value().energy.injected, 1e-12 * st.entering);
    double hAbsorbed = 0.0, tubePower = 0.0;
    for (const auto& p : solved.value().ports)
        if (p.id == "H.mouth")
            hAbsorbed = p.absorbed;
    for (const auto& c : solved.value().couplings)
        if (c.id == "tube")
            tubePower = c.power;
    EXPECT_NEAR(st.usefulGross, hAbsorbed, 1e-12 * st.entering);
    EXPECT_NEAR(st.transferredBetweenNodes, tubePower, 1e-12 * st.entering);  // once, not twice
    // More useful energy bought with much more control energy is not more efficient.
    NetworkLedgerOptions costly = lo;
    costly.communicationPower = 10.0 * st.entering;
    const auto expensive = energyStatement(solved.value(), costly);
    EXPECT_NEAR(expensive.usefulGross, st.usefulGross, 1e-15);
    EXPECT_LT(expensive.efficiency, 0.1 * st.efficiency);
    EXPECT_LT(expensive.netUseful, 0.0);
    // Over a run: what entered is what was absorbed and radiated, epoch by epoch.
    System f = network("decentralized");
    for (size_t i = 1; i <= 4; ++i)
        f.nodes[i].control.policy = policy("phase-conjugation", "state-dependent", 20.0, {MessageKind::HealthStatus});
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 1.0;
    o.pilotPeriod = 0.5;
    o.idealClocks = true;
    f.nodes.back().control.policy.reset();
    auto run = runCoordination(f, o);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto runStatement = runEnergyStatement(run.value(), {"T.mouth"});
    EXPECT_EQ(runStatement.balance, accounting::CheckStatus::Verified);
    EXPECT_GT(runStatement.controlOverhead, 0.0);
    EXPECT_NEAR(runStatement.entering, run.value().controlEnergy, 1e-15);
}

TEST(DistributedResilience, CentralizedDecentralizedAndIndependentOptimizationAreCompared)
{
    const System s = network();
    OptimizationStudyOptions o;
    o.target = "T/mic";
    o.protectedOutput = "E4/mic";
    o.fraction = 1.0;
    o.starts = 3;
    o.iterations = 300;
    o.clockSigma = 40e-6;
    o.weights = {0.0, 1.0, 4.0};
    auto cmp = compareOptimization(s, 1000.0, o);
    ASSERT_TRUE(cmp.ok()) << cmp.message();
    const auto& c = cmp.value();
    ASSERT_EQ(c.outcomes.size(), 3u);
    // The optimum is the closed form; independent nodes keep phase 0: |sum A H| / sum A |H|.
    auto base = solveNetwork(s, 1000.0, {});
    ASSERT_TRUE(base.ok());
    const auto col = columns(base.value());
    Complex sum = 0.0;
    double optimum = 0.0;
    for (const char* e : {"E1", "E2", "E3", "E4"}) {
        sum += 2e-3 * base.value().H(0, col.at(std::string(e) + "/driver"));
        optimum += 2e-3 * std::abs(base.value().H(0, col.at(std::string(e) + "/driver")));
    }
    EXPECT_NEAR(c.optimum, optimum, 1e-12 * optimum);
    EXPECT_NEAR(c.outcomes[0].fractionOfOptimum, std::norm(sum) / (optimum * optimum), 1e-9);
    EXPECT_GT(c.outcomes[1].fractionOfOptimum, 0.99);  // centralized, from the model
    EXPECT_GT(c.outcomes[2].fractionOfOptimum, 0.9);   // decentralized, from broadcasts only
    EXPECT_GT(c.outcomes[2].messages, c.outcomes[1].messages);
    EXPECT_GT(c.outcomes[2].evaluations, 0);
    for (const auto& out : c.outcomes) {
        EXPECT_LT(out.underUncertainty, out.fractionOfOptimum + 1e-12) << out.method;
        EXPECT_FALSE(out.note.empty());
    }
    EXPECT_EQ(c.outcomes[1].startResults.size(), 3u);
    // The trade-off: a larger weight on the unwanted exposure lowers it.
    ASSERT_EQ(c.pareto.size(), 3u);
    EXPECT_GE(c.pareto[0].unwanted, c.pareto[2].unwanted);
    EXPECT_GE(c.pareto[0].target, c.pareto[2].target);
    // A node failing half-way through the decentralized run: the others continue and say what is left.
    o.failNode = "E3";
    o.weights.clear();
    o.starts = 1;
    auto failing = compareOptimization(s, 1000.0, o);
    ASSERT_TRUE(failing.ok());
    EXPECT_NE(failing.value().outcomes[2].note.find("E3/driver failed half-way"), std::string::npos);
}

TEST(DistributedResilience, EmergenceIsAssessedAgainstIsolatedNodesNotClaimed)
{
    const System s = network();
    auto base = solveNetwork(s, 1000.0, {});
    ASSERT_TRUE(base.ok());
    const auto col = columns(base.value());
    std::map<std::string, Complex> drive;
    Complex collective = 0.0;
    double incoherent = 0.0;
    for (const char* e : {"E1", "E2", "E3", "E4"}) {
        const Complex h = base.value().H(0, col.at(std::string(e) + "/driver"));
        drive[std::string(e) + "/driver"] = std::polar(2e-3, -std::arg(h));
        collective += 2e-3 * std::abs(h);
        incoherent += std::norm(2e-3 * h);
    }
    auto isolated = isolatedFocusPrediction(s, 1000.0, drive, "T/mic");
    ASSERT_TRUE(isolated.ok()) << isolated.message();
    EXPECT_NEAR(isolated.value(), std::sqrt(incoherent), 1e-12 * std::sqrt(incoherent));
    EmergenceClaim claim;
    claim.effect = "cooperative focusing";
    claim.quantity = "pressure at the target";
    claim.unit = "Pa";
    claim.localRules = {"each emitter conjugates the pilot's phase at its own sensor"};
    claim.physicalCoupling = {"free-field acoustic propagation between the apertures"};
    claim.communication = {"none: the pilot is a physical wave"};
    claim.initialConditions = {"all emitters silent; one pilot slot"};
    claim.test = "DistributedControl.PhaseConjugationFocusesWithoutMessagesAndLosesWhatTheClocksPredict (seed 1)";
    claim.collective = std::abs(collective);
    claim.isolated = isolated.value();
    const auto a = assessEmergence(claim);
    EXPECT_TRUE(a.emergent);
    EXPECT_NEAR(a.ratio, std::abs(collective) / std::sqrt(incoherent), 1e-9);
    // One node alone is what it is: nothing collective.
    EmergenceClaim alone = claim;
    alone.collective = alone.isolated = 0.3;
    EXPECT_FALSE(assessEmergence(alone).emergent);
    // A claim without its test or rules is not assessed.
    EmergenceClaim vague = claim;
    vague.test.clear();
    EXPECT_FALSE(assessEmergence(vague).emergent);
    EXPECT_NE(assessEmergence(vague).statement.find("not assessed"), std::string::npos);
}
