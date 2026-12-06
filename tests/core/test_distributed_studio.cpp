// Distributed physical systems, stage 6 (RES-DPS-032..037, REQ-CHAT-20261128-178): the studio's
// operations, the resumable engine and its session, the network views, node inspection, the network
// analysis, the visualization datasets, the reproducible study and the service. The expectations are
// the batch run itself (an engine stepped to its end must be it), closed forms computed here (the
// monopole field, its particle velocity and intensity, routes as sums of latencies, the coherent
// optimum) or the core's own functions called directly.
#include "coupling/DistributedAnalysis.h"
#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedOperations.h"
#include "coupling/DistributedSession.h"
#include "coupling/DistributedVisualization.h"
#include "distributed/DistributedSystem.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>

using namespace resonant;
using namespace resonant::distributed;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex J(0.0, 1.0);
constexpr double kRho = 1.204, kC = 343.0;

Quantity q(double value, std::string unit) { return Quantity{value, std::move(unit)}; }

SensorCharacteristics quietMic()
{
    SensorCharacteristics c;
    c.sampleRateHz = 48000.0;
    c.noiseRms = 1e-4;
    return c;
}

PolicyDeclaration policy(const std::string& law, const std::string& kind, double rate, std::vector<MessageKind> sends = {})
{
    PolicyDeclaration p;
    p.id = law;
    p.kind = kind;
    p.controlLaw = law;
    p.updateRateHz = rate;
    p.sends = std::move(sends);
    p.failureBehaviour = "holds its last command";
    p.status = "implemented";
    return p;
}

Node node(const std::string& id, Vec3 x, double maximum, bool sensor = true)
{
    Node n;
    n.identity.id = id;
    n.position = x;
    n.fidelity = Fidelity::Analytical;
    n.interfaces = {{"mouth", "aperture", Domain::Acoustic, "aperture", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt},
                    {"radio", "port", Domain::Information, "port", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt}};
    if (maximum > 0.0)
        n.control.actuators = {{"driver", "volume-velocity", "m^3/s", "mouth", std::nullopt, maximum, false, 0.0}};
    if (sensor)
        n.control.sensors = {{"mic", "pressure", "Pa", "mouth", "", quietMic()}};
    return n;
}

Node controller(const std::string& id, Vec3 x)
{
    Node n;
    n.identity.id = id;
    n.position = x;
    n.kind = NodeKind::SignalProcessor;
    n.interfaces = {{"radio", "port", Domain::Information, "port", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt}};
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

InformationChannel radio(const std::string& id, const std::string& from, std::vector<std::string> to, double latency = 2e-3)
{
    InformationChannel c;
    c.identity.id = id;
    c.from = from;
    c.to = std::move(to);
    c.carries = {MessageKind::Measurement,  MessageKind::StateEstimate,       MessageKind::Synchronization, MessageKind::ObjectiveUpdate,
                 MessageKind::ControlProposal, MessageKind::ConfigurationUpdate, MessageKind::HealthStatus,  MessageKind::FaultNotification,
                 MessageKind::Acknowledgment};
    c.latency = q(latency, "s");
    c.bandwidth = q(250e3, "Hz");
    c.energyPerBit = q(50e-9, "J");
    return c;
}

void air(System& s, const std::vector<std::string>& acoustic)
{
    for (size_t i = 0; i < acoustic.size(); ++i)
        for (size_t j = i + 1; j < acoustic.size(); ++j)
            s.couplings.push_back(air(acoustic[i], acoustic[j]));
}

void everyone(System& s)
{
    for (const auto& n : s.nodes) {
        std::vector<std::string> others;
        for (const auto& m : s.nodes)
            if (m.identity.id != n.identity.id)
                others.push_back(m.identity.id);
        s.channels.push_back(radio("radio-" + n.identity.id, n.identity.id, others));
    }
}

// Four emitters, a target with a pilot, a supervisor: the hybrid network of stage 3.
System focusing()
{
    System s;
    s.identity.id = "focus";
    s.name = "focus";
    s.environment.properties = {{"density", q(kRho, "kg/m^3")}, {"sound-speed", q(kC, "m/s")}};
    Node target = node("T", {0.1, 2.0, 0.0}, 1e-3);
    target.control.policy = policy("pilot", "fixed-rule", 50.0, {MessageKind::Measurement});
    s.nodes = {target};
    const double xs[4] = {-0.6, -0.15, 0.3, 0.7};
    for (int i = 0; i < 4; ++i) {
        Node e = node("E" + std::to_string(i + 1), {xs[i], 0.0, 0.05 * i}, 2e-3);
        e.control.policy = policy("phase-conjugation", "state-dependent", 20.0, {MessageKind::HealthStatus});
        s.nodes.push_back(e);
    }
    Node c = controller("C", {0.0, -1.0, 0.0});
    c.control.policy = policy("supervise", "cooperative-rule", 20.0);
    s.nodes.push_back(c);
    air(s, {"T", "E1", "E2", "E3", "E4"});
    everyone(s);
    Coordination co;
    co.architecture = "hybrid";
    co.central = "C";
    co.target = "T";
    s.coordination = co;
    return s;
}

CoordinationOptions focusingOptions()
{
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 3.0;
    o.pilotPeriod = 2.0;
    return o;
}

// Driven nodes that hold their initial command, and a listener B: every field is a closed-form sum.
System holding(int emitters)
{
    System s;
    s.identity.id = "hold";
    s.environment.properties = {{"density", q(kRho, "kg/m^3")}, {"sound-speed", q(kC, "m/s")}};
    std::vector<std::string> acoustic{"B"};
    s.nodes.push_back(node("B", {0.0, 1.0, 0.0}, 0.0));
    for (int i = 0; i < emitters; ++i) {
        Node a = node("A" + std::to_string(i + 1), {0.4 * i, 0.0, 0.0}, 1e-3, false);
        a.control.policy = policy("hold", "fixed-rule", 10.0);
        s.nodes.push_back(a);
        acoustic.push_back(a.identity.id);
    }
    air(s, acoustic);
    return s;
}

Complex green(double f, double rho, double c, double r) { return J * 2.0 * kPi * f * rho * std::exp(-J * 2.0 * kPi * f / c * r) / (4.0 * kPi * r); }

std::unique_ptr<Project> example()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "distributed" / "cooperative-focusing.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    return std::move(loaded.value().project);
}

}  // namespace

