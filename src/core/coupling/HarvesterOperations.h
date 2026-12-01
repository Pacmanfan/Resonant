#pragma once

// The energy harvester's operations by name (Prompt 33 stage 6, REQ-CHAT-20261128-119; RES-REH-034): one entry point that
// the service, the automation interface, the workspace panel and the demonstration call with a request and get a result
// from, as JSON. Every operation is read-only: it evaluates a device and changes nothing.
//
//   {"operation": "<name>", "device": "<id in the project>" | "inline": {<definition>},
//    "revision": "<revision id>" (instead of "device"),
//    "changes": {"<parameter path>": value, ...},          // applied to a copy first
//    "stages": {"<stage>": {<form>}, ...}, ...}           // stages replaced on the copy
//
// Operations (harvesterCatalog() describes each with its options): describe, parameters, stages, harmonic, transient,
// natural-frequencies, frequency-response, load-sweep, band, ledger, diagnostics, compare, array, scene, state.
//
// A result carries "operation", the device's id and revision, the "fidelity" label of what computed it, the
// "configuration" (the request's settings) and the definition that was evaluated, so that every result names the
// design revision and the simulation configuration that made it.

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

namespace resonant {
class Project;
}

namespace resonant::coupling {

nlohmann::json harvesterCatalog();
// `project` may be null when the request carries the device inline.
Result<nlohmann::json> evaluateHarvester(const nlohmann::json& request, const Project* project);

}  // namespace resonant::coupling
