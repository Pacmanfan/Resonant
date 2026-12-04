#pragma once

// Requests of physical computing as JSON (REQ-CHAT-20261128-149, RES-PHC-038, ADR-000259): one
// entry for the service, the automation API, MCP and the Physical Computing Studio. A request
// names its kind and carries its fields; the design is inline or one stored in the project.
//
//   {"kind": "operation",    "operation", "configuration", "inputs": {rep: [values]}, "frequencies",
//                            "sampleRate", "duration", "output", "sensitivity", "backend", "cellSize"}
//   {"kind": "benchmark",    "benchmark", "inputs", "sampleRate", "monteCarloSamples", "targetErrorProbability", "integrity"}
//   {"kind": "integrity",    "configuration", "frequency", "frequencies", "sampleRate", "settlingTolerance", "maximumDuration", "backend", "cellSize"}
//   {"kind": "compare",      "operation", "configurations": [...], "inputs", "frequencies", "output"}
//   {"kind": "topology",     "configuration"}
//   {"kind": "transition",   "from", "to", "rateLimit", "timeConstant", "holdingPower", "powerPerUnitRate",
//                            "idealized", "channel", "amplitude", "frequency", "tolerance", "output"}
//   {"kind": "characterize", "configuration", "noiseRms", "noiseTrials", "basinGrid", "driveAmplitude",
//                            "driveFrequency", "lyapunovPeriods", "seed"}
//   {"kind": "field",        "configuration", "frequency", "inputs": {channel: [re, im]}, "samples", "margin"}
//   {"kind": "study",        "study": "rapn-1"}
//   {"kind": "full-wave",    "configuration", "drive", "cellSize", "duration", "sourceHeight", "waveform" (ricker | burst),
//                            "frequency", "cycles", "backend" (cpu | cuda | fastest), "frames", "frameStride", "viscous"}
//
// Unknown fields are refused. A result repeats its request and the design's content key.

#include "computing/PhysicalComputing.h"

#include <nlohmann/json.hpp>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

inline constexpr const char* kComputingResultFormat = "resonant.physical-computing-result";

nlohmann::json computingRequestCatalog();
Result<nlohmann::json> runComputingRequest(const computing::PhysicalComputingDesign& design, const nlohmann::json& request, JobContext* context = nullptr);

}  // namespace resonant::coupling