TEST(DistributedStudio, TheEngineSteppedToItsEndIsTheBatchRunAndAPauseChangesNothing)
{
    const System s = focusing();
    const CoordinationOptions o = focusingOptions();
    auto batch = runCoordination(s, o);
    ASSERT_TRUE(batch.ok()) << batch.message();
    auto engine = CoordinationEngine::create(s, o);
    ASSERT_TRUE(engine.ok()) << engine.message();
    CoordinationEngine& e = engine.value();
    EXPECT_EQ(e.epochs(), 60);
    // Stepped in two stretches with the record read in between (a pause): the same record, bit for bit.
    for (int k = 0; k < 23; ++k)
        ASSERT_TRUE(e.step().ok());
    EXPECT_NEAR(e.time(), 23 * 0.05, 1e-12);
    const CoordinationRecord partial = e.record();
    EXPECT_EQ(partial.time.size(), 23u);
    while (!e.finished())
        ASSERT_TRUE(e.step().ok());
    EXPECT_FALSE(e.step().ok());
    EXPECT_EQ(e.record().toJson().dump(), batch.value().toJson().dump());
    ASSERT_NE(e.lastField(), nullptr);
    EXPECT_GT(batch.value().finalEfficiency, 0.9);
}

TEST(DistributedStudio, ALiveFaultActsExactlyAsTheSameFaultGivenBeforeTheRun)
{
    const System s = focusing();
    CoordinationOptions o = focusingOptions();
    const CoordinationOptions::Fault fault{1.0, 2.0, "actuator-failure", "E2", "", 0.0};
    CoordinationOptions planned = o;
    planned.faults = {fault};
    auto batch = runCoordination(s, planned);
    ASSERT_TRUE(batch.ok()) << batch.message();
    auto engine = CoordinationEngine::create(s, o);
    ASSERT_TRUE(engine.ok());
    CoordinationEngine& e = engine.value();
    for (int k = 0; k < 20; ++k)
        ASSERT_TRUE(e.step().ok());
    // Not before the next epoch: what was simulated is not rewritten.
    CoordinationOptions::Fault early = fault;
    early.time = 0.5;
    EXPECT_FALSE(e.schedule(early).ok());
    EXPECT_FALSE(e.schedule(CoordinationOptions::Fault{1.0, 2.0, "gremlins", "E2", "", 0.0}).ok());
    EXPECT_FALSE(e.schedule(CoordinationOptions::Fault{1.0, 2.0, "actuator-failure", "E9", "", 0.0}).ok());
    ASSERT_TRUE(e.schedule(fault).ok());
    while (!e.finished())
        ASSERT_TRUE(e.step().ok());
    EXPECT_EQ(e.record().toJson().dump(), batch.value().toJson().dump());
}

TEST(DistributedStudio, AChangeOfTheMediumActsOnTheTruePhysicsAtItsTime)
{
    // A1 holds 1e-3 m^3/s; B listens 1 m away. Rigid apertures do not scatter: |p_B| is the monopole.
    const System s = holding(1);
    CoordinationOptions o;
    o.frequencyHz = 500.0;
    o.epoch = 0.1;
    o.duration = 0.6;
    o.initialCommands = {{"A1/driver", Complex(1e-3, 0.0)}};
    auto engine = CoordinationEngine::create(s, o);
    ASSERT_TRUE(engine.ok()) << engine.message();
    CoordinationEngine& e = engine.value();
    ASSERT_TRUE(e.step().ok());
    ASSERT_TRUE(e.step().ok());
    CoordinationOptions::EnvironmentChange water;
    water.time = e.time();
    water.properties = {{"density", q(998.0, "kg/m^3")}, {"sound-speed", q(1481.0, "m/s")}};
    ASSERT_TRUE(e.schedule(water).ok());
    // A temperature alone cannot change a medium whose density and sound speed are stated; a wrong unit is refused.
    CoordinationOptions::EnvironmentChange warm;
    warm.time = e.time();
    warm.properties = {{"temperature", q(310.0, "K")}};
    EXPECT_FALSE(e.schedule(warm).ok());
    CoordinationOptions::EnvironmentChange wrong;
    wrong.time = e.time();
    wrong.properties = {{"density", q(1.0, "g")}};
    EXPECT_FALSE(e.schedule(wrong).ok());
    while (!e.finished())
        ASSERT_TRUE(e.step().ok());
    const CoordinationRecord r = e.record();
    const NodeTrace& b = r.nodes.front();
    ASSERT_EQ(b.node, "B");
    const double air = std::abs(green(500.0, kRho, kC, 1.0)) * 1e-3, water1 = std::abs(green(500.0, 998.0, 1481.0, 1.0)) * 1e-3;
    EXPECT_NEAR(std::abs(b.truePressure[1]), air, 1e-9 * air);
    EXPECT_NEAR(std::abs(b.truePressure[2]), water1, 1e-9 * water1);
    EXPECT_NEAR(std::abs(b.truePressure[5]), water1, 1e-9 * water1);
    EXPECT_NE(std::find_if(r.decisions.begin(), r.decisions.end(), [](const std::string& d) { return d.find("the medium changes") != std::string::npos; }),
              r.decisions.end());
    EXPECT_EQ(e.physicalSystem().environment.properties.at("density").value, 998.0);
    EXPECT_EQ(e.system().environment.properties.at("density").value, kRho);  // what model-phase knows is the description
}

