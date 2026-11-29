// Nonlinear lumped networks (REQ-CHAT-20261128-123, RES-ADS-004, RES-ADS-005): the component
// catalog, each law against its own energy, the energy ledger by element, and the reference
// oscillators against independent references - the exact elliptic-integral periods of the
// free Duffing oscillator and of the pendulum, the closed-form linear response, and the
// harmonic-balance branches of the forced Duffing oscillator.
#include "foundation/Dimensions.h"
#include "oscillators/NonlinearNetwork.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::oscillators;

namespace {

constexpr double kPi = 3.14159265358979323846;

// The complete elliptic integral of the first kind K(m), m = k^2 (m < 1, negative allowed),
// by the arithmetic-geometric mean: K = pi / (2 agm(1, sqrt(1 - m))).
double ellipticK(double m)
{
    double a = 1.0, b = std::sqrt(1.0 - m);
    for (int i = 0; i < 40; ++i) {
        const double an = 0.5 * (a + b);
        b = std::sqrt(a * b);
        a = an;
    }
    return kPi / (2.0 * a);
}

// The mean period between downward zero crossings of a sampled signal (linear interpolation;
// at a zero crossing of a symmetric oscillator the curvature vanishes).
double measuredPeriod(const std::vector<double>& t, const std::vector<double>& x)
{
    double first = -1.0, last = -1.0;
    int crossings = 0;
    for (size_t i = 1; i < x.size(); ++i)
        if (x[i - 1] > 0.0 && x[i] <= 0.0) {
            const double tc = t[i - 1] + (t[i] - t[i - 1]) * x[i - 1] / (x[i - 1] - x[i]);
            if (first < 0.0)
                first = tc;
            last = tc;
            ++crossings;
        }
    return crossings > 1 ? (last - first) / (crossings - 1) : 0.0;
}

NonlinearElement element(std::string kind, std::map<std::string, double> p, int i = 0, int j = -1)
{
    NonlinearElement e;
    e.kind = std::move(kind);
    e.name = e.kind + "@" + std::to_string(i);
    e.i = i;
    e.j = j;
    e.parameters = std::move(p);
    return e;
}

const std::vector<NonlinearElement>& oneOfEach()
{
    static const std::vector<NonlinearElement> e = {
        element("polynomial-stiffness", {{"linear", -0.6}, {"quadratic", 0.4}, {"cubic", 2.0}, {"quintic", 0.3}}),
        element("pendulum", {{"mass", 0.5}, {"length", 0.8}}),
        element("piecewise-stiffness", {{"stiffness", 30.0}, {"gap", 0.2}}),
        element("saturating-spring", {{"stiffness", 12.0}, {"limit", 3.0}}),
        element("quadratic-drag", {{"coefficient", 0.7}}),
        element("amplitude-dependent-damping", {{"coefficient", 1.3}}),
        element("coulomb-friction", {{"force", 0.2}, {"referenceVelocity", 0.01}}),
    };
    return e;
}

}  // namespace

TEST(NonlinearNetwork, EveryComponentStatesItsDefinitionUnitsRangeAndLimits)
{
    ASSERT_EQ(nonlinearComponents().size(), oneOfEach().size());
    for (const NonlinearComponent& c : nonlinearComponents()) {
        EXPECT_FALSE(c.definition.empty()) << c.kind;
        EXPECT_FALSE(c.energy.empty()) << c.kind;
        EXPECT_FALSE(c.range.empty()) << c.kind;
        EXPECT_FALSE(c.limitations.empty()) << c.kind;
        ASSERT_FALSE(c.parameters.empty()) << c.kind;
        EXPECT_EQ(c.energy.front(), c.conservative ? 'U' : 'P') << c.kind;
        for (const ComponentParameter& p : c.parameters) {
            EXPECT_TRUE(parseUnit(p.unit)) << c.kind << "." << p.name << ": " << p.unit;
            EXPECT_FALSE(p.meaning.empty());
            EXPECT_LE(p.lower, p.upper);
        }
    }
    // Dimensions: a cubic coefficient times m^3 is a force; drag times (m/s)^2 is a force.
    const Dimension force = parseUnit("N").value().dimension;
    EXPECT_TRUE(parseUnit("N/m^3").value().dimension * parseUnit("m^3").value().dimension == force);
    EXPECT_TRUE(parseUnit("N s^2/m^2").value().dimension * parseUnit("m^2/s^2").value().dimension == force);
    EXPECT_TRUE(parseUnit("N s/m^3").value().dimension * parseUnit("m^3/s").value().dimension == force);
    EXPECT_EQ(findNonlinearComponent("no-such-kind"), nullptr);
}

