// Programmable structures, stage 4 (REQ-CHAT-20261128-136, RES-PGM-021..026): the frame model
// of each configuration, its response and validity, the load paths of a deployable brace, a
// material-state change, effective properties, manufacturing and export.
#include "coupling/ProgrammableManufacturing.h"
#include "coupling/ProgrammableMechanics.h"
#include "materials/Material.h"
#include "programmable/ConfigurationCheck.h"
#include "programmable/Configurations.h"
#include "programmable/StructureDesign.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::programmable;
using nlohmann::json;
namespace pg = resonant::programmable;

namespace {

constexpr double pi = std::numbers::pi;

// Illustrative elastic properties (the generic values of the two metals, labelled so).
Material elastic(const std::string& id, double E, double rho)
{
    Material m{Id(id), id};
    auto value = [](double v) {
        PropertyValue p;
        p.value = v;
        p.provenance = Provenance::Illustrative;
        p.source = "illustrative generic value for a test";
        return p;
    };
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Mechanical, "density", value(rho)).ok());
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Mechanical, "youngsModulus", value(E)).ok());
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Mechanical, "poissonsRatio", value(0.3)).ok());
    return m;
}

MaterialLibrary library()
{
    MaterialLibrary lib;
    EXPECT_TRUE(lib.add(elastic("steel", 200e9, 7850)).ok());
    EXPECT_TRUE(lib.add(elastic("aluminium", 70e9, 2700)).ok());
    return lib;
}

// A square member of side t along its local x axis, centred at `centre`, turned by `angle`
// about z.
pg::Component member(const std::string& id, double length, double t, const Vec3& centre, double angle)
{
    pg::Component c;
    c.id = id;
    c.kind = ComponentKind::Beam;
    c.shape = {ShapeKind::Box, Vec3(length / 2, t / 2, t / 2), 0, 0};
    c.frame.position = centre;
    c.frame.rotation = Vec3(0, 0, angle);
    c.material = {"library", "steel", "", ""};
    return c;
}

// A 1 m square portal frame in the x-y plane on two clamped feet, its corners welded, and a
// diagonal brace hinged at the left foot: deployed and latched to the top right corner, or
// folded away (outside the frame).
constexpr double S = 1.0, T = 0.02;