TEST(DistributedStudio, AnOperatorsModeChangeSilencesANodeFromItsTime)
{
    const System s = holding(2);
    CoordinationOptions o;
    o.frequencyHz = 400.0;
    o.epoch = 0.1;
    o.duration = 0.4;
    o.initialCommands = {{"A1/driver", Complex(1e-3, 0.0)}, {"A2/driver", Complex(0.0, 1e-3)}};
    auto engine = CoordinationEngine::create(s, o);
    ASSERT_TRUE(engine.ok());
    CoordinationEngine& e = engine.value();
    ASSERT_TRUE(e.step().ok());
    ASSERT_TRUE(e.schedule(CoordinationOptions::ModeChange{e.time(), "A2", OperatingMode::Off, "maintenance"}).ok());
    EXPECT_FALSE(e.schedule(CoordinationOptions::ModeChange{e.time(), "nobody", OperatingMode::Off, ""}).ok());
    while (!e.finished())
        ASSERT_TRUE(e.step().ok());
    const CoordinationRecord r = e.record();
    const double r1 = 1.0, r2 = std::hypot(0.4, 1.0);
    const Complex both = green(400.0, kRho, kC, r1) * 1e-3 + green(400.0, kRho, kC, r2) * Complex(0.0, 1e-3);
    const Complex alone = green(400.0, kRho, kC, r1) * 1e-3;
    EXPECT_NEAR(std::abs(r.nodes.front().truePressure[0]), std::abs(both), 1e-9 * std::abs(both));
    EXPECT_NEAR(std::abs(r.nodes.front().truePressure[1]), std::abs(alone), 1e-9 * std::abs(alone));
    EXPECT_EQ(r.nodes[2].mode[1], static_cast<int>(OperatingMode::Off));
}

TEST(DistributedStudio, TheSessionKeepsItsStatesAndItsTwoClocksApart)
{
    NetworkOperation op;
    EXPECT_EQ(op.state(), OperationState::Idle);
    EXPECT_FALSE(op.start().ok());
    EXPECT_FALSE(op.step().ok());
    CoordinationOptions bad = focusingOptions();
    bad.epoch = 0.0;
    EXPECT_FALSE(op.initialize(focusing(), bad).ok());
    ASSERT_TRUE(op.initialize(focusing(), focusingOptions()).ok());
    EXPECT_EQ(op.state(), OperationState::Initialized);
    EXPECT_FALSE(op.pause().ok());
    EXPECT_FALSE(op.resume().ok());
    ASSERT_TRUE(op.start().ok());
    EXPECT_EQ(op.state(), OperationState::Running);
    ASSERT_TRUE(op.step(4).ok());
    ASSERT_TRUE(op.pause().ok());
    EXPECT_EQ(op.epoch(), 4);
    EXPECT_NEAR(op.simulatedTime(), 0.2, 1e-12);
    EXPECT_GE(op.wallClock(), 0.0);
    ASSERT_TRUE(op.injectFault({op.simulatedTime(), op.simulatedTime() + 0.5, "sensor-failure", "E1", "", 0.0}).ok());
    ASSERT_TRUE(op.setMode({op.simulatedTime(), "E3", OperatingMode::Standby, "operator"}).ok());
    ASSERT_TRUE(op.moveNode({op.simulatedTime(), "T", Vec3(0.3, 1.9, 0.0)}).ok());
    auto until = op.runUntil(1.0);
    ASSERT_TRUE(until.ok()) << until.message();
    EXPECT_EQ(until.value(), 16);
    ASSERT_TRUE(op.resume().ok());
    const json st = op.status();
    for (const char* k : {"state", "simulatedTime", "wallClockSeconds", "realTimeFactor", "epochs", "epochsPlanned", "clocks", "objective", "log"})
        EXPECT_TRUE(st.contains(k)) << k;
    EXPECT_EQ(st["state"], "running");
    EXPECT_NEAR(st["simulatedTime"].get<double>(), 1.0, 1e-12);
    // Reset: back to 0 s; the changes made while it ran are gone from the run (and kept in the log).
    ASSERT_TRUE(op.reset().ok());
    EXPECT_EQ(op.epoch(), 0);
    EXPECT_TRUE(op.engine()->options().faults.empty());
    EXPECT_EQ(op.wallClock(), 0.0);
    ASSERT_TRUE(op.step(60).ok());
    EXPECT_EQ(op.state(), OperationState::Stopped);
    EXPECT_FALSE(op.step().ok());
    EXPECT_FALSE(op.injectFault({3.0, 4.0, "sensor-failure", "E1", "", 0.0}).ok());
    // The run after the reset is the batch run.
    auto batch = runCoordination(focusing(), focusingOptions());
    ASSERT_TRUE(batch.ok());
    EXPECT_EQ(op.engine()->record().toJson().dump(), batch.value().toJson().dump());
}

TEST(DistributedStudio, OptionsRoundTripAndAMisspeltOptionIsRefused)
{
    CoordinationOptions o = focusingOptions();
    o.faults = {{0.5, 1.5, "communication-loss", "", "radio-T", 0.0}};
    o.moves = {{1.0, "T", Vec3(0.1, 1.5, 0.0)}};
    o.environmentChanges = {{1.2, {{"sound-speed", q(340.0, "m/s")}, {"density", q(1.2, "kg/m^3")}}, "a cooler air mass"}};
    o.modeChanges = {{2.0, "E4", OperatingMode::Off, "a test"}};
    o.initialCommands = {{"E1/driver", Complex(1e-3, -2e-3)}};
    auto back = coordinationOptionsFromJson(toJson(o));
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(toJson(back.value()).dump(), toJson(o).dump());
    EXPECT_FALSE(coordinationOptionsFromJson(json{{"frequncyHz", 1000.0}}).ok());
    EXPECT_FALSE(coordinationOptionsFromJson(json{{"synchronization", "telepathy"}}).ok());
}

