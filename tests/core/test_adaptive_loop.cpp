// The tracking and retuning loop (REQ-CHAT-20261128-128, RES-ADS-021, RES-ADS-022): a tuned
// resonator follows a drifting excitation within its actuator's limits, every adjustment is
// verified, control energy is counted, and the cases where adaptation cannot or does not
// help are reported as such.
#include "coupling/AdaptiveLoop.h"
#include "mechanics/TuningMechanisms.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;

namespace {
constexpr double kPi = 3.14159265358979323846;

// A 20 g resonator at 30 Hz with zeta = 0.01 and a tuning spring that can raise it to about 36 Hz.
AdaptivePlant resonator()
{
    ResonatorUnit u;
    u.name = "resonator";
    u.mass = 0.02;
    u.stiffness = u.mass * std::pow(2 * kPi * 30.0, 2);
    u.damping = 2 * 0.01 * std::sqrt(u.stiffness * u.mass);
    u.tunable = true;
    u.tuningMinimum = 0.0;
    u.tuningMaximum = 0.45 * u.stiffness;  // sqrt(1.45) = 1.204: up to 36.1 Hz
    u.tuningBase = 0.0;
    AdaptivePlant p;
    p.units = {u};
    return p;
}

TuningLoop loopFor(const AdaptivePlant& plant)
{
    TuningLoop l;
    l.enabled = true;
    l.sensor.name = "base accelerometer";
    l.sensor.sampleRateHz = 1000.0;
    l.sensor.noiseRms = 0.02;
    l.sensor.seed = 3;
    l.tracker.windowSeconds = 0.5;
    l.tracker.updateSeconds = 0.25;
    l.tracker.minHz = 15.0;
    l.tracker.maxHz = 60.0;
    l.mechanism.kind = "idealized";
    l.actuator.name = "stiffness actuator";
    l.actuator.minimum = 0.0;
    l.actuator.maximum = plant.units[0].tuningMaximum;
    l.actuator.timeConstant = 0.05;
    l.actuator.rateLimit = 0.5 * plant.units[0].tuningMaximum;  // the full stroke in 2 s
    l.actuator.holdingPower = 1e-4;
    l.actuator.idealized = true;
    l.controlPeriod = 0.25;
    l.deadbandHz = 0.15;
    l.verifySeconds = 1.0;
    l.sensorPower = 2e-4;
    l.electronicsPower = 3e-4;
    return l;
}

AdaptiveRunOptions drifting(double from, double to, double duration, double amplitude = 1.0)
{
    AdaptiveRunOptions o;
    o.duration = duration;
    o.baseAcceleration.frequencyHz = {{2.0, from}, {duration - 4.0, to}};
    o.baseAcceleration.amplitude = {{0.0, amplitude}};
    o.samples = 200;
    return o;
}
}  // namespace

TEST(AdaptiveLoop, ATunedResonatorFollowsADriftingExcitationAndAbsorbsFarMoreThanAFixedOne)
{
    const AdaptivePlant plant = resonator();
    const TuningLoop loop = loopFor(plant);
    ASSERT_TRUE(loop.validate(plant)) << loop.validate(plant).message();
    const AdaptiveRunOptions env = drifting(30.0, 34.0, 30.0);
    auto adaptive = runAdaptive(plant, loop, env);
    auto fixed = runAdaptive(plant, TuningLoop{}, env);
    ASSERT_TRUE(adaptive) << adaptive.message();
    ASSERT_TRUE(fixed) << fixed.message();
    const AdaptiveRecord &a = adaptive.value(), &f = fixed.value();
    // The fixed resonator ends 4 Hz (thirteen bandwidths) off; the tuned one stays close.
    EXPECT_GT(f.trackingErrorRmsHz, 2.0);
    EXPECT_LT(a.trackingErrorRmsHz, 0.35);
    EXPECT_NEAR(a.resonanceHz[0].back(), 34.0, 0.2);
    EXPECT_NEAR(f.resonanceHz[0].back(), 30.0, 1e-9);
    EXPECT_GT(a.mechanicalLoss, 5.0 * f.mechanicalLoss);  // the energy the resonator took from the base motion
    EXPECT_GT(a.timeInBandFraction, 2.0 * f.timeInBandFraction);
    // The loop's own record: it locked, it adjusted several times, and its adjustments were checked.
    EXPECT_GT(a.tracking.locked, a.tracking.updates / 2);
    ASSERT_GT(a.events.size(), 5u);
    int verified = 0, improved = 0;
    for (const RetuneEvent& e : a.events) {
        EXPECT_FALSE(e.saturated);
        EXPECT_GT(e.toHz, e.fromHz);  // always upwards, with the drift
        EXPECT_NEAR(e.toHz, e.estimateHz, 1e-6);
        verified += e.verified;
        improved += e.improved;
    }
    EXPECT_GT(verified, 3);
    // The estimate lags the drift by its latency (0.25 s at 0.17 Hz/s): about 0.04 Hz behind when used.
    EXPECT_LT(a.tracking.maximumErrorHz, 0.05);
    // Energy: the ledger closes with the parametric work of the tuning, and the control consumption is its parts.
    EXPECT_LT(a.ledgerResidual, 1e-4);
    EXPECT_NE(a.parametricWork, 0.0);
    EXPECT_NEAR(a.sensorEnergy, 2e-4 * 30.0, 1e-9);
    EXPECT_NEAR(a.electronicsEnergy, 3e-4 * 30.0, 1e-9);
    EXPECT_GE(a.actuatorEnergy, 1e-4 * 30.0 - 1e-9);  // at least the holding power
    EXPECT_NEAR(a.controlEnergy_, a.sensorEnergy + a.electronicsEnergy + a.actuatorEnergy + a.parametricSupplied, 1e-12);
    EXPECT_DOUBLE_EQ(f.controlEnergy_, 0.0);
    EXPECT_NE(a.adaptation.find("idealized"), std::string::npos);
    EXPECT_EQ(f.adaptation, "none (fixed parameters)");
    EXPECT_GT(a.actuatorTravel, 0.2 * plant.units[0].tuningMaximum);
    // The same seeds: the same run.
    auto again = runAdaptive(plant, loop, env);
    ASSERT_TRUE(again);
    EXPECT_EQ(again.value().events.size(), a.events.size());
    EXPECT_DOUBLE_EQ(again.value().mechanicalLoss, a.mechanicalLoss);
}

