// Distributed physical systems, stage 1 (RES-DPS-002..006, REQ-CHAT-20261128-173): nodes with a
// physical identity, physical couplings computed by named physical models, information channels
// kept apart from them, and the project extension.
#include "distributed/DistributedSystem.h"
#include "foundation/Dimensions.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "scene/SceneObject.h"

#include <gtest/gtest.h>

#include <set>

using namespace resonant;
using namespace resonant::distributed;

namespace {

Quantity q(double value, std::string unit) { return Quantity{value, std::move(unit)}; }

Node acousticNode(const std::string& id, Vec3 position)
{
    Node n;
    n.identity.id = id;
    n.name = "acoustic node " + id;
    n.kind = NodeKind::AcousticStructure;
    n.position = position;
    n.fidelity = Fidelity::Analytical;
    n.solvers = {"acoustic.freefield.point"};
    n.interfaces = {{"mouth", "radiating aperture", Domain::Acoustic, "aperture", {0, 0, 0}, {1, 0, 0}, q(4e-4, "m^2"), std::nullopt},
                    {"radio", "controller port", Domain::Information, "port", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt},
                    {"mount", "base mount", Domain::Mechanical, "mount", {0, 0, -0.1}, {0, 0, -1}, std::nullopt, std::nullopt}};
    n.boundaries = {{"mount", "clamped", std::nullopt, ""}};
    n.control.sensors = {{"mic", "pressure", "Pa", "mouth", "electret microphone at the aperture", std::nullopt}};
    n.control.actuators = {{"driver", "volume-velocity", "m^3/s", "mouth", -1e-4, 1e-4, false, 0.0}};
    n.state = {{"pressure", q(0.0, "Pa"), Origin::Simulated, 0.0, "acoustic.freefield.point"},
               {"pressure", q(0.01, "Pa"), Origin::Measured, 0.0, "mic"},
               {"pressure", q(0.008, "Pa"), Origin::Estimated, 0.0, "local-estimator"}};
    return n;
}

PhysicalCoupling air(const std::string& id, const std::string& a, const std::string& b)
{
    PhysicalCoupling c;
    c.identity.id = id;
    c.mechanism = Mechanism::AcousticPropagation;
    c.from = {a, "mouth"};
    c.to = {b, "mouth"};
    c.model = "acoustic.freefield.point";
    c.bandMin = q(200, "Hz");
    c.bandMax = q(2, "kHz");
    return c;
}

InformationChannel radio(const std::string& id, const std::string& from, std::vector<std::string> to)
{
    InformationChannel c;
    c.identity.id = id;
    c.from = from;
    c.to = std::move(to);
    c.carries = {MessageKind::Measurement, MessageKind::ControlProposal};
    c.latency = q(2, "ms");
    c.lossProbability = 0.01;
    return c;
}

// Four acoustic nodes on a square around a target; air joins A-B, B-C, C-D; radio joins A-B and
// C-A; D is physically coupled but deaf to messages.
System square()
{
    System s;
    s.identity.id = "square";
    s.name = "four nodes around a target";
    s.environment.properties = {{"density", q(1.204, "kg/m^3")}, {"sound-speed", q(343, "m/s")},
                                {"temperature", q(293.15, "K")}};
    s.nodes = {acousticNode("A", {0, 0, 0}), acousticNode("B", {1, 0, 0}), acousticNode("C", {1, 1, 0}),
               acousticNode("D", {0, 1, 0})};
    s.nodes[3].interfaces.erase(s.nodes[3].interfaces.begin() + 1);  // D has no message port
    s.couplings = {air("AB", "A", "B"), air("BC", "B", "C"), air("CD", "C", "D")};
    s.channels = {radio("radioAB", "A", {"B"}), radio("radioCA", "C", {"A"})};
    s.regions = {{"target", "target region", {0.4, 0.4, -0.05}, {0.6, 0.6, 0.05}}};
    Objective focus;
    focus.identity.id = "focus";
    focus.kind = "focus";
    focus.region = "target";
    focus.metrics = {"target-pressure", "sidelobe-level", "control-energy"};
    focus.frequency = q(686, "Hz");
    s.objectives = {focus};
    s.nodes[0].control.objectives = {"focus"};
    PolicyDeclaration policy;
    policy.id = "phase-follow";
    policy.kind = "cooperative-rule";
    policy.measurements = {"mic"};
    policy.actuators = {"driver"};
    policy.messages = {MessageKind::Measurement};
    policy.updateRateHz = 50.0;
    policy.failureBehaviour = "hold the last command";
    s.nodes[0].control.policy = policy;
    return s;
}

std::string messageOf(const System& s)
{
    const Status st = s.validate();
    return st.ok() ? std::string() : st.message();
}

}  // namespace

