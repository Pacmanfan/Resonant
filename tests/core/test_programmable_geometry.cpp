// Programmable structures, stage 2 (REQ-CHAT-20261128-134, RES-PGM-009..014): constraints
// that close kinematic loops (against the Freudenstein and slider-crank closed forms),
// interference by exact convex distances (against closed forms and a separating-axis test),
// paths checked at samples and between them, configuration validity, the connectivity graph,
// connection switching and reconfigurable resonator networks.
#include "coupling/ProgrammableNetworks.h"
#include "programmable/ConfigurationCheck.h"
#include "programmable/Configurations.h"
#include "programmable/Connectivity.h"
#include "programmable/Interference.h"
#include "programmable/LoopClosure.h"
#include "programmable/Serialization.h"
#include "programmable/StructureDesign.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace resonant;
using namespace resonant::programmable;
using nlohmann::json;
namespace pg = resonant::programmable;

namespace {

constexpr double pi = std::numbers::pi;

Mat4 placed(const Vec3& position, const Vec3& rotation = Vec3::Zero())
{
    Transform t;
    t.position = position;
    t.rotation = rotation;
    return t.matrix();
}

Shape box(double x, double y, double z) { return {ShapeKind::Box, Vec3(x, y, z), 0, 0}; }
Shape sphere(double r) { return {ShapeKind::Sphere, Vec3::Zero(), r, 0}; }
Shape capsule(double r, double length) { return {ShapeKind::Capsule, Vec3::Zero(), r, length}; }
Shape cylinder(double r, double length) { return {ShapeKind::Cylinder, Vec3::Zero(), r, length}; }

pg::Component part(const std::string& id, Shape shape = {}, double mass = 0.0)
{
    pg::Component c;
    c.id = id;
    c.shape = shape;
    c.mass.mass = mass;
    return c;
}

Joint revolute(const std::string& id, const std::string& parent, const std::string& child, const Vec3& at, const std::string& mechanism)
{
    Joint j;
    j.id = id;
    j.kind = JointKind::Revolute;
    j.parent = parent;
    j.child = child;
    j.anchor.position = at;
    j.axis = Vec3::UnitZ();
    j.lower = -2 * pi;
    j.upper = 2 * pi;
    j.mechanism = mechanism;
    return j;
}

// A crank-rocker four-bar: ground pivots 10 cm apart, a 4 cm crank driven by a motor, a 12 cm
// coupler and an 8 cm rocker on passive hinges, closed by a pin between coupler and rocker.
constexpr double kA = 0.04, kB = 0.12, kC = 0.08, kD = 0.10;

Structure fourBar()
{
    Structure s = makeStructure("four-bar", "Four-bar linkage");
    EXPECT_TRUE(addMechanism(s, {"motor", "Crank motor", MechanismKind::Actuator, "rotary", json::object(), ""}).ok());
    for (const char* id : {"crank", "coupler", "rocker"})
        EXPECT_TRUE(addComponent(s, part(id)).ok());
    EXPECT_TRUE(addJoint(s, revolute("crank-hinge", kGround, "crank", Vec3::Zero(), "motor")).ok());
    EXPECT_TRUE(addJoint(s, revolute("coupler-hinge", "crank", "coupler", Vec3(kA, 0, 0), "")).ok());
    EXPECT_TRUE(addJoint(s, revolute("rocker-hinge", kGround, "rocker", Vec3(kD, 0, 0), "")).ok());
    GeometricConstraint pin;
    pin.id = "pin";
    pin.kind = ConstraintKind::Coincident;
    pin.a = "coupler";
    pin.pointA = Vec3(kB, 0, 0);
    pin.b = "rocker";
    pin.pointB = Vec3(kC, 0, 0);
    pin.meaning = "the pin joining coupler and rocker";
    EXPECT_TRUE(addConstraint(s, pin).ok());
    return s;
}

// The rocker angle by the Freudenstein equation K1 cos t4 - K2 cos t2 + K3 = cos(t2 - t4), both
// assembly branches.
std::pair<double, double> freudenstein(double t2)
{
    const double K1 = kD / kA, K2 = kD / kC, K3 = (kA * kA - kB * kB + kC * kC + kD * kD) / (2 * kA * kC);
    const double A = std::cos(t2) - K1 - K2 * std::cos(t2) + K3;
    const double B = -2 * std::sin(t2);
    const double C = K1 - (K2 + 1) * std::cos(t2) + K3;
    const double root = std::sqrt(B * B - 4 * A * C);
    return {2 * std::atan2(-B - root, 2 * A), 2 * std::atan2(-B + root, 2 * A)};
}

double wrap(double a) { return std::remainder(a, 2 * pi); }

// The separating-axis test for two boxes (Gottschalk): an independent intersection reference.
bool satIntersect(const Vec3& ha, const Mat4& pa, const Vec3& hb, const Mat4& pb)
{
    const Mat3 A = pa.topLeftCorner<3, 3>(), B = pb.topLeftCorner<3, 3>();
    const Vec3 t = pb.topRightCorner<3, 1>() - pa.topRightCorner<3, 1>();
    std::vector<Vec3> axes;
    for (int i = 0; i < 3; ++i) {
        axes.push_back(A.col(i));
        axes.push_back(B.col(i));
        for (int k = 0; k < 3; ++k)
            axes.push_back(A.col(i).cross(B.col(k)));
    }
    for (const Vec3& axis : axes) {
        if (axis.norm() < 1e-9)
            continue;
        const Vec3 u = axis.normalized();
        double ra = 0, rb = 0;
        for (int i = 0; i < 3; ++i) {
            ra += ha(i) * std::abs(A.col(i).dot(u));
            rb += hb(i) * std::abs(B.col(i).dot(u));
        }
        if (std::abs(t.dot(u)) > ra + rb)
            return false;
    }
    return true;
}

// A sphere slider on a driven prismatic joint along x past a fixed block.
Structure sliderPastBlock()
{
    Structure s = makeStructure("slider", "Slider past a block");
    EXPECT_TRUE(addMechanism(s, {"drive", "Drive", MechanismKind::Actuator, "linear", json::object(), ""}).ok());
    pg::Component block = part("block", box(0.01, 0.01, 0.01));
    block.frame.position = Vec3(0.05, 0, 0);
    EXPECT_TRUE(addComponent(s, block).ok());
    EXPECT_TRUE(addComponent(s, part("ball", sphere(0.005), 0.01)).ok());
    Joint slide;
    slide.id = "slide";
    slide.kind = JointKind::Prismatic;
    slide.parent = kGround;
    slide.child = "ball";
    slide.axis = Vec3::UnitX();
    slide.lower = -0.2;
    slide.upper = 0.2;
    slide.mechanism = "drive";
    EXPECT_TRUE(addJoint(s, slide).ok());
    return s;
}

ConfigurationState at(const Structure& s, const std::string& joint, double q)
{
    ConfigurationState st = s.current;
    st.joints[joint] = q;
    return st;
}

}  // namespace

