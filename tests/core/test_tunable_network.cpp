// Networks with tunable elements (REQ-CHAT-20261128-128, RES-ADS-020): the coefficient
// follows its control input, the parametric work closes the energy ledger, and the natural
// frequency follows sqrt(k / m).
#include "dynamics/Integrators.h"
#include "oscillators/TunableNetwork.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::oscillators;

namespace {
constexpr double kPi = 3.14159265358979323846;

// m = 1, c, a fixed spring k0 and a tunable spring from 0 to kMax (base kBase).
TunableNetwork resonator(double c, double k0, double kBase, double kMax)
{
    TunableNetwork net;
    net.network = duffingNetwork({1.0, c, k0, 0.0});
    net.tunables = {{"tuning spring", "spring", 0, -1, kBase, 0.0, kMax}};
    return net;
}
}  // namespace

TEST(TunableNetwork, TheNaturalFrequencyFollowsTheControlAndInvalidRangesAreRefused)
{
    const TunableNetwork net = resonator(0.0, 100.0, 50.0, 300.0);
    ASSERT_TRUE(net.validate()) << net.validate().message();
    for (double u : {-50.0, 0.0, 120.0, 250.0}) {
        auto f = naturalFrequencies(net, {u});
        ASSERT_TRUE(f) << f.message();
        EXPECT_NEAR(f.value()[0], std::sqrt(150.0 + u) / (2 * kPi), 1e-9) << u;
    }
    EXPECT_FALSE(naturalFrequencies(net, {300.0}));   // 350 N/m is beyond the element's 300
    EXPECT_FALSE(naturalFrequencies(net, {-60.0}));   // a negative stiffness
    TunableNetwork bad = net;
    bad.tunables[0].minimum = -5.0;
    EXPECT_NE(bad.validate().message().find("passive"), std::string::npos);
    bad = net;
    bad.tunables[0].kind = "mass";
    EXPECT_FALSE(bad.validate());
    bad = net;
    bad.tunables[0].i = 3;
    EXPECT_FALSE(bad.validate());
    // The model: the control is a control input with the unit of a stiffness, and a command
    // outside the range stops the integration instead of running on.
    auto built = stateModel(net);
    ASSERT_TRUE(built) << built.message();
    const dynamics::StateModel& m = built.value().model;
    const TunableLayout& l = built.value().layout;
    ASSERT_EQ(m.inputs.size(), 2u);
    EXPECT_EQ(m.inputs[1].role, dynamics::Role::Control);
    EXPECT_EQ(m.inputs[1].unit, "N/m");
    EXPECT_EQ(m.order(), l.order());
    dynamics::Vector y, dx;
    m.output(0.0, {0.1, 0.0, 0.0, 0.0, 0.0}, {0.0, 20.0}, y);
    EXPECT_DOUBLE_EQ(y[static_cast<size_t>(l.firstCoefficient)], 70.0);
    EXPECT_NEAR(y[static_cast<size_t>(l.storedEnergy)], 0.5 * 170.0 * 0.01, 1e-15);
    EXPECT_NEAR(y[2], -170.0 * 0.1, 1e-12);  // the acceleration
    m.derivative(0.0, {0.1, 0.0, 0.0, 0.0, 0.0}, {0.0, 400.0}, dx);
    EXPECT_TRUE(std::isnan(dx[1]));
}

