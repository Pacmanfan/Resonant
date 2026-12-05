#pragma once

// Physical computation against its digital reference, and its reliability
// (REQ-CHAT-20261128-147, RES-PHC-025..030, ADR-000259): a benchmark of the design runs its
// operations on its configurations and reports, under its stated operating conditions,
//
//   references      which of the four references exist for each operation (analytical, digital,
//                   simulated, experimental) and why not when one does not
//   accuracy        the run's comparison with the reference (absolute, relative, RMS, relative RMS,
//                   amplitude, phase, correlation)
//   noise           the output measured through the design's readout of that channel (its sensors'
//                   noise, quantization, jitter, phase reference) repeated with seeds: the
//                   repeatability, the output SNR, the mean error, the normalized error |y - r| / U
//   robustness      Monte Carlo over the design's uncertainty model (component tolerances, coupling
//                   variation) against the linear estimate from the sensitivities; environmental
//                   variation from the noise model's environment sources over the stated condition span
//   input           the sensitivity of the output to a perturbation of each input
//   capacity        the number of distinguishable output levels for a target error probability, from
//                   the measured (simulated) repeatability, with the decision rule and the error
//                   probability per level: a practical figure, never a Shannon capacity
//   cost            latency (settling, readout window, sensor latency), throughput, energy per
//                   operation inside the stated system boundary (each included component counted
//                   only with a figure and its source; a boundary with a component lacking one is
//                   incomplete and says so), physical size, hardware complexity, calibration burden,
//                   readout overhead, reconfiguration overhead
//   digital         the digital system's latency and energy only when the benchmark states them with
//                   their source and the components they cover, and the physical boundary covers the same
//                   ones (equivalent boundaries); a passive network alone is never compared; otherwise no
//                   speed or energy comparison is made, and the reason is given
//   provenance      for each of the four references, what computes or holds it, with its label
//   integrity       on request, each configuration's numerical integrity (coupling/ComputingIntegrity)
//
// Nothing here claims that a physical computation is faster, cheaper or more accurate: every
// figure is computed from the models or taken from a stated source, and is labelled so.

#include "coupling/ComputingOperations.h"

namespace resonant::fpcm {
struct Workspace;
}

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kBenchmarkFormat = "resonant.computing-benchmark";

struct BenchmarkRequest {
    std::string benchmark;                               // a benchmark of the design
    std::map<std::string, std::vector<double>> inputs;   // the operations' input values
    double sampleRateHz = 8000.0;
    int monteCarloSamples = 0;                           // 0: the uncertainty model's own count
    double targetErrorProbability = 1e-3;                // for the distinguishable levels
    ModelOptions model;
    bool integrity = false;                              // add each configuration's numerical integrity (coupling/ComputingIntegrity)
};

Result<nlohmann::json> runBenchmark(const computing::PhysicalComputingDesign& design, const BenchmarkRequest& request, JobContext* context = nullptr);
// A benchmark of a design with programmed devices (Prompt 37, REQ-CHAT-20261128-168): the material
// configuration is resolved through the materials' workspace first (a frequency-dependent state at the
// benchmark's condition "frequencyHz" only), each row gains its configuration's material state, and a
// configuration whose state has no network there is reported as not run, with the reason.
Result<nlohmann::json> runBenchmark(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace, const BenchmarkRequest& request,
                                    JobContext* context = nullptr);

// The number of levels L that a value spread over `range` can take when its readings have a
// standard deviation `sigma` and each is decided by the nearest level: adjacent levels are
// range / (L - 1) apart and the error probability per reading is 2 (1 - 1/L) Q(spacing / (2 sigma));
// the largest L whose probability stays at or below `target`.
struct DistinguishableLevels {
    int levels = 1;
    double spacing = 0.0, errorProbability = 0.0, bitsPerReading = 0.0;
};
DistinguishableLevels distinguishableLevels(double range, double sigma, double target);

}  // namespace resonant::coupling