TEST(NonlinearNetwork, EachComponentsForceIsTheDerivativeOfItsEnergyOrDissipates)
{
    for (const NonlinearElement& e : oneOfEach()) {
        ASSERT_TRUE(e.validate()) << e.validate().message();
        for (double x : {-0.9, -0.31, 0.05, 0.27, 0.6, 1.4}) {
            const double h = 1e-5;
            if (e.conservative()) {
                // f = dU/dx and the tangent is df/dx, by central differences.
                EXPECT_NEAR(e.force(x, 0.0), (e.stored(x + h) - e.stored(x - h)) / (2 * h), 1e-6 * (1.0 + std::abs(e.force(x, 0.0)))) << e.kind << " " << x;
                EXPECT_NEAR(e.tangent(x), (e.force(x + h, 0.0) - e.force(x - h, 0.0)) / (2 * h), 1e-6 * (1.0 + std::abs(e.tangent(x)))) << e.kind << " " << x;
                EXPECT_DOUBLE_EQ(e.force(x, 3.0), e.force(x, 0.0));  // no dependence on the velocity
                EXPECT_DOUBLE_EQ(e.dissipation(x, 3.0), 0.0);
            } else {
                for (double v : {-2.0, -0.004, 0.0, 0.3}) {
                    EXPECT_GE(e.dissipation(x, v), 0.0) << e.kind;  // never a source
                    EXPECT_DOUBLE_EQ(e.dissipation(x, v), e.force(x, v) * v);
                }
                EXPECT_DOUBLE_EQ(e.stored(x), 0.0);
            }
        }
    }
    // The laws at hand-computed points.
    EXPECT_NEAR(oneOfEach()[0].force(0.5, 0.0), -0.6 * 0.5 + 0.4 * 0.25 + 2.0 * 0.125 + 0.3 * 0.03125, 1e-15);
    EXPECT_NEAR(oneOfEach()[1].force(kPi / 2, 0.0), 0.5 * 9.80665 * 0.8, 1e-12);  // the default gravity
    EXPECT_DOUBLE_EQ(oneOfEach()[2].force(0.15, 0.0), 0.0);                       // inside the gap
    EXPECT_NEAR(oneOfEach()[2].force(-0.5, 0.0), -30.0 * 0.3, 1e-12);
    EXPECT_NEAR(oneOfEach()[3].force(100.0, 0.0), 3.0, 1e-12);                    // saturated
    EXPECT_NEAR(oneOfEach()[4].force(0.0, -2.0), -0.7 * 4.0, 1e-15);
    EXPECT_NEAR(oneOfEach()[6].force(0.0, 5.0), 0.2, 1e-12);
}

TEST(NonlinearNetwork, InvalidElementsAreRefused)
{
    EXPECT_NE(element("cubic-spline", {}).validate().message().find("unknown kind"), std::string::npos);
    EXPECT_NE(element("pendulum", {{"mass", 1.0}}).validate().message().find("length"), std::string::npos);
    EXPECT_NE(element("quadratic-drag", {{"coefficient", -1.0}}).validate().message().find("range"), std::string::npos);  // a source of energy
    EXPECT_NE(element("saturating-spring", {{"stiffness", 1.0}, {"limit", 1.0}, {"expression", 2.0}}).validate().message().find("no parameter"), std::string::npos);
    EXPECT_FALSE(element("polynomial-stiffness", {{"cubic", 0.0}}).validate());
    EXPECT_FALSE(element("coulomb-friction", {{"force", 1.0}, {"referenceVelocity", 0.0}}).validate());

    NonlinearNetwork net = duffingNetwork({1.0, 0.1, 1.0, 0.5});
    ASSERT_TRUE(net.validate());
    NonlinearNetwork wrongCoordinate = net;
    wrongCoordinate.elements[0].j = 4;
    EXPECT_FALSE(wrongCoordinate.validate());
    NonlinearNetwork twice = net;
    twice.elements.push_back(twice.elements[0]);
    EXPECT_NE(twice.validate().message().find("twice"), std::string::npos);
    NonlinearOptions o;
    EXPECT_FALSE(integrate(net, o));  // no duration
    o.duration = 1.0;
    o.x0 = {1.0, 2.0};
    EXPECT_FALSE(integrate(net, o));  // two displacements for one coordinate
}

