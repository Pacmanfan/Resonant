#pragma once

// Operating a distributed network (Prompt 38 stage 6, REQ-CHAT-20261128-178; RES-DPS-034,
// ADR-000303): a coordination run that is initialized, started, paused, stepped, resumed, stopped
// and reset, and changed while it runs - faults, the medium, a node's position or operating mode -
// from its current simulated time on.
//
// The run is coupling::CoordinationEngine: every epoch is the physics of runCoordination, one at a
// time. Nothing here computes physics. Two clocks are kept and never mixed:
//   simulated time   the physical time of the network, epochs x the control epoch;
//   wall-clock time  the time the computer took to compute those epochs.
// Their ratio (simulated over wall-clock) says how much faster than real time the simulation runs; it
// is a property of the computer and the model's size, never of the network.
//
// What changes while the run goes is what the engine can change from one epoch to the next. A change
// of the system's description (a new node, a coupling, an objective, the coordination target) is an
// edit of the system and takes effect at the next initialization: the run in progress keeps the system
// it was initialized with, and the session says so.

#include "coupling/DistributedCoordination.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::coupling {

enum class OperationState { Idle, Initialized, Running, Paused, Stopped };
std::string_view nameOf(OperationState state);

struct OperationEvent {
    double simulatedTime = 0.0;  // s: the time of the run when it was asked for
    double wallClock = 0.0;      // s: the execution time spent so far
    std::string action, detail;
};

class NetworkOperation {
public:
    // A new run of the system at t = 0 (the engine validates the system and the options). Replaces a
    // previous run of this session.
    Status initialize(const distributed::System& system, const CoordinationOptions& options);
    Status start();   // initialized -> running
    Status pause();   // running -> paused
    Status resume();  // paused -> running
    // Advances by `count` epochs (initialized, running or paused; an initialized run becomes paused). A
    // run that reaches its planned duration stops. Returns the epochs computed.
    Result<long> step(long count = 1);
    // Advances while the simulated time is below `until` (s). Returns the epochs computed.
    Result<long> runUntil(double until);
    Status stop();   // -> stopped: the record is final
    // Back to t = 0 with the system and options of the initialization; the changes made while it ran
    // are dropped (they are in the log).
    Status reset();

    // Changes from the next epoch on (initialized, running or paused). The times must not lie before the
    // run's next epoch.
    Status injectFault(const CoordinationOptions::Fault& fault);
    Status changeEnvironment(const CoordinationOptions::EnvironmentChange& change);
    Status moveNode(const CoordinationOptions::Move& move);
    Status setMode(const CoordinationOptions::ModeChange& change);
    // A longer planned duration.
    Status extend(double duration);

    OperationState state() const { return state_; }
    double simulatedTime() const;
    double wallClock() const { return wall_; }
    long epoch() const;
    long epochs() const;
    const CoordinationEngine* engine() const { return engine_ ? &*engine_ : nullptr; }
    const distributed::System* system() const { return system_ ? &*system_ : nullptr; }
    const CoordinationOptions& options() const { return options_; }
    const std::vector<OperationEvent>& log() const { return log_; }
    // {"state", "system", "architecture", "frequency", "epoch", "epochs", "epochsPlanned", "simulatedTime",
    //  "plannedDuration", "wallClockSeconds", "realTimeFactor", "clocks", "objective", "log", "pending"}
    nlohmann::json status() const;

private:
    Status live(const std::string& action) const;  // a run that can take a change
    void note(const std::string& action, const std::string& detail);
    std::optional<distributed::System> system_;
    CoordinationOptions options_;
    std::optional<CoordinationEngine> engine_;
    OperationState state_ = OperationState::Idle;
    double wall_ = 0.0;
    std::vector<OperationEvent> log_;
};

// The coordination options of a JSON request (the names of CoordinationOptions; faults, moves,
// environment and mode changes with their times; "initialCommands" as {"node/actuator": [re, im]}),
// and the options as JSON. Unknown keys are refused, so that a misspelt option is never silently
// left at its default.
Result<CoordinationOptions> coordinationOptionsFromJson(const nlohmann::json& j);
nlohmann::json toJson(const CoordinationOptions& options);
Result<CoordinationOptions::Fault> faultFromJson(const nlohmann::json& j);
Result<CoordinationOptions::EnvironmentChange> environmentChangeFromJson(const nlohmann::json& j);
Result<CoordinationOptions::ModeChange> modeChangeFromJson(const nlohmann::json& j);

}  // namespace resonant::coupling