TEST(DistributedStudio, EditsGoThroughTheDescriptionsRules)
{
    System s = focusing();
    // A node document from a system document (the edit takes what toJson writes).
    System one;
    one.identity.id = "one";
    one.environment = s.environment;
    one.nodes = {node("E5", {1.0, 0.0, 0.0}, 2e-3)};
    const json item = one.toJson()["nodes"][0];
    auto added = editDistributed(s, {{"operation", "addNode"}, {"item", item}});
    ASSERT_TRUE(added.ok()) << added.message();
    EXPECT_NE(added.value().node("E5"), nullptr);
    EXPECT_FALSE(editDistributed(added.value(), {{"operation", "addNode"}, {"item", item}}).ok());  // the id exists
    // A coupling with a free gain is refused: a coupling is physics.
    json coupling = {{"id", "E5-T"}, {"mechanism", "acoustic-propagation"}, {"from", {{"node", "E5"}, {"interface", "mouth"}}},
                     {"to", {{"node", "T"}, {"interface", "mouth"}}}, {"model", "acoustic.freefield.point"}, {"parameters", {{"gain", {{"value", 2.0}, {"unit", "1"}}}}}};
    EXPECT_FALSE(editDistributed(added.value(), {{"operation", "addCoupling"}, {"item", coupling}}).ok());
    coupling.erase("parameters");
    auto connected = editDistributed(added.value(), {{"operation", "addCoupling"}, {"item", coupling}});
    ASSERT_TRUE(connected.ok()) << connected.message();
    // A node still named by a coupling, a channel or the coordination cannot be removed.
    auto refused = editDistributed(connected.value(), {{"operation", "removeNode"}, {"id", "E5"}});
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("coupling E5-T"), std::string::npos);
    EXPECT_FALSE(editDistributed(s, {{"operation", "removeNode"}, {"id", "T"}}).ok());
    // Position, mode, clock, coordination, environment.
    auto moved = editDistributed(s, {{"operation", "positionNode"}, {"node", "E1"}, {"position", {-0.7, 0.1, 0.0}}});
    ASSERT_TRUE(moved.ok()) << moved.message();
    EXPECT_NEAR(moved.value().node("E1")->position.x(), -0.7, 1e-15);
    EXPECT_FALSE(editDistributed(s, {{"operation", "setMode"}, {"node", "E1"}, {"mode", "dreaming"}}).ok());
    auto off = editDistributed(s, {{"operation", "setMode"}, {"node", "E1"}, {"mode", "off"}});
    ASSERT_TRUE(off.ok());
    EXPECT_EQ(off.value().node("E1")->control.mode, OperatingMode::Off);
    auto clock = editDistributed(s, {{"operation", "setClock"}, {"node", "E2"}, {"clock", {{"offset", 1e-4}, {"driftPpm", 20.0}}}});
    ASSERT_TRUE(clock.ok());
    EXPECT_EQ(clock.value().node("E2")->control.clock.driftPpm, 20.0);
    EXPECT_FALSE(editDistributed(s, {{"operation", "setCoordination"}, {"coordination", {{"architecture", "hybrid"}, {"central", "C"}, {"target", "Z"}}}}).ok());
    auto centralized = editDistributed(s, {{"operation", "setCoordination"}, {"coordination", {{"architecture", "centralized"}, {"central", "C"}, {"target", "T"}}}});
    ASSERT_TRUE(centralized.ok()) << centralized.message();
    EXPECT_EQ(centralized.value().coordination->architecture, "centralized");
    // A channel is information only: a digital channel naming a coupling is refused.
    System chan;
    chan.identity.id = "c";
    chan.channels = {radio("extra", "C", {"T"})};
    json ch = chan.toJson()["channels"][0];
    ch["couplings"] = json::array({"T-E1"});
    EXPECT_FALSE(editDistributed(s, {{"operation", "addChannel"}, {"item", ch}}).ok());
    ch["couplings"] = json::array();
    EXPECT_TRUE(editDistributed(s, {{"operation", "addChannel"}, {"item", ch}}).ok());
    EXPECT_FALSE(editDistributed(s, {{"operation", "levitate"}}).ok());
}

TEST(DistributedStudio, ViewsFilterThePhysicalAndTheInformationRelationApart)
{
    const System s = focusing();
    const NetworkView all = filterNetwork(s, {});
    EXPECT_EQ(all.nodes.size(), 6u);
    EXPECT_EQ(all.couplings.size(), 10u);
    EXPECT_EQ(all.channels.size(), 6u);
    NetworkFilter physical;
    physical.information = false;
    const NetworkView p = filterNetwork(s, physical);
    EXPECT_EQ(p.couplings.size(), 10u);
    EXPECT_TRUE(p.channels.empty());
    EXPECT_EQ(p.hiddenChannels, 6);
    auto info = networkFilterFromJson({{"physical", false}, {"nodeKinds", {"signal-processor", "acoustic-structure"}}});
    ASSERT_TRUE(info.ok());
    const NetworkView i = filterNetwork(s, info.value());
    EXPECT_TRUE(i.couplings.empty());
    EXPECT_EQ(i.nodes.size(), 6u);
    auto alone = networkFilterFromJson({{"around", "E1"}, {"depth", 0}});
    ASSERT_TRUE(alone.ok());
    const NetworkView a = filterNetwork(s, alone.value());
    EXPECT_EQ(a.nodes, std::vector<std::string>{"E1"});
    EXPECT_TRUE(a.couplings.empty() && a.channels.empty());
    auto search = networkFilterFromJson({{"search", "e3"}});
    ASSERT_TRUE(search.ok());
    EXPECT_EQ(filterNetwork(s, search.value()).nodes, std::vector<std::string>{"E3"});
    EXPECT_FALSE(networkFilterFromJson({{"colour", "red"}}).ok());
}

