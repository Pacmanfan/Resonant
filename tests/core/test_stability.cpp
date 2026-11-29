// Stability and bifurcation analysis (REQ-CHAT-20261128-124, RES-ADS-008, RES-ADS-009):
// equilibria against closed-form eigenvalues, a Hopf bifurcation and a limit cycle of the
// van der Pol oscillator against its perturbation series, Floquet multipliers and the
// period-doubling edges of the Mathieu equation against its first-order tongue, and an
// unstable periodic response no time integration reaches.
#include "dynamics/Stability.h"
#include "oscillators/Nonlinear.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::dynamics;

namespace {

constexpr double kPi = 3.14159265358979323846;

// x'' + c x' - k x + a x^3 = 0: two wells at +-sqrt(k / a), a hilltop at 0.
Field doubleWell(double c, double k, double a)
{
    return [=](const Vector& x, Vector& dx) {
        dx.resize(2);
        dx[0] = x[1];
        dx[1] = -c * x[1] + k * x[0] - a * x[0] * x[0] * x[0];
    };
}

// x'' - mu (1 - x^2) x' + x = 0
Field vanDerPol(double mu)
{
    return [=](const Vector& x, Vector& dx) {
        dx.resize(2);
        dx[0] = x[1];
        dx[1] = mu * (1.0 - x[0] * x[0]) * x[1] - x[0];
    };
}

}  // namespace

TEST(Stability, EquilibriaOfADoubleWellHaveTheirClosedFormEigenvalues)
{
    const double c = 0.3, k = 2.0, a = 0.5;
    const Field f = doubleWell(c, k, a);
    // The hilltop: eigenvalues (-c +- sqrt(c^2 + 4 k)) / 2, one positive: a saddle.
    auto top = findEquilibrium(f, {0.05, 0.0});
    ASSERT_TRUE(top) << top.message();
    EXPECT_NEAR(top.value().state[0], 0.0, 1e-9);
    EXPECT_EQ(top.value().classification, "saddle");
    EXPECT_FALSE(top.value().stable);
    EXPECT_NEAR(top.value().eigenvalues[0].real(), 0.5 * (-c + std::sqrt(c * c + 4 * k)), 1e-6);
    EXPECT_NEAR(top.value().eigenvalues[1].real(), 0.5 * (-c - std::sqrt(c * c + 4 * k)), 1e-6);
    // A well: the tangent stiffness is 2 k, eigenvalues (-c +- i sqrt(8 k - c^2)) / 2: a stable focus.
    auto well = findEquilibrium(f, {1.6, 0.1});
    ASSERT_TRUE(well) << well.message();
    EXPECT_NEAR(well.value().state[0], std::sqrt(k / a), 1e-8);
    EXPECT_EQ(well.value().classification, "stable focus");
    EXPECT_TRUE(well.value().stable);
    EXPECT_NEAR(well.value().eigenvalues[0].real(), -0.5 * c, 1e-6);
    EXPECT_NEAR(std::abs(well.value().eigenvalues[0].imag()), 0.5 * std::sqrt(8 * k - c * c), 1e-6);
    // The statement is local, and says so.
    EXPECT_NE(well.value().scope.find("local"), std::string::npos);
    EXPECT_NE(well.value().scope.find("basin"), std::string::npos);
    // Overdamped: a stable node. Undamped: the linearization does not decide.
    EXPECT_EQ(findEquilibrium(doubleWell(9.0, k, a), {1.9, 0.0}).value().classification, "stable node");
    auto centre = findEquilibrium(doubleWell(0.0, k, a), {1.9, 0.0});
    ASSERT_TRUE(centre);
    EXPECT_FALSE(centre.value().hyperbolic);
    EXPECT_FALSE(centre.value().stable);
    EXPECT_NE(centre.value().classification.find("inconclusive"), std::string::npos);
    // The Jacobian itself.
    const Eigen::MatrixXd j = jacobian(f, {1.0, 0.5});
    EXPECT_NEAR(j(0, 1), 1.0, 1e-9);
    EXPECT_NEAR(j(1, 0), k - 3 * a, 1e-7);
    EXPECT_NEAR(j(1, 1), -c, 1e-9);
    // No equilibrium: x' = 1 + x^2.
    const Field none = [](const Vector& x, Vector& dx) {
        dx.resize(1);
        dx[0] = 1.0 + x[0] * x[0];
    };
    EXPECT_FALSE(findEquilibrium(none, {0.3}));
}