TEST(ProgrammableGeometry, ConvexDistancesAgreeWithClosedForms)
{
    // Spheres: centre distance minus the radii.
    EXPECT_NEAR(shapeDistance(sphere(0.1), placed({0, 0, 0}), sphere(0.2), placed({1, 0.5, 0})).distance, std::hypot(1.0, 0.5) - 0.3, 1e-12);
    // Axis-aligned boxes: the gap between the faces.
    EXPECT_NEAR(shapeDistance(box(0.1, 0.2, 0.3), placed({0, 0, 0}), box(0.1, 0.1, 0.1), placed({0.5, 0, 0})).distance, 0.3, 1e-12);
    // Box and sphere: the centre clamped to the box.
    const Vec3 c(0.4, 0.5, 0.0);
    const Vec3 nearest(0.1, 0.2, 0.0);
    EXPECT_NEAR(shapeDistance(box(0.1, 0.2, 0.3), placed({0, 0, 0}), sphere(0.05), placed(c)).distance, (c - nearest).norm() - 0.05, 1e-10);
    // Capsules: crossing segments 0.3 apart, parallel segments 0.2 apart, collinear with a 0.05 gap.
    EXPECT_NEAR(shapeDistance(capsule(0.02, 1.0), placed({0, 0, 0}), capsule(0.03, 1.0), placed({0, 0, 0.3}, {0, 0, pi / 2})).distance,
                0.3 - 0.05, 1e-10);
    EXPECT_NEAR(shapeDistance(capsule(0.02, 1.0), placed({0, 0, 0}), capsule(0.03, 0.5), placed({0.2, 0.2, 0})).distance, 0.2 - 0.05, 1e-10);
    EXPECT_NEAR(shapeDistance(capsule(0.02, 1.0), placed({0, 0, 0}), capsule(0.03, 1.0), placed({1.15, 0, 0})).distance, 0.15 - 0.05, 1e-10);
    // A cylinder lying above a box, and one end-on to it.
    EXPECT_NEAR(shapeDistance(cylinder(0.05, 0.4), placed({0, 0, 0.3}), box(0.2, 0.2, 0.1), placed({0, 0, 0})).distance, 0.3 - 0.05 - 0.1, 1e-7);
    EXPECT_NEAR(shapeDistance(cylinder(0.05, 0.4), placed({0.6, 0, 0}), box(0.2, 0.2, 0.1), placed({0, 0, 0})).distance, 0.6 - 0.2 - 0.2, 1e-7);
    // Overlaps are intersections with distance 0.
    const ShapeDistance overlap = shapeDistance(box(0.1, 0.1, 0.1), placed({0, 0, 0}), sphere(0.1), placed({0.15, 0, 0}));
    EXPECT_TRUE(overlap.intersecting);
    EXPECT_EQ(overlap.distance, 0.0);
    // The closest points are on the shapes and as far apart as the distance.
    const ShapeDistance apart = shapeDistance(box(0.1, 0.1, 0.1), placed({0, 0, 0}), sphere(0.1), placed({0.5, 0.3, 0}));
    EXPECT_NEAR((apart.pointA - apart.pointB).norm(), apart.distance, 1e-10);
}

