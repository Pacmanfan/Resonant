// The closed-loop simulation (REQ-CHAT-20261128-127): a mass-spring-damper under PID and
// state-feedback control, against the exactly sampled linear loop, closed-form steady states,
// the linear margins (delay and gain) and the placed poles; saturation and windup, loss of
// measurement, an envelope fault, an estimator in the loop and reproducibility.
#include "control/ClosedLoop.h"
#include "control/Estimators.h"
#include "oscillators/NonlinearNetwork.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::control;

namespace {

constexpr double kMass = 1.0, kDamping = 4.0, kStiffness = 100.0;  // wn = 10 rad/s, zeta = 0.2
constexpr double kTs = 1e-3;
constexpr double kPi = 3.14159265358979323846;

dynamics::StateModel plant()
{
    return oscillators::stateModel(oscillators::duffingNetwork({kMass, kDamping, kStiffness, 0.0})).take();
}

SensorModel positionSensor()
{
    SensorModel s;
    s.name = "position";
    s.quantity = "displacement";
    s.unit = "m";
    s.output = 0;
    s.sampleRateHz = 1.0 / kTs;
    return s;
}

ActuatorModel forceActuator()
{
    ActuatorModel a;
    a.name = "force";
    a.unit = "N";
    a.idealized = true;
    return a;
}

PidOptions pid(double kp, double ki, double kd)
{
    PidOptions o;
    o.gains = {kp, ki, kd};
    o.sampleTime = kTs;
    o.derivativeFilterTime = kd != 0.0 ? 0.005 : 0.0;
    return o;
}

LoopOptions loop(double duration, double step = 0.01)
{
    LoopOptions o;
    o.duration = duration;
    o.controlSampleTime = kTs;
    o.x0 = {0.0, 0.0};
    o.setpoint = [step](double) { return step; };
    o.samples = 100000;  // every control instant
    return o;
}

// The largest |error| in [from, to).
double peakError(const LoopRecord& r, double from, double to)
{
    double peak = 0.0;
    for (size_t i = 0; i < r.time.size(); ++i)
        if (r.time[i] >= from && r.time[i] < to)
            peak = std::max(peak, std::abs(r.error[i]));
    return peak;
}

}  // namespace

TEST(ClosedLoop, APidLoopEqualsTheExactlySampledLinearLoopAndTracksAStep)
{
    const dynamics::StateModel model = plant();
    const PidOptions controller = pid(300.0, 1500.0, 30.0);
    LoopOptions o = loop(6.0);
    auto run = simulatePidLoop(model, positionSensor(), controller, forceActuator(), o);
    ASSERT_TRUE(run) << run.message();
    const LoopRecord& r = run.value();
    ASSERT_EQ(r.time.size(), 6001u);
    EXPECT_DOUBLE_EQ(r.time.front(), 0.0);
    EXPECT_NEAR(r.time.back(), 6.0, 1e-12);
    EXPECT_TRUE(r.estimated.empty());
    EXPECT_NE(r.actuatorLabel.find("idealized"), std::string::npos);

    // An independent reference: with an ideal sensor and actuator the loop is linear and its
    // input is constant between the control instants, so the plant's zero-order-hold matrices
    // and the PID's difference equations (control/Controllers.h) give the output at the
    // instants exactly. The simulation integrates the plant with Runge-Kutta 4 at Ts / 10
    // (error (w h)^5 per step with w = 20 rad/s, h = 1e-4: 3e-14 of the amplitude).
    LinearSystem continuous;
    continuous.A.resize(2, 2);
    continuous.A << 0.0, 1.0, -kStiffness / kMass, -kDamping / kMass;
    continuous.B.resize(2, 1);
    continuous.B << 0.0, 1.0 / kMass;
    continuous.C.resize(1, 2);
    continuous.C << 1.0, 0.0;
    const LinearSystem sampled = discretize(continuous, kTs).take();
    Eigen::VectorXd x = Eigen::VectorXd::Zero(2);
    double integral = 0.0, derivative = 0.0, previous = 0.0, worst = 0.0, worstCommand = 0.0;
    for (size_t k = 0; k < r.time.size(); ++k) {
        const double y = x(0), e = 0.01 - y, tf = controller.derivativeFilterTime;
        integral += controller.gains.ki * kTs * e;
        derivative = k == 0 ? 0.0 : tf / (tf + kTs) * derivative - controller.gains.kd / (tf + kTs) * (y - previous);
        previous = y;
        const double u = controller.gains.kp * e + integral + derivative;
        worst = std::max(worst, std::abs(r.output[k] - y));
        worstCommand = std::max(worstCommand, std::abs(r.command[k] - u));
        x = sampled.A * x + sampled.B * u;
    }
    // Measured: 2e-16 m on the output of a 1e-2 m step, 2.4e-13 N on the command (which
    // amplifies a difference of the output by kp + kd / (Tf + Ts) = 5300 N/m).
    EXPECT_LT(worst, 1e-14);
    EXPECT_LT(worstCommand, 1e-11);

    // Tracking: integral action leaves no steady error (the slowest mode decays within the run).
    EXPECT_TRUE(r.stepMetricsValid);
    EXPECT_LT(std::abs(r.steadyStateError), 1e-9);
    EXPECT_NEAR(r.output.back(), 0.01, 1e-9);
    EXPECT_NEAR(r.actuator.back(), kStiffness * 0.01, 1e-6);  // the force that holds the spring: k r
    EXPECT_GT(r.riseTime, 0.0);
    EXPECT_GT(r.settlingTime, r.riseTime);
    EXPECT_DOUBLE_EQ(r.saturationTime, 0.0);
    EXPECT_GT(r.controlEffort, 0.0);
    EXPECT_GT(r.actuatorTravel, kStiffness * 0.01);

    // Step convergence: the same run at half the solver step gives the same metrics.
    LoopOptions half = o;
    half.solver.step = kTs / 20;
    auto fine = simulatePidLoop(model, positionSensor(), controller, forceActuator(), half);
    ASSERT_TRUE(fine) << fine.message();
    // The plant's integration is exact to rounding here (see above); what differs is the
    // linear interpolation of the crossing times and the trapezoid of |e| between sub-steps,
    // both of second order in the sub-step. Measured: 2e-8 s on the rise time (0.135 s), 2e-9 s
    // on the settling time (0.622 s), 1e-15 on the overshoot (7.5 %), 2e-8 relative on the IAE.
    EXPECT_NEAR(r.riseTime, 0.1353, 1e-4);
    EXPECT_NEAR(r.settlingTime, 0.6221, 1e-4);
    EXPECT_NEAR(r.overshoot, 0.0749, 1e-4);
    EXPECT_NEAR(fine.value().overshoot, r.overshoot, 1e-12);
    EXPECT_NEAR(fine.value().settlingTime, r.settlingTime, 1e-7);
    EXPECT_NEAR(fine.value().riseTime, r.riseTime, 1e-7);
    EXPECT_NEAR(fine.value().integralAbsoluteError / r.integralAbsoluteError, 1.0, 1e-7);
    EXPECT_EQ(fine.value().diagnostics.steps, 2 * r.diagnostics.steps);

    // A thinned record keeps the ends, and the metrics do not depend on what is stored.
    LoopOptions thin = o;
    thin.samples = 100;
    auto few = simulatePidLoop(model, positionSensor(), controller, forceActuator(), thin);
    ASSERT_TRUE(few);
    EXPECT_LE(few.value().time.size(), 101u);
    EXPECT_GE(few.value().time.size(), 99u);
    EXPECT_NEAR(few.value().time.back(), 6.0, 1e-12);
    EXPECT_DOUBLE_EQ(few.value().settlingTime, r.settlingTime);
    EXPECT_DOUBLE_EQ(few.value().integralSquaredError, r.integralSquaredError);
}

