// Nonlinear resonance analysis (REQ-CHAT-20261128-124, RES-ADS-007..009): up and down
// sweeps with hysteresis and jumps, the branch of periodic responses by continuation with
// its stability and saddle-node bifurcations, against the fold (jump) frequencies of the
// harmonic-balance response of RES-RSN-010; amplitude sweeps; the linear limit; equilibria.
#include "oscillators/NonlinearResponse.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::oscillators;

namespace {

// The frequency interval in which harmonic balance has three amplitudes: its ends are the
// fold (jump) frequencies. Found by scanning the closed-form cubic of RES-RSN-010.
std::pair<double, double> harmonicBalanceFolds(const DuffingOscillator& d, double force, double from, double to)
{
    double low = 0.0, high = 0.0;
    for (double w = from; w <= to; w += 1e-4)
        if (duffingResponse(d, force, w).size() == 3) {
            if (low == 0.0)
                low = w;
            high = w;
        }
    return {low, high};
}

std::vector<double> range(double from, double to, double step)
{
    std::vector<double> v;
    const int n = static_cast<int>(std::lround((to - from) / step));
    for (int i = 0; i <= n; ++i)
        v.push_back(from + i * step);
    return v;
}

const DuffingOscillator kHard{1.0, 0.05, 1.0, 0.5};
constexpr double kForce = 0.08;

}  // namespace

TEST(NonlinearResponse, UpAndDownSweepsShowHysteresisBetweenTheHarmonicBalanceFolds)
{
    const NonlinearNetwork net = duffingNetwork(kHard);
    const auto [foldLow, foldHigh] = harmonicBalanceFolds(kHard, kForce, 0.8, 1.6);
    ASSERT_GT(foldLow, 1.0);
    ASSERT_GT(foldHigh, foldLow + 0.05);
    const std::vector<double> upward = range(0.8, 1.6, 0.02);
    std::vector<double> downward(upward.rbegin(), upward.rend());
    SweepOptions o;
    o.steady.tolerance = 1e-4;
    auto up = frequencySweep(net, kForce, upward, o);
    auto down = frequencySweep(net, kForce, downward, o);
    ASSERT_TRUE(up) << up.message();
    ASSERT_TRUE(down) << down.message();
    for (const auto& p : up.value())
        EXPECT_TRUE(p.converged) << p.omega;
    // Sweeping up, the response follows the upper branch to the upper fold and jumps down;
    // sweeping down, it follows the lower branch to the lower fold and jumps up.
    const auto jumpsUp = findJumps(up.value(), 0), jumpsDown = findJumps(down.value(), 0);
    ASSERT_EQ(jumpsUp.size(), 1u);
    ASSERT_EQ(jumpsDown.size(), 1u);
    EXPECT_GT(jumpsUp[0].amplitudeBefore, 2.0 * jumpsUp[0].amplitudeAfter);
    EXPECT_GT(jumpsDown[0].amplitudeAfter, 1.3 * jumpsDown[0].amplitudeBefore);
    // Within the sweep's resolution (0.02) and the accuracy of first-harmonic balance.
    EXPECT_NEAR(0.5 * (jumpsUp[0].fromParameter + jumpsUp[0].toParameter), foldHigh, 0.03);
    EXPECT_NEAR(0.5 * (jumpsDown[0].fromParameter + jumpsDown[0].toParameter), foldLow, 0.03);
    const Hysteresis h = hysteresis(up.value(), down.value(), 0);
    ASSERT_TRUE(h.present);
    EXPECT_NEAR(h.low, foldLow, 0.03);
    EXPECT_NEAR(h.high, foldHigh, 0.03);
    EXPECT_GT(h.area, 0.0);
    // Outside the interval both sweeps reach the same response; inside, each agrees with its
    // harmonic-balance branch.
    for (size_t i = 0; i < upward.size(); ++i) {
        const double w = upward[i], au = up.value()[i].amplitude[0], ad = down.value()[upward.size() - 1 - i].amplitude[0];
        const auto hb = duffingResponse(kHard, kForce, w);
        if (w < foldLow - 0.03 || w > foldHigh + 0.03) {
            EXPECT_NEAR(au, ad, 2e-3 * au) << w;
            EXPECT_NEAR(au / hb.front().amplitude, 1.0, 0.02) << w;
        } else if (w > foldLow + 0.03 && w < foldHigh - 0.03) {
            ASSERT_EQ(hb.size(), 3u);
            EXPECT_NEAR(au / hb[2].amplitude, 1.0, 0.02) << w;
            EXPECT_NEAR(ad / hb[0].amplitude, 1.0, 0.02) << w;
        }
    }
    // The linear prediction peaks at the natural frequency and knows no hysteresis.
    auto linear = linearAmplitude(net, 0, 0, kForce, upward);
    ASSERT_TRUE(linear);
    EXPECT_NEAR(linear.value()[10], kForce / (kHard.damping * 1.0), 1e-9);  // at w = 1
    EXPECT_EQ(std::max_element(linear.value().begin(), linear.value().end()) - linear.value().begin(), 10);
    EXPECT_GT(jumpsUp[0].fromParameter, 1.15);  // the nonlinear peak lies well above it
}

