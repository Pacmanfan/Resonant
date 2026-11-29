#include "control/ResonanceTracker.h"

#include "dsp/Resonance.h"
#include "dsp/SpectralEstimation.h"
#include "dsp/Spectrum.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>

namespace resonant::control {

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Tone {
    std::complex<double> amplitude;  // x ~ Re(amplitude e^{j 2 pi f t})
    double residualVariance = 0.0;
    double power = 0.0;              // the energy of x the fitted tone explains
};

// The least-squares tone at a frequency (cos and sin columns; the mean is removed by the caller).
Tone toneAt(const std::vector<double>& x, double dt, double f)
{
    const size_t n = x.size();
    double cc = 0.0, ss = 0.0, cs = 0.0, xc = 0.0, xs = 0.0, mc = 0.0, ms = 0.0;
    const double w = 2.0 * kPi * f * dt;
    for (size_t i = 0; i < n; ++i) {
        const double c = std::cos(w * static_cast<double>(i)), s = std::sin(w * static_cast<double>(i));
        cc += c * c;
        ss += s * s;
        cs += c * s;
        xc += x[i] * c;
        xs += x[i] * s;
    }
    // The columns without their means: a constant offset of the signal is part of the model
    // (the caller removes the signal's mean, which is then exact, not an approximation).
    {
        double sc = 0.0, sn = 0.0;
        for (size_t i = 0; i < n; ++i) {
            sc += std::cos(w * static_cast<double>(i));
            sn += std::sin(w * static_cast<double>(i));
        }
        cc -= sc * sc / static_cast<double>(n);
        ss -= sn * sn / static_cast<double>(n);
        cs -= sc * sn / static_cast<double>(n);
        mc = sc / static_cast<double>(n);
        ms = sn / static_cast<double>(n);
    }
    Tone t;
    const double det = cc * ss - cs * cs;
    if (std::abs(det) < 1e-12 * cc * ss || n < 3)
        return t;
    const double a = (xc * ss - xs * cs) / det, b = (xs * cc - xc * cs) / det;  // x ~ a cos + b sin
    // The energy the fitted tone explains: maximizing it over the frequency is the
    // least-squares (maximum-likelihood) estimate for a real sinusoid, without the bias the
    // periodogram of a short record has from the mirror component at -f.
    t.power = a * xc + b * xs;
    t.amplitude = std::complex<double>(a, -b);
    double r2 = 0.0;
    for (size_t i = 0; i < n; ++i) {
        const double r = x[i] - a * (std::cos(w * static_cast<double>(i)) - mc) - b * (std::sin(w * static_cast<double>(i)) - ms);
        r2 += r * r;
    }
    t.residualVariance = r2 / static_cast<double>(n > 4 ? n - 4 : 1);  // amplitude, phase, frequency and offset were fitted
    return t;
}

struct PeakEstimate {
    bool found = false;
    double frequencyHz = 0.0;
    Tone tone;
    double secondaryHz = 0.0;
};

// The strongest component in the band: the periodogram's maximum, refined by a golden-section
// search of the tone power (the maximum-likelihood frequency of one tone in white noise).
PeakEstimate strongestTone(const std::vector<double>& x, double dt, double minHz, double maxHz)
{
    PeakEstimate p;
    const dsp::Spectrum s = dsp::computeSpectrum(x, dt, dsp::Window::Rectangular, 4);
    size_t best = 0;
    double bestMagnitude = 0.0;
    for (size_t k = 1; k + 1 < s.frequencyHz.size(); ++k) {
        if (s.frequencyHz[k] < minHz || s.frequencyHz[k] > maxHz)
            continue;
        const double m = std::abs(s.amplitude[k]);
        if (m > bestMagnitude) {
            bestMagnitude = m;
            best = k;
        }
    }
    if (!(bestMagnitude > 0.0))
        return p;
    double lo = std::max(minHz, s.frequencyHz[best] - s.binSpacingHz), hi = std::min(maxHz, s.frequencyHz[best] + s.binSpacingHz);
    const double g = 0.5 * (std::sqrt(5.0) - 1.0);
    double a = hi - g * (hi - lo), b = lo + g * (hi - lo);
    double pa = toneAt(x, dt, a).power, pb = toneAt(x, dt, b).power;
    for (int it = 0; it < 48 && hi - lo > 1e-12 * std::max(1.0, hi); ++it) {
        if (pa > pb) {
            hi = b;
            b = a;
            pb = pa;
            a = hi - g * (hi - lo);
            pa = toneAt(x, dt, a).power;
        } else {
            lo = a;
            a = b;
            pa = pb;
            b = lo + g * (hi - lo);
            pb = toneAt(x, dt, b).power;
        }
    }
    p.found = true;
    p.frequencyHz = 0.5 * (lo + hi);
    p.tone = toneAt(x, dt, p.frequencyHz);
    // A second component: a local maximum of at least half the magnitude, more than the
    // resolution (1 / T) away from the first.
    for (size_t k = 1; k + 1 < s.frequencyHz.size(); ++k) {
        const double f = s.frequencyHz[k], m = std::abs(s.amplitude[k]);
        if (f < minHz || f > maxHz || std::abs(f - p.frequencyHz) < 1.5 * s.resolutionHz)
            continue;
        if (m >= 0.5 * bestMagnitude && m >= std::abs(s.amplitude[k - 1]) && m >= std::abs(s.amplitude[k + 1])) {
            p.secondaryHz = f;
            break;
        }
    }
    return p;
}

double decibels(double ratio)
{
    return ratio > 0.0 ? 10.0 * std::log10(ratio) : -std::numeric_limits<double>::infinity();
}

double rmsOf(const std::vector<double>& x)
{
    double s = 0.0;
    for (double v : x)
        s += v * v;
    return x.empty() ? 0.0 : std::sqrt(s / static_cast<double>(x.size()));
}

std::vector<double> withoutMean(std::vector<double> x)
{
    double m = 0.0;
    for (double v : x)
        m += v;
    m /= static_cast<double>(std::max<size_t>(1, x.size()));
    for (double& v : x)
        v -= m;
    return x;
}

double clamp01(double v)
{
    return std::clamp(v, 0.0, 1.0);
}

// f0 of a single mode from the drive frequency and the displacement's phase lag.
double naturalFromPhase(double f, double phi, double zeta)
{
    const double cot = std::cos(phi) / std::sin(phi);
    return f * (zeta * cot + std::sqrt(zeta * zeta * cot * cot + 1.0));
}

}  // namespace

