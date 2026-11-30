// A stack loaded through its thickness with non-ideal interfaces (REQ-CHAT-20261128-099,
// RES-MECH-023): the series stiffness against hand sums, interfacial damping against the
// complex series stiffness computed here, Coulomb contact states, the frictional dissipation
// against a hysteresis loop integrated step by step, and the initiation index.
#include "mechanics/InterfaceResponse.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant::mechanics;

namespace {

std::vector<SeriesLayer> twoLayers()
{
    // 1 mm of an aluminium-like and 0.5 mm of a polymer-like layer (illustrative values).
    return {{"metal", 1e-3, 70e9, 26e9, 0.001}, {"polymer", 0.5e-3, 3e9, 1.1e9, 0.05}};
}

SeriesInterface spring(double kn, double ks, double eta = 0.0)
{
    SeriesInterface i;
    i.id = "bond";
    i.kind = SeriesInterface::Kind::FiniteStiffness;
    i.normalStiffness = kn;
    i.shearStiffness = ks;
    i.lossFactor = eta;
    return i;
}

}  // namespace

TEST(InterfaceResponse, PerfectInterfacesGiveTheSeriesOfTheLayers)
{
    SeriesInterface perfect;
    perfect.id = "bond";
    auto r = seriesResponse(twoLayers(), {perfect}, {1e6, 2e5});
    ASSERT_TRUE(r) << r.message();
    const double cn = 1e-3 / 70e9 + 0.5e-3 / 3e9, cs = 1e-3 / 26e9 + 0.5e-3 / 1.1e9;
    EXPECT_NEAR(r.value().normalStiffness, 1.0 / cn, 3e-4 / cn);   // the storage stiffness: loss factors of 0.001 and 0.05 raise it by 2e-4
    EXPECT_NEAR(r.value().normalStiffnessPerfect, 1.0 / cn, 1e-12 / cn);
    EXPECT_NEAR(r.value().shearStiffnessPerfect, 1.0 / cs, 1e-12 / cs);
    EXPECT_EQ(r.value().interfaces[0].normalJump, 0.0);
    EXPECT_EQ(r.value().interfaces[0].storedEnergy, 0.0);
    EXPECT_EQ(r.value().interfaces[0].state, "bonded");
    // The stored energy is sigma^2 c / 2 + tau^2 c / 2.
    EXPECT_NEAR(r.value().storedEnergy, 0.5 * (1e12 * cn + 4e10 * cs), 1e-9 * 0.5 * 1e12 * cn);
    // Refused: the wrong number of interfaces, a layer without a modulus.
    EXPECT_FALSE(seriesResponse(twoLayers(), {}, {1e6, 0.0}));
    auto bad = twoLayers();
    bad[0].normalModulus = 0.0;
    EXPECT_FALSE(seriesResponse(bad, {perfect}, {1e6, 0.0}));
}

TEST(InterfaceResponse, AFiniteStiffnessInterfaceIsNotPerfectBonding)
{
    auto layers = twoLayers();
    for (auto& l : layers)
        l.lossFactor = 0.0;
    const double kn = 5e12, ks = 1e12, sigma = 1e6, tau = 2e5;
    auto r = seriesResponse(layers, {spring(kn, ks)}, {sigma, tau});
    ASSERT_TRUE(r) << r.message();
    const double cn = 1e-3 / 70e9 + 0.5e-3 / 3e9, cs = 1e-3 / 26e9 + 0.5e-3 / 1.1e9;
    EXPECT_NEAR(r.value().normalStiffness, 1.0 / (cn + 1.0 / kn), 1e-12 / cn);
    EXPECT_NEAR(r.value().shearStiffness, 1.0 / (cs + 1.0 / ks), 1e-12 / cs);
    EXPECT_LT(r.value().normalStiffness, r.value().normalStiffnessPerfect);   // softer than perfect bonding
    EXPECT_LT(r.value().shearStiffness, 0.5 * r.value().shearStiffnessPerfect);
    // The displacement jumps and the energy in the interface.
    const auto& bond = r.value().interfaces[0];
    EXPECT_NEAR(bond.normalJump, sigma / kn, 1e-18);
    EXPECT_NEAR(bond.shearJump, tau / ks, 1e-18);
    EXPECT_NEAR(bond.storedEnergy, 0.5 * sigma * sigma / kn + 0.5 * tau * tau / ks, 1e-12);
    const double total = 0.5 * sigma * sigma * (cn + 1.0 / kn) + 0.5 * tau * tau * (cs + 1.0 / ks);
    EXPECT_NEAR(r.value().storedEnergy, total, 1e-12 * total);
    EXPECT_NEAR(bond.energyShare, bond.storedEnergy / total, 1e-12);
    // A stiffer bond approaches perfect bonding without reaching it.
    auto stiff = seriesResponse(layers, {spring(1e18, 1e18)}, {sigma, tau});
    ASSERT_TRUE(stiff);
    EXPECT_NEAR(stiff.value().normalStiffness, stiff.value().normalStiffnessPerfect, 1e-5 * stiff.value().normalStiffnessPerfect);
    EXPECT_LT(stiff.value().normalStiffness, stiff.value().normalStiffnessPerfect);
}