TEST(ClosedLoop, TheSteadyStateErrorOfAProportionalLoopAndTheRejectionOfAConstantForce)
{
    const dynamics::StateModel model = plant();
    // u = Kp (r - x) on m x'' + c x' + k x = u: at rest k x = Kp (r - x), x = Kp r / (k + Kp),
    // error k r / (k + Kp) = r / 4 for Kp = 300. (The loop's poles are -2 +- 19.9j: e^{-2t}.)
    auto p = simulatePidLoop(model, positionSensor(), pid(300.0, 0.0, 0.0), forceActuator(), loop(12.0));
    ASSERT_TRUE(p) << p.message();
    EXPECT_NEAR(p.value().steadyStateError, 0.01 * kStiffness / (kStiffness + 300.0), 1e-11);
    EXPECT_GT(p.value().overshoot, 0.0);
    // It never comes within 2 % of a setpoint it misses by a quarter.
    EXPECT_DOUBLE_EQ(p.value().settlingTime, -1.0);
    EXPECT_FALSE(p.value().metricsNote.empty());

    // A constant force F on the mass, setpoint zero. Without integral action the mass rests
    // at F / (k + Kp); with it, at zero.
    const double force = 2.0;
    LoopOptions o = loop(12.0, 0.0);
    o.disturbance = [force](double) { return dynamics::Vector{force}; };
    auto proportional = simulatePidLoop(model, positionSensor(), pid(300.0, 0.0, 0.0), forceActuator(), o);
    ASSERT_TRUE(proportional) << proportional.message();
    EXPECT_NEAR(proportional.value().output.back(), force / (kStiffness + 300.0), 1e-11);
    EXPECT_NEAR(proportional.value().steadyStateError, -force / (kStiffness + 300.0), 1e-11);
    // A regulation run has no step: the step metrics are not answered.
    EXPECT_FALSE(proportional.value().stepMetricsValid);
    EXPECT_TRUE(std::isnan(proportional.value().riseTime));
    EXPECT_TRUE(std::isnan(proportional.value().overshoot));
    auto integral = simulatePidLoop(model, positionSensor(), pid(300.0, 1500.0, 30.0), forceActuator(), o);
    ASSERT_TRUE(integral) << integral.message();
    EXPECT_NEAR(integral.value().output.back(), 0.0, 1e-10);
    EXPECT_NEAR(integral.value().actuator.back(), -force, 1e-7);  // the controller cancels the force
    // The same disturbance, measured and fed forward with the gain -1, is cancelled without
    // integral action; a feedforward gain that is 20 % off leaves a fifth of the deflection.
    PidOptions forward = pid(300.0, 0.0, 0.0);
    forward.feedforwardGain = -1.0;
    o.feedforward = [force](double) { return force; };
    auto cancelled = simulatePidLoop(model, positionSensor(), forward, forceActuator(), o);
    ASSERT_TRUE(cancelled) << cancelled.message();
    EXPECT_NEAR(cancelled.value().output.back(), 0.0, 1e-15);
    forward.feedforwardGain = -0.8;
    auto partly = simulatePidLoop(model, positionSensor(), forward, forceActuator(), o);
    ASSERT_TRUE(partly);
    EXPECT_NEAR(partly.value().output.back(), 0.2 * force / (kStiffness + 300.0), 1e-11);
}

