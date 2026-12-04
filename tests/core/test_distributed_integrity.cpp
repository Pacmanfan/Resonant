// Distributed physical systems: numerical integrity and model fidelity (Prompt 38 section 19,
// REQ-CHAT-20261128-180, RES-DPS-042). Each expectation is computed in the test from the inputs:
//   - a propagation delay is the path's length over the speed of sound;
//   - a resonant port's decay time 2 M / R is the reciprocal of pi times the half-power bandwidth of
//     its own resonance curve, read from a frequency sweep of the network (another formulation);
//   - the radiated power of two monopoles is W1 + W2 + 2 sqrt(W1 W2) sinc(kd) cos(dphi), and the far
//     field integrated over a sphere is that power;
//   - the clock-correction loop x <- x - g e[k - d] is stable for 0 < g < 2 at d = 0 and 0 < g < 1 at d = 1;
//   - a run's books close epoch by epoch, the ducts' wall losses included.
#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedIntegrity.h"
#include "coupling/DistributedNetwork.h"
#include "coupling/DistributedOperations.h"
#include "coupling/DistributedResilience.h"
#include "distributed/DistributedSystem.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <set>

using namespace resonant;
using namespace resonant::distributed;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex J(0.0, 1.0);
constexpr double kRho = 1.204, kC = 343.0;

Quantity q(double value, std::string unit) { return Quantity{value, std::move(unit)}; }

PolicyDeclaration hold(double rate)
{
    PolicyDeclaration p;
    p.id = "hold";
    p.kind = "fixed-rule";
    p.controlLaw = "hold";
    p.updateRateHz = rate;
    p.failureBehaviour = "holds its last command";
    p.status = "implemented";
    return p;
}

// A node with an acoustic aperture "mouth" and a message port "radio"; driven when `maximum` > 0.
Node node(const std::string& id, Vec3 x, double maximum, std::optional<PortModel> port = std::nullopt)
{
    Node n;
    n.identity.id = id;
    n.name = id;
    n.position = x;
    n.fidelity = Fidelity::Analytical;
    n.interfaces = {{"mouth", "aperture", Domain::Acoustic, "aperture", {0, 0, 0}, {0, 0, 1}, std::nullopt, port},
                    {"radio", "port", Domain::Information, "port", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt}};
    if (maximum > 0.0) {
        n.control.actuators = {{"driver", "volume-velocity", "m^3/s", "mouth", std::nullopt, maximum, false, 0.0}};
        n.control.policy = hold(10.0);
    }
    return n;
}

PhysicalCoupling air(const std::string& a, const std::string& b)
{
    PhysicalCoupling c;
    c.identity.id = a + "-" + b;
    c.mechanism = Mechanism::AcousticPropagation;
    c.from = {a, "mouth"};
    c.to = {b, "mouth"};
    c.model = "acoustic.freefield.point";
    return c;
}

InformationChannel radio(const std::string& from, std::vector<std::string> to, double latency)
{
    InformationChannel c;
    c.identity.id = "radio-" + from;
    c.from = from;
    c.to = std::move(to);
    c.carries = {MessageKind::Measurement, MessageKind::Synchronization, MessageKind::HealthStatus, MessageKind::Acknowledgment};
    c.latency = q(latency, "s");
    c.bandwidth = q(250e3, "Hz");
    c.energyPerBit = q(50e-9, "J");
    return c;
}

System air(const std::string& id)
{
    System s;
    s.identity.id = id;
    s.name = id;
    s.environment.properties = {{"density", q(kRho, "kg/m^3")}, {"sound-speed", q(kC, "m/s")}};
    return s;
}

PortModel helmholtz()
{
    return PortModel{"acoustic.helmholtz",
                     {{"cavity-radius", q(0.03, "m")}, {"cavity-length", q(0.05, "m")}, {"neck-radius", q(0.008, "m")}, {"neck-length", q(0.02, "m")}},
                     "",
                     ""};
}

CoordinationOptions holding(double epoch, double duration, std::map<std::string, Complex> commands)
{
    CoordinationOptions o;
    o.frequencyHz = 500.0;
    o.epoch = epoch;
    o.duration = duration;
    o.initialCommands = std::move(commands);
    return o;
}

