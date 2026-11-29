// Actuator models and the model-level safety monitor (REQ-CHAT-20261128-127): the lag, the
// rate limit, saturation, backlash and the energy account against closed forms; the fault
// behaviour; the monitor's states, holdoff, latch, timeout and event record.
#include "control/Actuators.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::control;

namespace {

ActuatorModel model()
{
    ActuatorModel m;
    m.name = "voice coil";
    m.unit = "N";
    return m;
}

}  // namespace

TEST(Actuators, TheLagFollowsAStepExactly)
{
    // tau y' = u - y from rest with u = 1: y(t) = 1 - e^{-t / tau}. The update over a step is
    // the exact exponential, so the result does not depend on the step: equal steps, a single
    // long step and irregular steps all land on the closed form (to the rounding of a product
    // of exponentials).
    ActuatorModel m = model();
    m.timeConstant = 0.2;
    Actuator a = Actuator::create(m).take();
    for (int k = 1; k <= 100; ++k) {
        EXPECT_NEAR(a.step(1.0, 0.01), 1.0 - std::exp(-0.01 * k / 0.2), 1e-14) << k;
        EXPECT_FALSE(a.saturated());
        EXPECT_FALSE(a.rateLimited());
    }
    Actuator once = Actuator::create(m).take();
    EXPECT_NEAR(once.step(1.0, 1.0), 1.0 - std::exp(-5.0), 1e-15);
    // The time average over that step: (1 / T) integral (1 - e^{-t/tau}) dt = 1 - tau (1 - e^{-T/tau}) / T.
    EXPECT_NEAR(once.lastMean(), 1.0 - 0.2 * (1.0 - std::exp(-5.0)), 1e-15);
    Actuator irregular = Actuator::create(m).take();
    double t = 0.0;
    for (double dt : {0.003, 0.05, 0.0171, 0.2, 0.0009, 0.4}) {
        t += dt;
        EXPECT_NEAR(irregular.step(1.0, dt), 1.0 - std::exp(-t / 0.2), 1e-15);
    }
    // An explicit Euler step of the same lag would be off by (dt / tau)^2 / 2 = 1.25e-3 at dt = 0.01.
    EXPECT_GT(std::abs((0.01 / 0.2) - (1.0 - std::exp(-0.01 / 0.2))), 1e-3);
    // A step of no duration changes nothing.
    EXPECT_DOUBLE_EQ(once.step(5.0, 0.0), once.output());
}

TEST(Actuators, TheRateLimitGivesARampOfExactlyThatSlope)
{
    // No lag, 2 units/s: a command step to 1 is followed as y = 2 t until t = 0.5, then y = 1.
    ActuatorModel m = model();
    m.rateLimit = 2.0;
    Actuator a = Actuator::create(m).take();
    for (int k = 1; k <= 80; ++k) {
        const double y = a.step(1.0, 0.01), t = 0.01 * k;
        EXPECT_NEAR(y, std::min(2.0 * t, 1.0), 1e-14) << k;
        EXPECT_EQ(a.rateLimited(), k < 50) << k;  // at k = 50 the target is reached at the end of the step
    }
    EXPECT_DOUBLE_EQ(a.output(), 1.0);  // it ends on the target exactly, not near it
    EXPECT_NEAR(a.travel(), 1.0, 1e-14);
    // Down again with a step that does not divide the distance: the slope is -2 and the last
    // step ends on the target.
    for (int k = 1; k <= 20; ++k)
        EXPECT_NEAR(a.step(-0.3, 0.07), std::max(1.0 - 2.0 * 0.07 * k, -0.3), 1e-14) << k;
    EXPECT_DOUBLE_EQ(a.output(), -0.3);

    // With a lag of 0.1 s as well: d y / dt = clamp((u - y) / tau, +-2). From rest towards 1 the
    // limit holds while 1 - y > 2 * 0.1, i.e. until t = 0.4 (y = 0.8); then
    // y = 1 - 0.2 e^{-(t - 0.4) / 0.1}, with a continuous slope. The steps of 0.03 s do not
    // fall on t = 0.4: the switch happens inside a step.
    m.timeConstant = 0.1;
    Actuator b = Actuator::create(m).take();
    for (int k = 1; k <= 40; ++k) {
        const double t = 0.03 * k, expected = t <= 0.4 ? 2.0 * t : 1.0 - 0.2 * std::exp(-(t - 0.4) / 0.1);
        EXPECT_NEAR(b.step(1.0, 0.03), expected, 1e-14) << k;
        EXPECT_EQ(b.rateLimited(), t <= 0.4) << k;
    }
}

