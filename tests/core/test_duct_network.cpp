// Plane-wave duct networks (REQ-CHAT-20261128-137, RES-PGM-027) against closed forms and an
// independent transfer-matrix implementation (manipulators/ResonatorDuct).
#include "acoustics/DuctNetwork.h"
#include "manipulators/ResonatorDuct.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;

namespace {

constexpr double pi = std::numbers::pi;
constexpr double rho = 1.204, c = 343.0;

Duct duct(const std::string& id, int a, int b, double L, double S, bool losses = false)
{
    Duct d;
    d.id = id;
    d.a = a;
    d.b = b;
    d.length = L;
    d.area = S;
    d.wallLosses = losses;
    return d;
}

DuctNetwork line(double S1, double S2)
{
    DuctNetwork n;
    n.nodes = 3;
    n.ducts = {duct("in", 0, 1, 0.3, S1), duct("out", 1, 2, 0.4, S2)};
    n.sources = {{"source", 0, S1, {1.0, 0.0}}};
    n.terminations = {{"exit", 2, TerminationKind::Anechoic, S2, {}}};
    return n;
}

}  // namespace

TEST(DuctNetwork, AnAnechoicDuctTransmitsEverythingAndAStepReflectsItsShare)
{
    auto uniform = solveNetwork(line(1e-3, 1e-3), 500);
    ASSERT_TRUE(uniform.ok()) << uniform.message();
    EXPECT_NEAR(uniform.value().transmitted.at("exit") / uniform.value().incident, 1.0, 1e-12);
    EXPECT_NEAR(uniform.value().reflected, 0.0, 1e-15);
    // An area step S1 -> S2: R = ((S1 - S2) / (S1 + S2))^2, T = 4 S1 S2 / (S1 + S2)^2.
    const double S1 = 1e-3, S2 = 4e-3;
    for (double f : {100.0, 700.0, 1300.0}) {
        auto step = solveNetwork(line(S1, S2), f);
        ASSERT_TRUE(step.ok());
        const NetworkPoint& p = step.value();
        EXPECT_NEAR(p.reflected / p.incident, std::pow((S1 - S2) / (S1 + S2), 2), 1e-12);
        EXPECT_NEAR(p.transmitted.at("exit") / p.incident, 4 * S1 * S2 / std::pow(S1 + S2, 2), 1e-12);
        EXPECT_LT(std::abs(p.residual), 1e-12 * p.incident);
    }
}

TEST(DuctNetwork, AClosedSideBranchStopsItsQuarterWaveFrequency)
{
    // A closed side tube of length Lb and area Sb on a duct of area S:
    // T = 1 / (1 + (Sb tan(k Lb) / (2 S))^2), zero at k Lb = pi / 2.
    const double S = 2e-3, Sb = 1e-3, Lb = 0.2;
    DuctNetwork n;
    n.nodes = 4;
    n.ducts = {duct("in", 0, 1, 0.5, S), duct("out", 1, 2, 0.5, S), duct("branch", 1, 3, Lb, Sb)};
    n.sources = {{"source", 0, S, {1.0, 0.0}}};
    n.terminations = {{"exit", 2, TerminationKind::Anechoic, S, {}}};  // node 3: the closed end (rigid)
    for (double f : {150.0, 300.0, 600.0}) {
        const double k = 2 * pi * f / c;
        auto p = solveNetwork(n, f);
        ASSERT_TRUE(p.ok());
        const double expected = 1.0 / (1.0 + std::pow(Sb * std::tan(k * Lb) / (2 * S), 2));
        EXPECT_NEAR(p.value().transmitted.at("exit") / p.value().incident, expected, 1e-10) << f;
    }
    auto stop = solveNetwork(n, c / (4 * Lb));
    ASSERT_TRUE(stop.ok());
    EXPECT_LT(stop.value().transmitted.at("exit") / stop.value().incident, 1e-20);
}

TEST(DuctNetwork, AJunctionSplitsThePowerBetweenItsBranches)
{
    // One duct into two of the same area, both anechoic: R = (1 - 2)^2 / (1 + 2)^2 = 1/9, each
    // branch 4/9.
    const double S = 1e-3;
    DuctNetwork n;
    n.nodes = 4;
    n.ducts = {duct("in", 0, 1, 0.3, S), duct("a", 1, 2, 0.25, S), duct("b", 1, 3, 0.37, S)};
    n.sources = {{"source", 0, S, {2.0, 0.0}}};
    n.terminations = {{"exit-a", 2, TerminationKind::Anechoic, S, {}}, {"exit-b", 3, TerminationKind::Anechoic, S, {}}};
    auto p = solveNetwork(n, 420);
    ASSERT_TRUE(p.ok());
    EXPECT_NEAR(p.value().reflected / p.value().incident, 1.0 / 9, 1e-12);
    EXPECT_NEAR(p.value().transmitted.at("exit-a") / p.value().incident, 4.0 / 9, 1e-12);
    EXPECT_NEAR(p.value().transmitted.at("exit-b") / p.value().incident, 4.0 / 9, 1e-12);
    EXPECT_NEAR(p.value().incident, 4.0 * S / (2 * rho * c), 1e-15);  // |p_i|^2 S / (2 rho c)
}