std::string_view toString(TrackingMethod m)
{
    switch (m) {
    case TrackingMethod::SpectralPeak: return "spectral-peak";
    case TrackingMethod::Phase: return "phase";
    case TrackingMethod::ResponseFit: return "response-fit";
    case TrackingMethod::RingDown: return "ring-down";
    }
    return "spectral-peak";
}

Result<TrackingMethod> trackingMethodFromString(std::string_view name)
{
    for (TrackingMethod m : {TrackingMethod::SpectralPeak, TrackingMethod::Phase, TrackingMethod::ResponseFit, TrackingMethod::RingDown})
        if (toString(m) == name)
            return m;
    return Result<TrackingMethod>::failure("unknown tracking method '" + std::string(name) + "' (spectral-peak, phase, response-fit, ring-down)");
}

std::string_view toString(LockState s)
{
    switch (s) {
    case LockState::Invalid: return "invalid";
    case LockState::Acquiring: return "acquiring";
    case LockState::Locked: return "locked";
    case LockState::Lost: return "lost";
    }
    return "invalid";
}

double toneFrequencyBound(double fs, size_t n, double snr)
{
    if (!(snr > 0.0) || n < 3)
        return std::numeric_limits<double>::infinity();
    const double N = static_cast<double>(n);
    return fs / (2.0 * kPi) * std::sqrt(12.0 / (snr * N * (N * N - 1.0)));
}