Structure portal()
{
    Structure s = makeStructure("portal", "Portal frame with a deployable brace");
    EXPECT_TRUE(addMechanism(s, {"fold", "Brace motor", MechanismKind::Actuator, "rotary",
                                 {{"maxForce", 50.0}, {"maxSpeed", 1.0}, {"maxAcceleration", 4.0}, {"efficiency", 0.7}}, ""})
                    .ok());
    EXPECT_TRUE(addMechanism(s, {"latch", "Latch", MechanismKind::Actuator, "switch", {{"switchTime", 0.1}, {"switchEnergy", 0.5}}, ""}).ok());
    EXPECT_TRUE(addComponent(s, member("left", S, T, Vec3(0, S / 2, 0), pi / 2)).ok());
    EXPECT_TRUE(addComponent(s, member("right", S, T, Vec3(S, S / 2, 0), pi / 2)).ok());
    EXPECT_TRUE(addComponent(s, member("top", S, T, Vec3(S / 2, S, 0), 0)).ok());
    const double D = std::sqrt(2.0) * S;
    pg::Component brace = member("brace", D, T, Vec3(D / 2, 0, 0), 0);  // in its hinge's frame
    brace.parameters["allowableStress"] = {150e6, "Pa"};
    EXPECT_TRUE(addComponent(s, brace).ok());
    Joint hinge;
    hinge.id = "brace-hinge";
    hinge.kind = JointKind::Revolute;
    hinge.parent = kGround;
    hinge.child = "brace";
    hinge.axis = Vec3::UnitZ();
    hinge.lower = pi / 4;
    hinge.upper = pi;
    hinge.mechanism = "fold";
    EXPECT_TRUE(addJoint(s, hinge).ok());
    auto weld = [&](const std::string& id, const std::string& a, const Vec3& pa, const std::string& b, const Vec3& pb) {
        Connection c;
        c.id = id;
        c.a = a;
        c.pointA = pa;
        c.b = b;
        c.pointB = pb;
        c.states = {{"welded", Engagement::Rigid, 0, 0, 0, "a welded joint"}};
        EXPECT_TRUE(addConnection(s, c).ok());
    };
    weld("foot-left", "left", Vec3(-S / 2, 0, 0), kGround, Vec3(0, 0, 0));
    weld("foot-right", "right", Vec3(-S / 2, 0, 0), kGround, Vec3(S, 0, 0));
    weld("corner-left", "left", Vec3(S / 2, 0, 0), "top", Vec3(-S / 2, 0, 0));
    weld("corner-right", "right", Vec3(S / 2, 0, 0), "top", Vec3(S / 2, 0, 0));
    Connection latch;
    latch.id = "brace-latch";
    latch.a = "brace";
    latch.pointA = Vec3(D / 2, 0, 0);  // the brace's tip, in its own (centred) frame
    latch.b = "top";
    latch.pointB = Vec3(S / 2, 0, 0);
    latch.states = {{"open", Engagement::Disconnected, 0, 0, 0, "the latch is open"}, {"locked", Engagement::Rigid, 0, 0, 0, "the brace is pinned to the corner"}};
    latch.mechanism = "latch";
    EXPECT_TRUE(addConnection(s, latch).ok());
    // The brace shares the left foot's pin, and touches the corner when latched.
    EXPECT_TRUE(addAllowance(s, {"brace", "left", "the brace's hinge is at the left foot"}).ok());
    EXPECT_TRUE(addAllowance(s, {"brace", "top", "the brace is latched at the corner"}).ok());
    EXPECT_TRUE(addAllowance(s, {"brace", "right", "the brace is latched at the corner"}).ok());
    for (const char* a : {"left", "right"})
        EXPECT_TRUE(addAllowance(s, {a, "top", "welded corner"}).ok());
    ConfigurationState braced = s.current, folded = s.current;
    braced.joints["brace-hinge"] = pi / 4;
    braced.connections["brace-latch"] = "locked";
    folded.joints["brace-hinge"] = pi;
    folded.connections["brace-latch"] = "open";
    EXPECT_TRUE(defineConfiguration(s, {"braced", "Braced", "stiff against sway", braced, 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"folded", "Folded", "the frame alone", folded, 0}).ok());
    return s;
}

coupling::LoadCase sway(double P)
{
    coupling::LoadCase load;
    load.name = "sway";
    load.loads = {{"top", Vec3(-S / 2, 0, 0), Vec3(P, 0, 0)}};
    return load;
}

coupling::StructuralSettings planar()
{
    coupling::StructuralSettings settings;
    settings.frame.planar = true;
    settings.frame.elementsPerBeam = 6;
    settings.monitor = coupling::Monitor{"top", Vec3(-S / 2, 0, 0), Vec3::UnitX()};
    return settings;
}

}  // namespace

TEST(ProgrammableMechanics, EachConfigurationIsAssembledFromItsOwnConnections)
{
    const Structure s = portal();
    const MaterialLibrary lib = library();
    auto braced = coupling::frameModel(s, s.configuration("braced")->state, lib, planar().frame);
    ASSERT_TRUE(braced.ok()) << braced.message();
    auto folded = coupling::frameModel(s, s.configuration("folded")->state, lib, planar().frame);
    ASSERT_TRUE(folded.ok()) << folded.message();
    // Four members of six elements each in both; the latch joins the brace's tip to the corner
    // node in one, not in the other (one node more).
    EXPECT_EQ(braced.value().model.elements.size(), 24u);
    EXPECT_EQ(folded.value().model.nodes.size(), braced.value().model.nodes.size() + 1);
    // The supports: the two welded feet and the brace's driven hinge (locked by its motor).
    EXPECT_EQ(braced.value().supportAt.size(), 3u);
}

