// Controllers (REQ-CHAT-20261128-127): the PID's terms against hand-computed samples, its
// steady-state error on a first-order lag, saturation with and without anti-windup, the
// derivative on the measurement, feedforward; pole placement by Ackermann's formula, the
// reference prefilter and observer gains by duality, each against a closed form.
#include "control/Controllers.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::control;

namespace {

// tau y' + y = g0 (u + d), advanced exactly over one sample for an input held constant
// (zero-order hold): y[k+1] = a y[k] + (1 - a) g0 (u[k] + d), a = e^{-T / tau}.
struct Lag {
    double g0 = 1.0, tau = 1.0, y = 0.0;
    void step(double u, double d, double period)
    {
        const double a = std::exp(-period / tau);
        y = a * y + (1 - a) * g0 * (u + d);
    }
};

PidOptions pid(double kp, double ki, double kd, double period)
{
    PidOptions o;
    o.gains = {kp, ki, kd};
    o.sampleTime = period;
    return o;
}

LinearSystem massSpringDamper(double m, double c, double k)
{
    LinearSystem s;
    s.A.resize(2, 2);
    s.A << 0.0, 1.0, -k / m, -c / m;
    s.B.resize(2, 1);
    s.B << 0.0, 1.0 / m;
    s.C.resize(2, 2);
    s.C << 1.0, 0.0, 0.0, 1.0;  // position, speed
    return s;
}

LinearSystem doubleIntegrator()
{
    LinearSystem s;
    s.A.resize(2, 2);
    s.A << 0.0, 1.0, 0.0, 0.0;
    s.B.resize(2, 1);
    s.B << 0.0, 1.0;
    s.C.resize(2, 2);
    s.C << 1.0, 0.0, 0.0, 1.0;
    return s;
}

// The largest distance of a pole of `got` from the set `want` (both small).
double mismatch(std::vector<std::complex<double>> got, const std::vector<std::complex<double>>& want)
{
    double worst = got.size() == want.size() ? 0.0 : 1e300;
    for (const auto& w : want) {
        auto it = std::min_element(got.begin(), got.end(), [&](auto a, auto b) { return std::abs(a - w) < std::abs(b - w); });
        if (it == got.end())
            return 1e300;
        worst = std::max(worst, std::abs(*it - w));
        got.erase(it);
    }
    return worst;
}

struct WindupRun {
    int signChange = -1;            // the first sample at which the error is negative
    int firstUnsaturated = -1;      // the first sample at which the output is within its limits
    int saturatedAfterSignChange = 0;  // samples from the sign change on with a saturated output
    double overshoot = 0.0;         // max(y) - setpoint
    double settled = 0.0;           // the time after which |y - setpoint| stays below 2 %
    double maxIntegral = 0.0;
};

// A PI loop (kp = 2, ki = 4) on the lag 1 / (s + 1) whose output limit (1.2) is just above the
// value the setpoint 1 needs (1).
WindupRun windup(PidOptions::AntiWindup mode)
{
    const double period = 0.01;
    PidOptions o = pid(2.0, 4.0, 0.0, period);
    o.outputMin = -1.2;
    o.outputMax = 1.2;
    o.antiWindup = mode;
    PidController c = PidController::create(o).take();
    Lag plant;
    WindupRun r;
    for (int k = 0; k < 4000; ++k) {
        const PidController::Output out = c.update(1.0, plant.y);
        if (plant.y > 1.0 && r.signChange < 0)
            r.signChange = k;
        if (r.firstUnsaturated < 0 && !out.saturated)
            r.firstUnsaturated = k;
        if (r.signChange >= 0 && out.saturated)
            ++r.saturatedAfterSignChange;
        r.overshoot = std::max(r.overshoot, plant.y - 1.0);
        r.maxIntegral = std::max(r.maxIntegral, out.integral);
        if (std::abs(plant.y - 1.0) > 0.02)
            r.settled = (k + 1) * period;
        plant.step(out.value, 0.0, period);
    }
    return r;
}

}  // namespace