TEST(NonlinearResponse, ContinuationFollowsTheBranchThroughItsTwoSaddleNodes)
{
    const NonlinearNetwork net = duffingNetwork(kHard);
    const auto [foldLow, foldHigh] = harmonicBalanceFolds(kHard, kForce, 0.8, 1.6);
    auto curve = frequencyResponseCurve(net, kForce, 0.8, 1.6);
    ASSERT_TRUE(curve) << curve.message();
    const ResponseCurve& c = curve.value();
    EXPECT_TRUE(c.complete) << c.stopped;
    ASSERT_EQ(c.bifurcations.size(), 2u);
    // Followed from below: first the upper fold (the top of the resonance), then the lower.
    EXPECT_EQ(c.bifurcations[0].kind, "saddle-node");
    EXPECT_EQ(c.bifurcations[1].kind, "saddle-node");
    EXPECT_NEAR(c.bifurcations[0].omega / foldHigh, 1.0, 0.01);
    EXPECT_NEAR(c.bifurcations[1].omega / foldLow, 1.0, 0.01);
    EXPECT_NE(c.bifurcations[0].evidence.find("through +1"), std::string::npos);
    EXPECT_NE(c.bifurcations[0].evidence.find("turns back"), std::string::npos);
    // Between the folds the branch runs backwards in frequency and is unstable; elsewhere stable.
    int unstable = 0, backwards = 0;
    for (size_t i = 1; i < c.points.size(); ++i) {
        const bool between = c.points[i].omega < c.points[i - 1].omega;
        backwards += between;
        unstable += !c.points[i].stable;
        if (between && c.points[i].omega < c.bifurcations[0].omega - 0.01 && c.points[i].omega > c.bifurcations[1].omega + 0.01) {
            EXPECT_FALSE(c.points[i].stable) << c.points[i].omega;
            EXPECT_GT(c.points[i].largestMultiplier, 1.0);
        }
    }
    EXPECT_GT(backwards, 10);
    EXPECT_NEAR(static_cast<double>(unstable) / backwards, 1.0, 0.15);
    EXPECT_TRUE(c.points.front().stable);
    EXPECT_TRUE(c.points.back().stable);
    // Every point of the branch lies on a harmonic-balance amplitude (to the third harmonic).
    // Near a fold the two approximations place the turning point a fraction of a percent
    // apart in frequency, so the comparison leaves those neighbourhoods out.
    for (size_t i = 0; i < c.points.size(); i += 7) {
        if (std::abs(c.points[i].omega / c.bifurcations[0].omega - 1.0) < 0.015 || std::abs(c.points[i].omega / c.bifurcations[1].omega - 1.0) < 0.015)
            continue;
        double nearest = 1e9;
        for (const auto& b : duffingResponse(kHard, kForce, c.points[i].omega))
            nearest = std::min(nearest, std::abs(b.amplitude / c.points[i].amplitude - 1.0));
        EXPECT_LT(nearest, 0.02) << c.points[i].omega;
    }
    // The largest response is at the upper fold's side, far above the linear resonance.
    double peak = 0.0, peakOmega = 0.0;
    for (const auto& p : c.points)
        if (p.amplitude > peak) {
            peak = p.amplitude;
            peakOmega = p.omega;
        }
    EXPECT_NEAR(peakOmega, duffingBackbone(kHard, peak), 0.01);  // the peak lies on the backbone
    EXPECT_NE(c.scope.find("local"), std::string::npos);

    // Softening: the resonance bends down; the folds lie below the natural frequency.
    const DuffingOscillator soft{1.0, 0.03, 1.0, -0.3};
    const auto [softLow, softHigh] = harmonicBalanceFolds(soft, 0.02, 0.6, 1.2);
    ASSERT_GT(softLow, 0.0);
    auto softCurve = frequencyResponseCurve(duffingNetwork(soft), 0.02, 1.2, 0.6);  // followed downwards
    ASSERT_TRUE(softCurve) << softCurve.message();
    ASSERT_EQ(softCurve.value().bifurcations.size(), 2u);
    EXPECT_LT(softCurve.value().bifurcations[0].omega, 1.0);
    EXPECT_NEAR(softCurve.value().bifurcations[0].omega / softLow, 1.0, 0.01);
    EXPECT_NEAR(softCurve.value().bifurcations[1].omega / softHigh, 1.0, 0.01);
}