TEST(ProgrammableGeometry, BoxIntersectionsAgreeWithTheSeparatingAxisTest)
{
    std::mt19937 rng(20261129);
    std::uniform_real_distribution<double> u(-1.0, 1.0), h(0.05, 0.3);
    int agree = 0, intersecting = 0;
    for (int i = 0; i < 400; ++i) {
        const Vec3 ha(h(rng), h(rng), h(rng)), hb(h(rng), h(rng), h(rng));
        const Mat4 pa = placed({0.3 * u(rng), 0.3 * u(rng), 0.3 * u(rng)}, {pi * u(rng), pi * u(rng), pi * u(rng)});
        const Mat4 pb = placed({0.3 * u(rng), 0.3 * u(rng), 0.3 * u(rng)}, {pi * u(rng), pi * u(rng), pi * u(rng)});
        const bool sat = satIntersect(ha, pa, hb, pb);
        const ShapeDistance d = shapeDistance(box(ha.x(), ha.y(), ha.z()), pa, box(hb.x(), hb.y(), hb.z()), pb);
        agree += (sat == d.intersecting);
        intersecting += sat;
        if (!d.intersecting) {  // a separating distance is the distance of two points on the boxes
            EXPECT_NEAR((d.pointA - d.pointB).norm(), d.distance, 1e-9);
        }
    }
    EXPECT_EQ(agree, 400);
    EXPECT_GT(intersecting, 50);  // both outcomes are exercised
    EXPECT_LT(intersecting, 350);
}

TEST(ProgrammableGeometry, AFourBarLinkageClosesAsTheFreudensteinEquationPredicts)
{
    Structure s = fourBar();
    for (double t2 : {0.3, 1.2, 2.5, 4.0}) {
        const auto [open, crossed] = freudenstein(t2);
        // A guess near the open branch: the coupler's direction from the crank tip to the rocker tip.
        const Vec3 tip(kA * std::cos(t2), kA * std::sin(t2), 0), end(kD + kC * std::cos(open), kC * std::sin(open), 0);
        ConfigurationState guess = at(s, "crank-hinge", t2);
        guess.joints["rocker-hinge"] = open + 0.05;
        guess.joints["coupler-hinge"] = std::atan2(end.y() - tip.y(), end.x() - tip.x()) - t2 - 0.05;
        auto closure = closeLoops(s, guess);
        ASSERT_TRUE(closure.ok()) << closure.message();
        const Closure& c = closure.value();
        EXPECT_TRUE(c.closed) << c.message;
        EXPECT_LT(c.residual, 1e-9);
        EXPECT_NEAR(wrap(c.state.joints.at("rocker-hinge") - open), 0.0, 1e-7) << "t2 = " << t2;
        EXPECT_GT(std::abs(wrap(open - crossed)), 1e-3);
        // The planar loop: two passive angles, three equations of which one (z) is implied.
        EXPECT_EQ(c.unknowns, 2);
        EXPECT_EQ(c.equations, 3);
        EXPECT_EQ(c.rank, 2);
        EXPECT_EQ(c.mobility, 0);
        EXPECT_EQ(c.redundant, 1);
        // The solved state is a configuration: the pin holds.
        EXPECT_TRUE(checkConfiguration(s, c.state).valid) << checkConfiguration(s, c.state).summary();
    }
    // Without the crank driven the loop keeps one free motion.
    Structure free = s;
    free.joints[0].mechanism.clear();
    auto c = closeLoops(free, at(free, "crank-hinge", 1.0));
    ASSERT_TRUE(c.ok());
    EXPECT_EQ(c.value().mobility, 1);
}

TEST(ProgrammableGeometry, ASliderCrankClosesOnItsClosedFormAndALoopOutsideItsLimitsIsReported)
{
    constexpr double a = 0.03, b = 0.10;
    Structure s = makeStructure("slider-crank", "Slider-crank");
    ASSERT_TRUE(addMechanism(s, {"motor", "Motor", MechanismKind::Actuator, "rotary", json::object(), ""}).ok());
    for (const char* id : {"crank", "rod", "slider"})
        ASSERT_TRUE(addComponent(s, part(id)).ok());
    ASSERT_TRUE(addJoint(s, revolute("crank-hinge", kGround, "crank", Vec3::Zero(), "motor")).ok());
    ASSERT_TRUE(addJoint(s, revolute("rod-hinge", "crank", "rod", Vec3(a, 0, 0), "")).ok());
    Joint guide;
    guide.id = "guide";
    guide.kind = JointKind::Prismatic;
    guide.parent = kGround;
    guide.child = "slider";
    guide.axis = Vec3::UnitX();
    guide.lower = 0.0;
    guide.upper = 0.2;
    ASSERT_TRUE(addJoint(s, guide).ok());
    GeometricConstraint pin;
    pin.id = "wrist-pin";
    pin.a = "rod";
    pin.pointA = Vec3(b, 0, 0);
    pin.b = "slider";
    ASSERT_TRUE(addConstraint(s, pin).ok());
    for (double t : {0.0, 0.7, 2.0, 3.5}) {
        ConfigurationState guess = at(s, "crank-hinge", t);
        guess.joints["guide"] = 0.1;
        guess.joints["rod-hinge"] = -t;
        auto c = closeLoops(s, guess);
        ASSERT_TRUE(c.ok());
        ASSERT_TRUE(c.value().closed) << c.value().message;
        const double x = a * std::cos(t) + std::sqrt(b * b - a * a * std::sin(t) * std::sin(t));
        EXPECT_NEAR(c.value().state.joints.at("guide"), x, 1e-9) << "t = " << t;
    }
    // A guide too short for the slider's travel: the loop cannot close, and says so.
    Joint shortGuide = *s.joint("guide");
    shortGuide.upper = 0.05;
    ASSERT_TRUE(replaceJoint(s, shortGuide).ok());
    ConfigurationState guess = at(s, "crank-hinge", 0.0);
    guess.joints["guide"] = 0.04;
    auto c = closeLoops(s, guess);
    ASSERT_TRUE(c.ok());
    EXPECT_FALSE(c.value().closed);
    EXPECT_NE(c.value().message.find("do not close within the joint limits"), std::string::npos);
    EXPECT_FALSE(checkConfiguration(s, c.value().state).valid);
}

