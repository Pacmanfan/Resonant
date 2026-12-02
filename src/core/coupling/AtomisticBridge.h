#pragma once

// The atomistic-to-continuum bridge as a documented workflow
// (REQ-CHAT-20261128-107, RES-MSC-020): the eight steps from an atomistic model
// to a continuum material, each recorded with what it did and found.
//
//   1 define     the structure, the force field and the conditions; a force field that
//                does not cover the species is refused
//   2 execute    through the engine's adapter; an engine that is not available stops the
//                workflow there, and no result exists - none is invented
//   3 validate   convergence (the result at a second strain amplitude) and physical scope
//                (mechanical stability; what the model leaves out)
//   4 extract    the properties, each with the method that derived it
//   5 uncertainty  numerical, from the convergence study, where the engine gave none
//   6 units      SI, the tensor's order and axes
//   7 revision   a derived revision of an architecture: computed fields of a region with
//                a transfer record (a plan, accepted by deriving the revision)
//   8 continuum  the fields are read by the continuum analyses (RES-FAM-021)
//
// Steps 1 to 6 are run here; 7 is planned here; 8 is the analyses' own.

#include "coupling/EngineAdapters.h"
#include "foundation/Result.h"
#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::coupling {

struct BridgeStep {
    int number = 0;
    std::string name;
    std::string status;  // done, refused, not-available, not-assessed, skipped
    std::string detail;
    nlohmann::json data = nlohmann::json::object();
};

struct BridgeWorkflow {
    std::string engine;
    std::vector<BridgeStep> steps;
    std::vector<TransferredProperty> properties;  // empty unless the engine ran and its result was validated
    bool complete = false;                        // steps 1 to 6 are done
    nlohmann::json toJson() const;
    const BridgeStep* step(int number) const;
};

// options: {"coarseStrain" (the second strain amplitude; default twice the task's), "tolerance" (default 0.01),
//           "workDirectory" (an external engine's)}.
BridgeWorkflow runBridgeWorkflow(const std::string& engine, const AtomisticTask& task, const nlohmann::json& options = nlohmann::json::object());

// Step 7: the properties as computed material fields of `region` in a changed copy of the
// architecture, with a transfer record; {"architecture", "request", "transfer", "warnings"}.
// Refused when the workflow is not complete: there is nothing to transfer.
Result<nlohmann::json> bridgeTransferPlan(const matter::Architecture& architecture, const BridgeWorkflow& workflow, const std::string& region,
                                          const std::string& sourceName);

}  // namespace resonant::coupling