TEST(DistributedStudio, ANodeIsInspectedInTheContextOfTheNetwork)
{
    const System s = focusing();
    auto drive = networkDrive(s, 1000.0, "maximum");
    ASSERT_TRUE(drive.ok()) << drive.message();
    auto sol = solveNetwork(s, 1000.0, drive.value().drive);
    ASSERT_TRUE(sol.ok());
    auto run = runCoordination(s, focusingOptions());
    ASSERT_TRUE(run.ok());
    InspectionContext ctx;
    ctx.solution = &sol.value();
    ctx.record = &run.value();
    auto r = inspectNode(s, "E1", ctx);
    ASSERT_TRUE(r.ok()) << r.message();
    const json& x = r.value();
    for (const char* k : {"context", "geometry", "materials", "state", "constitutive", "sensors", "actuators", "controller", "objectives", "communication",
                          "coupling", "energy", "fidelity"})
        EXPECT_TRUE(x.contains(k)) << k;
    EXPECT_EQ(x["context"]["physicalNeighbours"].size(), 4u);
    EXPECT_EQ(x["context"]["relations"]["T"], "physical-and-information");
    EXPECT_EQ(x["context"]["relations"]["C"], "information-only");
    // The sensor's solved value is the network's output.
    int row = -1;
    for (size_t k = 0; k < sol.value().outputs.size(); ++k)
        if (sol.value().outputs[k].id == "E1/mic")
            row = static_cast<int>(k);
    ASSERT_GE(row, 0);
    EXPECT_NEAR(x["sensors"][0]["solved"]["magnitude"].get<double>(), std::abs(sol.value().y(row)), 1e-15);
    EXPECT_TRUE(x["sensors"][0].contains("run"));
    // Its coupling to T has the travel time of its length.
    for (const auto& c : x["coupling"]["couplings"])
        if (c["coupling"] == "T-E1") {
            const double d = (s.node("T")->position - s.node("E1")->position).norm();
            EXPECT_NEAR(c["solved"]["delay"].get<double>(), d / kC, 1e-12);
        }
    // Its balance closes: no duct, so the remainder is the numerical residual.
    const double injected = x["energy"]["solved"]["injected"].get<double>();
    EXPECT_GT(injected, 0.0);
    EXPECT_LT(std::abs(x["energy"]["solved"]["remainder"].get<double>()), 1e-9 * injected);
    EXPECT_EQ(x["controller"]["policy"]["law"]["id"], "phase-conjugation");
    EXPECT_EQ(x["communication"]["outgoing"][0]["channel"], "radio-E1");
    EXPECT_TRUE(x["communication"]["outgoing"][0].contains("run"));
    EXPECT_FALSE(inspectNode(s, "Z", ctx).ok());
}

TEST(DistributedStudio, TheNetworkAnalysisAgreesWithItsParts)
{
    // An information chain A -> B -> C (2 ms and 3 ms) besides the physics.
    System s = holding(2);
    s.nodes.push_back(controller("C", {0.0, -1.0, 0.0}));
    s.channels = {radio("ab", "A1", {"A2"}, 2e-3), radio("bc", "A2", {"C"}, 3e-3)};
    s.coordination = Coordination{"decentralized", "", {}, "B", ""};
    auto drive = networkDrive(s, 600.0, "focused");
    ASSERT_TRUE(drive.ok()) << drive.message();
    auto a = analyzeNetwork(s, 600.0, drive.value().drive, {}, {});
    ASSERT_TRUE(a.ok()) << a.message();
    const json& x = a.value();
    bool found = false;
    for (const auto& r : x["signalPaths"]["information"])
        if (r["from"] == "A1" && r["to"] == "C") {
            found = true;
            EXPECT_EQ(r["route"], json::array({"A1", "A2", "C"}));
            EXPECT_NEAR(r["latency"].get<double>(), 2e-3 + 64.0 / 250e3 + 3e-3 + 64.0 / 250e3, 1e-15);
        }
    EXPECT_TRUE(found);
    EXPECT_FALSE(x["informationConnectivity"]["stronglyConnected"].get<bool>());
    EXPECT_EQ(x["physicalConnectivity"]["components"].size(), 2u);  // the acoustic nodes, and C alone
    // The focused drive reaches the coherent optimum exactly.
    EXPECT_NEAR(x["objectivePerformance"]["solved"]["efficiency"].get<double>(), 1.0, 1e-12);
    EXPECT_EQ(x["energyTransfer"]["statement"]["balance"], "verified");
    EXPECT_TRUE(x["faultImpact"].contains("nodes"));
    const StabilityResult ref = delayedCorrectionStability(1.0, 1);
    EXPECT_EQ(x["synchronization"]["reference"]["stable"].get<bool>(), ref.stable);
}

TEST(DistributedStudio, ParticleVelocityAndIntensityFollowTheMomentumEquation)
{
    const System s = holding(2);
    auto sol = solveNetwork(s, 700.0, {{"A1/driver", Complex(1e-3, 0.0)}, {"A2/driver", Complex(0.0, 5e-4)}});
    ASSERT_TRUE(sol.ok()) << sol.message();
    const NetworkSolution& n = sol.value();
    const double w = 2.0 * kPi * 700.0, h = 1e-6;
    for (const Vec3& x : {Vec3(0.3, 0.8, 0.2), Vec3(-1.0, 2.0, 0.5), Vec3(1.7, -0.4, -0.3)}) {
        const Eigen::Vector3cd v = particleVelocityAt(n, x);
        for (int a = 0; a < 3; ++a) {
            Vec3 e = Vec3::Zero();
            e[a] = h;
            // An independent derivative: central differences of the field itself, v = -grad p / (j w rho).
            const Complex fd = -(fieldAt(n, x + e) - fieldAt(n, x - e)) / (2.0 * h) / (J * w * kRho);
            EXPECT_LT(std::abs(v[a] - fd), 1e-6 * v.norm()) << a;
        }
    }
    // One monopole: the intensity is radial and |p|^2 / (2 rho c) exactly.
    const System one = holding(1);
    auto single = solveNetwork(one, 700.0, {{"A1/driver", Complex(1e-3, 0.0)}});
    ASSERT_TRUE(single.ok());
    const Vec3 x(0.0, -0.6, 0.0);
    const Complex p = fieldAt(single.value(), x);
    const Eigen::Vector3cd v = particleVelocityAt(single.value(), x);
    const Vec3 I(0.5 * (p * std::conj(v.x())).real(), 0.5 * (p * std::conj(v.y())).real(), 0.5 * (p * std::conj(v.z())).real());
    // The passive aperture B re-radiates: compare with the driven aperture's own field, B being rigid and silent.
    EXPECT_NEAR(I.norm(), std::norm(p) / (2.0 * kRho * kC), 1e-9 * I.norm());
    EXPECT_LT(std::abs(I.x()), 1e-12 * I.norm());
}