TEST(Stability, AHopfBifurcationIsReportedWithItsEvidenceAndARealCrossingIsNotCalledOne)
{
    // van der Pol: the origin's eigenvalues are (mu +- sqrt(mu^2 - 4)) / 2: a complex pair
    // crossing the imaginary axis at mu = 0 with the frequency 1.
    std::vector<double> mus;
    for (int i = 0; i <= 8; ++i)
        mus.push_back(-0.35 + 0.1 * i);
    auto path = followEquilibrium(vanDerPol, {0.01, 0.0}, mus);
    ASSERT_TRUE(path) << path.message();
    ASSERT_EQ(path.value().changes.size(), 1u);
    const StabilityChange& hopf = path.value().changes[0];
    EXPECT_EQ(hopf.kind, "hopf");
    EXPECT_NEAR(hopf.parameter, 0.0, 1e-6);
    EXPECT_NEAR(hopf.frequency, 1.0, 2e-3);
    EXPECT_NE(hopf.evidence.find("complex pair"), std::string::npos);
    EXPECT_TRUE(path.value().equilibria.front().stable);
    EXPECT_FALSE(path.value().equilibria.back().stable);
    // x' = mu x - x^3: a real eigenvalue through zero (a pitchfork). It is reported as a
    // real crossing, and not classified further.
    const auto pitchfork = [](double mu) {
        return Field([mu](const Vector& x, Vector& dx) {
            dx.resize(1);
            dx[0] = mu * x[0] - x[0] * x[0] * x[0];
        });
    };
    auto real = followEquilibrium(pitchfork, {0.0}, {-0.3, -0.1, 0.2, 0.4});
    ASSERT_TRUE(real) << real.message();
    ASSERT_EQ(real.value().changes.size(), 1u);
    EXPECT_EQ(real.value().changes[0].kind, "real-eigenvalue");
    EXPECT_NEAR(real.value().changes[0].parameter, 0.0, 1e-9);
    EXPECT_NE(real.value().changes[0].evidence.find("not decided"), std::string::npos);
    // No change: nothing reported.
    auto steady = followEquilibrium(vanDerPol, {0.0, 0.0}, {-0.5, -0.4, -0.3});
    ASSERT_TRUE(steady);
    EXPECT_TRUE(steady.value().changes.empty());
}

TEST(Stability, TheVanDerPolLimitCycleMatchesItsPerturbationSeries)
{
    // For small mu: amplitude 2 + O(mu^2), period 2 pi (1 + mu^2 / 16 + O(mu^4)), and the
    // non-trivial Floquet multiplier exp(-mu T) to first order (the amplitude equation
    // a' = (mu / 2) a (1 - a^2 / 4) linearized at a = 2).
    for (double mu : {0.1, 0.3}) {
        auto cycle = limitCycle(vanDerPol(mu), {2.0, 0.0}, 6.0);
        ASSERT_TRUE(cycle) << cycle.message();
        EXPECT_NEAR(cycle.value().period / (2 * kPi * (1.0 + mu * mu / 16.0)), 1.0, 2e-4 + mu * mu * mu * mu) << mu;
        // The section through (2, 0) is orthogonal to the flow there: the state is the turning point.
        EXPECT_NEAR(cycle.value().state[0], 2.0, 0.01 + 0.1 * mu * mu);
        EXPECT_NEAR(cycle.value().state[1], 0.0, 1e-6);
        EXPECT_TRUE(cycle.value().stable);
        EXPECT_NEAR(cycle.value().largestMultiplier / std::exp(-mu * cycle.value().period), 1.0, 0.05 + mu * mu);
        // The trivial multiplier 1 is among the multipliers, and left out of the verdict.
        double closest = 1e9;
        for (const auto& m : cycle.value().multipliers)
            closest = std::min(closest, std::abs(m - 1.0));
        EXPECT_LT(closest, 1e-4);
        EXPECT_LT(cycle.value().residual, 1e-8);
    }
    // Below the Hopf bifurcation there is no cycle: the iteration collapses onto the origin and says so.
    auto none = limitCycle(vanDerPol(-0.3), {0.5, 0.0}, 6.0);
    ASSERT_FALSE(none);
}