TEST(ClosedLoop, ActuatorSaturationIsTimedAndAnUnprotectedIntegralWindsUp)
{
    // The step needs k r = 1 N at rest; the actuator gives 1.5 N at most, the controller asks
    // for 3 N at the start. The PID's limits are set to the actuator's range.
    const dynamics::StateModel model = plant();
    ActuatorModel limitedForce = forceActuator();
    limitedForce.minimum = -1.5;
    limitedForce.maximum = 1.5;
    const auto run = [&](PidOptions::AntiWindup mode) {
        PidOptions c = pid(300.0, 1500.0, 30.0);
        c.outputMin = -1.5;
        c.outputMax = 1.5;
        c.antiWindup = mode;
        auto r = simulatePidLoop(model, positionSensor(), c, limitedForce, loop(8.0));
        EXPECT_TRUE(r) << r.message();
        return r.take();
    };
    const LoopRecord clamp = run(PidOptions::AntiWindup::Clamp), none = run(PidOptions::AntiWindup::None);
    EXPECT_GT(clamp.saturationTime, 0.0);
    EXPECT_GT(none.saturationTime, clamp.saturationTime);
    for (double a : none.actuator)
        ASSERT_LE(std::abs(a), 1.5);
    int flagged = 0;
    for (int s : clamp.saturated)
        flagged += s;
    EXPECT_NEAR(flagged * kTs, clamp.saturationTime, 2 * kTs);
    // Measured: saturated for 36 ms (clamp) and 49 ms (none); overshoot 3.3 % against 10.3 %,
    // settling time 0.55 s against 0.67 s.
    EXPECT_GT(none.overshoot, 2.5 * clamp.overshoot);
    EXPECT_GT(none.settlingTime, 1.15 * clamp.settlingTime);
    // Both end on the setpoint.
    EXPECT_NEAR(clamp.output.back(), 0.01, 1e-8);
    EXPECT_NEAR(none.output.back(), 0.01, 1e-8);
}