TEST(Actuators, SaturationIsFlagged)
{
    ActuatorModel m = model();
    m.minimum = -2.0;
    m.maximum = 3.0;
    Actuator a = Actuator::create(m).take();
    EXPECT_DOUBLE_EQ(a.step(1.0, 0.01), 1.0);
    EXPECT_FALSE(a.saturated());
    EXPECT_DOUBLE_EQ(a.step(5.0, 0.01), 3.0);
    EXPECT_TRUE(a.saturated());
    EXPECT_DOUBLE_EQ(a.step(3.0, 0.01), 3.0);  // on the limit is not beyond it
    EXPECT_FALSE(a.saturated());
    EXPECT_DOUBLE_EQ(a.step(-2.5, 0.01), -2.0);
    EXPECT_TRUE(a.saturated());
    // A command that is not a number is taken as the previous one.
    EXPECT_DOUBLE_EQ(a.step(std::nan(""), 0.01), -2.0);
    EXPECT_TRUE(a.saturated());
    // Models that describe no actuator.
    m.minimum = 4.0;
    EXPECT_FALSE(Actuator::create(m));
    m = model();
    m.initial = 1.0;
    m.maximum = 0.5;
    EXPECT_FALSE(Actuator::create(m));
    m = model();
    m.timeConstant = -1.0;
    EXPECT_FALSE(Actuator::create(m));
    m = model();
    m.holdingPower = -1.0;
    EXPECT_FALSE(Actuator::create(m));
}

TEST(Actuators, BacklashGivesADeadBandOnReversalAndAHysteresisLoopOfItsWidth)
{
    ActuatorModel m = model();
    m.backlash = 0.2;
    Actuator a = Actuator::create(m).take();
    // Rising from the centred state: the first 0.1 is play, then the output trails by 0.1.
    for (double command : {0.05, 0.1}) {
        EXPECT_DOUBLE_EQ(a.step(command, 0.01), 0.0) << command;
    }
    for (double command : {0.3, 0.7, 1.0})
        EXPECT_NEAR(a.step(command, 0.01), command - 0.1, 1e-15);
    // Reversal: the output stays at 0.9 until the command has moved back by the backlash
    // (to 0.8), then leads by 0.1.
    for (double command : {0.95, 0.9, 0.85, 0.8})
        EXPECT_NEAR(a.step(command, 0.01), 0.9, 1e-15) << command;
    EXPECT_NEAR(a.step(0.79, 0.01), 0.89, 1e-15);
    EXPECT_NEAR(a.step(-1.0, 0.01), -0.9, 1e-15);
    // And again upwards: nothing until -0.8.
    EXPECT_NEAR(a.step(-0.81, 0.01), -0.9, 1e-15);
    EXPECT_NEAR(a.step(-0.7, 0.01), -0.8, 1e-15);

    // A slow triangle between -1 and 1: the command at which the output passes zero is +0.1
    // going up and -0.1 going down: a loop of the width 0.2.
    Actuator loop = Actuator::create(m).take();
    double up = 0.0, down = 0.0, previous = 0.0;
    const int n = 4000;
    for (int i = 0; i <= 3 * n; ++i) {
        const double phase = static_cast<double>(i) / n;  // 0..1 up to +1, 1..2 down to -1, 2..3 up to +1
        const double command = phase < 1 ? phase : phase < 2 ? 1.0 - 2.0 * (phase - 1) : -1.0 + 2.0 * (phase - 2);
        const double y = loop.step(command, 1e-3);
        if (phase > 1 && phase < 2 && previous > 0.0 && y <= 0.0)
            down = command;
        if (phase > 2 && previous < 0.0 && y >= 0.0)
            up = command;
        previous = y;
    }
    const double resolution = 2.0 / n + 1e-12;  // one step of the sweep (the crossing is seen at the step after it)
    EXPECT_NEAR(up - down, 0.2, 2.0 * resolution);
    EXPECT_NEAR(up, 0.1, resolution);
    EXPECT_NEAR(down, -0.1, resolution);
    // The output's travel is the command's minus the play taken up at each of the reversals:
    // 0.9 + 1.8 + 1.8.
    EXPECT_NEAR(loop.travel(), 4.5, 1e-9);
}

