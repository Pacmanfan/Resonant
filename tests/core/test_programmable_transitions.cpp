// Programmable structures, stage 3 (REQ-CHAT-20261128-135, RES-PGM-015..020): actuators with
// stated limits, transition plans timed from them, the rigid-body mechanics of a transition
// (forces, work, electrical energy) against closed forms, feasibility under the limits, the
// switching effects, a mounted base's transient, and the transition scheduler.
#include "coupling/ProgrammableTransitions.h"
#include "programmable/Actuation.h"
#include "programmable/Configurations.h"
#include "programmable/LoopClosure.h"
#include "programmable/Scheduling.h"
#include "programmable/Serialization.h"
#include "programmable/StructureDesign.h"
#include "programmable/TransitionPlanning.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::programmable;
using nlohmann::json;
namespace pg = resonant::programmable;

namespace {

constexpr double pi = std::numbers::pi;
constexpr double g0 = 9.81;

json linearDrive(double force, double speed, double acceleration)
{
    return {{"maxForce", force}, {"maxSpeed", speed}, {"maxAcceleration", acceleration}, {"efficiency", 0.8},
            {"regeneration", 0.5}, {"holdingPower", 2.0}};
}

// A 2 kg carriage on a 0.1 m guide (1 N of Coulomb friction) driven by a linear actuator
// (50 N, 0.2 m/s, 1 m/s^2, 80 % efficient, half the braking power recovered, 2 W to hold),
// with a latch at each end of the stroke.
Structure carriage(const Vec3& axis = Vec3::UnitX(), double friction = 1.0, double maxForce = 50.0)
{
    Structure s = makeStructure("carriage", "Carriage");
    EXPECT_TRUE(addMechanism(s, {"drive", "Drive", MechanismKind::Actuator, "linear", linearDrive(maxForce, 0.2, 1.0), ""}).ok());
    EXPECT_TRUE(addMechanism(s, {"latches", "Latch solenoids", MechanismKind::Actuator, "switch",
                                 {{"switchTime", 0.05}, {"switchEnergy", 0.2}}, ""})
                    .ok());
    pg::Component frame;
    frame.id = "frame";
    frame.mass.mass = 5.0;
    EXPECT_TRUE(addComponent(s, frame).ok());
    pg::Component cart;
    cart.id = "cart";
    cart.mass.mass = 2.0;
    EXPECT_TRUE(addComponent(s, cart).ok());
    Joint slide;
    slide.id = "slide";
    slide.kind = JointKind::Prismatic;
    slide.parent = "frame";
    slide.child = "cart";
    slide.axis = axis;
    slide.lower = 0.0;
    slide.upper = 0.1;
    slide.friction = friction;
    slide.mechanism = "drive";
    EXPECT_TRUE(addJoint(s, slide).ok());
    for (int end = 0; end < 2; ++end) {
        Connection latch;
        latch.id = end == 0 ? "latch-home" : "latch-out";
        latch.a = "cart";
        latch.b = "frame";
        latch.pointB = axis.normalized() * (0.1 * end);
        latch.states = {{"open", Engagement::Disconnected, 0, 0, 0, "pin withdrawn"}, {"locked", Engagement::Rigid, 0, 0, 0, "pin in"}};
        latch.mechanism = "latches";
        EXPECT_TRUE(addConnection(s, latch).ok());
    }
    return s;
}

ConfigurationState state(const Structure& s, double q, const std::string& locked)
{
    ConfigurationState st = s.current;
    st.joints["slide"] = q;
    st.connections["latch-home"] = locked == "latch-home" ? "locked" : "open";
    st.connections["latch-out"] = locked == "latch-out" ? "locked" : "open";
    return st;
}

}  // namespace