TEST(AdaptiveLoop, APreloadedBeamTunesTheResonatorThroughItsTensionAndAShuntCannotGoNegative)
{
    // A steel strip 100 mm x 10 mm x 0.444 mm, pinned at both ends: its first mode is the
    // resonator (k0 = pi^4 E I / (2 L^3) = 710 N/m, P_E = pi^2 E I / L^2 = 14.4 N), and the
    // actuator sets the axial tension.
    auto built = mechanics::pinnedBeamPreload(200e9, 10e-3 * std::pow(0.444e-3, 3) / 12.0, 0.1, 10e-3 * 0.444e-3, 200e6);
    ASSERT_TRUE(built) << built.message();
    const mechanics::PreloadTuning beam = built.value();
    AdaptivePlant plant = resonator();
    ResonatorUnit& u = plant.units[0];
    u.stiffness = beam.baseStiffness;
    u.mass = beam.baseStiffness / std::pow(2 * kPi * 30.0, 2);
    u.damping = 2 * 0.01 * std::sqrt(u.stiffness * u.mass);
    u.tuningMaximum = 0.45 * u.stiffness;
    const TuningLoop ideal = loopFor(plant);
    // The tension that adds the largest tuning stiffness lies inside the beam's own range.
    auto top = beam.tensionFor(1.45 * beam.baseStiffness);
    ASSERT_TRUE(top) << top.message();
    const double scale = beam.eulerLoad / beam.baseStiffness;  // N of tension per N/m of stiffness
    EXPECT_NEAR(top.value(), scale * u.tuningMaximum, 1e-9 * beam.eulerLoad);
    TuningLoop tensioned = ideal;
    tensioned.mechanism = {"preload", beam.baseStiffness, beam.eulerLoad, 0.0, 0.0};
    tensioned.actuator.name = "tension actuator";
    tensioned.actuator.maximum = top.value();
    tensioned.actuator.rateLimit = scale * ideal.actuator.rateLimit;
    tensioned.actuator.idealized = false;
    ASSERT_TRUE(tensioned.validate(plant)) << tensioned.validate(plant).message();
    // The mechanism is the beam's law, with k0 carried by the resonator's own spring.
    for (double t : {0.0, 0.3 * top.value(), top.value()})
        EXPECT_NEAR(tensioned.mechanism.stiffness(t), beam.stiffness(t) - beam.baseStiffness, 1e-12 * beam.baseStiffness);
    EXPECT_NEAR(tensioned.mechanism.outputFor(tensioned.mechanism.stiffness(2.0)), 2.0, 1e-12);
    // A linear mechanism is a change of the actuator's unit: with the stroke and the rate
    // scaled by P_E / k0, the loop runs as with the idealized stiffness input.
    const AdaptiveRunOptions env = drifting(30.0, 34.0, 30.0);
    auto a = runAdaptive(plant, ideal, env), b = runAdaptive(plant, tensioned, env);
    ASSERT_TRUE(a && b);
    EXPECT_EQ(b.value().events.size(), a.value().events.size());
    EXPECT_NEAR(b.value().trackingErrorRmsHz, a.value().trackingErrorRmsHz, 1e-6);
    EXPECT_NEAR(b.value().mechanicalLoss, a.value().mechanicalLoss, 1e-6 * a.value().mechanicalLoss);
    EXPECT_NEAR(b.value().actuatorTravel, scale * a.value().actuatorTravel, 1e-6 * scale * a.value().actuatorTravel);
    EXPECT_LT(b.value().trackingErrorRmsHz, 0.35);
    for (size_t i = 0; i < b.value().actuatorOutput.size(); ++i)
        EXPECT_NEAR(b.value().tuningStiffness[0][i], beam.stiffness(b.value().actuatorOutput[i]) - beam.baseStiffness, 1e-9 * beam.baseStiffness);
    EXPECT_NE(b.value().adaptation.find("axial preload"), std::string::npos);
    EXPECT_EQ(b.value().adaptation.find("idealized"), std::string::npos);
    // A stroke into compression down to the buckling load is refused.
    TuningLoop buckling = tensioned;
    buckling.actuator.minimum = -1.5 * beam.eulerLoad;
    EXPECT_NE(buckling.validate(plant).message().find("buckling"), std::string::npos);
    // A shunt: theta^2 / (C_p + C_s) with C_s >= 0. A negative capacitance would stiffen the
    // mode beyond open circuit; it is an active circuit and is refused.
    mechanics::ShuntTuning shunt;
    shunt.shortCircuitStiffness = u.stiffness;
    shunt.coupling = 4e-3;    // N/V
    shunt.capacitance = 50e-9;  // F: theta^2 / C_p = 320 N/m added at open circuit
    TuningLoop shunted = ideal;
    shunted.mechanism = {"shunt", 0.0, 0.0, shunt.coupling, shunt.capacitance};
    shunted.actuator.idealized = false;
    shunted.actuator.minimum = 0.0;
    shunted.actuator.maximum = 1e-6;
    shunted.actuator.initial = 0.0;
    AdaptivePlant electrodes = plant;
    electrodes.units[0].tuningMinimum = 0.0;
    electrodes.units[0].tuningMaximum = 0.6 * u.stiffness;
    electrodes.units[0].tuningBase = shunt.coupling * shunt.coupling / shunt.capacitance;
    for (double c : {0.0, 50e-9, 1e-6})
        EXPECT_NEAR(shunted.mechanism.stiffness(c), shunt.stiffness(c) - shunt.shortCircuitStiffness, 1e-12 * shunt.openCircuitStiffness());
    EXPECT_TRUE(shunted.validate(electrodes)) << shunted.validate(electrodes).message();
    shunted.actuator.minimum = -10e-9;
    EXPECT_NE(shunted.validate(electrodes).message().find("cannot be negative"), std::string::npos);
}