TEST(Actuators, TheEnergyAccountEqualsTheClosedFormOfAKnownMotion)
{
    // Holding 3 W, 0.5 W per unit/s, 2 W per unit^2. The output ramps 0 -> 1 at 2 units/s
    // (0.5 s) and holds until t = 2 s:
    //     holding     3 * 2                                   = 6
    //     moving      0.5 * integral |dy/dt| dt = 0.5 * 1     = 0.5
    //     quadratic   2 * (integral_0^0.5 (2 t)^2 dt + 1.5)   = 2 * (1 / 6 + 1.5)
    ActuatorModel m = model();
    m.rateLimit = 2.0;
    m.holdingPower = 3.0;
    m.powerPerUnitRate = 0.5;
    m.energyPerUnitSquared = 2.0;
    Actuator a = Actuator::create(m).take();
    for (int k = 0; k < 200; ++k)
        a.step(1.0, 0.01);
    EXPECT_NEAR(a.energy(), 6.0 + 0.5 + 2.0 * (1.0 / 6.0 + 1.5), 1e-12);
    EXPECT_NEAR(a.travel(), 1.0, 1e-14);
    // The same account does not depend on the step: 7 steps of 2 / 7 s.
    Actuator coarse = Actuator::create(m).take();
    for (int k = 0; k < 7; ++k)
        coarse.step(1.0, 2.0 / 7.0);
    EXPECT_NEAR(coarse.energy(), a.energy(), 1e-12);
    // Through a lag instead (tau = 0.25): y = 1 - e^{-t/tau}; travel 1 - e^{-T/tau};
    // integral y^2 = T - 2 tau (1 - e^{-T/tau}) + tau (1 - e^{-2T/tau}) / 2.
    ActuatorModel lag = model();
    lag.timeConstant = 0.25;
    lag.holdingPower = 3.0;
    lag.powerPerUnitRate = 0.5;
    lag.energyPerUnitSquared = 2.0;
    Actuator b = Actuator::create(lag).take();
    for (int k = 0; k < 150; ++k)
        b.step(1.0, 0.01);
    const double duration = 1.5, e1 = 1 - std::exp(-duration / 0.25), e2 = 1 - std::exp(-2 * duration / 0.25);
    EXPECT_NEAR(b.travel(), e1, 1e-13);
    EXPECT_NEAR(b.energy(), 3.0 * duration + 0.5 * e1 + 2.0 * (duration - 2 * 0.25 * e1 + 0.125 * e2), 1e-12);
    // An actuator without power coefficients consumes nothing.
    Actuator ideal = Actuator::create(model()).take();
    ideal.step(4.0, 1.0);
    EXPECT_DOUBLE_EQ(ideal.energy(), 0.0);
    EXPECT_DOUBLE_EQ(ideal.travel(), 4.0);
}

TEST(Actuators, AnIdealizedActuatorIsLabelledAsSuch)
{
    ActuatorModel m = model();
    EXPECT_EQ(m.label(), "voice coil [N]");
    m.idealized = true;
    EXPECT_NE(m.label().find("idealized"), std::string::npos);
    EXPECT_NE(m.label().find("no physical mechanism modelled"), std::string::npos);
    EXPECT_TRUE(Actuator::create(m).value().model().idealized);
}

