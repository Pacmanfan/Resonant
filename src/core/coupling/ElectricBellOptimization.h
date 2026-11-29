#pragma once

// The Electric Bell in the optimization framework (REQ-CHAT-20261128-067, RES-BELL-023):
// an adapter that offers the system's parameters as design variables and its figures
// of merit as quantities, so that the existing engines - single-objective, Pareto,
// robust - design the harvester. The optimization core includes no domain; this
// adapter is where it meets the bell (ADR-000214).
//
// Configuration:
//   {"system": "<id of an electric-bell system of the project>",
//    "retune": true,                     // evaluate every design at its own power resonance (else at the system's drive frequency)
//    "bandwidth": false,                 // also compute the half-power bandwidth and Q (a frequency response per design)
//    "variables": ["bell/..."],          // offer only these bindings (default: every one below)
//    "materialChoices": ["PZT-4", ...],  // tabulated ceramics for the first transducer: a categorical variable
//    "limits": {"minLayerThickness": m, "maxLength": m, "maxStrain": -, "maxMass": kg},
//    "manufacturing": "constrain" | "report"}
// Bindings: "bell/<parameter path>" (a path of bellParameters) and "bell/material".
// Models: "bell.reduced-order" (the lumped mode) and "bell.modal" (three bending modes).
//
// Power and efficiency are separate quantities, as are mass, piezoelectric volume,
// stress, resonance and bandwidth: nothing is folded into one score here. The
// stated limits become a manufacturing constraint the problem must hold; in mode
// "report" a design that violates them is evaluated and flagged, never passed
// silently. An optimized design is a prediction of the model, not a validated
// device, and every evaluation says so.

#include "optimization/Evaluator.h"

#include <nlohmann/json.hpp>

namespace resonant::coupling {

inline constexpr const char* kBellAdapterId = "conversion.electric-bell";

Result<std::shared_ptr<const optimization::DesignEvaluator>> bindBellAdapter(const nlohmann::json& projectSnapshot, const nlohmann::json& configuration);
void registerBellOptimization(optimization::AdapterRegistry& registry);

}  // namespace resonant::coupling