TEST(NonlinearNetwork, WithoutNonlinearElementsItIsTheLinearNetwork)
{
    NonlinearNetwork net;
    net.linear.names = {"a", "b"};
    net.linear.masses = {1.0, 1.5};
    net.linear.springs = {{"ka", 0, -1, 40.0}, {"kb", 1, -1, 55.0}, {"kc", 0, 1, 6.0}};
    net.linear.dampers = {{"viscous", 0, -1, 0.05}, {"coupling", 0, 1, 0.02}};
    const auto force = [](double t) { return std::vector<double>{0.3 * std::cos(6.0 * t), 0.0}; };
    TransientOptions lo;
    lo.duration = 6.0;
    lo.dt = 1e-3;
    lo.x0 = {0.01, 0.0};
    lo.force = force;
    lo.samples = 300;
    auto linear = integrate(net.linear, lo);
    ASSERT_TRUE(linear) << linear.message();
    NonlinearOptions no;
    no.duration = lo.duration;
    no.solver.step = lo.dt;
    no.x0 = lo.x0;
    no.force = force;
    no.samples = 300;
    auto nonlinear = integrate(net, no);
    ASSERT_TRUE(nonlinear) << nonlinear.message();
    ASSERT_EQ(nonlinear.value().time.size(), linear.value().time.size());
    for (size_t s = 0; s < linear.value().time.size(); s += 25) {
        EXPECT_NEAR(nonlinear.value().displacement[0][s], linear.value().displacement[0][s], 1e-10);
        EXPECT_NEAR(nonlinear.value().displacement[1][s], linear.value().displacement[1][s], 1e-10);
        EXPECT_NEAR(nonlinear.value().energy[1][s], linear.value().energy[1][s], 1e-10);
        EXPECT_NEAR(nonlinear.value().couplingEnergy[s], linear.value().couplingEnergy[s], 1e-10);
        EXPECT_NEAR(nonlinear.value().supplied[s], linear.value().supplied[s], 1e-10);
        EXPECT_NEAR(nonlinear.value().dissipated[s], linear.value().dissipated[s], 1e-10);
    }
    EXPECT_NEAR(nonlinear.value().dissipatedByMechanism.at("coupling"), linear.value().dissipatedByMechanism.at("coupling"), 1e-10);
}