TEST(Controllers, ThePidTermsEqualHandComputedSamples)
{
    // kp = 2, ki = 0.5, kd = 0.1, T = 0.1, setpoint 1, measurements 0, 0.2, 0.5:
    //   k  e    P    I = I + ki T e        D = -kd (y - y_prev) / T   u
    //   0  1    2    0.05                  0 (no previous sample)     2.05
    //   1  0.8  1.6  0.05 + 0.04 = 0.09    -0.1 * 0.2 / 0.1 = -0.2    1.49
    //   2  0.5  1.0  0.09 + 0.025 = 0.115  -0.1 * 0.3 / 0.1 = -0.3    0.815
    PidController c = PidController::create(pid(2.0, 0.5, 0.1, 0.1)).take();
    const double y[3] = {0.0, 0.2, 0.5};
    const double p[3] = {2.0, 1.6, 1.0}, i[3] = {0.05, 0.09, 0.115}, d[3] = {0.0, -0.2, -0.3}, u[3] = {2.05, 1.49, 0.815};
    for (int k = 0; k < 3; ++k) {
        const PidController::Output out = c.update(1.0, y[k]);
        EXPECT_NEAR(out.proportional, p[k], 1e-15) << k;
        EXPECT_NEAR(out.integral, i[k], 1e-15) << k;
        EXPECT_NEAR(out.derivative, d[k], 1e-15) << k;
        EXPECT_NEAR(out.value, u[k], 1e-15) << k;
        EXPECT_DOUBLE_EQ(out.unsaturated, out.value);
        EXPECT_FALSE(out.saturated);
        EXPECT_DOUBLE_EQ(out.feedforward, 0.0);
    }
    // With the derivative filter Tf = 0.1: D[k] = Tf / (Tf + T) D[k-1] - kd / (Tf + T) (y - y_prev)
    //   D1 = 0.5 * 0 - 0.5 * 0.2 = -0.1,   D2 = 0.5 * (-0.1) - 0.5 * 0.3 = -0.2.
    PidOptions filtered = pid(2.0, 0.5, 0.1, 0.1);
    filtered.derivativeFilterTime = 0.1;
    filtered.feedforwardGain = 3.0;
    PidController f = PidController::create(filtered).take();
    EXPECT_NEAR(f.update(1.0, 0.0, 0.5).derivative, 0.0, 1e-15);
    EXPECT_NEAR(f.update(1.0, 0.2, 0.5).derivative, -0.1, 1e-15);
    const PidController::Output third = f.update(1.0, 0.5, 0.5);
    EXPECT_NEAR(third.derivative, -0.2, 1e-15);
    EXPECT_NEAR(third.feedforward, 1.5, 1e-15);  // 3 * 0.5
    EXPECT_NEAR(third.value, 1.0 + 0.115 - 0.2 + 1.5, 1e-15);
    // reset: the integral is set, the derivative forgets the previous measurement.
    f.reset(0.4);
    const PidController::Output restarted = f.update(1.0, 0.9, 0.0);
    EXPECT_NEAR(restarted.integral, 0.4 + 0.5 * 0.1 * 0.1, 1e-15);
    EXPECT_DOUBLE_EQ(restarted.derivative, 0.0);
    // Options that make no controller are refused.
    EXPECT_FALSE(PidController::create(pid(1.0, 0.0, 0.0, 0.0)));
    PidOptions bad = pid(1.0, 0.0, 0.0, 0.1);
    bad.outputMin = 2.0;
    bad.outputMax = 1.0;
    EXPECT_FALSE(PidController::create(bad));
    bad = pid(std::nan(""), 0.0, 0.0, 0.1);
    EXPECT_FALSE(PidController::create(bad));
    bad = pid(1.0, 0.0, 0.0, 0.1);
    bad.derivativeFilterTime = -1.0;
    EXPECT_FALSE(PidController::create(bad));
}

