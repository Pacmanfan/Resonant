#include "coupling/DistributedCoordination.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <optional>
#include <set>
#include <sstream>

namespace resonant::coupling {

using distributed::Domain;
using distributed::MessageKind;
using distributed::Node;
using distributed::OperatingMode;
using distributed::System;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex kJ(0.0, 1.0);
const double kNaN = std::numeric_limits<double>::quiet_NaN();

std::string fmt(double v, int precision = 4)
{
    std::ostringstream o;
    o.precision(precision);
    o << v;
    return o.str();
}

double wrapPhase(double a) { return std::atan2(std::sin(a), std::cos(a)); }

json complexJson(Complex c) { return json::array({c.real(), c.imag()}); }

// --- the runtime of one node ----------------------------------------------------------------

struct Actuator {
    std::string input;  // node/actuator, a column of the network operator
    double maximum = 0.0;
    double responseTime = 0.0;
    Complex command{0.0, 0.0}, applied{0.0, 0.0};  // against the node's clock
};

// Phase stepping over a list of units (nodes, or groups through their regional controllers).
struct Stepper {
    std::vector<std::string> units;
    std::map<std::string, double> phase;  // the unit's current phase, rad
    size_t unit = 0;
    int step = 0;      // 0..3 waiting for the report of phase + step pi/2; 4: the result is sent
    int pass = 0;
    double waitUntil = 0.0;  // controller's local time after which a report counts
    double values[4] = {0, 0, 0, 0};
    bool active = false, done = false;
};

struct NodeRuntime {
    const Node* node = nullptr;
    std::string id;
    NodeClock clock;
    std::vector<Actuator> actuators;
    std::optional<PhasorSensor> sensor;
    std::string sensorOutput;  // node/sensor id among the network's outputs
    std::optional<PhasorEstimator> estimator;
    std::deque<PhasorReading> waiting;  // taken, not yet available
    std::optional<PhasorReading> latest;
    bool fresh = false;
    std::string law;
    double period = 0.0, nextRun = 0.0;
    OperatingMode mode = OperatingMode::Standby;
    // phase-conjugation
    std::optional<Complex> pilotReading;
    bool listening = false;
    // reports received
    std::optional<double> report;  // |p|^2 from the target
    double reportLocal = -1.0;     // the receiver's local time of its arrival
    // stepping (central, regional, supervisor)
    Stepper stepper;
    bool hasTurn = false;                  // regional: the supervisor gave the turn
    double syncAccumulator = 0.0;          // corrections of this epoch's synchronization messages
    double groupPhase = 0.0;               // regional: the group's common phase
    std::vector<std::string> members;      // regional: its group
    std::string leader;                    // a member: its regional controller
    // supervision
    double best = 0.0;
    int below = 0;
    std::set<std::string> failedSensors;
    // extra pilot slots ordered by a supervisor, [from, to) true time
    std::vector<std::pair<double, double>> extraSlots;
    double nextReport = 0.0, nextHealth = 0.0, nextSync = 0.0;
    // health supervision (stage 5)
    std::map<std::string, double> lastHeard;  // node -> local time of its last health report
    std::set<std::string> isolated;
    OperatingMode modeBeforeShutdown = OperatingMode::Standby;
};

bool drives(const NodeRuntime& n) { return !n.actuators.empty(); }

}  // namespace

// --- the engine -------------------------------------------------------------------------------
//
// The state of a run between epochs (stage 6, RES-DPS-034). `setup` is what runCoordination did
// before its epoch loop, `advance` one pass of that loop and `summarize` what it computed after it;
// the names of the members are the names the run's variables had, so the physics reads as before.

struct CoordinationEngine::Impl {
    distributed::System system;  // as described; every runtime points into this copy
    CoordinationOptions o;
    distributed::Coordination coordination;
    std::string architecture;
    double w = 0.0;
    CoordinationRecord rec;
    std::set<std::string> networkWarnings;  // the network's warnings already recorded in the run
    NetworkSolution operatorAt;  // the network operator of the system as described
    std::optional<MessageNetwork> messaging;
    std::vector<NodeRuntime> nodes;
    std::map<std::string, size_t> index;
    NodeRuntime* target = nullptr;
    NodeRuntime* central = nullptr;
    int targetRow = -1;
    System physical;  // the physical system, changed by the moves and the medium's changes as the run goes
    std::vector<bool> moved, environmentApplied, modeApplied;
    int settle = 0;
    std::map<std::string, double> interference;  // in-band operating field at each node (Pa rms), updated per epoch
    optimization::Random jitterRandom{1};
    double estimationSum = 0.0, measurementSum = 0.0;
    long estimationCount = 0, measurementCount = 0;
    std::optional<double> lastTargetReport;
    long epochs = 0;
    long e = 0;  // epochs simulated
    std::vector<bool> faultOn;
    std::optional<NetworkSolution> last;

    NodeRuntime* nodeOf(const std::string& id)
    {
        const auto it = index.find(id);
        return it == index.end() ? nullptr : &nodes[it->second];
    }
    double optimumOf(const NetworkSolution& s) const
    {
        double sum = 0.0;
        if (targetRow < 0)
            return sum;
        for (const auto& n : nodes) {
            if (&n == target)
                continue;
            for (const auto& a : n.actuators)
                for (size_t k = 0; k < s.inputs.size(); ++k)
                    if (s.inputs[k].id == a.input)
                        sum += a.maximum * std::abs(s.H(targetRow, static_cast<int>(k)));
        }
        return sum;
    }
    // The schedule of pilot slots.
    bool inPilot(const NodeRuntime& n, double t) const
    {
        if (o.pilotPeriod > 0.0) {
            const double k = std::floor(t / o.pilotPeriod + 1e-9);
            if (t - k * o.pilotPeriod < o.pilotEpochs * o.epoch - 1e-12)
                return true;
        }
        return std::any_of(n.extraSlots.begin(), n.extraSlots.end(), [&](const auto& s) { return t >= s.first - 1e-12 && t < s.second - 1e-12; });
    }
    // Sending helper: a message from node `from` to `to` on the first channel that carries it.
    bool sendMessage(NodeRuntime& from, const std::string& to, MessageKind kind, const std::string& topic, std::vector<double> payload, double t,
                     bool reliable)
    {
        MessageNetwork& net = *messaging;
        const std::string channel = net.channelFor(from.id, to, kind);
        if (channel.empty())
            return false;
        std::map<std::string, double> inBand;
        if (const auto* ch = system.channel(channel); ch && ch->signalling) {
            const double lo = ch->signalling->carrierHz, hi = lo + ch->signalling->alphabet * ch->signalling->symbolRateHz;
            if (o.frequencyHz >= lo - ch->signalling->symbolRateHz && o.frequencyHz <= hi)
                inBand = interference;
        }
        Message m;
        m.kind = kind;
        m.from = from.id;
        m.to = to;
        m.channel = channel;
        m.stamp = from.clock.local(t);
        m.topic = topic;
        m.payload = std::move(payload);
        m.reliable = reliable;
        m.bits = 32 + 32 * static_cast<int>(m.payload.size());
        return net.send(m, t, inBand);
    }
    void decide(double t, const NodeRuntime& n, const std::string& action) { rec.decisions.push_back(fmt(t, 6) + " s, " + n.id + ": " + action); }
    // A command to a driven node: applied directly when the controller commands itself.
    void command(NodeRuntime& controller, const std::string& unit, double phase, double t, const std::string& topic)
    {
        NodeRuntime* u = nodeOf(unit);
        if (!u)
            return;
        if (topic == "phase" && u == &controller) {
            for (auto& a : u->actuators)
                a.command = std::polar(a.maximum, phase);
            return;
        }
        if (!sendMessage(controller, unit, MessageKind::ConfigurationUpdate, topic, {phase}, t, true))
            rec.warnings.push_back(controller.id + " cannot reach " + unit + " with a configuration update: no channel carries it");
    }
    double jitterOf(const NodeRuntime& n) { return n.clock.model.jitterRms > 0.0 ? n.clock.model.jitterRms * jitterRandom.normal() : 0.0; }
    // Faults: which are active, and their effects this epoch.
    const CoordinationOptions::Fault* faulted(const std::string& kind, const std::string& id) const
    {
        for (size_t k = 0; k < o.faults.size(); ++k)
            if (faultOn[k] && o.faults[k].kind == kind && (o.faults[k].node == id || o.faults[k].channel == id))
                return &o.faults[k];
        return nullptr;
    }
    // The latency of a detection: since the last injected fault that silences or concerns the node.
    double faultStart(const std::string& node, double t) const
    {
        double start = kNaN;
        for (const auto& fl : o.faults) {
            if (fl.time > t)
                continue;
            const auto* ch = system.channel(fl.channel);
            if (fl.node == node || (ch && ch->from == node))
                start = std::isnan(start) ? fl.time : std::max(start, fl.time);
        }
        return start;
    }