TEST(NonlinearNetwork, TheEnergyLedgerClosesByElement)
{
    // Two resonators joined by a cubic coupling, one with a stop, drag and friction, driven.
    NonlinearNetwork net;
    net.linear.names = {"a", "b"};
    net.linear.masses = {1.0, 0.8};
    net.linear.springs = {{"ka", 0, -1, 30.0}, {"kb", 1, -1, 26.0}, {"kc", 0, 1, 3.0}};
    net.linear.dampers = {{"viscous", 0, -1, 0.04}};
    net.elements = {element("polynomial-stiffness", {{"cubic", 400.0}}, 0, 1), element("piecewise-stiffness", {{"stiffness", 200.0}, {"gap", 0.05}}, 1),
                    element("quadratic-drag", {{"coefficient", 0.6}}, 1), element("coulomb-friction", {{"force", 0.02}, {"referenceVelocity", 0.02}}, 0),
                    element("saturating-spring", {{"stiffness", 20.0}, {"limit", 1.5}}, 0)};
    NonlinearOptions o;
    o.duration = 20.0;
    o.force = [](double t) { return std::vector<double>{1.5 * std::cos(5.5 * t), 0.0}; };
    o.samples = 500;
    o.solver.step = 2e-4;  // the stop and the cubic coupling stiffen the network beyond its linearization at rest
    auto run = integrate(net, o);
    ASSERT_TRUE(run) << run.message();
    const NonlinearRecord& r = run.value();
    EXPECT_LT(r.residual, 1e-6);         // supplied = delta stored + dissipated
    EXPECT_LT(r.elementResidual, 1e-6);  // each conservative element's work is the change of its energy
    EXPECT_GT(r.supplied.back(), 0.1);
    // Every dissipative mechanism took energy, and their sum is the total.
    double sum = 0.0;
    for (const auto& [name, energy] : r.dissipatedByMechanism) {
        EXPECT_GT(energy, 0.0) << name;
        sum += energy;
    }
    EXPECT_EQ(r.dissipatedByMechanism.size(), 3u);  // viscous, drag, friction
    EXPECT_NEAR(sum, r.dissipated.back(), 1e-9 * (1.0 + sum));
    // The stop was reached (the element stored energy) and the coupling holds its own energy.
    const auto& stop = r.elements[1];
    EXPECT_GT(*std::max_element(stop.stored.begin(), stop.stored.end()), 0.0);
    double own = 0.0, total = r.kinetic[200] + r.potential[200];
    for (int i = 0; i < 2; ++i)
        own += r.energy[static_cast<size_t>(i)][200];
    EXPECT_NEAR(own + r.couplingEnergy[200], total, 1e-12);
    EXPECT_NEAR(r.couplingEnergy[200], 0.5 * 3.0 * std::pow(r.displacement[0][200] - r.displacement[1][200], 2) + r.elements[0].stored[200], 1e-12);
    // Diagnostics: the method, its step and its counts.
    EXPECT_EQ(r.diagnostics.method, "Runge-Kutta 4, fixed step");
    EXPECT_GT(r.step, 0.0);
    EXPECT_GT(r.diagnostics.steps, 500);
    // The adaptive pair gives the same motion, with its own diagnostics.
    o.solver.method = dynamics::Method::DormandPrince45;
    o.solver.relativeTolerance = 1e-10;
    o.solver.absoluteTolerance = 1e-12;
    auto adaptive = integrate(net, o);
    ASSERT_TRUE(adaptive) << adaptive.message();
    EXPECT_NEAR(adaptive.value().displacement[1].back(), r.displacement[1].back(), 1e-5);
    EXPECT_LT(adaptive.value().residual, 1e-7);
    EXPECT_GT(adaptive.value().diagnostics.rejected + adaptive.value().diagnostics.steps, 0);
    EXPECT_DOUBLE_EQ(adaptive.value().step, 0.0);
}

TEST(NonlinearNetwork, DuffingFreePeriodMatchesTheEllipticIntegralHardeningAndSoftening)
{
    // m x'' + k x + alpha x^3 = 0 from x(0) = A, x'(0) = 0: x = A cn(W t | m) with
    // W^2 = (k + alpha A^2) / m_mass and parameter m = alpha A^2 / (2 (k + alpha A^2)), so
    // T = 4 K(m) / W. Hardening shortens the period with amplitude, softening lengthens it.
    struct Case { double alpha, amplitude; };
    for (const Case c : {Case{0.0, 1.0}, Case{0.5, 0.5}, Case{0.5, 2.0}, Case{4.0, 1.5}, Case{-0.1, 1.0}, Case{-0.1, 2.5}}) {
        DuffingOscillator d{2.0, 0.0, 3.0, c.alpha};
        const double a2 = c.alpha * c.amplitude * c.amplitude;
        const double exact = 4.0 * ellipticK(a2 / (2.0 * (d.stiffness + a2))) / std::sqrt((d.stiffness + a2) / d.mass);
        const double linear = 2.0 * kPi / std::sqrt(d.stiffness / d.mass);
        NonlinearOptions o;
        o.duration = 30.0 * exact;
        o.x0 = {c.amplitude};
        o.samples = 30 * 400;
        o.escapeDisplacement = duffingEscapeDisplacement(d);
        auto run = integrate(duffingNetwork(d), o);
        ASSERT_TRUE(run) << run.message();
        const double measured = measuredPeriod(run.value().time, run.value().displacement[0]);
        EXPECT_NEAR(measured / exact, 1.0, 2e-6) << c.alpha << " " << c.amplitude;
        if (c.alpha > 0.0) {
            EXPECT_LT(measured, linear);
        }
        if (c.alpha < 0.0) {
            EXPECT_GT(measured, linear);
        }
        // Conservative: the energy stays, and it is k A^2 / 2 + alpha A^4 / 4.
        EXPECT_LT(run.value().residual, 1e-6);
        const double energy = 0.5 * d.stiffness * c.amplitude * c.amplitude + 0.25 * a2 * c.amplitude * c.amplitude;
        EXPECT_NEAR(run.value().kinetic.back() + run.value().potential.back(), energy, 1e-6 * energy);
        // The first-harmonic backbone (RES-RSN-010) is the approximation of this exact period.
        EXPECT_NEAR(2.0 * kPi / duffingBackbone(d, c.amplitude) / exact, 1.0, 0.03);
    }
}