TEST(ProgrammableGeometry, DistanceAngleSliderAndContactConstraintsAreEvaluatedAsStated)
{
    Structure s = makeStructure("constraints", "Constraints");
    ASSERT_TRUE(addMechanism(s, {"hand", "Hand", MechanismKind::Manual, "", json::object(), ""}).ok());
    pg::Component a = part("a"), b = part("b");
    b.frame.position = Vec3(0.3, 0.4, 0);
    b.frame.rotation = Vec3(0, 0, pi / 3);
    ASSERT_TRUE(addComponent(s, a).ok());
    ASSERT_TRUE(addComponent(s, b).ok());
    GeometricConstraint d;
    d.id = "distance";
    d.kind = ConstraintKind::Distance;
    d.a = "a";
    d.b = "b";
    d.value = 0.5;
    ASSERT_TRUE(addConstraint(s, d).ok());
    GeometricConstraint angle;
    angle.id = "angle";
    angle.kind = ConstraintKind::Angle;
    angle.a = "a";
    angle.b = "b";
    angle.value = pi / 3;
    ASSERT_TRUE(addConstraint(s, angle).ok());
    GeometricConstraint line;
    line.id = "line";
    line.kind = ConstraintKind::PointOnLine;
    line.a = "b";
    line.b = kGround;
    line.axisB = Vec3(3, 4, 0);  // b's origin lies on the line through the origin along (3, 4, 0)
    ASSERT_TRUE(addConstraint(s, line).ok());
    GeometricConstraint contact;
    contact.id = "contact";
    contact.kind = ConstraintKind::Contact;
    contact.a = "b";
    contact.b = kGround;
    contact.axisB = Vec3::UnitY();
    contact.value = 0.5;  // b must stay 0.5 m above the plane y = 0: it is 0.4 m, so 0.1 m short
    ASSERT_TRUE(addConstraint(s, contact).ok());
    auto r = constraintResiduals(s, s.current);
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(r.value().size(), 4u);
    EXPECT_TRUE(r.value()[0].satisfied);  // |(0.3, 0.4)| = 0.5
    EXPECT_TRUE(r.value()[1].satisfied);  // x axes turned by pi/3
    EXPECT_TRUE(r.value()[2].satisfied);
    EXPECT_FALSE(r.value()[3].satisfied);
    EXPECT_NEAR(r.value()[3].value, -0.1, 1e-12);
    // A distance of zero is a coincidence, not a distance; an angle is between 0 and pi.
    GeometricConstraint zero = d;
    zero.id = "zero";
    zero.value = 0;
    EXPECT_FALSE(addConstraint(s, zero).ok());
    GeometricConstraint wide = angle;
    wide.id = "wide";
    wide.value = 4.0;
    EXPECT_FALSE(addConstraint(s, wide).ok());
    // A component used by a constraint is not removed.
    EXPECT_NE(removeItem(s, "a").message().find("used by distance"), std::string::npos);
}