    // A temperature alone does not change a medium whose density and sound speed are stated.
    Status checkMedium(const CoordinationOptions::EnvironmentChange& c) const
    {
        const auto& p = system.environment.properties;
        if (c.properties.count("temperature") && !c.properties.count("density") && !c.properties.count("sound-speed") && p.count("density")
            && p.count("sound-speed"))
            return Status::failure("the medium states its density and sound speed: a temperature alone does not change them (give the new density "
                                   "and sound speed)");
        return Status::success();
    }

    Status setup();
    Status advance();
    void summarize(CoordinationRecord& r) const;
};

namespace {

Status checkFault(const CoordinationOptions::Fault& fl)
{
    static const std::set<std::string> kinds{"sensor-failure", "actuator-failure", "node-shutdown", "communication-loss", "delayed-information",
                                             "stale-measurements", "reduced-authority", "controller-instability", "coupling-degradation",
                                             "material-failure"};
    if (!kinds.count(fl.kind))
        return Status::failure("'" + fl.kind + "' is not a kind of fault");
    if (fl.until <= fl.time)
        return Status::failure("a fault must end after it begins");
    return Status::success();
}

Status checkEnvironment(const CoordinationOptions::EnvironmentChange& c)
{
    static const std::map<std::string, std::string> units{
        {"density", "kg/m^3"}, {"sound-speed", "m/s"}, {"attenuation", "1/m"}, {"temperature", "K"}};
    if (c.properties.empty())
        return Status::failure("a change of the medium names at least one property");
    for (const auto& [name, value] : c.properties) {
        const auto u = units.find(name);
        if (u == units.end())
            return Status::failure("'" + name + "' is not a property of the medium the network solves (density, sound-speed, attenuation, temperature)");
        if (value.unit != u->second)
            return Status::failure("the medium's " + name + " is given in " + u->second + ", not '" + value.unit + "'");
        if (!std::isfinite(value.value) || (name != "attenuation" && !(value.value > 0.0)) || value.value < 0.0)
            return Status::failure("the medium's " + name + " must be " + (name == "attenuation" ? "non-negative" : "positive"));
    }
    return Status::success();
}

}  // namespace