TEST(InterfaceResponse, InterfacialDampingAgainstTheComplexSeriesStiffness)
{
    const auto layers = twoLayers();
    const double kn = 5e12, ks = 1e12, etaBond = 0.3, sigma = 1e6;
    auto r = seriesResponse(layers, {spring(kn, ks, etaBond)}, {sigma, 0.0});
    ASSERT_TRUE(r) << r.message();
    // Independently: the complex stiffnesses in series.
    using C = std::complex<double>;
    const C compliance = 1e-3 / (70e9 * C(1.0, 0.001)) + 0.5e-3 / (3e9 * C(1.0, 0.05)) + 1.0 / (kn * C(1.0, etaBond));
    const C stiffness = 1.0 / compliance;
    EXPECT_NEAR(r.value().normalStiffness, stiffness.real(), 1e-12 * stiffness.real());
    EXPECT_NEAR(r.value().normalLossFactor, stiffness.imag() / stiffness.real(), 1e-12);
    // The strain-energy method: sum eta_j U_j / sum U_j, and the energy dissipated per cycle 2 pi eta U.
    const double c1 = 1e-3 / 70e9, c2 = 0.5e-3 / 3e9, c3 = 1.0 / kn;
    const double byEnergy = (0.001 * c1 + 0.05 * c2 + etaBond * c3) / (c1 + c2 + c3);
    EXPECT_NEAR(r.value().normalLossFactorEnergy, byEnergy, 1e-12);
    EXPECT_NEAR(r.value().dissipatedPerCycle, 2.0 * std::numbers::pi * byEnergy * r.value().storedEnergy, 1e-12 * r.value().dissipatedPerCycle);
    // The two agree to first order in the loss factors, and differ beyond it.
    EXPECT_NEAR(r.value().normalLossFactor, byEnergy, 0.1 * byEnergy);
    EXPECT_NE(r.value().normalLossFactor, byEnergy);
    // The bond dissipates pi eta sigma^2 / k per cycle, and without it the stack is nearly lossless.
    EXPECT_NEAR(r.value().interfaces[0].dissipatedPerCycle, std::numbers::pi * etaBond * sigma * sigma / kn, 1e-9);
    auto elastic = seriesResponse(layers, {spring(kn, ks, 0.0)}, {sigma, 0.0});
    EXPECT_LT(elastic.value().normalLossFactor, 0.6 * r.value().normalLossFactor);
}