TEST(Stability, MathieuMultipliersCrossMinusOneAtTheEdgesOfTheFirstTongue)
{
    // x'' + 2 zeta w0 x' + w0^2 (1 + h cos(W t)) x = 0 about x = 0. Inside the tongue around
    // W = 2 w0 a real multiplier lies beyond -1 (a response at twice the pump period grows).
    // First-order edges: W = 2 w0 +- 2 sqrt((h w0 / 4)^2 - (zeta w0)^2).
    const double w0 = 1.0, zeta = 0.01, h = 0.2;
    const auto family = [=](double W) {
        return Rhs([=](double t, const Vector& x, Vector& dx) {
            dx.resize(2);
            dx[0] = x[1];
            dx[1] = -2 * zeta * w0 * x[1] - w0 * w0 * (1.0 + h * std::cos(W * t)) * x[0];
        });
    };
    const auto period = [](double W) { return 2 * kPi / W; };
    // The multipliers agree with the existing Floquet function (RES-RSN-010), computed separately.
    oscillators::MathieuOscillator m{w0, zeta, h};
    for (double W : {1.7, 1.95, 2.0, 2.2}) {
        const PeriodicOrbit trivial = floquet(family(W), {0.0, 0.0}, period(W));
        EXPECT_NEAR(trivial.largestMultiplier, oscillators::mathieuMultiplier(m, W), 1e-5) << W;
        EXPECT_EQ(trivial.stable, trivial.largestMultiplier < 1.0);
    }
    EXPECT_EQ(floquet(family(2.0), {0.0, 0.0}, period(2.0)).leading, "real-negative");
    EXPECT_FALSE(floquet(family(2.0), {0.0, 0.0}, period(2.0)).stable);
    // Followed over the pump frequency, the trivial response loses and regains stability
    // through -1: two period-doubling points, at the tongue's edges.
    ContinuationOptions o;
    o.from = 1.7;
    o.to = 2.3;
    o.maximumStep = 0.01;
    auto branch = continuePeriodicOrbits(family, period, {0.0, 0.0}, o);
    ASSERT_TRUE(branch) << branch.message();
    EXPECT_TRUE(branch.value().complete) << branch.value().stopped;
    ASSERT_EQ(branch.value().bifurcations.size(), 2u);
    const double half = 2.0 * std::sqrt(std::pow(h * w0 / 4, 2) - std::pow(zeta * w0, 2));
    EXPECT_EQ(branch.value().bifurcations[0].kind, "period-doubling");
    EXPECT_EQ(branch.value().bifurcations[1].kind, "period-doubling");
    EXPECT_NEAR(branch.value().bifurcations[0].parameter, 2 * w0 - half, 0.006);  // first order in h
    EXPECT_NEAR(branch.value().bifurcations[1].parameter, 2 * w0 + half, 0.006);
    EXPECT_NE(branch.value().bifurcations[0].evidence.find("through -1"), std::string::npos);
    // The edges agree with the bisection of RES-RSN-010 much more closely.
    const auto tongue = oscillators::mathieuTongue(m);
    ASSERT_EQ(tongue.size(), 2u);
    EXPECT_NEAR(branch.value().bifurcations[0].parameter, tongue[0], 2e-3);
    EXPECT_NEAR(branch.value().bifurcations[1].parameter, tongue[1], 2e-3);
    for (const BranchPoint& p : branch.value().points)
        EXPECT_EQ(p.stable, p.parameter < tongue[0] || p.parameter > tongue[1]) << p.parameter;
}

TEST(Stability, ShootingFindsTheUnstableResponseTimeIntegrationCannotReach)
{
    // The hardening Duffing oscillator of RES-RSN-010 above resonance: three periodic
    // responses. The middle one is unstable; harmonic balance gives the guess.
    const oscillators::DuffingOscillator d{1.0, 0.02, 1.0, 0.5};
    const double force = 0.03, w = 1.15, T = 2 * kPi / w;
    const Rhs f = [&](double t, const Vector& x, Vector& dx) {
        dx.resize(2);
        dx[0] = x[1];
        dx[1] = (force * std::cos(w * t) - d.damping * x[1] - d.stiffness * x[0] - d.cubic * x[0] * x[0] * x[0]) / d.mass;
    };
    const auto branches = oscillators::duffingResponse(d, force, w);
    ASSERT_EQ(branches.size(), 3u);
    int stable = 0;
    for (size_t b = 0; b < 3; ++b) {
        const double a = branches[b].amplitude;
        // x = A cos(w t - phi), tan(phi) = c w / (k - m w^2 + 3/4 alpha A^2)
        const double phi = std::atan2(d.damping * w, d.stiffness - d.mass * w * w + 0.75 * d.cubic * a * a);
        auto orbit = periodicOrbit(f, {a * std::cos(phi), a * w * std::sin(phi)}, T);
        ASSERT_TRUE(orbit) << b << ": " << orbit.message();
        EXPECT_LT(orbit.value().residual, 1e-8);
        EXPECT_NEAR(std::hypot(orbit.value().state[0], orbit.value().state[1] / w) / a, 1.0, 0.02) << b;  // on the harmonic-balance branch
        EXPECT_EQ(orbit.value().stable, branches[b].stable) << b;  // the classification of RES-RSN-010, now from the multipliers
        stable += orbit.value().stable;
        if (b == 1) {
            EXPECT_GT(orbit.value().largestMultiplier, 1.0);
            EXPECT_EQ(orbit.value().leading, "real-positive");
        } else {
            // Liouville: the product of the multipliers is exp(-c T / m).
            EXPECT_NEAR(std::abs(orbit.value().multipliers[0] * orbit.value().multipliers[1]), std::exp(-d.damping * T / d.mass), 1e-6);
        }
    }
    EXPECT_EQ(stable, 2);
    EXPECT_FALSE(periodicOrbit(f, {}, T));
}