TEST(Actuators, AFaultDrivesTheActuatorToItsSafeValue)
{
    // At 1.5 with a rate limit of 2 units/s and 3 W of holding power, disabled towards 0: the
    // output ramps down in 0.75 s whatever is commanded, and the holding power stops there.
    ActuatorModel m = model();
    m.rateLimit = 2.0;
    m.holdingPower = 3.0;
    Actuator a = Actuator::create(m).take();
    for (int k = 0; k < 100; ++k)
        a.step(1.5, 0.01);
    ASSERT_DOUBLE_EQ(a.output(), 1.5);
    const double before = a.energy();
    EXPECT_NEAR(before, 3.0, 1e-13);
    a.disable(0.0);
    EXPECT_FALSE(a.enabled());
    EXPECT_FALSE(a.atSafeValue());
    for (int k = 1; k <= 100; ++k) {
        const double y = a.step(9.0, 0.02);  // the command is ignored
        EXPECT_NEAR(y, std::max(1.5 - 2.0 * 0.02 * k, 0.0), 1e-14) << k;
        EXPECT_FALSE(a.saturated());
    }
    EXPECT_DOUBLE_EQ(a.output(), 0.0);
    EXPECT_TRUE(a.atSafeValue());
    EXPECT_NEAR(a.energy() - before, 3.0 * 0.75, 1e-13);  // 0.75 s of travel, nothing afterwards
    // Enabled again it follows the command from where it stands.
    a.enable();
    EXPECT_NEAR(a.step(0.1, 0.01), 0.02, 1e-15);
    // Without a rate limit the safe value is taken at once; a safe value outside the range is
    // limited to it; with a lag the approach is the exponential and is taken as arrived at 1e-9.
    ActuatorModel direct = model();
    direct.maximum = 2.0;
    Actuator b = Actuator::create(direct).take();
    b.step(1.0, 0.01);
    b.disable(5.0);
    EXPECT_DOUBLE_EQ(b.step(0.0, 0.01), 2.0);
    EXPECT_TRUE(b.atSafeValue());
    ActuatorModel lag = model();
    lag.timeConstant = 0.05;
    lag.holdingPower = 1.0;
    Actuator c = Actuator::create(lag).take();
    c.step(1.0, 1.0);
    c.disable(0.0);
    EXPECT_NEAR(c.step(1.0, 0.05), std::exp(-1.0) * (1 - std::exp(-20.0)), 1e-15);  // from 1 - e^-20 down by e^{-0.05 / 0.05}
    for (int k = 0; k < 40; ++k)
        c.step(1.0, 0.05);
    EXPECT_DOUBLE_EQ(c.output(), 0.0);
    EXPECT_TRUE(c.atSafeValue());
    const double settled = c.energy();
    c.step(1.0, 10.0);
    EXPECT_DOUBLE_EQ(c.energy(), settled);
    // e^{-t / tau} <= 1e-9 at t = 20.7 tau = 1.04 s: the holding power was charged for 1 s of
    // operation and the 21 steps of 0.05 s it took to arrive.
    EXPECT_NEAR(settled, 1.0 + 21 * 0.05, 1e-12);
}

TEST(Actuators, TheMonitorFaultsOnAnEnvelopeViolationAfterTheHoldoffAndLatches)
{
    SafetyMonitor monitor({{"displacement", -0.01, 0.01, 0.05}, {"command", -5.0, 5.0, 0.0}}, 1.0);
    ASSERT_EQ(monitor.envelopes().size(), 2u);
    EXPECT_EQ(monitor.state(), SafetyState::Normal);
    double t = 0.0;
    const auto tick = [&](double displacement, double command) {
        const SafetyState s = monitor.update(t, {{"displacement", displacement}, {"command", command}}, true);
        t += 0.01;
        return s;
    };
    for (int i = 0; i < 10; ++i)
        EXPECT_EQ(tick(0.005, 1.0), SafetyState::Normal);
    // A violation shorter than the holdoff (three samples, 0.02 s) is tolerated.
    for (int i = 0; i < 3; ++i)
        EXPECT_EQ(tick(0.02, 1.0), SafetyState::Normal);
    EXPECT_EQ(tick(0.005, 1.0), SafetyState::Normal);
    EXPECT_TRUE(monitor.events().empty());
    // One that lasts: outside from t0 on, a fault at the first sample with t - t0 >= 0.05.
    const double t0 = t;
    int samples = 0;
    while (tick(0.02, 1.0) == SafetyState::Normal)
        ++samples;
    EXPECT_EQ(samples, 5);
    ASSERT_EQ(monitor.events().size(), 1u);
    EXPECT_EQ(monitor.events()[0].state, SafetyState::Fault);
    EXPECT_NEAR(monitor.events()[0].time, t0 + 0.05, 1e-12);
    EXPECT_NE(monitor.events()[0].reason.find("'displacement'"), std::string::npos) << monitor.events()[0].reason;
    EXPECT_NE(monitor.events()[0].reason.find("outside its envelope"), std::string::npos);
    // Latched: back inside the envelope it stays a fault, with no further event.
    for (int i = 0; i < 20; ++i)
        EXPECT_EQ(tick(0.0, 0.0), SafetyState::Fault);
    EXPECT_EQ(monitor.events().size(), 1u);
    // A reset clears it; an envelope without holdoff faults at the first sample outside.
    monitor.reset(t);
    EXPECT_EQ(monitor.state(), SafetyState::Normal);
    EXPECT_EQ(monitor.events().back().reason, "reset");
    EXPECT_EQ(tick(0.0, 4.9), SafetyState::Normal);
    EXPECT_EQ(tick(0.0, 5.1), SafetyState::Fault);
    EXPECT_NE(monitor.events().back().reason.find("'command'"), std::string::npos);
    // A value that is not a number is outside any envelope.
    monitor.reset(t);
    EXPECT_EQ(tick(0.0, std::nan("")), SafetyState::Fault);

    // Not latched: the fault ends when the signal is back inside.
    SafetyMonitor loose({{"command", -5.0, 5.0, 0.0}}, 1.0, false);
    EXPECT_EQ(loose.update(0.0, {{"command", 6.0}}, true), SafetyState::Fault);
    EXPECT_EQ(loose.update(0.1, {{"command", 6.0}}, true), SafetyState::Fault);
    EXPECT_EQ(loose.update(0.2, {{"command", 1.0}}, true), SafetyState::Normal);
    ASSERT_EQ(loose.events().size(), 2u);
    EXPECT_EQ(loose.events()[1].state, SafetyState::Normal);
    EXPECT_NE(loose.events()[1].reason.find("back within"), std::string::npos);
    // A signal the caller does not supply is not evaluated.
    EXPECT_EQ(loose.update(0.3, {{"something else", 100.0}}, true), SafetyState::Normal);
}

