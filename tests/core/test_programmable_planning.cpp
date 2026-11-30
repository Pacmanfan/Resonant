// Programmable structures, stage 6 (REQ-CHAT-20261128-138, RES-PGM-031..034): configuration
// optimization through the framework, sequences through intermediate configurations,
// supervisory selection from a measured frequency, and gain scheduling with a passive fallback.
#include "ProgrammableFixture.h"
#include "coupling/ProgrammableControl.h"
#include "coupling/ProgrammableOptimization.h"
#include "optimization/Engine.h"
#include "optimization/Problem.h"
#include "programmable/ConfigurationPlanning.h"
#include "programmable/Serialization.h"
#include "project/Project.h"

#include <gtest/gtest.h>

using namespace programmable_fixture;
using namespace resonant::optimization;
namespace pg = resonant::programmable;

namespace {

// A ball carried by a slider (x) and a lift (z) past a block in the middle of its stroke: the
// straight way along x and the diagonal both hit the block; lifting, sliding over and lowering
// does not.
Structure gantry()
{
    Structure s = makeStructure("gantry", "Gantry over a block");
    const json drive{{"maxForce", 40.0}, {"maxSpeed", 0.2}, {"maxAcceleration", 2.0}, {"efficiency", 0.7}, {"holdingPower", 1.0}};
    EXPECT_TRUE(addMechanism(s, {"x-drive", "Slide", MechanismKind::Actuator, "linear", drive, ""}).ok());
    EXPECT_TRUE(addMechanism(s, {"z-drive", "Lift", MechanismKind::Actuator, "linear", drive, ""}).ok());
    pg::Component block;
    block.id = "block";
    block.shape = {ShapeKind::Box, Vec3(0.02, 0.02, 0.05), 0, 0};
    block.frame.position = Vec3(0.1, 0, 0);
    EXPECT_TRUE(addComponent(s, block).ok());
    pg::Component carriage;
    carriage.id = "carriage";
    carriage.mass.mass = 1.0;
    EXPECT_TRUE(addComponent(s, carriage).ok());
    pg::Component ball;
    ball.id = "ball";
    ball.shape = {ShapeKind::Sphere, Vec3::Zero(), 0.01, 0};
    ball.mass.mass = 0.5;
    EXPECT_TRUE(addComponent(s, ball).ok());
    Joint x;
    x.id = "x";
    x.kind = JointKind::Prismatic;
    x.parent = kGround;
    x.child = "carriage";
    x.axis = Vec3::UnitX();
    x.upper = 0.2;
    x.mechanism = "x-drive";
    EXPECT_TRUE(addJoint(s, x).ok());
    Joint z;
    z.id = "z";
    z.kind = JointKind::Prismatic;
    z.parent = "carriage";
    z.child = "ball";
    z.axis = Vec3::UnitZ();
    z.upper = 0.1;
    z.mechanism = "z-drive";
    EXPECT_TRUE(addJoint(s, z).ok());
    auto at = [&](double qx, double qz) {
        ConfigurationState st = s.current;
        st.joints["x"] = qx;
        st.joints["z"] = qz;
        return st;
    };
    EXPECT_TRUE(defineConfiguration(s, {"left", "Left, down", "", at(0, 0), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"left-up", "Left, up", "", at(0, 0.1), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"right-up", "Right, up", "", at(0.2, 0.1), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"right", "Right, down", "", at(0.2, 0), 0}).ok());
    return s;
}

}  // namespace

TEST(ProgrammablePlanning, AnUnreachableTargetIsReachedThroughCheckedIntermediateConfigurations)
{
    const Structure s = gantry();
    const TransitionEvaluator model = coupling::transitionEvaluator(s);
    auto plan = planSequence(s, "left", "right", model, "energy");
    ASSERT_TRUE(plan.ok()) << plan.message();
    const SequencePlan& p = plan.value();
    EXPECT_TRUE(p.feasible);
    EXPECT_NE(p.direct.find("infeasible"), std::string::npos);
    EXPECT_EQ(p.path, (std::vector<std::string>{"left", "left-up", "right-up", "right"}));
    ASSERT_EQ(p.steps.size(), 3u);
    double energy = 0.0;
    for (const SequenceEdge& e : p.steps) {
        EXPECT_TRUE(e.estimate.feasible);
        energy += e.estimate.energy;
    }
    EXPECT_NEAR(p.energy, energy, 1e-12);
    // The diagonal shortcut to the far corner hits the block too: it was evaluated and refused.
    bool diagonal = false;
    for (const SequenceEdge& e : p.evaluated)
        diagonal = diagonal || (e.from == "left" && e.to == "right-up" && !e.estimate.feasible);
    EXPECT_TRUE(diagonal);
    // By number of steps the same chain: there is no shorter feasible one.
    auto steps = planSequence(s, "left", "right", model, "steps");
    ASSERT_TRUE(steps.ok());
    EXPECT_EQ(steps.value().path.size(), 4u);
}