TEST(NonlinearResponse, AnAmplitudeSweepAboveResonanceIsHysteretic)
{
    // At a frequency above the linear resonance the response against the force is S-shaped.
    const NonlinearNetwork net = duffingNetwork(kHard);
    const double w = 1.2;
    auto curve = forceResponseCurve(net, w, 0.005, 0.26);
    ASSERT_TRUE(curve) << curve.message();
    ASSERT_EQ(curve.value().bifurcations.size(), 2u) << curve.value().stopped;
    EXPECT_EQ(curve.value().bifurcations[0].kind, "saddle-node");
    const double forceUp = curve.value().bifurcations[0].force, forceDown = curve.value().bifurcations[1].force;
    EXPECT_GT(forceUp, forceDown);
    // Harmonic balance at these forces is at its folds: just inside three amplitudes, just outside one.
    EXPECT_EQ(duffingResponse(kHard, forceUp * 0.97, w).size(), 3u);
    EXPECT_EQ(duffingResponse(kHard, forceUp * 1.03, w).size(), 1u);
    EXPECT_EQ(duffingResponse(kHard, forceDown * 1.03, w).size(), 3u);
    EXPECT_EQ(duffingResponse(kHard, forceDown * 0.97, w).size(), 1u);
    // Time-domain sweeps jump at those forces.
    const std::vector<double> rising = range(0.01, 0.26, 0.01);
    std::vector<double> falling(rising.rbegin(), rising.rend());
    SweepOptions o;
    o.steady.tolerance = 1e-4;
    auto up = amplitudeSweep(net, w, rising, o), down = amplitudeSweep(net, w, falling, o);
    ASSERT_TRUE(up && down);
    const auto ju = findJumps(up.value(), 0, false), jd = findJumps(down.value(), 0, false);
    ASSERT_EQ(ju.size(), 1u);
    ASSERT_EQ(jd.size(), 1u);
    EXPECT_NEAR(0.5 * (ju[0].fromParameter + ju[0].toParameter), forceUp, 0.011);
    EXPECT_NEAR(0.5 * (jd[0].fromParameter + jd[0].toParameter), forceDown, 0.011);
    EXPECT_TRUE(hysteresis(up.value(), down.value(), 0, false).present);
}

