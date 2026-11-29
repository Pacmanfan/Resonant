// Linear state-space models (REQ-CHAT-20261128-127): the linearization of a nonlinear model,
// the zero-order-hold discretization, the matrix exponential, the Kalman rank tests, poles,
// the frequency response and the stability margins, each against a closed form.
#include "control/LinearSystem.h"
#include "oscillators/NonlinearNetwork.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::control;

namespace {

constexpr double kPi = 3.14159265358979323846;

LinearSystem makeSystem(const Eigen::MatrixXd& a, const Eigen::MatrixXd& b, const Eigen::MatrixXd& c)
{
    LinearSystem s;
    s.A = a;
    s.B = b;
    s.C = c;
    return s;
}

// Two uncoupled oscillators x1'' + w1^2 x1 = b1 u, x2'' + w2^2 x2 = b2 u; states (x1, v1, x2, v2).
LinearSystem twoModes(double w1, double w2, double b1, double b2, const Eigen::RowVectorXd& c)
{
    Eigen::MatrixXd a = Eigen::MatrixXd::Zero(4, 4), b = Eigen::MatrixXd::Zero(4, 1);
    a(0, 1) = 1.0;
    a(1, 0) = -w1 * w1;
    a(2, 3) = 1.0;
    a(3, 2) = -w2 * w2;
    b(1, 0) = b1;
    b(3, 0) = b2;
    return makeSystem(a, b, c);
}

}  // namespace

