// Programmable structures, stage 1 (REQ-CHAT-20261128-133, RES-PGM-002..007): the design
// definition kept apart from the current configuration, component identity, versioned and
// content-keyed configurations, saving, restoring and comparing them, and the persistent
// form.
#include "programmable/Configurations.h"
#include "programmable/StructureDesign.h"
#include "programmable/Serialization.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::programmable;
using nlohmann::json;
namespace pg = resonant::programmable;

namespace {

// A gate that slides across a channel, a cover that swings over a resonator's neck, a latch
// that holds the gate, a support whose clamp can be released, and a damper whose material
// can be stiffened. Every variable has the mechanism that changes it.
Structure gateStructure()
{
    Structure s = makeStructure("gate-demo", "Sliding gate and resonator cover");
    EXPECT_TRUE(addMechanism(s, {"gate-actuator", "Gate actuator", MechanismKind::Actuator, "linear", json::object(), "a linear actuator"}).ok());
    EXPECT_TRUE(addMechanism(s, {"cover-motor", "Cover motor", MechanismKind::Actuator, "rotary", json::object(), "a rotary actuator"}).ok());
    EXPECT_TRUE(addMechanism(s, {"latch-solenoid", "Latch solenoid", MechanismKind::Actuator, "solenoid", json::object(), ""}).ok());
    EXPECT_TRUE(addMechanism(s, {"operator", "Operator", MechanismKind::Manual, "", json::object(), "by hand"}).ok());
    EXPECT_TRUE(addMechanism(s, {"field-coil", "Field coil", MechanismKind::Material, "", json::object(), "a magnetic field stiffens the fluid"}).ok());

    pg::Component channel;
    channel.id = "channel";
    channel.name = "Channel";
    channel.kind = ComponentKind::Channel;
    channel.shape = {ShapeKind::Box, Vec3(0.5, 0.05, 0.05), 0, 0};
    channel.material = {"library", "aluminium", "", ""};
    EXPECT_TRUE(addComponent(s, channel).ok());

    pg::Component gate;
    gate.id = "gate";
    gate.name = "Gate plate";
    gate.kind = ComponentKind::RigidBody;
    gate.shape = {ShapeKind::Box, Vec3(0.002, 0.05, 0.05), 0, 0};
    gate.mass.mass = 0.2;
    gate.parameters["thickness"] = {0.004, "m"};
    EXPECT_TRUE(addComponent(s, gate).ok());

    pg::Component cover;
    cover.id = "cover";
    cover.name = "Neck cover";
    cover.frame.position = Vec3(0.02, 0, 0);  // the cover's centre is 2 cm from its hinge
    cover.shape = {ShapeKind::Box, Vec3(0.02, 0.02, 0.001), 0, 0};
    cover.mass.mass = 0.05;
    cover.stowMechanism = "operator";
    EXPECT_TRUE(addComponent(s, cover).ok());

    pg::Component damper;
    damper.id = "damper";
    damper.kind = ComponentKind::Resonator;
    damper.materialStates = {{"soft", {"library", "mr-fluid", "", ""}, "field-coil", "no field: the fluid is soft"},
                             {"stiff", {"library", "mr-fluid", "", ""}, "field-coil", "field on: the fluid is stiffened"}};
    EXPECT_TRUE(addComponent(s, damper).ok());

    Joint slide;
    slide.id = "gate-slide";
    slide.kind = JointKind::Prismatic;
    slide.parent = "channel";
    slide.child = "gate";
    slide.anchor.position = Vec3(0.1, 0, 0);
    slide.axis = Vec3::UnitY();
    slide.lower = 0.0;
    slide.upper = 0.1;
    slide.mechanism = "gate-actuator";
    EXPECT_TRUE(addJoint(s, slide).ok());

    Joint hinge;
    hinge.id = "cover-hinge";
    hinge.kind = JointKind::Revolute;
    hinge.parent = "channel";
    hinge.child = "cover";
    hinge.anchor.position = Vec3(0.3, 0.05, 0);
    hinge.axis = Vec3::UnitY();
    hinge.lower = 0.0;
    hinge.upper = std::numbers::pi / 2;
    hinge.mechanism = "cover-motor";
    EXPECT_TRUE(addJoint(s, hinge).ok());

    Connection latch;
    latch.id = "gate-latch";
    latch.a = "gate";
    latch.b = "channel";
    latch.pointB = Vec3(0.1, 0.1, 0);  // the hole in the channel the pin enters with the gate at its stroke's end
    latch.states = {{"open", Engagement::Disconnected, 0, 0, 0, "the latch pin is withdrawn"},
                    {"locked", Engagement::Rigid, 0, 0, 0, "the latch pin is in the gate's hole"}};
    latch.mechanism = "latch-solenoid";
    EXPECT_TRUE(addConnection(s, latch).ok());

    Connection support;
    support.id = "support";
    support.a = "channel";
    support.b = kGround;
    support.states = {{"clamped", Engagement::Rigid, 0, 0, 0, "the clamp screws are tight"},
                      {"isolated", Engagement::Compliant, 2.0e4, 15.0, 0, "the channel rests on rubber mounts"}};
    support.mechanism = "operator";
    EXPECT_TRUE(addConnection(s, support).ok());
    return s;
}

}  // namespace

