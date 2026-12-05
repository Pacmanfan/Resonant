#include "coupling/DistributedSession.h"

#include <chrono>
#include <cmath>
#include <limits>
#include <set>
#include <sstream>

namespace resonant::coupling {

using distributed::OperatingMode;
using nlohmann::json;

namespace {

std::string fmt(double v, int precision = 6)
{
    std::ostringstream o;
    o.precision(precision);
    o << v;
    return o.str();
}

Result<Complex> complexFrom(const json& v, const std::string& what)
{
    if (v.is_number())
        return Complex(v.get<double>(), 0.0);
    if (v.is_array() && v.size() == 2 && v[0].is_number() && v[1].is_number())
        return Complex(v[0].get<double>(), v[1].get<double>());
    if (v.is_object() && v.contains("magnitude")) {
        const double m = v.value("magnitude", 0.0), p = v.value("phase", 0.0);
        return std::polar(m, p);
    }
    return Result<Complex>::failure(what + ": a number, [re, im] or {\"magnitude\", \"phase\"}");
}

Result<OperatingMode> modeFrom(const std::string& name)
{
    for (OperatingMode m : {OperatingMode::Off, OperatingMode::Standby, OperatingMode::Autonomous, OperatingMode::Coordinated,
                            OperatingMode::Fallback, OperatingMode::Failed})
        if (distributed::nameOf(m) == name)
            return m;
    return Result<OperatingMode>::failure("'" + name + "' is not an operating mode (off, standby, autonomous, coordinated, fallback, failed)");
}

Status onlyKeys(const json& j, const std::set<std::string>& keys, const std::string& what)
{
    for (const auto& [k, v] : j.items())
        if (!keys.count(k))
            return Status::failure(what + ": unknown key '" + k + "'");
    return Status::success();
}

}  // namespace

std::string_view nameOf(OperationState s)
{
    switch (s) {
    case OperationState::Idle: return "idle";
    case OperationState::Initialized: return "initialized";
    case OperationState::Running: return "running";
    case OperationState::Paused: return "paused";
    case OperationState::Stopped: return "stopped";
    }
    return "idle";
}

// --- the session ---------------------------------------------------------------------------------

void NetworkOperation::note(const std::string& action, const std::string& detail)
{
    log_.push_back({simulatedTime(), wall_, action, detail});
}

Status NetworkOperation::live(const std::string& action) const
{
    if (!engine_ || state_ == OperationState::Idle)
        return Status::failure(action + ": no run is initialized");
    if (state_ == OperationState::Stopped)
        return Status::failure(action + ": the run is stopped (reset or initialize it again)");
    return Status::success();
}

Status NetworkOperation::initialize(const distributed::System& system, const CoordinationOptions& options)
{
    auto engine = CoordinationEngine::create(system, options);
    if (!engine)
        return Status::failure(engine.message());
    engine_.emplace(engine.take());
    system_ = system;
    options_ = options;
    wall_ = 0.0;
    log_.clear();
    state_ = OperationState::Initialized;
    note("initialize", "system " + system.identity.id + ", " + system.coordination.value_or(distributed::Coordination{}).architecture + ", "
                           + fmt(options.frequencyHz) + " Hz, epoch " + fmt(options.epoch) + " s, " + fmt(options.duration) + " s planned");
    return Status::success();
}

Status NetworkOperation::start()
{
    if (state_ != OperationState::Initialized)
        return Status::failure("start: the run is " + std::string(nameOf(state_)) + ", not initialized");
    state_ = OperationState::Running;
    note("start", "");
    return Status::success();
}

Status NetworkOperation::pause()
{
    if (state_ != OperationState::Running)
        return Status::failure("pause: the run is " + std::string(nameOf(state_)) + ", not running");
    state_ = OperationState::Paused;
    note("pause", "");
    return Status::success();
}

Status NetworkOperation::resume()
{
    if (state_ != OperationState::Paused)
        return Status::failure("resume: the run is " + std::string(nameOf(state_)) + ", not paused");
    state_ = OperationState::Running;
    note("resume", "");
    return Status::success();
}

Result<long> NetworkOperation::step(long count)
{
    if (Status s = live("step"); !s)
        return Result<long>::failure(s.message());
    if (count < 1)
        return Result<long>::failure("step: at least one epoch");
    if (state_ == OperationState::Initialized)
        state_ = OperationState::Paused;
    long done = 0;
    for (; done < count && !engine_->finished(); ++done) {
        const auto begin = std::chrono::steady_clock::now();
        Status s = engine_->step();
        wall_ += std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        if (!s) {
            state_ = OperationState::Stopped;
            note("stop", "the epoch at " + fmt(simulatedTime()) + " s failed: " + s.message());
            return Result<long>::failure(s.message());
        }
    }
    if (engine_->finished() && state_ != OperationState::Stopped) {
        state_ = OperationState::Stopped;
        note("stop", "the planned duration is reached");
    }
    return done;
}

Result<long> NetworkOperation::runUntil(double until)
{
    if (Status s = live("run"); !s)
        return Result<long>::failure(s.message());
    if (!std::isfinite(until))
        return Result<long>::failure("run: give the simulated time to run to");
    const double epoch = engine_->options().epoch;
    const long target = static_cast<long>(std::ceil(until / epoch - 1e-9));
    const long count = std::max<long>(0, std::min(target, engine_->epochs()) - engine_->epoch());
    if (count == 0)
        return 0L;
    return step(count);
}

Status NetworkOperation::stop()
{
    if (state_ == OperationState::Idle || state_ == OperationState::Stopped)
        return Status::failure("stop: the run is " + std::string(nameOf(state_)));
    state_ = OperationState::Stopped;
    note("stop", "by the operator");
    return Status::success();
}

Status NetworkOperation::reset()
{
    if (!system_)
        return Status::failure("reset: no run was initialized");
    auto engine = CoordinationEngine::create(*system_, options_);
    if (!engine)
        return Status::failure(engine.message());
    const std::vector<OperationEvent> before = log_;
    engine_.emplace(engine.take());
    wall_ = 0.0;
    state_ = OperationState::Initialized;
    log_ = before;
    note("reset", "back to 0 s with the initialized system and options; the changes made while it ran are dropped");
    return Status::success();
}

Status NetworkOperation::injectFault(const CoordinationOptions::Fault& fault)
{
    if (Status s = live("fault"); !s)
        return s;
    if (Status s = engine_->schedule(fault); !s)
        return s;
    note("fault", fault.kind + " of " + (fault.channel.empty() ? fault.node : fault.channel) + " from " + fmt(fault.time) + " s"
                      + (std::isfinite(fault.until) ? " to " + fmt(fault.until) + " s" : std::string()));
    return Status::success();
}

Status NetworkOperation::changeEnvironment(const CoordinationOptions::EnvironmentChange& change)
{
    if (Status s = live("environment"); !s)
        return s;
    if (Status s = engine_->schedule(change); !s)
        return s;
    std::string what;
    for (const auto& [name, value] : change.properties)
        what += (what.empty() ? "" : ", ") + name + " " + fmt(value.value) + " " + value.unit;
    note("environment", what + " from " + fmt(change.time) + " s");
    return Status::success();
}

Status NetworkOperation::moveNode(const CoordinationOptions::Move& move)
{
    if (Status s = live("move"); !s)
        return s;
    if (Status s = engine_->schedule(move); !s)
        return s;
    note("move", move.node + " to (" + fmt(move.position.x()) + ", " + fmt(move.position.y()) + ", " + fmt(move.position.z()) + ") m from "
                     + fmt(move.time) + " s");
    return Status::success();
}

Status NetworkOperation::setMode(const CoordinationOptions::ModeChange& change)
{
    if (Status s = live("mode"); !s)
        return s;
    if (Status s = engine_->schedule(change); !s)
        return s;
    note("mode", change.node + " " + std::string(distributed::nameOf(change.mode)) + " from " + fmt(change.time) + " s");
    return Status::success();
}

Status NetworkOperation::extend(double duration)
{
    if (Status s = live("extend"); !s)
        return s;
    if (Status s = engine_->extend(duration); !s)
        return s;
    note("extend", "planned duration " + fmt(duration) + " s");
    return Status::success();
}

double NetworkOperation::simulatedTime() const { return engine_ ? engine_->time() : 0.0; }
long NetworkOperation::epoch() const { return engine_ ? engine_->epoch() : 0; }
long NetworkOperation::epochs() const { return engine_ ? engine_->epochs() : 0; }

json NetworkOperation::status() const
{
    json j{{"state", nameOf(state_)}};
    j["clocks"] = "simulated time is the physical time of the network (epochs x the control epoch); wall-clock time is what computing them took; "
                  "the two are never mixed";
    if (!engine_)
        return j;
    const CoordinationRecord r = engine_->record();
    j["system"] = system_->identity.id;
    j["architecture"] = r.architecture;
    j["frequency"] = options_.frequencyHz;
    j["epoch"] = engine_->options().epoch;
    j["epochs"] = engine_->epoch();
    j["epochsPlanned"] = engine_->epochs();
    j["simulatedTime"] = engine_->time();
    j["plannedDuration"] = engine_->options().duration;
    j["wallClockSeconds"] = wall_;
    j["realTimeFactor"] = wall_ > 0.0 ? json(engine_->time() / wall_) : json(nullptr);
    json objective = json::object();
    if (!r.time.empty()) {
        const double now = r.targetTrue.back(), best = r.optimum.back();
        objective = {{"time", r.time.back()},
                     {"targetPressure", std::isfinite(now) ? json(now) : json(nullptr)},
                     {"optimum", best},
                     {"efficiency", std::isfinite(now) && best > 0.0 ? json(std::pow(now / best, 2)) : json(nullptr)},
                     {"pilot", static_cast<bool>(r.pilot.back())},
                     {"meanEfficiency", r.meanEfficiency},
                     {"unit", "Pa"}};
    }
    j["objective"] = objective;
    json log = json::array();
    for (const auto& e : log_)
        log.push_back({{"simulatedTime", e.simulatedTime}, {"wallClock", e.wallClock}, {"action", e.action}, {"detail", e.detail}});
    j["log"] = log;
    j["decisions"] = r.decisions.size();
    j["detections"] = r.detections.size();
    j["faultLog"] = r.faultLog;
    j["note"] = "edits of the system (nodes, couplings, channels, objectives, the coordination) act from the next initialization; the run keeps "
                "the system it was initialized with";
    return j;
}

// --- options as JSON ------------------------------------------------------------------------------

Result<CoordinationOptions::Fault> faultFromJson(const json& j)
{
    using R = Result<CoordinationOptions::Fault>;
    if (!j.is_object())
        return R::failure("a fault is an object");
    if (Status s = onlyKeys(j, {"time", "until", "kind", "node", "channel", "value", "coupling", "port"}, "fault"); !s)
        return R::failure(s.message());
    CoordinationOptions::Fault f;
    f.time = j.value("time", 0.0);
    if (j.contains("until") && !j["until"].is_null())
        f.until = j["until"].get<double>();
    f.kind = j.value("kind", std::string());
    f.node = j.value("node", std::string());
    if (j.contains("coupling"))
        f.node = j["coupling"].get<std::string>();
    if (j.contains("port"))
        f.node = j["port"].get<std::string>();
    f.channel = j.value("channel", std::string());
    f.value = j.value("value", 0.0);
    return f;
}

Result<CoordinationOptions::EnvironmentChange> environmentChangeFromJson(const json& j)
{
    using R = Result<CoordinationOptions::EnvironmentChange>;
    if (!j.is_object())
        return R::failure("a change of the medium is an object");
    if (Status s = onlyKeys(j, {"time", "properties", "note"}, "environment change"); !s)
        return R::failure(s.message());
    CoordinationOptions::EnvironmentChange c;
    c.time = j.value("time", 0.0);
    c.note = j.value("note", std::string());
    const json props = j.value("properties", json::object());
    for (const auto& [name, value] : props.items()) {
        if (!value.is_object() || !value.contains("value") || !value.contains("unit"))
            return R::failure("the medium's " + name + ": {\"value\", \"unit\"}");
        c.properties[name] = computing::Quantity{value["value"].get<double>(), value["unit"].get<std::string>()};
    }
    return c;
}

Result<CoordinationOptions::ModeChange> modeChangeFromJson(const json& j)
{
    using R = Result<CoordinationOptions::ModeChange>;
    if (!j.is_object())
        return R::failure("a mode change is an object");
    if (Status s = onlyKeys(j, {"time", "node", "mode", "reason"}, "mode change"); !s)
        return R::failure(s.message());
    CoordinationOptions::ModeChange m;
    m.time = j.value("time", 0.0);
    m.node = j.value("node", std::string());
    auto mode = modeFrom(j.value("mode", std::string()));
    if (!mode)
        return R::failure(mode.message());
    m.mode = mode.value();
    m.reason = j.value("reason", std::string());
    return m;
}

Result<CoordinationOptions> coordinationOptionsFromJson(const json& j)
{
    using R = Result<CoordinationOptions>;
    if (!j.is_object())
        return R::failure("the coordination options are an object");
    static const std::set<std::string> keys{"frequencyHz", "duration", "epoch", "seed", "pilotPeriod", "pilotEpochs", "initialCommands",
                                            "idealClocks", "synchronization", "synchronizationPeriod", "referenceClock", "synchronizationGain",
                                            "consensusStep", "settleEpochs", "passes", "degradation", "patience", "walkVariance", "moves",
                                            "faults", "environmentChanges", "modeChanges", "silenceFactor", "maximumAge"};
    if (Status s = onlyKeys(j, keys, "coordination options"); !s)
        return R::failure(s.message());
    CoordinationOptions o;
    o.frequencyHz = j.value("frequencyHz", 0.0);
    o.duration = j.value("duration", 0.0);
    o.epoch = j.value("epoch", 0.0);
    o.seed = j.value("seed", std::uint64_t{1});
    o.pilotPeriod = j.value("pilotPeriod", 0.0);
    o.pilotEpochs = j.value("pilotEpochs", 2);
    o.idealClocks = j.value("idealClocks", false);
    o.synchronization = j.value("synchronization", std::string("none"));
    static const std::set<std::string> sync{"none", "reference", "consensus"};
    if (!sync.count(o.synchronization))
        return R::failure("synchronization is none, reference or consensus");
    o.synchronizationPeriod = j.value("synchronizationPeriod", 0.0);
    o.referenceClock = j.value("referenceClock", std::string());
    o.synchronizationGain = j.value("synchronizationGain", 1.0);
    o.consensusStep = j.value("consensusStep", 0.3);
    o.settleEpochs = j.value("settleEpochs", 0);
    o.passes = j.value("passes", 2);
    o.degradation = j.value("degradation", 0.7);
    o.patience = j.value("patience", 2);
    o.walkVariance = j.value("walkVariance", 0.0);
    o.silenceFactor = j.value("silenceFactor", 3.0);
    o.maximumAge = j.value("maximumAge", 0.0);
    const json commands = j.value("initialCommands", json::object());
    for (const auto& [id, value] : commands.items()) {
        auto c = complexFrom(value, "initial command " + id);
        if (!c)
            return R::failure(c.message());
        o.initialCommands[id] = c.value();
    }
    const json moves = j.value("moves", json::array());
    for (const auto& m : moves) {
        const json p = m.value("position", json::array());
        if (!p.is_array() || p.size() != 3)
            return R::failure("a move has a position [x, y, z] (m)");
        o.moves.push_back({m.value("time", 0.0), m.value("node", std::string()), Vec3(p[0].get<double>(), p[1].get<double>(), p[2].get<double>())});
    }
    const json faults = j.value("faults", json::array());
    for (const auto& f : faults) {
        auto x = faultFromJson(f);
        if (!x)
            return R::failure(x.message());
        o.faults.push_back(x.value());
    }
    const json env = j.value("environmentChanges", json::array());
    for (const auto& c : env) {
        auto x = environmentChangeFromJson(c);
        if (!x)
            return R::failure(x.message());
        o.environmentChanges.push_back(x.value());
    }
    const json modes = j.value("modeChanges", json::array());
    for (const auto& m : modes) {
        auto x = modeChangeFromJson(m);
        if (!x)
            return R::failure(x.message());
        o.modeChanges.push_back(x.value());
    }
    return o;
}

json toJson(const CoordinationOptions& o)
{
    json commands = json::object();
    for (const auto& [id, c] : o.initialCommands)
        commands[id] = json::array({c.real(), c.imag()});
    json moves = json::array(), faults = json::array(), env = json::array(), modes = json::array();
    for (const auto& m : o.moves)
        moves.push_back({{"time", m.time}, {"node", m.node}, {"position", {m.position.x(), m.position.y(), m.position.z()}}});
    for (const auto& f : o.faults)
        faults.push_back({{"time", f.time}, {"until", std::isfinite(f.until) ? json(f.until) : json(nullptr)}, {"kind", f.kind}, {"node", f.node},
                          {"channel", f.channel}, {"value", f.value}});
    for (const auto& c : o.environmentChanges) {
        json props = json::object();
        for (const auto& [name, q] : c.properties)
            props[name] = {{"value", q.value}, {"unit", q.unit}};
        env.push_back({{"time", c.time}, {"properties", props}, {"note", c.note}});
    }
    for (const auto& m : o.modeChanges)
        modes.push_back({{"time", m.time}, {"node", m.node}, {"mode", distributed::nameOf(m.mode)}, {"reason", m.reason}});
    return {{"frequencyHz", o.frequencyHz}, {"duration", o.duration}, {"epoch", o.epoch}, {"seed", o.seed}, {"pilotPeriod", o.pilotPeriod},
            {"pilotEpochs", o.pilotEpochs}, {"initialCommands", commands}, {"idealClocks", o.idealClocks},
            {"synchronization", o.synchronization}, {"synchronizationPeriod", o.synchronizationPeriod}, {"referenceClock", o.referenceClock},
            {"synchronizationGain", o.synchronizationGain}, {"consensusStep", o.consensusStep}, {"settleEpochs", o.settleEpochs},
            {"passes", o.passes}, {"degradation", o.degradation}, {"patience", o.patience}, {"walkVariance", o.walkVariance},
            {"moves", moves}, {"faults", faults}, {"environmentChanges", env}, {"modeChanges", modes}, {"silenceFactor", o.silenceFactor},
            {"maximumAge", o.maximumAge}};
}

}  // namespace resonant::coupling
