// The adaptive plant (REQ-CHAT-20261128-128, -129, RES-ADS-020, RES-ADS-023): the time-domain
// equations of a resonator with a piezoelectric load against the existing steady harmonic
// solution of mechanics/PiezoelectricBeam.h (an independent implementation of the same
// model), the phasor solution of this file, the energy ledger, tuning and coupling.
#include "coupling/AdaptivePlant.h"
#include "dynamics/Integrators.h"
#include "mechanics/PiezoelectricBeam.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;

namespace {
constexpr double kPi = 3.14159265358979323846;

// The unimorph of the harvester tests: steel 0.5 mm under PZT-5A 0.2 mm, 40 x 10 mm, a 2 g tip mass.
mechanics::HarvesterModel unimorph()
{
    mechanics::HarvesterSpec s;
    s.plies = {mechanics::Ply::isotropic("steel", 0.5e-3, 200e9, 0.29, 7850), mechanics::Ply::isotropic("pzt", 0.2e-3, 61e9, 0.35, 7750)};
    s.width = 0.01;
    s.length = 0.04;
    s.tipMass = 0.002;
    s.dampingRatio = 0.01;
    s.piezo = {{1, -171e-12, 1700.0, +1, 0.0, 1.0}};
    auto m = mechanics::harvesterModel(s);
    EXPECT_TRUE(m.ok()) << m.message();
    return m.value();
}

ResonatorUnit unitOf(const mechanics::HarvesterModel& h, double load)
{
    ResonatorUnit u;
    u.name = "harvester";
    u.mass = h.mass;
    u.forcingMass = h.forcingMass;
    u.damping = h.damping;
    u.stiffness = h.stiffness;
    u.coupling = h.theta;
    u.capacitance = h.capacitance;
    u.load = load;
    return u;
}

struct Steady {
    double displacement = 0.0, voltage = 0.0, loadPower = 0.0, inputPower = 0.0;
    PlantLedger ledger;
};
// Integrates to the steady state under a(t) = A cos(2 pi f t) and measures one last stretch.
Steady driven(const AdaptivePlant& plant, double f, double acceleration, double control = 0.0, int settle = 600, int measure = 40)
{
    auto built = stateModel(plant);
    EXPECT_TRUE(built) << built.message();
    const PlantModel& pm = built.value();
    dynamics::Vector inputs(static_cast<size_t>(pm.layout.inputs), 0.0);
    if (pm.layout.tunables > 0)
        inputs[static_cast<size_t>(pm.layout.firstControl)] = control;
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& x, dynamics::Vector& dx) {
        dynamics::Vector u = inputs;
        u[0] = acceleration * std::cos(2 * kPi * f * t);
        pm.model.derivative(t, x, u, dx);
    };
    dynamics::IntegrationOptions o;
    o.step = 1.0 / f / 200.0;
    dynamics::Integrator integrator(o);
    dynamics::Vector x(static_cast<size_t>(pm.layout.order), 0.0);
    double t = 0.0;
    EXPECT_TRUE(integrator.advance(rhs, t, x, settle / f));
    const dynamics::Vector start = x;
    Steady s;
    const double t0 = t;
    for (int k = 0; k < measure * 200; ++k) {
        EXPECT_TRUE(integrator.advance(rhs, t, x, t0 + (k + 1) * o.step));
        s.displacement = std::max(s.displacement, std::abs(x[0]));
        s.voltage = std::max(s.voltage, std::abs(x[2]));
    }
    dynamics::Vector u0 = inputs, u1 = inputs;
    u0[0] = acceleration * std::cos(2 * kPi * f * t0);
    u1[0] = acceleration * std::cos(2 * kPi * f * t);
    s.ledger = ledger(plant, pm, start, u0, x, u1);
    s.loadPower = s.ledger.loadTotal / (t - t0);
    s.inputPower = s.ledger.inputWork / (t - t0);
    return s;
}
}  // namespace