TEST(ProgrammableStructure, ADesignIsBuiltFromComponentsJointsConnectionsAndMechanisms)
{
    const Structure s = gateStructure();
    EXPECT_TRUE(validateDesign(s).valid()) << validateDesign(s).summary();
    EXPECT_EQ(s.components.size(), 4u);
    EXPECT_EQ(s.joints.size(), 2u);
    EXPECT_EQ(s.connections.size(), 2u);
    EXPECT_EQ(s.mechanisms.size(), 5u);
    // Every accepted edit is one revision with its record.
    EXPECT_EQ(s.revision, 13);
    ASSERT_EQ(s.history.size(), 13u);
    EXPECT_EQ(s.history.back().operation, "add connection");
    EXPECT_EQ(s.history.back().items.front(), "support");
    // The current state is the default one: joints at the end of their range nearest zero,
    // connections and materials in their first state, nothing stowed.
    EXPECT_DOUBLE_EQ(s.current.joints.at("gate-slide"), 0.0);
    EXPECT_EQ(s.current.connections.at("gate-latch"), "open");
    EXPECT_EQ(s.current.materialStates.at("damper"), "soft");
    EXPECT_TRUE(s.current.stowed.empty());
    // Components are stamped with the revision that created them.
    EXPECT_EQ(s.component("channel")->createdIn, 6);
}

