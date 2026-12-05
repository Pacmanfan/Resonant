// REH-1 verified as an engineering system (REQ-CHAT-20261128-122, Prompt 33 step 9, RES-REH-046..): what
// the earlier tests of the harvester did not check against an independent value - the transducer at open
// and short circuit against its lumped equations, the coupling energy against the resonances, the
// cantilever's and the resonator's scaling laws, the coupling's sign, the damper's dissipation, the
// transient's convergence with its time step, the acoustic structure's reflection and transmission, and a
// constraint enforced by an optimization run. Every expected value is computed here from the model's
// stated equations or a closed form, never taken from the solver under test.
#include "coupling/EnergyHarvester.h"
#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/EnergyHarvesterWorkspace.h"
#include "coupling/HarvesterOptimization.h"
#include "coupling/HarvesterStructures.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"
#include "optimization/Problem.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

HarvesterDevice with(const HarvesterDevice& d, const std::string& path, double value)
{
    auto changed = withHarvesterParameter(d, path, value);
    EXPECT_TRUE(changed.ok()) << path << ": " << changed.message();
    return changed.ok() ? changed.value() : d;
}

HarvesterDescription describe(const HarvesterDevice& d)
{
    auto description = describeHarvester(d);
    EXPECT_TRUE(description.ok()) << description.message();
    return description.ok() ? description.value() : HarvesterDescription{};
}

HarvesterHarmonicResult solve(const HarvesterDevice& d, double frequencyHz = 0.0)
{
    auto r = solveHarvesterHarmonic(d, frequencyHz);
    EXPECT_TRUE(r.ok()) << r.message();
    return r.ok() ? r.value() : HarvesterHarmonicResult{};
}

}  // namespace

// 19.3: at open terminals the transducer's charge stays on its capacitance, V = theta x / C; at short-circuited
// terminals all of it flows, I = j omega theta x. The lumped transducer, C dV/dt + V/R = theta dx/dt, gives both
// limits; a 1 GOhm and a 10 mOhm load are within 1e-3 of them at REH-1's frequency (omega R C far from 1).
TEST(HarvesterVerification, OpenAndShortedTerminalsFollowTheLumpedTransducer)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    mechanics::HarvesterModel model = describe(reh).resonator.model;
    model.theta = std::abs(model.theta);  // its sign is the poling's (ReversedPolingReversesTheVoltageAndNothingElse)
    ASSERT_GT(model.theta, 0.0);
    ASSERT_GT(model.capacitance, 0.0);
    const HarvesterHarmonicResult open = solve(with(reh, "circuit.resistance", 1e9));
    ASSERT_FALSE(open.resonators.empty());
    const double omega = 2.0 * kPi * open.frequency;
    const auto& o = open.resonators.front();
    EXPECT_NEAR(std::abs(o.voltage), model.theta * std::abs(o.tipDisplacement) / model.capacitance,
                1e-3 * model.theta * std::abs(o.tipDisplacement) / model.capacitance);
    const HarvesterHarmonicResult shorted = solve(with(reh, "circuit.resistance", 1e-2));
    const auto& s = shorted.resonators.front();
    EXPECT_NEAR(std::abs(s.current), omega * model.theta * std::abs(s.tipDisplacement), 1e-3 * omega * model.theta * std::abs(s.tipDisplacement));
    // Neither limit delivers power to speak of; a matched load does (the same incident wave).
    const HarvesterHarmonicResult matched = solve(with(reh, "circuit.resistance", 1.0 / (omega * model.capacitance)));
    EXPECT_LT(open.loadPower, 0.01 * matched.loadPower);
    EXPECT_LT(shorted.loadPower, 0.01 * matched.loadPower);
    // Power at the load is V^2 / 2R and V I* / 2: the same number.
    const auto& m = matched.resonators.front();
    const double r = 1.0 / (omega * model.capacitance);
    EXPECT_NEAR(m.loadPower, 0.5 * std::norm(m.voltage) / r, 1e-9 * m.loadPower);
    EXPECT_NEAR(m.loadPower, 0.5 * std::real(m.voltage * std::conj(m.current)), 1e-9 * m.loadPower);
}