TEST(ProgrammablePlanning, TheSupervisorSelectsAConfigurationFromTheMeasuredFrequency)
{
    const Structure s = waveguide();
    auto map = coupling::wavePerformanceMap(s, {"direct", "attenuate"}, ports(), band(400, 1000, 61), "through", "attenuation");
    ASSERT_TRUE(map.ok()) << map.message();
    const TransitionEvaluator model = coupling::transitionEvaluator(s);
    std::vector<double> time, frequency;
    for (int k = 0; k <= 300; ++k) {
        time.push_back(0.01 * k);
        frequency.push_back(time.back() < 1.0 ? 450.0 : 700.0);  // the source moves onto the resonators' band at 1 s
    }
    SupervisorSettings settings;
    settings.uncertainty = 5.0;
    settings.latency = 0.05;
    settings.hysteresis = 0.1;
    auto run = runSupervisor(map.value(), "direct", time, frequency, {}, model, settings);
    ASSERT_FALSE(run.decisions.empty());
    const SupervisorDecision& d = run.decisions.front();
    EXPECT_TRUE(d.switched) << d.reason;
    EXPECT_EQ(d.to, "attenuate");
    EXPECT_GE(d.time, 1.0 + settings.latency - 1e-9);  // it sees the change only after the latency
    EXPECT_GT(d.energy, 0.0);                           // the covers' stated switching energy
    // An energy budget below the covers' switching energy keeps the structure where it is.
    SupervisorSettings frugal = settings;
    frugal.energyBudget = 0.5 * d.energy;
    auto kept = runSupervisor(map.value(), "direct", time, frequency, {}, model, frugal);
    ASSERT_FALSE(kept.decisions.empty());
    EXPECT_FALSE(kept.decisions.front().switched);
    EXPECT_NE(kept.decisions.front().reason.find("over the budget"), std::string::npos);
    // A vague estimate weakens the robust gain: the decision accounts for the uncertainty.
    SupervisorSettings vague = settings;
    vague.uncertainty = 40.0;
    vague.hysteresis = 0.0;
    auto unsure = runSupervisor(map.value(), "direct", time, frequency, {}, model, vague);
    ASSERT_FALSE(unsure.decisions.empty());
    EXPECT_LT(unsure.decisions.front().gain, d.gain);
    // So vague that the interval reaches frequencies where the resonators attenuate less than the
    // open duct: there is no gain the supervisor can stand behind, and it does not switch.
    vague.uncertainty = 150.0;
    auto lost = runSupervisor(map.value(), "direct", time, frequency, {}, model, vague);
    for (const SupervisorDecision& x : lost.decisions)
        EXPECT_FALSE(x.switched && x.to == "attenuate") << x.reason;
    // A fault sends the structure back to its fallback.
    SupervisorSettings safe = settings;
    safe.fallback = "direct";
    auto faulted = runSupervisor(map.value(), "direct", time, frequency, {{2.0, control::SafetyState::Fault}}, model, safe);
    ASSERT_GE(faulted.decisions.size(), 2u);
    EXPECT_EQ(faulted.decisions.back().to, "direct");
    EXPECT_NE(faulted.decisions.back().reason.find("safety monitor"), std::string::npos);
}

TEST(ProgrammablePlanning, AControllerStableInOneConfigurationIsUnstableInAnotherAndTheScheduleFallsBack)
{
    // A 1 kg mass on a mount that switches between a soft (20 Hz) and a stiff (200 Hz) spring;
    // velocity feedback through a 1 ms sampled controller with 1 ms of computation delay.
    constexpr double pi = std::numbers::pi;
    Structure s = makeStructure("mount", "Switchable mount");
    ASSERT_TRUE(addMechanism(s, {"selector", "Spring selector", MechanismKind::Actuator, "switch", {{"switchTime", 0.02}, {"switchEnergy", 0.05}}, ""}).ok());
    pg::Component mass;
    mass.id = "mass";
    mass.kind = ComponentKind::PointMass;
    mass.mass.mass = 1.0;
    ASSERT_TRUE(addComponent(s, mass).ok());
    Connection mount;
    mount.id = "mount";
    mount.a = "mass";
    mount.b = kGround;
    mount.states = {{"soft", Engagement::Compliant, std::pow(2 * pi * 20, 2), 0.5, 0, "the soft spring engaged"},
                    {"stiff", Engagement::Compliant, std::pow(2 * pi * 200, 2), 0.5, 0, "the stiff spring engaged"}};
    mount.mechanism = "selector";
    ASSERT_TRUE(addConnection(s, mount).ok());
    ConfigurationState soft = s.current, stiff = s.current;
    soft.connections["mount"] = "soft";
    stiff.connections["mount"] = "stiff";
    ASSERT_TRUE(defineConfiguration(s, {"soft", "Soft", "", soft, 0}).ok());
    ASSERT_TRUE(defineConfiguration(s, {"stiff", "Stiff", "", stiff, 0}).ok());
    coupling::ConfigurationLoop loop;
    loop.actuated = loop.measured = "mass";
    loop.sensor.name = "velocity";
    loop.sensor.quantity = "velocity";
    loop.sensor.unit = "m/s";
    loop.sensor.sampleRateHz = 1000;
    loop.actuator.name = "voice coil";
    loop.actuator.unit = "N";
    loop.controlSampleTime = 1e-3;
    loop.computationDelay = 1e-3;
    const control::PidGains damping{50.0, 0.0, 0.0};  // u = -50 v: 0.2 of critical damping at 20 Hz
    auto fixed = coupling::checkGainSchedule(s, {"soft", "stiff"}, loop, damping, {});
    ASSERT_TRUE(fixed.ok()) << fixed.message();
    ASSERT_EQ(fixed.value().size(), 2u);
    EXPECT_TRUE(fixed.value()[0].stable);   // soft: the delay costs 0.19 rad at 20 Hz
    EXPECT_FALSE(fixed.value()[1].stable);  // stiff: 1.9 rad at 200 Hz turns the damping negative
    // The schedule keeps the gains in the soft configuration and switches the controller off in
    // the stiff one (the passive fallback): stable in both.
    auto scheduled = coupling::checkGainSchedule(s, {"soft", "stiff"}, loop, damping, {{"stiff", control::PidGains{0, 0, 0}}});
    ASSERT_TRUE(scheduled.ok()) << scheduled.message();
    bool stiffPassive = false;
    for (const coupling::LoopCheck& c : scheduled.value())
        if (c.configuration == "stiff" && c.scheduled) {
            stiffPassive = c.passive && c.stable;
        }
    EXPECT_TRUE(stiffPassive);
}

