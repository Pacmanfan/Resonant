// The general electromechanical transduction system (Prompt 30, Parts III.2-III.5 and IV;
// REQ-CHAT-20261128-062; RES-BELL-011, -013; ADR-000247). References calculated here: the single-mode
// closed-form response, the damped oscillator's decay, the moving-coil generator's electrical
// damping, and a partitioned iteration as a second formulation.

#include "conversion/LoadCircuit.h"
#include "conversion/Transduction.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::conversion;

namespace {

constexpr double kPi = std::numbers::pi;
const std::complex<double> kJ(0.0, 1.0);

LoadCircuit load(LoadCircuit::Kind kind, double r = 0.0, double c = 0.0)
{
    LoadCircuit l;
    l.kind = kind;
    l.resistance = r;
    l.capacitance = c;
    return l;
}

// A single-mode piezoelectric harvester of round numbers: 200 Hz, zeta = 0.01, k^2 = 0.05.
struct Lumped {
    double m = 1e-3, k = 0.0, c = 0.0, theta = 0.0, cp = 20e-9;
    Lumped()
    {
        const double w = 2 * kPi * 200.0;
        k = m * w * w;
        c = 2 * 0.01 * std::sqrt(k * m);
        theta = std::sqrt(0.05 * k * cp);
    }
    TransductionSystem system(const LoadCircuit& l) const
    {
        Eigen::VectorXd mm(1), kk(1), cc(1), tt(1);
        mm << m;
        kk << k;
        cc << c;
        tt << theta;
        return piezoelectricTransduction(mm, kk, cc, tt, cp, l).value();
    }
};

}  // namespace

// One mode, a resistor: x = F / (k - omega^2 m + j omega c + j omega theta^2 / (j omega C + 1/R)) and
// V = j omega theta x / (j omega C + 1/R), written out here.
TEST(Transduction, ASingleModeMatchesItsClosedFormAndBalancesItsPowers)
{
    const Lumped h;
    const double force = 1e-3;
    for (double r : {1e3, 4e4, 1e7})
        for (double f : {150.0, 200.0, 204.0, 260.0}) {
            const double w = 2 * kPi * f;
            const std::complex<double> y = kJ * w * h.cp + 1.0 / r;
            const std::complex<double> x = force / (h.k - w * w * h.m + kJ * w * h.c + kJ * w * h.theta * h.theta / y);
            const std::complex<double> v = kJ * w * h.theta * x / y;
            auto s = solveHarmonic(h.system(load(LoadCircuit::Kind::Resistive, r)), Eigen::VectorXcd::Constant(1, force), f);
            ASSERT_TRUE(s.ok()) << s.message();
            EXPECT_NEAR(std::abs(s.value().displacement[0] - x), 0.0, 1e-9 * std::abs(x));
            EXPECT_NEAR(std::abs(s.value().electrical[0] - v), 0.0, 1e-9 * std::abs(v));
            const HarmonicEnergy& e = s.value().energy;
            // Each term from its own formula: the work of the force, the damper, the resistor.
            EXPECT_NEAR(e.input, 0.5 * std::real(force * std::conj(kJ * w * x)), 1e-9 * e.input);
            EXPECT_NEAR(e.structuralLoss, 0.5 * h.c * w * w * std::norm(x), 1e-9 * e.input);
            EXPECT_NEAR(e.useful, std::norm(v) / (2 * r), 1e-9 * e.input);
            EXPECT_LT(std::abs(e.mechanicalResidual), 1e-9 * e.input);
            EXPECT_LT(std::abs(e.electricalResidual), 1e-9 * e.input);
            EXPECT_LT(s.value().residual, 1e-12);
        }
}