TEST(DuctNetwork, HelmholtzResonatorsAgreeWithTheShuntFormulaAndTheIndependentCellModel)
{
    manipulators::ResonatorDuctSpec spec;
    spec.ductRadius = 0.025;
    spec.spacing = 0.1;
    spec.resonator.neckRadius = 0.005;
    spec.resonator.neckLength = 0.01;
    spec.resonator.cavityRadius = 0.02;
    spec.resonator.cavityLength = 0.03;
    spec.resonator.radiationLoss = false;
    const double S = spec.ductArea();
    // One resonator on a duct: T = 2 Z_H / (2 Z_H + Z_0), Z_0 = rho c / S.
    DuctNetwork one;
    one.nodes = 3;
    one.ducts = {duct("in", 0, 1, 0.05, S), duct("out", 1, 2, 0.05, S)};
    one.resonators = {{"r", 1, spec.resonator}};
    one.sources = {{"source", 0, S, {1.0, 0.0}}};
    one.terminations = {{"exit", 2, TerminationKind::Anechoic, S, {}}};
    for (double f : {200.0, 400.0, 800.0}) {
        manipulators::HelmholtzSpec h = spec.resonator;
        h.radiationLoss = false;
        const Complex ZH = manipulators::helmholtzImpedance(h, f), Z0 = rho * c / S;
        const double expected = std::norm(2.0 * ZH / (2.0 * ZH + Z0));
        auto p = solveNetwork(one, f);
        ASSERT_TRUE(p.ok());
        EXPECT_NEAR(p.value().transmitted.at("exit") / p.value().incident, expected, 1e-10) << f;
        EXPECT_LT(std::abs(p.value().residual), 1e-12 * p.value().incident);
        EXPECT_GE(p.value().absorbed.at("r"), 0.0);
    }
    // Five cells against manipulators::resonatorDuctTransmission (its own transfer matrices).
    constexpr int cells = 5;
    DuctNetwork chain;
    chain.nodes = 2 * cells + 1;
    for (int i = 0; i < cells; ++i) {
        chain.ducts.push_back(duct("h" + std::to_string(2 * i), 2 * i, 2 * i + 1, spec.spacing / 2, S));
        chain.ducts.push_back(duct("h" + std::to_string(2 * i + 1), 2 * i + 1, 2 * i + 2, spec.spacing / 2, S));
        chain.resonators.push_back({"r" + std::to_string(i), 2 * i + 1, spec.resonator});
    }
    chain.sources = {{"source", 0, S, {1.0, 0.0}}};
    chain.terminations = {{"exit", 2 * cells, TerminationKind::Anechoic, S, {}}};
    for (double f : {150.0, 350.0, 520.0, 900.0}) {
        auto p = solveNetwork(chain, f);
        ASSERT_TRUE(p.ok());
        EXPECT_NEAR(p.value().transmitted.at("exit") / p.value().incident, manipulators::resonatorDuctTransmission(spec, f, cells), 1e-10) << f;
    }
}