TEST(ProgrammablePlanning, TheOptimizerChoosesConfigurationsOnTheirComputedResponses)
{
    const Structure s = waveguide();
    json wave{{"ports", json::array()}, {"frequencies", band(600, 800, 11)}, {"band", {600, 800}}};
    for (const coupling::WavePort& p : ports().ports)
        wave["ports"].push_back({{"id", p.id}, {"channel", p.channel}, {"end", p.end}, {"kind", p.kind}, {"amplitude", p.amplitude}});
    const json configuration{{"structure", toJson(s)}, {"wave", wave}, {"transitionFrom", "direct"}};
    auto bound = coupling::bindProgrammableAdapter(json::object(), configuration);
    ASSERT_TRUE(bound.ok()) << bound.message();
    const auto& ev = bound.value();
    ASSERT_NE(ev->capabilities().variable("configuration"), nullptr);
    ASSERT_NE(ev->capabilities().variable("joint/through-gate-slide"), nullptr);
    ASSERT_NE(ev->capabilities().quantity("wave.transmission.side"), nullptr);
    EXPECT_EQ(ev->capabilities().requiredConstraints.size(), 2u);  // physical and reachable
    OptimizationProblem p;
    p.id = "route";
    p.name = "Send the sound to the side";
    p.adapterId = coupling::kProgrammableAdapterId;
    p.adapterConfig = configuration;
    p.modelId = "programmable.configuration";
    p.space.variables = {*ev->capabilities().variable("configuration")};
    Objective side;
    side.id = "side";
    side.quantity = "wave.transmission.side";
    side.sense = Sense::Maximize;
    p.objectives = {side};
    for (const RequiredConstraint& r : ev->capabilities().requiredConstraints)
        p.constraints.push_back(r.constraint);
    p.algorithm.algorithm = "sweep";
    p.algorithm.maxEvaluations = 3;
    p.algorithm.parallel = 1;
    ASSERT_TRUE(p.validate()) << p.validate().message();
    auto run = runOptimization(p, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_TRUE(run.value().best.has_value());
    const Candidate& best = run.value().candidates[*run.value().best];
    EXPECT_EQ(std::lround(best.point.values.at("configuration")), 2);  // "redirect"
    // Continuous gate positions: the best opens the side gate and closes the through gate.
    p.space.variables = {*ev->capabilities().variable("joint/through-gate-slide"), *ev->capabilities().variable("joint/side-gate-slide")};
    p.algorithm.pointsPerVariable = 3;
    p.algorithm.maxEvaluations = 9;
    auto gates = runOptimization(p, ev);
    ASSERT_TRUE(gates.ok()) << gates.message();
    ASSERT_TRUE(gates.value().best.has_value());
    const Candidate& open = gates.value().candidates[*gates.value().best];
    EXPECT_NEAR(open.point.values.at("joint/through-gate-slide"), W, 1e-12);
    EXPECT_NEAR(open.point.values.at("joint/side-gate-slide"), 0.0, 1e-12);
    // Promotion: the chosen state becomes the structure's current state in a project.
    auto project = Project::createNew("router");
    ASSERT_TRUE(storeStructure(*project, s).ok());
    ASSERT_TRUE(ev->apply(open.point.values, *project).ok());
    EXPECT_NEAR(structuresOf(*project).value().front().current.joints.at("through-gate-slide"), W, 1e-12);
}
