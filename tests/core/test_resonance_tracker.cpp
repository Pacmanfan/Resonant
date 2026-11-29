// Resonance tracking (REQ-CHAT-20261128-126, RES-ADS-012..014): estimates against known
// signals - a stationary tone at the Cramer-Rao bound, drift, amplitude changes, noise,
// broadband excitation, two tones, an abrupt change, an interrupted excitation - with the
// uncertainty, latency, confidence and lock behaviour, and the difference between the
// frequency a response oscillates at and the natural frequency of the system.
#include "control/ResonanceTracker.h"
#include "dynamics/Integrators.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>

using namespace resonant;
using namespace resonant::control;

namespace {

constexpr double kPi = 3.14159265358979323846;

// Seeded Gaussian noise (SplitMix64 and Box-Muller): the same on every platform.
struct Noise {
    std::uint64_t state;
    explicit Noise(std::uint64_t seed) : state(seed) {}
    double uniform()
    {
        state += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        return (static_cast<double>(z >> 11) + 0.5) / 9007199254740992.0;
    }
    double gaussian() { return std::sqrt(-2.0 * std::log(uniform())) * std::cos(2.0 * kPi * uniform()); }
};

TrackerOptions options(TrackingMethod method = TrackingMethod::SpectralPeak)
{
    TrackerOptions o;
    o.method = method;
    o.sampleRateHz = 2000.0;
    o.windowSeconds = 0.5;
    o.updateSeconds = 0.25;
    o.minHz = 20.0;
    o.maxHz = 200.0;
    return o;
}

// A single linear mode m x'' + c x' + k(t) x = u(t) sampled at fs (Runge-Kutta 4, ten steps
// per sample), with f0(t) given: synthetic, simulated signals for the tracker.
std::vector<double> modeResponse(const std::function<double(double)>& f0, double zeta, const std::vector<double>& drive, double fs)
{
    std::vector<double> out;
    dynamics::IntegrationOptions io;
    io.step = 0.1 / fs;
    dynamics::Integrator integrator(io);
    dynamics::Vector x{0.0, 0.0};
    double t = 0.0;
    for (size_t i = 0; i < drive.size(); ++i) {
        out.push_back(x[0]);
        const double u0 = drive[i], u1 = i + 1 < drive.size() ? drive[i + 1] : drive[i], t0 = t;
        const dynamics::Rhs rhs = [&](double time, const dynamics::Vector& s, dynamics::Vector& ds) {
            const double w = 2 * kPi * f0(time), u = u0 + (u1 - u0) * (time - t0) * fs;
            ds.resize(2);
            ds[0] = s[1];
            ds[1] = u - 2 * zeta * w * s[1] - w * w * s[0];
        };
        EXPECT_TRUE(integrator.advance(rhs, t, x, t0 + 1.0 / fs));
    }
    return out;
}

}  // namespace