TEST(ProgrammableMechanics, TheBraceChangesTheLoadPathAndTheComparisonSaysWhy)
{
    const Structure s = portal();
    const MaterialLibrary lib = library();
    constexpr double P = 1000.0;
    auto braced = coupling::analyzeConfiguration(s, s.configuration("braced")->state, lib, sway(P), planar());
    ASSERT_TRUE(braced.ok()) << braced.message();
    auto folded = coupling::analyzeConfiguration(s, s.configuration("folded")->state, lib, sway(P), planar());
    ASSERT_TRUE(folded.ok()) << folded.message();
    const auto& b = braced.value();
    const auto& f = folded.value();
    // Equilibrium: the reactions balance the load.
    Vec3 total = Vec3::Zero();
    for (const coupling::ReactionResult& r : b.reactions)
        total += r.force;
    EXPECT_NEAR(total.x(), -P, 1e-6 * P);
    EXPECT_NEAR(total.y(), 0.0, 1e-6 * P);
    // Truss action: the brace carries about P / cos 45 deg and the frame becomes far stiffer.
    double braceForce = 0.0;
    for (const coupling::MemberResult& m : b.members)
        if (m.component == "brace")
            braceForce = m.axialForce;
    EXPECT_NEAR(std::abs(braceForce), P * std::sqrt(2.0), 0.1 * P * std::sqrt(2.0));
    EXPECT_GT(b.effectiveStiffness, 10 * f.effectiveStiffness);
    EXPECT_NEAR(b.strainEnergy, 0.5 * b.compliance, 1e-12);
    EXPECT_GT(b.frequenciesHz.front(), f.frequenciesHz.front());
    // The folded brace carries nothing.
    for (const coupling::MemberResult& m : f.members) {
        if (m.component == "brace") {
            EXPECT_LT(std::abs(m.axialForce), 1e-6);
        }
    }
    // The comparison: braced is the stiffest valid configuration.
    auto cmp = coupling::compareLoadPaths(s, {"folded", "braced"}, lib, sway(P), "stiffness", planar());
    ASSERT_TRUE(cmp.ok()) << cmp.message();
    EXPECT_EQ(cmp.value().best, "braced");
    EXPECT_EQ(cmp.value().explanation.size(), 2u);
    // A load that overstresses the brace makes the braced configuration invalid.
    auto heavy = coupling::analyzeConfiguration(s, s.configuration("braced")->state, lib, sway(2e5), planar());
    ASSERT_TRUE(heavy.ok());
    EXPECT_FALSE(heavy.value().valid);
    EXPECT_NE(heavy.value().issues.front().find("exceeds the stated allowable"), std::string::npos);
}

TEST(ProgrammableMechanics, AMaterialStateChangesTheStiffnessNotTheGeometry)
{
    Structure s = portal();
    ASSERT_TRUE(addMechanism(s, {"swap", "Insert swap", MechanismKind::Manual, "", json::object(), ""}).ok());
    pg::Component brace = *s.component("brace");
    brace.materialStates = {{"steel", {"library", "steel", "", ""}, "swap", "a steel brace"},
                            {"aluminium", {"library", "aluminium", "", ""}, "swap", "an aluminium brace of the same section"}};
    ASSERT_TRUE(replaceComponent(s, brace).ok());
    const MaterialLibrary lib = library();
    ConfigurationState st = s.configuration("braced")->state;
    st.materialStates["brace"] = "steel";
    auto steelResult = coupling::analyzeConfiguration(s, st, lib, sway(1000), planar());
    st.materialStates["brace"] = "aluminium";
    auto alResult = coupling::analyzeConfiguration(s, st, lib, sway(1000), planar());
    ASSERT_TRUE(steelResult.ok() && alResult.ok());
    EXPECT_LT(alResult.value().effectiveStiffness, steelResult.value().effectiveStiffness);
    EXPECT_GT(alResult.value().effectiveStiffness, 70.0 / 200.0 * steelResult.value().effectiveStiffness);
    EXPECT_LT(alResult.value().mass, steelResult.value().mass);
}