TEST(ProgrammableStructure, EditsThatBreakTheDesignAreRefusedAndChangeNothing)
{
    Structure s = gateStructure();
    const json before = toJson(s);
    auto refused = [&](Status st, const std::string& expected) {
        EXPECT_FALSE(st.ok()) << expected;
        EXPECT_NE(st.message().find(expected), std::string::npos) << st.message();
        EXPECT_EQ(toJson(s), before) << "a refused edit changed the structure";
    };
    Joint second;
    second.id = "second";
    second.kind = JointKind::Revolute;
    second.parent = kGround;
    second.child = "gate";
    second.lower = -1;
    second.upper = 1;
    refused(addJoint(s, second).ok() ? Status::success() : Status::failure(addJoint(s, second).message()), "more than one joint");
    Joint cycle;
    cycle.id = "cycle";
    cycle.kind = JointKind::Fixed;
    cycle.parent = "gate";
    cycle.child = "channel";
    refused(Status::failure(addJoint(s, cycle).message()), "cycle");
    Joint unknown;
    unknown.id = "unknown";
    unknown.child = "nothing";
    refused(Status::failure(addJoint(s, unknown).message()), "unknown component");

    Connection soft;
    soft.id = "soft";
    soft.a = "gate";
    soft.b = "cover";
    soft.states = {{"on", Engagement::Compliant, 0, 0, 0, ""}};
    refused(Status::failure(addConnection(s, soft).message()), "needs a stiffness");
    Connection switchable;
    switchable.id = "switchable";
    switchable.a = "gate";
    switchable.b = "cover";
    switchable.states = {{"a", Engagement::Rigid, 0, 0, 0, ""}, {"b", Engagement::Disconnected, 0, 0, 0, ""}};
    refused(Status::failure(addConnection(s, switchable).message()), "names the mechanism that switches it");
    Connection controlled;
    controlled.id = "controlled";
    controlled.a = "gate";
    controlled.b = "cover";
    controlled.states = {{"driven", Engagement::Controlled, 0, 0, 0, ""}, {"free", Engagement::Disconnected, 0, 0, 0, ""}};
    controlled.mechanism = "operator";
    refused(Status::failure(addConnection(s, controlled).message()), "needs an actuator");
    Connection rigidSpring;
    rigidSpring.id = "rigid-spring";
    rigidSpring.a = "gate";
    rigidSpring.b = "cover";
    rigidSpring.states = {{"bonded", Engagement::Rigid, 1e5, 0, 0, ""}};
    refused(Status::failure(addConnection(s, rigidSpring).message()), "has no stiffness or damping");

    pg::Component badUnit;
    badUnit.id = "bad-unit";
    badUnit.parameters["length"] = {0.1, "metres"};
    refused(Status::failure(addComponent(s, badUnit).message()), "does not parse");
    pg::Component scaled;
    scaled.id = "scaled";
    scaled.frame.scale = Vec3(2, 1, 1);
    refused(Status::failure(addComponent(s, scaled).message()), "scale 1");
    pg::Component noMechanism;
    noMechanism.id = "no-mechanism";
    noMechanism.materialStates = {{"x", {}, "", ""}};
    refused(Status::failure(addComponent(s, noMechanism).message()), "names no mechanism");
    pg::Component grounded;
    grounded.id = kGround;
    refused(Status::failure(addComponent(s, grounded).message()), "world frame");
    // A joint driven by a material mechanism has no physical meaning.
    Joint fieldJoint;
    fieldJoint.id = "field-joint";
    fieldJoint.kind = JointKind::Prismatic;
    fieldJoint.child = "damper";
    fieldJoint.lower = 0;
    fieldJoint.upper = 1;
    fieldJoint.mechanism = "field-coil";
    refused(Status::failure(addJoint(s, fieldJoint).message()), "does not move a joint");
    // Removing what is in use is refused, naming the users.
    refused(removeItem(s, "gate-actuator"), "used by gate-slide");
    refused(removeItem(s, "gate"), "used by gate-slide, gate-latch");
}

TEST(ProgrammableStructure, ComponentIdentitySurvivesConfigurationChangesAndIdsAreNeverReused)
{
    Structure s = gateStructure();
    auto before = worldPoses(s, s.current);
    ASSERT_TRUE(before.ok()) << before.message();
    ConfigurationState moved = s.current;
    moved.joints["gate-slide"] = 0.08;
    ASSERT_TRUE(setCurrentState(s, moved).ok());
    auto after = worldPoses(s, s.current);
    ASSERT_TRUE(after.ok());
    // The same component, somewhere else: identity is not position.
    ASSERT_TRUE(after.value().count("gate"));
    EXPECT_NEAR((after.value().at("gate").topRightCorner<3, 1>() - before.value().at("gate").topRightCorner<3, 1>()).norm(), 0.08, 1e-15);
    EXPECT_EQ(s.component("gate")->createdIn, 7);
    // A state change is not a design edit.
    EXPECT_EQ(s.revision, 13);

    // Generated ids skip existing and retired ids; a removed id is never given again.
    pg::Component a;
    auto first = addComponent(s, a);
    ASSERT_TRUE(first.ok()) << first.message();
    EXPECT_EQ(first.value(), "component-1");
    ASSERT_TRUE(removeItem(s, "component-1").ok());
    EXPECT_TRUE(s.retiredIds.count("component-1"));
    auto second = addComponent(s, pg::Component{});
    ASSERT_TRUE(second.ok());
    EXPECT_EQ(second.value(), "component-2");
    pg::Component reuse;
    reuse.id = "component-1";
    EXPECT_FALSE(addComponent(s, reuse).ok());
    // Replacing a component keeps its identity and provenance.
    pg::Component gate = *s.component("gate");
    gate.mass.mass = 0.25;
    gate.createdIn = 99;
    ASSERT_TRUE(replaceComponent(s, gate).ok());
    EXPECT_EQ(s.component("gate")->createdIn, 7);
    EXPECT_DOUBLE_EQ(s.component("gate")->mass.mass, 0.25);
}