TEST(ResonanceTracker, AStationaryToneIsEstimatedAtTheCramerRaoBound)
{
    // A cos(2 pi f t) + white noise, SNR eta = A^2 / (2 sigma^2) = 10 (10 dB), 1000 samples
    // per window. The bound follows from the Fisher information of the frequency with the
    // phase unknown, J = eta sum (n - mean)^2 = eta N (N^2 - 1) / 12 per (rad/sample)^2:
    // sigma_f = (fs / 2 pi) sqrt(12 / (eta N (N^2 - 1))).
    const TrackerOptions o = options();
    const double f = 73.37, amplitude = 1.0, sigma = amplitude / std::sqrt(2.0 * 10.0);
    const size_t n = 1000;
    const double bound = o.sampleRateHz / (2 * kPi) * std::sqrt(12.0 / (10.0 * n * (double(n) * n - 1.0)));
    EXPECT_NEAR(toneFrequencyBound(o.sampleRateHz, n, 10.0), bound, 1e-15);
    Noise noise(11);
    std::vector<double> x;
    for (int i = 0; i < 2000 * 150; ++i)  // 150 s: about 600 windows
        x.push_back(amplitude * std::cos(2 * kPi * f * i / o.sampleRateHz + 0.3) + sigma * noise.gaussian());
    auto estimates = trackRecord(o, x);
    ASSERT_TRUE(estimates) << estimates.message();
    const TrackingSummary s = summarize(estimates.value(), [&](double) { return f; });
    ASSERT_GT(s.valid, 550u);
    EXPECT_EQ(s.valid, s.updates);
    // The errors scatter as the bound says (the estimator is the maximum-likelihood one), and
    // the reported uncertainty is that bound with the measured signal-to-noise ratio.
    EXPECT_NEAR(s.rmsErrorHz / bound, 1.0, 0.15);
    EXPECT_NEAR(s.meanUncertaintyHz / bound, 1.0, 0.05);
    EXPECT_NEAR(s.coverage, 0.954, 0.03);  // two standard deviations of a Gaussian
    EXPECT_LT(s.maximumErrorHz, 5.0 * bound);
    for (const auto& e : estimates.value()) {
        EXPECT_NEAR(e.snrDb, 10.0, 1.0);
        EXPECT_EQ(e.quantity, "response frequency");
        EXPECT_NEAR(e.latency, 0.25, 1e-12);  // half a window
        EXPECT_DOUBLE_EQ(e.secondaryHz, 0.0);
    }
    EXPECT_EQ(estimates.value()[1].state, LockState::Acquiring);
    EXPECT_EQ(estimates.value()[2].state, LockState::Locked);  // three consistent estimates
    EXPECT_EQ(s.lossOfLockEvents, 0);
    EXPECT_NEAR(s.updateRateHz, 4.0, 1e-9);
    EXPECT_NEAR(s.timeToLock, 0.5 + 2 * 0.25, 1e-9);
    // A noiseless tone is found to rounding.
    std::vector<double> clean;
    for (int i = 0; i < 4000; ++i)
        clean.push_back(std::cos(2 * kPi * f * i / o.sampleRateHz));
    auto exact = trackRecord(o, clean);
    ASSERT_TRUE(exact);
    EXPECT_NEAR(exact.value().back().frequencyHz, f, 1e-6);
    EXPECT_GT(exact.value().back().confidence, 0.99);
    // A modelled processing time adds to the latency.
    TrackerOptions slow = o;
    slow.processingSeconds = 0.04;
    EXPECT_NEAR(trackRecord(slow, clean).value().front().latency, 0.29, 1e-12);
}

TEST(ResonanceTracker, DriftAmplitudeChangesAndNoiseAreFollowedOrRefused)
{
    const TrackerOptions o = options();
    const double fs = o.sampleRateHz;
    // A linear drift from 50 Hz to 70 Hz over 20 s, the amplitude dropping to a tenth half
    // way, in noise.
    Noise noise(5);
    std::vector<double> x;
    const auto truth = [](double t) { return 50.0 + 1.0 * t; };
    for (int i = 0; i < 20 * 2000; ++i) {
        const double t = i / fs, a = t < 10.0 ? 1.0 : 0.1;
        x.push_back(a * std::cos(2 * kPi * (50.0 * t + 0.5 * t * t)) + 0.01 * noise.gaussian());
    }
    auto estimates = trackRecord(o, x);
    ASSERT_TRUE(estimates) << estimates.message();
    const TrackingSummary s = summarize(estimates.value(), truth);
    // The estimate refers to the window's centre: against the truth there, the error is small
    // against the 0.5 Hz the frequency moves within one window.
    EXPECT_LT(s.maximumErrorHz, 0.02);
    // The drift itself never breaks the lock (it is accounted for when testing consistency).
    // The amplitude step does, once: the windows that contain it are not a stationary tone,
    // are reported invalid, and the lock returns after it.
    EXPECT_EQ(s.lossOfLockEvents, 1);
    EXPECT_GE(s.valid + 3, s.updates);
    for (const auto& e : estimates.value())
        if (!e.valid) {
            EXPECT_NEAR(e.observedTime, 10.0, 0.5);
            EXPECT_NE(e.reason.find("signal-to-noise"), std::string::npos);
        }
    EXPECT_EQ(estimates.value()[30].state, LockState::Locked);
    EXPECT_EQ(estimates.value().back().state, LockState::Locked);
    // Used at the time it becomes available, the estimate is late by the drift over the latency.
    const auto& late = estimates.value()[20];
    EXPECT_NEAR(truth(late.time) - late.frequencyHz, 1.0 * late.latency, 0.02);
    EXPECT_NEAR(late.driftHzPerSecond, 1.0, 0.02);
    // The weaker signal has the larger uncertainty and the lower confidence.
    const auto& strong = estimates.value()[10];
    const auto& weak = estimates.value().back();
    EXPECT_GT(weak.uncertaintyHz, strong.uncertaintyHz);
    EXPECT_LT(weak.snrDb, strong.snrDb);
    EXPECT_NEAR(weak.signalRms / strong.signalRms, 0.1, 0.01);
    EXPECT_LE(weak.confidence, strong.confidence);

    // Noise alone holds no component: every estimate is invalid, with the reason, never a number.
    std::vector<double> only;
    for (int i = 0; i < 8000; ++i)
        only.push_back(noise.gaussian());
    auto none = trackRecord(o, only);
    ASSERT_TRUE(none);
    for (const auto& e : none.value()) {
        EXPECT_FALSE(e.valid);
        EXPECT_EQ(e.state, LockState::Invalid);
        EXPECT_NE(e.reason.find("signal-to-noise"), std::string::npos);
        EXPECT_DOUBLE_EQ(e.confidence, 0.0);
    }
    EXPECT_TRUE(std::isnan(summarize(none.value(), truth).rmsErrorHz));
    // A window too short for the cycles asked is refused per estimate; bad options at creation.
    TrackerOptions brief = o;
    brief.windowSeconds = 0.1;
    brief.updateSeconds = 0.05;
    brief.minimumCycles = 12.0;
    auto few = trackRecord(brief, x);
    ASSERT_TRUE(few);
    EXPECT_FALSE(few.value().front().valid);  // 50 Hz in 0.1 s: five cycles
    EXPECT_NE(few.value().front().reason.find("cycles"), std::string::npos);
    TrackerOptions bad = o;
    bad.maxHz = 1500.0;
    EXPECT_NE(ResonanceTracker::create(bad).message().find("Nyquist"), std::string::npos);
    bad = o;
    bad.windowSeconds = 0.05;
    EXPECT_FALSE(ResonanceTracker::create(bad));  // one period of 20 Hz
    bad = options(TrackingMethod::Phase);
    EXPECT_NE(ResonanceTracker::create(bad).message().find("damping ratio"), std::string::npos);
    EXPECT_FALSE(trackingMethodFromString("guess"));
    EXPECT_EQ(trackingMethodFromString("response-fit").value(), TrackingMethod::ResponseFit);
}