TEST(ProgrammableTransitions, AnActuatorStatesItsLimitsOrIsRefused)
{
    const Mechanism good{"m", "", MechanismKind::Actuator, "linear", linearDrive(50, 0.2, 1), ""};
    auto a = actuatorCharacteristic(good);
    ASSERT_TRUE(a.ok()) << a.message();
    EXPECT_DOUBLE_EQ(a.value().maxForce, 50);
    EXPECT_EQ(a.value().forceUnit(), "N");
    // The command model of Milestone 34: the joint's range, the speed as the rate limit.
    Joint j;
    j.kind = JointKind::Prismatic;
    j.lower = 0;
    j.upper = 0.1;
    const control::ActuatorModel model = commandModel(a.value(), j, 0.0);
    EXPECT_DOUBLE_EQ(model.maximum, 0.1);
    EXPECT_DOUBLE_EQ(model.rateLimit, 0.2);
    EXPECT_TRUE(model.validate().ok());
    json missing = linearDrive(50, 0.2, 1);
    missing.erase("maxAcceleration");
    EXPECT_NE(actuatorCharacteristic({"m", "", MechanismKind::Actuator, "linear", missing, ""}).message().find("states no maxAcceleration"),
              std::string::npos);
    json impossible = linearDrive(50, 0.2, 1);
    impossible["efficiency"] = 1.2;
    EXPECT_FALSE(actuatorCharacteristic({"m", "", MechanismKind::Actuator, "linear", impossible, ""}).ok());
    EXPECT_FALSE(actuatorCharacteristic({"m", "", MechanismKind::Actuator, "piston", json::object(), ""}).ok());
    EXPECT_FALSE(actuatorCharacteristic({"m", "", MechanismKind::Manual, "", json::object(), ""}).ok());
}

TEST(ProgrammableTransitions, APlanIsTimedFromTheActuatorsLimitsAndSequencesItsSwitches)
{
    Structure s = carriage();
    const ConfigurationState home = state(s, 0.0, "latch-home"), out = state(s, 0.1, "latch-out");
    auto plan = planTransition(s, home, out);
    ASSERT_TRUE(plan.ok()) << plan.message();
    const TransitionPlan& p = plan.value();
    // Release the home latch (0.05 s), move 0.1 m at 0.2 m/s with 1 m/s^2 - a trapezoid of
    // 0.1 / 0.2 + 0.2 / 1 = 0.7 s - then lock the far latch (0.05 s).
    ASSERT_EQ(p.releases.size(), 1u);
    EXPECT_EQ(p.releases.front().item, "latch-home");
    ASSERT_EQ(p.engagements.size(), 1u);
    EXPECT_EQ(p.engagements.front().item, "latch-out");
    ASSERT_EQ(p.motions.size(), 1u);
    EXPECT_EQ(p.motions.front().profile, "trapezoidal");
    EXPECT_DOUBLE_EQ(p.motionStart, 0.05);
    EXPECT_NEAR(p.motionEnd - p.motionStart, 0.7, 1e-12);
    EXPECT_NEAR(p.duration, 0.8, 1e-12);
    EXPECT_EQ(p.moving.connections.at("latch-home"), "open");  // released before the motion
    EXPECT_EQ(p.moving.connections.at("latch-out"), "open");   // engaged after it
    EXPECT_NEAR(p.motions.front().at(p.motionStart + 0.35), 0.05, 1e-12);  // the profile's midpoint
    EXPECT_NEAR(p.motions.front().speedAt(p.motionStart + 0.35), 0.2, 1e-12);
    EXPECT_EQ(p.at(0.0).connections.at("latch-home"), "locked");
    EXPECT_EQ(p.at(0.06).connections.at("latch-home"), "open");
    EXPECT_EQ(p.at(p.duration).connections.at("latch-out"), "locked");
    // A short stroke never reaches the speed limit: a triangle of 2 sqrt(d / a).
    auto shortPlan = planTransition(s, state(s, 0.0, ""), state(s, 0.02, ""));
    ASSERT_TRUE(shortPlan.ok());
    EXPECT_EQ(shortPlan.value().motions.front().profile, "triangular");
    EXPECT_NEAR(shortPlan.value().motionEnd, 2 * std::sqrt(0.02), 1e-12);
    // A manual motion is idealized and says so.
    Structure manual = s;
    Joint slide = *manual.joint("slide");
    ASSERT_TRUE(addMechanism(manual, {"hand", "Hand", MechanismKind::Manual, "", json::object(), ""}).ok());
    slide.mechanism = "hand";
    ASSERT_TRUE(replaceJoint(manual, slide).ok());
    auto byHand = planTransition(manual, state(manual, 0.0, ""), state(manual, 0.1, ""));
    ASSERT_TRUE(byHand.ok());
    EXPECT_EQ(byHand.value().motions.front().profile, "linear (idealized: manual)");
    EXPECT_FALSE(byHand.value().idealizations.empty());
    // Simulated, it is kinematic: the path only, no force, work or energy claimed for it.
    auto moved = coupling::simulateTransition(manual, byHand.value());
    ASSERT_TRUE(moved.ok()) << moved.message();
    EXPECT_EQ(moved.value().fidelity.rfind("kinematic", 0), 0u);
    EXPECT_EQ(moved.value().energy.actuatorWork, 0.0);
    EXPECT_EQ(moved.value().energy.electricalInput, 0.0);
    EXPECT_EQ(moved.value().actuators.front().peakForce, 0.0);
    EXPECT_FALSE(moved.value().mount.computed);
}