TEST(ProgrammableGeometry, ImpossibleConfigurationsAreRefused)
{
    Structure s = sliderPastBlock();
    // The ball inside the block.
    EXPECT_FALSE(checkConfiguration(s, at(s, "slide", 0.05)).valid);
    EXPECT_NE(setCurrentState(s, at(s, "slide", 0.05)).message().find("block intersects ball"), std::string::npos);
    EXPECT_FALSE(defineConfiguration(s, {"inside", "Inside", "", at(s, "slide", 0.05), 0}).ok());
    ASSERT_TRUE(defineConfiguration(s, {"left", "Left", "", at(s, "slide", -0.1), 0}).ok());
    // A clearance makes a close pass a violation.
    CheckSettings tight;
    tight.interference.clearance = 0.05;
    const ConfigurationCheck close = checkConfiguration(s, at(s, "slide", 0.0), tight);
    EXPECT_FALSE(close.valid);
    ASSERT_EQ(close.interference.tooClose.size(), 1u);
    EXPECT_NEAR(close.interference.tooClose.front().distance, 0.04 - 0.005, 1e-10);
    // The envelope.
    ASSERT_TRUE(setEnvelope(s, Envelope{Vec3(-0.15, -0.1, -0.1), Vec3(0.15, 0.1, 0.1)}).ok());
    const ConfigurationCheck out = checkConfiguration(s, at(s, "slide", 0.18));
    EXPECT_FALSE(out.valid);
    EXPECT_EQ(out.interference.outside, std::vector<std::string>{"ball"});
    // Allowing the pair to touch (a ball designed to run in the block's groove).
    ASSERT_TRUE(addAllowance(s, {"ball", "block", "the ball runs in the block's groove"}).ok());
    EXPECT_TRUE(checkConfiguration(s, at(s, "slide", 0.05)).valid);

    // A latch can only be engaged with its pin in its hole; a contact only when touching.
    Structure g = makeStructure("latch", "Latch");
    ASSERT_TRUE(addMechanism(g, {"solenoid", "Solenoid", MechanismKind::Actuator, "solenoid", json::object(), ""}).ok());
    ASSERT_TRUE(addMechanism(g, {"drive", "Drive", MechanismKind::Actuator, "linear", json::object(), ""}).ok());
    ASSERT_TRUE(addComponent(g, part("frame")).ok());
    ASSERT_TRUE(addComponent(g, part("gate")).ok());
    Joint slide;
    slide.id = "slide";
    slide.kind = JointKind::Prismatic;
    slide.parent = "frame";
    slide.child = "gate";
    slide.axis = Vec3::UnitY();
    slide.upper = 0.1;
    slide.mechanism = "drive";
    ASSERT_TRUE(addJoint(g, slide).ok());
    Connection latch;
    latch.id = "latch";
    latch.a = "gate";
    latch.b = "frame";
    latch.pointB = Vec3(0, 0.1, 0);
    latch.states = {{"open", Engagement::Disconnected, 0, 0, 0, ""}, {"locked", Engagement::Rigid, 0, 0, 0, ""},
                    {"resting", Engagement::Contact, 0, 0, 0, ""}};
    latch.mechanism = "solenoid";
    ASSERT_TRUE(addConnection(g, latch).ok());
    ConfigurationState locked = at(g, "slide", 0.06);
    locked.connections["latch"] = "locked";
    const ConfigurationCheck misaligned = checkConfiguration(g, locked);
    EXPECT_FALSE(misaligned.valid);
    EXPECT_NE(misaligned.summary().find("cannot be engaged: its attachment points are 0.04 m apart"), std::string::npos);
    locked.joints["slide"] = 0.1;
    EXPECT_TRUE(checkConfiguration(g, locked).valid) << checkConfiguration(g, locked).summary();
    ConfigurationState resting = at(g, "slide", 0.09);
    resting.connections["latch"] = "resting";
    EXPECT_NE(checkConfiguration(g, resting).summary().find("declared in contact"), std::string::npos);
}

TEST(ProgrammableGeometry, APathIsCheckedBetweenItsSamplesNotOnlyAtThem)
{
    const Structure s = sliderPastBlock();
    // The ball runs from one side of the block to the other: both ends are free, the way through
    // is not.
    const std::vector<ConfigurationState> through{at(s, "slide", -0.1), at(s, "slide", 0.2)};
    InterferenceSettings discrete;
    discrete.continuous = false;
    discrete.samplesPerSegment = 1;
    const PathCheck blind = checkPath(s, through, discrete);
    EXPECT_TRUE(blind.valid);  // the discrete check sees only the two ends...
    EXPECT_FALSE(blind.certified);
    ASSERT_FALSE(blind.limitations.empty());
    EXPECT_NE(blind.limitations.front().find("can be missed"), std::string::npos);  // ...and says so
    InterferenceSettings continuous;
    continuous.samplesPerSegment = 1;
    const PathCheck seen = checkPath(s, through, continuous);
    EXPECT_FALSE(seen.valid);
    EXPECT_TRUE(std::any_of(seen.violations.begin(), seen.violations.end(),
                            [](const PathViolation& v) { return v.kind == "intersection" && v.s > 0.4 && v.s < 0.6; }));
    // A path that stays clear is certified between its samples.
    const PathCheck clear = checkPath(s, {at(s, "slide", -0.2), at(s, "slide", 0.02)}, continuous);
    EXPECT_TRUE(clear.valid);
    EXPECT_TRUE(clear.certified);
    EXPECT_NEAR(clear.minimumDistance.at("ball|block"), 0.04 - 0.02 - 0.005, 1e-9);
    // A step outside the joint limits is a violation of the path.
    ConfigurationState beyond = at(s, "slide", 0.0);
    beyond.joints["slide"] = 0.3;
    EXPECT_FALSE(checkPath(s, {at(s, "slide", -0.1), beyond}, continuous).valid);
}