TEST(ResonanceTracker, AnAbruptChangeLosesTheLockAndTwoTonesAreFlagged)
{
    const TrackerOptions o = options();
    const double fs = o.sampleRateHz;
    // 60 Hz, then 66 Hz from t = 5 s (phase continuous).
    std::vector<double> x;
    double phase = 0.0;
    for (int i = 0; i < 10 * 2000; ++i) {
        x.push_back(std::cos(phase));
        phase += 2 * kPi * (i / fs < 5.0 ? 60.0 : 66.0) / fs;
    }
    auto estimates = trackRecord(o, x);
    ASSERT_TRUE(estimates) << estimates.message();
    const TrackingSummary s = summarize(estimates.value(), [](double t) { return t < 5.0 ? 60.0 : 66.0; });
    EXPECT_EQ(s.lossOfLockEvents, 1);
    double lostAt = -1.0, relockedAt = -1.0;
    for (const auto& e : estimates.value()) {
        if (e.state == LockState::Lost && lostAt < 0.0) {
            lostAt = e.time;
            EXPECT_NE(e.reason.find("lock lost"), std::string::npos);
        }
        if (lostAt >= 0.0 && relockedAt < 0.0 && e.state == LockState::Locked)
            relockedAt = e.time;
    }
    // The loss is seen within a window of the change; the lock returns three updates later.
    EXPECT_GT(lostAt, 5.0);
    EXPECT_LT(lostAt, 5.0 + o.windowSeconds + o.updateSeconds + 1e-9);
    EXPECT_GT(relockedAt, lostAt);
    EXPECT_LT(relockedAt, lostAt + 4 * o.updateSeconds);
    EXPECT_NEAR(estimates.value().back().frequencyHz, 66.0, 1e-4);
    EXPECT_NEAR(estimates.value()[5].frequencyHz, 60.0, 1e-4);

    // Two components 9 Hz apart, the second at 0.7 of the first: the stronger is reported,
    // the other is named and the confidence is halved.
    std::vector<double> two;
    for (int i = 0; i < 4000; ++i)
        two.push_back(std::cos(2 * kPi * 80.0 * i / fs) + 0.7 * std::cos(2 * kPi * 89.0 * i / fs + 1.0));
    auto pair = trackRecord(o, two);
    ASSERT_TRUE(pair);
    const auto& e = pair.value().back();
    ASSERT_TRUE(e.valid);
    // The neighbour's leakage biases the estimate; the stated uncertainty allows for it.
    EXPECT_GT(std::abs(e.frequencyHz - 80.0), 1e-4);
    EXPECT_LT(std::abs(e.frequencyHz - 80.0), 3.0 * e.uncertaintyHz);
    EXPECT_LT(e.uncertaintyHz, 0.1);
    EXPECT_NEAR(e.secondaryHz, 89.0, 0.1);
    EXPECT_LE(e.confidence, 0.5);
    // Closer than the resolution they cannot be told apart, and no second component is claimed.
    std::vector<double> merged;
    for (int i = 0; i < 4000; ++i)
        merged.push_back(std::cos(2 * kPi * 80.0 * i / fs) + 0.7 * std::cos(2 * kPi * 80.8 * i / fs));
    auto one = trackRecord(o, merged);
    ASSERT_TRUE(one);
    EXPECT_DOUBLE_EQ(one.value().back().secondaryHz, 0.0);
}