TEST(ProgrammableMechanics, AStructureThatCannotCarryTheLoadIsReportedAndContactIsNotLinear)
{
    Structure s = portal();
    const MaterialLibrary lib = library();
    // Without its feet the frame is a free body.
    Structure floating = s;
    Connection foot = *floating.connection("foot-left");
    foot.states = {{"released", Engagement::Disconnected, 0, 0, 0, ""}};
    ASSERT_TRUE(replaceConnection(floating, foot).ok());
    foot = *floating.connection("foot-right");
    foot.states = {{"released", Engagement::Disconnected, 0, 0, 0, ""}};
    ASSERT_TRUE(replaceConnection(floating, foot).ok());
    ConfigurationState st = floating.configuration("folded")->state;
    auto r = coupling::analyzeConfiguration(floating, st, lib, sway(100), planar());
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.message().find("does not carry the load case"), std::string::npos);
    // A contact state is not a linear element of the frame model.
    Connection latch = *s.connection("brace-latch");
    latch.states.push_back({"resting", Engagement::Contact, 0, 0, 0, ""});
    ASSERT_TRUE(replaceConnection(s, latch).ok());
    ConfigurationState resting = s.configuration("braced")->state;
    resting.connections["brace-latch"] = "resting";
    EXPECT_NE(coupling::frameModel(s, resting, lib, planar().frame).message().find("not a linear element"), std::string::npos);
}

TEST(ProgrammableMechanics, TheForcedResponseTendsToTheStaticOneAtLowFrequency)
{
    const Structure s = portal();
    const MaterialLibrary lib = library();
    const ConfigurationState st = s.configuration("folded")->state;
    auto statics = coupling::analyzeConfiguration(s, st, lib, sway(1.0), planar());
    ASSERT_TRUE(statics.ok());
    auto forced = coupling::forcedResponse(s, st, lib, {"top", Vec3(-S / 2, 0, 0), Vec3(1.0, 0, 0)}, *planar().monitor, {0.01, 1.0},
                                           0.02, planar().frame);
    ASSERT_TRUE(forced.ok()) << forced.message();
    EXPECT_NEAR(forced.value().amplitude.front(), std::abs(statics.value().monitoredDisplacement),
                0.02 * std::abs(statics.value().monitoredDisplacement));
}

TEST(ProgrammableMechanics, ColumnBucklingOfTheFrameDependsOnTheConfiguration)
{
    const Structure s = portal();
    const MaterialLibrary lib = library();
    coupling::LoadCase down;
    down.name = "vertical";
    down.loads = {{"top", Vec3(-S / 2, 0, 0), Vec3(0, -1000, 0)}, {"top", Vec3(S / 2, 0, 0), Vec3(0, -1000, 0)}};
    auto folded = coupling::analyzeConfiguration(s, s.configuration("folded")->state, lib, down, planar());
    auto braced = coupling::analyzeConfiguration(s, s.configuration("braced")->state, lib, down, planar());
    ASSERT_TRUE(folded.ok() && braced.ok());
    ASSERT_TRUE(folded.value().bucklingFactor && braced.value().bucklingFactor);
    // The brace stops the sway mode: the braced frame buckles at a higher load.
    EXPECT_GT(*braced.value().bucklingFactor, *folded.value().bucklingFactor);
    // A clamped-clamped sway column of the folded portal sits between pi^2 E I / (4 L^2) and
    // pi^2 E I / L^2 per column (the beam's flexibility in between).
    const double E = 200e9, I = std::pow(T, 4) / 12;
    const double perColumn = *folded.value().bucklingFactor * 1000;
    EXPECT_GT(perColumn, pi * pi * E * I / (4 * S * S));
    EXPECT_LT(perColumn, pi * pi * E * I / (S * S));
}