TEST(DuctNetwork, AperturesWallLossesAndOpenEndsAreAccounted)
{
    const double S = 1e-3, f = 600;
    // A series orifice: T = 2 Z_0 / (2 Z_0 + Z_o).
    DuctNetwork n;
    n.nodes = 4;
    n.ducts = {duct("in", 0, 1, 0.2, S), duct("out", 2, 3, 0.2, S)};
    n.apertures = {{"gate", 1, 2, 0.25 * S, 0.002}};
    n.sources = {{"source", 0, S, {1.0, 0.0}}};
    n.terminations = {{"exit", 3, TerminationKind::Anechoic, S, {}}};
    auto open = solveNetwork(n, f);
    ASSERT_TRUE(open.ok()) << open.message();
    const double a = std::sqrt(0.25 * S / pi), eff = 0.002 + 2 * 0.8488 * a, w = 2 * pi * f;
    const Complex Zo(2 * eff / (pi * a * a * a) * std::sqrt(w * rho * 1.81e-5 / 2), w * rho * eff / (0.25 * S));
    const Complex Z0 = rho * c / S;
    EXPECT_NEAR(open.value().transmitted.at("exit") / open.value().incident, std::norm(2.0 * Z0 / (2.0 * Z0 + Zo)), 1e-10);
    EXPECT_LT(std::abs(open.value().residual), 1e-12 * open.value().incident);
    // In a duct of its own area's four times, the walls shorten the end corrections by Ingard's
    // psi(1/2) = 1 - 1.47 / 2 + 0.47 / 8; open to the duct's whole area, only the plate's thickness
    // is left; and no aperture opens wider than its duct.
    for (const double ratio : {0.25, 1.0}) {
        n.apertures.front().area = ratio * S;
        n.apertures.front().ductArea = S;
        auto inDuct = solveNetwork(n, f);
        ASSERT_TRUE(inDuct.ok()) << inDuct.message();
        const double ao = std::sqrt(ratio * S / pi), xi = std::sqrt(ratio), psi = 1 - 1.47 * xi + 0.47 * xi * xi * xi;
        const double e = 0.002 + 2 * 0.8488 * ao * psi;
        const Complex Zd(2 * e / (pi * ao * ao * ao) * std::sqrt(w * rho * 1.81e-5 / 2), w * rho * e / (ratio * S));
        EXPECT_NEAR(inDuct.value().transmitted.at("exit") / inDuct.value().incident, std::norm(2.0 * Z0 / (2.0 * Z0 + Zd)), 1e-10) << ratio;
    }
    EXPECT_NEAR(1 - 1.47 + 0.47, 0.0, 1e-15);
    n.apertures.front().area = 2 * S;
    EXPECT_FALSE(solveNetwork(n, f).ok());
    n.apertures.front().ductArea = 0.0;
    // Closed, it reflects everything.
    n.apertures.front().area = 0.0;
    n.terminations.push_back({"far", 2, TerminationKind::Rigid, 0, {}});
    auto closed = solveNetwork(n, f);
    ASSERT_TRUE(closed.ok()) << closed.message();
    EXPECT_NEAR(closed.value().reflected / closed.value().incident, 1.0, 1e-12);
    EXPECT_EQ(closed.value().transmitted.at("exit"), 0.0);
    // Wall losses: a long anechoic duct transmits exp(-2 alpha L).
    Duct lossy = duct("long", 0, 1, 5.0, S, true);
    DuctNetwork wall;
    wall.nodes = 2;
    wall.ducts = {lossy};
    wall.sources = {{"source", 0, S, {1.0, 0.0}}};
    wall.terminations = {{"exit", 1, TerminationKind::Anechoic, S, {}}};
    auto p = solveNetwork(wall, f);
    ASSERT_TRUE(p.ok());
    const double alpha = -ductWavenumber(lossy, wall.medium, f).imag();
    EXPECT_GT(alpha, 0.0);
    // The characteristic impedance of the lossy duct differs slightly from rho c / S at the
    // ends: the transmitted fraction is exp(-2 alpha L) to that mismatch.
    EXPECT_NEAR(p.value().transmitted.at("exit") / p.value().incident, std::exp(-2 * alpha * 5.0), 1e-3);
    EXPECT_GT(p.value().ductLoss.at("long"), 0.0);
    EXPECT_LT(std::abs(p.value().residual), 1e-12 * p.value().incident);
    // An unflanged open end reflects almost everything at low ka and radiates the rest.
    DuctNetwork pipe;
    pipe.nodes = 2;
    pipe.ducts = {duct("pipe", 0, 1, 0.3, S)};
    pipe.sources = {{"source", 0, S, {1.0, 0.0}}};
    pipe.terminations = {{"mouth", 1, TerminationKind::Open, S, {}}};
    auto mouth = solveNetwork(pipe, 200);
    ASSERT_TRUE(mouth.ok());
    EXPECT_GT(mouth.value().reflected / mouth.value().incident, 0.95);
    EXPECT_NEAR(mouth.value().reflected + mouth.value().transmitted.at("mouth"), mouth.value().incident, 1e-12 * mouth.value().incident);
}

TEST(DuctNetwork, ThePlaneWaveModelStatesItsCutOffAndTheFieldAlongADuct)
{
    DuctNetwork n = line(1e-3, 1e-3);
    const double fc = cutoffFrequency(n.ducts.front(), n.medium);
    EXPECT_NEAR(fc, 1.8412 * c / (2 * pi * std::sqrt(1e-3 / pi)), 1e-9);
    auto below = solveNetwork(n, 0.5 * fc);
    auto above = solveNetwork(n, 1.5 * fc);
    ASSERT_TRUE(below.ok() && above.ok());
    EXPECT_TRUE(below.value().warnings.empty());
    EXPECT_FALSE(above.value().warnings.empty());
    // The field along a duct runs between its two node pressures; a travelling wave keeps its
    // amplitude.
    const std::vector<Complex> field = ductPressure(n, below.value(), 0, 11);
    EXPECT_NEAR(std::abs(field.front() - below.value().pressure[0]), 0.0, 1e-12);
    EXPECT_NEAR(std::abs(field.back() - below.value().pressure[1]), 0.0, 1e-12);
    for (const Complex& p : field)
        EXPECT_NEAR(std::abs(p), 1.0, 1e-9);
    // Invalid networks are refused.
    DuctNetwork bad = n;
    bad.nodes = 5;
    EXPECT_FALSE(bad.validate().ok());  // nodes joined to nothing
}