TEST(ResonanceTracker, TheResponseFrequencyIsNotTheNaturalFrequency)
{
    // A mode at 100 Hz with zeta = 0.02 driven by a tone at 96 Hz. The response oscillates
    // at the drive frequency; the phase method recovers the mode's own frequency.
    const double fs = 2000.0, f0 = 100.0, zeta = 0.02;
    std::vector<double> drive;
    for (int i = 0; i < 6 * 2000; ++i)
        drive.push_back(std::cos(2 * kPi * 96.0 * i / fs));
    const std::vector<double> response = modeResponse([&](double) { return f0; }, zeta, drive, fs);
    auto peak = trackRecord(options(), response);
    ASSERT_TRUE(peak);
    EXPECT_NEAR(peak.value().back().frequencyHz, 96.0, 1e-3);
    EXPECT_EQ(peak.value().back().quantity, "response frequency");
    TrackerOptions po = options(TrackingMethod::Phase);
    po.dampingRatio = zeta;
    auto phase = trackRecord(po, response, drive);
    ASSERT_TRUE(phase) << phase.message();
    const auto& e = phase.value().back();
    ASSERT_TRUE(e.valid) << e.reason;
    EXPECT_NEAR(e.frequencyHz, f0, 0.02);
    EXPECT_EQ(e.quantity, "natural frequency");
    // The resonance moves while the drive stays: the response frequency does not notice,
    // the phase estimate follows.
    const auto moving = [&](double t) { return t < 3.0 ? 100.0 : 100.0 + 1.5 * (t - 3.0); };
    const std::vector<double> shifted = modeResponse(moving, zeta, drive, fs);
    EXPECT_NEAR(trackRecord(options(), shifted).value().back().frequencyHz, 96.0, 1e-2);
    auto followed = trackRecord(po, shifted, drive);
    ASSERT_TRUE(followed);
    const auto& last = followed.value().back();
    ASSERT_TRUE(last.valid) << last.reason;
    EXPECT_NEAR(last.frequencyHz, moving(last.observedTime), 0.25);  // a quasi-static relation applied to a moving mode
    EXPECT_GT(last.driftHzPerSecond, 1.0);
    // Far from the resonance the phase carries no information: refused, not extrapolated.
    std::vector<double> far;
    for (int i = 0; i < 4000; ++i)
        far.push_back(std::cos(2 * kPi * 40.0 * i / fs));
    auto remote = trackRecord(po, modeResponse([&](double) { return f0; }, zeta, far, fs), far);
    ASSERT_TRUE(remote);
    EXPECT_FALSE(remote.value().back().valid);
    EXPECT_NE(remote.value().back().reason.find("far from the resonance"), std::string::npos);
    // The method needs the excitation.
    EXPECT_FALSE(trackRecord(po, response));
    EXPECT_FALSE(trackRecord(po, response, std::vector<double>(10, 0.0)));
}