const json& checkOf(const json& report, const std::string& id)
{
    for (const json& c : report["checks"])
        if (c["id"] == id)
            return c;
    static const json none;
    ADD_FAILURE() << "no check " << id;
    return none;
}

bool contains(const std::vector<std::string>& lines, const std::string& part)
{
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; });
}

}  // namespace

TEST(DistributedIntegrity, EachDelayIsItsPathOverTheSpeedOfSound)
{
    System s = air("delays");
    s.nodes = {node("A", {0, 0, 0}, 1e-3), node("B", {1.2, 0.5, 0}, 0.0), node("C", {-0.4, 0.9, 0.3}, 0.0)};
    s.nodes[0].control.policy = hold(2.0);  // on the 0.5 s epoch grid
    s.couplings = {air("A", "B"), air("A", "C"), air("B", "C")};
    const CoordinationOptions o = holding(0.5, 2.0, {{"A/driver", 1e-4}});
    auto report = checkDistributedIntegrity(s, o, DistributedIntegrityOptions{false});
    ASSERT_TRUE(report.ok()) << report.message();
    const json& delay = checkOf(report.value(), "propagation-delay");
    EXPECT_EQ(delay["status"], "verified") << delay.dump();
    EXPECT_LT(delay["value"].get<double>(), 1e-12);
    // The delays the solution states, against the straight lines by hand.
    auto solved = solveNetwork(s, 500.0, {{"A/driver", 1e-4}});
    ASSERT_TRUE(solved.ok());
    const double ab = Vec3(1.2, 0.5, 0).norm(), bc = (Vec3(-0.4, 0.9, 0.3) - Vec3(1.2, 0.5, 0)).norm();
    double longest = 0.0;
    for (const auto& c : solved.value().couplings) {
        if (c.id == "A-B") {
            EXPECT_NEAR(c.delay, ab / kC, 1e-15);
        }
        if (c.id == "B-C") {
            EXPECT_NEAR(c.delay, bc / kC, 1e-15);
        }
        longest = std::max(longest, c.delay);
    }
    // A coupling that declares a path around an obstacle: the free-field model follows the straight line
    // (it says so in the coupling's notes), so the delay of the declared path, its two legs over c, is not
    // represented - the check fails and says by how much, instead of passing the straight line's delay.
    System around = s;
    around.couplings[2].path = {Vec3(0.4, 1.5, 0.0)};
    const double legs = (Vec3(0.4, 1.5, 0) - Vec3(1.2, 0.5, 0)).norm() + (Vec3(-0.4, 0.9, 0.3) - Vec3(0.4, 1.5, 0)).norm();
    auto declared = checkDistributedIntegrity(around, o, DistributedIntegrityOptions{false});
    ASSERT_TRUE(declared.ok());
    const json& off = checkOf(declared.value(), "propagation-delay");
    EXPECT_EQ(off["status"], "failed");
    EXPECT_NEAR(off["value"].get<double>(), (legs - bc) / legs, 1e-12);
    // The epoch is checked against the longest of them.
    const json& step = checkOf(report.value(), "time-step-compatibility");
    EXPECT_NEAR(step["value"].get<double>(), longest / 0.5, 1e-12);
    EXPECT_EQ(step["status"], "verified") << step.dump();
    // Not run: the run's checks say so instead of passing.
    EXPECT_EQ(checkOf(report.value(), "energy-drift")["status"], "not-evaluated");
    EXPECT_EQ(checkOf(report.value(), "accumulated-error")["status"], "not-evaluated");
    EXPECT_EQ(checkOf(report.value(), "frequency-domain")["status"], "assumed");
}