TEST(Controllers, TheFrequencyResponseIsTheOneTheDifferenceEquationsHave)
{
    // The controller is driven with e[k] = cos(w k T) (setpoint 0, measurement -cos): after
    // the derivative filter's transient (0.5^k) the output is Re(C e^{jwkT}) plus the
    // integral's constant of summation, so u[k] - u[k-1] = Re(C (1 - e^{-jwT}) e^{jwkT}).
    PidOptions o = pid(2.0, 5.0, 0.3, 0.01);
    o.derivativeFilterTime = 0.01;
    PidController c = PidController::create(o).take();
    const double w = 37.0;
    const std::complex<double> response = c.frequencyResponse(w), difference = response * (1.0 - std::polar(1.0, -w * o.sampleTime));
    double previous = 0.0;
    for (int k = 0; k < 400; ++k) {
        const double u = c.update(0.0, -std::cos(w * k * o.sampleTime)).value;
        if (k > 100) {
            EXPECT_NEAR(u - previous, (difference * std::polar(1.0, w * k * o.sampleTime)).real(), 1e-11) << k;
        }
        previous = u;
    }
    // Far below the sampling rate it approaches the continuous kp + ki / (jw) + kd jw / (1 + jw Tf);
    // the difference is of first order in w T (here 1e-3).
    const double slow = 0.1;
    const std::complex<double> jw(0.0, slow), continuous = 2.0 + 5.0 / jw + 0.3 * jw / (1.0 + jw * 0.01);
    EXPECT_NEAR(std::abs(c.frequencyResponse(slow) - continuous) / std::abs(continuous), 0.0, 1e-3);
    EXPECT_GT(std::abs(c.frequencyResponse(slow) - continuous) / std::abs(continuous), 1e-5);
    // A pure gain has a flat response.
    EXPECT_NEAR(std::abs(PidController::create(pid(3.0, 0.0, 0.0, 0.01)).value().frequencyResponse(123.0) - 3.0), 0.0, 1e-15);
}

TEST(Controllers, AProportionalLoopLeavesTheClosedFormErrorAndIntegralActionRemovesIt)
{
    // Plant g0 / (tau s + 1) with u = K (r - y): at rest y = K g0 (r - y), so the error is
    // r / (1 + K g0). Sampled with T = 0.01 the loop's pole is a - (1 - a) K g0 = 0.82: stable.
    const double period = 0.01, gain = 4.0;
    Lag plant{2.0, 0.5, 0.0};
    PidController p = PidController::create(pid(gain, 0.0, 0.0, period)).take();
    for (int k = 0; k < 3000; ++k)
        plant.step(p.update(1.0, plant.y).value, 0.0, period);
    EXPECT_NEAR(1.0 - plant.y, 1.0 / (1.0 + gain * plant.g0), 1e-13);
    EXPECT_NEAR(1.0 - plant.y, 1.0 / 9.0, 1e-13);
    // With integral action the error is driven to zero (to rounding after 30 s), and the
    // integral alone holds the output the setpoint needs, r / g0.
    Lag second{2.0, 0.5, 0.0};
    PidController pi = PidController::create(pid(gain, 8.0, 0.0, period)).take();
    PidController::Output out;
    for (int k = 0; k < 3000; ++k) {
        out = pi.update(1.0, second.y);
        second.step(out.value, 0.0, period);
    }
    EXPECT_NEAR(second.y, 1.0, 1e-12);
    EXPECT_NEAR(out.integral, 1.0 / second.g0, 1e-12);
    EXPECT_NEAR(out.proportional, 0.0, 1e-11);
}

TEST(Controllers, AnIntegralThatWindsUpInSaturationOvershootsAndAClampedOneDoesNot)
{
    const WindupRun none = windup(PidOptions::AntiWindup::None), clamp = windup(PidOptions::AntiWindup::Clamp),
                    back = windup(PidOptions::AntiWindup::BackCalculation);
    // Without anti-windup the output is saturated at 1.2 from the first sample until long after
    // the setpoint is reached: the plant follows y = 1.2 (1 - e^-t) and crosses 1 at t = ln 6
    // = 1.79 s. Until then the integral has summed ki e:
    //     ki integral_0^{ln 6} (1 - 1.2 (1 - e^-t)) dt = 4 (1 - 0.2 ln 6) = 2.567,
    // plus ki T (e(0) - e(end)) / 2 = 0.02 of the backward rectangle rule: more than twice the
    // output limit. The output stays saturated until the negative error has integrated that
    // back down, and the plant overshoots towards 1.2 meanwhile.
    ASSERT_GT(none.signChange, 0);
    EXPECT_NEAR(none.signChange * 0.01, std::log(6.0), 0.01);  // one sample
    EXPECT_NEAR(none.maxIntegral, 4.0 * (1.0 - 0.2 * std::log(6.0)) + 0.02, 2e-3);
    EXPECT_EQ(none.firstUnsaturated, none.signChange + none.saturatedAfterSignChange);
    EXPECT_GT(none.saturatedAfterSignChange, 200);  // more than two seconds
    // Clamped, the integral is not advanced while the output is beyond the limit: it never
    // exceeds the limit, the output comes off the limit before the setpoint is reached (so
    // the approach is slower than the saturated one) and is never saturated once the error
    // has changed sign.
    ASSERT_GT(clamp.signChange, 0);
    EXPECT_LE(clamp.maxIntegral, 1.2);
    EXPECT_LT(clamp.firstUnsaturated, clamp.signChange);
    EXPECT_EQ(clamp.saturatedAfterSignChange, 0);
    EXPECT_GT(clamp.signChange, none.signChange);
    // Measured: overshoot 0.178 against 0.015 (a factor of 11.8), 2 %
    // settling time 5.37 s against 1.83 s (2.9); back-calculation with Tt = Ti = 0.5 s lies
    // between (0.035, 3.0 s).
    EXPECT_NEAR(none.overshoot / clamp.overshoot, 11.8, 0.6);
    EXPECT_NEAR(none.settled / clamp.settled, 2.93, 0.1);
    EXPECT_LT(none.overshoot, 0.2);  // the plant cannot pass the limit of its input
    EXPECT_LT(back.overshoot, 0.25 * none.overshoot);
    EXPECT_GT(back.overshoot, clamp.overshoot);
    EXPECT_LT(back.settled, none.settled);
    EXPECT_EQ(back.saturatedAfterSignChange, 0);
}

