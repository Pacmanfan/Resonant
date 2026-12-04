#pragma once

// Field-programmable computational networks and programmable operations (Prompt 37, sections 5
// and 10; REQ-CHAT-20261128-166, RES-PHC-082..086, ADR-000314). Everything is computed through the
// existing stages - the material stage of a cell and the programmed elements
// (coupling/ComputingMaterialState, coupling/ComputingProgrammable), the backends' models, modes and
// transfers (coupling/ComputingBackends), the operation library and the transition model
// (coupling/ComputingOperations, coupling/ComputingTopology). No parameter is assigned: a range is the
// element parameter of a temporary configuration programmed with a state the materials can take.
//
//   programmableChanges     which of the ten changes of section 5 the device's materials produce,
//                           how and over which range (local stiffness, effective stiffness through
//                           electromechanical coupling, the effective coupling of the shunted element,
//                           damping, resonant frequencies, wave impedance, coupling paths, boundary
//                           conditions), and which they do not (anisotropy, orientation).
//   networkResponseStage    the last stage of control -> state -> constitutive -> element -> network:
//                           the resolved network's modes and each input-output pair's largest response.
//   classifyResponse        what a transfer magnitude does, from its asymptotic slopes at the ends of
//                           its grid: low-pass, band-pass, high-pass, band-stop or flat, with the
//                           largest response and its -3 dB band - a calculated outcome, not a label.
//   operationProfile        an operation on a device: task, mechanism, material family, structure,
//                           encodings, control variables, operating range, measurement, decoder,
//                           reference, fidelity, limitations; what every configuration of the device
//                           performs; the feasibility of the operation before any optimization.
//   switchConfigurations    a sequence of configurations programmed step by step: keys, states and
//                           responses checked for reproducibility, each switch's cells, stated energy,
//                           the material's transition and, on a mechanical network, its transient.

#include "computing/PhysicalComputing.h"
#include "coupling/ComputingBackends.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

// What the device's programmable elements can change (format resonant.computing-programmability).
// frequencyHz: where the resistive shunt's damping is evaluated (0: the device's lowest mode with its
// elements short-circuited). A device without programmable elements changes nothing, and says so.
Result<nlohmann::json> programmableChanges(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                           std::string_view device, double frequencyHz = 0.0);

// The network-response stage of a configuration: the network its material state resolves (at
// frequencyHz when the state is frequency dependent), its modes and, for every input and output in
// use, the frequency and magnitude of the largest response.
Result<nlohmann::json> networkResponseStage(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* workspace,
                                            std::string_view configuration, double frequencyHz = 0.0);

// The frequency and magnitude of the largest |H(output, input)| of a lumped model, searched between a
// quarter of its lowest and four times its highest mode and refined twice.
struct ResponsePeak {
    double frequencyHz = 0.0, magnitude = 0.0;
};
Result<ResponsePeak> largestResponse(const ComputingModel& model, size_t output, size_t input);

// The class of a transfer magnitude on an increasing, logarithmically spread grid that extends well
// beyond the response's features at both ends.
nlohmann::json classifyResponse(const std::vector<double>& frequenciesHz, const std::vector<std::complex<double>>& values);

// The profile and feasibility of an operation of the task on a device (format
// resonant.computing-operation-profile). The workspace is needed when the device is programmed.
Result<nlohmann::json> operationProfile(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* workspace,
                                        std::string_view operation, std::string_view device, JobContext* context = nullptr);

struct SwitchingOptions {
    std::vector<double> frequenciesHz;    // where each step's transfer is compared (empty: each step's modes)
    double switchEnergyPerCell = 0.0;     // J, stated: the switch is not modelled
    bool transient = true;                // a mechanical network's transient at each switch
    double amplitude = 1.0;               // the operating drive during a transient (peak, the input's unit)
    double frequencyHz = 0.0;             // its frequency (0: the target's first mode)
    std::string input, output;            // channels (empty: the first in use)
    double tolerance = 0.02;              // the settling band, relative
};

// Programs a sequence of configurations of one device (format resonant.computing-switching).
Result<nlohmann::json> switchConfigurations(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* workspace,
                                            const std::vector<std::string>& sequence, const SwitchingOptions& options = {},
                                            JobContext* context = nullptr);

// The cells of a device's programmable regions whose material-state setting differs between two
// configurations of it (region id -> cell indices).
std::map<std::string, std::vector<int>> switchedCells(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                                      std::string_view from, std::string_view to);

}  // namespace resonant::coupling