TEST(LinearSystem, TheLinearizationOfADuffingOscillatorAboutADisplacedEquilibriumIsTheAnalyticJacobian)
{
    // m x'' + c x' + k x + alpha x^3 = F. Under a static force F the equilibrium is the real
    // root of k x0 + alpha x0^3 = F, and with the states (x, v):
    //   A = [[0, 1], [-(k + 3 alpha x0^2) / m, -c / m]],  B = [0, 1 / m]^T.
    // The outputs are position, speed, acceleration a = (F - c v - k x - alpha x^3) / m, the
    // stored energy E = m v^2 / 2 + k x^2 / 2 + alpha x^4 / 4 and the dissipated power
    // P = c v^2, so
    //   C = [[1, 0], [0, 1], [-(k + 3 alpha x0^2) / m, -c / m], [k x0 + alpha x0^3, m v0 = 0], [0, 2 c v0 = 0]],
    //   D = [0, 0, 1 / m, 0, 0]^T.
    const double m = 2.0, c = 0.3, k = 50.0, alpha = 4000.0, force = 30.0;
    double x0 = 0.1;
    for (int i = 0; i < 50; ++i)  // Newton
        x0 -= (k * x0 + alpha * x0 * x0 * x0 - force) / (k + 3 * alpha * x0 * x0);
    ASSERT_NEAR(k * x0 + alpha * x0 * x0 * x0, force, 1e-12);
    auto model = oscillators::stateModel(oscillators::duffingNetwork({m, c, k, alpha}));
    ASSERT_TRUE(model) << model.message();
    auto lin = linearize(model.value(), {x0, 0.0}, {force});
    ASSERT_TRUE(lin) << lin.message();
    const LinearSystem& s = lin.value().system;
    ASSERT_TRUE(s.validate());
    const double kt = k + 3 * alpha * x0 * x0;  // the tangent stiffness: here about 4.3 k
    EXPECT_GT(kt, 4.0 * k);
    // Central differences with h = 6e-6: the truncation error of the cubic term is
    // alpha h^2 / m = 7e-8 1/s^2 on an entry of 108 1/s^2, the rounding error eps |f| / h = 5e-10.
    const double tol = 5e-7;
    EXPECT_NEAR(s.A(0, 0), 0.0, tol);
    EXPECT_NEAR(s.A(0, 1), 1.0, tol);
    EXPECT_NEAR(s.A(1, 0), -kt / m, tol);
    EXPECT_NEAR(s.A(1, 1), -c / m, tol);
    EXPECT_NEAR(s.B(0, 0), 0.0, tol);
    EXPECT_NEAR(s.B(1, 0), 1.0 / m, tol);
    ASSERT_EQ(s.outputs(), 5);
    EXPECT_NEAR(s.C(0, 0), 1.0, tol);
    EXPECT_NEAR(s.C(0, 1), 0.0, tol);
    EXPECT_NEAR(s.C(1, 0), 0.0, tol);
    EXPECT_NEAR(s.C(1, 1), 1.0, tol);
    EXPECT_NEAR(s.C(2, 0), -kt / m, tol);
    EXPECT_NEAR(s.C(2, 1), -c / m, tol);
    EXPECT_NEAR(s.C(3, 0), force, tol);
    EXPECT_NEAR(s.C(3, 1), 0.0, tol);
    EXPECT_NEAR(s.D(0, 0), 0.0, tol);
    EXPECT_NEAR(s.D(2, 0), 1.0 / m, tol);
    EXPECT_NEAR(s.D(3, 0), 0.0, tol);
    EXPECT_NEAR(s.C(4, 0), 0.0, tol);  // P = c v^2 is stationary at rest: the linearized loop sees no dissipated power
    EXPECT_NEAR(s.C(4, 1), 0.0, tol);
    EXPECT_NEAR(s.D(4, 0), 0.0, tol);
    EXPECT_EQ(s.outputNames[4], "dissipated-power");
    EXPECT_EQ(s.stateNames, (std::vector<std::string>{"x.displacement", "x.velocity"}));
    EXPECT_EQ(s.inputNames, (std::vector<std::string>{"x.force"}));
    EXPECT_EQ(s.outputNames[2], "x.acceleration");
    EXPECT_DOUBLE_EQ(s.sampleTime, 0.0);
    EXPECT_TRUE(lin.value().equilibrium);
    EXPECT_LT(lin.value().residual, 1e-12);
    EXPECT_NE(lin.value().scope.find("local"), std::string::npos);
    EXPECT_NE(lin.value().scope.find("about an equilibrium"), std::string::npos);

    // The same state without the force is not an equilibrium: the residual is the
    // acceleration F / m, and the result says so (the Jacobian is the same).
    auto moving = linearize(model.value(), {x0, 0.0}, {0.0});
    ASSERT_TRUE(moving);
    EXPECT_FALSE(moving.value().equilibrium);
    EXPECT_NEAR(moving.value().residual, force / m, 1e-12);
    EXPECT_NE(moving.value().scope.find("NOT an equilibrium"), std::string::npos);
    EXPECT_NEAR(moving.value().system.A(1, 0), -kt / m, tol);

    // Refused: an operating point of the wrong size, or one that is not finite.
    EXPECT_FALSE(linearize(model.value(), {x0}, {force}));
    EXPECT_FALSE(linearize(model.value(), {x0, 0.0}, {}));
    EXPECT_FALSE(linearize(model.value(), {x0, std::nan("")}, {force}));
}

