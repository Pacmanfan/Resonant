#pragma once

// Digital references of the computational operations (REQ-CHAT-20261128-145, RES-PHC-017,
// ADR-000259): what each operation should give, computed conventionally from the encoded inputs.
// These are the "digital" class of RES-PHC-004: they predict a physical computation; they never
// stand in for one. Error metrics between a physical (measured or simulated) output and its
// reference are here too; REQ-CHAT-20261128-147 builds the benchmark on them.

#include "foundation/Result.h"

#include <complex>
#include <string>
#include <vector>

namespace resonant::computing {

inline constexpr const char* kReferencesVersion = "1";

using Complex = std::complex<double>;

// sum_i w_i x_i.
Complex weightedSum(const std::vector<Complex>& weights, const std::vector<Complex>& inputs);
// The intensity of a coherent combination is that of the combined field |sum U_i|^2, not the sum
// of the parts' intensities sum |U_i|^2: both, so that the difference (the interference term) is shown.
struct Superposition {
    Complex combined;
    double combinedSquare = 0.0;   // |sum U_i|^2
    double sumOfSquares = 0.0;     // sum |U_i|^2
    double interferenceTerm = 0.0; // the difference: 2 sum_{i<j} Re(U_i conj U_j)
};
Superposition superpose(const std::vector<Complex>& parts);

// The analytical second-order band-pass of a centre f0 and a -3 dB bandwidth B:
//   H(f) = j f B / (f0^2 - f^2 + j f B),  |H(f0)| = 1.
Complex secondOrderBandPass(double f, double f0, double bandwidth);
// Its digital form (the bilinear transform with prewarping at f0, a biquad) applied to a signal.
std::vector<double> bandPassFilter(const std::vector<double>& x, double sampleRateHz, double f0, double bandwidth);
// The energy of a signal in a band (a rectangular band of the DFT, f0 +- B/2), J per unit of the signal squared times s.
double bandEnergy(const std::vector<double>& x, double sampleRateHz, double f0, double bandwidth);
// Linear convolution y = h * x (full length nx + nh - 1, scaled by 1/fs: a continuous-time
// convolution integral sampled), and the plain discrete sum when `integral` is false.
std::vector<double> convolve(const std::vector<double>& x, const std::vector<double>& h, double sampleRateHz, bool integral = true);
// The cross-correlation r(k) = sum_n a(n) b(n + k) for lags -maxLag..maxLag, and the lag of its largest value (s).
struct Correlation {
    std::vector<double> lags, values;
    double peakLag = 0.0;
};
Correlation correlate(const std::vector<double>& a, const std::vector<double>& b, double sampleRateHz, double maximumLag);

// Error metrics of an output against its reference (catalog section "metrics").
struct ErrorMetrics {
    double absoluteError = 0.0;   // max |y - r|
    double relativeError = 0.0;   // max |y - r| / max |r|
    double rmsError = 0.0;        // sqrt(mean |y - r|^2)
    double relativeRms = 0.0;     // sqrt(sum |y - r|^2 / sum |r|^2)
    double amplitudeError = 0.0;  // largest | |y| / |r| - 1 | (complex outputs; 0 for real)
    double phaseError = 0.0;      // largest |arg(y / r)| (complex outputs; 0 for real)
    double correlation = 0.0;     // Pearson correlation of the real parts
    size_t count = 0;
};
ErrorMetrics compare(const std::vector<Complex>& output, const std::vector<Complex>& reference);
ErrorMetrics compare(const std::vector<double>& output, const std::vector<double>& reference);

}  // namespace resonant::computing
