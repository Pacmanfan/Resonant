// Scheduling transitions (REQ-CHAT-20261128-135, RES-PGM-020): when a programmable structure
// changes configuration - at a time, on a measured condition, on a resonance estimate, on a
// controller's output, on an energy threshold, or on a user command - within the physical
// constraints (only a feasible transition is started, one at a time, each taking its
// computed duration) and the controller's safety limits (a fault or shutdown of the control
// module's safety monitor sends the structure to its safe fallback configuration and holds
// every other transition).
//
// The scheduler is logic over recorded signals: the sensors, trackers and controllers of the
// control module produce the signals; the transition mechanics give each transition's
// duration or the reason it is infeasible. It drives no hardware.
#pragma once

#include "control/Actuators.h"
#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace resonant::programmable {

enum class TriggerKind { Time, Signal, Command };

// Signal triggers compare a named signal - a measured condition, a resonance estimate, a
// controller output, an available energy - with a threshold (or a band), and fire once the
// comparison has held for `holdFor` seconds (a debounce against noise).
struct Trigger {
    TriggerKind kind = TriggerKind::Time;
    double time = 0.0;           // Time: s
    std::string signal;          // Signal: the signal's name
    std::string comparison;      // ">", "<", "inside" (lower <= x <= upper), "outside"
    double threshold = 0.0;      // or the band's lower bound
    double upper = 0.0;          // the band's upper bound
    double holdFor = 0.0;        // s
    std::string command;         // Command: the user command's name
};

struct ScheduledTransition {
    std::string id;
    std::string from;            // the configuration it leaves ("" = any)
    std::string to;              // the configuration it reaches
    Trigger trigger;
    int priority = 0;            // the higher first, when several fire at once
};

struct SignalRecord {
    std::vector<double> time;                         // s, increasing
    std::map<std::string, std::vector<double>> values;  // per signal, one value per time
    std::vector<std::pair<double, std::string>> commands;          // user commands
    std::vector<std::pair<double, control::SafetyState>> safety;   // the safety monitor's state changes
};

struct SchedulerSettings {
    double minimumDwell = 0.0;   // s a configuration is kept before another transition starts
    std::string fallback;        // the configuration a fault or shutdown sends the structure to ("" = stay)
};

struct ScheduleEvent {
    double time = 0.0;           // when the trigger fired
    std::string transition;      // the scheduled transition's id ("fallback" for the safety response)
    std::string from, to;
    std::string trigger;         // what fired it
    bool executed = false;
    double duration = 0.0;       // s, when executed
    std::string reason;          // why not executed
};

struct ScheduleRun {
    std::vector<ScheduleEvent> events;
    std::vector<std::pair<double, std::string>> timeline;  // (time, configuration) from the start; "" while moving
    nlohmann::json toJson() const;
};

// The duration of the transition between two configurations, or the reason it cannot be made.
using TransitionModel = std::function<Result<double>(const std::string& from, const std::string& to)>;

ScheduleRun runSchedule(const Structure& structure, const std::string& start, const std::vector<ScheduledTransition>& transitions,
                        const SignalRecord& signals, const TransitionModel& model, const SchedulerSettings& settings = {});

}  // namespace resonant::programmable