TEST(DistributedArchitecture, AFourNodeNetworkIsDescribedAndKeptInTheProject)
{
    const System s = square();
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    Workspace w;
    w.systems = {s};
    auto again = Workspace::fromJson(w.toJson());
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(again.value().toJson(), w.toJson());
    auto project = Project::createNew("distributed");
    ASSERT_TRUE(storeWorkspace(*project, w).ok());
    auto loaded = deserializeProject(serializeProject(*project));
    ASSERT_TRUE(loaded.ok()) << loaded.message();
    auto stored = workspaceOf(*loaded.value().project);
    ASSERT_TRUE(stored.ok()) << stored.message();
    EXPECT_EQ(stored.value().toJson(), w.toJson());
    // The simulated, measured and estimated values of one quantity stay three values.
    const auto& state = stored.value().systems[0].nodes[0].state;
    ASSERT_EQ(state.size(), 3u);
    EXPECT_EQ(state[0].origin, Origin::Simulated);
    EXPECT_EQ(state[1].origin, Origin::Measured);
    EXPECT_EQ(state[2].origin, Origin::Estimated);
    // An empty workspace removes the extension; an invalid one is refused and stores nothing.
    Workspace broken = w;
    broken.systems[0].couplings[0].model = "gain";
    EXPECT_FALSE(storeWorkspace(*project, broken).ok());
    EXPECT_EQ(workspaceOf(*project).value().toJson(), w.toJson());
    ASSERT_TRUE(storeWorkspace(*project, Workspace{}).ok());
    EXPECT_FALSE(project->extensions.contains(kExtension));
    // A document from a newer schema is refused rather than misread.
    auto newer = w.toJson();
    newer["version"] = kSchemaVersion + 1;
    EXPECT_FALSE(Workspace::fromJson(newer).ok());
}

TEST(DistributedArchitecture, PhysicalCouplingAndInformationExchangeAreSeparateRelations)
{
    const System s = square();
    // The four cases, each from the couplings and channels alone.
    EXPECT_EQ(relation(s, "A", "B"), Relation::Both);             // air and radio
    EXPECT_EQ(relation(s, "B", "C"), Relation::PhysicalOnly);     // air, no radio
    EXPECT_EQ(relation(s, "A", "C"), Relation::InformationOnly);  // radio, no air path of its own
    EXPECT_EQ(relation(s, "A", "D"), Relation::Independent);
    EXPECT_EQ(physicalNeighbours(s, "B"), (std::vector<std::string>{"A", "C"}));
    EXPECT_EQ(informationSources(s, "A"), (std::vector<std::string>{"C"}));
    EXPECT_TRUE(informationSources(s, "D").empty());  // D knows nothing it is not told: nothing

    // A digital channel is not a physical coupling and cannot name one.
    System digital = square();
    digital.channels[0].couplings = {"AB"};
    EXPECT_NE(messageOf(digital).find("digital channel"), std::string::npos) << messageOf(digital);
    // A wave-mediated channel must travel through couplings of its kind that join its ends.
    System acoustic = square();
    acoustic.channels[0].transport = Transport::Acoustic;
    EXPECT_NE(messageOf(acoustic).find("must name the physical couplings"), std::string::npos);
    acoustic.channels[0].couplings = {"AB"};
    EXPECT_TRUE(acoustic.validate().ok()) << messageOf(acoustic);
    acoustic.channels[0].couplings = {"CD"};
    EXPECT_NE(messageOf(acoustic).find("carries a signal from 'A' to 'B'"), std::string::npos) << messageOf(acoustic);
    System mechanical = square();
    mechanical.channels[0].transport = Transport::Mechanical;
    mechanical.channels[0].couplings = {"AB"};
    EXPECT_NE(messageOf(mechanical).find("cannot travel through"), std::string::npos) << messageOf(mechanical);
    // A node without a message port can neither send nor receive messages.
    System deaf = square();
    deaf.channels.push_back(radio("radioAD", "A", {"D"}));
    EXPECT_NE(messageOf(deaf).find("no message port"), std::string::npos);
}

TEST(DistributedArchitecture, ACouplingIsComputedByAPhysicalModelNeverByAFreeGain)
{
    System s = square();
    s.couplings[0].model = "gain";
    EXPECT_NE(messageOf(s).find("never by a free gain"), std::string::npos);
    s = square();
    s.couplings[0].parameters["gain"] = q(2.0, "1");
    EXPECT_NE(messageOf(s).find("'gain' is not a parameter"), std::string::npos);
    // A mechanical spring between two mounts: its stiffness is required, in a unit of N/m.
    s = square();
    PhysicalCoupling spring;
    spring.identity.id = "frame";
    spring.mechanism = Mechanism::MechanicalConnection;
    spring.from = {"A", "mount"};
    spring.to = {"D", "mount"};
    spring.model = "mechanical.spring";
    s.couplings.push_back(spring);
    EXPECT_NE(messageOf(s).find("needs the parameter 'stiffness'"), std::string::npos);
    s.couplings.back().parameters["stiffness"] = q(3.0, "m");
    EXPECT_NE(messageOf(s).find("not a unit of N/m"), std::string::npos);
    s.couplings.back().parameters["stiffness"] = q(3.0, "kN/m");
    EXPECT_TRUE(s.validate().ok()) << messageOf(s);
    EXPECT_EQ(relation(s, "A", "D"), Relation::PhysicalOnly);
    // The model joins interfaces of its own domain, under its own mechanism.
    s.couplings.back().to = {"D", "mouth"};
    EXPECT_NE(messageOf(s).find("joins mechanical interfaces"), std::string::npos) << messageOf(s);
    s = square();
    s.couplings[0].mechanism = Mechanism::AcousticWaveguide;
    EXPECT_NE(messageOf(s).find("is a acoustic-propagation model"), std::string::npos) << messageOf(s);
    s = square();
    s.couplings[0].bandMax = q(2, "m");
    EXPECT_NE(messageOf(s).find("not a unit of Hz"), std::string::npos);
}