// 19.3: the electromechanical coupling's energy share k^2 = theta^2 / (K C), and the resonances it moves: the
// short-circuit resonance sqrt(K / m) and the open-circuit one sqrt((K + theta^2 / C) / m), so f_oc = f_sc sqrt(1 + k^2).
TEST(HarvesterVerification, TheCouplingEnergyMovesTheResonanceAsTheLumpedEquationsSay)
{
    const mechanics::HarvesterModel m = describe(HarvesterDevice::reference()).resonator.model;
    const double k2 = m.theta * m.theta / (m.stiffness * m.capacitance);
    EXPECT_NEAR(m.couplingSquared, k2, 1e-12 * k2);
    EXPECT_NEAR(m.shortCircuitHz, std::sqrt(m.stiffness / m.mass) / (2.0 * kPi), 1e-9 * m.shortCircuitHz);
    EXPECT_NEAR(m.openCircuitHz, std::sqrt((m.stiffness + m.theta * m.theta / m.capacitance) / m.mass) / (2.0 * kPi), 1e-9 * m.openCircuitHz);
    auto natural = harvesterNaturalFrequencies(HarvesterDevice::reference());
    ASSERT_TRUE(natural.ok()) << natural.message();
    ASSERT_FALSE(natural.value().cantileverOpen.empty());
    EXPECT_NEAR(natural.value().cantileverOpen[0] / natural.value().cantileverShorted[0], std::sqrt(1.0 + k2), 1e-9);
    // The damper: c = 2 zeta sqrt(K m), and what it dissipates at a frequency is c |v|^2 / 2.
    EXPECT_NEAR(m.damping, 2.0 * m.dampingRatio * std::sqrt(m.stiffness * m.mass), 1e-9 * m.damping);
}

// 19.2: the cantilever's Euler-Bernoulli frequency goes as 1 / L^2 at a fixed section, and the Helmholtz
// resonance as 1 / sqrt(V) at a fixed neck: f = (c / 2 pi) sqrt(S / (V L')), the end-corrected neck L' not
// depending on the cavity.
TEST(HarvesterVerification, TheResonatorsScaleAsTheirClosedFormsSay)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    const double length = harvesterParameter(reh, "resonator.length").value();
    const HarvesterDescription a = describe(reh);
    const HarvesterDescription b = describe(with(reh, "resonator.length", 1.2 * length));
    EXPECT_NEAR(a.resonator.model.eulerBernoulliHz / b.resonator.model.eulerBernoulliHz, 1.44, 1e-9);
    // Longer with the same mass at its tip: softer, so lower; the tip mass keeps the drop below the bare beam's.
    EXPECT_LT(b.resonator.model.shortCircuitHz, a.resonator.model.shortCircuitHz);
    const double cavity = harvesterParameter(reh, "collector.helmholtz.cavityLength").value();
    const HarvesterDescription c = describe(with(reh, "collector.helmholtz.cavityLength", 2.0 * cavity));
    ASSERT_TRUE(a.helmholtz && c.helmholtz);
    EXPECT_NEAR(c.helmholtz->frequencyHz / a.helmholtz->frequencyHz, 1.0 / std::sqrt(2.0), 1e-9);
}

// 19.4: the coupling's sign. Poling the piezoelectric layer the other way reverses the voltage and changes
// nothing else: the same deflection, the same power.
TEST(HarvesterVerification, ReversedPolingReversesTheVoltageAndNothingElse)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    ASSERT_EQ(harvesterParameter(reh, "transducers.0.poling").value(), 1.0);
    const HarvesterHarmonicResult a = solve(reh), b = solve(with(reh, "transducers.0.poling", -1.0));
    ASSERT_FALSE(a.resonators.empty());
    ASSERT_FALSE(b.resonators.empty());
    const auto& x = a.resonators.front();
    const auto& y = b.resonators.front();
    EXPECT_LT(std::abs(y.voltage + x.voltage), 1e-9 * std::abs(x.voltage));
    EXPECT_LT(std::abs(y.tipDisplacement - x.tipDisplacement), 1e-9 * std::abs(x.tipDisplacement));
    EXPECT_NEAR(b.loadPower, a.loadPower, 1e-9 * a.loadPower);
}

