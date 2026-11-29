// The dynamics module (REQ-CHAT-20261128-123, RES-ADS-002, RES-ADS-003): state models with
// units and roles, the two integrators against closed forms, their diagnostics, the
// step-convergence study, and stiff or singular systems reported instead of integrated.
#include "dynamics/Integrators.h"
#include "dynamics/SystemModel.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::dynamics;

namespace {

constexpr double kPi = 3.14159265358979323846;

// x'' + x = 0 as a first-order system.
void harmonic(double, const Vector& x, Vector& dx)
{
    dx.resize(2);
    dx[0] = x[1];
    dx[1] = -x[0];
}

StateModel massOnSpring()
{
    StateModel m;
    m.id = "test.mass-spring";
    m.states = {{"position", "m", "", Role::State, 0.0}, {"velocity", "m/s", "", Role::State, 0.0}};
    m.inputs = {{"force", "N", "", Role::Excitation, 0.0}, {"actuator", "N", "", Role::Control, 0.0}};
    m.parameters = {{"mass", "kg", "", Role::Parameter, 2.0}, {"stiffness", "N/m", "", Role::Parameter, 8.0}};
    m.outputs = {{"acceleration", "m/s^2", "", Role::Measured, 0.0}, {"energy", "J", "", Role::Derived, 0.0}};
    m.derivative = [](double, const Vector& x, const Vector& u, Vector& dx) {
        dx.resize(2);
        dx[0] = x[1];
        dx[1] = (u[0] + u[1] - 8.0 * x[0]) / 2.0;
    };
    m.output = [](double, const Vector& x, const Vector& u, Vector& y) {
        y.resize(2);
        y[0] = (u[0] + u[1] - 8.0 * x[0]) / 2.0;
        y[1] = 0.5 * 2.0 * x[1] * x[1] + 0.5 * 8.0 * x[0] * x[0];
    };
    return m;
}

}  // namespace

TEST(Dynamics, AStateModelDeclaresItsVariablesWithUnitsAndRoles)
{
    StateModel m = massOnSpring();
    ASSERT_TRUE(m.validate()) << m.validate().message();
    EXPECT_EQ(m.order(), 2);
    EXPECT_EQ(m.find(m.inputs, "actuator"), 1);
    EXPECT_EQ(m.find(m.outputs, "nothing"), -1);
    Vector dx, y;
    m.derivative(0.0, {0.5, 0.0}, {1.0, 1.0}, dx);
    EXPECT_DOUBLE_EQ(dx[1], (2.0 - 4.0) / 2.0);
    m.output(0.0, {0.5, 1.0}, {0.0, 0.0}, y);
    EXPECT_DOUBLE_EQ(y[1], 1.0 + 1.0);

    StateModel badUnit = massOnSpring();
    badUnit.states[0].unit = "furlong";
    EXPECT_NE(badUnit.validate().message().find("furlong"), std::string::npos);
    StateModel twice = massOnSpring();
    twice.outputs[0].name = "position";
    EXPECT_NE(twice.validate().message().find("twice"), std::string::npos);
    StateModel wrongRole = massOnSpring();
    wrongRole.inputs[0].role = Role::Measured;  // an input is an excitation or a control, never a measurement
    EXPECT_FALSE(wrongRole.validate());
    StateModel noDerivative = massOnSpring();
    noDerivative.derivative = nullptr;
    EXPECT_FALSE(noDerivative.validate());
    StateModel noOutput = massOnSpring();
    noOutput.output = nullptr;
    EXPECT_FALSE(noOutput.validate());
}

TEST(Dynamics, RungeKuttaConvergesWithItsFourthOrder)
{
    // One period of the harmonic oscillator from (1, 0): the exact end state is (1, 0).
    double previous = 0.0;
    for (int steps : {25, 50, 100, 200}) {
        IntegrationOptions o;
        o.step = 2.0 * kPi / steps;
        auto run = integrate(harmonic, {1.0, 0.0}, {0.0, 2.0 * kPi}, o);
        ASSERT_TRUE(run) << run.message();
        const double error = std::hypot(run.value().state.back()[0] - 1.0, run.value().state.back()[1]);
        if (previous > 0.0) {
            EXPECT_NEAR(previous / error, 16.0, 1.5) << steps;  // halving the step divides the error by 2^4
        }
        previous = error;
        EXPECT_EQ(run.value().diagnostics.steps, steps);
        EXPECT_EQ(run.value().diagnostics.evaluations, 4 * steps);
        EXPECT_NEAR(run.value().diagnostics.smallestStep, o.step, 1e-12);
        EXPECT_EQ(run.value().diagnostics.rejected, 0);
    }
    EXPECT_LT(previous, 1e-7);  // (2 pi / 200)^4 / 120 per radian, over one period
    IntegrationOptions none;
    EXPECT_FALSE(integrate(harmonic, {1.0, 0.0}, {0.0, 1.0}, none));  // no step given
}