TEST(ProgrammableMechanics, ManufacturingSeparatesAValidDesignFromAManufacturableOne)
{
    Structure s = portal();
    coupling::ManufacturingSpec none;
    const coupling::ManufacturingReport open = coupling::manufacturingReport(s, none);
    EXPECT_TRUE(open.geometricallyValid);
    EXPECT_EQ(open.manufacturable, "not assessed");
    coupling::ManufacturingSpec spec;
    spec.process = "polymer-additive";
    spec.minimumFeature = 0.03;  // the 20 mm members are too thin for it
    spec.minimumClearance = 0.001;
    spec.jointTolerance = 1e-3;
    const coupling::ManufacturingReport r = coupling::manufacturingReport(s, spec);
    EXPECT_EQ(r.manufacturable, "no");
    EXPECT_TRUE(std::any_of(r.violations.begin(), r.violations.end(),
                            [](const coupling::ManufacturingIssue& i) { return i.check == "minimum feature" && i.item == "brace"; }));
    // The tolerance moves the brace (on the joint) and not the welded frame.
    for (const coupling::ToleranceResult& t : r.tolerance) {
        if (t.component == "brace") {
            EXPECT_GT(t.maxError, 0.0);
        }
        if (t.component == "left") {
            EXPECT_EQ(t.maxError, 0.0);
        }
    }
    // The joint tree's order: the brace on its hinge; the wear-sensitive interfaces listed.
    EXPECT_FALSE(r.assemblySequence.empty());
    EXPECT_TRUE(std::any_of(r.wear.begin(), r.wear.end(), [](const coupling::WearInterface& w) { return w.item == "brace-latch"; }));
    EXPECT_TRUE(std::any_of(r.notAssessed.begin(), r.notAssessed.end(),
                            [](const coupling::ManufacturingIssue& i) { return i.check == "service life"; }));
    // An unknown process is a violation, not a guess.
    coupling::ManufacturingSpec unknown;
    unknown.process = "teleportation";
    EXPECT_EQ(coupling::manufacturingReport(s, unknown).manufacturable, "no");
}

TEST(ProgrammableMechanics, AConfigurationIsExportedWithItsComponentsAndWhatTheFormatLoses)
{
    const Structure s = portal();
    auto exported = coupling::exportConfiguration(s, "braced", "step");
    ASSERT_TRUE(exported.ok()) << exported.message();
    EXPECT_NE(exported.value().cad.find("ISO-10303-21"), std::string::npos);
    EXPECT_NE(exported.value().cad.find("brace@braced"), std::string::npos);
    EXPECT_EQ(exported.value().assembly["solids"].size(), 4u);
    EXPECT_EQ(exported.value().assembly["joints"].size(), 1u);
    EXPECT_FALSE(exported.value().lost.empty());
    // The facets of each shape close outward with the shape's volume.
    for (const Shape& shape : {Shape{ShapeKind::Box, Vec3(0.1, 0.2, 0.3), 0, 0}, Shape{ShapeKind::Cylinder, Vec3::Zero(), 0.1, 0.4},
                               Shape{ShapeKind::Sphere, Vec3::Zero(), 0.2, 0}, Shape{ShapeKind::Capsule, Vec3::Zero(), 0.1, 0.3}}) {
        const geometry::NamedSolid solid = coupling::shapeSolid(shape, Mat4::Identity(), "x", 48);
        std::string why;
        EXPECT_TRUE(geometry::isClosedSurface(solid, &why)) << why;
        double exact = 0.0;
        switch (shape.kind) {
        case ShapeKind::Box: exact = 8 * 0.1 * 0.2 * 0.3; break;
        case ShapeKind::Cylinder: exact = pi * 0.01 * 0.4; break;
        case ShapeKind::Sphere: exact = 4.0 / 3 * pi * 0.008; break;
        case ShapeKind::Capsule: exact = pi * 0.01 * 0.3 + 4.0 / 3 * pi * 0.001; break;
        default: break;
        }
        EXPECT_NEAR(geometry::enclosedVolume(solid), exact, 0.02 * exact);
    }
    EXPECT_FALSE(coupling::exportConfiguration(s, "nowhere").ok());
}