TEST(ProgrammableTransitions, TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia)
{
    Structure s = carriage();
    auto plan = planTransition(s, state(s, 0.0, ""), state(s, 0.1, ""));
    ASSERT_TRUE(plan.ok());
    coupling::TransitionSettings settings;
    auto r = coupling::simulateTransition(s, plan.value(), settings);
    ASSERT_TRUE(r.ok()) << r.message();
    const coupling::TransitionResult& t = r.value();
    EXPECT_TRUE(t.feasible) << (t.reasons.empty() ? "" : t.reasons.front());
    EXPECT_EQ(t.fidelity, "dynamic (rigid bodies)");
    ASSERT_EQ(t.actuators.size(), 1u);
    const coupling::ActuatorHistory& a = t.actuators.front();
    // m a + F_c = 2 * 1 + 1 = 3 N while accelerating; F_c - m a = -1 N while braking.
    EXPECT_NEAR(a.peakForce, 3.0, 0.01);
    EXPECT_NEAR(a.peakSpeed, 0.2, 1e-6);
    // Net work: the friction over the stroke, F_c d = 0.1 J. Motoring work: (m a + F_c) d1 +
    // F_c d2 = 3 * 0.02 + 0.06 = 0.12 J; braking: (m a - F_c) d1 = 0.02 J.
    EXPECT_NEAR(a.work, 0.1, 0.002);
    EXPECT_NEAR(a.positiveWork, 0.12, 0.002);
    EXPECT_NEAR(-a.negativeWork, 0.02, 0.002);
    EXPECT_NEAR(t.energy.frictionLoss, 0.1, 0.002);
    EXPECT_NEAR(t.energy.kineticChange, 0.0, 1e-9);
    // Electrical: motoring / 0.8 plus 2 W for the 0.7 s, half the braking returned.
    EXPECT_NEAR(a.electricalEnergy, 0.12 / 0.8 + 2.0 * 0.7, 0.01);
    EXPECT_NEAR(a.recovered, 0.5 * 0.02, 0.001);
    EXPECT_NEAR(t.energy.driveLoss, t.energy.electricalInput - t.energy.recovered - t.energy.actuatorWork, 1e-12);
    // The balance closes to the differencing error.
    EXPECT_LT(std::abs(t.energy.residual), 1e-3 * 0.12);
    EXPECT_NEAR(t.completionTime, plan.value().motionEnd, 3 * settings.dt);
}

