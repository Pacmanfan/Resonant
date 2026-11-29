#pragma once

// The Electric Bell's operations by name (REQ-CHAT-20261128-069, RES-BELL-031): one entry
// point that the service, the automation interface, the workspace panel and the
// demonstrations call with a request and get a result from, as JSON. Every operation
// is read-only: it evaluates a system and changes nothing.
//
//   {"operation": "<name>", "system": "<id in the project>" | "inline": {<definition>},
//    "changes": {"<parameter path>": value, ...},    // applied to a copy first
//    "fidelity": "reduced-order" | "modal", "modes": n, "radiation": true, ...}
//
// Operations (bellOperations() describes each with its options):
//   describe, parameters, acoustic-load, modes, harmonic, transient, metrics,
//   frequency-response, resonance-exploration, sweep, material-sweep, validate,
//   spatial, spatial-modes, pressure-field, ledger, compare.
//
// A result always carries "operation", the "fidelity" label of what computed it
// where a model was solved, and the system's id. Large arrays (a transient's
// samples, a field) are thinned to the requested count.

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

namespace resonant {
class Project;
}

namespace resonant::coupling {

// The catalog: operations with their options, parameters of the reference system,
// tabulated materials, circuits, source models, waveforms, mountings and fidelities.
nlohmann::json bellCatalog();
// `project` may be null when the request carries the system inline.
Result<nlohmann::json> evaluateBell(const nlohmann::json& request, const Project* project);

}  // namespace resonant::coupling
