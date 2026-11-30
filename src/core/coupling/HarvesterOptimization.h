#pragma once

// The energy harvester in the optimization framework (Prompt 33 stage 5, REQ-CHAT-20261128-118; RES-REH-030..033):
// an adapter that offers the device's design parameters as variables and its figures of merit as quantities, so that
// the existing engines (sweeps, simplex and gradient methods, differential evolution, NSGA-II, robust runs) design it.
// The optimization core includes no domain; this adapter is where it meets the harvester (ADR-000214).
//
// Configuration:
//   {"device": "<id of an energy harvester of the project>",
//    "range": [startHz, endHz], "points": 121,   // where each candidate's power resonance is looked for
//    "bandwidthFraction": 0.5,                   // the useful band's threshold (a fraction of the candidate's peak power)
//    "interval": 1.0,                            // s, for the useful energy
//    "variables": ["harvester/..."],             // offer only these bindings (default: every design parameter)
//    "materialChoices": ["PZT-4", ...],          // tabulated ceramics for the first transducer: a categorical variable
//    "limits": {"maxStress": Pa, "maxStrain": -, "maxTipDisplacement": m, "maxVoltage": V, "maxCurrent": A,
//               "minNeckRadius": m, "minLayerThickness": m, "maxCavityVolume": m^3, "resonanceRange": [Hz, Hz]},
//    "manufacturing": "constrain" | "report"}
// Bindings: "harvester/<parameter path>" (a path of harvesterParameters: the collector's, the cantilever's, the
// transducer's, the load's) and "harvester/material". Model: "harvester.reduced-order".
//
// Every quantity is its own: power, efficiencies, band, mass, power per mass, power density, useful energy, stress,
// strain, deflection, voltage, current. Nothing is folded into a score here; a weighted sum is the problem's, with its
// weights stated there. The stated limits become one hard constraint every candidate must hold ("constrain"), or are
// evaluated and flagged on every violating candidate ("report"), never relaxed silently; each violation is named in the
// evaluation's details. An optimized design is a prediction of the reduced-order model, not a validated device.

#include "optimization/Evaluator.h"

#include <nlohmann/json.hpp>

namespace resonant::coupling {

inline constexpr const char* kHarvesterAdapterId = "conversion.energy-harvester";

Result<std::shared_ptr<const optimization::DesignEvaluator>> bindHarvesterAdapter(const nlohmann::json& projectSnapshot, const nlohmann::json& configuration);
void registerHarvesterOptimization(optimization::AdapterRegistry& registry);

}  // namespace resonant::coupling