TEST(ClosedLoop, TheDelayMarginOfTheLinearLoopSeparatesStableFromGrowingSimulations)
{
    const dynamics::StateModel model = plant();
    const PidOptions controller = pid(300.0, 1500.0, 30.0);
    LoopOptions o = loop(3.0);
    auto nominal = pidLoopStability(model, {0.0, 0.0}, {0.0}, positionSensor(), controller, forceActuator(), o);
    ASSERT_TRUE(nominal) << nominal.message();
    const LoopStability& st = nominal.value();
    ASSERT_TRUE(st.margins.valid);
    ASSERT_TRUE(st.margins.hasGainCrossover);
    EXPECT_TRUE(st.stable);
    EXPECT_TRUE(st.equilibrium);
    EXPECT_NE(st.scope.find("linearized"), std::string::npos);
    EXPECT_NE(st.scope.find("saturation"), std::string::npos);
    const double margin = st.margins.delayMargin;
    ASSERT_GT(margin, 5 * kTs);
    ASSERT_LT(margin, 0.2);

    for (double factor : {0.7, 1.3}) {
        LoopOptions delayed = o;
        delayed.computationDelay = factor * margin;
        auto run = simulatePidLoop(model, positionSensor(), controller, forceActuator(), delayed);
        ASSERT_TRUE(run) << run.message();
        auto linear = pidLoopStability(model, {0.0, 0.0}, {0.0}, positionSensor(), controller, forceActuator(), delayed);
        ASSERT_TRUE(linear) << linear.message();
        // The envelope of the error over two windows one second apart, against the dominant
        // pole of the exactly sampled loop: |z|^(1 s / Ts). The peak of a window is the nearest
        // maximum of the oscillation, so the two peaks are a second apart to within half a
        // period (0.1 s): the exponent is measured to 10 %. Measured: a factor 0.0014 per second
        // (poles: 0.0010) at 0.7 of the margin, 28.7 (poles: 32.7) at 1.3.
        const double early = peakError(run.value(), 1.0, 1.5), late = peakError(run.value(), 2.0, 2.5);
        const double predicted = std::pow(linear.value().spectralRadius, 1.0 / kTs);
        EXPECT_NEAR(linear.value().loopDelay, factor * margin, 1e-15);
        if (factor < 1.0) {
            EXPECT_TRUE(linear.value().stable);
            EXPECT_LT(late, 0.5 * early);
        } else {
            EXPECT_FALSE(linear.value().stable);
            EXPECT_GT(late, 2.0 * early);
            EXPECT_GT(late, 0.01);  // larger than the step itself, and growing
        }
        EXPECT_NEAR(std::log(late / early) / std::log(predicted), 1.0, 0.1);
    }
    // At the margin itself the exactly sampled loop is on the boundary: the frequency-domain
    // margin and the pole computation agree.
    LoopOptions atMargin = o;
    atMargin.computationDelay = margin;
    auto boundary = pidLoopStability(model, {0.0, 0.0}, {0.0}, positionSensor(), controller, forceActuator(), atMargin);
    ASSERT_TRUE(boundary);
    EXPECT_NEAR(boundary.value().spectralRadius, 1.0, 1e-7);  // measured 7e-10: what aliasing, neglected in the margin, amounts to here
    // A sensor latency counts as delay too, in whole control periods.
    SensorModel late = positionSensor();
    late.latency = 2.5 * kTs;
    auto withLatency = pidLoopStability(model, {0.0, 0.0}, {0.0}, late, controller, forceActuator(), o);
    ASSERT_TRUE(withLatency);
    EXPECT_NEAR(withLatency.value().loopDelay, 3 * kTs, 1e-15);
    EXPECT_NEAR(withLatency.value().margins.delayMargin, margin - 3 * kTs, 1e-9);
    // In the simulation too: a reading taken at t_k and available 2.5 ms later is used at
    // t_k + 3 ms. For a constant setpoint that is the loop with a command delayed by 3 ms (the
    // same controller sequence, three samples later): the two records agree to rounding.
    LoopOptions commandDelay = o;
    commandDelay.computationDelay = 3 * kTs;
    auto byLatency = simulatePidLoop(model, late, controller, forceActuator(), o);
    auto byDelay = simulatePidLoop(model, positionSensor(), controller, forceActuator(), commandDelay);
    ASSERT_TRUE(byLatency && byDelay);
    double difference = 0.0;
    for (size_t i = 0; i < byDelay.value().output.size(); ++i)
        difference = std::max(difference, std::abs(byLatency.value().output[i] - byDelay.value().output[i]));
    EXPECT_LT(difference, 1e-13);
    EXPECT_TRUE(std::isnan(byLatency.value().measured[2]));  // no reading is available yet
    EXPECT_DOUBLE_EQ(byLatency.value().measured[3], 0.0);    // the one taken at t = 0
    EXPECT_DOUBLE_EQ(byLatency.value().command[2], 0.0);     // and the command waits for it
}

TEST(ClosedLoop, TheGainMarginOfTheLinearLoopSeparatesStableFromGrowingSimulations)
{
    // A proportional loop through an actuator lag of 20 ms: L = Kp / ((s^2 + 4 s + 100)(0.02 s + 1)).
    // Continuous, the characteristic polynomial 0.02 s^3 + 1.08 s^2 + 6 s + 100 + Kp is stable
    // (Routh) while 1.08 * 6 > 0.02 (100 + Kp), i.e. Kp < 224, crossing at w = sqrt(6 / 0.02)
    // = 17.3 rad/s: a gain margin of 2.24 at Kp = 100. Sampled, the hold adds a delay of Ts / 2:
    // 0.5 degrees there, which moves the crossover down to 17.16 rad/s, where |L| is 2.7 % larger.
    // The reference below is that continuous loop with the delay, written out and solved here.
    const dynamics::StateModel model = plant();
    ActuatorModel lag = forceActuator();
    lag.timeConstant = 0.02;
    LoopOptions o = loop(4.0);
    auto nominal = pidLoopStability(model, {0.0, 0.0}, {0.0}, positionSensor(), pid(100.0, 0.0, 0.0), lag, o);
    ASSERT_TRUE(nominal) << nominal.message();
    ASSERT_TRUE(nominal.value().margins.hasPhaseCrossover);
    const double gm = nominal.value().margins.gainMargin;
    const auto reference = [](double w) {
        const std::complex<double> jw(0.0, w);
        return 100.0 * std::polar(1.0, -w * kTs / 2) / ((jw * jw + 4.0 * jw + 100.0) * (0.02 * jw + 1.0));
    };
    double wLow = 15.0, wHigh = 19.0;  // Im L changes sign between them
    for (int i = 0; i < 60; ++i) {
        const double mid = 0.5 * (wLow + wHigh);
        (reference(mid).imag() < 0.0 ? wLow : wHigh) = mid;
    }
    // The module's loop has the hold's amplitude sin(x) / x, x = w Ts / 2, as well: 1 - 1.2e-5.
    EXPECT_NEAR(nominal.value().margins.phaseCrossover, wLow, 1e-6);
    EXPECT_NEAR(gm * std::abs(reference(wLow)), 1.0, 2e-5);
    EXPECT_NEAR(gm, 2.181, 1e-3);
    EXPECT_LT(gm, 2.24);
    EXPECT_TRUE(nominal.value().stable);
    ASSERT_EQ(nominal.value().closedLoopPoles.size(), 3u);  // the plant's two states and the actuator's

    for (double factor : {0.7, 1.3}) {
        const PidOptions scaled = pid(100.0 * factor * gm, 0.0, 0.0);
        auto run = simulatePidLoop(model, positionSensor(), scaled, lag, o);
        ASSERT_TRUE(run) << run.message();
        auto linear = pidLoopStability(model, {0.0, 0.0}, {0.0}, positionSensor(), scaled, lag, o);
        ASSERT_TRUE(linear);
        // The oscillation about the loop's own resting value Kp r / (k + Kp).
        const double rest = 0.01 * scaled.gains.kp / (kStiffness + scaled.gains.kp);
        const auto swing = [&](double from, double to) {
            double peak = 0.0;
            for (size_t i = 0; i < run.value().time.size(); ++i)
                if (run.value().time[i] >= from && run.value().time[i] < to)
                    peak = std::max(peak, std::abs(run.value().output[i] - rest));
            return peak;
        };
        // Measured over two seconds: a factor 0.332 (poles: 0.338) at 0.7 of the margin, 2.78
        // (poles: 2.75) at 1.3.
        const double early = swing(1.0, 1.5), late = swing(3.0, 3.5), predicted = std::pow(linear.value().spectralRadius, 2.0 / kTs);
        EXPECT_EQ(linear.value().stable, factor < 1.0);
        if (factor < 1.0)
            EXPECT_LT(late, 0.5 * early);
        else
            EXPECT_GT(late, 2.0 * early);
        EXPECT_NEAR(std::log(late / early) / std::log(predicted), 1.0, 0.1);
    }
    // The gain at which the exactly sampled loop reaches |z| = 1, by bisection, against the margin.
    double lo = 0.7 * gm, hi = 1.3 * gm;
    for (int i = 0; i < 40; ++i) {
        const double mid = 0.5 * (lo + hi);
        (pidLoopStability(model, {0.0, 0.0}, {0.0}, positionSensor(), pid(100.0 * mid, 0.0, 0.0), lag, o).value().stable ? lo : hi) = mid;
    }
    EXPECT_NEAR(lo / gm, 1.0, 1e-6);  // measured: equal to eight digits
}