TEST(Actuators, TheMonitorReportsALostMeasurementAndRecoversAndDisabledStaysDisabled)
{
    SafetyMonitor monitor({{"command", -5.0, 5.0, 0.0}}, 0.05);
    const std::map<std::string, double> fine{{"command", 0.0}};
    double t = 0.0;
    for (int i = 0; i < 10; ++i, t += 0.01)
        EXPECT_EQ(monitor.update(t, fine, true), SafetyState::Normal);
    // The last valid reading was at 0.09. Without one, the state changes at the first sample
    // more than 0.05 s later: 0.15 (0.14 is 0.05 later to rounding, not more).
    std::vector<double> invalidAt;
    for (int i = 0; i < 10; ++i, t += 0.01)
        if (monitor.update(t, fine, false) == SafetyState::SensorInvalid && invalidAt.empty())
            invalidAt.push_back(t);
    ASSERT_EQ(invalidAt.size(), 1u);
    EXPECT_NEAR(invalidAt[0], 0.15, 1e-9);
    ASSERT_EQ(monitor.events().size(), 1u);
    EXPECT_EQ(monitor.events()[0].state, SafetyState::SensorInvalid);
    EXPECT_NE(monitor.events()[0].reason.find("no valid measurement"), std::string::npos);
    // The readings return: Normal again, recorded with its reason.
    EXPECT_EQ(monitor.update(t, fine, true), SafetyState::Normal);
    ASSERT_EQ(monitor.events().size(), 2u);
    EXPECT_EQ(monitor.events()[1].state, SafetyState::Normal);
    EXPECT_NE(monitor.events()[1].reason.find("valid measurement has returned"), std::string::npos);
    EXPECT_DOUBLE_EQ(monitor.events()[1].time, t);
    // A fault takes precedence over a lost measurement.
    t += 0.01;
    for (int i = 0; i < 10; ++i, t += 0.01)
        monitor.update(t, {{"command", 9.0}}, false);
    EXPECT_EQ(monitor.state(), SafetyState::Fault);
    // A requested shutdown, then disabled: it stays disabled through updates and a reset, and
    // only enable() leaves it (to what stands underneath: nothing, after the reset).
    monitor.shutdown(t, "operator request");
    EXPECT_EQ(monitor.state(), SafetyState::Shutdown);
    EXPECT_EQ(monitor.events().back().reason, "operator request");
    EXPECT_EQ(monitor.update(t, fine, true), SafetyState::Shutdown);
    monitor.disable(t);
    EXPECT_EQ(monitor.state(), SafetyState::Disabled);
    for (int i = 0; i < 5; ++i, t += 0.01)
        EXPECT_EQ(monitor.update(t, fine, true), SafetyState::Disabled);
    monitor.reset(t);
    EXPECT_EQ(monitor.state(), SafetyState::Disabled);
    EXPECT_EQ(monitor.update(t, fine, true), SafetyState::Disabled);
    monitor.enable(t);
    EXPECT_EQ(monitor.state(), SafetyState::Normal);
    // The record: sensor-invalid, normal, fault, shutdown, disabled, normal - each with a reason.
    std::vector<SafetyState> sequence;
    for (const SafetyEvent& e : monitor.events()) {
        sequence.push_back(e.state);
        EXPECT_FALSE(e.reason.empty());
    }
    using S = SafetyState;
    EXPECT_EQ(sequence, (std::vector<SafetyState>{S::SensorInvalid, S::Normal, S::Fault, S::Shutdown, S::Disabled, S::Normal}));
    EXPECT_EQ(toString(SafetyState::SensorInvalid), "sensor-invalid");
    EXPECT_EQ(toString(SafetyState::Fault), "fault");
}