Status CoordinationEngine::Impl::setup()
{
    if (Status v = system.validate(); !v.ok())
        return Status::failure(v.message());
    if (!(o.frequencyHz > 0.0) || !(o.duration > 0.0) || !(o.epoch > 0.0) || o.epoch > o.duration)
        return Status::failure("the coordination run needs a positive frequency, duration and epoch (the epoch not longer than the run)");
    coordination = system.coordination.value_or(distributed::Coordination{});
    architecture = coordination.architecture;
    w = 2.0 * kPi * o.frequencyHz;

    rec.system = system.identity.id;
    rec.architecture = architecture;
    rec.frequency = o.frequencyHz;
    rec.epoch = o.epoch;

    // The network operator of the system: the true physics of every epoch.
    auto base = solveNetwork(system, o.frequencyHz, {}, o.network);
    if (!base)
        return Status::failure(base.message());
    operatorAt = base.take();
    double longestDelay = 0.0;
    for (const auto& c : operatorAt.couplings)
        longestDelay = std::max(longestDelay, c.delay);
    if (o.epoch < 5.0 * longestDelay)
        rec.warnings.push_back("the epoch (" + fmt(o.epoch) + " s) is not long against the longest propagation delay (" + fmt(longestDelay)
                               + " s): the quasi-static field of an epoch is an approximation");
    rec.longestDelay = longestDelay;
    // The settling of the field: a resonant port rings for its decay time after a change, which the
    // steady state of an epoch leaves out (RES-DPS-042).
    for (const PortDecay& d : portDecayTimes(system, o.frequencyHz, &operatorAt)) {
        if (d.time > rec.slowestDecay) {
            rec.slowestDecay = d.time;
            rec.slowestDecayPort = d.port;
        }
    }
    if (o.epoch < 5.0 * rec.slowestDecay)
        rec.warnings.push_back("the epoch (" + fmt(o.epoch) + " s) is not long against the slowest settling time (" + fmt(rec.slowestDecay)
                               + " s, the decay of " + rec.slowestDecayPort + "): the steady state of an epoch leaves its ringing out");

    // Messages.
    MessagingOptions mo;
    mo.frequencyHz = o.frequencyHz;
    mo.seed = o.seed * 7919 + 1;
    mo.maximumAge = o.maximumAge;
    mo.network = o.network;
    auto created = MessageNetwork::create(system, mo);
    if (!created)
        return Status::failure(created.message());
    messaging.emplace(created.take());
    MessageNetwork& net = *messaging;

    // Nodes.
    std::uint64_t seed = o.seed;
    for (const auto& n : system.nodes) {
        NodeRuntime rt;
        rt.node = &n;
        rt.id = n.identity.id;
        rt.clock.model = n.control.clock;
        if (o.idealClocks)
            rt.clock.model = distributed::ClockModel{};
        rt.mode = n.control.mode;
        for (const auto& a : n.control.actuators) {
            const auto* i = n.interface(a.interface);
            if (!i || i->domain != Domain::Acoustic || a.quantity != "volume-velocity") {
                rec.notExecuted.push_back("actuator " + rt.id + "/" + a.id + ": not an acoustic volume-velocity actuator; not driven by this engine");
                continue;
            }
            Actuator act;
            act.input = rt.id + "/" + a.id;
            act.responseTime = a.responseTime;
            const auto init = o.initialCommands.find(act.input);
            act.command = init == o.initialCommands.end() ? Complex(0.0) : init->second;
            act.maximum = a.maximum ? std::abs(*a.maximum) : std::abs(act.command);
            if (a.minimum)
                act.maximum = std::max(act.maximum, std::abs(*a.minimum));
            act.applied = act.command;
            rt.actuators.push_back(act);
        }
        for (const auto& s : n.control.sensors) {
            const auto* i = n.interface(s.interface);
            if (!i || i->domain != Domain::Acoustic || s.quantity != "pressure")
                continue;
            if (s.characteristics && s.characteristics->sampleRateHz > 0.0) {
                const double ratio = 1.0 / (s.characteristics->sampleRateHz * o.epoch);
                // Faster than the epoch it reads once per epoch (stated in the assumptions); slower and off
                // the grid, its reading instants move to the epochs.
                if (ratio > 1.0 + 1e-9 && std::abs(ratio - std::round(ratio)) > 1e-9 * ratio)
                    rec.warnings.push_back("sensor " + rt.id + "/" + s.id + ": its sample period (" + fmt(1.0 / s.characteristics->sampleRateHz)
                                           + " s) is not a whole number of epochs: it reads at the first epoch after each sample instant");
            }
            auto ps = PhasorSensor::create(s, o.epoch, ++seed * 104729);
            if (!ps)
                return Status::failure(ps.message());
            rt.sensor = ps.take();
            rt.sensorOutput = rt.id + "/" + s.id;
            const double sigma = std::max(rt.sensor->standardUncertainty(), 1e-12);
            const double var = sigma * sigma;
            auto est = PhasorEstimator::create(var, o.walkVariance > 0.0 ? o.walkVariance : 1e-2 * var, Complex(0.0), 1.0);
            if (!est)
                return Status::failure(est.message());
            rt.estimator = est.take();
            break;
        }
        if (const auto& p = n.control.policy) {
            if (p->controlLaw.empty()) {
                rec.notExecuted.push_back("policy " + rt.id + "/" + p->id + " (" + p->kind + "): declared without an executable law");
            } else {
                rt.law = p->controlLaw;
                rt.period = 1.0 / p->updateRateHz;
                const double ratio = rt.period / o.epoch;
                if (std::abs(ratio - std::round(ratio)) > 1e-9 * std::max(ratio, 1.0) || ratio < 1.0 - 1e-9)
                    rec.warnings.push_back("policy " + rt.id + "/" + p->id + ": its update period (" + fmt(rt.period)
                                           + " s) is not a whole number of epochs: it runs every " + fmt(std::max(std::ceil(ratio - 1e-12), 1.0))
                                           + " epoch(s), at " + fmt(1.0 / (std::max(std::ceil(ratio - 1e-12), 1.0) * o.epoch)) + " Hz");
            }
        }
        index[rt.id] = nodes.size();
        nodes.push_back(std::move(rt));
    }
    target = nodeOf(coordination.target);
    central = nodeOf(coordination.central);
    for (const auto& g : coordination.groups)
        for (size_t k = 0; k < g.size(); ++k) {
            nodeOf(g[k])->leader = g.front();
            if (drives(*nodeOf(g[k])))
                nodeOf(g.front())->members.push_back(g[k]);
        }

    // Which output is the target's sensor, and the optimum there (true network, ideal phases).
    if (target && target->sensor)
        for (size_t r = 0; r < operatorAt.outputs.size(); ++r)
            if (operatorAt.outputs[r].id == target->sensorOutput)
                targetRow = static_cast<int>(r);
    if (targetRow < 0)
        rec.warnings.push_back("no target node with a pressure sensor: the objective is not measured");
    physical = system;
    moved.assign(o.moves.size(), false);
    environmentApplied.assign(o.environmentChanges.size(), false);
    modeApplied.assign(o.modeChanges.size(), false);

    // Settling of a phase step: the command's way, the actuator, the target's sensor and the report's way.
    settle = o.settleEpochs;
    if (settle <= 0) {
        double wait = 0.0;
        for (const auto& ch : system.channels)
            wait = std::max(wait, net.latencyOf(ch.identity.id, 64));
        double tau = 0.0;
        for (const auto& n : nodes)
            for (const auto& a : n.actuators)
                tau = std::max(tau, a.responseTime);
        double sensorLatency = 0.0, reportPeriod = 0.0;
        if (target && target->sensor && target->sensor->declaration().characteristics)
            sensorLatency = target->sensor->declaration().characteristics->latency;
        if (target)
            reportPeriod = target->period;
        // Two epochs of pipeline: a command received in an epoch acts in the next, and the report of that
        // epoch's field arrives in the one after.
        settle = 2 + static_cast<int>(std::ceil((2.0 * wait + 5.0 * tau + sensorLatency + reportPeriod) / o.epoch));
    }

    // Laws that step phases: who they command.
    for (auto& n : nodes) {
        if (n.law != "phase-stepping" && n.law != "model-phase")
            continue;
        Stepper& st = n.stepper;
        if (architecture == "hierarchical" && &n == central) {
            for (const auto& g : coordination.groups)
                st.units.push_back(g.front());
        } else if (architecture == "hierarchical") {
            st.units = n.members;
        } else {
            for (const auto& m : nodes)
                if (&m != target && drives(m))
                    st.units.push_back(m.id);
        }
        // The initial commands are configuration every controller shares; a group's common phase starts at 0.
        const bool supervisor = architecture == "hierarchical" && &n == central;
        for (const auto& u : st.units) {
            const NodeRuntime* un = nodeOf(u);
            st.phase[u] = !supervisor && un && !un->actuators.empty() ? std::arg(un->actuators.front().command + Complex(1e-300, 0)) : 0.0;
        }
        st.active = architecture != "hierarchical" || &n == central;
    }

    // Warn early about information that cannot arrive.
    for (auto& n : nodes) {
        if (n.law == "phase-stepping" && target && net.channelFor(target->id, n.id, MessageKind::Measurement).empty())
            rec.warnings.push_back(n.id + " runs phase stepping but no channel brings it the target's measurements: it cannot step");
        if (n.law == "phase-conjugation" && !n.sensor)
            rec.warnings.push_back(n.id + " runs phase conjugation without a pressure sensor: it cannot measure the pilot");
    }
    if (!o.idealClocks)
        rec.assumptions.push_back("every node keeps its own clock (offset, drift, jitter as declared); no global time is assumed");
    else
        rec.assumptions.push_back("ideal global time, as configured: every clock offset is zero");
    rec.assumptions.push_back("each epoch is the steady state of the network operator for the actuators' outputs (quasi-static)");
    rec.assumptions.push_back("controllers know only their readings, their estimates and the messages they received; model-phase uses "
                              "the network operator of the system as described (model knowledge, not measurement)");
    rec.assumptions.push_back("driven nodes control the phase of their actuator at its largest amplitude (phase-only)");

    rec.nodes.resize(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i)
        rec.nodes[i].node = nodes[i].id;
    jitterRandom = optimization::Random(o.seed * 31 + 7);
    epochs = static_cast<long>(std::floor(o.duration / o.epoch + 1e-9));
    if (o.duration - static_cast<double>(epochs) * o.epoch > 1e-9 * o.duration)
        rec.warnings.push_back("the duration (" + fmt(o.duration) + " s) is not a whole number of epochs: the last "
                               + fmt(o.duration - static_cast<double>(epochs) * o.epoch) + " s are not simulated");
    faultOn.assign(o.faults.size(), false);
    for (const auto& fl : o.faults)
        if (Status s = checkFault(fl); !s)
            return s;
    for (const auto& c : o.environmentChanges) {
        if (Status s = checkEnvironment(c); !s)
            return s;
        if (Status s = checkMedium(c); !s)
            return s;
    }
    for (const auto& m : o.modeChanges)
        if (!nodeOf(m.node))
            return Status::failure("a mode change names no node of the system ('" + m.node + "')");
    if (!o.environmentChanges.empty())
        rec.assumptions.push_back("changes of the medium act on the true physics only: the nodes are not told, model-phase keeps the system "
                                  "as described, and wave-mediated channels keep the transfer of the medium the run started in");
    for (auto& n : nodes)
        for (const auto& m : nodes)
            n.lastHeard[m.id] = 0.0;
    return Status::success();
}