TEST(NonlinearNetwork, ThePendulumPeriodMatchesTheEllipticIntegral)
{
    // T = 4 sqrt(L / g) K(sin^2(theta0 / 2)); the small-angle period 2 pi sqrt(L / g) is its limit.
    Pendulum p;
    p.mass = 0.3;
    p.length = 0.75;
    for (double theta0 : {0.05, 1.0, 2.0, 3.0}) {
        const double exact = 4.0 * std::sqrt(p.length / p.gravity) * ellipticK(std::pow(std::sin(theta0 / 2.0), 2));
        const double smallAngle = 2.0 * kPi * std::sqrt(p.length / p.gravity);
        NonlinearOptions o;
        o.duration = 20.0 * exact;
        o.x0 = {theta0};
        o.samples = 20 * 400;
        auto run = integrate(pendulumNetwork(p), o);
        ASSERT_TRUE(run) << run.message();
        EXPECT_NEAR(measuredPeriod(run.value().time, run.value().displacement[0]) / exact, 1.0, 5e-6) << theta0;
        if (theta0 < 0.1) {
            EXPECT_NEAR(exact / smallAngle, 1.0, 2e-4);
        }
        if (theta0 > 2.9) {
            EXPECT_GT(exact / smallAngle, 2.0);  // near the top the linearization is off by more than a factor of two
        }
        // The energy is m g L (1 - cos theta0) throughout.
        EXPECT_NEAR(run.value().kinetic.back() + run.value().potential.back(), p.mass * p.gravity * p.length * (1.0 - std::cos(theta0)), 1e-7);
    }
    // A damped pendulum loses exactly what the pivot dissipates.
    p.damping = 0.02;
    NonlinearOptions o;
    o.duration = 15.0;
    o.x0 = {2.5};
    auto damped = integrate(pendulumNetwork(p), o);
    ASSERT_TRUE(damped);
    EXPECT_LT(damped.value().residual, 1e-7);
    EXPECT_NEAR(damped.value().dissipatedByMechanism.at("pivot"),
                p.mass * p.gravity * p.length * (1.0 - std::cos(2.5)) - damped.value().kinetic.back() - damped.value().potential.back(), 1e-6);
}