TEST(LinearSystem, TheMatrixExponentialOfARotationGeneratorAndOfANilpotentMatrix)
{
    // exp([[0, -a], [a, 0]]) = [[cos a, -sin a], [sin a, cos a]].
    for (double angle : {0.3, 2.0, 40.0}) {  // 40 rad: seven squarings
        Eigen::MatrixXd g(2, 2);
        g << 0.0, -angle, angle, 0.0;
        const Eigen::MatrixXd e = matrixExponential(g);
        // The Taylor series of the scaled matrix is summed to rounding; each squaring doubles
        // the rounding error: 2^7 eps = 3e-14 for the largest angle.
        const double tol = angle > 10 ? 1e-13 : 4e-16;
        EXPECT_NEAR(e(0, 0), std::cos(angle), tol);
        EXPECT_NEAR(e(0, 1), -std::sin(angle), tol);
        EXPECT_NEAR(e(1, 0), std::sin(angle), tol);
        EXPECT_NEAR(e(1, 1), std::cos(angle), tol);
    }
    // N with N^3 = 0: exp(N) = I + N + N^2 / 2 exactly.
    Eigen::MatrixXd n = Eigen::MatrixXd::Zero(3, 3);
    n(0, 1) = 2.0;
    n(1, 2) = 3.0;
    n(0, 2) = -1.0;
    const Eigen::MatrixXd expected = Eigen::MatrixXd::Identity(3, 3) + n + 0.5 * n * n;
    EXPECT_LT((matrixExponential(n) - expected).cwiseAbs().maxCoeff(), 1e-15);
    EXPECT_DOUBLE_EQ(expected(0, 2), 2.0);  // -1 + 2 * 3 / 2
    // A diagonal matrix, a large negative entry included, and exp(M) exp(-M) = I.
    Eigen::MatrixXd d = Eigen::MatrixXd::Zero(2, 2);
    d(0, 0) = -30.0;
    d(1, 1) = 1.5;
    const Eigen::MatrixXd ed = matrixExponential(d);
    EXPECT_NEAR(ed(0, 0) / std::exp(-30.0), 1.0, 1e-12);
    EXPECT_NEAR(ed(1, 1) / std::exp(1.5), 1.0, 1e-12);
    Eigen::MatrixXd full(3, 3);
    full << 0.2, -1.0, 0.5, 0.7, 0.1, -0.3, -0.4, 0.9, -0.6;
    EXPECT_LT((matrixExponential(full) * matrixExponential(-full) - Eigen::MatrixXd::Identity(3, 3)).cwiseAbs().maxCoeff(), 1e-14);
    EXPECT_NEAR(matrixExponential(full).determinant(), std::exp(full.trace()), 1e-14);  // det e^M = e^{tr M}
    EXPECT_EQ(matrixExponential(Eigen::MatrixXd::Zero(2, 3)).size(), 0);
    EXPECT_TRUE(std::isnan(matrixExponential(Eigen::MatrixXd::Constant(2, 2, std::nan("")))(0, 0)));
}

TEST(LinearSystem, TheZeroOrderHoldOfADoubleIntegratorAndOfAFirstOrderLag)
{
    // x'' = u: Ad = [[1, T], [0, 1]], Bd = [T^2 / 2, T]^T (the response to a constant u over T).
    Eigen::MatrixXd a(2, 2), b(2, 1), c(1, 2);
    a << 0.0, 1.0, 0.0, 0.0;
    b << 0.0, 1.0;
    c << 1.0, 0.0;
    const double period = 0.25;
    auto d = discretize(makeSystem(a, b, c), period);
    ASSERT_TRUE(d) << d.message();
    EXPECT_DOUBLE_EQ(d.value().sampleTime, period);
    EXPECT_NEAR(d.value().A(0, 0), 1.0, 1e-15);
    EXPECT_NEAR(d.value().A(0, 1), period, 1e-15);
    EXPECT_NEAR(d.value().A(1, 0), 0.0, 1e-15);
    EXPECT_NEAR(d.value().A(1, 1), 1.0, 1e-15);
    EXPECT_NEAR(d.value().B(0, 0), period * period / 2, 1e-15);
    EXPECT_NEAR(d.value().B(1, 0), period, 1e-15);
    EXPECT_EQ(d.value().C, c);
    // x' = -a x + b u: Ad = e^{-aT}, Bd = (1 - e^{-aT}) b / a.
    const double rate = 3.0, gain = 2.0;
    const auto one = [](double v) { return Eigen::MatrixXd::Constant(1, 1, v); };
    auto lag = discretize(makeSystem(one(-rate), one(gain), one(1.0)), period);
    ASSERT_TRUE(lag);
    EXPECT_NEAR(lag.value().A(0, 0), std::exp(-rate * period), 1e-15);
    EXPECT_NEAR(lag.value().B(0, 0), (1 - std::exp(-rate * period)) * gain / rate, 1e-15);
    // Its frequency response at z = e^{jwT} is Bd / (z - Ad); the continuous one b / (jw + a).
    const double w = 1.7;
    const std::complex<double> z = std::polar(1.0, w * period);
    const std::complex<double> gd = frequencyResponse(lag.value(), w), expected = lag.value().B(0, 0) / (z - lag.value().A(0, 0));
    EXPECT_NEAR(std::abs(gd - expected), 0.0, 1e-15);
    // Refused: discretizing twice, a sample time that is not positive.
    EXPECT_FALSE(discretize(lag.value(), period));
    EXPECT_FALSE(discretize(makeSystem(a, b, c), 0.0));
    // The sizes are checked.
    LinearSystem bad = makeSystem(a, Eigen::MatrixXd::Zero(3, 1), c);
    EXPECT_FALSE(bad.validate());
    EXPECT_FALSE(discretize(bad, period));
    bad = makeSystem(a, b, c);
    bad.D = Eigen::MatrixXd::Zero(2, 2);
    EXPECT_FALSE(bad.validate());
    bad = makeSystem(a, b, c);
    bad.stateNames = {"only one"};
    EXPECT_FALSE(bad.validate());
}