TEST(DistributedIntegrity, AResonantPortRingsForTheReciprocalOfPiTimesItsBandwidth)
{
    // A monopole A drives a Helmholtz port B 1 m away. B's device flow over A's free field at B is
    // 1 / (Z_dev + R_rad): the resonance curve of the port alone. Its half-power width gives the decay
    // time 1 / (pi df) of the same series resonance, independently of the code's 2 M / R.
    System s = air("ring");
    s.nodes = {node("A", {0, 0, 0}, 1e-3), node("B", {1.0, 0, 0}, 0.0, helmholtz())};
    s.couplings = {air("A", "B")};
    std::vector<double> f;
    for (double x = 300.0; x <= 420.0; x += 0.02)
        f.push_back(x);
    const Complex Q = 1e-4;
    auto sweep = sweepNetwork(s, f, {{"A/driver", Q}});
    ASSERT_TRUE(sweep.ok()) << sweep.message();
    std::vector<double> curve;
    for (size_t i = 0; i < f.size(); ++i) {
        const double w = 2 * kPi * f[i], k = w / kC;
        const Complex incident = J * w * kRho * std::exp(-J * k * 1.0) / (4 * kPi * 1.0) * Q;  // A's monopole field at B
        Complex flow = 0.0;
        for (const auto& p : sweep.value()[i].ports)
            if (p.id == "B.mouth")
                flow = p.deviceFlow;
        curve.push_back(std::norm(flow / incident));
    }
    const size_t peak = static_cast<size_t>(std::max_element(curve.begin(), curve.end()) - curve.begin());
    ASSERT_GT(peak, 0u);
    ASSERT_LT(peak, f.size() - 1);
    auto crossing = [&](int direction) {
        size_t i = peak;
        while (i > 0 && i < f.size() - 1 && curve[i] > curve[peak] / 2)
            i = direction > 0 ? i + 1 : i - 1;
        const size_t j = direction > 0 ? i - 1 : i + 1;  // the last point above half
        const double t = (curve[peak] / 2 - curve[i]) / (curve[j] - curve[i]);
        return f[i] + t * (f[j] - f[i]);
    };
    const double bandwidth = crossing(+1) - crossing(-1);
    const double expected = 1.0 / (kPi * bandwidth);
    const auto decays = portDecayTimes(s, f[peak]);
    ASSERT_EQ(decays.size(), 1u);
    EXPECT_EQ(decays.front().port, "B.mouth");
    // R grows with frequency (radiation k^2, viscous sqrt f) across the band: a few per cent.
    EXPECT_NEAR(decays.front().time, expected, 0.03 * expected) << "bandwidth " << bandwidth << " Hz";

    // An epoch shorter than five decay times fails the compatibility check; a long one passes.
    CoordinationOptions o = holding(decays.front().time, 4 * decays.front().time, {{"A/driver", Q}});
    o.frequencyHz = f[peak];
    auto shortEpoch = checkDistributedIntegrity(s, o, DistributedIntegrityOptions{false});
    ASSERT_TRUE(shortEpoch.ok()) << shortEpoch.message();
    EXPECT_EQ(checkOf(shortEpoch.value(), "time-step-compatibility")["status"], "failed");
    o.epoch = 10 * decays.front().time;
    o.duration = 4 * o.epoch;
    s.nodes[0].control.policy = hold(1.0 / o.epoch);
    auto longEpoch = checkDistributedIntegrity(s, o, DistributedIntegrityOptions{false});
    ASSERT_TRUE(longEpoch.ok());
    EXPECT_EQ(checkOf(longEpoch.value(), "time-step-compatibility")["status"], "verified") << checkOf(longEpoch.value(), "time-step-compatibility").dump();
    // The run says the same.
    o.epoch = decays.front().time;
    o.duration = 4 * o.epoch;
    s.nodes[0].control.policy = hold(1.0 / o.epoch);
    auto run = runCoordination(s, o);
    ASSERT_TRUE(run.ok()) << run.message();
    EXPECT_TRUE(contains(run.value().warnings, "slowest settling time")) << ::testing::PrintToString(run.value().warnings);
    EXPECT_NEAR(run.value().slowestDecay, decays.front().time, 1e-15);
}