// Two-way coupling: the load changes the structure's response. Short circuit resonates at
// sqrt(k / m), open circuit at sqrt((k + theta^2 / C) / m); in between a resistor adds damping,
// most near R = 1 / (omega C). A one-way model would show none of this.
TEST(Transduction, TheElectricalLoadActsBackOnTheStructure)
{
    const Lumped h;
    const Eigen::VectorXcd force = Eigen::VectorXcd::Constant(1, 1e-3);
    auto peak = [&](const LoadCircuit& l) {
        double best = 0.0, at = 0.0;
        for (double f = 190.0; f <= 215.0; f += 0.005) {
            const double a = std::abs(solveHarmonic(h.system(l), force, f).value().displacement[0]);
            if (a > best) {
                best = a;
                at = f;
            }
        }
        return std::pair<double, double>(at, best);
    };
    const auto shortCircuit = peak(load(LoadCircuit::Kind::Short));
    const auto openCircuit = peak(load(LoadCircuit::Kind::Open));
    const auto matched = peak(load(LoadCircuit::Kind::Resistive, 1 / (2 * kPi * 200.0 * h.cp)));
    // The damped peak of a single oscillator sits at f_n sqrt(1 - 2 zeta^2).
    EXPECT_NEAR(shortCircuit.first, 200.0 * std::sqrt(1 - 2e-4), 0.01);
    EXPECT_NEAR(openCircuit.first, 200.0 * std::sqrt(1.05) * std::sqrt(1 - 2e-4 / 1.05), 0.01);
    EXPECT_GT(matched.first, shortCircuit.first);
    EXPECT_LT(matched.first, openCircuit.first);
    // The matched resistor damps the motion: for k^2 = 0.05 against 2 zeta = 0.02 it more than halves the peak.
    EXPECT_LT(matched.second, 0.5 * shortCircuit.second);
    // A capacitor moves the resonance between the two limits: k_eff = k + theta^2 / (C_p + C_L).
    const auto capacitive = peak(load(LoadCircuit::Kind::Capacitive, 0, h.cp));
    EXPECT_NEAR(capacitive.first, 200.0 * std::sqrt(1.025), 0.02);
    // Short circuit: no voltage state at all, and no electrical power.
    auto s = solveHarmonic(h.system(load(LoadCircuit::Kind::Short)), force, 200.0);
    ASSERT_TRUE(s.ok());
    EXPECT_EQ(s.value().electrical.size(), 0);
    EXPECT_EQ(s.value().energy.useful, 0.0);
    // Open circuit: a voltage, no power, V = theta x / C.
    auto o = solveHarmonic(h.system(load(LoadCircuit::Kind::Open)), force, 200.0);
    ASSERT_TRUE(o.ok());
    EXPECT_NEAR(std::abs(o.value().electrical[0] - h.theta * o.value().displacement[0] / h.cp), 0.0, 1e-9 * std::abs(o.value().electrical[0]));
    EXPECT_NEAR(o.value().energy.useful, 0.0, 1e-20);
}

// The same equations describe a moving-coil generator: with a negligible inductance the coil is
// a damper of (B l)^2 / (R_c + R_l), and the load receives the share R_l / (R_c + R_l) of it.
TEST(Transduction, AMovingCoilGeneratorIsTheSameSystemWithACurrentState)
{
    const double m = 0.01, k = m * std::pow(2 * kPi * 50.0, 2), c = 0.05, bl = 2.0, rc = 4.0, rl = 12.0, force = 0.1;
    auto system = electromagneticTransduction(m, k, c, bl, 1e-9, rc, rl);
    ASSERT_TRUE(system.ok()) << system.message();
    EXPECT_EQ(system.value().electricalState, "current");
    for (double f : {30.0, 50.0, 80.0}) {
        const double w = 2 * kPi * f;
        const double ce = bl * bl / (rc + rl);
        const std::complex<double> x = force / (k - w * w * m + kJ * w * (c + ce));
        auto s = solveHarmonic(system.value(), Eigen::VectorXcd::Constant(1, force), f);
        ASSERT_TRUE(s.ok()) << s.message();
        EXPECT_NEAR(std::abs(s.value().displacement[0] - x), 0.0, 1e-6 * std::abs(x));
        const double electrical = 0.5 * ce * w * w * std::norm(x);
        EXPECT_NEAR(s.value().energy.useful, electrical * rl / (rc + rl), 1e-6 * electrical);
        EXPECT_NEAR(s.value().energy.otherLoss, electrical * rc / (rc + rl), 1e-6 * electrical);
        EXPECT_LT(std::abs(s.value().energy.mechanicalResidual), 1e-9 * s.value().energy.input);
    }
    EXPECT_FALSE(electromagneticTransduction(m, k, c, bl, 1e-3, 0.0, 0.0).ok());
}

