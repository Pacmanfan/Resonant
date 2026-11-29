// Flagship demonstration scenarios (REQ-CHAT-20261128-011, RES-DEMO-011, ADR-000240):
// what a future 60-90 second demonstration will show, stage by stage, and what the
// demonstration system supports for it. Each stage names the capability it would use and
// whether that exists (available), exists in part (partial) or does not (missing), so a
// scenario can never present missing physics as done. This is data only, like the rest of
// demo/: the tests check every named capability against the application's catalogs.
#pragma once

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace resonant::demo {

// The kinds of capability a stage can name.
//   matter-capability, functional-analysis, lab-model, coupling-model, material-state,
//   simulation-solver, method (Service/Method of the automation contract), example (a file
//   under examples/), demo-action, none (nothing exists yet; only for a missing stage)
const std::vector<std::string>& scenarioCapabilityKinds();
// What every flagship scenario must eventually support (the request's list).
const std::vector<std::string>& scenarioSupports();

struct ScenarioCapability {
    std::string kind, id;
};

struct ScenarioStage {
    std::string id, title;
    std::string status;  // available, partial, missing
    std::vector<ScenarioCapability> capabilities;
    std::string needed;   // what is still needed (empty when available)
    std::string request;  // where the missing part is planned
};

struct ScenarioSupport {
    std::string status;  // available, partial, missing
    std::string how;
};

struct DemoScenario {
    std::string id, title, chain, readiness;  // readiness: ready, partly ready, not ready
    double minimumSeconds = 60.0, maximumSeconds = 90.0;
    std::vector<ScenarioStage> stages;
    std::vector<std::pair<std::string, ScenarioSupport>> supports;  // in scenarioSupports() order
    std::vector<std::string> rules;
    Status validate() const;
    nlohmann::json toJson() const;
};

Result<DemoScenario> scenarioFromJson(const nlohmann::json& j);

struct ScenarioLibrary {
    std::vector<DemoScenario> scenarios;
    std::vector<std::string> errors;
};
// The scenarios under a resource root (<root>/demos/scenarios/*.json).
ScenarioLibrary loadScenarios(const std::filesystem::path& resourceRoot);

}  // namespace resonant::demo
