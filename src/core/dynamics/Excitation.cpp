#include "dynamics/Excitation.h"

#include <algorithm>
#include <cmath>

namespace resonant::dynamics {

namespace {
constexpr double kPi = 3.14159265358979323846;

double at(const std::vector<SchedulePoint>& s, double t)
{
    if (s.empty())
        return 0.0;
    if (t <= s.front().time)
        return s.front().value;
    if (t >= s.back().time)
        return s.back().value;
    const auto hi = std::upper_bound(s.begin(), s.end(), t, [](double v, const SchedulePoint& p) { return v < p.time; });
    const auto lo = hi - 1;
    return lo->value + (hi->value - lo->value) * (t - lo->time) / (hi->time - lo->time);
}

Status checkSchedule(const std::vector<SchedulePoint>& s, const char* what, bool positive)
{
    for (size_t i = 0; i < s.size(); ++i) {
        if (!std::isfinite(s[i].time) || !std::isfinite(s[i].value) || s[i].value < 0.0 || (positive && !(s[i].value > 0.0)))
            return Status::failure(std::string("the ") + what + " schedule of an excitation has an invalid value");
        if (i > 0 && !(s[i].time > s[i - 1].time))
            return Status::failure(std::string("the times of the ") + what + " schedule of an excitation must increase");
    }
    return Status::success();
}

// SplitMix64: a small generator with a defined sequence, so that a seed means the same
// signal everywhere (std distributions are implementation-defined).
double uniform(std::uint64_t& state)
{
    state += 0x9E3779B97F4A7C15ull;
    std::uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return static_cast<double>(z >> 11) / 9007199254740992.0;
}
}  // namespace

Status Excitation::validate() const
{
    if (Status s = checkSchedule(frequencyHz, "frequency", true); !s)
        return s;
    if (Status s = checkSchedule(amplitude, "amplitude", false); !s)
        return s;
    if (frequencyHz.empty() != amplitude.empty())
        return Status::failure("an excitation's carrier needs both a frequency and an amplitude schedule");
    for (const Tone& t : tones)
        if (!(t.frequencyHz > 0.0) || !std::isfinite(t.frequencyHz + t.amplitude + t.phase))
            return Status::failure("a tone of an excitation needs a positive frequency and finite amplitude and phase");
    if (noiseRms < 0.0 || !std::isfinite(noiseRms))
        return Status::failure("the broadband RMS value of an excitation must not be negative");
    if (noiseRms > 0.0 && (!(noiseLowHz > 0.0) || !(noiseHighHz > noiseLowHz) || noiseLines < 2 || noiseLines > 4096))
        return Status::failure("a broadband component needs a band 0 < low < high and 2 to 4096 lines");
    if (!std::isfinite(phase))
        return Status::failure("the phase of an excitation must be finite");
    return Status::success();
}

Status Excitation::prepare()
{
    if (Status s = validate(); !s)
        return s;
    phaseAt_.assign(frequencyHz.size(), phase);
    // Before the first point the frequency is constant: phi(t) = phase + 2 pi f0 t, so the
    // phase at the first point is phase + 2 pi f0 t0.
    if (!frequencyHz.empty())
        phaseAt_[0] = phase + 2.0 * kPi * frequencyHz[0].value * frequencyHz[0].time;
    for (size_t i = 1; i < frequencyHz.size(); ++i)
        phaseAt_[i] = phaseAt_[i - 1] + 2.0 * kPi * 0.5 * (frequencyHz[i].value + frequencyHz[i - 1].value) * (frequencyHz[i].time - frequencyHz[i - 1].time);
    lines_.clear();
    if (noiseRms > 0.0) {
        std::uint64_t state = seed;
        // N lines of equal amplitude a: RMS = a sqrt(N / 2).
        const double a = noiseRms * std::sqrt(2.0 / noiseLines);
        for (int k = 0; k < noiseLines; ++k) {
            // Line frequencies jittered inside their bins, so that the sum does not repeat with the bin spacing.
            const double bin = (noiseHighHz - noiseLowHz) / noiseLines;
            const double f = noiseLowHz + (k + uniform(state)) * bin;
            lines_.push_back({f, a, 2.0 * kPi * uniform(state)});
        }
    }
    return Status::success();
}

double Excitation::carrierFrequencyHz(double t) const { return at(frequencyHz, t); }
double Excitation::carrierAmplitude(double t) const { return at(amplitude, t); }

double Excitation::value(double t) const
{
    double v = 0.0;
    if (!frequencyHz.empty() && phaseAt_.size() == frequencyHz.size()) {
        double phi;
        if (t <= frequencyHz.front().time) {
            phi = phase + 2.0 * kPi * frequencyHz.front().value * t;
        } else if (t >= frequencyHz.back().time) {
            phi = phaseAt_.back() + 2.0 * kPi * frequencyHz.back().value * (t - frequencyHz.back().time);
        } else {
            const auto hi = std::upper_bound(frequencyHz.begin(), frequencyHz.end(), t, [](double x, const SchedulePoint& p) { return x < p.time; });
            const auto lo = hi - 1;
            const double tau = t - lo->time, slope = (hi->value - lo->value) / (hi->time - lo->time);
            phi = phaseAt_[static_cast<size_t>(lo - frequencyHz.begin())] + 2.0 * kPi * (lo->value * tau + 0.5 * slope * tau * tau);
        }
        v += carrierAmplitude(t) * std::cos(phi);
    }
    for (const Tone& tone : tones)
        v += tone.amplitude * std::cos(2.0 * kPi * tone.frequencyHz * t + tone.phase);
    for (const Tone& line : lines_)
        v += line.amplitude * std::cos(2.0 * kPi * line.frequencyHz * t + line.phase);
    return v;
}

std::vector<double> Excitation::corners() const
{
    std::vector<double> c;
    for (const SchedulePoint& p : frequencyHz)
        c.push_back(p.time);
    for (const SchedulePoint& p : amplitude)
        c.push_back(p.time);
    std::sort(c.begin(), c.end());
    c.erase(std::unique(c.begin(), c.end()), c.end());
    return c;
}

Excitation Excitation::harmonic(double f, double a, double ph)
{
    Excitation e;
    e.frequencyHz = {{0.0, f}};
    e.amplitude = {{0.0, a}};
    e.phase = ph;
    (void)e.prepare();
    return e;
}

}  // namespace resonant::dynamics