TEST(DistributedIntegrity, TheNetworkSolveIsConditionedAndItsFarFieldIsItsRadiatedPower)
{
    System s = air("pair");
    const double d = 0.3;
    s.nodes = {node("A", {0, 0, 0}, 1e-3), node("B", {d, 0, 0}, 1e-3)};
    s.couplings = {air("A", "B")};
    const Complex Q1 = 1e-4, Q2 = 0.5e-4 * std::exp(J * 0.7);
    CoordinationOptions o = holding(0.1, 1.0, {{"A/driver", Q1}, {"B/driver", Q2}});
    auto report = checkDistributedIntegrity(s, o);
    ASSERT_TRUE(report.ok()) << report.message();
    const json& r = report.value();
    EXPECT_EQ(checkOf(r, "linear-solve")["status"], "verified") << checkOf(r, "linear-solve").dump();
    EXPECT_LT(checkOf(r, "linear-solve")["value"].get<double>(), 1e-12);
    // W = W1 + W2 + 2 sqrt(W1 W2) sinc(kd) cos(dphi), W_i = rho c k^2 |Q_i|^2 / (8 pi).
    const double k = 2 * kPi * 500.0 / kC;
    const double W1 = kRho * kC * k * k * std::norm(Q1) / (8 * kPi), W2 = kRho * kC * k * k * std::norm(Q2) / (8 * kPi);
    const double W = W1 + W2 + 2 * std::sqrt(W1 * W2) * std::sin(k * d) / (k * d) * std::cos(std::arg(Q2) - std::arg(Q1));
    auto solved = solveNetwork(s, 500.0, o.initialCommands);
    ASSERT_TRUE(solved.ok());
    EXPECT_NEAR(solved.value().energy.radiated, W, 1e-12 * W);
    EXPECT_LT(solved.value().solveResidual, 1e-12);
    // Pressures and flows share one matrix: the estimate reflects their scaling as much as any
    // near-singularity; the check's limit (1e-12) flags the latter.
    EXPECT_GT(solved.value().reciprocalCondition, 1e-12);
    const json& independent = checkOf(r, "independent-check");
    EXPECT_EQ(independent["status"], "verified") << independent.dump();
    EXPECT_LT(independent["value"].get<double>(), 0.01);
    // The run: nothing changes the drive, so nothing settles, and the books close.
    EXPECT_EQ(checkOf(r, "accumulated-error")["status"], "verified");
    EXPECT_EQ(checkOf(r, "accumulated-error")["value"].get<double>(), 0.0);
    const json& drift = checkOf(r, "energy-drift");
    EXPECT_EQ(drift["status"], "verified") << drift.dump();
    // Nine checks, each with a status of the five, in the order of the section.
    ASSERT_EQ(r["checks"].size(), distributedIntegrityCheckIds().size());
    for (size_t i = 0; i < distributedIntegrityCheckIds().size(); ++i) {
        EXPECT_EQ(r["checks"][i]["id"], distributedIntegrityCheckIds()[i]);
        const std::string status = r["checks"][i]["status"];
        EXPECT_TRUE(status == "verified" || status == "failed" || status == "assumed" || status == "not-applicable" || status == "not-evaluated") << status;
    }
}