Status CoordinationEngine::Impl::advance()
{
    MessageNetwork& net = *messaging;
    {
        const double t = e * o.epoch;
        // 0. Faults that begin or end now.
        for (size_t k = 0; k < o.faults.size(); ++k) {
            const auto& fl = o.faults[k];
            const bool now = t >= fl.time - 1e-12 && t < fl.until - 1e-12;
            if (now == faultOn[k])
                continue;
            faultOn[k] = now;
            const std::string what = fl.kind + " of " + (fl.channel.empty() ? fl.node : fl.channel);
            rec.faultLog.push_back(fmt(t, 6) + " s: " + what + (now ? " begins" : " ends"));
            const bool channelFault = fl.kind == "communication-loss" || fl.kind == "delayed-information" || fl.kind == "stale-measurements";
            if (channelFault) {
                if (now)
                    net.degrade(fl.channel, fl.kind == "communication-loss", fl.value);
                else
                    net.clearFault(fl.channel);
            }
            if (fl.kind == "node-shutdown") {
                if (NodeRuntime* n = nodeOf(fl.node)) {
                    if (now) {
                        n->modeBeforeShutdown = n->mode;
                        n->mode = OperatingMode::Failed;
                    } else {
                        n->mode = n->modeBeforeShutdown;
                        decide(t, *n, "restarts after its shutdown (recovery)");
                    }
                }
            }
        }
        // 0b. Operating modes an operator sets now (stage 6).
        for (size_t k = 0; k < o.modeChanges.size(); ++k) {
            const auto& mc = o.modeChanges[k];
            if (modeApplied[k] || mc.time > t + 1e-12)
                continue;
            modeApplied[k] = true;
            if (NodeRuntime* n = nodeOf(mc.node)) {
                n->mode = mc.mode;
                decide(t, *n, "operating mode set to " + std::string(distributed::nameOf(mc.mode)) + " by the operator"
                                  + (mc.reason.empty() ? std::string() : " (" + mc.reason + ")"));
            }
        }
        // 1. Actuators: their outputs this epoch.
        std::map<std::string, Complex> drive;
        bool piloting = false;
        for (auto& n : nodes) {
            const bool silent = n.mode == OperatingMode::Off || n.mode == OperatingMode::Fallback || n.mode == OperatingMode::Failed;
            const bool pilotSlot = inPilot(n, t);
            if (n.law == "pilot" && pilotSlot && !silent && !n.actuators.empty())
                piloting = true;
            const auto* reduced = faulted("reduced-authority", n.id);
            const bool broken = faulted("actuator-failure", n.id) != nullptr;
            for (auto& a : n.actuators) {
                Complex wanted = a.command;
                if (silent || broken)
                    wanted = 0.0;
                else if (n.law == "pilot")
                    wanted = pilotSlot ? Complex(a.maximum, 0.0) : Complex(0.0);
                else if (n.law == "phase-conjugation" && pilotSlot)
                    wanted = 0.0;  // listening
                if (reduced && std::abs(wanted) > a.maximum * reduced->value)
                    wanted *= a.maximum * reduced->value / std::abs(wanted);
                const double alpha = a.responseTime > 0.0 ? 1.0 - std::exp(-o.epoch / a.responseTime) : 1.0;
                a.applied += (wanted - a.applied) * alpha;
                drive[a.input] = a.applied * std::exp(kJ * w * n.clock.offset(t));  // emitted against its clock
            }
        }
        // 2. The field (of the physical system, moved where the environment changed).
        for (size_t k = 0; k < o.moves.size(); ++k)
            if (!moved[k] && o.moves[k].time <= t + 1e-12) {
                for (auto& pn : physical.nodes)
                    if (pn.identity.id == o.moves[k].node)
                        pn.position = o.moves[k].position;
                moved[k] = true;
                rec.decisions.push_back(fmt(t, 6) + " s, environment: " + o.moves[k].node + " moved (the nodes are not told)");
            }
        for (size_t k = 0; k < o.environmentChanges.size(); ++k)
            if (!environmentApplied[k] && o.environmentChanges[k].time <= t + 1e-12) {
                std::string what;
                for (const auto& [name, value] : o.environmentChanges[k].properties) {
                    physical.environment.properties[name] = value;
                    what += (what.empty() ? "" : ", ") + name + " " + fmt(value.value) + " " + value.unit;
                }
                environmentApplied[k] = true;
                rec.decisions.push_back(fmt(t, 6) + " s, environment: the medium changes (" + what + "; the nodes are not told)");
            }
        System current = physical;
        NetworkOptions currentOptions = o.network;
        for (size_t k = 0; k < o.faults.size(); ++k) {
            if (!faultOn[k])
                continue;
            if (o.faults[k].kind == "coupling-degradation")
                current.couplings.erase(std::remove_if(current.couplings.begin(), current.couplings.end(),
                                                       [&](const distributed::PhysicalCoupling& c) { return c.identity.id == o.faults[k].node; }),
                                        current.couplings.end());
            if (o.faults[k].kind == "material-failure")
                currentOptions.shunts[o.faults[k].node] = FpcmShunt{};
        }
        auto field = solveNetwork(current, o.frequencyHz, drive, currentOptions);
        if (!field)
            return Status::failure(field.message());
        last = field.take();
        const NetworkSolution& f = *last;
        rec.controlEnergy += f.energy.injected * o.epoch;
        rec.radiatedEnergy += f.energy.radiated * o.epoch;
        rec.ductLossEnergy += f.energy.ductLoss * o.epoch;
        if (f.energy.injected > 0.0)
            rec.largestEnergyResidual = std::max(rec.largestEnergyResidual, std::abs(f.energy.residual) / f.energy.injected);
        rec.largestSolveResidual = std::max(rec.largestSolveResidual, f.solveResidual);
        rec.smallestReciprocalCondition = std::min(rec.smallestReciprocalCondition, f.reciprocalCondition);
        ++rec.epochsSimulated;
        // What the network says about an epoch is said about the run: each warning once, with its first time.
        for (const auto& warning : f.warnings)
            if (networkWarnings.insert(warning).second)
                rec.warnings.push_back("network at t = " + fmt(static_cast<double>(e) * o.epoch) + " s: " + warning);
        for (const auto& port : f.ports)
            if (port.absorbed != 0.0)
                rec.absorbedEnergy[port.id] += port.absorbed * o.epoch;
        std::map<std::string, Complex> sensed;
        for (size_t r = 0; r < f.outputs.size(); ++r)
            sensed[f.outputs[r].id] = f.y(static_cast<int>(r));
        interference.clear();
        for (const auto& n : nodes)
            if (n.sensor)
                interference[n.id] = std::abs(sensed[n.sensorOutput]) / std::sqrt(2.0);
        rec.time.push_back(t);
        rec.targetTrue.push_back(targetRow >= 0 ? std::abs(f.y(targetRow)) : kNaN);
        rec.optimum.push_back(optimumOf(f));
        rec.pilot.push_back(piloting);

        // 3. Sensors and estimators.
        for (size_t i = 0; i < nodes.size(); ++i) {
            NodeRuntime& n = nodes[i];
            NodeTrace& tr = rec.nodes[i];
            n.fresh = false;
            const Complex truth = n.sensor ? sensed[n.sensorOutput] : Complex(kNaN, 0.0);
            const double offset = n.clock.offset(t);
            if (n.sensor && !faulted("sensor-failure", n.id) && n.mode != OperatingMode::Failed) {
                if (auto r = n.sensor->sample(t, truth, offset + jitterOf(n), o.frequencyHz, o.epoch))
                    n.waiting.push_back(*r);
            }
            std::optional<Complex> measurement;
            while (!n.waiting.empty() && n.waiting.front().availableAt <= t + 1e-12) {
                const PhasorReading r = n.waiting.front();
                n.waiting.pop_front();
                if (r.valid) {
                    n.latest = r;
                    n.fresh = true;
                    measurement = r.value;
                    if (n.law == "phase-conjugation" && inPilot(n, r.sampledAt))
                        n.pilotReading = r.value;
                }
            }
            if (n.estimator) {
                if (Status s = n.estimator->update(measurement); !s.ok())
                    return Status::failure(s.message());
            }
            const Complex local = truth * std::exp(-kJ * w * offset);
            tr.truePressure.push_back(truth);
            tr.measured.push_back(measurement ? *measurement : Complex(kNaN, kNaN));
            tr.estimated.push_back(n.estimator ? n.estimator->estimate() : Complex(kNaN, kNaN));
            tr.clockOffset.push_back(n.clock.offset(t));
            tr.mode.push_back(static_cast<int>(n.mode));
            if (n.sensor && measurement) {
                measurementSum += std::norm(*measurement - local);
                ++measurementCount;
            }
            if (n.sensor && n.latest) {
                estimationSum += std::norm(n.estimator->estimate() - local);
                ++estimationCount;
            }
        }

        // 4. Messages.
        net.retransmit(t);
        for (auto& n : nodes) {
            const auto received = net.receive(n.id, t, n.clock.local(t));
            if (n.mode == OperatingMode::Failed)
                continue;  // a node that is down hears nothing
            for (const ReceivedMessage& r : received) {
                const Message& m = r.message;
                ++rec.messageFlow[m.from + " -> " + m.to + ": " + std::string(distributed::nameOf(m.kind))];
                if (r.stale)
                    continue;  // too old for any law
                if (m.kind == MessageKind::Measurement && m.topic == "pressure-square" && !m.payload.empty()) {
                    n.report = m.payload[0];
                    n.reportLocal = n.clock.local(t);
                    lastTargetReport = m.payload[0];
                } else if (m.kind == MessageKind::ConfigurationUpdate && m.topic == "phase" && !m.payload.empty()) {
                    for (auto& a : n.actuators)
                        a.command = std::polar(a.maximum, m.payload[0]);
                } else if (m.kind == MessageKind::ConfigurationUpdate && m.topic == "group-phase" && !m.payload.empty()) {
                    // A regional controller rotates its group.
                    // It knows its members' phases from its own commands, not from the members.
                    const double delta = m.payload[0] - n.groupPhase;
                    n.groupPhase = m.payload[0];
                    for (const auto& member : n.members) {
                        n.stepper.phase[member] = wrapPhase(n.stepper.phase[member] + delta);
                        command(n, member, n.stepper.phase[member], t, "phase");
                    }
                } else if (m.kind == MessageKind::ConfigurationUpdate && m.topic == "fallback") {
                    n.mode = OperatingMode::Fallback;
                    decide(t, n, "switched to fallback (silent) by " + m.from);
                } else if (m.kind == MessageKind::ObjectiveUpdate && m.topic == "turn") {
                    n.hasTurn = true;
                    n.stepper.active = true;
                    n.stepper.done = false;
                    n.stepper.unit = 0;
                    n.stepper.step = 0;
                    n.stepper.pass = 0;
                    n.stepper.waitUntil = 0.0;
                } else if (m.kind == MessageKind::ObjectiveUpdate && m.topic == "pilot-at" && !m.payload.empty()) {
                    // The slot's start, by the sender's clock, read on this node's clock.
                    const double start = m.payload[0] - n.clock.offset(t);
                    n.extraSlots.push_back({start, start + o.pilotEpochs * o.epoch});
                } else if (m.kind == MessageKind::HealthStatus && m.topic == "done") {
                    NodeRuntime* self = &n;
                    Stepper& st = self->stepper;
                    if (st.active && st.unit < st.units.size() && st.units[st.unit] == m.from)
                        st.waitUntil = -2.0;  // the turn is over: move on
                } else if (m.kind == MessageKind::HealthStatus && m.topic == "sensor" && !m.payload.empty()) {
                    n.lastHeard[m.from] = n.clock.local(t);
                    if (n.isolated.erase(m.from)) {
                        decide(t, n, m.from + " is heard again: reintegrated (recovery)");
                        if (n.law == "phase-stepping" && architecture == "centralized") {
                            n.stepper.units.push_back(m.from);
                            n.stepper.active = true;
                            n.stepper.done = false;
                            n.stepper.unit = n.stepper.step = n.stepper.pass = 0;
                            n.stepper.waitUntil = 0.0;
                        }
                    }
                    if (m.payload[0] < 0.5)
                        n.failedSensors.insert(m.from);
                    else
                        n.failedSensors.erase(m.from);
                } else if (m.kind == MessageKind::Synchronization && m.topic == "time" && !m.payload.empty()) {
                    // The arrival is time-stamped by the receiver's clock when it arrives (not when it is processed).
                    const double measured = n.clock.local(r.arrivedAt) + jitterOf(n) - (m.payload[0] + net.latencyOf(m.channel, m.bits));
                    if (o.synchronization == "reference")
                        n.syncAccumulator += (faulted("controller-instability", n.id) ? faulted("controller-instability", n.id)->value
                                                                                       : o.synchronizationGain) * measured;
                    else if (o.synchronization == "consensus")
                        n.syncAccumulator += o.consensusStep * measured;
                }
            }
        }
        // The synchronization corrections of this epoch, all from the clocks as they were (a Jacobi step).
        for (auto& n : nodes) {
            n.clock.correction += n.syncAccumulator;
            n.syncAccumulator = 0.0;
        }

        // 5. Laws.
        for (auto& n : nodes) {
            if (n.mode == OperatingMode::Failed)
                continue;  // down: no law, no report
            const double local = n.clock.local(t);
            // Health supervision by the central node: silence beyond `silenceFactor` periods is a failure
            // (of the node or of its link: from here the two cannot be told apart).
            if (&n == central && (n.law == "phase-stepping" || n.law == "supervise")) {
                for (const auto& other : nodes) {
                    if (&other == &n || !other.node->control.policy || other.period <= 0.0 || n.isolated.count(other.id))
                        continue;
                    const auto& sends = other.node->control.policy->sends;
                    if (std::find(sends.begin(), sends.end(), MessageKind::HealthStatus) == sends.end())
                        continue;
                    const double silence = o.silenceFactor * std::max(other.period, o.epoch);
                    if (local - n.lastHeard[other.id] <= silence || t <= silence)
                        continue;
                    n.isolated.insert(other.id);
                    const double start = faultStart(other.id, t);
                    rec.detections.push_back({t, other.id, "no health report for " + fmt(local - n.lastHeard[other.id]) + " s: node or link failure",
                                              std::isnan(start) ? kNaN : t - start});
                    decide(t, n, other.id + " silent: isolated");
                    if (n.law == "phase-stepping") {
                        Stepper& st = n.stepper;
                        st.units.erase(std::remove(st.units.begin(), st.units.end(), other.id), st.units.end());
                        st.active = true;
                        st.done = false;
                        st.unit = st.step = st.pass = 0;
                        st.waitUntil = 0.0;
                        decide(t, n, "reconfigures: steps the " + std::to_string(st.units.size()) + " remaining nodes again");
                    } else {
                        command(n, other.id, 0.0, t, "fallback");
                    }
                }
                for (const auto& failed : n.failedSensors)
                    if (!n.isolated.count("sensor:" + failed)) {
                        n.isolated.insert("sensor:" + failed);
                        const double start = faultStart(failed, t);
                        rec.detections.push_back({t, failed, "reports a failed sensor", std::isnan(start) ? kNaN : t - start});
                    }
            }
            // Reports and health, by the policy's `sends`, at the policy's rate.
            if (n.node->control.policy && n.period > 0.0) {
                const auto& sends = n.node->control.policy->sends;
                const bool reports = std::find(sends.begin(), sends.end(), MessageKind::Measurement) != sends.end();
                const bool health = std::find(sends.begin(), sends.end(), MessageKind::HealthStatus) != sends.end();
                const bool piloting = n.law == "pilot" && inPilot(n, t);  // its own pilot is not the objective
                if (reports && !piloting && t >= n.nextReport - 1e-12 && n.latest && n.fresh) {
                    for (const auto& other : nodes)
                        if (&other != &n)
                            sendMessage(n, other.id, MessageKind::Measurement, "pressure-square", {std::norm(n.latest->value)}, t, false);
                    n.nextReport = t + n.period;
                }
                if (health && t >= n.nextHealth - 1e-12) {
                    const bool ok = n.sensor && n.latest && (t - n.latest->availableAt) < 3.0 * std::max(n.period, o.epoch);
                    for (const auto& other : nodes)
                        if (&other != &n)
                            sendMessage(n, other.id, MessageKind::HealthStatus, "sensor", {ok ? 1.0 : 0.0}, t, false);
                    n.nextHealth = t + n.period;
                }
            }
            if (n.law.empty())
                continue;
            // Phase conjugation acts on the pilot slots, every epoch; the other laws at their policy's rate.
            if (n.law != "phase-conjugation") {
                if (t < n.nextRun - 1e-12)
                    continue;
                n.nextRun = t + n.period;
            }
            if (n.mode == OperatingMode::Off || n.mode == OperatingMode::Failed)
                continue;
            if (n.law == "phase-conjugation") {
                const bool slot = inPilot(n, t);
                const bool slotReadingPending = std::any_of(n.waiting.begin(), n.waiting.end(), [&](const PhasorReading& r) { return inPilot(n, r.sampledAt); });
                if (slot) {
                    n.listening = true;
                } else if (n.listening && n.pilotReading && !slotReadingPending) {
                    const Complex m = *n.pilotReading;
                    if (std::abs(m) > 0.0) {
                        for (auto& a : n.actuators)
                            a.command = a.maximum * std::conj(m) / std::abs(m);
                        decide(t, n, "phase set to " + fmt(-std::arg(m)) + " rad from the pilot (conjugation)");
                    }
                    n.pilotReading.reset();
                    n.listening = false;
                } else if (n.listening && !n.pilotReading && !slotReadingPending) {
                    decide(t, n, "no valid pilot reading: holds its last command (failure behaviour)");
                    n.listening = false;
                }
            } else if (n.law == "model-phase") {
                Stepper& st = n.stepper;
                if (!st.done && targetRow >= 0) {
                    for (const auto& u : st.units) {
                        double phase = 0.0;
                        for (size_t k = 0; k < operatorAt.inputs.size(); ++k)
                            if (operatorAt.inputs[k].node == u)
                                phase = -std::arg(operatorAt.H(targetRow, static_cast<int>(k)));
                        command(n, u, phase, t, "phase");
                        decide(t, n, "commands " + u + " to " + fmt(phase) + " rad from the model (open loop)");
                    }
                    st.done = true;
                }
            } else if (n.law == "phase-stepping") {
                Stepper& st = n.stepper;
                if (!st.active || st.done || st.units.empty())
                    continue;
                const bool supervisor = architecture == "hierarchical" && &n == central;
                const std::string topic = supervisor ? "group-phase" : "phase";
                const std::string& unit = st.units[st.unit];
                if (supervisor && st.pass == 0) {
                    // First the turns: each group steps its own members.
                    if (st.step == 0) {
                        if (!sendMessage(n, unit, MessageKind::ObjectiveUpdate, "turn", {}, t, true))
                            rec.warnings.push_back(n.id + " cannot give " + unit + " its turn: no channel carries objective updates");
                        decide(t, n, "gives " + unit + " its turn");
                        st.step = 1;
                        st.waitUntil = std::numeric_limits<double>::infinity();
                    } else if (st.waitUntil == -2.0) {
                        st.step = 0;
                        st.waitUntil = 0.0;
                        if (++st.unit >= st.units.size()) {
                            st.unit = 0;
                            st.pass = 1;
                            if (st.units.size() < 2) {
                                st.done = true;
                                decide(t, n, "one group: nothing to align");
                            }
                        }
                    }
                    continue;
                }
                if (st.step < 4 && st.waitUntil == 0.0) {
                    command(n, unit, st.phase[unit] + st.step * kPi / 2.0, t, topic);
                    // A group's rotation passes through its regional controller: one more epoch.
                    st.waitUntil = local + (settle + (supervisor ? 1 : 0)) * o.epoch;
                    continue;
                }
                if (st.step < 4 && local >= st.waitUntil && n.report && n.reportLocal >= st.waitUntil) {
                    st.values[st.step] = *n.report;
                    ++st.step;
                    st.waitUntil = 0.0;
                    if (st.step < 4)
                        continue;
                    const Complex c((st.values[0] - st.values[2]) / 4.0, -(st.values[1] - st.values[3]) / 4.0);
                    const double delta = std::abs(c) > 0.0 ? -std::arg(c) : 0.0;
                    st.phase[unit] = wrapPhase(st.phase[unit] + delta);
                    command(n, unit, st.phase[unit], t, topic);
                    decide(t, n, (supervisor ? "group of " : "") + unit + " set to " + fmt(st.phase[unit]) + " rad (phase stepping)");
                    st.step = 0;
                    if (++st.unit >= st.units.size()) {
                        st.unit = 0;
                        ++st.pass;
                        const int passes = architecture == "hierarchical" && !supervisor ? 1 : o.passes;
                        if (st.pass >= passes + (supervisor ? 1 : 0)) {
                            st.done = true;
                            if (architecture == "hierarchical" && !supervisor && central) {
                                sendMessage(n, central->id, MessageKind::HealthStatus, "done", {}, t, true);
                                n.hasTurn = false;
                                n.stepper.active = false;
                            }
                        }
                    }
                }
            } else if (n.law == "supervise") {
                if (n.report && n.reportLocal > local - 1.5 * n.period) {
                    const double v = *n.report;
                    n.best = std::max(n.best, v);
                    n.below = v < o.degradation * n.best ? n.below + 1 : 0;
                    if (n.below >= o.patience) {
                        n.below = 0;
                        const double start = local + 2.0 * o.epoch + 2.0 * net.latencyOf(net.channelFor(n.id, target ? target->id : "", MessageKind::ObjectiveUpdate), 64);
                        int told = 0;
                        for (auto& other : nodes)
                            if (&other != &n && (other.law == "pilot" || other.law == "phase-conjugation"))
                                told += sendMessage(n, other.id, MessageKind::ObjectiveUpdate, "pilot-at", {start}, t, true) ? 1 : 0;
                        decide(t, n, "objective fell below " + fmt(o.degradation) + " of its best: orders a pilot (" + std::to_string(told) + " nodes told)");
                        for (const auto& failed : n.failedSensors) {
                            command(n, failed, 0.0, t, "fallback");
                            decide(t, n, "switches " + failed + " to fallback: it reports a failed sensor");
                        }
                        n.best = 0.0;  // the new configuration sets the new best
                    }
                    n.report.reset();
                }
            }
        }

        // 6. Synchronization.
        if (o.synchronization != "none" && o.synchronizationPeriod > 0.0) {
            for (auto& n : nodes) {
                if (t < n.nextSync - 1e-12)
                    continue;
                n.nextSync = t + o.synchronizationPeriod;
                if (o.synchronization == "reference" && n.id != o.referenceClock)
                    continue;
                const double stamp = n.clock.local(t) + jitterOf(n);
                for (const auto& other : nodes)
                    if (&other != &n)
                        sendMessage(n, other.id, MessageKind::Synchronization, "time", {stamp}, t, false);
            }
        }

        // 7. Commands and the reported objective.
        for (size_t i = 0; i < nodes.size(); ++i) {
            rec.nodes[i].command.push_back(nodes[i].actuators.empty() ? Complex(kNaN, kNaN) : nodes[i].actuators.front().command);
            rec.nodes[i].applied.push_back(nodes[i].actuators.empty() ? Complex(kNaN, kNaN) : nodes[i].actuators.front().applied);
        }
        rec.targetReported.push_back(lastTargetReport ? std::sqrt(*lastTargetReport) : kNaN);
    }
    ++e;
    return Status::success();
}