// The transient from rest under a harmonic force settles to the harmonic solution, and its energy
// balance - work, losses and stored energy each integrated separately - closes as the fourth power
// of the step.
TEST(Transduction, TheTransientSettlesToTheHarmonicSolutionAndItsBalanceConvergesWithTheStep)
{
    const Lumped h;
    const TransductionSystem system = h.system(load(LoadCircuit::Kind::Resistive, 4e4));
    const double f = 201.0, w = 2 * kPi * f, force = 1e-3;
    auto harmonic = solveHarmonic(system, Eigen::VectorXcd::Constant(1, force), f);
    ASSERT_TRUE(harmonic.ok());
    auto drive = [&](double t, Eigen::VectorXd& out) { out[0] = force * std::cos(w * t); };
    TransientOptions o;
    o.duration = 1.0;  // zeta omega t = 12 and more: the start has decayed to e^-12
    o.step = 1.0 / (f * 100);
    o.stride = 1;
    auto run = solveTransient(system, drive, o);
    ASSERT_TRUE(run.ok()) << run.message();
    EXPECT_TRUE(run.value().balanced) << run.value().relativeResidual;
    // The last period against Re{x e^{j omega t}} and Re{V e^{j omega t}}.
    const auto& samples = run.value().samples;
    for (size_t i = samples.size() - 100; i < samples.size(); i += 7) {
        const auto phase = std::exp(kJ * w * samples[i].time);
        EXPECT_NEAR(samples[i].displacement[0], std::real(harmonic.value().displacement[0] * phase), 2e-4 * std::abs(harmonic.value().displacement[0]));
        EXPECT_NEAR(samples[i].electrical[0], std::real(harmonic.value().electrical[0] * phase), 2e-4 * std::abs(harmonic.value().electrical[0]));
    }
    // The average useful power over the last period against the harmonic value.
    const double usefulPower = (samples.back().useful - samples[samples.size() - 101].useful) * f;
    EXPECT_NEAR(usefulPower, harmonic.value().energy.useful, 1e-3 * usefulPower);
    // Halving the step divides the balance's residual by sixteen or more (fourth order at least).
    TransientOptions coarse = o, fine = o;
    coarse.duration = fine.duration = 0.1;
    coarse.step = 1.0 / (f * 25);
    fine.step = 1.0 / (f * 50);
    coarse.energyTolerance = fine.energyTolerance = 1.0;
    const double rc = solveTransient(system, drive, coarse).value().maxResidual, rf = solveTransient(system, drive, fine).value().maxResidual;
    EXPECT_GT(rc / rf, 12.0);
    EXPECT_LT(rc / rf, 80.0);
    // A step that does not resolve the mode is refused, with the limit; a balance that does not close is reported, not hidden.
    TransientOptions tooLong = o;
    tooLong.step = 1.0 / (f * 5);
    auto refused = solveTransient(system, drive, tooLong);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("does not resolve"), std::string::npos);
    TransientOptions strict = coarse;
    strict.energyTolerance = 1e-14;
    auto unbalanced = solveTransient(system, drive, strict);
    ASSERT_TRUE(unbalanced.ok());
    EXPECT_FALSE(unbalanced.value().balanced);
    ASSERT_FALSE(unbalanced.value().notes.empty());
    EXPECT_NE(unbalanced.value().notes[0].find("not verified"), std::string::npos);
}

// Free decay after a burst: the envelope falls as e^{-zeta omega_n t} (short circuit), and the
// energy lost equals the damper's integral.
TEST(Transduction, AFreeDecayFollowsTheDampedOscillator)
{
    const Lumped h;
    const TransductionSystem system = h.system(load(LoadCircuit::Kind::Short));
    const double wn = 2 * kPi * 200.0;
    auto kick = [&](double t, Eigen::VectorXd& out) { out[0] = t < 0.0025 ? 1e-3 * std::sin(wn * t) : 0.0; };
    TransientOptions o;
    o.duration = 0.5;
    o.step = 1.0 / (200.0 * 200);
    auto run = solveTransient(system, kick, o);
    ASSERT_TRUE(run.ok());
    auto energyAt = [&](double t) {
        const auto& s = run.value().samples[size_t(std::llround(t / o.step))];
        return s.kinetic + s.elastic;
    };
    // The energy of a lightly damped oscillator decays as e^{-2 zeta omega_n t} (averaged over a period: compare a whole number of periods apart).
    const double t0 = 0.05, t1 = 0.25;
    EXPECT_NEAR(energyAt(t1) / energyAt(t0), std::exp(-2 * 0.01 * wn * (t1 - t0)), 2e-3 * energyAt(t1) / energyAt(t0));
    EXPECT_TRUE(run.value().balanced);
    EXPECT_NEAR(run.value().samples.back().work, run.value().samples.back().structuralLoss + energyAt(0.5), 1e-6 * run.value().samples.back().work);
}