TEST(DistributedStudio, TheSceneKeepsPhysicalAndInformationDatasetsApart)
{
    const System s = focusing();
    auto run = runCoordination(s, focusingOptions());
    ASSERT_TRUE(run.ok());
    auto drive = networkDrive(s, 1000.0, "focused");
    ASSERT_TRUE(drive.ok());
    DistributedSceneOptions o;
    o.frequencyHz = 1000.0;
    o.drive = drive.value().drive;
    o.driveDescription = drive.value().description;
    o.record = &run.value();
    o.plane = FieldPlane{Vec3(-1.0, -0.5, 0.0), Vec3(2.0, 0.0, 0.0), Vec3(0.0, 3.0, 0.0), 21, 31};
    o.useful = {"T.mouth"};
    auto scene = distributedScene(s, o);
    ASSERT_TRUE(scene.ok()) << scene.message();
    const DistributedScene& sc = scene.value();
    for (const char* id : {"network/nodes", "network/node-kinds", "network/coupling-delay", "network/coupling-direction", "network/channel-latency",
                           "network/channel-transport", "wave/pressure", "wave/particle-velocity", "wave/intensity", "wave/interference",
                           "control/target-true", "control/efficiency", "control/channel-latency", "energy/injected", "energy/coupling-power"})
        EXPECT_NE(sc.find(id), nullptr) << id;
    // Information datasets carry seconds or categories, never power; couplings carry power or travel time.
    for (const auto& i : sc.items) {
        if (i.id.find("channel") != std::string::npos)
            EXPECT_TRUE(i.dataset.metadata.quantity.unit == "s" || i.dataset.metadata.quantity.unit == "1") << i.id;
        if (i.dataset.metadata.quantity.unit == "W")
            EXPECT_EQ(i.id.find("channel"), std::string::npos) << i.id;
        EXPECT_TRUE(i.dataset.validate().ok()) << i.id;
    }
    EXPECT_EQ(sc.find("network/channel-latency")->tuples.size(), 30u);  // six channels to five destinations each
    // Every control series shares one time axis: they play back together.
    const DistributedSceneItem* first = sc.find("control/target-true");
    for (const auto& i : sc.items)
        if (i.domain == "control" && i.presentation == "plot")
            EXPECT_EQ(i.dataset.geometry.get(), first->dataset.geometry.get()) << i.id;
    // The pressure on the plane is the network's field, sampled over the whole plane (REQ-AUTO-20261206-006: the
    // grid's axes were the plane's edges divided by its cells, and the field covered a fortieth of it).
    const auto& pressure = sc.find("wave/pressure")->dataset;
    EXPECT_LT((pressure.geometry->position(0) - Vec3(-1.0, -0.5, 0.0)).norm(), 1e-12);
    EXPECT_LT((pressure.geometry->position(20 + 21 * 30) - Vec3(1.0, 2.5, 0.0)).norm(), 1e-12);
    EXPECT_LT((pressure.geometry->position(7 + 21 * 12) - Vec3(-0.3, 0.7, 0.0)).norm(), 1e-12);
    auto sol = solveNetwork(s, 1000.0, o.drive);
    ASSERT_TRUE(sol.ok());
    const Vec3 x = pressure.geometry->position(7 + 21 * 12);
    EXPECT_LT(std::abs(pressure.value(0, 7 + 21 * 12) - fieldAt(sol.value(), x)), 1e-12 * std::abs(fieldAt(sol.value(), x)));
    // One colour scale for every drive (REQ-AUTO-20261206-006): its top is the coherent optimum at the target, which the
    // focused drive reaches there; a scene of another drive keeps it.
    const DistributedSceneItem* p = sc.find("wave/pressure");
    ASSERT_TRUE(p->colorTop.has_value());
    const std::string target = pressureOutputOf(s, s.coordination->target);
    int row = -1;
    for (size_t r = 0; r < sol.value().outputs.size(); ++r)
        if (sol.value().outputs[r].id == target)
            row = static_cast<int>(r);
    ASSERT_GE(row, 0);
    EXPECT_NEAR(*p->colorTop, std::abs(sol.value().y(row)), 1e-9 * *p->colorTop);
    EXPECT_EQ(sc.toJson()["items"][static_cast<size_t>(p - sc.items.data())]["colorRange"]["maximum"].get<double>(), *p->colorTop);
    auto maximum = networkDrive(s, 1000.0, "maximum");
    ASSERT_TRUE(maximum.ok());
    DistributedSceneOptions om = o;
    om.drive = maximum.value().drive;
    om.record = nullptr;
    auto other = distributedScene(s, om);
    ASSERT_TRUE(other.ok()) << other.message();
    EXPECT_NEAR(*other.value().find("wave/pressure")->colorTop, *p->colorTop, 1e-9 * *p->colorTop);
    EXPECT_FALSE(sc.pathway.bands.empty());
    EXPECT_NO_THROW((void)sc.toJson(true).dump());
}

TEST(DistributedStudio, TheAutomaticPlaneLiesUnderEveryNodeAndCoversThem)
{
    // At the lowest node's height (REQ-AUTO-20261206-006): at the nodes' mean height the opaque field hid the nodes below it.
    System s = focusing();
    ASSERT_GE(s.nodes.size(), 2u);
    s.nodes[0].position.z() = -0.05;
    s.nodes[1].position.z() = 0.2;
    const FieldPlane p = automaticPlane(s);
    EXPECT_DOUBLE_EQ(p.origin.z(), -0.05);
    EXPECT_EQ(p.u.z(), 0.0);
    EXPECT_EQ(p.v.z(), 0.0);
    for (const auto& n : s.nodes) {
        EXPECT_GE(n.position.z(), p.origin.z()) << n.identity.id;
        EXPECT_GT(n.position.x(), p.origin.x()) << n.identity.id;
        EXPECT_LT(n.position.x(), p.origin.x() + p.u.x()) << n.identity.id;
        EXPECT_GT(n.position.y(), p.origin.y()) << n.identity.id;
        EXPECT_LT(n.position.y(), p.origin.y() + p.v.y()) << n.identity.id;
    }
}