void CoordinationEngine::Impl::summarize(CoordinationRecord& out) const
{
    out.channels = messaging->statistics();
    out.communicationEnergy = 0.0;
    for (const auto& [id, s] : out.channels)
        out.communicationEnergy += s.energy;
    out.estimationError = estimationCount > 0 ? std::sqrt(estimationSum / estimationCount) : 0.0;
    out.measurementError = measurementCount > 0 ? std::sqrt(measurementSum / measurementCount) : 0.0;
    out.targetOptimum = out.optimum.empty() ? 0.0 : out.optimum.back();
    if (out.targetOptimum > 0.0 && !out.targetTrue.empty()) {
        std::vector<double> eff;  // the epochs without a pilot
        for (size_t i = 0; i < out.targetTrue.size(); ++i)
            if (!out.pilot[i])
                eff.push_back(out.optimum[i] > 0.0 ? std::pow(out.targetTrue[i] / out.optimum[i], 2) : 0.0);
        if (!eff.empty()) {
            const size_t tail = std::max<size_t>(1, eff.size() / 10);
            double sum = 0.0, all = 0.0;
            for (size_t i = 0; i < eff.size(); ++i) {
                all += eff[i];
                if (i >= eff.size() - tail)
                    sum += eff[i];
            }
            out.finalEfficiency = sum / static_cast<double>(tail);
            out.meanEfficiency = all / static_cast<double>(eff.size());
        }
    }
}