TEST(DistributedArchitecture, TheCouplingCatalogueNamesWhatComputesEachModel)
{
    std::set<std::string> ids;
    for (const auto& m : couplingModels()) {
        EXPECT_TRUE(ids.insert(m.id).second) << m.id;
        EXPECT_FALSE(m.implementation.empty()) << m.id;
        EXPECT_FALSE(m.limits.empty()) << m.id;
        EXPECT_TRUE(m.status == "available" || m.status == "interface") << m.id;
        for (const auto& p : m.parameters)
            EXPECT_TRUE(parseUnit(p.unit).ok()) << m.id << " " << p.unit;
    }
    // The acoustic models the network calculation starts from are the existing solvers.
    for (const char* id : {"acoustic.freefield.point", "acoustic.duct.plane-wave", "acoustic.fdtd", "mechanical.spring"})
        ASSERT_TRUE(couplingModel(id) && couplingModel(id)->status == "available") << id;
    // What has no solver says so.
    EXPECT_EQ(couplingModel("electromagnetic.near-field")->status, "interface");
    for (const auto& metric : objectiveMetrics())
        EXPECT_TRUE(parseUnit(metric.unit).ok()) << metric.id;
}

TEST(DistributedArchitecture, LocalControlDeclaresOnlyWhatTheNodeHas)
{
    System s = square();
    s.nodes[0].control.policy->measurements = {"thermometer"};
    EXPECT_NE(messageOf(s).find("which no sensor of the node provides"), std::string::npos);
    s = square();
    s.nodes[0].control.policy->actuators = {"valve"};
    EXPECT_NE(messageOf(s).find("is not an actuator of the node"), std::string::npos);
    s = square();
    s.nodes[3].control.policy = s.nodes[0].control.policy;  // D needs messages but has no port
    EXPECT_NE(messageOf(s).find("no message port"), std::string::npos);
    s = square();
    s.nodes[0].control.policy->kind = "magic";
    EXPECT_NE(messageOf(s).find("not a kind of local policy"), std::string::npos);
    s = square();
    s.nodes[0].control.actuators[0].minimum = 1.0;
    EXPECT_NE(messageOf(s).find("minimum above its maximum"), std::string::npos);
    // An objective must be measurable.
    s = square();
    s.objectives[0].metrics.clear();
    EXPECT_NE(messageOf(s).find("must be measurable"), std::string::npos);
    s = square();
    s.objectives[0].metrics = {"happiness"};
    EXPECT_NE(messageOf(s).find("is not a metric"), std::string::npos);
    s = square();
    s.nodes[1].identity.id = "A";
    EXPECT_NE(messageOf(s).find("must be unique"), std::string::npos);
}

TEST(DistributedArchitecture, WhatANodeIsMadeOfIsReferencedInTheProjectNotCopied)
{
    auto project = Project::createNew("references");
    ASSERT_TRUE(project->scene.insert(std::make_unique<SceneObject>(Id("enclosure-a"), "box")).ok());
    System s = square();
    s.nodes[0].models = {{"scene-object", "enclosure-a", 0, "geometry"}};
    s.nodes[1].models = {{"scene-object", "enclosure-missing", 0, "geometry"},
                         {"fpcm-region", "region-1", 0, "programmable-region"},
                         {"computing-device", "rapn-1", 0, "signal-processor"}};
    ASSERT_TRUE(s.validate().ok()) << messageOf(s);
    const auto unresolved = unresolvedReferences(s, *project);
    ASSERT_EQ(unresolved.size(), 3u);
    EXPECT_NE(unresolved[0].find("enclosure-missing' is not in the project"), std::string::npos) << unresolved[0];
    EXPECT_NE(unresolved[1].find("region-1' is not in the project"), std::string::npos) << unresolved[1];
    EXPECT_NE(unresolved[2].find("cannot be checked"), std::string::npos) << unresolved[2];
    s.nodes[0].models[0].kind = "anything";
    EXPECT_NE(messageOf(s).find("not a kind of model"), std::string::npos);
}