TEST(ResonanceTracker, BroadbandExcitationGivesTheNaturalFrequencyByFittingTheResponse)
{
    // White excitation of a slowly stiffening mode (100 Hz rising by 0.2 Hz/s), zeta = 0.01.
    const double fs = 2000.0, zeta = 0.02;
    Noise noise(3);
    std::vector<double> drive;
    for (int i = 0; i < 40 * 2000; ++i)
        drive.push_back(noise.gaussian());
    const auto f0 = [](double t) { return 100.0 + 0.2 * t; };
    const std::vector<double> response = modeResponse(f0, zeta, drive, fs);
    TrackerOptions o = options(TrackingMethod::ResponseFit);
    o.windowSeconds = 8.0;
    o.updateSeconds = 4.0;
    o.minHz = 60.0;
    o.maxHz = 160.0;
    auto estimates = trackRecord(o, response, drive);
    ASSERT_TRUE(estimates) << estimates.message();
    const TrackingSummary s = summarize(estimates.value(), f0);
    ASSERT_GE(s.valid, 6u);
    EXPECT_LT(s.maximumErrorHz, 0.8);  // the mode moves 1.6 Hz within a window and is 4 Hz wide
    EXPECT_GT(estimates.value().back().frequencyHz, estimates.value().front().frequencyHz + 4.0);  // it followed the 6.4 Hz rise
    EXPECT_NEAR(estimates.value().back().driftHzPerSecond, 0.2, 0.08);
    EXPECT_EQ(estimates.value().front().quantity, "natural frequency");
    EXPECT_NEAR(estimates.value().front().latency, 4.0, 1e-9);
    // The spectral peak of the same response is near the resonance too (the response is
    // narrow-band noise), but with a low signal-to-noise ratio it is refused or uncertain.
    // A tone drive does not cover the resonance: the fit is refused with that reason.
    std::vector<double> tone;
    for (int i = 0; i < 20 * 2000; ++i)
        tone.push_back(std::cos(2 * kPi * 90.0 * i / fs));
    auto uncovered = trackRecord(o, modeResponse([](double) { return 100.0; }, zeta, tone, fs), tone);
    ASSERT_TRUE(uncovered);
    EXPECT_FALSE(uncovered.value().back().valid);
    // A band that does not contain the resonance says so.
    TrackerOptions off = o;
    off.minHz = 20.0;
    off.maxHz = 60.0;
    auto outside = trackRecord(off, response, drive);
    ASSERT_TRUE(outside);
    EXPECT_FALSE(outside.value().front().valid);
}

TEST(ResonanceTracker, AnInterruptedExcitationIsTrackedByItsRingDown)
{
    // The drive at 110 Hz stops at t = 2 s; the mode (100 Hz, zeta = 0.01) rings down at its
    // own damped frequency.
    const double fs = 2000.0, f0 = 100.0, zeta = 0.01;
    std::vector<double> drive;
    for (int i = 0; i < 4 * 2000; ++i)
        drive.push_back(i / fs < 2.0 ? std::cos(2 * kPi * 110.0 * i / fs) : 0.0);
    const std::vector<double> response = modeResponse([&](double) { return f0; }, zeta, drive, fs);
    TrackerOptions o = options(TrackingMethod::RingDown);
    o.windowSeconds = 0.4;
    o.updateSeconds = 0.4;
    auto estimates = trackRecord(o, response, drive);
    ASSERT_TRUE(estimates) << estimates.message();
    int driven = 0, free = 0;
    for (const auto& e : estimates.value()) {
        if (e.observedTime < 2.0) {
            EXPECT_FALSE(e.valid);  // the excitation is on
            EXPECT_NE(e.reason.find("excitation is on"), std::string::npos);
            ++driven;
        } else if (e.observedTime > 2.2 && e.valid) {
            EXPECT_NEAR(e.frequencyHz, f0 * std::sqrt(1.0 - zeta * zeta), 0.02);
            EXPECT_EQ(e.quantity, "natural frequency");
            ++free;
        }
    }
    EXPECT_EQ(driven, 5);
    EXPECT_GE(free, 3);
    // The spectral peak, by contrast, reports 110 Hz while driven and 100 Hz after: two
    // different things, and the lock is lost at the change.
    auto peak = trackRecord(options(), response);
    ASSERT_TRUE(peak);
    EXPECT_NEAR(peak.value()[4].frequencyHz, 110.0, 0.05);
    EXPECT_NEAR(peak.value().back().frequencyHz, f0, 0.05);
    EXPECT_GE(summarize(peak.value()).lossOfLockEvents, 1);
    // Streaming in blocks gives the estimates of the whole record.
    auto tracker = ResonanceTracker::create(options());
    ASSERT_TRUE(tracker);
    std::vector<TrackerEstimate> streamed;
    for (size_t i = 0; i < response.size(); i += 333) {
        const std::vector<double> block(response.begin() + static_cast<long>(i), response.begin() + static_cast<long>(std::min(response.size(), i + 333)));
        auto got = tracker.value().push(block);
        ASSERT_TRUE(got);
        streamed.insert(streamed.end(), got.value().begin(), got.value().end());
    }
    ASSERT_EQ(streamed.size(), peak.value().size());
    for (size_t i = 0; i < streamed.size(); ++i)
        EXPECT_DOUBLE_EQ(streamed[i].frequencyHz, peak.value()[i].frequencyHz);
}