Status TrackerOptions::validate() const
{
    if (!(sampleRateHz > 0.0) || !(windowSeconds > 0.0) || updateSeconds < 0.0 || !std::isfinite(sampleRateHz + windowSeconds + updateSeconds))
        return Status::failure("a tracker needs a positive sample rate and window length and a non-negative update interval");
    if (!(minHz > 0.0) || !(maxHz > minHz))
        return Status::failure("a tracker needs a band 0 < minHz < maxHz");
    if (maxHz >= 0.5 * sampleRateHz)
        return Status::failure("the tracker's band reaches the Nyquist frequency: sample faster or lower maxHz");
    if (windowSeconds * sampleRateHz < 16.0)
        return Status::failure("the tracker's window holds fewer than 16 samples");
    if (windowSeconds * minHz < 2.0)
        return Status::failure("the tracker's window holds fewer than two periods of the band's lowest frequency");
    if (!(minimumCycles >= 2.0) || processingSeconds < 0.0 || lockToleranceHz < 0.0 || lockCount < 1)
        return Status::failure("a tracker needs at least two cycles, a non-negative processing time and lock tolerance, and a lock count of at least one");
    if (method == TrackingMethod::Phase && !(dampingRatio > 0.0 && dampingRatio < 1.0))
        return Status::failure("the phase method needs the mode's damping ratio (0 < zeta < 1): without it a phase does not give a frequency");
    return Status::success();
}

ResonanceTracker::ResonanceTracker(const TrackerOptions& o) : o_(o)
{
    window_ = static_cast<size_t>(std::llround(o.windowSeconds * o.sampleRateHz));
    const double update = o.updateSeconds > 0.0 ? o.updateSeconds : 0.5 * o.windowSeconds;
    hop_ = std::max<size_t>(1, static_cast<size_t>(std::llround(update * o.sampleRateHz)));
}

Result<ResonanceTracker> ResonanceTracker::create(const TrackerOptions& o)
{
    if (Status s = o.validate(); !s)
        return Result<ResonanceTracker>::failure(s.message());
    return ResonanceTracker(o);
}

double ResonanceTracker::updateRateHz() const
{
    return o_.sampleRateHz / static_cast<double>(hop_);
}