TEST(ClosedLoop, ASensorDropoutIsReportedTheCommandHeldAndControlResumes)
{
    const dynamics::StateModel model = plant();
    SensorModel sensor = positionSensor();
    sensor.dropouts = {{1.0, 1.2}};
    LoopOptions o = loop(3.0);
    o.setpoint = [](double t) { return t < 0.9 ? 0.01 : 0.012; };  // the loop is still moving when the readings stop
    SafetyMonitor monitor({}, 0.0105);  // ten missed readings
    auto run = simulatePidLoop(model, sensor, pid(300.0, 1500.0, 30.0), forceActuator(), o, &monitor);
    ASSERT_TRUE(run) << run.message();
    const LoopRecord& r = run.value();
    // The last valid reading is at 0.999 s; the state changes at the first instant more than
    // 10.5 ms later (1.010 s) and returns with the first reading at 1.200 s.
    ASSERT_EQ(r.events.size(), 2u);
    EXPECT_EQ(r.events[0].state, SafetyState::SensorInvalid);
    EXPECT_NEAR(r.events[0].time, 1.010, 1e-9);
    EXPECT_NE(r.events[0].reason.find("no valid measurement"), std::string::npos);
    EXPECT_EQ(r.events[1].state, SafetyState::Normal);
    EXPECT_NEAR(r.events[1].time, 1.200, 1e-9);
    double held = 0.0;
    int invalid = 0;
    for (size_t i = 0; i < r.time.size(); ++i) {
        const bool inside = r.time[i] > 1.0095 && r.time[i] < 1.1995;
        EXPECT_EQ(r.safetyState[i], inside ? static_cast<int>(SafetyState::SensorInvalid) : static_cast<int>(SafetyState::Normal)) << r.time[i];
        if (!inside)
            continue;
        if (invalid++ == 0)
            held = r.command[i - 1];
        ASSERT_DOUBLE_EQ(r.command[i], held) << r.time[i];   // the last command, held
        ASSERT_DOUBLE_EQ(r.measured[i], r.measured[i - 1]);  // and the last reading
    }
    EXPECT_EQ(invalid, 190);
    // Control resumes and ends on the setpoint.
    EXPECT_NE(r.command[1201], held);
    EXPECT_NEAR(r.output.back(), 0.012, 1e-7);
    EXPECT_LT(std::abs(r.steadyStateError), 1e-7);
}