TEST(ProgrammableTransitions, LiftingWorksAgainstGravityAndAWeakActuatorCannotReachTheTarget)
{
    Structure lift = carriage(Vec3::UnitZ(), 0.0);
    auto plan = planTransition(lift, state(lift, 0.0, ""), state(lift, 0.1, ""));
    ASSERT_TRUE(plan.ok());
    auto r = coupling::simulateTransition(lift, plan.value());
    ASSERT_TRUE(r.ok());
    EXPECT_TRUE(r.value().feasible);
    EXPECT_NEAR(r.value().energy.gravityChange, 2.0 * g0 * 0.1, 1e-9);
    EXPECT_NEAR(r.value().energy.actuatorWork, 2.0 * g0 * 0.1, 2e-3);
    EXPECT_NEAR(r.value().actuators.front().peakForce, 2.0 * (g0 + 1.0), 0.02);
    // 20 N cannot lift 2 kg at 1 m/s^2: the target is unreachable, and the result says why.
    Structure weak = carriage(Vec3::UnitZ(), 0.0, 20.0);
    auto planWeak = planTransition(weak, state(weak, 0.0, ""), state(weak, 0.1, ""));
    ASSERT_TRUE(planWeak.ok());
    auto rw = coupling::simulateTransition(weak, planWeak.value());
    ASSERT_TRUE(rw.ok());
    EXPECT_FALSE(rw.value().feasible);
    ASSERT_FALSE(rw.value().reasons.empty());
    EXPECT_NE(rw.value().reasons.front().find("needs 21.6"), std::string::npos) << rw.value().reasons.front();
    EXPECT_FALSE(coupling::performTransition(weak, rw.value()).ok());
}

TEST(ProgrammableTransitions, ARotaryDriveLiftsAnArmByItsPotentialEnergy)
{
    // A 0.5 kg arm, its centre of mass 0.2 m from a horizontal hinge, swung from horizontal to
    // vertical: work m g L, plus the inertia's kinetic energy, zero at both ends.
    constexpr double m = 0.5, L = 0.2;
    Structure s = makeStructure("arm", "Arm");
    ASSERT_TRUE(addMechanism(s, {"motor", "Motor", MechanismKind::Actuator, "rotary",
                                 {{"maxForce", 5.0}, {"maxSpeed", 2.0}, {"maxAcceleration", 10.0}, {"efficiency", 0.7}}, ""})
                    .ok());
    pg::Component arm;
    arm.id = "arm";
    arm.mass.mass = m;
    arm.mass.centre = Vec3(L, 0, 0);
    arm.mass.inertia = Mat3::Identity() * (m * 0.4 * 0.4 / 12);
    ASSERT_TRUE(addComponent(s, arm).ok());
    Joint hinge;
    hinge.id = "hinge";
    hinge.kind = JointKind::Revolute;
    hinge.parent = kGround;
    hinge.child = "arm";
    hinge.axis = -Vec3::UnitY();  // turning +q lifts the arm's x axis towards +z
    hinge.lower = 0;
    hinge.upper = pi / 2;
    hinge.mechanism = "motor";
    ASSERT_TRUE(addJoint(s, hinge).ok());
    ConfigurationState down = s.current, up = s.current;
    up.joints["hinge"] = pi / 2;
    auto plan = planTransition(s, down, up);
    ASSERT_TRUE(plan.ok());
    auto r = coupling::simulateTransition(s, plan.value());
    ASSERT_TRUE(r.ok());
    EXPECT_TRUE(r.value().feasible) << (r.value().reasons.empty() ? "" : r.value().reasons.front());
    EXPECT_NEAR(r.value().energy.gravityChange, m * g0 * L, 1e-9);
    EXPECT_NEAR(r.value().energy.actuatorWork, m * g0 * L, 2e-3 * m * g0 * L);
    // The torque at the start holds the arm and accelerates it: m g L + (I_c + m L^2) alpha.
    const double inertia = m * 0.4 * 0.4 / 12 + m * L * L;
    EXPECT_NEAR(r.value().actuators.front().peakForce, m * g0 * L + inertia * 10.0, 0.01);
    EXPECT_EQ(r.value().actuators.front().forceUnit, "N m");
}

