// Configuration optimization of programmable structures (REQ-CHAT-20261128-138, RES-PGM-031):
// an adapter of the optimization framework whose candidates are physical states of one
// structure - a saved configuration (categorical), driven joint coordinates (continuous),
// connection, material and service states (categorical) - evaluated by the same checks and
// analyses as everywhere else.
//
// Configuration:
//   {"structure": <a programmable-structure document>,
//    "wave": {"ports": [{"id", "channel", "end", "kind", "amplitude"}], "frequencies": [...],
//             "band": [low, high], "wallLosses": true},              (optional)
//    "transitionFrom": "<configuration id>"}                          (optional)
//
// Variables (bindings): "configuration" (the saved configuration a candidate starts from),
// "joint/<id>" (a driven joint's coordinate within its limits), "connection/<id>",
// "material/<id>", "service/<id>" (category indices). Quantities: "valid" (1 when the state is
// a physical configuration), "wave.transmission.<port>", "wave.reflection", "wave.absorption"
// (band means), "transition.energy" (J), "transition.time" (s), "transition.feasible" (1/0)
// from the stated configuration. A state that is not a physical configuration is an invalid
// design (never scored), and "valid >= 1" (with "transition.feasible >= 1" when a transition is
// asked for) is a required constraint: no candidate bypasses the physical checks.
#pragma once

#include "optimization/Evaluator.h"

namespace resonant::coupling {

inline constexpr const char* kProgrammableAdapterId = "programmable";

Result<std::shared_ptr<const optimization::DesignEvaluator>> bindProgrammableAdapter(const nlohmann::json& snapshot,
                                                                                     const nlohmann::json& configuration);
void registerProgrammableOptimization(optimization::AdapterRegistry& registry);

}  // namespace resonant::coupling