TEST(LinearSystem, ControllabilityIsLostWhenOneInputDrivesTwoIdenticalUncoupledModes)
{
    Eigen::RowVectorXd c(4);
    c << 1.0, 0.0, 1.0, 0.0;
    // Two different modes on one input: every state can be reached.
    const RankTest different = controllability(twoModes(3.0, 5.0, 1.0, 1.0, c));
    EXPECT_EQ(different.rank, 4);
    EXPECT_TRUE(different.full);
    EXPECT_EQ(different.deficiency(), 0);
    EXPECT_EQ(different.singularValues.size(), 4u);
    EXPECT_LT(different.conditionNumber, 1e3);
    // Identical modes respond identically to the one input: their difference (x1 - x2,
    // v1 - v2) cannot be moved, two directions are unreachable. The singular values of the
    // lost directions are zero to rounding, twelve orders below the others.
    const RankTest identical = controllability(twoModes(3.0, 3.0, 1.0, 1.0, c));
    EXPECT_EQ(identical.rank, 2);
    EXPECT_FALSE(identical.full);
    EXPECT_EQ(identical.deficiency(), 2);
    EXPECT_LT(identical.singularValues[2], 1e-12 * identical.singularValues[0]);
    EXPECT_GT(identical.singularValues[1], 1e-2 * identical.singularValues[0]);
    // A mode the input does not touch at all is lost too.
    EXPECT_EQ(controllability(twoModes(3.0, 5.0, 1.0, 0.0, c)).rank, 2);
    // The rank does not depend on the time scale (rad/s or rad/ms): modes at 3000 and 5000 rad/s.
    EXPECT_TRUE(controllability(twoModes(3000.0, 5000.0, 1.0, 1.0, c)).full);
    EXPECT_EQ(controllability(twoModes(3000.0, 3000.0, 1.0, 1.0, c)).rank, 2);
    // No input: nothing is reachable.
    LinearSystem none = twoModes(3.0, 5.0, 1.0, 1.0, c);
    none.B.resize(4, 0);
    EXPECT_EQ(controllability(none).rank, 0);
}