TrackerEstimate ResonanceTracker::analyse(double windowStart) const
{
    const double dt = 1.0 / o_.sampleRateHz, T = static_cast<double>(window_) * dt;
    TrackerEstimate e;
    e.observedTime = windowStart + 0.5 * T;
    e.time = windowStart + T + o_.processingSeconds;
    e.latency = e.time - e.observedTime;
    const std::vector<double> x = withoutMean(std::vector<double>(response_.begin(), response_.begin() + static_cast<long>(window_)));
    std::vector<double> u;
    if (!excitation_.empty())
        u = withoutMean(std::vector<double>(excitation_.begin(), excitation_.begin() + static_cast<long>(window_)));
    e.signalRms = rmsOf(x);
    const auto invalid = [&](std::string reason) {
        e.valid = false;
        e.reason = std::move(reason);
        return e;
    };
    const auto quality = [&](double snrLinear, double f) {
        e.snrDb = decibels(snrLinear);
        e.confidence = clamp01((e.snrDb - o_.minimumSnrDb) / 20.0) * clamp01(f * T / (2.0 * o_.minimumCycles)) * (e.secondaryHz > 0.0 ? 0.5 : 1.0);
    };
    if (!(e.signalRms > 0.0))
        return invalid("the response is zero in this window");

    switch (o_.method) {
    case TrackingMethod::SpectralPeak: {
        e.quantity = "response frequency";
        const PeakEstimate p = strongestTone(x, dt, o_.minHz, o_.maxHz);
        if (!p.found)
            return invalid("no component in the band");
        const double a2 = std::norm(p.tone.amplitude);
        double residual = p.tone.residualVariance, interference = 0.0;
        e.frequencyHz = p.frequencyHz;
        e.secondaryHz = p.secondaryHz;
        if (p.secondaryHz > 0.0) {
            // A second component is not noise: it is taken out of the residual before the
            // signal-to-noise ratio is formed, and its leakage into the first enters the
            // uncertainty as (a2 / a1) / (pi^2 |df| T^2), the slope a rectangular window's
            // sidelobe of the neighbour adds at the peak, to first order.
            std::vector<double> rest(x.size());
            const double w = 2.0 * kPi * p.frequencyHz * dt;
            for (size_t i = 0; i < x.size(); ++i)
                rest[i] = x[i] - (p.tone.amplitude * std::polar(1.0, w * static_cast<double>(i))).real();
            const PeakEstimate second = strongestTone(withoutMean(rest), dt, std::max(o_.minHz, p.secondaryHz - 2.0 / T), std::min(o_.maxHz, p.secondaryHz + 2.0 / T));
            if (second.found) {
                e.secondaryHz = second.frequencyHz;
                residual = second.tone.residualVariance;
                interference = std::abs(second.tone.amplitude) / std::sqrt(a2) / (kPi * kPi * std::abs(second.frequencyHz - p.frequencyHz) * T * T);
            }
        }
        const double snr = residual > 0.0 ? 0.5 * a2 / residual : 1e30;
        quality(snr, p.frequencyHz);
        if (e.snrDb < o_.minimumSnrDb)
            return invalid("the signal-to-noise ratio (" + std::to_string(e.snrDb) + " dB) is below the limit: the window holds no component that stands out");
        if (p.frequencyHz * T < o_.minimumCycles)
            return invalid("the window holds fewer cycles of the component than required");
        e.uncertaintyHz = std::hypot(toneFrequencyBound(o_.sampleRateHz, window_, snr), interference);
        e.valid = true;
        return e;
    }
    case TrackingMethod::Phase: {
        e.quantity = "natural frequency";
        if (u.empty() || !(rmsOf(u) > 0.0))
            return invalid("the phase method needs the excitation signal, and it is absent or zero in this window");
        const PeakEstimate drive = strongestTone(u, dt, o_.minHz, o_.maxHz);
        if (!drive.found)
            return invalid("no excitation component in the band");
        const double driveSnr = drive.tone.residualVariance > 0.0 ? 0.5 * std::norm(drive.tone.amplitude) / drive.tone.residualVariance : 1e30;
        if (decibels(driveSnr) < o_.minimumSnrDb)
            return invalid("the excitation is not a tone in this window (its strongest component does not stand out): the phase method needs a single-frequency drive");
        const Tone r = toneAt(x, dt, drive.frequencyHz);
        const double snr = r.residualVariance > 0.0 ? 0.5 * std::norm(r.amplitude) / r.residualVariance : 1e30;
        quality(snr, drive.frequencyHz);
        if (e.snrDb < o_.minimumSnrDb)
            return invalid("the response at the drive frequency is below the signal-to-noise limit");
        if (drive.frequencyHz * T < o_.minimumCycles)
            return invalid("the window holds fewer cycles of the drive than required");
        // The lag of the displacement behind the force; a velocity leads the displacement by 90 degrees, an acceleration by 180.
        double phi = std::arg(drive.tone.amplitude) - std::arg(r.amplitude);
        phi += o_.quantity == ResponseQuantity::Velocity ? 0.5 * kPi : o_.quantity == ResponseQuantity::Acceleration ? kPi : 0.0;
        phi = std::remainder(phi, 2.0 * kPi);
        if (!(phi > 0.0 && phi < kPi) || std::sin(phi) < 0.05)
            return invalid("the phase lag (" + std::to_string(phi) + " rad) is outside the range a single damped mode gives (0 to pi, away from both ends): "
                           "the drive is far from the resonance, or the response is not a single mode's");
        e.frequencyHz = naturalFromPhase(drive.frequencyHz, phi, o_.dampingRatio);
        // The phase of a least-squares tone has the variance 1 / (eta N); the drive's own
        // frequency uncertainty adds directly.
        const double sigmaPhi = std::sqrt(1.0 / (snr * static_cast<double>(window_)) + 1.0 / (driveSnr * static_cast<double>(window_)));
        const double h = 1e-4;
        const double slope = (naturalFromPhase(drive.frequencyHz, std::min(phi + h, kPi - 1e-6), o_.dampingRatio) -
                              naturalFromPhase(drive.frequencyHz, std::max(phi - h, 1e-6), o_.dampingRatio)) / (2.0 * h);
        e.uncertaintyHz = std::hypot(slope * sigmaPhi, toneFrequencyBound(o_.sampleRateHz, window_, driveSnr) * e.frequencyHz / drive.frequencyHz);
        if (e.frequencyHz < o_.minHz || e.frequencyHz > o_.maxHz)
            return invalid("the natural frequency the phase implies (" + std::to_string(e.frequencyHz) + " Hz) lies outside the band");
        e.valid = true;
        return e;
    }
    case TrackingMethod::ResponseFit: {
        e.quantity = "natural frequency";
        if (u.empty() || !(rmsOf(u) > 0.0))
            return invalid("the response-fit method needs the excitation signal, and it is absent or zero in this window");
        dsp::WelchSettings w;
        // Segments of up to a third of the window (a power of two): a handful of averages, and
        // the finest frequency spacing the window allows for the fit.
        size_t segment = 16;
        while (segment * 2 <= window_ / 3)
            segment *= 2;
        w.segmentLength = segment;
        w.overlap = 0.5;
        w.removeMean = true;
        auto h = dsp::estimateTransferFunction(u, x, o_.sampleRateHz, w);
        if (!h)
            return invalid("the transfer function could not be estimated: " + h.message());
        std::vector<double> f, power;
        double coherence = 0.0;
        size_t peak = 0;
        const auto& grid = h.value().grid.frequencyHz;
        for (size_t k = 0; k < grid.size(); ++k) {
            if (grid[k] < o_.minHz || grid[k] > o_.maxHz)
                continue;
            f.push_back(grid[k]);
            power.push_back(std::norm(h.value().h1[k]));
            if (power.back() > power[peak])
                peak = power.size() - 1;
        }
        if (f.size() < 8)
            return invalid("the band holds fewer than eight frequency points at this window length: the resolution does not support a fit");
        if (peak == 0 || peak + 1 == f.size())
            return invalid("the response has no maximum inside the band: the resonance is outside it");
        // The excitation must carry power where the resonance is: the coherence around the peak says so.
        int around = 0;
        for (size_t k = 0; k < grid.size(); ++k)
            if (std::abs(grid[k] - f[peak]) <= 2.0 * (f[1] - f[0])) {
                coherence += h.value().coherence[k];
                ++around;
            }
        coherence /= std::max(1, around);
        if (coherence < 0.5)
            return invalid("the coherence at the response's maximum is " + std::to_string(coherence) +
                           ": the excitation does not cover the resonance (or the response there is noise), so the resonance cannot be told from the drive");
        auto fit = dsp::fitLorentzian(f, power, f[peak]);
        if (!fit)
            return invalid("no Lorentzian fits the response: " + fit.message());
        if (fit.value().pointsInLinewidth < 2)
            return invalid("the linewidth is narrower than the frequency resolution of this window: lengthen the window");
        e.frequencyHz = fit.value().centerHz;
        e.uncertaintyHz = std::max(fit.value().centerUncertainty, 0.0);
        quality(coherence < 1.0 ? coherence / (1.0 - coherence) : 1e30, e.frequencyHz);
        if (e.snrDb < o_.minimumSnrDb)
            return invalid("the coherence gives a signal-to-noise ratio below the limit");
        e.valid = true;
        return e;
    }
    case TrackingMethod::RingDown: {
        e.quantity = "natural frequency";
        if (!u.empty() && rmsOf(u) > 1e-9 * std::max(1e-300, rmsOf(excitation_)))
            return invalid("the excitation is on in this window: a ring-down needs a free decay");
        dsp::PencilOptions po;
        po.minHz = o_.minHz;
        po.maxHz = o_.maxHz;
        po.maxModes = 4;
        auto id = dsp::identifyByMatrixPencil(x, dt, po);
        if (!id)
            return invalid("no decaying mode was identified: " + id.message());
        const dsp::IdentifiedResonance* strongest = nullptr;
        for (const auto& r : id.value().resonances)
            if (!strongest || r.amplitude > strongest->amplitude)
                strongest = &r;
        if (!strongest)
            return invalid("no decaying mode in the band");
        const double res = id.value().relativeResidual;
        quality(res > 0.0 ? 1.0 / (res * res) : 1e30, strongest->frequencyHz);
        if (e.snrDb < o_.minimumSnrDb)
            return invalid("the decay model leaves a residual above the signal-to-noise limit");
        if (strongest->frequencyHz * T < o_.minimumCycles)
            return invalid("the window holds fewer cycles of the mode than required");
        e.frequencyHz = strongest->frequencyHz;
        e.uncertaintyHz = strongest->frequencyUncertainty;
        e.valid = true;
        return e;
    }
    }
    return e;
}

