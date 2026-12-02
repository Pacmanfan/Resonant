// Programmable structures through the application services (REQ-CHAT-20261128-140,
// RES-PGM-040): every operation by name, read-only evaluations and design and state changes,
// with the same validation and physical checks as the core - an automation client cannot
// bypass a constraint the workspace enforces.
//
// A request names its structure: {"structure": "<id>"} (stored in the project) or {"inline":
// <document>}. Evaluations (nothing of the project changes):
//   describe       the design's validity, stale configurations, revisions, history
//   check          a state ({"state"} or {"configuration"}) as a physical configuration
//   compare        {"a", "b"}: physical differences with their mechanisms
//   kinematics     the world poses of a state
//   connectivity   the graph and its metrics of a state
//   path           {"waypoints": [state | configuration id, ...]}: the path check
//   plan           {"from", "to"}: the transition plan
//   transition     {"from", "to", "histories"}: the simulated transition
//   sequence       {"from", "to", "criterion"}: the cheapest feasible sequence
//   structural     {"configuration", "load", "monitor", "planar"}: the frame model's response
//   loadPaths      {"configurations", "load", "criterion", "monitor", "planar"}
//   ports          suggested ports (a source at the first free channel end) and frequencies below the cut-off
//   wave           {"configuration", "ports", "frequencies"}: the waveguide's response
//   waveCompare    {"configurations", "ports", "frequencies", "band"}
//   cell           {"configuration", "resonator", "channel", "spacing", "frequencies", "gapSearchMaxHz"}
//   ledger         {"from", "to"}: the transition's accounting ledger with its first-law check
//   holding        a state: the holding and standby cost
//   economics      the inputs of the reconfiguration economics
//   manufacturing  {"process", "minimumFeature", "minimumClearance", "jointTolerance"}
//   export         {"configuration", "format"}: CAD text and the assembly document
//   scene          {"configurations", "transition": [from, to], "ports", "frequencyHz", "load"}: the datasets
//   referenceStudy {"settings"}: PWS-1's reconfiguration study (the structure pws-1 only)
// Design edits ({"operation": "addComponent" | "replaceComponent" | "addJoint" | "replaceJoint" |
// "addConnection" | "replaceConnection" | "addMechanism" | "addSensor" | "addConstraint" |
// "addAllowance" | "setEnvelope" | "remove", "item" | "id"}) and state changes ({"operation":
// "save" | "define" | "remove" | "restore" | "setState", ...}) return the changed structure.
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

namespace resonant {
class Project;
}

namespace resonant::coupling {

nlohmann::json programmableCatalog();
Result<nlohmann::json> evaluateProgrammable(const nlohmann::json& request, const Project* project);
Result<programmable::Structure> editProgrammable(const programmable::Structure& structure, const nlohmann::json& edit);
Result<programmable::Structure> configureProgrammable(const programmable::Structure& structure, const nlohmann::json& request);
// Plans and simulates the transition {"from", "to"} and, when it is feasible, moves the
// structure through it (the result in "result"); refused otherwise with the reasons.
Result<std::pair<programmable::Structure, nlohmann::json>> performProgrammable(const programmable::Structure& structure,
                                                                              const nlohmann::json& request);

}  // namespace resonant::coupling