TEST(ProgrammableStructure, ForwardKinematicsFollowsTheJointTree)
{
    Structure s = gateStructure();
    ConfigurationState st = s.current;
    st.joints["gate-slide"] = 0.03;
    st.joints["cover-hinge"] = std::numbers::pi / 2;
    auto poses = worldPoses(s, st);
    ASSERT_TRUE(poses.ok()) << poses.message();
    // The gate: anchor (0.1, 0, 0) + 0.03 along y.
    const Vec3 gate = poses.value().at("gate").topRightCorner<3, 1>();
    EXPECT_NEAR((gate - Vec3(0.1, 0.03, 0)).norm(), 0, 1e-15);
    // The cover's centre, 2 cm along x from a hinge about y at (0.3, 0.05, 0), turned by 90
    // degrees: x -> -z, so the centre is at (0.3, 0.05, -0.02).
    const Vec3 cover = poses.value().at("cover").topRightCorner<3, 1>();
    EXPECT_NEAR((cover - Vec3(0.3, 0.05, -0.02)).norm(), 0, 1e-15);
    // A two-level chain: a slider on the gate moves with it.
    pg::Component tab;
    tab.id = "tab";
    ASSERT_TRUE(addComponent(s, tab).ok());
    Joint tabSlide;
    tabSlide.id = "tab-slide";
    tabSlide.kind = JointKind::Prismatic;
    tabSlide.parent = "gate";
    tabSlide.child = "tab";
    tabSlide.axis = Vec3::UnitZ();
    tabSlide.lower = 0;
    tabSlide.upper = 0.01;
    tabSlide.mechanism = "operator";
    ASSERT_TRUE(addJoint(s, tabSlide).ok());
    st.joints["tab-slide"] = 0.005;
    poses = worldPoses(s, st);
    ASSERT_TRUE(poses.ok()) << poses.message();
    EXPECT_NEAR((poses.value().at("tab").topRightCorner<3, 1>() - Vec3(0.1, 0.03, 0.005)).norm(), 0, 1e-15);
}

TEST(ProgrammableStructure, InvalidStatesAreRefused)
{
    Structure s = gateStructure();
    ConfigurationState st = s.current;
    st.joints["gate-slide"] = 0.2;  // beyond its 0.1 m stroke
    EXPECT_FALSE(setCurrentState(s, st).ok());
    st = s.current;
    st.joints.erase("cover-hinge");
    EXPECT_NE(validateState(s, st).summary().find("cover-hinge: has no coordinate"), std::string::npos);
    st = s.current;
    st.connections["gate-latch"] = "welded";
    EXPECT_NE(validateState(s, st).summary().find("has no state \"welded\""), std::string::npos);
    st = s.current;
    st.stowed.insert("gate");
    EXPECT_NE(validateState(s, st).summary().find("no mechanism that could take it out of service"), std::string::npos);
    st = s.current;
    st.joints["ghost"] = 1.0;
    EXPECT_FALSE(validateState(s, st).valid());
    st = s.current;
    st.joints["gate-slide"] = std::nan("");
    EXPECT_FALSE(validateState(s, st).valid());
}