TEST(NonlinearNetwork, TheLinearLimitIsTheClosedFormResponse)
{
    // alpha = 0: A = F / sqrt((k - m w^2)^2 + (c w)^2), phi = atan2(c w, k - m w^2), and the
    // supplied power equals the dissipated power c w^2 A^2 / 2.
    DuffingOscillator d{1.5, 0.12, 24.0, 0.0};
    for (double w : {2.0, 3.9, 4.0, 6.0}) {
        const double force = 0.7;
        const double exactA = force / std::hypot(d.stiffness - d.mass * w * w, d.damping * w);
        const double exactPhi = std::atan2(d.damping * w, d.stiffness - d.mass * w * w);
        SteadyOptions o;
        o.tolerance = 1e-9;
        auto s = steadyState(duffingNetwork(d), {0, force, w}, o);
        ASSERT_TRUE(s) << s.message();
        ASSERT_TRUE(s.value().converged);
        EXPECT_NEAR(s.value().amplitude[0] / exactA, 1.0, 1e-6) << w;
        EXPECT_NEAR(s.value().phase[0], exactPhi, 1e-6) << w;
        EXPECT_NEAR(s.value().peak[0] / exactA, 1.0, 1e-3);
        EXPECT_LT(s.value().distortion, 1e-10);  // a pure sinusoid
        EXPECT_NEAR(s.value().dissipatedPower, 0.5 * d.damping * w * w * exactA * exactA, 1e-6 * exactA * exactA * w * w);
        EXPECT_NEAR(s.value().suppliedPower / s.value().dissipatedPower, 1.0, 1e-6);
    }
    // An undamped oscillator never settles: reported, with the warning.
    DuffingOscillator undamped{1.0, 0.0, 1.0, 0.0};
    SteadyOptions brief;
    brief.maximumPeriods = 200;
    auto never = steadyState(duffingNetwork(undamped), {0, 0.1, 1.3}, brief);
    ASSERT_TRUE(never);
    EXPECT_FALSE(never.value().converged);
    EXPECT_EQ(never.value().periods, 200);
    ASSERT_FALSE(never.value().diagnostics.warnings.empty());
}

TEST(NonlinearNetwork, ForcedSteadyStateLiesOnTheHarmonicBalanceBranches)
{
    // The hardening oscillator of RES-RSN-010 above its linear resonance: two stable steady
    // states. Which one time integration reaches depends on the initial state; each agrees
    // with its harmonic-balance amplitude (itself accurate to the neglected third harmonic).
    DuffingOscillator d{1.0, 0.02, 1.0, 0.5};
    const double force = 0.03, w = 1.15;
    const auto branches = duffingResponse(d, force, w);
    ASSERT_EQ(branches.size(), 3u);
    SteadyOptions low;
    auto fromRest = steadyState(duffingNetwork(d), {0, force, w}, low);
    ASSERT_TRUE(fromRest) << fromRest.message();
    ASSERT_TRUE(fromRest.value().converged);
    EXPECT_NEAR(fromRest.value().amplitude[0] / branches[0].amplitude, 1.0, 0.01);
    SteadyOptions high;
    high.x0 = {branches[2].amplitude};
    auto fromHigh = steadyState(duffingNetwork(d), {0, force, w}, high);
    ASSERT_TRUE(fromHigh) << fromHigh.message();
    ASSERT_TRUE(fromHigh.value().converged);
    EXPECT_NEAR(fromHigh.value().amplitude[0] / branches[2].amplitude, 1.0, 0.01);
    EXPECT_GT(fromHigh.value().amplitude[0], 5.0 * fromRest.value().amplitude[0]);
    EXPECT_GT(fromHigh.value().distortion, 1e-6);   // the third harmonic is there
    EXPECT_LT(fromHigh.value().distortion, 5e-3);   // and small, which is why harmonic balance holds
    // On both branches the drive supplies what the damper dissipates.
    EXPECT_NEAR(fromHigh.value().suppliedPower / fromHigh.value().dissipatedPower, 1.0, 1e-3);
    // Continuing from a steady state stays on it.
    SteadyOptions again;
    again.x0 = fromHigh.value().x;
    again.v0 = fromHigh.value().v;
    auto continued = steadyState(duffingNetwork(d), {0, force, w}, again);
    ASSERT_TRUE(continued);
    EXPECT_EQ(continued.value().periods, again.window);
    EXPECT_NEAR(continued.value().amplitude[0], fromHigh.value().amplitude[0], 1e-4 * fromHigh.value().amplitude[0]);

    // Softening: the resonance moves down. Below the linear resonance the response exceeds
    // the linear prediction, above it it stays below; both agree with harmonic balance.
    DuffingOscillator soft{1.0, 0.05, 1.0, -0.4};
    DuffingOscillator lin = soft;
    lin.cubic = 0.0;
    for (double ws : {0.93, 1.07}) {
        SteadyOptions o;
        o.escapeDisplacement = duffingEscapeDisplacement(soft);
        auto s = steadyState(duffingNetwork(soft), {0, 0.02, ws}, o);
        ASSERT_TRUE(s) << s.message();
        ASSERT_TRUE(s.value().converged);
        const auto hb = duffingResponse(soft, 0.02, ws);
        ASSERT_EQ(hb.size(), 1u);
        EXPECT_NEAR(s.value().amplitude[0] / hb[0].amplitude, 1.0, 0.01) << ws;
        const double linearAmplitude = duffingResponse(lin, 0.02, ws)[0].amplitude;
        if (ws < 1.0) {
            EXPECT_GT(s.value().amplitude[0], 1.02 * linearAmplitude);
        } else {
            EXPECT_LT(s.value().amplitude[0], 0.99 * linearAmplitude);
        }
    }
}