TEST(AdaptiveLoop, ActuatorLimitsBoundWhatTheLoopCanFollow)
{
    const AdaptivePlant plant = resonator();
    // A drift beyond the tuning range: the command saturates at the limit and the log says so.
    auto beyond = runAdaptive(plant, loopFor(plant), drifting(30.0, 40.0, 30.0));
    ASSERT_TRUE(beyond) << beyond.message();
    EXPECT_NEAR(beyond.value().resonanceHz[0].back(), 30.0 * std::sqrt(1.45), 0.05);
    bool saturated = false;
    for (const RetuneEvent& e : beyond.value().events)
        saturated = saturated || e.saturated;
    EXPECT_TRUE(saturated);
    bool logged = false;
    for (const std::string& line : beyond.value().log)
        logged = logged || line.find("outside the tuning range") != std::string::npos;
    EXPECT_TRUE(logged);
    EXPECT_GT(beyond.value().trackingErrorRmsHz, 1.0);
    // A slow actuator follows a fast drift with a larger error than a fast one.
    const AdaptiveRunOptions fast = drifting(30.0, 35.0, 12.0);  // 1.25 Hz/s
    TuningLoop quick = loopFor(plant), slow = loopFor(plant);
    slow.actuator.rateLimit = 0.04 * plant.units[0].tuningMaximum;  // the full stroke in 25 s
    auto a = runAdaptive(plant, quick, fast), b = runAdaptive(plant, slow, fast);
    ASSERT_TRUE(a && b);
    EXPECT_GT(b.value().trackingErrorRmsHz, 2.0 * a.value().trackingErrorRmsHz);
    EXPECT_GT(b.value().saturatedTime + 1.0, 0.0);
    // Compensating the estimate's latency with its drift reduces the lag under a steady drift.
    TuningLoop compensated = quick;
    compensated.compensateLatency = true;
    auto c = runAdaptive(plant, compensated, fast);
    ASSERT_TRUE(c);
    EXPECT_LT(c.value().trackingErrorRmsHz, a.value().trackingErrorRmsHz);
    // A mechanism whose stroke cannot reach the tuning spring's range, or does not start where the spring does, is refused.
    TuningLoop wrong = quick;
    wrong.actuator.maximum = 2.0 * plant.units[0].tuningMaximum;
    EXPECT_NE(wrong.validate(plant).message().find("outside its range"), std::string::npos);
    wrong = quick;
    wrong.actuator.initial = 10.0;
    EXPECT_NE(wrong.validate(plant).message().find("starts at"), std::string::npos);
    wrong = quick;
    wrong.tracker.method = control::TrackingMethod::RingDown;
    EXPECT_FALSE(wrong.validate(plant));
    AdaptivePlant untunable = plant;
    untunable.units[0].tunable = false;
    EXPECT_NE(quick.validate(untunable).message().find("tunable"), std::string::npos);
}