TEST(Controllers, TheDerivativeActsOnTheMeasurementAndFeelsNoSetpointStep)
{
    PidOptions o = pid(1.0, 0.0, 0.5, 0.001);
    PidController c = PidController::create(o).take();
    EXPECT_DOUBLE_EQ(c.update(0.0, 0.3).value, -0.3);
    EXPECT_DOUBLE_EQ(c.update(0.0, 0.3).value, -0.3);
    // The setpoint jumps by 1 with the measurement unchanged. A derivative on the error would
    // add kd * 1 / T = 500 for one sample; here the output moves by kp * 1 only.
    const PidController::Output step = c.update(1.0, 0.3);
    EXPECT_DOUBLE_EQ(step.derivative, 0.0);
    EXPECT_DOUBLE_EQ(step.value, 0.7);
    // A moving measurement is differentiated: 0.3 -> 0.31 in 1 ms is 10 /s, D = -0.5 * 10.
    EXPECT_NEAR(c.update(1.0, 0.31).derivative, -5.0, 1e-12);
}

TEST(Controllers, FeedforwardRemovesAKnownDisturbanceOnlyWhenItsGainIsRight)
{
    // The plant sees u + d with a constant, measured d; the setpoint is zero and there is no
    // integral action. At rest y = g0 (u + d) with u = -K y + kff d:
    //     y = g0 (1 + kff) d / (1 + K g0).
    // kff = -1 cancels the disturbance exactly; kff = 0 leaves g0 d / (1 + K g0); a gain that
    // is 20 % off leaves a fifth of that. Feedforward does not replace feedback.
    const double period = 0.01, gain = 4.0, d = 0.7;
    const auto residual = [&](double kff) {
        PidOptions o = pid(gain, 0.0, 0.0, period);
        o.feedforwardGain = kff;
        PidController c = PidController::create(o).take();
        Lag plant{2.0, 0.5, 0.0};
        for (int k = 0; k < 3000; ++k)
            plant.step(c.update(0.0, plant.y, d).value, d, period);
        return plant.y;
    };
    EXPECT_NEAR(residual(0.0), 2.0 * d / 9.0, 1e-13);
    EXPECT_NEAR(residual(-1.0), 0.0, 1e-15);
    EXPECT_NEAR(residual(-0.8), 0.2 * 2.0 * d / 9.0, 1e-13);
    EXPECT_GT(std::abs(residual(-0.8)), 0.03);
}