// 19.2: the cantilever's damping dissipates c |v|^2 / 2 at its tip velocity, with c = 2 zeta sqrt(K m); the
// structural loss the solution reports is that number.
TEST(HarvesterVerification, TheStructuralLossIsTheDampersWork)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    const mechanics::HarvesterModel m = describe(reh).resonator.model;
    for (double f : {200.0, 224.0, 250.0}) {
        const HarvesterHarmonicResult r = solve(reh, f);
        ASSERT_FALSE(r.resonators.empty());
        const auto& c = r.resonators.front();
        const double omega = 2.0 * kPi * f;
        EXPECT_NEAR(std::abs(c.tipVelocity), omega * std::abs(c.tipDisplacement), 1e-9 * std::abs(c.tipVelocity)) << f;
        const double expected = 0.5 * 2.0 * m.dampingRatio * std::sqrt(m.stiffness * m.mass) * std::norm(c.tipVelocity);
        EXPECT_NEAR(c.structuralLoss, expected, 1e-6 * expected) << f;
    }
}

// 19.4: the transient's time step. The integration (fourth-order Runge-Kutta) takes the smaller of the asked
// fraction of the fastest coupled period and half the circuit's time constant, so REH-1's settled power is the
// same to 1e-6 whatever fraction is asked for (eight times finer than the circuit asks changes it by about 1e-7): the step resolves the fastest dynamics, and the run's energy
// residual stays below 1e-6 of its input (numerically converged and stable, not merely bounded).
TEST(HarvesterVerification, TheTransientIsResolvedWhateverStepIsAskedFor)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    const auto settled = [&](double stepsPerPeriod) {
        HarvesterTransientOptions options;
        options.duration = 0.6;
        options.samples = 3000;
        options.stepsPerPeriod = stepsPerPeriod;
        auto t = solveHarvesterTransient(reh, options);
        EXPECT_TRUE(t.ok()) << t.message();
        if (!t.ok())
            return 0.0;
        EXPECT_TRUE(t.value().verified);
        EXPECT_LT(std::abs(t.value().residual), 1e-6 * t.value().apertureWork) << stepsPerPeriod;
        double energy = 0.0, span = 0.0;
        const auto& x = t.value();
        for (size_t i = 1; i < x.time.size(); ++i)
            if (x.time[i] > 0.4) {
                energy += 0.5 * (x.loadPower[i] + x.loadPower[i - 1]) * (x.time[i] - x.time[i - 1]);
                span += x.time[i] - x.time[i - 1];
            }
        return energy / span;
    };
    const double fine = settled(800.0);
    ASSERT_GT(fine, 0.0);
    for (double steps : {25.0, 50.0, 100.0})
        EXPECT_NEAR(settled(steps), fine, 1e-6 * fine) << steps;
}

// 19.1: reflection and transmission through the acoustic structure, from its own two-port: a duct ended in its
// characteristic impedance reflects nothing (its input impedance is that impedance, at any length), a rigid end
// reflects everything (no power goes in), and a lossless duct passes every watt it receives.
TEST(HarvesterVerification, ADuctReflectsNothingIntoItsOwnImpedanceEverythingAtARigidEndAndPassesItsPower)
{
    HarvesterStructure duct;
    duct.kind = "duct";
    duct.parameters = {{"length", 0.3}, {"radius", 0.01}};
    const HarvesterDevice reh = HarvesterDevice::reference();
    auto network = structureNetwork(duct, reh.system.medium);
    ASSERT_TRUE(network.ok()) << network.message();
    const double area = kPi * 0.01 * 0.01;
    const Complex zc(reh.system.medium.impedance() / area, 0.0);  // Pa s/m^3
    for (double f : {150.0, 224.0, 400.0}) {
        const TwoPort t = structureTransfer(network.value(), f);
        const Complex u(1e-6, 0.0), p = zc * u;
        const Complex pin = t[0] * p + t[1] * u, uin = t[2] * p + t[3] * u;
        const Complex zin = pin / uin;
        EXPECT_LT(std::abs((zin - zc) / (zin + zc)), 1e-9) << f;  // the reflection coefficient at the mouth
        const StructureFlow flow = structureFlow(network.value(), f, p, u);
        EXPECT_NEAR(flow.inflow, 0.5 * std::real(p * std::conj(u)), 1e-9 * flow.inflow) << f;
        EXPECT_NEAR(flow.inflow, flow.outflow, 1e-9 * flow.outflow) << f;
        EXPECT_NEAR(flow.dissipated, 0.0, 1e-9 * flow.inflow) << f;
        // A rigid end (U = 0): standing waves only, nothing flows in.
        const StructureFlow rigid = structureFlow(network.value(), f, Complex(1.0, 0.0), Complex(0.0, 0.0));
        EXPECT_NEAR(rigid.inflow, 0.0, 1e-15) << f;
    }
}

