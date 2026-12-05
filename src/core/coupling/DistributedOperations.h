#pragma once

// Distributed physical systems through the application services (Prompt 38 stage 6,
// REQ-CHAT-20261128-178; RES-DPS-032, -035, -037, ADR-000303): every edit and every evaluation by
// name, with the same validation as the description (distributed::System::validate) and the same
// physics as the core - an automation client and the studio cannot bypass a rule the model enforces.
//
// Edits ({"operation", ...}) return the changed system; the result validates or the edit is refused:
//   setSystem          {"name", "description"}
//   addNode | replaceNode            {"item": node document}        removeNode {"id"} (refused while a
//                                                                   coupling, channel or the coordination names it)
//   positionNode       {"node", "position": [x, y, z]}
//   setKind            {"node", "kind"}
//   setMode            {"node", "mode"}
//   setClock           {"node", "clock": {"offset", "driftPpm", "jitterRms"}}
//   addInterface       {"node", "item"}           setPort {"node", "interface", "port": {...} | null}
//   addSensor | addActuator          {"node", "item"}       removeSensor | removeActuator {"node", "id"}
//   setPolicy          {"node", "policy": {...} | null}
//   addCoupling | replaceCoupling    {"item"}       removeCoupling {"id"}
//   addChannel | replaceChannel      {"item"}       removeChannel {"id"}
//   addRegion          {"item"}                     removeRegion {"id"}
//   addObjective | replaceObjective  {"item"}       removeObjective {"id"}
//   setEnvironment     {"properties": {name: {"value", "unit"}}, "note"}
//   setCoordination    {"coordination": {"architecture", "central", "groups", "target"} | null}
// A node, coupling, channel or objective item may give "id" instead of "identity": {"id"}.
//
// Evaluations ({"operation", "system": id | "inline": document, ...}) change nothing:
//   describe   validity, counts, the relation of every pair of nodes, unresolved references
//   view       {"filter"}: what a filtered view shows (RES-DPS-032)
//   solve      {"frequencyHz", "drive", "fieldPoints", "shunts"}: the network operator's solution
//   sweep      {"frequencies", "drive"}: |y| of every output per frequency
//   region     {"region", "frequencyHz", "drive", "samples"}: the region analysis
//   influence  {"frequencyHz", "drive"}: how each port's state reaches the others
//   inspect    {"node", "frequencyHz", "drive", "run": options}: one node in the network's context (RES-DPS-033)
//   analyze    {"frequencyHz", "drive", "target", "resilience", "operatingFraction", "useful", "run"}: RES-DPS-035
//   resilience {"frequencyHz", "target", "operatingFraction"}
//   energy     {"frequencyHz", "drive", "useful", "communicationPower"}: the ledger, the statement and the pathway
//   coordinate {"options"}: a coordination run to its end, with its energy statement
//   compareStrategies {"options", "variants": [{"name", "edits": [...], "options": {...}}], "useful"}: the same
//              measures for every variant (RES-DPS-034)
//   stability  {"kind": "reference" | "consensus", "gain", "delay", "step"}
//   integrity  {"options", "run": true}: the numerical integrity checks of a run (RES-DPS-042,
//              coupling/DistributedIntegrity.h); the catalogue holds the model cards
//   validation {"frequencyHz", "drive", "fullWave": false, "cellsPerWavelength"}: what is validated and how
//   scene      {"frequencyHz", "drive", "plane", "wave", "switching", "run": options, "values"}: the datasets (RES-DPS-036)
//   export     {"frequencyHz", "drive", "options"}: a reproducible study (format resonant.distributed-study)
//   replay     {"study": document}: runs a study again and compares every recorded result

#include "coupling/DistributedNetwork.h"
#include "distributed/DistributedSystem.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

namespace resonant {
class Project;
}

namespace resonant::coupling {

inline constexpr const char* kDistributedStudyFormat = "resonant.distributed-study";

nlohmann::json distributedCatalog();
Result<distributed::System> editDistributed(const distributed::System& system, const nlohmann::json& edit);
// The system a request names: "system" (an id in the project's workspace) or "inline" (a document).
Result<distributed::System> requestedSystem(const nlohmann::json& request, const Project* project);
// The network options of a request: the project's field-programmable materials the ports name, and
// the shunts given ({"shunts": {"node.interface": {"kind", "capacitance", "resistance"}}}).
Result<NetworkOptions> requestedNetwork(const distributed::System& system, const nlohmann::json& request, const Project* project);
Result<nlohmann::json> evaluateDistributed(const nlohmann::json& request, const Project* project);

}  // namespace resonant::coupling