TEST(DistributedStudio, TwoEqualInPhaseInputsInterfereFullyOnTheirSymmetryPlane)
{
    // A1 and A2 at x = 0 and 0.4, B on the symmetry plane: the inputs' contributions are equal there.
    System s = holding(2);
    s.nodes.front().position = Vec3(0.2, 1.0, 0.0);
    DistributedSceneOptions o;
    o.frequencyHz = 500.0;
    o.drive = {{"A1/driver", Complex(1e-3, 0.0)}, {"A2/driver", Complex(1e-3, 0.0)}};
    o.plane = FieldPlane{Vec3(0.2, 2.0, -0.5), Vec3(0.0, 0.0, 1.0), Vec3(0.0, 1.0, 0.0), 3, 3};
    auto scene = distributedScene(s, o);
    ASSERT_TRUE(scene.ok()) << scene.message();
    const auto& d = scene.value().find("wave/interference")->dataset;
    for (std::size_t i = 0; i < d.tupleCount(); ++i)
        EXPECT_NEAR(d.real(0, i), 2.0, 1e-9);
    // B is passive but rigid: in this model a rigid compact aperture scatters nothing, and the scattered field says so.
    const auto* scattered = scene.value().find("wave/scattered");
    ASSERT_NE(scattered, nullptr);
    const auto& total = scene.value().find("wave/pressure")->dataset;
    for (std::size_t i = 0; i < scattered->dataset.tupleCount(); ++i)
        EXPECT_LT(std::abs(scattered->dataset.value(0, i)), 1e-12 * std::abs(total.value(0, i)));
}

TEST(DistributedStudio, AStudyExportsAndReplaysBitForBit)
{
    auto project = example();
    ASSERT_TRUE(project);
    auto exported = evaluateDistributed({{"operation", "export"}, {"system", "cooperative-focusing"}, {"frequencyHz", 1000.0}, {"drive", "focused"},
                                         {"options", {{"frequencyHz", 1000.0}, {"epoch", 0.05}, {"duration", 1.0}, {"pilotPeriod", 0.5}}}},
                                        project.get());
    ASSERT_TRUE(exported.ok()) << exported.message();
    json study = exported.value()["result"];
    EXPECT_EQ(study["format"], kDistributedStudyFormat);
    EXPECT_TRUE(study["results"].contains("run"));
    auto replay = evaluateDistributed({{"operation", "replay"}, {"study", study}}, project.get());
    ASSERT_TRUE(replay.ok()) << replay.message();
    EXPECT_TRUE(replay.value()["reproduced"].get<bool>()) << replay.value()["where"];
    EXPECT_EQ(replay.value()["largestRelativeDifference"].get<double>(), 0.0);
    study["results"]["energy"]["injected"] = study["results"]["energy"]["injected"].get<double>() * 1.01;
    auto tampered = evaluateDistributed({{"operation", "replay"}, {"study", study}}, project.get());
    ASSERT_TRUE(tampered.ok());
    EXPECT_FALSE(tampered.value()["reproduced"].get<bool>());
    EXPECT_EQ(tampered.value()["where"], "results.energy.injected");
}

TEST(DistributedStudio, TheExampleIsAValidNetworkAndEveryEvaluationAnswers)
{
    auto project = example();
    ASSERT_TRUE(project);
    auto w = workspaceOf(*project);
    ASSERT_TRUE(w.ok()) << w.message();
    ASSERT_EQ(w.value().systems.size(), 1u);
    EXPECT_TRUE(unresolvedReferences(w.value().systems.front(), *project).empty());
    const json base{{"system", "cooperative-focusing"}, {"frequencyHz", 1000.0}};
    for (const char* op : {"describe", "view", "solve", "influence", "inspect", "analyze", "resilience", "energy", "stability", "validation", "scene"}) {
        json r = base;
        r["operation"] = op;
        if (std::string(op) == "inspect")
            r["node"] = "R";
        auto out = evaluateDistributed(r, project.get());
        EXPECT_TRUE(out.ok()) << op << ": " << out.message();
    }
    auto region = evaluateDistributed({{"operation", "region"}, {"system", "cooperative-focusing"}, {"frequencyHz", 1000.0}, {"region", "focus"}, {"drive", "focused"}},
                                      project.get());
    ASSERT_TRUE(region.ok()) << region.message();
    EXPECT_GT(region.value()["result"]["interferenceGain"].get<double>(), 1.0);
    auto validation = evaluateDistributed({{"operation", "validation"}, {"system", "cooperative-focusing"}, {"frequencyHz", 1000.0}}, project.get());
    ASSERT_TRUE(validation.ok());
    EXPECT_LT(validation.value()["result"]["energyBalance"]["relativeResidual"].get<double>(), 1e-9);
    // The resonator R is passive: its inspection shows a Helmholtz port and no sensor.
    auto inspect = evaluateDistributed({{"operation", "inspect"}, {"system", "cooperative-focusing"}, {"frequencyHz", 1000.0}, {"node", "R"}}, project.get());
    ASSERT_TRUE(inspect.ok());
    EXPECT_EQ(inspect.value()["result"]["constitutive"]["ports"][0]["model"], "acoustic.helmholtz");
    EXPECT_GT(inspect.value()["result"]["energy"]["solved"]["absorbedByDevices"].get<double>(), 0.0);
    // Strategies on the same measures.
    auto compared = evaluateDistributed({{"operation", "compareStrategies"},
                                         {"system", "cooperative-focusing"},
                                         {"options", {{"frequencyHz", 1000.0}, {"epoch", 0.05}, {"duration", 1.5}, {"pilotPeriod", 1.0}}},
                                         {"variants", json::array({{{"name", "as described"}},
                                                                   {{"name", "E2 off"}, {"edits", json::array({{{"operation", "setMode"}, {"node", "E2"}, {"mode", "off"}}})}},
                                                                   {{"name", "slower pilot"}, {"options", {{"pilotPeriod", 2.0}}}}})}},
                                        project.get());
    ASSERT_TRUE(compared.ok()) << compared.message();
    const json& rows = compared.value()["result"]["variants"];
    ASSERT_EQ(rows.size(), 3u);
    for (const auto& row : rows)
        for (const char* k : {"meanEfficiency", "finalEfficiency", "controlEnergy", "communicationEnergy", "messagesDelivered", "energy"})
            EXPECT_TRUE(row.contains(k)) << k;
    EXPECT_LT(rows[1]["controlEnergy"].get<double>(), rows[0]["controlEnergy"].get<double>());  // one emitter fewer injects less
    EXPECT_FALSE(evaluateDistributed({{"operation", "solve"}, {"system", "cooperative-focusing"}}, project.get()).ok());  // no frequency
    EXPECT_FALSE(evaluateDistributed({{"operation", "fly"}, {"system", "cooperative-focusing"}, {"frequencyHz", 1.0}}, project.get()).ok());
}

