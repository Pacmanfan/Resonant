#pragma once

// Computational operations performed by physical networks (REQ-CHAT-20261128-145,
// RES-PHC-017..020, ADR-000259): an operation of the task runs on a configuration end to end -
// the inputs are encoded, the configuration's model (a backend on an existing solver) computes
// the physical response, the outputs are read and decoded, the digital reference computes what
// the operation should give, and the two are compared. The physical part and the digital part
// carry their own computation records; the comparison says what the configuration realizes.
//
//   weighted-combination,     the encoded inputs excite their channels together; the output is
//   interference-combination, the combined field (or response) at the output channel. A run with
//   cancellation              each input alone gives the physical weights the configuration realizes;
//                             the output decoded on the first input's scale is compared with
//                             sum w_i v_i (combination) or with zero residual (cancellation: the
//                             suppression in dB). The intensity of the combination is that of the
//                             combined field, shown against the sum of the parts' intensities.
//   frequency-selective-filter the transfer function over a frequency grid: centre, -3 dB edges,
//                             bandwidth, stop-band attenuation, phase at the centre, against the
//                             second-order band-pass of the requested centre and bandwidth; a test
//                             signal through the network (time domain) against the digital
//                             band-pass filter of the same signal.
//   band-separation           each output's response at each band centre (the separation matrix,
//                             crosstalk in dB) and the band energies of each output in time.
//   linear-transform          the transfer matrix the network realizes, kept apart from the same
//                             matrix applied numerically to the inputs.
//   delay, phase-shift        the group delay and phase of the realized transfer at the frequency.
//   convolution               the network's response in time to a signal against the digital
//                             convolution of the signal with the network's impulse response (an
//                             LTI network convolves its input with its own impulse response; the
//                             kernel is the network's, never an arbitrary one).
//   correlation               the digital correlation of measured outputs: a hybrid computation
//                             (digital analysis of physical measurements), never a physical correlator.
//   feature-extraction        peak frequencies, resonance amplitudes, phase relations and channel
//                             ratios at the peaks, decay constants and modal participation, band
//                             energies; the transfer samples they come from are kept, and the peaks
//                             found in the response are checked against the model's eigenvalues.
//
// Every run reports the energy balance of the physical part and, when asked, the normalized
// sensitivity of its headline result to each physical parameter (+1 %).

#include "coupling/ComputingBackends.h"

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kComputingRunFormat = "resonant.computing-run";

struct OperationRequest {
    std::string operation, configuration;
    std::map<std::string, std::vector<double>> inputs;  // representation id -> values (signals: samples)
    std::vector<double> frequenciesHz;                  // where transfer-type operations look (empty: a grid around the operation's frequencies)
    double sampleRateHz = 8000.0;
    double duration = 0.0;                              // s of time-domain signals (0: chosen from the network's decay)
    std::string outputChannel;                          // the output read (empty: the configuration's first)
    bool sensitivity = false;                           // the +1 % parameter sensitivities of the headline result
    bool timeDomain = true;                             // filters: also send test tones through the network in time
    ModelOptions model;
};

Result<nlohmann::json> runComputingOperation(const computing::PhysicalComputingDesign& design, const OperationRequest& request,
                                             JobContext* context = nullptr);

// Which operation kinds a backend executes (the catalog's "operations" of the backend that this
// file implements); a kind not listed is refused when run.
const std::vector<std::string>& executedOperations(std::string_view backend);

}  // namespace resonant::coupling