TEST(ProgrammableTransitions, AFourBarTransitionClosesItsEnergyBalance)
{
    // The crank-rocker of the geometry tests with link masses, in a vertical plane.
    constexpr double a = 0.04, b = 0.12, c = 0.08, d = 0.10, m = 0.1;
    Structure s = makeStructure("four-bar", "Four-bar");
    ASSERT_TRUE(addMechanism(s, {"motor", "Motor", MechanismKind::Actuator, "rotary",
                                 {{"maxForce", 2.0}, {"maxSpeed", 3.0}, {"maxAcceleration", 20.0}, {"efficiency", 0.9}}, ""})
                    .ok());
    for (auto [id, length] : {std::pair<const char*, double>{"crank", a}, {"coupler", b}, {"rocker", c}}) {
        pg::Component link;
        link.id = id;
        link.mass.mass = m;
        link.mass.centre = Vec3(length / 2, 0, 0);
        link.mass.inertia = Mat3::Identity() * (m * length * length / 12);
        ASSERT_TRUE(addComponent(s, link).ok());
    }
    auto hinge = [&](const std::string& id, const std::string& parent, const std::string& child, const Vec3& at, const std::string& mech) {
        Joint j;
        j.id = id;
        j.kind = JointKind::Revolute;
        j.parent = parent;
        j.child = child;
        j.anchor.position = at;
        j.axis = Vec3::UnitZ();
        j.lower = -2 * pi;
        j.upper = 2 * pi;
        j.mechanism = mech;
        return j;
    };
    ASSERT_TRUE(addJoint(s, hinge("crank-hinge", kGround, "crank", Vec3::Zero(), "motor")).ok());
    ASSERT_TRUE(addJoint(s, hinge("coupler-hinge", "crank", "coupler", Vec3(a, 0, 0), "")).ok());
    ASSERT_TRUE(addJoint(s, hinge("rocker-hinge", kGround, "rocker", Vec3(d, 0, 0), "")).ok());
    GeometricConstraint pin;
    pin.id = "pin";
    pin.a = "coupler";
    pin.pointA = Vec3(b, 0, 0);
    pin.b = "rocker";
    pin.pointB = Vec3(c, 0, 0);
    ASSERT_TRUE(addConstraint(s, pin).ok());
    auto solved = [&](double t2, double rocker, double coupler) {
        ConfigurationState st = s.current;
        st.joints["crank-hinge"] = t2;
        st.joints["rocker-hinge"] = rocker;
        st.joints["coupler-hinge"] = coupler;
        auto cl = closeLoops(s, st);
        EXPECT_TRUE(cl.ok() && cl.value().closed);
        return cl.value().state;
    };
    const ConfigurationState from = solved(0.5, 1.6, 0.7), to = solved(1.5, 1.9, 0.0);
    auto plan = planTransition(s, from, to);
    ASSERT_TRUE(plan.ok()) << plan.message();
    coupling::TransitionSettings settings;
    settings.gravity = Vec3(0, -g0, 0);
    auto r = coupling::simulateTransition(s, plan.value(), settings);
    ASSERT_TRUE(r.ok()) << r.message();
    const coupling::TransitionResult& t = r.value();
    EXPECT_TRUE(t.feasible) << (t.reasons.empty() ? "" : t.reasons.front());
    // The potential change from the links' centres, computed independently from the angles.
    auto potential = [&](const ConfigurationState& st) {
        const double t2 = st.joints.at("crank-hinge"), t3 = t2 + st.joints.at("coupler-hinge"), t4 = st.joints.at("rocker-hinge");
        const double crank = 0.5 * a * std::sin(t2), coupler = a * std::sin(t2) + 0.5 * b * std::sin(t3), rocker = 0.5 * c * std::sin(t4);
        return m * g0 * (crank + coupler + rocker);
    };
    const double dV = potential(to) - potential(from);
    EXPECT_NEAR(t.energy.gravityChange, dV, 1e-9);
    EXPECT_NEAR(t.energy.actuatorWork, dV, 2e-3 * std::abs(dV) + 1e-6);
    EXPECT_LT(std::abs(t.energy.residual), 2e-3 * (std::abs(dV) + 1e-6));
}

