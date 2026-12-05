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
//   {"kind": "study",        "study": "rapn-1" | "papn-1"}   (papn-1 needs the materials)
//   {"kind": "full-wave",    "configuration", "drive", "cellSize", "duration", "sourceHeight", "waveform" (ricker | burst),
//                            "frequency", "cycles", "backend" (cpu | cuda | fastest), "frames", "frameStride", "viscous"}
//
// The Physical Computing Studio's kinds (Prompt 37, REQ-CHAT-20261128-170, RES-PHC-073, RES-PHC-074):
//   {"kind": "program",           "configuration", "frequency"}  the material programming of a configuration, stage by stage
//                                 (electrical control, material state, constitutive response, element parameter) and its limits
//   {"kind": "transfer",          "configuration", "input", "output", "frequencies" | ("from", "to", "points"), "backend", "cellSize"}
//                                 H(omega; q, c): a transfer relationship computed by the configuration's model
//   {"kind": "encode",            "encoding", "values" | "excitation", "sampleRate", "duration"}  input encoding as waveforms
//   {"kind": "material-encoding", "encoding", "values", "samples", "seed", "coverage"}  a material-state encoding's round trip
//   {"kind": "reference",         "operation", "inputs", "frequencies"}  the conventional digital reference of an operation from its
//                                 own parameters (digital, labelled reference; refused where the reference is the network's own)
//   {"kind": "decode",            "encoding", "measured": {"sampleRate", "startTime", "channels": {id: [samples]}}, "label",
//                                 "analysisStart", "delay", "noiseRms", "quantizationStep"}  recorded samples decoded; the data's
//                                 label is stated by the caller and carried by the result
//
// Field-programmable networks, programmable operations and adaptation (Prompt 37, REQ-CHAT-20261128-166, RES-PHC-082..087):
//   {"kind": "programmability",   "device", "frequency"}  what the device's materials can change, computed with ranges
//   {"kind": "operation-profile", "operation", "device"}  the operation's twelve-part profile, what each configuration of the
//                                 device performs (calculated) and the operation's feasibility before optimization
//   {"kind": "switching",         "sequence": [...], "frequencies", "switchEnergyPerCell", "transient", "amplitude", "frequency",
//                                 "input", "output", "tolerance"}  a sequence of configurations: keys and responses checked for
//                                 reproducibility, each switch's cells, energy and transient
//   {"kind": "adaptive",          "configurations": [...], "schedule": [[t, f], ...], "controller" (nearest | none), "sensing"
//                                 (input | output), "input", "output", "amplitude", "duration", "sampleRate", "noiseRms", "seed",
//                                 "window", "controlPeriod", "hysteresis", "dwell", "requireLock", "switchEnergyPerCell",
//                                 "settlingTolerance"}  an adaptive run in time, labelled hybrid with a controller
// "program" also reports the network-response stage (RES-PHC-083).
// Nonlinear physical processing (REQ-CHAT-20261128-169, RES-PHC-088..093):
//   {"kind": "nonlinear-response", "configuration", "input", "output", "levels", "from", "to", "points", "transferFrequency",
//                                 "amplitudes", "linearTolerance", "noiseRms", "noiseTrials", "seed", "sensitivity", "lyapunovPeriods"}
//                                 a nonlinear configuration characterized as a processing system (on the network its materials
//                                 resolve when it is programmed), with the register of nonlinear operations
//
// A design with a material configuration (programmable elements) runs with the project's
// field-programmable materials: an operation through runProgrammedOperation, a benchmark and an
// integrity check with the materials, and the other kinds on the network the materials resolve
// (each result then carries the configurations' material states); without them it is refused.
// Unknown fields are refused. A result repeats its request and the design's content key.

#include "computing/PhysicalComputing.h"

#include <nlohmann/json.hpp>

namespace resonant {
class JobContext;
}
namespace resonant::fpcm {
struct Workspace;
}

namespace resonant::coupling {

inline constexpr const char* kComputingResultFormat = "resonant.physical-computing-result";

nlohmann::json computingRequestCatalog();
// `materials`: the project's field-programmable materials (needed by a design with a material configuration).
Result<nlohmann::json> runComputingRequest(const computing::PhysicalComputingDesign& design, const nlohmann::json& request, JobContext* context = nullptr,
                                           const fpcm::Workspace* materials = nullptr);

}  // namespace resonant::coupling