TEST(Dynamics, TheAdaptivePairMeetsItsToleranceAndReportsItsSteps)
{
    // A fast transient on a slow drive: x' = -50 (x - cos t), exact
    // x = (2500 cos t + 50 sin t) / 2501 + (x0 - 2500/2501) e^{-50 t}.
    const auto f = [](double t, const Vector& x, Vector& dx) {
        dx.resize(1);
        dx[0] = -50.0 * (x[0] - std::cos(t));
    };
    const auto exact = [](double t) { return (2500.0 * std::cos(t) + 50.0 * std::sin(t)) / 2501.0 + (0.0 - 2500.0 / 2501.0) * std::exp(-50.0 * t); };
    double looseError = 0.0;
    for (double tolerance : {1e-5, 1e-9}) {
        IntegrationOptions o;
        o.method = Method::DormandPrince45;
        o.relativeTolerance = tolerance;
        o.absoluteTolerance = tolerance;
        std::vector<double> times;
        for (int i = 0; i <= 40; ++i)
            times.push_back(0.1 * i);
        auto run = integrate(f, {0.0}, times, o);
        ASSERT_TRUE(run) << run.message();
        double error = 0.0;
        for (size_t i = 0; i < times.size(); ++i)
            error = std::max(error, std::abs(run.value().state[i][0] - exact(times[i])));
        EXPECT_LT(error, 30.0 * tolerance) << tolerance;  // the global error follows the local tolerance
        const Diagnostics& d = run.value().diagnostics;
        EXPECT_GT(d.steps, 40);
        EXPECT_LT(d.smallestStep, 0.5 * d.largestStep);  // short steps in the transient, long ones after it
        EXPECT_EQ(d.evaluations, 6 * (d.steps + d.rejected) + d.restarts);
        EXPECT_EQ(d.restarts, 40);
        EXPECT_DOUBLE_EQ(d.relativeTolerance, tolerance);
        EXPECT_FALSE(d.failed);
        if (looseError > 0.0) {
            EXPECT_LT(error, 1e-2 * looseError);
        }
        looseError = error;
    }
}

TEST(Dynamics, AStepConvergenceStudyReportsOrderAndError)
{
    const auto run = [](double step) -> Result<std::vector<double>> {
        IntegrationOptions o;
        o.step = step;
        auto r = integrate(harmonic, {1.0, 0.0}, {0.0, 10.0}, o);
        if (!r)
            return Result<std::vector<double>>::failure(r.message());
        return std::vector<double>{r.value().state.back()[0], r.value().state.back()[1]};
    };
    auto study = stepConvergence(run, {"position", "velocity"}, 0.2, 3, 1e-4);
    ASSERT_TRUE(study) << study.message();
    ASSERT_EQ(study.value().steps.size(), 3u);
    EXPECT_DOUBLE_EQ(study.value().steps[2], 0.05);
    for (const auto& q : study.value().quantities) {
        EXPECT_NEAR(q.observedOrder, 4.0, 0.3) << q.name;
        EXPECT_TRUE(q.converged) << q.name;
        EXPECT_LT(q.estimatedError, 1e-5);
    }
    EXPECT_NEAR(study.value().quantities[0].values.back(), std::cos(10.0), 1e-6);
    EXPECT_TRUE(study.value().converged);
    // A tolerance the coarse steps cannot meet is reported as not converged, not hidden.
    auto strict = stepConvergence(run, {"position", "velocity"}, 0.5, 2, 1e-9);
    ASSERT_TRUE(strict);
    EXPECT_FALSE(strict.value().converged);
    EXPECT_FALSE(stepConvergence(run, {"position"}, 0.2, 3, 1e-4));  // two quantities returned, one named
}

TEST(Dynamics, AStiffSystemIsReportedNotIntegratedSilently)
{
    // x' = -lambda (x - cos t): after the transient the accuracy would allow long steps, but
    // the explicit pair is bound to h lambda of about 3.3.
    const double lambda = 2e4;
    const auto f = [&](double t, const Vector& x, Vector& dx) {
        dx.resize(1);
        dx[0] = -lambda * (x[0] - std::cos(t));
    };
    IntegrationOptions o;
    o.method = Method::DormandPrince45;
    o.relativeTolerance = 1e-4;
    o.absoluteTolerance = 1e-4;
    auto run = integrate(f, {1.0}, {0.0, 1.0}, o);
    ASSERT_TRUE(run) << run.message();
    EXPECT_NEAR(run.value().state.back()[0], std::cos(1.0), 1e-3);
    ASSERT_FALSE(run.value().diagnostics.warnings.empty());
    EXPECT_NE(run.value().diagnostics.warnings.front().find("stiff"), std::string::npos);
    EXPECT_GT(run.value().diagnostics.steps, 4000);  // about lambda / 3.3 steps for one second
    // A smooth non-stiff problem carries no such warning.
    auto smooth = integrate(harmonic, {1.0, 0.0}, {0.0, 20.0}, o);
    ASSERT_TRUE(smooth);
    EXPECT_TRUE(smooth.value().diagnostics.warnings.empty());

    // x' = x^2 from 1 is singular at t = 1: the step collapses and the run fails there.
    const auto blowUp = [](double, const Vector& x, Vector& dx) {
        dx.resize(1);
        dx[0] = x[0] * x[0];
    };
    auto singular = integrate(blowUp, {1.0}, {0.0, 2.0}, o);
    ASSERT_FALSE(singular);
    EXPECT_NE(singular.message().find("minimum"), std::string::npos);
    // The fixed-step method reports the divergence as well.
    IntegrationOptions fixed;
    fixed.step = 1e-3;
    auto diverged = integrate(blowUp, {1.0}, {0.0, 3.0}, fixed);
    ASSERT_FALSE(diverged);
    EXPECT_NE(diverged.message().find("non-finite"), std::string::npos);
}