TEST(ProgrammableTransitions, ALatchedPairCannotBeMovedAndASettledLatchEngagesWithoutImpact)
{
    Structure s = carriage();
    // Moving with the home latch kept locked would tear it: the target keeps it locked too.
    ConfigurationState from = state(s, 0.0, "latch-home"), to = state(s, 0.1, "latch-home");
    to.connections["latch-home"] = "locked";
    auto strained = planTransition(s, from, to);
    ASSERT_TRUE(strained.ok());
    auto rs = coupling::simulateTransition(s, strained.value());
    ASSERT_TRUE(rs.ok());
    EXPECT_FALSE(rs.value().feasible);
    EXPECT_TRUE(std::any_of(rs.value().reasons.begin(), rs.value().reasons.end(),
                            [](const std::string& x) { return x.find("strains latch-home") != std::string::npos; }));
    // The full transition: release, move, engage once settled - no impact, and the stated
    // switching energies.
    ASSERT_TRUE(defineConfiguration(s, {"home", "Home", "", state(s, 0.0, "latch-home"), 0}).ok());
    ASSERT_TRUE(defineConfiguration(s, {"out", "Out", "", state(s, 0.1, "latch-out"), 0}).ok());
    ASSERT_TRUE(restoreConfiguration(s, "home").ok());
    auto plan = planTransition(s, "home", "out");
    ASSERT_TRUE(plan.ok());
    auto r = coupling::simulateTransition(s, plan.value());
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(r.value().feasible) << (r.value().reasons.empty() ? "" : r.value().reasons.front());
    EXPECT_NEAR(r.value().energy.switchingEnergy, 0.4, 1e-12);
    ASSERT_EQ(r.value().switches.size(), 2u);
    EXPECT_LT(r.value().energy.impactLoss, 1e-9);
    ASSERT_TRUE(coupling::performTransition(s, r.value()).ok());
    EXPECT_EQ(s.currentConfiguration, "out");
    EXPECT_EQ(s.transitions.back().fidelity, TransitionFidelity::Dynamic);
    EXPECT_EQ(s.transitions.back().from, "home");
    // The same result cannot be performed again: the structure is no longer at its start.
    EXPECT_FALSE(coupling::performTransition(s, r.value()).ok());
}

TEST(ProgrammableTransitions, ALaggingActuatorDelaysTheEngagementUntilItSettles)
{
    Structure s = carriage();
    Mechanism drive = *s.mechanism("drive");
    drive.parameters["timeConstant"] = 0.02;
    s.mechanisms[0] = drive;
    auto plan = planTransition(s, state(s, 0.0, "latch-home"), state(s, 0.1, "latch-out"));
    ASSERT_TRUE(plan.ok());
    auto r = coupling::simulateTransition(s, plan.value());
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(r.value().feasible) << (r.value().reasons.empty() ? "" : r.value().reasons.front());
    EXPECT_GT(r.value().completionTime, plan.value().motionEnd + 0.05);  // several time constants
    EXPECT_TRUE(std::any_of(r.value().limitations.begin(), r.value().limitations.end(),
                            [](const std::string& x) { return x.find("wait") != std::string::npos; }));
}

TEST(ProgrammableTransitions, AMountedBaseRingsUnderTheDrivesReaction)
{
    Structure s = carriage();
    Connection mount;
    mount.id = "mount";
    mount.a = "frame";
    mount.b = kGround;
    mount.states = {{"rubber", Engagement::Compliant, 5e4, 0, 0, "rubber mounts"}};
    ASSERT_TRUE(addConnection(s, mount).ok());
    auto plan = planTransition(s, state(s, 0.0, ""), state(s, 0.1, ""));
    ASSERT_TRUE(plan.ok());
    auto r = coupling::simulateTransition(s, plan.value());
    ASSERT_TRUE(r.ok());
    const coupling::MountTransient& mt = r.value().mount;
    ASSERT_TRUE(mt.computed) << mt.note;
    EXPECT_EQ(mt.base, "frame");
    // The reaction steps by (m a + F_c) = 3 N: the 5 kg base on 50 kN/m deflects by about
    // F / k (static) and at most twice that (an undamped step response).
    EXPECT_GT(mt.peakDisplacement, 0.5 * 3.0 / 5e4);
    EXPECT_LT(mt.peakDisplacement, 2.2 * 3.0 / 5e4);
    EXPECT_GT(mt.residualEnergy, 0.0);  // undamped mounts keep ringing after the move
}

