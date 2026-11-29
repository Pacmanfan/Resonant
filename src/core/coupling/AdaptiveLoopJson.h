#pragma once

// JSON forms of the adaptive plant, the tuning loop, the run options and the record
// (REQ-CHAT-20261128-128), shared by the study kinds and the optimization adapter. Every
// reader refuses unknown fields; every writer writes every default.

#include "coupling/AdaptiveLoop.h"

#include <nlohmann/json.hpp>

namespace resonant::coupling {

Result<AdaptivePlant> adaptivePlantFromJson(const nlohmann::json& plant);
nlohmann::json toJson(const AdaptivePlant& plant);
Result<TuningLoop> tuningLoopFromJson(const nlohmann::json& loop, const AdaptivePlant& plant);
nlohmann::json toJson(const TuningLoop& loop, const AdaptivePlant& plant);
// {"baseAcceleration": <excitation>, "stiffnessDrift": [[t, N/m], ...]}, "duration", "samples", "boundary"
Result<AdaptiveRunOptions> adaptiveRunOptionsFromJson(const nlohmann::json& environment, const nlohmann::json& study);
nlohmann::json environmentToJson(const AdaptiveRunOptions& options);
nlohmann::json toJson(const EnergyBoundary& boundary);
// The series, events, log, energy terms and metrics of a run.
nlohmann::json toJson(const AdaptiveRecord& record, const AdaptivePlant& plant, const TuningLoop& loop, const AdaptiveRunOptions& options);

}  // namespace resonant::coupling