TEST(DistributedStudio, TheServiceEditsUndoablyAndOperatesTheNetwork)
{
    services::OwnedProjectHost host(example(), 2);
    services::Session session(host);
    host.setSession(&session);
    auto& svc = session.services().distributed;
    const services::CallContext local{};
    auto listed = svc.systems(local);
    ASSERT_TRUE(listed);
    ASSERT_EQ(listed.value()["systems"].size(), 1u);
    // An edit is one undoable change and goes through the rules.
    auto moved = svc.edit(local, {{"system", "cooperative-focusing"}, {"operation", "positionNode"}, {"node", "R"}, {"position", {1.0, 1.0, 0.0}}});
    ASSERT_TRUE(moved) << moved.error().message;
    auto after = workspaceOf(session.project());
    EXPECT_NEAR(after.value().system("cooperative-focusing")->node("R")->position.x(), 1.0, 1e-15);
    EXPECT_EQ(after.value().system("cooperative-focusing")->identity.revision, 2);
    ASSERT_TRUE(session.services().project.undo(local));
    EXPECT_NEAR(workspaceOf(session.project()).value().system("cooperative-focusing")->node("R")->position.x(), 0.9, 1e-15);
    EXPECT_FALSE(svc.edit(local, {{"system", "cooperative-focusing"}, {"operation", "removeNode"}, {"id", "T"}}));
    EXPECT_FALSE(svc.edit(local, {{"system", "nothing"}, {"operation", "setSystem"}}));
    // The operation: initialize, start for a stretch, a fault now, step, the record, the scene.
    EXPECT_FALSE(svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "step"}}));
    auto init = svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "initialize"},
                                    {"options", {{"frequencyHz", 1000.0}, {"epoch", 0.05}, {"duration", 2.0}, {"pilotPeriod", 1.0}}}});
    ASSERT_TRUE(init) << init.error().message;
    EXPECT_EQ(init.value()["status"]["state"], "initialized");
    auto started = svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "start"}, {"until", 0.5}});
    ASSERT_TRUE(started) << started.error().message;
    EXPECT_EQ(started.value()["status"]["state"], "paused");
    EXPECT_NEAR(started.value()["status"]["simulatedTime"].get<double>(), 0.5, 1e-12);
    auto fault = svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "fault"},
                                     {"fault", {{"kind", "actuator-failure"}, {"node", "E1"}, {"duration", 0.5}}}});
    ASSERT_TRUE(fault) << fault.error().message;
    auto env = svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "environment"},
                                   {"properties", {{"sound-speed", {{"value", 340.0}, {"unit", "m/s"}}}}}});
    ASSERT_TRUE(env) << env.error().message;
    auto resumed = svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "resume"}, {"toEnd", true}});
    ASSERT_TRUE(resumed) << resumed.error().message;
    EXPECT_EQ(resumed.value()["status"]["state"], "stopped");
    EXPECT_EQ(resumed.value()["status"]["faultLog"].size(), 2u);
    auto record = svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "record"}});
    ASSERT_TRUE(record);
    EXPECT_EQ(record.value()["result"]["time"].size(), 40u);
    auto scene = svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "scene"}, {"plane", {{"nu", 11}, {"nv", 11}}}});
    ASSERT_TRUE(scene) << scene.error().message;
    auto inspect = svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "inspect"}, {"node", "E1"}});
    ASSERT_TRUE(inspect) << inspect.error().message;
    EXPECT_EQ(inspect.value()["result"]["controller"]["runMode"], "autonomous");
    EXPECT_FALSE(svc.operate(local, {{"system", "cooperative-focusing"}, {"action", "dance"}}));
    ASSERT_NE(svc.operation("cooperative-focusing"), nullptr);
    // A read-only client may look but not operate.
    auto opened = session.openSession("reader", services::Interface::Grpc, static_cast<std::uint32_t>(services::Permission::Read),
                                      services::kDefaultRemotePermissions);
    services::CallContext reader;
    reader.sessionId = opened.value().id;
    reader.source = services::Interface::Grpc;
    EXPECT_TRUE(svc.operate(reader, {{"system", "cooperative-focusing"}, {"action", "status"}}));
    EXPECT_FALSE(svc.operate(reader, {{"system", "cooperative-focusing"}, {"action", "reset"}}));
    EXPECT_FALSE(svc.edit(reader, {{"system", "cooperative-focusing"}, {"operation", "setMode"}, {"node", "E1"}, {"mode", "off"}}));
    EXPECT_TRUE(svc.catalog(reader));
    // Deleting the system ends its operation.
    ASSERT_TRUE(svc.deleteSystem(local, "cooperative-focusing"));
    EXPECT_EQ(svc.operation("cooperative-focusing"), nullptr);
}