// A rectifier on the coupled system: the storage capacitor charges, the balance closes to the
// switching resolution, and what left the structure equals what the circuit accounts for.
TEST(Transduction, ARectifierChargesItsStorageFromTheCoupledSystem)
{
    const Lumped h;
    LoadCircuit rect = load(LoadCircuit::Kind::RectifierStorage, 5e5);
    rect.storageCapacitance = 0.2e-6;
    rect.diodeDrop = 0.2;
    const TransductionSystem system = h.system(rect);
    const double f = 202.0, w = 2 * kPi * f;
    auto drive = [&](double t, Eigen::VectorXd& out) { out[0] = 2e-2 * std::cos(w * t); };
    TransientOptions o;
    o.duration = 1.0;
    o.step = 1.0 / (f * 2000);
    o.stride = 50;
    o.energyTolerance = 5e-3;
    auto run = solveTransient(system, drive, o, &rect);
    ASSERT_TRUE(run.ok()) << run.message();
    EXPECT_GT(run.value().switches, 300);
    const auto& last = run.value().samples.back();
    EXPECT_GT(last.storage, 1.0);                 // volts on the storage capacitor
    EXPECT_GT(last.useful, 0.0);                  // delivered to the load resistor
    EXPECT_GT(last.otherLoss, 0.0);               // in the diodes
    EXPECT_TRUE(run.value().balanced) << run.value().relativeResidual;
    EXPECT_LT(std::abs(run.value().transferResidual), 5e-3 * last.transferred);
    // The storage voltage has settled: equal within the ripple over the last tenth of a second.
    const auto& earlier = run.value().samples[run.value().samples.size() - 1 - size_t(0.1 / (o.step * o.stride))];
    EXPECT_NEAR(earlier.storage, last.storage, 0.03 * last.storage);
    // A nonlinear load needs the single voltage state: a moving-coil generator refuses it.
    auto generator = electromagneticTransduction(0.01, 1e3, 0.05, 2.0, 1e-3, 4.0, 12.0);
    TransientOptions g;
    g.duration = 0.1;
    g.step = 1e-5;
    EXPECT_FALSE(solveTransient(generator.value(), [](double, Eigen::VectorXd& out) { out[0] = 0.0; }, g, &rect).ok());
}

// The coupled problem by a second, separately written formulation: a staggered iteration between
// the structure and the circuit. Where it converges it reproduces the direct solution; where the
// coupling is strong against the damping it diverges, the divergence is detected and refused,
// and relaxation recovers the same solution.
TEST(Transduction, APartitionedIterationAgreesWhenItConvergesAndIsRefusedWhenItDoesNot)
{
    const Lumped h;
    const TransductionSystem system = h.system(load(LoadCircuit::Kind::Resistive, 4e4));
    const Eigen::VectorXcd force = Eigen::VectorXcd::Constant(1, 1e-3);
    // Off resonance the structure's impedance is large: the plain iteration converges fast.
    auto direct = solveHarmonic(system, force, 150.0);
    auto staggered = solveHarmonicPartitioned(system, force, 150.0);
    ASSERT_TRUE(direct.ok() && staggered.ok()) << staggered.message();
    EXPECT_TRUE(staggered.value().converged);
    EXPECT_LT(staggered.value().spectralRadius, 1.0);
    EXPECT_LT(staggered.value().iterations, 30);
    EXPECT_NEAR(std::abs(staggered.value().solution.displacement[0] - direct.value().displacement[0]), 0.0, 1e-8 * std::abs(direct.value().displacement[0]));
    EXPECT_NEAR(std::abs(staggered.value().solution.electrical[0] - direct.value().electrical[0]), 0.0, 1e-8 * std::abs(direct.value().electrical[0]));
    EXPECT_NEAR(staggered.value().solution.energy.useful, direct.value().energy.useful, 1e-8 * direct.value().energy.useful);
    // The residual history falls geometrically at the predicted rate.
    const auto& history = staggered.value().history;
    ASSERT_GE(history.size(), 4u);
    EXPECT_NEAR(history[3] / history[2], staggered.value().spectralRadius, 0.05 * staggered.value().spectralRadius);
    // At resonance: rho = theta^2 / (|Y| c) = k^2 / (2 zeta sqrt(2)) for the matched load, 1.8 here. It diverges.
    auto resonant = solveHarmonicPartitioned(system, force, 202.0);
    ASSERT_FALSE(resonant.ok());
    EXPECT_NE(resonant.message().find("did not converge"), std::string::npos);
    auto looked = solveHarmonicPartitioned(system, force, 202.0, {}, false);
    ASSERT_TRUE(looked.ok());
    EXPECT_FALSE(looked.value().converged);
    EXPECT_GT(looked.value().spectralRadius, 1.0);
    EXPECT_GT(looked.value().history.back(), looked.value().history.front());  // growing
    // Aitken's relaxation converges to the direct solution there.
    PartitionedOptions relaxed;
    relaxed.aitken = true;
    relaxed.relaxation = 0.3;
    auto recovered = solveHarmonicPartitioned(system, force, 202.0, relaxed);
    ASSERT_TRUE(recovered.ok()) << recovered.message();
    const auto exact = solveHarmonic(system, force, 202.0).value();
    EXPECT_NEAR(std::abs(recovered.value().solution.displacement[0] - exact.displacement[0]), 0.0, 1e-7 * std::abs(exact.displacement[0]));
    EXPECT_NEAR(recovered.value().solution.energy.useful, exact.energy.useful, 1e-7 * exact.energy.useful);
}
