#pragma once

// Joint physical and control optimization of adaptive systems (REQ-CHAT-20261128-130,
// RES-ADS-026, RES-ADS-027, ADR-000244, ADR-000214): an adapter of the optimization
// framework that evaluates a complete adaptive study - the plant, the sensor, the tracker,
// the actuator, the loop and the environment - for every candidate. There is no simplified
// objective: a candidate's quantities are what the full coupled simulation gives.
//
// Configuration:
//   {"study": <an adaptive-resonator study>,
//    "scenarios": [{"name", "environment": {...}, "plant": <merge patch>, "loop": <merge patch>}, ...]}
//
// Design variables are numbers of the study, addressed by JSON pointer ("/plant/units/0/mass",
// "/loop/deadbandHz"): physical ones (mass, stiffness, damping, load, tuning range) and
// control ones (control period, dead band, tracker window, actuator rate, confidence limit).
// Only variables present in the study are offered.
//
// Scenarios: with a scenario list every candidate is run in every scenario (each replaces
// the environment and may patch the plant or the loop: a drift, another damping, sensor
// noise, a slower actuator), and each quantity is reported per scenario, as the mean and
// as the worst case. That is SCENARIO optimization over a stated finite set. Optimizing
// "<q>.worst" is worst-case optimization over that set. Neither is probabilistic: for
// distributions of the design variables themselves use the framework's robust settings
// (optimization/Robust.h), which document their distributions.

#include "optimization/Evaluator.h"

namespace resonant::coupling {

inline constexpr const char* kAdaptiveAdapterId = "adaptive";

Result<std::shared_ptr<const optimization::DesignEvaluator>> bindAdaptiveAdapter(const nlohmann::json& snapshot, const nlohmann::json& configuration);
void registerAdaptiveOptimization(optimization::AdapterRegistry& registry);

}  // namespace resonant::coupling