TEST(LinearSystem, ObservabilityIsLostWhenTheOutputCannotSeeAState)
{
    // The sum of two different modes shows both; the output of the first alone says nothing
    // about the second (two unobservable states).
    Eigen::RowVectorXd both(4), first(4);
    both << 1.0, 0.0, 1.0, 0.0;
    first << 1.0, 0.0, 0.0, 0.0;
    EXPECT_TRUE(observability(twoModes(3.0, 5.0, 1.0, 1.0, both)).full);
    const RankTest hidden = observability(twoModes(3.0, 5.0, 1.0, 1.0, first));
    EXPECT_EQ(hidden.rank, 2);
    EXPECT_EQ(hidden.deficiency(), 2);
    EXPECT_FALSE(hidden.full);
    // The sum of two identical modes cannot tell them apart.
    EXPECT_EQ(observability(twoModes(3.0, 3.0, 1.0, 1.0, both)).rank, 2);
    // A double integrator: the position shows the velocity (its slope), the velocity does
    // not show the position (an unknown constant).
    Eigen::MatrixXd a(2, 2), b(2, 1), position(1, 2), velocity(1, 2);
    a << 0.0, 1.0, 0.0, 0.0;
    b << 0.0, 1.0;
    position << 1.0, 0.0;
    velocity << 0.0, 1.0;
    EXPECT_TRUE(observability(makeSystem(a, b, position)).full);
    EXPECT_EQ(observability(makeSystem(a, b, velocity)).rank, 1);
    EXPECT_TRUE(std::isinf(observability(makeSystem(a, b, velocity)).conditionNumber) || observability(makeSystem(a, b, velocity)).conditionNumber > 1e12);
    EXPECT_EQ(observability(makeSystem(a, b, Eigen::MatrixXd())).rank, 0);
}

TEST(LinearSystem, ThePolesAndTheFrequencyResponseOfAMassSpringDamper)
{
    // m x'' + c x' + k x = F: wn = sqrt(k / m), zeta = c / (2 sqrt(k m)), poles
    // -zeta wn +- j wn sqrt(1 - zeta^2); G(jw) = 1 / (k - m w^2 + j c w) from force to position.
    const double m = 0.5, c = 0.8, k = 200.0;
    const double wn = std::sqrt(k / m), zeta = c / (2 * std::sqrt(k * m));
    auto model = oscillators::stateModel(oscillators::duffingNetwork({m, c, k, 0.0}));
    ASSERT_TRUE(model) << model.message();
    auto lin = linearize(model.value(), {0.0, 0.0}, {0.0});
    ASSERT_TRUE(lin);
    const LinearSystem& s = lin.value().system;
    std::vector<std::complex<double>> p = poles(s);
    ASSERT_EQ(p.size(), 2u);
    std::sort(p.begin(), p.end(), [](auto a, auto b) { return a.imag() < b.imag(); });
    // The model is linear, so the central differences are exact up to rounding eps |f| / h:
    // 1e-16 * 400 / 6e-6 = 7e-9 on the entries of A.
    EXPECT_NEAR(p[0].real(), -zeta * wn, 1e-7);
    EXPECT_NEAR(p[1].real(), -zeta * wn, 1e-7);
    EXPECT_NEAR(p[0].imag(), -wn * std::sqrt(1 - zeta * zeta), 1e-7);
    EXPECT_NEAR(p[1].imag(), wn * std::sqrt(1 - zeta * zeta), 1e-7);
    EXPECT_TRUE(stable(s));
    for (double w : {1.0, wn, 3.0 * wn}) {
        const std::complex<double> expected = 1.0 / std::complex<double>(k - m * w * w, c * w);
        EXPECT_NEAR(std::abs(frequencyResponse(s, w, 0, 0) - expected) / std::abs(expected), 0.0, 1e-8) << w;
        // The speed output is jw times the position; the acceleration (jw)^2 times it (D = 1 / m is in it).
        EXPECT_NEAR(std::abs(frequencyResponse(s, w, 0, 1) - std::complex<double>(0, w) * expected) / std::abs(w * expected), 0.0, 1e-8);
        EXPECT_NEAR(std::abs(frequencyResponse(s, w, 0, 2) + w * w * expected) / std::abs(w * w * expected), 0.0, 1e-8);
    }
    EXPECT_TRUE(std::isnan(frequencyResponse(s, 1.0, 1, 0).real()));  // there is no second input
    EXPECT_TRUE(std::isnan(frequencyResponse(s, 1.0, 0, 9).real()));

    // Sampled, the poles are e^{pT}: inside the unit circle at the radius e^{-zeta wn T}.
    const double period = 0.01;
    auto d = discretize(s, period);
    ASSERT_TRUE(d);
    for (const std::complex<double>& z : poles(d.value()))
        EXPECT_NEAR(std::abs(z), std::exp(-zeta * wn * period), 1e-9);
    EXPECT_TRUE(stable(d.value()));

    // Negative damping: unstable; no damping: on the boundary, which is not strictly stable
    // (set exactly, a computed eigenvalue of such a matrix has a real part of rounding size).
    auto negative = linearize(oscillators::stateModel(oscillators::duffingNetwork({m, 0.0, k, 0.0})).value(), {0.0, 0.0}, {0.0});
    ASSERT_TRUE(negative);
    LinearSystem u = negative.value().system;
    u.A(1, 1) = 0.1;
    EXPECT_FALSE(stable(u));
    LinearSystem integrator;
    integrator.A = Eigen::MatrixXd::Zero(1, 1);
    EXPECT_FALSE(stable(integrator));  // a pole at the origin
    integrator.sampleTime = 0.1;
    integrator.A(0, 0) = 1.0;
    EXPECT_FALSE(stable(integrator));  // a pole at z = 1
    integrator.A(0, 0) = 0.999;
    EXPECT_TRUE(stable(integrator));
}