TEST(DistributedIntegrity, TheRunsBooksCloseEpochByEpochWithDucts)
{
    // A driven aperture A feeds a 0.3 m duct to a closed end at B; the walls take what A injects.
    System s = air("duct");
    s.nodes = {node("A", {0, 0, 0}, 1e-3), node("B", {0.3, 0, 0}, 0.0)};
    PhysicalCoupling duct;
    duct.identity.id = "duct";
    duct.mechanism = Mechanism::AcousticWaveguide;
    duct.from = {"A", "mouth"};
    duct.to = {"B", "mouth"};
    duct.model = "acoustic.duct.plane-wave";
    duct.parameters = {{"length", q(0.3, "m")}, {"area", q(1e-3, "m^2")}};
    s.couplings = {duct};
    const CoordinationOptions o = holding(0.1, 1.0, {{"A/driver", 1e-5}});
    auto field = solveNetwork(s, o.frequencyHz, o.initialCommands);
    ASSERT_TRUE(field.ok()) << field.message();
    ASSERT_GT(field.value().energy.ductLoss, 0.0);
    auto run = runCoordination(s, o);
    ASSERT_TRUE(run.ok()) << run.message();
    const CoordinationRecord& r = run.value();
    ASSERT_EQ(r.epochsSimulated, 10);
    // A constant drive: each epoch's powers times the epoch, ten times.
    EXPECT_NEAR(r.controlEnergy, 10 * 0.1 * field.value().energy.injected, 1e-12 * r.controlEnergy);
    EXPECT_NEAR(r.ductLossEnergy, 10 * 0.1 * field.value().energy.ductLoss, 1e-12 * r.controlEnergy);
    double absorbed = 0.0;
    for (const auto& [port, e] : r.absorbedEnergy)
        absorbed += e;
    EXPECT_NEAR(r.controlEnergy, r.radiatedEnergy + absorbed + r.ductLossEnergy, 1e-12 * r.controlEnergy);
    // The run's statement books the walls: it balances (without them its residual was the duct loss).
    const EnergyStatement st = runEnergyStatement(r, {});
    EXPECT_EQ(st.balance, accounting::CheckStatus::Verified) << st.residual;
    EXPECT_LT(std::abs(st.residual), 1e-9 * st.entering);
    auto report = checkDistributedIntegrity(s, o);
    ASSERT_TRUE(report.ok()) << report.message();
    EXPECT_EQ(checkOf(report.value(), "energy-drift")["status"], "verified") << checkOf(report.value(), "energy-drift").dump();
    EXPECT_EQ(checkOf(report.value(), "propagation-delay")["status"], "not-applicable");
    const std::string independent = checkOf(report.value(), "independent-check")["status"];
    EXPECT_TRUE(independent == "not-evaluated" || independent == "not-applicable") << independent;  // nothing radiates into the free field
}

TEST(DistributedIntegrity, TheClockLoopIsCheckedWhereItsRootsSayItIsStable)
{
    System s = air("clocks");
    s.nodes = {node("A", {0, 0, 0}, 1e-3), node("B", {0.5, 0, 0}, 1e-3), node("C", {0, 0.5, 0}, 0.0)};
    s.couplings = {air("A", "B"), air("A", "C"), air("B", "C")};
    for (const auto& n : {std::string("A"), std::string("B"), std::string("C")}) {
        std::vector<std::string> others;
        for (const auto& m : {std::string("A"), std::string("B"), std::string("C")})
            if (m != n)
                others.push_back(m);
        s.channels.push_back(radio(n, others, 2e-3));
    }
    CoordinationOptions o = holding(0.1, 1.0, {{"A/driver", 1e-4}, {"B/driver", 1e-4}});
    o.synchronization = "reference";
    o.referenceClock = "C";
    o.synchronizationPeriod = 0.1;
    auto stability = [&](double gain) {
        o.synchronizationGain = gain;
        auto r = checkDistributedIntegrity(s, o, DistributedIntegrityOptions{false});
        EXPECT_TRUE(r.ok()) << r.message();
        return r.ok() ? checkOf(r.value(), "coupling-stability")["status"].get<std::string>() : std::string();
    };
    // 2 ms of latency arrives within the period (d = 0): stable for 0 < g < 2.
    EXPECT_EQ(stability(1.5), "verified");
    EXPECT_EQ(stability(2.5), "failed");
    // 150 ms arrives after the next period's stamp (d = 1): stable only for 0 < g < 1.
    for (auto& c : s.channels)
        c.latency = q(0.15, "s");
    EXPECT_EQ(stability(0.5), "verified");
    EXPECT_EQ(stability(1.5), "failed");
    // The latencies as the epochs represent them: 150 ms as 200 ms.
    auto r = checkDistributedIntegrity(s, o, DistributedIntegrityOptions{false});
    ASSERT_TRUE(r.ok());
    const json& sync = checkOf(r.value(), "solver-synchronization");
    EXPECT_EQ(sync["status"], "failed");
    EXPECT_NEAR(sync["value"].get<double>(), (0.2 - (0.15 + 64.0 / 250e3)) / (0.15 + 64.0 / 250e3), 1e-9);
}

