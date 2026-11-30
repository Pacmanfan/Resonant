// The transfer matrix of a lumped network (REQ-CHAT-20261128-145, RES-PHC-014): closed forms of
// one and two coupled resonators, reciprocity, outputs as derivatives, frequency-dependent
// damping, and the power balance against drivenResponse.
#include "oscillators/LumpedNetwork.h"
#include "oscillators/TransferMatrix.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant;
using namespace resonant::oscillators;

namespace {
constexpr double kPi = std::numbers::pi;
const std::complex<double> kJ(0.0, 1.0);

Network pair(double m1, double k1, double c1, double m2, double k2, double c2, double kc)
{
    Network n;
    n.names = {"a", "b"};
    n.masses = {m1, m2};
    n.springs = {{"ka", 0, -1, k1}, {"kb", 1, -1, k2}, {"kc", 0, 1, kc}};
    n.dampers = {{"wall", 0, -1, c1}, {"wall", 1, -1, c2}};
    return n;
}
}  // namespace

TEST(TransferMatrix, OneResonatorIsTheClosedFormReceptanceMobilityAndAccelerance)
{
    Network n;
    n.names = {"x"};
    n.masses = {0.2};
    n.springs = {{"k", 0, -1, 8000.0}};
    n.dampers = {{"wall", 0, -1, 1.5}};
    for (int d = 0; d <= 2; ++d) {
        auto t = transferMatrix(n, coordinateTransfer(1, {0}, {0}, d), {10.0, 31.83, 100.0, 1000.0});
        ASSERT_TRUE(t) << t.message();
        for (const auto& p : t.value()) {
            const double w = 2.0 * kPi * p.frequencyHz;
            const std::complex<double> receptance = 1.0 / (8000.0 - 0.2 * w * w + kJ * w * 1.5);
            EXPECT_NEAR(std::abs(p.H(0, 0) - std::pow(kJ * w, d) * receptance), 0.0, 1e-12 * std::abs(std::pow(kJ * w, d) * receptance));
        }
    }
}

TEST(TransferMatrix, TwoCoupledResonatorsFollowTheirClosedFormAndAreReciprocal)
{
    const Network n = pair(0.1, 4.0e4, 0.4, 0.15, 5.0e4, 0.2, 3000.0);
    auto t = transferMatrix(n, coordinateTransfer(2, {0, 1}, {0, 1}, 0), {50.0, 95.0, 100.0, 130.0});
    ASSERT_TRUE(t);
    for (const auto& p : t.value()) {
        const double w = 2.0 * kPi * p.frequencyHz;
        // D = [[k1 + kc - m1 w^2 + j w c1, -kc], [-kc, k2 + kc - m2 w^2 + j w c2]], H = D^-1.
        const std::complex<double> d11 = 4.0e4 + 3000.0 - 0.1 * w * w + kJ * w * 0.4, d22 = 5.0e4 + 3000.0 - 0.15 * w * w + kJ * w * 0.2, d12 = -3000.0;
        const std::complex<double> det = d11 * d22 - d12 * d12;
        EXPECT_NEAR(std::abs(p.H(0, 0) - d22 / det), 0.0, 1e-12 * std::abs(d22 / det));
        EXPECT_NEAR(std::abs(p.H(0, 1) - (-d12) / det), 0.0, 1e-12 * std::abs(d12 / det));
        EXPECT_NEAR(std::abs(p.H(0, 1) - p.H(1, 0)), 0.0, 1e-15 * std::abs(p.H(0, 1)));  // reciprocity of a symmetric network
    }
    // A general output map: the stretch of the coupling spring x_a - x_b.
    TransferSpec s = coordinateTransfer(2, {0}, {0}, 0);
    s.Cy = Eigen::MatrixXd(1, 2);
    s.Cy << 1.0, -1.0;
    auto stretch = transferMatrix(n, s, {80.0});
    auto both = transferMatrix(n, coordinateTransfer(2, {0}, {0, 1}, 0), {80.0});
    ASSERT_TRUE(stretch && both);
    EXPECT_NEAR(std::abs(stretch.value()[0].H(0, 0) - (both.value()[0].H(0, 0) - both.value()[0].H(1, 0))), 0.0, 1e-15);
    // Refusals.
    EXPECT_FALSE(transferMatrix(n, coordinateTransfer(2, {0}, {0}, 3), {80.0}));
    EXPECT_FALSE(transferMatrix(n, coordinateTransfer(2, {0}, {0}, 0), {0.0}));
    Network undamped = pair(0.1, 4.0e4, 0.0, 0.1, 4.0e4, 0.0, 0.0);
    const double f0 = std::sqrt(4.0e4 / 0.1) / (2.0 * kPi);
    EXPECT_FALSE(transferMatrix(undamped, coordinateTransfer(2, {0}, {0}, 0), {f0}));
}

TEST(TransferMatrix, ThePowerBalanceClosesAndFrequencyDependentDampingIsUsed)
{
    const Network n = pair(0.1, 4.0e4, 0.4, 0.15, 5.0e4, 0.2, 3000.0);
    const TransferSpec s = coordinateTransfer(2, {0}, {0, 1}, 1);
    Eigen::VectorXcd u(1);
    u << std::complex<double>(2.0, 0.5);
    auto b = harmonicBalance(n, s, u, 97.0);
    ASSERT_TRUE(b) << b.message();
    EXPECT_LT(b.value().residual, 1e-12);
    // The same numbers as drivenResponse with the force pattern B u.
    auto d = drivenResponse(n, {u(0), 0.0}, {97.0});
    ASSERT_TRUE(d);
    EXPECT_NEAR(b.value().suppliedPower, d.value()[0].suppliedPower, 1e-12 * d.value()[0].suppliedPower);
    EXPECT_NEAR(b.value().kineticEnergy, d.value()[0].kineticEnergy, 1e-12 * d.value()[0].kineticEnergy);
    EXPECT_NEAR(std::abs(b.value().displacement(1) - d.value()[0].displacement[1]), 0.0, 1e-15);
    // A damping law of the frequency replaces the dampers: c(w) = 0.4 sqrt(w / w0) on the first coordinate.
    TransferSpec v = s;
    v.damping = [](double w) {
        Eigen::MatrixXd c = Eigen::MatrixXd::Zero(2, 2);
        c(0, 0) = 0.4 * std::sqrt(w / (2.0 * kPi * 100.0));
        return std::map<std::string, Eigen::MatrixXd>{{"viscous", c}};
    };
    auto t = transferMatrix(n, v, {100.0, 400.0});
    ASSERT_TRUE(t);
    Network fixed = n;
    fixed.dampers = {{"wall", 0, -1, 0.4 * std::sqrt(4.0)}};
    auto at400 = transferMatrix(fixed, s, {400.0});
    ASSERT_TRUE(at400);
    EXPECT_NEAR(std::abs(t.value()[1].H(0, 0) - at400.value()[0].H(0, 0)), 0.0, 1e-14 * std::abs(at400.value()[0].H(0, 0)));
    auto bv = harmonicBalance(n, v, u, 400.0);
    ASSERT_TRUE(bv);
    EXPECT_LT(bv.value().residual, 1e-12);
    EXPECT_EQ(bv.value().dissipated.count("viscous"), 1u);
}