TEST(LinearSystem, TheMarginsOfAThirdOrderLoopAndOfAnIntegratorWithADelay)
{
    // L(s) = K / (s (s + 1)(s + 2)). L(jw) = K / (-3 w^2 + j w (2 - w^2)): real at
    // w = sqrt(2), where L = -K / 6, so the gain margin is 6 / K. The gain crossover is the
    // root of w^2 (w^2 + 1)(w^2 + 4) = K^2 (found here by Newton), and the phase margin
    // 180 - 90 - atan(w) - atan(w / 2) degrees.
    const double gain = 2.0;
    const auto loop = [&](double w) {
        const std::complex<double> s(0.0, w);
        return gain / (s * (s + 1.0) * (s + 2.0));
    };
    const Margins m = stabilityMargins(loop, 1e-3, 1e3);
    ASSERT_TRUE(m.valid);
    ASSERT_TRUE(m.hasPhaseCrossover);
    ASSERT_TRUE(m.hasGainCrossover);
    // Bisection to the resolution of the frequency: relative errors of 1e-15 in w; 1e-12 allows
    // for the conditioning of the functions.
    EXPECT_NEAR(m.phaseCrossover, std::sqrt(2.0), 1e-12);
    EXPECT_NEAR(m.gainMargin, 6.0 / gain, 1e-12);
    EXPECT_NEAR(m.gainMarginDb, 20 * std::log10(3.0), 1e-11);
    double w = 1.0;
    for (int i = 0; i < 60; ++i) {
        const double f = w * w * (w * w + 1) * (w * w + 4) - gain * gain, df = 6 * std::pow(w, 5) + 20 * std::pow(w, 3) + 8 * w;
        w -= f / df;
    }
    EXPECT_NEAR(m.gainCrossover, w, 1e-12);
    const double pm = 90.0 - (std::atan(w) + std::atan(w / 2)) * 180 / kPi;
    EXPECT_NEAR(m.phaseMarginDeg, pm, 1e-10);
    EXPECT_GT(pm, 30.0);
    EXPECT_NEAR(m.delayMargin, pm * kPi / 180 / w, 1e-12);
    EXPECT_EQ(m.gainCrossovers.size(), 1u);
    EXPECT_EQ(m.phaseCrossovers.size(), 1u);
    EXPECT_NE(m.scope.find("LINEAR loop"), std::string::npos);
    // At K = 6 the loop is on the boundary (gain margin 1); above it the margins are negative.
    const Margins unstable = stabilityMargins([&](double f) { return loop(f) * 6.0; }, 1e-3, 1e3);  // K = 12
    EXPECT_NEAR(unstable.gainMargin, 0.5, 1e-12);
    EXPECT_LT(unstable.phaseMarginDeg, 0.0);
    EXPECT_DOUBLE_EQ(unstable.delayMargin, 0.0);  // no delay is tolerated

    // L(s) = e^{-s tau} / s: |L| = 1 at w = 1, arg L = -90 degrees - w tau, so the phase
    // margin is 90 - tau 180 / pi degrees and the delay margin pi / 2 - tau. The phase reaches
    // -180 degrees first at w = pi / (2 tau), where |L| = 2 tau / pi: gain margin pi / (2 tau).
    const double tau = 0.3;
    const Margins delay = stabilityMargins([&](double f) { return std::polar(1.0, -f * tau) / std::complex<double>(0.0, f); }, 1e-2, 1e2);
    ASSERT_TRUE(delay.hasGainCrossover);
    ASSERT_TRUE(delay.hasPhaseCrossover);
    EXPECT_NEAR(delay.gainCrossover, 1.0, 1e-12);
    EXPECT_NEAR(delay.phaseMarginDeg, 90.0 - tau * 180 / kPi, 1e-10);
    EXPECT_NEAR(delay.delayMargin, kPi / 2 - tau, 1e-12);
    EXPECT_NEAR(delay.phaseCrossover, kPi / (2 * tau), 1e-11);
    EXPECT_NEAR(delay.gainMargin, kPi / (2 * tau), 1e-11);
    // The further crossings of the negative real axis (w tau = pi / 2 + 2 pi k) have larger margins.
    EXPECT_GT(delay.phaseCrossovers.size(), 3u);
    EXPECT_NEAR(delay.phaseCrossovers[1], 5 * kPi / (2 * tau), 1e-9);
    // A delay beyond the margin: the phase margin is negative.
    const Margins late = stabilityMargins([&](double f) { return std::polar(1.0, -f * 2.0) / std::complex<double>(0.0, f); }, 1e-2, 1e2);
    EXPECT_NEAR(late.phaseMarginDeg, 90.0 - 2.0 * 180 / kPi, 1e-10);
    EXPECT_LT(late.gainMargin, 1.0);

    // A first-order lag of gain 0.5 never reaches |L| = 1 or -180 degrees: infinite margins, flagged.
    const Margins none = stabilityMargins([](double f) { return 0.5 / std::complex<double>(1.0, f); }, 1e-3, 1e3);
    EXPECT_TRUE(none.valid);
    EXPECT_FALSE(none.hasGainCrossover);
    EXPECT_FALSE(none.hasPhaseCrossover);
    EXPECT_TRUE(std::isinf(none.gainMargin));
    EXPECT_TRUE(std::isinf(none.phaseMarginDeg));
    EXPECT_TRUE(std::isinf(none.delayMargin));
    // An undamped resonance in the loop: Im L changes sign through the pole, which is not a
    // phase crossover (|L| is unbounded there, not on the negative real axis).
    const auto undamped = [](double f) { return 0.1 / std::complex<double>(4.0 - f * f, 0.0) + std::complex<double>(0.0, -1e-3 * (2.0 - f)); };
    const Margins resonance = stabilityMargins(undamped, 1e-2, 1e2);
    for (double f : resonance.phaseCrossovers)
        EXPECT_GT(std::abs(f - 2.0), 1e-6);
    // Unusable arguments are refused, not answered.
    const Margins bad = stabilityMargins(loop, 0.0, 10.0);
    EXPECT_FALSE(bad.valid);
    EXPECT_FALSE(bad.reason.empty());
    EXPECT_TRUE(std::isnan(bad.gainMargin));
    EXPECT_FALSE(stabilityMargins({}, 1.0, 10.0).valid);
    EXPECT_FALSE(stabilityMargins(loop, 10.0, 1.0).valid);
}