TEST(ProgrammableStructure, ConfigurationsAreSavedRestoredAndComparedByTheirPhysicalChanges)
{
    Structure s = gateStructure();
    ASSERT_TRUE(saveConfiguration(s, "open", "Open channel", "direct transmission").ok());
    ConfigurationState closed = s.current;
    closed.joints["gate-slide"] = 0.1;
    closed.joints["cover-hinge"] = std::numbers::pi / 2;
    closed.connections["gate-latch"] = "locked";
    closed.connections["support"] = "isolated";
    closed.materialStates["damper"] = "stiff";
    closed.stowed.insert("cover");
    ASSERT_TRUE(setCurrentState(s, closed).ok());
    EXPECT_TRUE(s.currentConfiguration.empty());  // not a saved configuration yet
    ASSERT_TRUE(saveConfiguration(s, "closed", "Closed channel", "the gate blocks the channel").ok());
    EXPECT_EQ(s.currentConfiguration, "closed");
    EXPECT_FALSE(saveConfiguration(s, "closed", "again", "").ok());  // ids are unique

    ASSERT_TRUE(restoreConfiguration(s, "open").ok());
    EXPECT_EQ(s.current, s.configuration("open")->state);
    EXPECT_EQ(s.currentConfiguration, "open");

    auto cmp = compareConfigurations(s, "open", "closed");
    ASSERT_TRUE(cmp.ok()) << cmp.message();
    const Comparison& c = cmp.value();
    auto find = [&](const std::string& category, const std::string& item) -> const Difference* {
        for (const Difference& d : c.differences)
            if (d.category == category && d.item == item)
                return &d;
        return nullptr;
    };
    const Difference* slide = find("joint", "gate-slide");
    ASSERT_NE(slide, nullptr);
    EXPECT_DOUBLE_EQ(slide->magnitude, 0.1);
    EXPECT_EQ(slide->unit, "m");
    EXPECT_EQ(slide->mechanisms, std::vector<std::string>{"gate-actuator"});
    const Difference* gate = find("displacement", "gate");
    ASSERT_NE(gate, nullptr);
    EXPECT_NEAR(gate->magnitude, 0.1, 1e-15);  // a unit axis: the gate moves by the joint change
    EXPECT_EQ(gate->mechanisms, std::vector<std::string>{"gate-actuator"});
    const Difference* coverTurn = find("rotation", "cover");
    ASSERT_NE(coverTurn, nullptr);
    EXPECT_NEAR(coverTurn->magnitude, std::numbers::pi / 2, 1e-12);
    // The cover's centre swings on a 2 cm arm through 90 degrees: a chord of 2 cm * sqrt(2).
    const Difference* coverMove = find("displacement", "cover");
    ASSERT_NE(coverMove, nullptr);
    EXPECT_NEAR(coverMove->magnitude, 0.02 * std::sqrt(2.0), 1e-15);
    const Difference* latch = find("connection", "gate-latch");
    ASSERT_NE(latch, nullptr);
    EXPECT_EQ(latch->from, "open (disconnected)");
    EXPECT_EQ(latch->to, "locked (rigid)");
    EXPECT_EQ(latch->meaning, "the latch pin is in the gate's hole");
    // A connection to the ground is a boundary condition.
    const Difference* support = find("boundary", "support");
    ASSERT_NE(support, nullptr);
    EXPECT_EQ(support->to, "isolated (compliant)");
    EXPECT_EQ(support->mechanisms, std::vector<std::string>{"operator"});
    const Difference* damper = find("material", "damper");
    ASSERT_NE(damper, nullptr);
    EXPECT_EQ(damper->mechanisms, std::vector<std::string>{"field-coil"});
    const Difference* service = find("service", "cover");
    ASSERT_NE(service, nullptr);
    EXPECT_EQ(service->to, "stowed");
    // The channel did not move; nothing is unexplained.
    EXPECT_EQ(find("displacement", "channel"), nullptr);
    EXPECT_TRUE(c.unexplained.empty());
    EXPECT_FALSE(c.sameGeometry());
    EXPECT_FALSE(c.sameTopology());
    EXPECT_FALSE(c.sameMaterial());
    const json doc = toJson(c);
    EXPECT_EQ(doc["differences"].size(), c.differences.size());
}