TEST(ClosedLoop, AnEnvelopeViolationFaultsTheLoopAndTheActuatorGoesToItsSafeValue)
{
    const dynamics::StateModel model = plant();
    // The displacement must stay below 8 mm (a model-level operating constraint); the step asks for 10 mm.
    SafetyMonitor monitor({{"x.position", -0.008, 0.008, 0.0}}, 1.0);
    ActuatorModel actuator = forceActuator();
    actuator.rateLimit = 50.0;  // N/s: the force is taken off in a ramp
    auto run = simulatePidLoop(model, positionSensor(), pid(300.0, 1500.0, 30.0), actuator, loop(4.0), &monitor);
    ASSERT_TRUE(run) << run.message();
    const LoopRecord& r = run.value();
    ASSERT_EQ(r.events.size(), 1u);
    EXPECT_EQ(r.events[0].state, SafetyState::Fault);
    EXPECT_NE(r.events[0].reason.find("'x.position'"), std::string::npos) << r.events[0].reason;
    const double faultTime = r.events[0].time;
    EXPECT_GT(faultTime, 0.0);
    size_t at = 0;
    while (r.time[at] < faultTime - 1e-9)
        ++at;
    EXPECT_LE(r.output[at - 1], 0.008);
    EXPECT_GT(r.output[at], 0.008);  // the first control instant outside the envelope
    const double forceAtFault = r.actuator[at];
    for (size_t i = at; i < r.time.size(); ++i) {
        ASSERT_EQ(r.safetyState[i], static_cast<int>(SafetyState::Fault));  // latched for the rest of the run
        ASSERT_DOUBLE_EQ(r.command[i], 0.0);                                // the controller is reset; the command is the safe value
        // The force ramps to zero at the rate limit and stays there.
        ASSERT_NEAR(std::abs(r.actuator[i]), std::max(std::abs(forceAtFault) - 50.0 * (r.time[i] - faultTime), 0.0), 1e-9) << r.time[i];
    }
    EXPECT_DOUBLE_EQ(r.actuator.back(), 0.0);
    EXPECT_NEAR(r.output.back(), 0.0, 1e-5);  // the mass rings down to rest on its spring (e^{-2t})
    // An envelope on a signal the loop does not have is refused, not ignored.
    SafetyMonitor unknown({{"temperature", 0.0, 1.0, 0.0}}, 1.0);
    auto refused = simulatePidLoop(model, positionSensor(), pid(300.0, 0.0, 0.0), forceActuator(), loop(1.0), &unknown);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("temperature"), std::string::npos);
}

TEST(ClosedLoop, AnEstimatorHookFeedsThePid)
{
    // The sensor reads 1 mm high. Fed back directly, the loop settles the READING on the
    // setpoint and the mass 1 mm below it; an estimator that knows the offset removes it.
    const dynamics::StateModel model = plant();
    SensorModel biased = positionSensor();
    biased.bias = 1e-3;
    auto direct = simulatePidLoop(model, biased, pid(300.0, 1500.0, 30.0), forceActuator(), loop(6.0));
    ASSERT_TRUE(direct);
    EXPECT_NEAR(direct.value().steadyStateError, 1e-3, 1e-9);
    EXPECT_NEAR(direct.value().measured.back(), 0.01, 1e-9);
    LoopOptions o = loop(6.0);
    o.feedback = Feedback::Estimate;
    int calls = 0;
    o.estimator = [&](const EstimatorInput& in) {
        ++calls;
        return in.hasMeasurement ? in.measurement - 1e-3 : std::nan("");
    };
    auto corrected = simulatePidLoop(model, biased, pid(300.0, 1500.0, 30.0), forceActuator(), o);
    ASSERT_TRUE(corrected) << corrected.message();
    EXPECT_NEAR(corrected.value().steadyStateError, 0.0, 1e-9);
    EXPECT_EQ(calls, 6001);
    ASSERT_EQ(corrected.value().estimated.size(), corrected.value().time.size());
    EXPECT_NEAR(corrected.value().estimated.back(), corrected.value().output.back(), 1e-15);
    // Refusals: feedback from an estimate without an estimator; a PID at another sample time;
    // an index the plant does not have; an initial state of the wrong size.
    LoopOptions bad = loop(1.0);
    bad.feedback = Feedback::Estimate;
    EXPECT_FALSE(simulatePidLoop(model, biased, pid(300.0, 0.0, 0.0), forceActuator(), bad));
    PidOptions slow = pid(300.0, 0.0, 0.0);
    slow.sampleTime = 2 * kTs;
    EXPECT_FALSE(simulatePidLoop(model, biased, slow, forceActuator(), loop(1.0)));
    bad = loop(1.0);
    bad.controlInput = 1;
    EXPECT_FALSE(simulatePidLoop(model, biased, pid(300.0, 0.0, 0.0), forceActuator(), bad));
    bad = loop(1.0);
    bad.x0 = {0.0};
    EXPECT_FALSE(simulatePidLoop(model, biased, pid(300.0, 0.0, 0.0), forceActuator(), bad));
    bad = loop(1.0);
    bad.duration = 0.0;
    EXPECT_FALSE(simulatePidLoop(model, biased, pid(300.0, 0.0, 0.0), forceActuator(), bad));
    SensorModel elsewhere = positionSensor();
    elsewhere.output = 7;
    EXPECT_FALSE(simulatePidLoop(model, elsewhere, pid(300.0, 0.0, 0.0), forceActuator(), loop(1.0)));
    // A sensor slower than the controller is simulated, but its loop is not analysed linearly.
    SensorModel slowSensor = positionSensor();
    slowSensor.sampleRateHz = 100.0;
    EXPECT_TRUE(simulatePidLoop(model, slowSensor, pid(100.0, 0.0, 0.0), forceActuator(), loop(0.5)));
    EXPECT_FALSE(pidLoopStability(model, {0.0, 0.0}, {0.0}, slowSensor, pid(100.0, 0.0, 0.0), forceActuator(), loop(0.5)));
    // The acceleration depends on the force directly: without an actuator lag the sampled
    // loop is not covered.
    SensorModel accelerometer = positionSensor();
    accelerometer.output = 2;
    auto direct2 = pidLoopStability(model, {0.0, 0.0}, {0.0}, accelerometer, pid(0.1, 0.0, 0.0), forceActuator(), loop(0.5));
    ASSERT_FALSE(direct2);
    EXPECT_NE(direct2.message().find("directly"), std::string::npos);
}