// 19.5: a stated limit is enforced by the run, not only reported. The voltage across the load rises with its
// resistance; a limit at the voltage of a 25 kOhm load excludes the unconstrained optimum (above 30 kOhm). The
// engine finds candidates on both sides of the limit; each is feasible exactly when it meets it; the best it
// keeps meets it and delivers less than the best candidate that does not.
TEST(HarvesterVerification, AVoltageLimitIsEnforcedByTheOptimizationRun)
{
    using namespace resonant::optimization;
    auto project = Project::createNew("harvester");
    HarvesterWorkspace w;
    ASSERT_TRUE(w.put(HarvesterDevice::reference()).ok());
    storeHarvesterWorkspace(*project, w);
    const json base = {{"device", "reh-1"}, {"range", {150.0, 320.0}}, {"points", 69}};
    auto plain = bindHarvesterAdapter(designSnapshot(*project), base);
    ASSERT_TRUE(plain.ok()) << plain.message();
    const auto at = [&](double r, const char* quantity) {
        const Evaluation e = plain.value()->evaluate({{"harvester/circuit.resistance", r}}, "harvester.reduced-order");
        EXPECT_TRUE(e.ok()) << e.message;
        return e.quantities.at(quantity);
    };
    ASSERT_LT(at(2.5e4, "voltage"), at(5e4, "voltage"));
    ASSERT_LT(at(2.5e4, "loadPower"), at(4e4, "loadPower"));  // the optimum lies above 25 kOhm
    const double limit = at(2.5e4, "voltage");
    json limited = base;
    limited["limits"] = {{"maxVoltage", limit}};
    auto ev = bindHarvesterAdapter(designSnapshot(*project), limited);
    ASSERT_TRUE(ev.ok()) << ev.message();
    OptimizationProblem p;
    p.id = "reh-1-voltage";
    p.name = "REH-1 under a voltage limit";
    p.adapterId = kHarvesterAdapterId;
    p.adapterConfig = limited;
    p.modelId = "harvester.reduced-order";
    const DesignVariable* r = ev.value()->capabilities().variable("harvester/circuit.resistance");
    ASSERT_NE(r, nullptr);
    p.space.variables.push_back(*r);
    p.space.variables[0].lower = 1e4;
    p.space.variables[0].upper = 1.2e5;
    Objective o;
    o.id = o.label = "power";
    o.quantity = "loadPower";
    o.sense = Sense::Maximize;
    o.scale = 1e-4;
    p.objectives = {o};
    p.algorithm.algorithm = "random";
    p.algorithm.maxEvaluations = 40;
    p.algorithm.seed = 7;
    ASSERT_TRUE(p.validateAgainst(ev.value()->capabilities()).ok()) << p.validateAgainst(ev.value()->capabilities()).message();
    auto run = runOptimization(p, ev.value());
    ASSERT_TRUE(run.ok()) << run.message();
    int feasible = 0, infeasible = 0;
    double bestFeasiblePower = 0.0, bestPower = 0.0;
    for (const Candidate& c : run.value().candidates) {
        if (!c.evaluation.ok())
            continue;
        const bool meets = c.evaluation.quantities.at("voltage") <= limit;
        EXPECT_EQ(c.feasible, meets) << c.point.values.at("circuit.resistance");
        (meets ? feasible : infeasible) += 1;
        bestPower = std::max(bestPower, c.evaluation.quantities.at("loadPower"));
        if (meets)
            bestFeasiblePower = std::max(bestFeasiblePower, c.evaluation.quantities.at("loadPower"));
    }
    EXPECT_GT(feasible, 0);
    EXPECT_GT(infeasible, 0);
    ASSERT_TRUE(run.value().best);
    const Candidate& best = run.value().candidates[*run.value().best];
    EXPECT_TRUE(best.feasible);
    EXPECT_LE(best.evaluation.quantities.at("voltage"), limit);
    EXPECT_EQ(best.evaluation.quantities.at("constraint.violations"), 0.0);
    EXPECT_EQ(best.evaluation.quantities.at("loadPower"), bestFeasiblePower);
    EXPECT_LT(bestFeasiblePower, bestPower);  // the limit cost power: it was enforced, not merely reported
}
