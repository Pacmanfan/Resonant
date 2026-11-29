#pragma once

// Adaptive-system studies (REQ-CHAT-20261128-123, RES-ADS-006, ADR-000244): a study is a
// JSON document with a kind, a model, an excitation and a solver configuration. Running it
// returns a result (format resonant.adaptive-result) that repeats the complete study with
// every default filled in, so that the result can be run again from itself, and carries the
// series, the metrics, the diagnostics and the warnings. Everything is computed by the
// models; a study drives no hardware and changes no project.
//
//   {"kind": "nonlinear-transient", "name",
//    "model": {"type": "duffing", "mass", "damping", "stiffness", "cubic"}
//           | {"type": "pendulum", "mass", "length", "gravity", "damping"}
//           | {"type": "network", "coordinates": [{"name", "mass"}],
//              "springs": [{"name", "from", "to", "stiffness"}], "dampers": [{"mechanism", "from", "to", "coefficient"}],
//              "elements": [{"kind", "name", "from", "to", "parameters": {...}}], "coordinateUnit", "forceUnit"},
//    "initial": {"displacement": [...], "velocity": [...]},
//    "excitation": {"coordinate", "frequencyHz": f | [[t, f], ...], "amplitude": A | [[t, A], ...], "phase",
//                   "tones": [{"frequencyHz", "amplitude", "phase"}],
//                   "noise": {"rms", "lowHz", "highHz", "lines", "seed"}},
//    "duration", "samples",
//    "solver": {"method": "rk4" | "dopri45", "step", "relativeTolerance", "absoluteTolerance"},
//    "convergence": {"levels", "tolerance"},
//    "poincare": true}      (one point per drive period; needs a carrier of constant frequency)
//
// "to" omitted or null: to ground. Later parts add kinds; adaptiveCatalog() lists them.

#include "dynamics/Excitation.h"
#include "dynamics/Integrators.h"
#include "foundation/Result.h"
#include "oscillators/NonlinearNetwork.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <string>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

inline constexpr const char* kAdaptiveResultFormat = "resonant.adaptive-result";
inline constexpr int kAdaptiveResultVersion = 1;

// The study kinds (id, title, what each computes, its fields, its reference), the nonlinear
// components, the integration methods and the excitation's fields.
nlohmann::json adaptiveCatalog();
Status validateAdaptiveStudy(const nlohmann::json& study);
Result<nlohmann::json> runAdaptiveStudy(const nlohmann::json& study, JobContext* context = nullptr);

// One study kind. `normalize` returns the study with every default filled in (or the
// reason it is invalid); `run` receives the normalized study.
struct AdaptiveStudyKind {
    std::string id, title, description;
    nlohmann::json fields;   // field -> meaning
    std::string reference;   // the independent reference its solver is verified against
    std::function<Result<nlohmann::json>(const nlohmann::json& study)> normalize;
    std::function<Result<nlohmann::json>(const nlohmann::json& study, JobContext* context)> run;
};
// A small runnable example of a kind (null for an unknown kind): the panel's starting point
// and the catalog's "example". Every example is run in the tests.
nlohmann::json adaptiveStudyTemplate(std::string_view kind);
const std::vector<AdaptiveStudyKind>& adaptiveStudyKinds();
const AdaptiveStudyKind* findAdaptiveStudyKind(std::string_view id);

// --- the pieces the kinds share -------------------------------------------------------------

// The model of a study, and the same model with every default written out.
Result<oscillators::NonlinearNetwork> nonlinearNetworkFromJson(const nlohmann::json& model);
nlohmann::json toJson(const oscillators::NonlinearNetwork& network);
Result<dynamics::IntegrationOptions> solverFromJson(const nlohmann::json& solver);
nlohmann::json toJson(const dynamics::IntegrationOptions& solver);
nlohmann::json toJson(const dynamics::Diagnostics& diagnostics);
nlohmann::json toJson(const dynamics::ConvergenceStudy& study);
// The variables of a state model with their units and roles (no functions).
nlohmann::json toJson(const dynamics::StateModel& model);
// The excitation (prepared) and its normalized form. A number is a constant schedule.
Result<dynamics::Excitation> excitationFromJson(const nlohmann::json& excitation);
nlohmann::json toJson(const dynamics::Excitation& excitation);

}  // namespace resonant::coupling