TEST(ProgrammableStructure, AChangeThatNoMechanismCausesIsReportedUnexplained)
{
    Structure s = gateStructure();
    pg::Component flap;
    flap.id = "flap";
    ASSERT_TRUE(addComponent(s, flap).ok());
    Joint passive;
    passive.id = "flap-hinge";
    passive.kind = JointKind::Revolute;
    passive.parent = "channel";
    passive.child = "flap";
    passive.lower = -1;
    passive.upper = 1;
    ASSERT_TRUE(addJoint(s, passive).ok());  // a passive joint: nothing drives it
    ConfigurationState other = s.current;
    other.joints["flap-hinge"] = 0.5;
    auto cmp = compareStates(s, s.current, other);
    ASSERT_TRUE(cmp.ok());
    EXPECT_EQ(cmp.value().unexplained, std::vector<std::string>{"flap-hinge"});
}

TEST(ProgrammableStructure, RevisionsAreContentKeyedByWhatChanged)
{
    const Structure s = gateStructure();
    const ConfigurationState a = s.current;
    EXPECT_EQ(geometryRevision(s, a), geometryRevision(s, ConfigurationState(a)));
    ConfigurationState moved = a;
    moved.joints["gate-slide"] = 0.05;
    EXPECT_NE(geometryRevision(s, moved), geometryRevision(s, a));
    EXPECT_EQ(topologyRevision(s, moved), topologyRevision(s, a));
    EXPECT_EQ(materialRevision(s, moved), materialRevision(s, a));
    ConfigurationState latched = a;
    latched.connections["gate-latch"] = "locked";
    EXPECT_EQ(geometryRevision(s, latched), geometryRevision(s, a));
    EXPECT_NE(topologyRevision(s, latched), topologyRevision(s, a));
    ConfigurationState stiff = a;
    stiff.materialStates["damper"] = "stiff";
    EXPECT_NE(materialRevision(s, stiff), materialRevision(s, a));
    EXPECT_EQ(geometryRevision(s, stiff), geometryRevision(s, a));
    EXPECT_EQ(designKey(s).size(), 16u);
    // Renaming does not move anything.
    Structure renamed = s;
    renamed.components[1].name = "Another name";
    EXPECT_EQ(geometryRevision(renamed, a), geometryRevision(s, a));
}

TEST(ProgrammableStructure, ADesignEditMakesOldConfigurationsStaleInsteadOfRewritingThem)
{
    Structure s = gateStructure();
    ASSERT_TRUE(saveConfiguration(s, "open", "Open", "").ok());
    const ConfigurationState saved = s.configuration("open")->state;
    pg::Component flap;
    flap.id = "flap";
    ASSERT_TRUE(addComponent(s, flap).ok());
    Joint hinge;
    hinge.id = "flap-hinge";
    hinge.kind = JointKind::Revolute;
    hinge.parent = "channel";
    hinge.child = "flap";
    hinge.lower = 0.2;
    hinge.upper = 1.0;
    hinge.mechanism = "operator";
    ASSERT_TRUE(addJoint(s, hinge).ok());
    // The saved configuration is unchanged, and stale; the current state took the new joint's
    // default (the end of its range nearest zero), recorded in the history.
    EXPECT_EQ(s.configuration("open")->state, saved);
    const std::vector<Issue> stale = staleConfigurations(s);
    ASSERT_EQ(stale.size(), 1u);
    EXPECT_EQ(stale.front().item, "open");
    EXPECT_NE(stale.front().message.find("flap-hinge: has no coordinate"), std::string::npos);
    EXPECT_FALSE(restoreConfiguration(s, "open").ok());
    EXPECT_DOUBLE_EQ(s.current.joints.at("flap-hinge"), 0.2);
    EXPECT_TRUE(s.currentConfiguration.empty());
}