void ResonanceTracker::decide(TrackerEstimate& e)
{
    if (!e.valid) {
        e.state = locked_ ? LockState::Lost : LockState::Invalid;
        if (locked_)
            e.reason = "lock lost: " + e.reason;
        e.confidence = 0.0;
        locked_ = false;
        consistent_ = 0;
        recent_.clear();
        return;
    }
    const double tolerance = o_.lockToleranceHz > 0.0 ? o_.lockToleranceHz : 0.02 * e.frequencyHz;
    // The step allowed between two updates: the tolerance, plus what the drift so far explains.
    bool consistent = true;
    if (!recent_.empty()) {
        const TrackerEstimate& last = recent_.back();
        const double predicted = last.frequencyHz + last.driftHzPerSecond * (e.observedTime - last.observedTime);
        consistent = std::abs(e.frequencyHz - predicted) <= tolerance + 3.0 * std::hypot(e.uncertaintyHz, last.uncertaintyHz);
    }
    if (!consistent) {
        const bool was = locked_;
        locked_ = false;
        consistent_ = 1;
        recent_.clear();
        e.state = was ? LockState::Lost : LockState::Acquiring;
        if (was)
            e.reason = "lock lost: the estimate moved by more than the lock tolerance between two updates";
    } else {
        ++consistent_;
        locked_ = locked_ || consistent_ >= o_.lockCount;
        e.state = locked_ ? LockState::Locked : LockState::Acquiring;
    }
    recent_.push_back(e);
    if (recent_.size() > 5)
        recent_.erase(recent_.begin());
    // The drift: the least-squares slope through the recent valid estimates.
    if (recent_.size() >= 2) {
        double st = 0.0, sf = 0.0, stt = 0.0, stf = 0.0;
        for (const auto& r : recent_) {
            st += r.observedTime;
            sf += r.frequencyHz;
        }
        const double n = static_cast<double>(recent_.size()), mt = st / n, mf = sf / n;
        for (const auto& r : recent_) {
            stt += (r.observedTime - mt) * (r.observedTime - mt);
            stf += (r.observedTime - mt) * (r.frequencyHz - mf);
        }
        e.driftHzPerSecond = stt > 0.0 ? stf / stt : 0.0;
        recent_.back().driftHzPerSecond = e.driftHzPerSecond;
    }
}