TEST(DistributedIntegrity, ARunStatesWhatItsEpochsDoNotResolve)
{
    System s = air("grid");
    s.nodes = {node("A", {0, 0, 0}, 1e-3), node("B", {0.5, 0, 0}, 0.0)};
    s.couplings = {air("A", "B")};
    s.couplings[0].bidirectional = false;  // one way: the network warns, and the run repeats it once
    s.nodes[0].control.policy = hold(30.0);  // a 33 ms period against a 50 ms epoch
    CoordinationOptions o = holding(0.05, 1.02, {{"A/driver", 1e-4}});
    auto run = runCoordination(s, o);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto& w = run.value().warnings;
    EXPECT_TRUE(contains(w, "not a whole number of epochs: the last 0.02 s")) << ::testing::PrintToString(w);
    EXPECT_TRUE(contains(w, "policy A/hold: its update period")) << ::testing::PrintToString(w);
    EXPECT_EQ(std::count_if(w.begin(), w.end(), [](const std::string& x) { return x.find("network at t = 0 s:") != std::string::npos && x.find("one way") != std::string::npos; }), 1);
    EXPECT_EQ(run.value().epochsSimulated, 20);
    const json record = run.value().toJson();
    EXPECT_TRUE(record.contains("radiatedEnergy") && record.contains("ductLossEnergy") && record.contains("integrity"));
    auto report = checkDistributedIntegrity(s, o);
    ASSERT_TRUE(report.ok());
    EXPECT_EQ(checkOf(report.value(), "time-step-compatibility")["status"], "failed");
    EXPECT_EQ(checkOf(report.value(), "independent-check")["status"], "not-evaluated");  // one-way: no far-field comparison
}

TEST(DistributedIntegrity, EveryModelHasACardWithEveryFieldAndTheServiceRunsTheChecks)
{
    const json& cards = distributedModelCards();
    std::set<std::string> covered, ids;
    const std::set<std::string> checkIds(distributedIntegrityCheckIds().begin(), distributedIntegrityCheckIds().end());
    for (const json& c : cards) {
        EXPECT_TRUE(ids.insert(c["id"].get<std::string>()).second) << c["id"];
        for (const char* field : {"title", "code", "boundaryConditions", "spatialResolution", "temporalResolution", "solver", "couplingMethod", "stability",
                                  "convergence", "fidelity"})
            EXPECT_FALSE(c[field].get<std::string>().empty()) << c["id"] << ": " << field;
        for (const char* list : {"governingEquations", "assumptions", "limitations", "tests"})
            EXPECT_FALSE(c[list].empty()) << c["id"] << ": " << list;
        for (const json& k : c["checks"])
            EXPECT_TRUE(checkIds.count(k.get<std::string>())) << c["id"] << ": " << k;
        for (const json& m : c["covers"])
            covered.insert(m.get<std::string>());
    }
    // Every coupling and port model the catalogues offer as available has its card.
    for (const auto& m : couplingModels())
        if (m.status == "available") {
            EXPECT_TRUE(covered.count(m.id)) << m.id;
        }
    for (const auto& m : portModels())
        if (m.status == "available") {
            EXPECT_TRUE(covered.count(m.id)) << m.id;
        }
    const json catalog = distributedCatalog();
    EXPECT_EQ(catalog["modelCards"], cards);
    EXPECT_NE(std::find(catalog["evaluations"].begin(), catalog["evaluations"].end(), "integrity"), catalog["evaluations"].end());

    // Through the service's evaluation, on the example project.
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "distributed" / "cooperative-focusing.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    auto r = evaluateDistributed({{"operation", "integrity"},
                                  {"system", "cooperative-focusing"},
                                  {"run", false},
                                  {"options", {{"frequencyHz", 1000.0}, {"epoch", 0.05}, {"duration", 1.0}}}},
                                 loaded.value().project.get());
    ASSERT_TRUE(r.ok()) << r.message();
    EXPECT_EQ(r.value()["result"]["format"], kDistributedIntegrityFormat);
    EXPECT_EQ(r.value()["result"]["checks"].size(), distributedIntegrityCheckIds().size());
}