TEST(AdaptivePlant, TheTimeDomainHarvesterReachesTheSteadyHarmonicSolution)
{
    const mechanics::HarvesterModel h = unimorph();
    for (double detune : {0.97, 1.0, 1.02}) {
        const double f = detune * h.shortCircuitHz, load = mechanics::optimalLoad(h, f), acceleration = 2.0;
        AdaptivePlant plant;
        plant.units = {unitOf(h, load)};
        const Steady s = driven(plant, f, acceleration);
        // The existing phasor model of the same equations (mechanics), computed separately.
        const mechanics::HarvesterPoint reference = mechanics::harvesterResponse(h, f, load, acceleration);
        EXPECT_NEAR(s.displacement / std::abs(reference.displacement), 1.0, 2e-3) << detune;
        EXPECT_NEAR(s.voltage / std::abs(reference.voltage), 1.0, 2e-3) << detune;
        EXPECT_NEAR(s.loadPower / reference.electricalPower, 1.0, 2e-3) << detune;
        EXPECT_NEAR(s.inputPower / reference.inputPower, 1.0, 2e-3) << detune;
        // This file's own phasor solution is the same.
        const HarmonicPoint own = harmonicResponse(plant.units[0], 0.0, f, acceleration);
        EXPECT_NEAR(own.displacement / std::abs(reference.displacement), 1.0, 1e-9);
        EXPECT_NEAR(own.loadPower / reference.electricalPower, 1.0, 1e-9);
        EXPECT_NEAR(own.inputPower / reference.inputPower, 1.0, 1e-9);
        EXPECT_NEAR(own.inputPower, own.loadPower + own.mechanicalLoss, 1e-9 * own.inputPower);
        // In the steady state the input is shared between the load and the mechanical loss.
        EXPECT_LT(s.ledger.residual, 1e-5);
        EXPECT_NEAR(s.ledger.inputWork, s.ledger.loadTotal + s.ledger.mechanicalLoss + (s.ledger.storedFinal - s.ledger.storedInitial), 1e-5 * s.ledger.inputWork);
    }
    EXPECT_NEAR(shortCircuitHz(unitOf(h, 1e3), 0.0), h.shortCircuitHz, 1e-9);
    EXPECT_NEAR(openCircuitHz(unitOf(h, 1e3), 0.0), h.openCircuitHz, 1e-9);
}

TEST(AdaptivePlant, TuningMovesTheResonanceAndTheLedgerCountsTheParametricWork)
{
    const mechanics::HarvesterModel h = unimorph();
    ResonatorUnit u = unitOf(h, mechanics::optimalLoad(h, h.shortCircuitHz));
    u.tunable = true;
    u.tuningMinimum = 0.0;
    u.tuningMaximum = 0.5 * h.stiffness;
    AdaptivePlant plant;
    plant.units = {u};
    // Driven 8 % above the untuned resonance: tuned to the drive, the harvester delivers far more.
    const double f = 1.08 * h.shortCircuitHz, tuned = u.mass * std::pow(2 * kPi * f, 2) - u.stiffness;
    ASSERT_GT(tuned, 0.0);
    ASSERT_LT(tuned, u.tuningMaximum);
    EXPECT_NEAR(shortCircuitHz(u, tuned), f, 1e-9);
    const Steady off = driven(plant, f, 2.0, 0.0), on = driven(plant, f, 2.0, tuned);
    EXPECT_GT(on.loadPower, 10.0 * off.loadPower);
    EXPECT_NEAR(on.loadPower / harmonicResponse(u, tuned, f, 2.0).loadPower, 1.0, 3e-3);
    EXPECT_LT(on.ledger.residual, 1e-5);
    EXPECT_NEAR(on.ledger.parametricWork, 0.0, 1e-9 * on.ledger.inputWork);  // a constant control does no work
    // A ramp of the tuning while vibrating does: the ledger closes with it.
    auto built = stateModel(plant);
    ASSERT_TRUE(built);
    const PlantModel& pm = built.value();
    const auto control = [&](double t) { return std::min(tuned, tuned * t / 0.5); };
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& x, dynamics::Vector& dx) {
        pm.model.derivative(t, x, {2.0 * std::cos(2 * kPi * f * t), 0.0, control(t)}, dx);
    };
    dynamics::IntegrationOptions o;
    o.step = 1.0 / f / 200.0;
    dynamics::Integrator integrator(o);
    dynamics::Vector x(static_cast<size_t>(pm.layout.order), 0.0);
    const dynamics::Vector x0 = x;
    double t = 0.0;
    ASSERT_TRUE(integrator.advance(rhs, t, x, 1.0));
    const PlantLedger ramp = ledger(plant, pm, x0, {2.0, 0.0, 0.0}, x, {2.0 * std::cos(2 * kPi * f * 1.0), 0.0, control(1.0)});
    EXPECT_GT(std::abs(ramp.parametricWork), 1e-6 * ramp.inputWork);
    EXPECT_LT(ramp.residual, 1e-5);
    // A control beyond the tuning spring's range stops the integration.
    const dynamics::Rhs beyond = [&](double time, const dynamics::Vector& s, dynamics::Vector& ds) { pm.model.derivative(time, s, {0.0, 0.0, 2.0 * u.tuningMaximum}, ds); };
    dynamics::Vector y = x0;
    double t2 = 0.0;
    EXPECT_FALSE(integrator.advance(beyond, t2, y, 0.01));
}