TEST(ClosedLoop, StateFeedbackWithAKalmanFilterPlacesThePolesAndIsReproducible)
{
    const dynamics::StateModel model = plant();
    // The design model: the plant's linearization, sampled. Desired poles: wn = 30 rad/s,
    // zeta = 0.5, s = -15 +- 25.98j, placed in the z plane at e^{s Ts}.
    auto lin = linearize(model, {0.0, 0.0}, {0.0});
    ASSERT_TRUE(lin);
    const LinearSystem design = discretize(lin.value().system, kTs).take();
    const double sigma = 15.0, wd = 30.0 * std::sqrt(0.75);
    const std::complex<double> s1(-sigma, wd);
    auto gain = placePoles(design, {std::exp(s1 * kTs), std::exp(std::conj(s1) * kTs)});
    ASSERT_TRUE(gain) << gain.message();
    auto prefilter = referenceGain(design, gain.value(), 0);
    ASSERT_TRUE(prefilter) << prefilter.message();
    SensorModel sensor = positionSensor();
    sensor.noiseRms = 1e-5;  // 10 um
    sensor.seed = 99;
    const Eigen::MatrixXd q = design.B * design.B.transpose() * 0.05 * 0.05;  // an unknown force of 0.05 N per sample

    // Released from 10 mm with the setpoint at zero and the estimator started on the true state.
    LoopOptions o = loop(1.0, 0.0);
    o.x0 = {0.01, 0.0};
    o.estimatorX0 = {0.01, 0.0};
    o.estimatorVariance = 1e-8;
    auto run = simulateStateFeedbackLoop(model, {sensor}, design, gain.value(), prefilter.value(), q, forceActuator(), o);
    ASSERT_TRUE(run) << run.message();
    const LoopRecord& r = run.value();
    ASSERT_EQ(r.estimated.size(), r.time.size());
    ASSERT_EQ(r.stateEstimate.size(), 2u);
    // With the poles at -sigma +- j wd the release from x0 at rest is
    //     x(t) = x0 e^{-sigma t} (cos wd t + (sigma / wd) sin wd t),
    // exactly at the control instants for the sampled design. The simulated loop follows it up
    // to what the sensor noise does through the estimator.
    double worst = 0.0;
    std::vector<double> crossings;
    for (size_t i = 0; i < r.time.size(); ++i) {
        const double t = r.time[i], expected = 0.01 * std::exp(-sigma * t) * (std::cos(wd * t) + sigma / wd * std::sin(wd * t));
        worst = std::max(worst, std::abs(r.output[i] - expected));
        if (i > 0 && t < 0.3 && (r.output[i - 1] > 0.0) != (r.output[i] > 0.0))
            crossings.push_back(r.time[i - 1] + r.output[i - 1] / (r.output[i - 1] - r.output[i]) * kTs);
    }
    EXPECT_LT(worst, 1e-5);  // measured 4.7e-6: below one standard deviation of a reading, 0.1 % of the release
    // The simulated frequency and decay themselves: zero crossings half a damped period apart,
    // and the first undershoot at t = pi / wd of the size e^{-sigma pi / wd} = 16 %.
    ASSERT_GE(crossings.size(), 2u);
    EXPECT_NEAR(crossings[1] - crossings[0], kPi / wd, 0.02 * kPi / wd);
    double undershoot = 0.0;
    for (size_t i = 0; i < r.time.size(); ++i)
        undershoot = std::min(undershoot, r.output[i]);
    EXPECT_NEAR(-undershoot / 0.01, std::exp(-sigma * kPi / wd), 0.01);

    // The estimate of the position is better than the readings it is made from.
    double estimateError = 0.0, readingError = 0.0;
    int counted = 0;
    for (size_t i = 0; i < r.time.size(); ++i)
        if (r.time[i] > 0.5) {
            estimateError += std::pow(r.estimated[i] - r.output[i], 2);
            readingError += std::pow(r.measured[i] - r.output[i], 2);
            ++counted;
        }
    estimateError = std::sqrt(estimateError / counted);
    readingError = std::sqrt(readingError / counted);
    // Measured: 2.8e-6 m against the readings' 1.0e-5 m.
    EXPECT_NEAR(readingError, 1e-5, 1e-6);  // 500 readings: 3 sigma / sqrt(2 n) = 10 %
    EXPECT_LT(estimateError, 0.5 * readingError);

    // A setpoint step: the prefilter gives unit DC gain, with no integral action.
    LoopOptions step = loop(1.0, 0.005);
    auto tracked = simulateStateFeedbackLoop(model, {sensor}, design, gain.value(), prefilter.value(), q, forceActuator(), step);
    ASSERT_TRUE(tracked) << tracked.message();
    EXPECT_NEAR(tracked.value().steadyStateError, 0.0, 2e-6);  // the mean over the last 50 ms of an output that carries the estimator's noise (measured 3e-7)
    EXPECT_NEAR(tracked.value().overshoot, std::exp(-sigma * kPi / wd), 0.01);  // e^{-pi zeta / sqrt(1 - zeta^2)} = 16.3 %

    // Reproducible: the same seeds give the same record, bit for bit; another seed another.
    auto again = simulateStateFeedbackLoop(model, {sensor}, design, gain.value(), prefilter.value(), q, forceActuator(), o);
    ASSERT_TRUE(again);
    EXPECT_EQ(again.value().output, r.output);
    EXPECT_EQ(again.value().measured, r.measured);
    EXPECT_EQ(again.value().estimated, r.estimated);
    EXPECT_EQ(again.value().command, r.command);
    EXPECT_EQ(again.value().actuator, r.actuator);
    EXPECT_DOUBLE_EQ(again.value().integralSquaredError, r.integralSquaredError);
    SensorModel other = sensor;
    other.seed = 100;
    auto different = simulateStateFeedbackLoop(model, {other}, design, gain.value(), prefilter.value(), q, forceActuator(), o);
    ASSERT_TRUE(different);
    EXPECT_NE(different.value().measured, r.measured);

    // Refused: a sensor without noise gives the filter no variance; a continuous design model;
    // a gain of the wrong size.
    EXPECT_FALSE(simulateStateFeedbackLoop(model, {positionSensor()}, design, gain.value(), prefilter.value(), q, forceActuator(), o));
    EXPECT_FALSE(simulateStateFeedbackLoop(model, {sensor}, lin.value().system, gain.value(), prefilter.value(), q, forceActuator(), o));
    EXPECT_FALSE(simulateStateFeedbackLoop(model, {sensor}, design, Eigen::RowVectorXd::Zero(3), prefilter.value(), q, forceActuator(), o));
    EXPECT_FALSE(simulateStateFeedbackLoop(model, {}, design, gain.value(), prefilter.value(), q, forceActuator(), o));
}