TEST(NonlinearResponse, ALinearOscillatorHasOneStableBranchAndNoHysteresis)
{
    const DuffingOscillator lin{1.0, 0.05, 1.0, 0.0};
    const NonlinearNetwork net = duffingNetwork(lin);
    const std::vector<double> upward = range(0.8, 1.2, 0.02);
    std::vector<double> downward(upward.rbegin(), upward.rend());
    auto up = frequencySweep(net, kForce, upward), down = frequencySweep(net, kForce, downward);
    ASSERT_TRUE(up && down);
    EXPECT_TRUE(findJumps(up.value(), 0).empty());
    EXPECT_FALSE(hysteresis(up.value(), down.value(), 0).present);
    auto linear = linearAmplitude(net, 0, 0, kForce, upward);
    ASSERT_TRUE(linear);
    for (size_t i = 0; i < upward.size(); ++i)
        EXPECT_NEAR(up.value()[i].amplitude[0] / linear.value()[i], 1.0, 1e-4);
    auto curve = frequencyResponseCurve(net, kForce, 0.8, 1.2);
    ASSERT_TRUE(curve) << curve.message();
    EXPECT_TRUE(curve.value().complete);
    EXPECT_TRUE(curve.value().bifurcations.empty());
    for (const auto& p : curve.value().points) {
        EXPECT_TRUE(p.stable);
        // Every multiplier of a linear oscillator has the magnitude exp(-c T / (2 m)).
        EXPECT_NEAR(p.largestMultiplier, std::exp(-lin.damping * (2 * 3.14159265358979323846 / p.omega) / (2 * lin.mass)), 1e-6);
    }
    // Refusals.
    EXPECT_FALSE(frequencySweep(net, kForce, {}));
    EXPECT_FALSE(frequencyResponseCurve(net, kForce, 1.0, 1.0));
    CurveOptions wrong;
    wrong.coordinate = 3;
    EXPECT_FALSE(frequencyResponseCurve(net, kForce, 0.8, 1.2, wrong));
}

TEST(NonlinearResponse, ASnapThroughElementHasTwoWellsAndASaddle)
{
    // m x'' + c x' - k x + a x^3 = 0 as a network: a polynomial element with a negative
    // linear term and no grounded spring.
    NonlinearNetwork net;
    net.linear.names = {"x"};
    net.linear.masses = {1.0};
    net.linear.dampers = {{"viscous", 0, -1, 0.3}};
    net.elements = {{"polynomial-stiffness", "snap-through", 0, -1, {{"linear", -2.0}, {"cubic", 0.5}}}};
    auto found = equilibria(net, {{-3.0}, {-1.9}, {0.1}, {1.0}, {2.5}});
    ASSERT_TRUE(found) << found.message();
    ASSERT_EQ(found.value().size(), 3u);  // five guesses, three distinct equilibria
    EXPECT_NEAR(found.value()[0].displacement[0], -2.0, 1e-8);
    EXPECT_NEAR(found.value()[1].displacement[0], 0.0, 1e-8);
    EXPECT_NEAR(found.value()[2].displacement[0], 2.0, 1e-8);
    EXPECT_EQ(found.value()[0].analysis.classification, "stable focus");
    EXPECT_EQ(found.value()[1].analysis.classification, "saddle");
    EXPECT_TRUE(found.value()[2].analysis.stable);
    // The wells lie k^2 / (4 a) below the hilltop.
    EXPECT_NEAR(found.value()[0].potential, -2.0 * 2.0 / (4 * 0.5), 1e-8);
    EXPECT_NEAR(found.value()[1].potential, 0.0, 1e-12);
    // The pendulum: hanging (stable with damping) and inverted (a saddle).
    Pendulum p;
    p.damping = 0.05;
    auto pendulum = equilibria(pendulumNetwork(p), {{0.2}, {3.0}});
    ASSERT_TRUE(pendulum) << pendulum.message();
    ASSERT_EQ(pendulum.value().size(), 2u);
    EXPECT_TRUE(pendulum.value()[0].analysis.stable);
    EXPECT_NEAR(pendulum.value()[1].displacement[0], 3.14159265358979323846, 1e-8);
    EXPECT_EQ(pendulum.value()[1].analysis.classification, "saddle");
    EXPECT_FALSE(equilibria(net, {{1.0, 2.0}}));
}