TEST(AdaptivePlant, AMechanicalResonatorACubicStiffnessAndCoupledUnits)
{
    // theta = 0: a mass on a spring; the steady amplitude is the closed form.
    ResonatorUnit u;
    u.name = "absorber";
    u.mass = 0.02;
    u.damping = 0.05;
    u.stiffness = 800.0;
    AdaptivePlant plant;
    plant.units = {u};
    const double f = 30.0, w = 2 * kPi * f, a = 1.5;
    const Steady s = driven(plant, f, a);
    EXPECT_NEAR(s.displacement, u.mass * a / std::hypot(u.stiffness - u.mass * w * w, u.damping * w), 2e-3 * s.displacement);
    EXPECT_DOUBLE_EQ(s.loadPower, 0.0);
    // Two units joined by a spring: the undriven one moves, the ledger closes.
    ResonatorUnit second = u;
    second.name = "second";
    second.forcingMass = 1e-12;  // hardly driven by the base
    AdaptivePlant two;
    two.units = {u, second};
    two.couplings = {{0, 1, 40.0}};
    auto built = stateModel(two);
    ASSERT_TRUE(built) << built.message();
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& x, dynamics::Vector& dx) { built.value().model.derivative(t, x, {a * std::cos(w * t), 0.0, 0.0}, dx); };
    dynamics::IntegrationOptions o;
    o.step = 1.0 / f / 200.0;
    dynamics::Integrator integrator(o);
    dynamics::Vector x(static_cast<size_t>(built.value().layout.order), 0.0);
    const dynamics::Vector x0 = x;
    double t = 0.0;
    ASSERT_TRUE(integrator.advance(rhs, t, x, 5.0));
    EXPECT_GT(std::abs(x[1]) + std::abs(x[3]), 1e-6);  // the second unit is in motion
    EXPECT_LT(ledger(two, built.value(), x0, {a, 0.0, 0.0}, x, {a * std::cos(w * 5.0), 0.0, 0.0}).residual, 1e-5);
    // Refusals.
    AdaptivePlant bad = plant;
    bad.units[0].load = 1e3;
    EXPECT_NE(bad.validate().message().find("no transducer"), std::string::npos);
    bad = plant;
    bad.units[0].coupling = 1e-3;
    EXPECT_NE(bad.validate().message().find("capacitance"), std::string::npos);
    bad = two;
    bad.couplings[0].b = 0;
    EXPECT_FALSE(bad.validate());
    bad = plant;
    bad.units[0].tunable = true;
    EXPECT_FALSE(bad.validate());
    EXPECT_FALSE(AdaptivePlant{}.validate());
}