TEST(ProgrammableStructure, EveryStateChangeIsRecordedWithItsFidelity)
{
    Structure s = gateStructure();
    ASSERT_TRUE(saveConfiguration(s, "open", "Open", "").ok());
    ConfigurationState closed = s.current;
    closed.joints["gate-slide"] = 0.1;
    ASSERT_TRUE(defineConfiguration(s, {"closed", "Closed", "", closed, 0}).ok());
    EXPECT_EQ(s.currentConfiguration, "open");  // defining does not move the structure
    ASSERT_TRUE(restoreConfiguration(s, "closed").ok());
    ASSERT_EQ(s.transitions.size(), 1u);
    const TransitionRecord& t = s.transitions.back();
    EXPECT_EQ(t.from, "open");
    EXPECT_EQ(t.to, "closed");
    // The designer places the structure in a state; no path is modelled.
    EXPECT_EQ(t.fidelity, TransitionFidelity::Idealized);
    EXPECT_EQ(t.cause, "designer");
    EXPECT_NE(t.details.value("geometryFrom", ""), t.details.value("geometryTo", ""));
    ASSERT_TRUE(removeConfiguration(s, "closed").ok());
    EXPECT_TRUE(s.retiredIds.count("closed"));
    EXPECT_EQ(s.transitions.back().to, "closed");  // the history keeps it
    EXPECT_FALSE(defineConfiguration(s, {"closed", "Again", "", closed, 0}).ok());
}

TEST(ProgrammableStructure, TheDocumentRoundTripsAndANewerSchemaIsRefused)
{
    Structure s = gateStructure();
    ASSERT_TRUE(saveConfiguration(s, "open", "Open", "direct transmission").ok());
    ConfigurationState closed = s.current;
    closed.joints["gate-slide"] = 0.1;
    closed.stowed.insert("cover");
    ASSERT_TRUE(setCurrentState(s, closed).ok());
    s.components[1].mass.inertia = Mat3::Identity() * 1e-4;
    const json doc = toJson(s);
    EXPECT_EQ(doc["format"], kFormat);
    EXPECT_EQ(doc["schemaVersion"], kSchemaVersion);
    auto back = structureFromJson(doc);
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(toJson(back.value()), doc);
    EXPECT_EQ(designKey(back.value()), designKey(s));
    EXPECT_EQ(back.value().current, s.current);

    json newer = doc;
    newer["schemaVersion"] = kSchemaVersion + 1;
    auto refused = structureFromJson(newer);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("newer"), std::string::npos);
    json invalid = doc;
    invalid["joints"][0]["child"] = "nothing";
    EXPECT_FALSE(structureFromJson(invalid).ok());
    json wrongKind = doc;
    wrongKind["components"][0]["kind"] = "teleporter";
    EXPECT_NE(structureFromJson(wrongKind).message().find("unknown kind"), std::string::npos);
    EXPECT_FALSE(structureFromJson(json{{"format", "something-else"}}).ok());
}

TEST(ProgrammableStructure, TheProjectKeepsItsStructuresThroughSaveAndLoad)
{
    auto project = Project::createNew("programmable");
    Structure s = gateStructure();
    ASSERT_TRUE(saveConfiguration(s, "open", "Open", "").ok());
    ASSERT_TRUE(storeStructure(*project, s).ok());
    Structure other = makeStructure("other", "Other");
    ASSERT_TRUE(storeStructure(*project, other).ok());
    auto loaded = deserializeProject(serializeProject(*project));
    ASSERT_TRUE(loaded.ok()) << loaded.message();
    auto structures = structuresOf(*loaded.value().project);
    ASSERT_TRUE(structures.ok()) << structures.message();
    ASSERT_EQ(structures.value().size(), 2u);
    EXPECT_EQ(toJson(structures.value().front()), toJson(s));
    // Storing replaces by id; an invalid structure is not stored.
    s.description = "revised";
    ASSERT_TRUE(storeStructure(*project, s).ok());
    EXPECT_EQ(structuresOf(*project).value().front().description, "revised");
    Structure broken = s;
    broken.joints[0].child = "nothing";
    EXPECT_FALSE(storeStructure(*project, broken).ok());
    ASSERT_TRUE(removeStructure(*project, "other").ok());
    EXPECT_EQ(structuresOf(*project).value().size(), 1u);
    EXPECT_FALSE(removeStructure(*project, "other").ok());
    // A project without the extension has no structures.
    EXPECT_TRUE(structuresOf(*Project::createNew()).value().empty());
}