CoordinationEngine::CoordinationEngine(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
CoordinationEngine::CoordinationEngine(CoordinationEngine&&) noexcept = default;
CoordinationEngine& CoordinationEngine::operator=(CoordinationEngine&&) noexcept = default;
CoordinationEngine::~CoordinationEngine() = default;

Result<CoordinationEngine> CoordinationEngine::create(const System& system, const CoordinationOptions& options)
{
    auto impl = std::make_unique<Impl>();
    impl->system = system;
    impl->o = options;
    if (Status s = impl->setup(); !s)
        return Result<CoordinationEngine>::failure(s.message());
    return CoordinationEngine(std::move(impl));
}

Status CoordinationEngine::step()
{
    if (finished())
        return Status::failure("the run has reached its planned duration (" + fmt(impl_->o.duration) + " s)");
    return impl_->advance();
}

long CoordinationEngine::epoch() const { return impl_->e; }
long CoordinationEngine::epochs() const { return impl_->epochs; }
double CoordinationEngine::time() const { return impl_->e * impl_->o.epoch; }
bool CoordinationEngine::finished() const { return impl_->e >= impl_->epochs; }

Status CoordinationEngine::extend(double duration)
{
    const long n = static_cast<long>(std::floor(duration / impl_->o.epoch + 1e-9));
    if (!(duration > 0.0) || n < impl_->e)
        return Status::failure("a run cannot be made shorter than what it has simulated (" + fmt(time()) + " s)");
    impl_->o.duration = duration;
    impl_->epochs = n;
    return Status::success();
}

namespace {

Status notBefore(double when, double now, const std::string& what)
{
    if (!std::isfinite(when) || when < now - 1e-12)
        return Status::failure(what + " at " + fmt(when, 6) + " s lies before the next epoch (" + fmt(now, 6) + " s): what was simulated is not rewritten");
    return Status::success();
}

}  // namespace

Status CoordinationEngine::schedule(const CoordinationOptions::Fault& fault)
{
    if (Status s = notBefore(fault.time, time(), "a fault"); !s)
        return s;
    if (Status s = checkFault(fault); !s)
        return s;
    const bool channelFault = fault.kind == "communication-loss" || fault.kind == "delayed-information" || fault.kind == "stale-measurements";
    if (channelFault && !impl_->system.channel(fault.channel))
        return Status::failure("the system has no channel '" + fault.channel + "'");
    if (fault.kind == "coupling-degradation" && !impl_->system.coupling(fault.node))
        return Status::failure("the system has no coupling '" + fault.node + "'");
    if (!channelFault && fault.kind != "coupling-degradation" && fault.kind != "material-failure" && !impl_->nodeOf(fault.node))
        return Status::failure("the system has no node '" + fault.node + "'");
    impl_->o.faults.push_back(fault);
    impl_->faultOn.push_back(false);
    return Status::success();
}

Status CoordinationEngine::schedule(const CoordinationOptions::Move& move)
{
    if (Status s = notBefore(move.time, time(), "a move"); !s)
        return s;
    if (!impl_->nodeOf(move.node))
        return Status::failure("the system has no node '" + move.node + "'");
    impl_->o.moves.push_back(move);
    impl_->moved.push_back(false);
    return Status::success();
}

Status CoordinationEngine::schedule(const CoordinationOptions::EnvironmentChange& change)
{
    if (Status s = notBefore(change.time, time(), "a change of the medium"); !s)
        return s;
    if (Status s = checkEnvironment(change); !s)
        return s;
    if (Status s = impl_->checkMedium(change); !s)
        return s;
    if (impl_->o.environmentChanges.empty())
        impl_->rec.assumptions.push_back("changes of the medium act on the true physics only: the nodes are not told, model-phase keeps the system "
                                         "as described, and wave-mediated channels keep the transfer of the medium the run started in");
    impl_->o.environmentChanges.push_back(change);
    impl_->environmentApplied.push_back(false);
    return Status::success();
}

Status CoordinationEngine::schedule(const CoordinationOptions::ModeChange& change)
{
    if (Status s = notBefore(change.time, time(), "a mode change"); !s)
        return s;
    if (!impl_->nodeOf(change.node))
        return Status::failure("the system has no node '" + change.node + "'");
    impl_->o.modeChanges.push_back(change);
    impl_->modeApplied.push_back(false);
    return Status::success();
}

const CoordinationOptions& CoordinationEngine::options() const { return impl_->o; }
const System& CoordinationEngine::system() const { return impl_->system; }
const System& CoordinationEngine::physicalSystem() const { return impl_->physical; }
const NetworkSolution* CoordinationEngine::lastField() const { return impl_->last ? &*impl_->last : nullptr; }

CoordinationRecord CoordinationEngine::record() const
{
    CoordinationRecord r = impl_->rec;
    impl_->summarize(r);
    return r;
}

Result<CoordinationRecord> runCoordination(const System& system, const CoordinationOptions& o)
{
    auto engine = CoordinationEngine::create(system, o);
    if (!engine)
        return Result<CoordinationRecord>::failure(engine.message());
    CoordinationEngine& run = engine.value();
    while (!run.finished())
        if (Status s = run.step(); !s)
            return Result<CoordinationRecord>::failure(s.message());
    return run.record();
}

json CoordinationRecord::toJson() const
{
    json nodesJson = json::array();
    for (const auto& n : nodes) {
        json t = json::array(), m = json::array(), es = json::array(), c = json::array(), off = json::array();
        for (size_t i = 0; i < n.truePressure.size(); ++i) {
            t.push_back(complexJson(n.truePressure[i]));
            m.push_back(std::isfinite(n.measured[i].real()) ? complexJson(n.measured[i]) : json(nullptr));
            es.push_back(std::isfinite(n.estimated[i].real()) ? complexJson(n.estimated[i]) : json(nullptr));
            c.push_back(std::isfinite(n.command[i].real()) ? complexJson(n.command[i]) : json(nullptr));
            off.push_back(n.clockOffset[i]);
        }
        nodesJson.push_back({{"node", n.node}, {"true", t}, {"measured", m}, {"estimated", es}, {"command", c}, {"clockOffset", off},
                             {"mode", n.mode}});
    }
    json ch = json::object();
    for (const auto& [id, s] : channels)
        ch[id] = {{"transport", s.transport}, {"sent", s.sent}, {"delivered", s.delivered}, {"lost", s.lost}, {"duplicates", s.duplicates},
                  {"expired", s.expired}, {"retransmissions", s.retransmissions}, {"energy", s.energy}, {"meanLatency", s.meanLatency},
                  {"messageErrorProbability", s.messageErrorProbability}, {"esOverN0", s.esOverN0}};
    json reported = json::array();
    for (double v : targetReported)
        reported.push_back(std::isfinite(v) ? json(v) : json(nullptr));
    return {{"format", "resonant.distributed-coordination-record"}, {"system", system}, {"architecture", architecture},
            {"frequency", frequency}, {"epoch", epoch}, {"time", time}, {"targetTrue", targetTrue}, {"targetReported", reported},
            {"targetOptimum", targetOptimum}, {"optimum", optimum}, {"pilot", pilot}, {"finalEfficiency", finalEfficiency}, {"meanEfficiency", meanEfficiency},
            {"nodes", nodesJson}, {"channels", ch}, {"messageFlow", messageFlow}, {"controlEnergy", controlEnergy},
            {"radiatedEnergy", radiatedEnergy}, {"absorbedEnergy", absorbedEnergy}, {"ductLossEnergy", ductLossEnergy},
            {"integrity", {{"longestDelay", longestDelay}, {"slowestDecay", slowestDecay}, {"slowestDecayPort", slowestDecayPort},
                           {"largestEnergyResidual", largestEnergyResidual}, {"largestSolveResidual", largestSolveResidual},
                           {"smallestReciprocalCondition", smallestReciprocalCondition}, {"epochsSimulated", epochsSimulated}}},
            {"communicationEnergy", communicationEnergy}, {"estimationError", estimationError}, {"measurementError", measurementError},
            {"decisions", decisions}, {"assumptions", assumptions}, {"warnings", warnings}, {"notExecuted", notExecuted}};
}

// --- stability ----------------------------------------------------------------------------------

StabilityResult delayedCorrectionStability(double gain, int delaySteps)
{
    StabilityResult r;
    const int d = std::max(delaySteps, 0);
    // Companion matrix of z^{d+1} - z^d + g.
    const int n = d + 1;
    Eigen::MatrixXd C = Eigen::MatrixXd::Zero(n, n);
    // p(z) = z^{n} + a_{n-1} z^{n-1} + ... + a_0 with a_{n-1} = -1, a_0 = g (n = d + 1); for d = 0: z - 1 + g.
    std::vector<double> a(static_cast<size_t>(n), 0.0);
    a[static_cast<size_t>(n - 1)] += -1.0;
    a[0] += gain;
    for (int i = 0; i < n; ++i)
        C(0, i) = -a[static_cast<size_t>(n - 1 - i)];
    for (int i = 1; i < n; ++i)
        C(i, i - 1) = 1.0;
    Eigen::EigenSolver<Eigen::MatrixXd> es(C);
    for (int i = 0; i < n; ++i) {
        r.roots.push_back(es.eigenvalues()(i));
        r.spectralRadius = std::max(r.spectralRadius, std::abs(es.eigenvalues()(i)));
    }
    r.established = true;
    r.stable = r.spectralRadius < 1.0 - 1e-12;
    r.scope = "the linear correction loop x[k+1] = x[k] - g x[k - " + std::to_string(d) + "] (its error dynamics); exact for that loop, "
              "nothing about saturation or a changing delay";
    return r;
}

StabilityResult consensusStability(const Eigen::MatrixXd& L, double step)
{
    StabilityResult r;
    if (L.rows() == 0 || L.rows() != L.cols())
        return r;
    Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> es(L);
    double second = 0.0;
    for (int i = 0; i < L.rows(); ++i) {
        const double lambda = es.eigenvalues()(i);
        const double z = 1.0 - step * lambda;
        r.roots.push_back(z);
        if (std::abs(lambda) > 1e-9)
            second = std::max(second, std::abs(z));
    }
    r.spectralRadius = second;  // of the disagreement modes
    r.established = true;
    r.stable = second < 1.0 - 1e-12;
    r.scope = "linear consensus x <- (I - eps L) x on a symmetric information graph, every message delivered each round; the "
              "agreement mode is neutral. Loss, delay and asymmetric links are not covered";
    return r;
}

Eigen::MatrixXd informationLaplacian(const System& system, MessageKind kind, std::vector<std::string>* order)
{
    std::vector<std::string> ids;
    for (const auto& n : system.nodes)
        ids.push_back(n.identity.id);
    const int N = static_cast<int>(ids.size());
    Eigen::MatrixXd A = Eigen::MatrixXd::Zero(N, N);
    const auto at = [&](const std::string& id) { return static_cast<int>(std::find(ids.begin(), ids.end(), id) - ids.begin()); };
    for (const auto& ch : system.channels) {
        if (std::find(ch.carries.begin(), ch.carries.end(), kind) == ch.carries.end())
            continue;
        for (const auto& to : ch.to) {
            const int i = at(ch.from), j = at(to);
            if (i < N && j < N && i != j)
                A(i, j) = A(j, i) = 1.0;
        }
    }
    Eigen::MatrixXd L = -A;
    for (int i = 0; i < N; ++i)
        L(i, i) = A.row(i).sum();
    if (order)
        *order = ids;
    return L;
}

StabilityResult iterationStability(const std::function<Eigen::VectorXd(const Eigen::VectorXd&)>& map, const Eigen::VectorXd& x, double step)
{
    StabilityResult r;
    const int n = static_cast<int>(x.size());
    if (n == 0)
        return r;
    Eigen::MatrixXd J(n, n);
    for (int j = 0; j < n; ++j) {
        const double h = step * std::max(1.0, std::abs(x(j)));
        Eigen::VectorXd a = x, b = x;
        a(j) += h;
        b(j) -= h;
        J.col(j) = (map(a) - map(b)) / (2.0 * h);
    }
    Eigen::EigenSolver<Eigen::MatrixXd> es(J);
    for (int i = 0; i < n; ++i) {
        r.roots.push_back(es.eigenvalues()(i));
        r.spectralRadius = std::max(r.spectralRadius, std::abs(es.eigenvalues()(i)));
    }
    r.established = true;
    r.stable = r.spectralRadius < 1.0 - 1e-9;
    r.scope = "local: small perturbations about this fixed point (the Jacobian by central differences); no global statement";
    return r;
}

}  // namespace resonant::coupling