TEST(AdaptiveLoop, WithoutAUsableEstimateTheLoopHoldsAndSaysSo)
{
    const AdaptivePlant plant = resonator();
    const AdaptiveRunOptions env = drifting(30.0, 33.0, 16.0, 0.05);  // a weak excitation
    // Sensor noise far above the signal: no estimate stands out, nothing is commanded.
    TuningLoop noisy = loopFor(plant);
    noisy.sensor.noiseRms = 1.0;
    auto blind = runAdaptive(plant, noisy, env);
    ASSERT_TRUE(blind) << blind.message();
    EXPECT_TRUE(blind.value().events.empty());
    EXPECT_EQ(blind.value().tracking.valid, 0u);
    EXPECT_DOUBLE_EQ(blind.value().actuatorTravel, 0.0);
    bool holding = false;
    for (const std::string& line : blind.value().log)
        holding = holding || line.find("holds its last command") != std::string::npos;
    EXPECT_TRUE(holding);
    EXPECT_GT(blind.value().controlEnergy_, 0.0);  // the sensor and the electronics ran all the same
    // A dropout of the sensor: the tracker starts again, the command is held meanwhile, control resumes.
    TuningLoop gap = loopFor(plant);
    gap.sensor.dropouts = {{6.0, 9.0}};
    auto dropped = runAdaptive(plant, gap, drifting(30.0, 33.0, 16.0));
    ASSERT_TRUE(dropped) << dropped.message();
    bool restarted = false, resumed = false;
    for (const std::string& line : dropped.value().log) {
        restarted = restarted || line.find("sensor dropout") != std::string::npos;
        resumed = resumed || line.find("resumes") != std::string::npos;
    }
    EXPECT_TRUE(restarted);
    EXPECT_TRUE(resumed);
    for (const RetuneEvent& e : dropped.value().events)
        EXPECT_FALSE(e.time > 6.3 && e.time < 9.0) << e.time;  // no adjustment on stale data
    EXPECT_NEAR(dropped.value().resonanceHz[0].back(), 33.0, 0.3);  // it caught up afterwards
}

TEST(AdaptiveLoop, TheSupervisorRetunesTheResonatorThatCanReachTheTarget)
{
    // Two tunable resonators, at 30 Hz and at 40 Hz, each with about 20 % of range upwards.
    AdaptivePlant plant = resonator();
    ResonatorUnit high = plant.units[0];
    high.name = "high";
    high.stiffness = high.mass * std::pow(2 * kPi * 40.0, 2);
    high.damping = 2 * 0.01 * std::sqrt(high.stiffness * high.mass);
    high.tuningMaximum = plant.units[0].tuningMaximum;  // the same spring: 40 Hz to 44.3 Hz
    plant.units.push_back(high);
    TuningLoop loop = loopFor(plant);
    loop.unit = -1;
    ASSERT_TRUE(loop.validate(plant)) << loop.validate(plant).message();
    AdaptiveRunOptions env;
    env.duration = 14.0;
    env.baseAcceleration.frequencyHz = {{0.0, 42.0}};
    env.baseAcceleration.amplitude = {{0.0, 1.0}};
    env.samples = 100;
    auto run = runAdaptive(plant, loop, env);
    ASSERT_TRUE(run) << run.message();
    ASSERT_FALSE(run.value().events.empty());
    for (const RetuneEvent& e : run.value().events)
        EXPECT_EQ(e.unit, 1);  // 42 Hz is beyond the low resonator's 36 Hz
    EXPECT_NEAR(run.value().resonanceHz[1].back(), 42.0, 0.2);
    EXPECT_NEAR(run.value().resonanceHz[0].back(), 30.0, 1e-9);
    EXPECT_TRUE(run.value().events.back().verified);
    EXPECT_TRUE(run.value().events.front().improved || run.value().events.back().improved);
}