TEST(Controllers, AckermannPlacesThePolesOfADoubleIntegratorAndOfAMassSpringDamper)
{
    // x'' = u with u = -k1 x - k2 v: s^2 + k2 s + k1. Poles -2 +- 2j: s^2 + 4 s + 8, K = [8, 4].
    const std::vector<std::complex<double>> wanted{{-2.0, 2.0}, {-2.0, -2.0}};
    auto k = placePoles(doubleIntegrator(), wanted);
    ASSERT_TRUE(k) << k.message();
    EXPECT_NEAR(k.value()(0), 8.0, 1e-13);
    EXPECT_NEAR(k.value()(1), 4.0, 1e-13);
    EXPECT_LT(mismatch(closedLoopPoles(doubleIntegrator(), k.value()), wanted), 1e-9);

    // m x'' + c x' + k x = u: s^2 + (c + k2) / m s + (k + k1) / m. For s^2 + a1 s + a0:
    // K = [m a0 - k, m a1 - c].
    const double m = 0.5, c = 0.8, stiffness = 200.0;
    const LinearSystem msd = massSpringDamper(m, c, stiffness);
    const std::vector<std::complex<double>> fast{{-30.0, 40.0}, {-30.0, -40.0}};  // a1 = 60, a0 = 2500
    auto km = placePoles(msd, fast);
    ASSERT_TRUE(km) << km.message();
    EXPECT_NEAR(km.value()(0), m * 2500.0 - stiffness, 1e-10);
    EXPECT_NEAR(km.value()(1), m * 60.0 - c, 1e-12);
    EXPECT_LT(mismatch(closedLoopPoles(msd, km.value()), fast), 1e-9);
    // Two real poles.
    const std::vector<std::complex<double>> real{{-10.0, 0.0}, {-25.0, 0.0}};
    auto kr = placePoles(msd, real);
    ASSERT_TRUE(kr);
    EXPECT_LT(mismatch(closedLoopPoles(msd, kr.value()), real), 1e-9);

    // The sampled systems, poles in the z plane.
    auto sampled = discretize(msd, 0.005);
    ASSERT_TRUE(sampled);
    const std::vector<std::complex<double>> inside{{0.6, 0.3}, {0.6, -0.3}};
    auto kd = placePoles(sampled.value(), inside);
    ASSERT_TRUE(kd) << kd.message();
    EXPECT_LT(mismatch(closedLoopPoles(sampled.value(), kd.value()), inside), 1e-9);
    // Deadbeat: both poles at the origin, the state is zero after two samples.
    auto integrator = discretize(doubleIntegrator(), 0.1);
    auto deadbeat = placePoles(integrator.value(), {{0.0, 0.0}, {0.0, 0.0}});
    ASSERT_TRUE(deadbeat) << deadbeat.message();
    Eigen::VectorXd x(2);
    x << 1.0, -0.5;
    for (int i = 0; i < 2; ++i)
        x = (integrator.value().A - integrator.value().B * deadbeat.value()) * x;
    EXPECT_LT(x.norm(), 1e-12);

    // A third-order system (the mass with a first-order actuator lag), three poles.
    LinearSystem third;
    third.A = Eigen::MatrixXd::Zero(3, 3);
    third.A.topLeftCorner(2, 2) = msd.A;
    third.A(1, 2) = 1.0 / m;
    third.A(2, 2) = -50.0;
    third.B = Eigen::MatrixXd::Zero(3, 1);
    third.B(2, 0) = 50.0;
    third.C = Eigen::MatrixXd::Zero(1, 3);
    third.C(0, 0) = 1.0;
    const std::vector<std::complex<double>> three{{-40.0, 0.0}, {-25.0, 30.0}, {-25.0, -30.0}};
    auto k3 = placePoles(third, three);
    ASSERT_TRUE(k3) << k3.message();
    EXPECT_LT(mismatch(closedLoopPoles(third, k3.value()), three), 1e-9);
}

TEST(Controllers, PolePlacementIsRefusedWhenItCannotBeDone)
{
    // Two identical uncoupled modes on one input: the difference mode cannot be moved.
    LinearSystem twin;
    twin.A = Eigen::MatrixXd::Zero(4, 4);
    twin.A(0, 1) = twin.A(2, 3) = 1.0;
    twin.A(1, 0) = twin.A(3, 2) = -9.0;
    twin.B = Eigen::MatrixXd::Zero(4, 1);
    twin.B(1, 0) = twin.B(3, 0) = 1.0;
    twin.C = Eigen::MatrixXd::Zero(1, 4);
    twin.C(0, 0) = 1.0;
    auto refused = placePoles(twin, {{-1.0, 0.0}, {-2.0, 0.0}, {-3.0, 0.0}, {-4.0, 0.0}});
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("not controllable"), std::string::npos) << refused.message();
    EXPECT_NE(refused.message().find("rank 2 of 4"), std::string::npos) << refused.message();
    // The wrong number of poles; a complex pole without its conjugate; no such input.
    EXPECT_FALSE(placePoles(doubleIntegrator(), {{-1.0, 0.0}}));
    EXPECT_FALSE(placePoles(doubleIntegrator(), {{-1.0, 1.0}, {-1.0, 0.0}}));
    EXPECT_FALSE(placePoles(doubleIntegrator(), {{-1.0, 1.0}, {-2.0, -1.0}}));
    EXPECT_FALSE(placePoles(doubleIntegrator(), {{-1.0, 0.0}, {-2.0, 0.0}}, 1));
    EXPECT_TRUE(closedLoopPoles(doubleIntegrator(), Eigen::RowVectorXd::Zero(3)).empty());
}