TEST(ProgrammableGeometry, AFourBarPathFollowsItsBranchAndCannotJumpToTheOther)
{
    const Structure s = fourBar();
    auto solved = [&](double t2, double rocker) {
        ConfigurationState g = at(s, "crank-hinge", t2);
        g.joints["rocker-hinge"] = rocker;
        auto c = closeLoops(s, g);
        EXPECT_TRUE(c.ok() && c.value().closed);
        return c.value().state;
    };
    const ConfigurationState from = solved(0.5, freudenstein(0.5).first);
    const ConfigurationState to = solved(1.5, freudenstein(1.5).first);
    InterferenceSettings settings;
    const PathCheck ok = checkPath(s, {from, to}, settings);
    EXPECT_TRUE(ok.valid) << (ok.violations.empty() ? "" : ok.violations.front().message);
    // The target in the crossed assembly mode is not reachable by turning the crank.
    const ConfigurationState crossed = solved(1.5, freudenstein(1.5).second);
    const PathCheck jump = checkPath(s, {from, crossed}, settings);
    EXPECT_FALSE(jump.valid);
    EXPECT_TRUE(std::any_of(jump.violations.begin(), jump.violations.end(),
                            [](const PathViolation& v) { return v.message.find("another assembly mode") != std::string::npos; }));
}

TEST(ProgrammableGeometry, TheConnectivityGraphFollowsTheConnectionStates)
{
    Structure s = makeStructure("graph", "Graph");
    ASSERT_TRUE(addMechanism(s, {"latch", "Latch", MechanismKind::Actuator, "solenoid", json::object(), ""}).ok());
    ASSERT_TRUE(addMechanism(s, {"motor", "Motor", MechanismKind::Actuator, "rotary", json::object(), ""}).ok());
    for (const char* id : {"base", "arm", "mass1", "mass2", "mass3"})
        ASSERT_TRUE(addComponent(s, part(id, {}, 0.1)).ok());
    Joint fixed;
    fixed.id = "base-mount";
    fixed.parent = kGround;
    fixed.child = "base";
    ASSERT_TRUE(addJoint(s, fixed).ok());
    ASSERT_TRUE(addJoint(s, revolute("arm-hinge", "base", "arm", Vec3::Zero(), "motor")).ok());
    const std::vector<ConnectionState> switchable{{"open", Engagement::Disconnected, 0, 0, 0, ""}, {"locked", Engagement::Rigid, 0, 0, 0, ""}};
    Connection hold;
    hold.id = "hold";
    hold.a = "arm";
    hold.b = "mass1";
    hold.states = switchable;
    hold.mechanism = "latch";
    ASSERT_TRUE(addConnection(s, hold).ok());
    Connection spring;
    spring.id = "spring";
    spring.a = "mass1";
    spring.b = "mass2";
    spring.states = {{"on", Engagement::Compliant, 500, 0, 0, ""}};
    ASSERT_TRUE(addConnection(s, spring).ok());
    Connection brace;
    brace.id = "brace";
    brace.a = "arm";
    brace.b = kGround;
    brace.states = switchable;
    brace.mechanism = "latch";
    ASSERT_TRUE(addConnection(s, brace).ok());

    auto open = connectivity(s, s.current);
    ASSERT_TRUE(open.ok());
    const TopologyMetrics m0 = analyzeTopology(open.value());
    EXPECT_EQ(m0.nodes, 6);
    EXPECT_EQ(m0.edges, 3);
    EXPECT_EQ(m0.connectedComponents, 3);
    EXPECT_EQ(m0.detachedFromGround, (std::vector<std::string>{"mass1", "mass2", "mass3"}));
    EXPECT_EQ(m0.independentLoops, 0);
    EXPECT_TRUE(pathBetween(open.value(), kGround, "mass2").empty());

    ConfigurationState engaged = s.current;
    engaged.connections["hold"] = "locked";
    engaged.connections["brace"] = "locked";
    auto closed = connectivity(s, engaged);
    ASSERT_TRUE(closed.ok());
    const TopologyMetrics m1 = analyzeTopology(closed.value());
    EXPECT_EQ(m1.edges, 5);
    EXPECT_EQ(m1.connectedComponents, 2);
    EXPECT_EQ(m1.detachedFromGround, std::vector<std::string>{"mass3"});
    EXPECT_EQ(m1.independentLoops, 1);  // ground - base - arm - ground through the brace
    std::vector<std::string> bridges = m1.bridges;
    std::sort(bridges.begin(), bridges.end());
    EXPECT_EQ(bridges, (std::vector<std::string>{"hold", "spring"}));
    EXPECT_EQ(m1.degree.at("arm"), 3);
    EXPECT_EQ(pathBetween(closed.value(), kGround, "mass2"), (std::vector<std::string>{"brace", "hold", "spring"}));
    EXPECT_EQ(edgeDisjointPaths(closed.value(), kGround, "arm"), 2);
    EXPECT_EQ(edgeDisjointPaths(open.value(), kGround, "arm"), 1);
    // The bonded set: what moves as one body.
    const TopologyMetrics bonded = analyzeTopology(closed.value(), EdgeSet::Bonded);
    EXPECT_TRUE(std::find(bonded.groups.begin(), bonded.groups.end(),
                          std::vector<std::string>{"arm", "base", "ground", "mass1"}) != bonded.groups.end());
    const TopologyChange change = compareTopology(open.value(), closed.value());
    EXPECT_EQ(change.activated, (std::vector<std::string>{"hold", "brace"}));
    EXPECT_EQ(change.newlyAttached, (std::vector<std::string>{"mass1", "mass2"}));
    EXPECT_EQ(change.componentsBefore, 3);
    EXPECT_EQ(change.componentsAfter, 2);
}

