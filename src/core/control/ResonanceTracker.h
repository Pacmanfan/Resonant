#pragma once

// Resonance tracking from sampled signals (REQ-CHAT-20261128-126, RES-ADS-012..014,
// ADR-000244). A tracker consumes a response signal (and, for two of its methods, the
// excitation) window by window and reports, per update, a frequency estimate with its
// uncertainty, the signal quality, the latency and whether it is locked.
//
// What is estimated depends on the method, and the estimate says which:
//
//   spectral-peak   the frequency the RESPONSE oscillates at (the maximum of the
//                   periodogram of the window, refined to the least-squares tone). Under a
//                   single-tone drive this is the excitation frequency, not the system's
//                   resonance. Uncertainty: the Cramer-Rao bound of a tone in white noise,
//                   sigma_f = (fs / 2 pi) sqrt(12 / (eta N (N^2 - 1))), eta = A^2 / (2 sigma^2).
//   phase           the system's NATURAL frequency from the phase lag phi of the response
//                   behind the excitation at the drive frequency f, for a single linear
//                   mode with a known damping ratio zeta:
//                       f0 = f (zeta cot(phi) + sqrt(zeta^2 cot^2(phi) + 1))
//                   (phi = 90 degrees at f = f0 for a displacement response).
//   response-fit    the NATURAL frequency as the centre of a Lorentzian fitted to |H1|^2,
//                   the transfer function from excitation to response estimated by Welch's
//                   method over the window. Needs an excitation whose spectrum covers the
//                   resonance (broadband); refused otherwise.
//   ring-down       the NATURAL (damped) frequency of the free decay in the window, by the
//                   matrix pencil method. Needs the excitation to be off.
//
// An estimate is invalid, with the reason, when the window does not support it: too few
// cycles, a signal-to-noise ratio below the limit, an excitation that does not cover the
// resonance, a phase outside the model's range. The confidence is an indicator in [0, 1]
// built from the signal-to-noise ratio, the cycles in the window and the presence of a
// second component; it is not a probability. The uncertainty is the quantitative statement.

#include "foundation/Result.h"

#include <functional>
#include <string>
#include <vector>

namespace resonant::control {

enum class TrackingMethod { SpectralPeak, Phase, ResponseFit, RingDown };
std::string_view toString(TrackingMethod method);
Result<TrackingMethod> trackingMethodFromString(std::string_view name);

// The quantity of the response signal (the phase method's reference: a displacement lags
// the force by 90 degrees at resonance, a velocity is in phase, an acceleration leads).
enum class ResponseQuantity { Displacement, Velocity, Acceleration };

struct TrackerOptions {
    TrackingMethod method = TrackingMethod::SpectralPeak;
    double sampleRateHz = 0.0;
    double windowSeconds = 0.0;      // the observation each estimate uses
    double updateSeconds = 0.0;      // the time between estimates (0: half a window)
    double minHz = 0.0, maxHz = 0.0; // the band searched
    double minimumSnrDb = 6.0;       // below: invalid
    double minimumCycles = 8.0;      // of the estimated frequency in the window; below: invalid
    double processingSeconds = 0.0;  // modelled computation time, added to the latency
    double dampingRatio = 0.0;       // phase method: the mode's damping ratio (> 0)
    ResponseQuantity quantity = ResponseQuantity::Displacement;  // phase method
    double lockToleranceHz = 0.0;    // a change between updates above this breaks the lock (0: 2 % of the estimate)
    int lockCount = 3;               // consecutive consistent estimates needed to lock
    Status validate() const;
};

enum class LockState { Invalid, Acquiring, Locked, Lost };
std::string_view toString(LockState state);

struct TrackerEstimate {
    double time = 0.0;           // when the estimate is available: the window's end plus the processing time
    double observedTime = 0.0;   // the time it refers to: the window's centre
    double latency = 0.0;        // time - observedTime
    bool valid = false;
    double frequencyHz = 0.0;    // meaningful when valid
    double uncertaintyHz = 0.0;  // one standard deviation
    double confidence = 0.0;     // indicator in [0, 1]
    double snrDb = 0.0;          // of the component used (response-fit: from the coherence)
    double signalRms = 0.0;      // of the response in the window
    double driftHzPerSecond = 0.0;  // slope through the last valid estimates (0 until two exist)
    double secondaryHz = 0.0;    // spectral-peak: another component of at least half the amplitude (0: none)
    LockState state = LockState::Invalid;
    std::string quantity;        // "response frequency" or "natural frequency"
    std::string reason;          // why it is invalid, or why the lock was lost
};

class ResonanceTracker {
public:
    static Result<ResonanceTracker> create(const TrackerOptions& options);
    // Appends samples (the excitation may be empty for spectral-peak and ring-down, and must
    // have the response's length otherwise) and returns the estimates that became available.
    Result<std::vector<TrackerEstimate>> push(const std::vector<double>& response, const std::vector<double>& excitation = {});
    const TrackerOptions& options() const { return o_; }
    double updateRateHz() const;

private:
    explicit ResonanceTracker(const TrackerOptions& options);
    TrackerEstimate analyse(double windowStart) const;
    void decide(TrackerEstimate& e);
    TrackerOptions o_;
    size_t window_ = 0, hop_ = 0;
    std::vector<double> response_, excitation_;
    double consumed_ = 0.0;  // the time of response_[0]
    std::vector<TrackerEstimate> recent_;  // valid ones, for drift and lock
    int consistent_ = 0;
    bool locked_ = false;
};

// The whole record at once.
Result<std::vector<TrackerEstimate>> trackRecord(const TrackerOptions& options, const std::vector<double>& response, const std::vector<double>& excitation = {});

struct TrackingSummary {
    size_t updates = 0, valid = 0, locked = 0;
    double updateRateHz = 0.0;
    double meanLatency = 0.0;
    double timeToLock = -1.0;        // the first locked estimate's time (-1: never)
    int lossOfLockEvents = 0;
    double meanUncertaintyHz = 0.0;  // over the valid estimates
    // Against a known truth (a simulation), over the valid estimates; NaN without one.
    double rmsErrorHz = 0.0, maximumErrorHz = 0.0;
    double coverage = 0.0;           // the fraction whose error is within two standard deviations
};
// `truthHz(t)` is the true value of the tracked quantity at the time t (the estimates'
// observedTime); pass none when it is not known (a measurement).
TrackingSummary summarize(const std::vector<TrackerEstimate>& estimates, const std::function<double(double)>& truthHz = {});

// The Cramer-Rao bound used for the spectral-peak uncertainty (Hz, one standard deviation).
double toneFrequencyBound(double sampleRateHz, size_t samples, double snrLinear);

}  // namespace resonant::control