Result<std::vector<TrackerEstimate>> ResonanceTracker::push(const std::vector<double>& response, const std::vector<double>& excitation)
{
    using R = Result<std::vector<TrackerEstimate>>;
    const bool needsExcitation = o_.method == TrackingMethod::Phase || o_.method == TrackingMethod::ResponseFit;
    if (!excitation.empty() && excitation.size() != response.size())
        return R::failure("the excitation must have as many samples as the response");
    if (needsExcitation && excitation.empty() && !response.empty())
        return R::failure("the " + std::string(toString(o_.method)) + " method needs the excitation signal with the response");
    if (excitation.empty() && !excitation_.empty() && !response.empty())
        return R::failure("the excitation was given before and is missing now");
    for (double v : response)
        if (!std::isfinite(v))
            return R::failure("the response holds a value that is not finite");
    response_.insert(response_.end(), response.begin(), response.end());
    excitation_.insert(excitation_.end(), excitation.begin(), excitation.end());
    std::vector<TrackerEstimate> out;
    while (response_.size() >= window_) {
        TrackerEstimate e = analyse(consumed_);
        decide(e);
        out.push_back(std::move(e));
        const size_t drop = std::min(hop_, response_.size());
        response_.erase(response_.begin(), response_.begin() + static_cast<long>(drop));
        if (!excitation_.empty())
            excitation_.erase(excitation_.begin(), excitation_.begin() + static_cast<long>(std::min(drop, excitation_.size())));
        consumed_ += static_cast<double>(drop) / o_.sampleRateHz;
    }
    return out;
}