TEST(NonlinearNetwork, ASofteningOscillatorLeavingItsWellIsReported)
{
    DuffingOscillator soft{1.0, 0.0, 1.0, -1.0};
    EXPECT_DOUBLE_EQ(duffingEscapeDisplacement(soft), 1.0);
    EXPECT_DOUBLE_EQ(duffingEscapeDisplacement({1.0, 0.0, 1.0, 2.0}), 0.0);
    NonlinearOptions o;
    o.duration = 50.0;
    o.x0 = {0.0};
    o.v0 = {0.8};  // kinetic energy 0.32 above the barrier k^2 / (4 |alpha|) = 0.25
    o.escapeDisplacement = 1.5 * duffingEscapeDisplacement(soft);
    auto escaped = integrate(duffingNetwork(soft), o);
    ASSERT_FALSE(escaped);
    EXPECT_NE(escaped.message().find("left its potential well"), std::string::npos);
    o.v0 = {0.6};  // 0.18: inside the well
    EXPECT_TRUE(integrate(duffingNetwork(soft), o));
    // A drive strong enough to push the steady state over the barrier is reported the same way.
    SteadyOptions so;
    so.escapeDisplacement = o.escapeDisplacement;
    auto driven = steadyState(duffingNetwork({1.0, 0.02, 1.0, -1.0}), {0, 0.5, 0.8}, so);
    ASSERT_FALSE(driven);
    EXPECT_NE(driven.message().find("left its potential well"), std::string::npos);
}

TEST(NonlinearNetwork, TheNetworkIsAStateModelWithItsInputsAndOutputs)
{
    DuffingOscillator d{2.0, 0.3, 5.0, 7.0};
    auto model = stateModel(duffingNetwork(d));
    ASSERT_TRUE(model) << model.message();
    const dynamics::StateModel& m = model.value();
    ASSERT_TRUE(m.validate());
    ASSERT_EQ(m.order(), 2);
    EXPECT_EQ(m.states[0].name, "x.displacement");
    EXPECT_EQ(m.states[1].unit, "m/s");
    ASSERT_EQ(m.inputs.size(), 1u);
    EXPECT_EQ(m.inputs[0].role, dynamics::Role::Excitation);
    EXPECT_GE(m.find(m.parameters, "cubic stiffness.cubic"), 0);
    EXPECT_DOUBLE_EQ(m.parameters[static_cast<size_t>(m.find(m.parameters, "cubic stiffness.cubic"))].value, 7.0);
    dynamics::Vector dx, y;
    const double x = 0.4, v = -0.2, f = 1.1, acceleration = (f - d.damping * v - d.stiffness * x - d.cubic * x * x * x) / d.mass;
    m.derivative(0.0, {x, v}, {f}, dx);
    EXPECT_DOUBLE_EQ(dx[0], v);
    EXPECT_NEAR(dx[1], acceleration, 1e-14);
    m.output(0.0, {x, v}, {f}, y);
    ASSERT_EQ(y.size(), m.outputs.size());
    EXPECT_NEAR(y[2], acceleration, 1e-14);
    EXPECT_NEAR(y[3], 0.5 * d.mass * v * v + 0.5 * d.stiffness * x * x + 0.25 * d.cubic * x * x * x * x, 1e-14);
    EXPECT_EQ(m.outputs[3].role, dynamics::Role::Derived);
    // The pendulum's model is rotational.
    auto pendulum = stateModel(pendulumNetwork({}));
    ASSERT_TRUE(pendulum) << pendulum.message();
    EXPECT_EQ(pendulum.value().states[0].unit, "rad");
    EXPECT_EQ(pendulum.value().inputs[0].unit, "N m");
}