TEST(ProgrammableGeometry, AlgebraicConnectivityOfAChainIsThePathGraphsClosedForm)
{
    Structure s = makeStructure("chain", "Chain");
    std::string previous = kGround;
    for (int i = 0; i < 4; ++i) {
        const std::string id = "m" + std::to_string(i);
        ASSERT_TRUE(addComponent(s, part(id, {}, 1.0)).ok());
        Connection c;
        c.id = "k" + std::to_string(i);
        c.a = previous;
        c.b = id;
        c.states = {{"on", Engagement::Compliant, 100, 0, 0, ""}};
        ASSERT_TRUE(addConnection(s, c).ok());
        previous = id;
    }
    auto g = connectivity(s, s.current);
    ASSERT_TRUE(g.ok());
    // Five nodes in a path: lambda_2 = 2 (1 - cos(pi / 5)), whatever the springs' stiffness.
    EXPECT_NEAR(analyzeTopology(g.value()).algebraicConnectivity, 2 * (1 - std::cos(pi / 5)), 1e-12);
    EXPECT_EQ(analyzeTopology(g.value()).bridges.size(), 4u);
}

TEST(ProgrammableGeometry, EachConnectionStateHasItsMechanicalElement)
{
    EXPECT_EQ(mechanicalElement({"x", Engagement::Disconnected, 0, 0, 0, ""}).kind, "none");
    const MechanicalElement contact = mechanicalElement({"x", Engagement::Contact, 0, 0, 0, ""});
    EXPECT_EQ(contact.kind, "unilateral-constraint");
    EXPECT_TRUE(contact.compression);
    EXPECT_FALSE(contact.tension);
    EXPECT_EQ(mechanicalElement({"x", Engagement::Contact, 1e6, 0, 0, ""}).kind, "unilateral-spring");
    const MechanicalElement spring = mechanicalElement({"x", Engagement::Compliant, 2e4, 15, 0, ""});
    EXPECT_EQ(spring.kind, "spring-damper");
    EXPECT_DOUBLE_EQ(spring.stiffness, 2e4);
    EXPECT_DOUBLE_EQ(spring.damping, 15);
    EXPECT_TRUE(spring.tension && spring.compression);
    EXPECT_EQ(mechanicalElement({"x", Engagement::Rigid, 0, 0, 0, ""}).kind, "rigid-constraint");
    EXPECT_EQ(mechanicalElement({"x", Engagement::Controlled, 0, 0, 0, ""}).kind, "actuator-force");
}

TEST(ProgrammableGeometry, SwitchingAConnectionConservesMomentumAndAccountsForEnergy)
{
    const ConnectionState open{"open", Engagement::Disconnected, 0, 0, 0, ""};
    const ConnectionState locked{"locked", Engagement::Rigid, 0, 0, 0, ""};
    const ConnectionState spring{"spring", Engagement::Compliant, 1000, 0, 0, ""};
    const ConnectionState stop{"stop", Engagement::Contact, 0, 0, 0, ""};
    // Two bodies, 2 kg at 1 m/s and 1 kg at -0.5 m/s, latched together.
    const double m1 = 2, m2 = 1, v1 = 1, v2 = -0.5;
    const double mu = m1 * m2 / (m1 + m2);
    const SwitchingEffect latch = switchingEffect(open, locked, 0.0, v1 - v2, mu);
    const double vf = (m1 * v1 + m2 * v2) / (m1 + m2);  // momentum kept
    const double before = 0.5 * m1 * v1 * v1 + 0.5 * m2 * v2 * v2, after = 0.5 * (m1 + m2) * vf * vf;
    EXPECT_NEAR(latch.impactLoss, before - after, 1e-12);
    EXPECT_NEAR(latch.impulse, m1 * (v1 - vf), 1e-12);
    EXPECT_NE(latch.handling.find("plastic impact"), std::string::npos);
    // A stretched spring released gives its energy to the bodies; engaged stretched, the
    // mechanism supplies it.
    const SwitchingEffect release = switchingEffect(spring, open, 0.01, 0.0, mu);
    EXPECT_NEAR(release.released, 0.5 * 1000 * 0.01 * 0.01, 1e-15);
    EXPECT_EQ(release.impactLoss, 0.0);
    const SwitchingEffect engage = switchingEffect(open, spring, 0.01, 0.0, mu);
    EXPECT_NEAR(engage.supplied, 0.05, 1e-15);
    // Releasing a rigid latch changes nothing instantaneously.
    const SwitchingEffect unlatch = switchingEffect(locked, open, 0.0, 0.0, mu);
    EXPECT_EQ(unlatch.released + unlatch.supplied + unlatch.impactLoss + unlatch.impulse, 0.0);
    // A rigid stop that closes on an approaching body stops it plastically.
    EXPECT_NEAR(switchingEffect(open, stop, 0.0, 2.0, 0.5).impactLoss, 0.5 * 0.5 * 4.0, 1e-15);
}