Result<std::vector<TrackerEstimate>> trackRecord(const TrackerOptions& options, const std::vector<double>& response, const std::vector<double>& excitation)
{
    auto tracker = ResonanceTracker::create(options);
    if (!tracker)
        return Result<std::vector<TrackerEstimate>>::failure(tracker.message());
    return tracker.value().push(response, excitation);
}

TrackingSummary summarize(const std::vector<TrackerEstimate>& estimates, const std::function<double(double)>& truthHz)
{
    TrackingSummary s;
    s.updates = estimates.size();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    s.rmsErrorHz = s.maximumErrorHz = s.coverage = nan;
    if (estimates.empty())
        return s;
    if (estimates.size() >= 2)
        s.updateRateHz = static_cast<double>(estimates.size() - 1) / (estimates.back().time - estimates.front().time);
    double latency = 0.0, sigma = 0.0, squared = 0.0, worst = 0.0;
    size_t covered = 0;
    bool wasLocked = false;
    for (const auto& e : estimates) {
        latency += e.latency;
        if (e.state == LockState::Locked) {
            ++s.locked;
            if (s.timeToLock < 0.0)
                s.timeToLock = e.time;
        }
        if (e.state == LockState::Lost || (wasLocked && e.state != LockState::Locked))
            s.lossOfLockEvents += wasLocked ? 1 : 0;
        wasLocked = e.state == LockState::Locked;
        if (!e.valid)
            continue;
        ++s.valid;
        sigma += e.uncertaintyHz;
        if (truthHz) {
            const double error = e.frequencyHz - truthHz(e.observedTime);
            squared += error * error;
            worst = std::max(worst, std::abs(error));
            covered += std::abs(error) <= 2.0 * e.uncertaintyHz;
        }
    }
    s.meanLatency = latency / static_cast<double>(estimates.size());
    if (s.valid > 0) {
        s.meanUncertaintyHz = sigma / static_cast<double>(s.valid);
        if (truthHz) {
            s.rmsErrorHz = std::sqrt(squared / static_cast<double>(s.valid));
            s.maximumErrorHz = worst;
            s.coverage = static_cast<double>(covered) / static_cast<double>(s.valid);
        }
    }
    return s;
}

}  // namespace resonant::control