TEST(Controllers, TheReferenceGainGivesUnitDcGainAndIsRefusedForAnOutputWithoutOne)
{
    // m x'' + c x' + k x = -k1 x - k2 v + N r: at rest (k + k1) x = N r, so N = k + k1 = m a0.
    const double m = 0.5, c = 0.8, stiffness = 200.0;
    const LinearSystem msd = massSpringDamper(m, c, stiffness);
    auto k = placePoles(msd, {{-30.0, 40.0}, {-30.0, -40.0}});
    ASSERT_TRUE(k);
    auto n = referenceGain(msd, k.value(), 0);
    ASSERT_TRUE(n) << n.message();
    EXPECT_NEAR(n.value(), m * 2500.0, 1e-9);
    // The speed has no steady value under a constant reference: refused, not answered.
    auto speed = referenceGain(msd, k.value(), 1);
    ASSERT_FALSE(speed);
    EXPECT_NE(speed.message().find("DC gain"), std::string::npos);
    // Discrete: the sampled loop run to rest settles on the reference.
    auto sampled = discretize(msd, 0.005);
    auto kd = placePoles(sampled.value(), {{0.6, 0.3}, {0.6, -0.3}});
    auto nd = referenceGain(sampled.value(), kd.value(), 0);
    ASSERT_TRUE(nd) << nd.message();
    Eigen::VectorXd x = Eigen::VectorXd::Zero(2);
    for (int i = 0; i < 200; ++i)  // the poles have the radius 0.67: 0.67^200 is far below rounding
        x = sampled.value().A * x + sampled.value().B * (-(kd.value() * x)(0) + nd.value() * 0.25);
    EXPECT_NEAR(x(0), 0.25, 1e-14);
    EXPECT_NEAR(x(1), 0.0, 1e-12);
    // A closed loop with a pole at the origin has no steady state: K = 0 on a double integrator.
    EXPECT_FALSE(referenceGain(doubleIntegrator(), Eigen::RowVectorXd::Zero(2), 0));
    EXPECT_FALSE(referenceGain(msd, Eigen::RowVectorXd::Zero(3), 0));
}

TEST(Controllers, ObserverGainsFollowByDuality)
{
    // A - L C with C = [1, 0]: [[-l1, 1], [-k/m - l2, -c/m]], characteristic polynomial
    // s^2 + (l1 + c/m) s + (k/m + l2 + l1 c/m). For s^2 + a1 s + a0:
    //     l1 = a1 - c/m,  l2 = a0 - k/m - l1 c/m.
    const double m = 0.5, c = 0.8, stiffness = 200.0;
    const LinearSystem msd = massSpringDamper(m, c, stiffness);
    const std::vector<std::complex<double>> wanted{{-80.0, 60.0}, {-80.0, -60.0}};  // a1 = 160, a0 = 10000
    auto l = placeObserverPoles(msd, wanted, 0);
    ASSERT_TRUE(l) << l.message();
    const double l1 = 160.0 - c / m, l2 = 10000.0 - stiffness / m - l1 * c / m;
    EXPECT_NEAR(l.value()(0), l1, 1e-10);
    EXPECT_NEAR(l.value()(1), l2, 1e-8);
    LinearSystem error;
    error.A = msd.A - l.value() * msd.C.row(0);
    EXPECT_LT(mismatch(poles(error), wanted), 1e-9);
    // From the speed alone the position of a double integrator cannot be reconstructed.
    auto refused = placeObserverPoles(doubleIntegrator(), wanted, 1);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("not observable"), std::string::npos) << refused.message();
    EXPECT_FALSE(placeObserverPoles(msd, wanted, 5));
}