TEST(ProgrammableGeometry, AResonatorNetworkChangesWithItsConnections)
{
    // Two 100 g masses, each on its own 1 kN/m spring to the frame, and a coupling that can be
    // free, a 200 N/m spring or locked.
    constexpr double m = 0.1, k = 1000, kc = 200;
    Structure s = makeStructure("pair", "Resonator pair");
    ASSERT_TRUE(addMechanism(s, {"selector", "Coupling selector", MechanismKind::Actuator, "linear", json::object(), ""}).ok());
    pg::Component left = part("left", {}, m), right = part("right", {}, m);
    left.kind = right.kind = ComponentKind::Resonator;
    right.frame.position = Vec3(0.1, 0, 0);
    ASSERT_TRUE(addComponent(s, left).ok());
    ASSERT_TRUE(addComponent(s, right).ok());
    for (const char* id : {"left", "right"}) {
        Connection mount;
        mount.id = std::string(id) + "-spring";
        mount.a = id;
        mount.b = kGround;
        mount.pointB = s.component(id)->frame.position;
        mount.states = {{"mounted", Engagement::Compliant, k, 0, 0, ""}};
        ASSERT_TRUE(addConnection(s, mount).ok());
    }
    Connection link;
    link.id = "coupling";
    link.a = "left";
    link.b = "right";
    link.restLength = 0.1;
    link.states = {{"free", Engagement::Disconnected, 0, 0, 0, "the coupling spring is unhooked"},
                       {"coupled", Engagement::Compliant, kc, 0, 0, "the coupling spring is hooked on"},
                       {"locked", Engagement::Rigid, 0, 0, 0, "a bar joins the masses"},
                       {"touching", Engagement::Contact, 0, 0, 0, ""}};
    link.mechanism = "selector";
    ASSERT_TRUE(addConnection(s, link).ok());
    auto frequencies = [&](const std::string& state) {
        ConfigurationState st = s.current;
        st.connections["coupling"] = state;
        auto net = coupling::lumpedNetwork(s, st, Vec3::UnitX());
        EXPECT_TRUE(net.ok()) << net.message();
        auto modes = oscillators::naturalModes(net.value().network);
        EXPECT_TRUE(modes.ok());
        std::vector<double> f;
        for (const auto& mode : modes.value())
            f.push_back(mode.undampedHz);
        std::sort(f.begin(), f.end());
        return f;
    };
    const double f0 = std::sqrt(k / m) / (2 * pi);
    const std::vector<double> free = frequencies("free");
    ASSERT_EQ(free.size(), 2u);
    EXPECT_NEAR(free[0], f0, 1e-9 * f0);
    EXPECT_NEAR(free[1], f0, 1e-9 * f0);
    const std::vector<double> coupled = frequencies("coupled");
    ASSERT_EQ(coupled.size(), 2u);
    EXPECT_NEAR(coupled[0], f0, 1e-9 * f0);
    EXPECT_NEAR(coupled[1], std::sqrt((k + 2 * kc) / m) / (2 * pi), 1e-9 * f0);
    // Locked: one body of 2m on two springs - the same frequency, one coordinate.
    ConfigurationState lockedState = s.current;
    lockedState.connections["coupling"] = "locked";
    auto locked = coupling::lumpedNetwork(s, lockedState, Vec3::UnitX());
    ASSERT_TRUE(locked.ok());
    EXPECT_EQ(locked.value().coordinates.size(), 1u);
    EXPECT_DOUBLE_EQ(locked.value().network.masses.at(0), 2 * m);
    ConfigurationState touching = s.current;
    touching.connections["coupling"] = "touching";
    EXPECT_NE(coupling::lumpedNetwork(s, touching, Vec3::UnitX()).message().find("unilateral"), std::string::npos);
}

TEST(ProgrammableGeometry, AVersionOneDocumentIsMigratedToTheCurrentSchema)
{
    Structure s = fourBar();
    json doc = toJson(s);
    doc["schemaVersion"] = 1;
    doc.erase("constraints");
    doc.erase("allowances");
    doc.erase("envelope");
    for (json& c : doc["connections"])
        c.erase("restLength");
    auto back = structureFromJson(doc);
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_TRUE(back.value().constraints.empty());  // version 1 had none
    EXPECT_FALSE(back.value().envelope.has_value());
    // The current schema keeps constraints, allowances and the envelope.
    ASSERT_TRUE(setEnvelope(s, Envelope{Vec3(-1, -1, -1), Vec3(1, 1, 1)}).ok());
    ASSERT_TRUE(addAllowance(s, {"crank", "coupler", "they share a pin"}).ok());
    auto again = structureFromJson(toJson(s));
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(toJson(again.value()), toJson(s));
    EXPECT_EQ(again.value().constraints.size(), 1u);
    EXPECT_EQ(again.value().allowances.size(), 1u);
}
