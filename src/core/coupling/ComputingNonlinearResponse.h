#pragma once

// Nonlinear physical processing (Prompt 37, section 8; REQ-CHAT-20261128-169, RES-PHC-088..093):
// the nonlinear networks of Prompt 36 (coupling/ComputingNonlinear: polynomial springs, threshold
// and hysteretic memory, states, loop, basins, chaos) characterized as processing systems on the
// existing nonlinear dynamics (oscillators/NonlinearNetwork, oscillators/NonlinearResponse,
// oscillators/Nonlinear) - nothing here is a new solver:
//
//   frequency response   stepped-sine sweeps up and down at stated drive levels from the rest state
//                        (oscillators::frequencySweep): the first harmonic of the output, its
//                        distortion, the jumps and the hysteresis band, the linear part's response
//                        for comparison; for one coordinate with a cubic spring (a Duffing
//                        resonator) the first harmonic balance - every steady amplitude, the
//                        backbone and the band where three amplitudes exist - as the reference
//   transfer             an amplitude sweep up and down at one frequency: the gain (first harmonic
//                        per unit drive), its departure from the linear gain, the distortion, the
//                        jumps; the linear operating range (the largest drive within a tolerance)
//   modes                on two or more coordinates: the linearized modes about the rest state and,
//                        per level, the response peak nearest each with its shift and the share of
//                        each coordinate in it (amplitude-dependent mode frequencies)
//   coexistence          in the widest hysteresis band, the steady states reached from rest and from
//                        the up sweep's upper state: initial-condition dependence
//   noise                the upper state under seeded force noise, then without it: how often it is
//                        kept (noise tolerance) and the spread of its amplitude (repeatability)
//   sensitivity          the up sweep's peak frequency under +1 % of each polynomial coefficient
//   chaos                the largest Lyapunov exponent under the top level's drive at the transfer's
//                        frequency: deterministic (negative) or chaotic (with its prediction horizon)
//
// The register of nonlinear operations (`nonlinearOperations`) states, for every operation, its
// task, physical implementation, reference and validation, and whether it is implemented,
// characterized only, or not supported and why. Complexity is never offered as a capability.

#include "computing/PhysicalComputing.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

struct NonlinearResponseOptions {
    std::string input, output;          // channels (empty: the first in use)
    std::vector<double> levels;         // drive amplitudes of the frequency sweeps (empty: those whose linearized peak is 5 % and 100 % of the elements' scale sqrt(|k1 / k3|))
    double fromHz = 0.0, toHz = 0.0;    // the sweeps' range (0: 0.6 and 1.6 times the lowest linearized mode)
    int points = 61;
    double transferFrequencyHz = 0.0;   // the amplitude sweep's frequency (0: 1.15 times the lowest linearized mode)
    std::vector<double> amplitudes;     // its drive amplitudes (empty: 24 from 1 % to 300 % of the top level)
    double linearTolerance = 0.05;      // the operating range: |gain / linear gain - 1| and the distortion within it
    double noiseRms = 0.0;              // force noise for the noise test (0: no noise test)
    int noiseTrials = 8;
    std::uint64_t seed = 1;
    bool sensitivity = true;
    double lyapunovPeriods = 200.0;
    int stepsPerPeriod = 100;
    int maximumPeriods = 1500;
};

// A nonlinear configuration (backend mechanical.nonlinear-network) characterized as a processing
// system (format resonant.computing-nonlinear-response).
Result<nlohmann::json> nonlinearResponse(const computing::PhysicalComputingDesign& design, std::string_view configuration,
                                         const NonlinearResponseOptions& options, JobContext* context = nullptr);

// The register of nonlinear operations: implemented, characterized only, or not supported, each
// with its task, physical implementation, reference and validation (or the reason).
nlohmann::json nonlinearOperations();

}  // namespace resonant::coupling
