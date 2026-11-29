#pragma once

// A documented excitation signal (REQ-CHAT-20261128-123, RES-ADS-006): a carrier whose
// frequency and amplitude follow piecewise-linear schedules, with a continuous phase,
//
//     e(t) = A(t) cos(phi(t)),   dphi/dt = 2 pi f(t),   phi(0) = phase
//
// plus fixed tones and a seeded band of random-phase sinusoids (a reproducible broadband
// component: the same seed gives the same signal, on every platform). Abrupt changes are
// two schedule points a short time apart; an interrupted excitation is an amplitude
// schedule that goes to zero. The schedules hold their first value before their first time
// and their last value after their last.

#include "foundation/Result.h"

#include <cstdint>
#include <vector>

namespace resonant::dynamics {

struct SchedulePoint {
    double time = 0.0, value = 0.0;
};

struct Tone {
    double frequencyHz = 0.0, amplitude = 0.0, phase = 0.0;
};

struct Excitation {
    std::vector<SchedulePoint> frequencyHz;  // the carrier's frequency over time (empty: no carrier)
    std::vector<SchedulePoint> amplitude;    // the carrier's amplitude over time
    double phase = 0.0;                      // rad, at t = 0
    std::vector<Tone> tones;                 // added, constant
    // The broadband component: `noiseLines` sinusoids at frequencies spread evenly over
    // [noiseLowHz, noiseHighHz] with phases drawn from the seed, scaled to the RMS value.
    double noiseRms = 0.0, noiseLowHz = 0.0, noiseHighHz = 0.0;
    int noiseLines = 64;
    std::uint64_t seed = 1;

    Status validate() const;
    // Call once after filling the fields and before value(): the phase at the schedule
    // points and the noise lines.
    Status prepare();
    double value(double t) const;
    double carrierFrequencyHz(double t) const;
    double carrierAmplitude(double t) const;
    bool empty() const { return frequencyHz.empty() && tones.empty() && !(noiseRms > 0.0); }
    // The times at which a schedule has a corner (for integrators: interval ends).
    std::vector<double> corners() const;

    static Excitation harmonic(double frequencyHz, double amplitude, double phase = 0.0);

private:
    std::vector<double> phaseAt_;  // the carrier's phase at each frequency point
    std::vector<Tone> lines_;
};

}  // namespace resonant::dynamics
