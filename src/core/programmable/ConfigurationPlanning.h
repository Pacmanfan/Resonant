// Configuration planning and supervisory selection (REQ-CHAT-20261128-138, RES-PGM-031..033):
// the cheapest feasible sequence of configurations between two states, and the supervisory
// logic that selects a configuration from a measured operating condition.
//
// Both are logic over models: the transition model (coupling/ProgrammableTransitions) gives
// each transition's feasibility, energy and duration; the performance map gives each
// configuration's computed objective over the operating condition (coupling/ProgrammableWaves
// or the structural analyses). Nothing here computes physics or drives hardware.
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

// The model of one transition: feasible or the reason; its energy (J) and duration (s).
struct TransitionEstimate {
    bool feasible = false;
    double energy = 0.0;
    double duration = 0.0;
    std::string reason;
};
using TransitionEvaluator = std::function<TransitionEstimate(const std::string& from, const std::string& to)>;

struct SequenceEdge {
    std::string from, to;
    TransitionEstimate estimate;
};

struct SequencePlan {
    bool feasible = false;
    std::vector<std::string> path;          // configurations from the start to the target
    double energy = 0.0, duration = 0.0;    // summed over the steps
    std::string criterion;
    std::vector<SequenceEdge> steps;         // the transitions taken
    std::vector<SequenceEdge> evaluated;     // every transition evaluated (with the reason when infeasible)
    std::string direct;                      // the direct transition's verdict
    nlohmann::json toJson() const;
};

// The cheapest sequence through saved configurations by "energy", "time" or "steps" (Dijkstra
// over the transitions the evaluator finds feasible; every intermediate configuration is a
// checked configuration and every step a checked transition). Infeasible when no chain of
// feasible transitions joins the two.
Result<SequencePlan> planSequence(const Structure& structure, const std::string& from, const std::string& to,
                                  const TransitionEvaluator& evaluator, const std::string& criterion = "energy");

// The computed objective of each configuration over an operating condition (a frequency, a
// load): values[c][k] for configuration c at condition[k]; larger is better.
struct PerformanceMap {
    std::string condition, conditionUnit;    // "frequency", "Hz"
    std::string objective, objectiveUnit;    // "transmission to side", ""
    std::vector<std::string> configurations;
    std::vector<double> conditions;           // increasing
    std::vector<std::vector<double>> values;
    // Linear interpolation in the condition, clamped to its range.
    double at(std::size_t configuration, double condition) const;
    Status validate() const;
};

struct SupervisorSettings {
    std::string signal = "frequency";  // the estimate of the operating condition
    double uncertainty = 0.0;          // one standard deviation of the estimate (condition unit)
    double coverage = 2.0;             // the decision holds over estimate +- coverage * uncertainty
    double latency = 0.0;              // s from the measurement to the decision
    double hysteresis = 0.0;           // the robust gain needed to switch (objective unit)
    double minimumDwell = 0.0;         // s in a configuration before another switch
    double energyBudget = -1.0;        // J per transition (< 0: no budget)
    std::vector<std::string> available;  // the configurations it may select (empty: all of the map)
    std::string fallback;              // where a safety fault sends the structure ("" = stay)
};

struct SupervisorDecision {
    double time = 0.0;
    double estimate = 0.0;             // the condition seen (after the latency)
    std::string from, to;
    bool switched = false;
    double gain = 0.0;                 // robust objective gain of the target over the present configuration
    double energy = 0.0, duration = 0.0;
    std::string reason;
};

struct SupervisorRun {
    std::vector<SupervisorDecision> decisions;  // every switch and every refused better choice
    std::vector<std::pair<double, std::string>> timeline;
    nlohmann::json toJson() const;
};

// At each sample of the signal the supervisor takes the estimate seen `latency` earlier and
// rates each available configuration by its worst objective over estimate +- coverage *
// uncertainty (a decision robust to the sensor's stated uncertainty). It switches to the best
// when its robust gain over the present configuration exceeds the hysteresis, the dwell has
// passed, no transition is in progress, the transition is feasible and within the energy
// budget, and the safety monitor is normal; a fault or shutdown sends it to the fallback.
SupervisorRun runSupervisor(const PerformanceMap& map, const std::string& start, const std::vector<double>& time,
                            const std::vector<double>& estimate, const std::vector<std::pair<double, control::SafetyState>>& safety,
                            const TransitionEvaluator& evaluator, const SupervisorSettings& settings);

}  // namespace resonant::programmable