TEST(ClosedLoop, WithAnActuatorLagTheSimulationConvergesAtSecondOrderInTheSolverStep)
{
    // The actuator's lag is advanced exactly and the plant sees its mean over each sub-step:
    // the plant's state is then of second order in the sub-step. The linear loop sampled
    // exactly (plant and lag as one system under a held command) is the reference.
    const dynamics::StateModel model = plant();
    ActuatorModel lag = forceActuator();
    lag.timeConstant = 0.02;
    const PidOptions controller = pid(100.0, 400.0, 0.0);
    LinearSystem continuous;
    continuous.A = Eigen::MatrixXd::Zero(3, 3);
    continuous.A << 0.0, 1.0, 0.0, -kStiffness / kMass, -kDamping / kMass, 1.0 / kMass, 0.0, 0.0, -1.0 / 0.02;
    continuous.B = Eigen::MatrixXd::Zero(3, 1);
    continuous.B(2, 0) = 1.0 / 0.02;
    continuous.C = Eigen::MatrixXd::Zero(1, 3);
    continuous.C(0, 0) = 1.0;
    const LinearSystem sampled = discretize(continuous, kTs).take();
    Eigen::VectorXd x = Eigen::VectorXd::Zero(3);
    double integral = 0.0;
    std::vector<double> exact;
    for (int k = 0; k <= 500; ++k) {
        exact.push_back(x(0));
        const double e = 0.01 - x(0);
        integral += controller.gains.ki * kTs * e;
        x = sampled.A * x + sampled.B * (controller.gains.kp * e + integral);
    }
    std::vector<double> errors;
    for (double divisor : {2.0, 4.0, 8.0}) {
        LoopOptions o = loop(0.5);
        o.solver.step = kTs / divisor;
        auto run = simulatePidLoop(model, positionSensor(), controller, lag, o);
        ASSERT_TRUE(run) << run.message();
        double worst = 0.0;
        for (size_t k = 0; k < exact.size(); ++k)
            worst = std::max(worst, std::abs(run.value().output[k] - exact[k]));
        errors.push_back(worst);
    }
    // Measured: 4.1e-8, 1.0e-8 and 2.5e-9 m on a step of 1e-2 m at Ts / 2, Ts / 4 and Ts / 8
    // (1.6e-9 m at the default Ts / 10): a factor of four per halving.
    EXPECT_LT(errors[0], 1e-7);
    EXPECT_NEAR(errors[0] / errors[1], 4.0, 0.2);
    EXPECT_NEAR(errors[1] / errors[2], 4.0, 0.2);
}