TEST(ProgrammableTransitions, TheSchedulerFiresOnSignalsCommandsAndTimeWithinItsLimits)
{
    Structure s = carriage();
    ASSERT_TRUE(defineConfiguration(s, {"home", "Home", "", state(s, 0.0, "latch-home"), 0}).ok());
    ASSERT_TRUE(defineConfiguration(s, {"out", "Out", "", state(s, 0.1, "latch-out"), 0}).ok());
    std::vector<ScheduledTransition> rules;
    ScheduledTransition onResonance;
    onResonance.id = "track";
    onResonance.from = "home";
    onResonance.to = "out";
    onResonance.trigger.kind = TriggerKind::Signal;
    onResonance.trigger.signal = "frequency";
    onResonance.trigger.comparison = "inside";
    onResonance.trigger.threshold = 900;
    onResonance.trigger.upper = 1100;
    onResonance.trigger.holdFor = 0.1;
    rules.push_back(onResonance);
    ScheduledTransition reset;
    reset.id = "reset";
    reset.from = "out";
    reset.to = "home";
    reset.trigger.kind = TriggerKind::Command;
    reset.trigger.command = "reset";
    rules.push_back(reset);
    SignalRecord record;
    for (int k = 0; k <= 200; ++k) {
        record.time.push_back(0.05 * k);
        record.values["frequency"].push_back(k * 0.05 < 2.0 ? 800.0 : 1000.0);
    }
    record.commands.push_back({3.0, "reset"});
    record.safety.push_back({8.0, control::SafetyState::Fault});
    SchedulerSettings settings;
    settings.minimumDwell = 1.0;
    settings.fallback = "home";
    auto model = [](const std::string&, const std::string&) -> Result<double> { return 0.8; };
    const ScheduleRun run = runSchedule(s, "home", rules, record, model, settings);
    ASSERT_GE(run.events.size(), 3u);
    // The estimate enters the band at 2.0 s and holds for 0.1 s - but the minimum dwell holds
    // the structure in its starting configuration until 1.0 s, long past.
    EXPECT_EQ(run.events[0].transition, "track");
    EXPECT_TRUE(run.events[0].executed);
    EXPECT_NEAR(run.events[0].time, 2.1, 1e-9);
    // The reset command at 3.0 s, after arriving at 2.9 s - refused for the minimum dwell.
    EXPECT_EQ(run.events[1].transition, "reset");
    EXPECT_FALSE(run.events[1].executed);
    EXPECT_NE(run.events[1].reason.find("minimum dwell"), std::string::npos);
    // The fault at 8 s sends the structure to its fallback and holds the rest.
    bool fellBack = false, heldAfterFault = false;
    for (const ScheduleEvent& e : run.events) {
        fellBack = fellBack || (e.transition == "fallback" && e.executed && e.time >= 8.0);
        heldAfterFault = heldAfterFault || (e.time >= 8.0 && e.reason.find("held: the safety monitor") != std::string::npos);
    }
    EXPECT_TRUE(fellBack);
    EXPECT_TRUE(heldAfterFault);
    // A transition the mechanics refuse is not started, and the refusal is recorded once.
    auto refuse = [](const std::string&, const std::string&) -> Result<double> {
        return Result<double>::failure("the drive cannot reach the target");
    };
    SignalRecord quiet = record;
    quiet.safety.clear();
    const ScheduleRun refused = runSchedule(s, "home", {onResonance}, quiet, refuse, {});
    ASSERT_EQ(refused.events.size(), 1u);
    EXPECT_FALSE(refused.events.front().executed);
    EXPECT_EQ(refused.timeline.size(), 1u);  // it never left home
}

TEST(ProgrammableTransitions, AVersionTwoDocumentGainsJointFriction)
{
    Structure s = carriage();
    json doc = toJson(s);
    doc["schemaVersion"] = 2;
    for (json& j : doc["joints"]) {
        j.erase("friction");
        j.erase("damping");
    }
    auto back = structureFromJson(doc);
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(back.value().joints.front().friction, 0.0);
    auto again = structureFromJson(toJson(s));
    ASSERT_TRUE(again.ok());
    EXPECT_EQ(again.value().joints.front().friction, 1.0);
}