TEST(InterfaceResponse, CoulombContactOpensSticksOrSlipsAndASlidingInterfaceCarriesNoShear)
{
    SeriesInterface contact;
    contact.id = "contact";
    contact.kind = SeriesInterface::Kind::Frictional;
    contact.friction = 0.4;
    // Tension: it opens, and the stack carries nothing.
    auto open = seriesResponse(twoLayers(), {contact}, {1e5, 1e4});
    ASSERT_TRUE(open) << open.message();
    EXPECT_EQ(open.value().interfaces[0].state, "open");
    EXPECT_FALSE(open.value().carriesNormal);
    EXPECT_EQ(open.value().normalStiffness, 0.0);
    EXPECT_EQ(open.value().shearStiffness, 0.0);
    // 1 MPa of pressure: it carries shear up to 0.4 MPa.
    auto stick = seriesResponse(twoLayers(), {contact}, {-1e6, 3e5});
    ASSERT_TRUE(stick);
    EXPECT_EQ(stick.value().interfaces[0].state, "sticking");
    EXPECT_TRUE(stick.value().carriesShear);
    EXPECT_GT(stick.value().shearStiffness, 0.0);
    auto slip = seriesResponse(twoLayers(), {contact}, {-1e6, 5e5});
    ASSERT_TRUE(slip);
    EXPECT_EQ(slip.value().interfaces[0].state, "slipping");
    EXPECT_FALSE(slip.value().carriesShear);
    EXPECT_EQ(slip.value().shearStiffness, 0.0);
    ASSERT_FALSE(slip.value().notes.empty());
    EXPECT_NE(slip.value().notes[0].find("4e+05"), std::string::npos) << slip.value().notes[0];
    // A sliding interface: the normal load passes, shear does not.
    SeriesInterface sliding;
    sliding.id = "slide";
    sliding.kind = SeriesInterface::Kind::Sliding;
    auto slide = seriesResponse(twoLayers(), {sliding}, {-1e6, 1e3});
    ASSERT_TRUE(slide);
    EXPECT_TRUE(slide.value().carriesNormal);
    EXPECT_FALSE(slide.value().carriesShear);
    EXPECT_EQ(slide.value().interfaces[0].state, "sliding");
}

TEST(InterfaceResponse, FrictionalDissipationAgainstTheIntegratedHysteresisLoop)
{
    // A spring in series with a Coulomb slider under x = X sin(phase): integrated here step by
    // step over the third cycle, the work done per cycle is the loop's area.
    const double k = 2e11, tauC = 4e5, X = 6e-6;  // tau_c / k = 2 um: slips for 4 um of the 6
    double slider = 0.0, previousX = 0.0, previousF = 0.0, work = 0.0;
    const int steps = 200000;
    for (int cycle = 0; cycle < 3; ++cycle)
        for (int n = 1; n <= steps; ++n) {
            const double x = X * std::sin(2.0 * std::numbers::pi * n / steps);
            double f = k * (x - slider);
            if (f > tauC) {
                slider = x - tauC / k;
                f = tauC;
            } else if (f < -tauC) {
                slider = x + tauC / k;
                f = -tauC;
            }
            if (cycle == 2)
                work += 0.5 * (f + previousF) * (x - previousX);
            previousX = x;
            previousF = f;
        }
    const double closed = jenkinsDissipation(k, tauC, X);
    EXPECT_NEAR(closed, 4.0 * tauC * (X - tauC / k), 1e-15);
    EXPECT_NEAR(work, closed, 2e-4 * closed);
    // Below the slip amplitude it sticks and dissipates nothing.
    EXPECT_EQ(jenkinsDissipation(k, tauC, 1.9e-6), 0.0);
    EXPECT_EQ(jenkinsDissipation(k, tauC, 2e-6), 0.0);
}

TEST(InterfaceResponse, TheInitiationIndexAndTheEnergyAgainstTheAdhesion)
{
    SeriesInterface bond = spring(5e12, 1e12);
    bond.normalStrength = 20e6;
    bond.shearStrength = 10e6;
    bond.adhesionEnergy = 2.0;
    auto r = seriesResponse(twoLayers(), {bond}, {10e6, 5e6});
    ASSERT_TRUE(r) << r.message();
    // (10 / 20)^2 + (5 / 10)^2 = 0.5: initiation at sqrt(2) times this load.
    EXPECT_NEAR(*r.value().interfaces[0].failureIndex, 0.5, 1e-12);
    // Compression does not open the interface: only the shear term counts.
    auto pressed = seriesResponse(twoLayers(), {bond}, {-10e6, 5e6});
    EXPECT_NEAR(*pressed.value().interfaces[0].failureIndex, 0.25, 1e-12);
    // The energy stored in the bond over its adhesion energy: (sigma^2 / 2 k_n + tau^2 / 2 k_s) / G.
    EXPECT_NEAR(*r.value().interfaces[0].energyOverAdhesion, (0.5 * 1e14 / 5e12 + 0.5 * 25e12 / 1e12) / 2.0, 1e-9);
}