TEST(TunableNetwork, ChangingTheStiffnessUnderLoadDoesParametricWorkAndTheLedgerCloses)
{
    // Stiffening a strained spring adds energy, softening it removes energy; the ledger
    // external + parametric = change of stored + dissipated holds through a ramp of the
    // control while the resonator is driven and damped.
    const TunableNetwork net = resonator(0.4, 100.0, 50.0, 400.0);
    auto built = stateModel(net);
    ASSERT_TRUE(built);
    const dynamics::StateModel& m = built.value().model;
    const TunableLayout& l = built.value().layout;
    const auto control = [](double t) { return t < 2.0 ? 0.0 : t < 6.0 ? 60.0 * (t - 2.0) : 240.0; };  // 50 -> 290 N/m in 4 s
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& x, dynamics::Vector& dx) { m.derivative(t, x, {2.0 * std::cos(13.0 * t), control(t)}, dx); };
    dynamics::IntegrationOptions o;
    o.step = 1e-3;
    dynamics::Integrator integrator(o);
    dynamics::Vector x(static_cast<size_t>(l.order()), 0.0), start = x;
    double t = 0.0;
    ASSERT_TRUE(integrator.advance(rhs, t, x, 10.0));
    const TunableLedger ledgerAll = ledger(net, l, start, {0.0, control(0.0)}, x, {0.0, control(10.0)});
    EXPECT_LT(ledgerAll.residual, 1e-6);
    EXPECT_GT(ledgerAll.externalWork, 0.0);
    EXPECT_GT(ledgerAll.dissipated, 0.0);
    EXPECT_GT(ledgerAll.parametricWork[0], 0.0);  // stiffening a vibrating spring costs work
    EXPECT_NEAR(ledgerAll.externalWork + ledgerAll.parametricTotal, ledgerAll.storedFinal - ledgerAll.storedInitial + ledgerAll.dissipated,
                1e-6 * ledgerAll.externalWork);
    // Closed form: a free undamped oscillator whose stiffness changes slowly keeps its action
    // E / omega (adiabatic invariance): E_end / E_start = sqrt(k_end / k_start), and the
    // difference is the parametric work.
    const TunableNetwork free = resonator(0.0, 100.0, 50.0, 400.0);
    auto fm = stateModel(free);
    ASSERT_TRUE(fm);
    const auto slow = [](double time) { return 250.0 * time / 200.0; };  // 150 -> 400 N/m over 200 s (about 500 periods)
    const dynamics::Rhs fr = [&](double time, const dynamics::Vector& s, dynamics::Vector& ds) { fm.value().model.derivative(time, s, {0.0, slow(time)}, ds); };
    dynamics::Vector s(static_cast<size_t>(fm.value().layout.order()), 0.0);
    s[0] = 0.05;
    const dynamics::Vector s0 = s;
    double time = 0.0;
    dynamics::IntegrationOptions fo;
    fo.step = 5e-4;
    dynamics::Integrator fi(fo);
    ASSERT_TRUE(fi.advance(fr, time, s, 200.0));
    const TunableLedger adiabatic = ledger(free, fm.value().layout, s0, {0.0, 0.0}, s, {0.0, 250.0});
    EXPECT_NEAR(adiabatic.storedFinal / adiabatic.storedInitial, std::sqrt(400.0 / 150.0), 2e-3);
    EXPECT_NEAR(adiabatic.parametricWork[0], adiabatic.storedFinal - adiabatic.storedInitial, 1e-6 * adiabatic.storedInitial);
    EXPECT_LT(adiabatic.residual, 1e-6);
    // An instantaneous change at zero displacement costs nothing; at the turning point it
    // costs (delta k) x^2 / 2.
    dynamics::Vector atTurn(static_cast<size_t>(fm.value().layout.order()), 0.0);
    atTurn[0] = 0.05;
    const TunableLedger jump = ledger(free, fm.value().layout, atTurn, {0.0, 0.0}, atTurn, {0.0, 100.0});
    EXPECT_NEAR(jump.parametricWork[0], 0.5 * 100.0 * 0.05 * 0.05, 1e-15);
}

TEST(TunableNetwork, ATunableDamperOnlyDissipates)
{
    TunableNetwork net;
    net.network = duffingNetwork({1.0, 0.0, 100.0, 0.0});
    net.tunables = {{"load", "damper", 0, -1, 0.2, 0.0, 5.0}};
    auto built = stateModel(net);
    ASSERT_TRUE(built) << built.message();
    const auto& l = built.value().layout;
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& x, dynamics::Vector& dx) { built.value().model.derivative(t, x, {0.0, t < 1.0 ? 0.0 : 1.8}, dx); };
    dynamics::Vector x(static_cast<size_t>(l.order()), 0.0);
    x[0] = 0.1;
    const dynamics::Vector x0 = x;
    double t = 0.0;
    dynamics::IntegrationOptions o;
    o.step = 1e-3;
    dynamics::Integrator integrator(o);
    ASSERT_TRUE(integrator.advance(rhs, t, x, 3.0));
    const TunableLedger led = ledger(net, l, x0, {0.0, 0.0}, x, {0.0, 1.8});
    EXPECT_DOUBLE_EQ(led.parametricTotal, 0.0);  // a damper stores nothing: changing it does no work
    EXPECT_NEAR(led.dissipated, led.storedInitial - led.storedFinal, 1e-7);
    EXPECT_NEAR(x[static_cast<size_t>(l.firstStructuralWork)], led.dissipated, 1e-12);  // all of it in the tunable damper
    EXPECT_LT(led.storedFinal, 0.05 * led.storedInitial);  // the heavier damping after 1 s removed nearly everything
}
