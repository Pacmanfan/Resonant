// Programmable computational topologies (REQ-CHAT-20261128-146, RES-PHC-021..024): the physical
// graph of a configuration, configurations compared on one operation, and transitions with
// their parametric work, actuator energy, settling and measurement time.
#include "computing/ComputingDesign.h"
#include "coupling/ComputingTopology.h"
#include "programmable/Configurations.h"
#include "programmable/StructureDesign.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::computing;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

json pairDevice()
{
    return {{"id", "pair"},
            {"backend", "mechanical.lumped-network"},
            {"network",
             {{"nodes",
               json::array({{{"id", "r1"}, {"kind", "mass-resonator"}, {"physicalRef", "plate A"}, {"parameters", {{"mass", 0.1}, {"stiffness", 39478.4}, {"damping", 0.5}}}},
                            {{"id", "r2"}, {"kind", "mass-resonator"}, {"physicalRef", "plate B"}, {"parameters", {{"mass", 0.1}, {"stiffness", 56848.9}, {"damping", 0.5}}}}})},
              {"couplings", json::array({{{"id", "k12"}, {"kind", "spring"}, {"from", "r1"}, {"to", "r2"}, {"parameters", {{"stiffness", 2000.0}}}, {"physicalRef", "link"}},
                                         {{"id", "same-frame"}, {"kind", "abstract"}, {"from", "r1"}, {"to", "r2"}}})},
              {"inputs", json::array({{{"id", "in1"}, {"node", "r1"}, {"quantity", "force"}}})},
              {"outputs", json::array({{{"id", "out1"}, {"node", "r1"}, {"quantity", "displacement"}}, {{"id", "out2"}, {"node", "r2"}, {"quantity", "displacement"}}})}}}};
}

json resonatorDevice()
{
    const double m = 0.1, k = m * std::pow(2.0 * kPi * 100.0, 2), c = 2.0 * kPi * 2.0 * m;
    return {{"id", "one"},
            {"backend", "mechanical.lumped-network"},
            {"network",
             {{"nodes", json::array({{{"id", "r"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", m}, {"stiffness", k}, {"damping", c}}}}})},
              {"inputs", json::array({{{"id", "f"}, {"node", "r"}, {"quantity", "force"}}})},
              {"outputs", json::array({{{"id", "v"}, {"node", "r"}, {"quantity", "velocity"}}})}}}};
}

PhysicalComputingDesign design()
{
    json task = {{"id", "t"},
                 {"representations", json::array({{{"id", "x"}, {"kind", "signal"}}, {{"id", "y"}, {"kind", "signal"}}})},
                 {"operations", json::array({{{"id", "bp"}, {"kind", "frequency-selective-filter"}, {"inputs", {"x"}}, {"outputs", {"y"}},
                                              {"parameters", {{"filterType", "band-pass"}, {"centerFrequency", 100.0}, {"bandwidth", 2.0}}},
                                              {"precision", {{"metric", "relative-rms"}, {"tolerance", 1e-3}}}}})}};
    const double k = 0.1 * std::pow(2.0 * kPi * 110.0, 2);
    json j = {{"format", kDesignFormat},
              {"version", 1},
              {"id", "topologies"},
              {"task", task},
              {"devices", json::array({pairDevice(), resonatorDevice()})},
              {"configurations",
               json::array({{{"id", "on"}, {"device", "pair"}},
                            {{"id", "off"}, {"device", "pair"}, {"disabledCouplings", {"k12"}}},
                            {{"id", "stiff"}, {"device", "pair"}, {"couplingParameters", {{"k12", {{"stiffness", 4000.0}}}}}},
                            {{"id", "heavy"}, {"device", "pair"}, {"nodeParameters", {{"r2", {{"mass", 0.2}}}}}},
                            {{"id", "nominal"}, {"device", "one"}},
                            {{"id", "detuned"}, {"device", "one"}, {"nodeParameters", {{"r", {{"stiffness", k}}}}}}})}};
    auto d = designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    for (const auto& i : validateDesign(d.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

}  // namespace

TEST(ComputingTopology, TheGraphKeepsAbstractConnectivityApartFromPhysicalCouplings)
{
    const auto d = design();
    auto t = computingTopology(d, "on");
    ASSERT_TRUE(t) << t.message();
    const json& edges = t.value()["edges"];
    ASSERT_EQ(edges.size(), 2u);
    EXPECT_EQ(edges[0]["class"], "mechanical connection");
    EXPECT_EQ(edges[0]["builds"], "an element of the model");
    EXPECT_EQ(edges[1]["class"], "abstract connectivity");
    EXPECT_FALSE(edges[1]["physical"].get<bool>());
    EXPECT_EQ(t.value()["nodes"][0]["physicalRef"], "plate A");
    // The coupling coefficient of the model: k_12 = kc / sqrt((k1 + kc)(k2 + kc)), one, from the spring only.
    const json& c = t.value()["couplingCoefficients"];
    ASSERT_EQ(c.size(), 1u);
    EXPECT_NEAR(c[0]["stiffnessCoupling"].get<double>(), 2000.0 / std::sqrt((39478.4 + 2000.0) * (56848.9 + 2000.0)), 1e-12);
    // The effective transfer at each natural frequency, input to every output.
    EXPECT_EQ(t.value()["effectiveTransfer"].size(), 4u);
    // Switched off, the spring builds nothing and no coefficient remains.
    auto off = computingTopology(d, "off");
    ASSERT_TRUE(off);
    EXPECT_EQ(off.value()["edges"][0]["builds"], "nothing: switched off in this configuration");
    EXPECT_TRUE(off.value()["couplingCoefficients"].empty());
    EXPECT_NE(t.value()["key"], off.value()["key"]);
}

TEST(ComputingTopology, ConfigurationsOfOneStructureAreComparedOnOneOperation)
{
    const auto d = design();
    OperationRequest q;
    q.operation = "bp";
    q.timeDomain = false;
    q.outputChannel = "v";
    for (int i = 0; i <= 4000; ++i)
        q.frequenciesHz.push_back(80.0 + 0.01 * i);
    auto r = compareConfigurations(d, q, {"nominal", "detuned"});
    ASSERT_TRUE(r) << r.message();
    const json& rows = r.value()["configurations"];
    ASSERT_EQ(rows.size(), 2u);
    // The nominal resonator is the requested band-pass; detuned by 10 % it is not.
    EXPECT_TRUE(rows[0]["realizes"].get<bool>()) << rows[0]["metric"].dump();
    EXPECT_FALSE(rows[1]["realizes"].get<bool>());
    EXPECT_NEAR(rows[1]["headline"].get<double>(), 110.0, 0.01);
    EXPECT_NE(rows[0]["key"], rows[1]["key"]);
    EXPECT_FALSE(compareConfigurations(d, q, {"nominal"}));
}

TEST(ComputingTopology, ATransitionCostsParametricWorkActuatorEnergySettlingAndMeasurement)
{
    const auto d = design();
    TransitionOptions o;
    o.rateLimit = 50.0;          // the change takes 20 ms
    o.powerPerUnitRate = 0.4;    // W per (1/s): an illustrative actuator, stated as such
    o.amplitude = 1.0;           // N at r1
    auto r = simulateTransition(d, "on", "stiff", o);
    ASSERT_TRUE(r) << r.message();
    const json& t = r.value();
    EXPECT_EQ(t["changes"].size(), 1u);
    EXPECT_EQ(t["changes"][0]["element"], "k12");
    EXPECT_NEAR(t["timeline"]["changeEnds"].get<double>() - t["timeline"]["changeStarts"].get<double>(), 0.02, 1e-3);
    // The ledger closes: external + parametric = change of stored + dissipated.
    EXPECT_LT(t["ledger"]["residual"].get<double>(), 1e-6);
    // Before and long after the change the integrated motion is each configuration's phasor solution.
    EXPECT_NEAR(t["steady"]["before"]["measured"].get<double>() / t["steady"]["before"]["predicted"].get<double>(), 1.0, 0.01);
    EXPECT_NEAR(t["steady"]["after"]["measured"].get<double>() / t["steady"]["after"]["predicted"].get<double>(), 1.0, 0.01);
    // It settles, and the cost names its parts.
    ASSERT_FALSE(t["cost"]["settlingTime"].is_null());
    EXPECT_GT(t["cost"]["settlingTime"].get<double>(), 0.0);
    EXPECT_GT(t["cost"]["actuatorEnergy"].get<double>(), 0.0);
    EXPECT_NEAR(t["cost"]["measurementOverhead"].get<double>(), 8.0 / t["drive"]["frequencyHz"].get<double>(), 1e-12);
    // The actuator's own consumption: power per unit rate times the rate over the travel, 0.4 W s per unit = 0.4 J.
    EXPECT_NEAR(t["cost"]["actuatorEnergy"].get<double>(), 0.4, 0.02);

    // An instantaneous change: its parametric work is the jump of the coupling spring's energy,
    // (k_to - k_from) (x1 - x2)^2 / 2 at that instant, which the ledger finds.
    TransitionOptions jump;
    jump.amplitude = 1.0;
    auto i = simulateTransition(d, "on", "off", jump);
    ASSERT_TRUE(i) << i.message();
    EXPECT_TRUE(i.value()["actuator"]["instantaneous"].get<bool>());
    EXPECT_TRUE(i.value()["cost"]["actuatorEnergy"].is_null());
    EXPECT_LT(i.value()["ledger"]["residual"].get<double>(), 1e-6);
    EXPECT_LE(i.value()["changes"][0]["parametricWorkOfTheChange"].get<double>(), 1e-12);  // removing a strained spring releases its energy

    // Refusals: a change of mass, identical configurations, another device.
    auto heavy = simulateTransition(d, "on", "heavy", o);
    ASSERT_FALSE(heavy);
    EXPECT_NE(heavy.message().find("no tunable mass"), std::string::npos);
    EXPECT_FALSE(simulateTransition(d, "on", "on", o));
    EXPECT_FALSE(simulateTransition(d, "on", "nominal", o));
}

TEST(ComputingTopology, AProgrammableStructuresConfigurationsBecomeComputingConfigurations)
{
    // Prompt 35's description: two plates and a link between them that a solenoid engages
    // (compliant, 3 kN/m) or releases (disconnected).
    namespace pg = resonant::programmable;
    pg::Structure s = pg::makeStructure("plates", "Two plates and a switchable link");
    ASSERT_TRUE(pg::addMechanism(s, {"solenoid", "Link solenoid", pg::MechanismKind::Actuator, "solenoid", json::object(), ""}).ok());
    for (const char* id : {"plate A", "plate B"}) {
        pg::Component c;
        c.id = id;
        c.name = id;
        c.kind = pg::ComponentKind::RigidBody;
        c.shape = {pg::ShapeKind::Box, Vec3(0.05, 0.05, 0.005), 0, 0};
        c.frame.position = Vec3(std::string(id) == "plate B" ? 0.2 : 0.0, 0, 0);  // side by side, apart
        c.mass.mass = 0.12;
        ASSERT_TRUE(pg::addComponent(s, c).ok());
    }
    pg::Connection link;
    link.id = "link";
    link.a = "plate A";
    link.b = "plate B";
    link.pointA = Vec3(0.1, 0, 0);  // the link's ends meet midway between the plates
    link.pointB = Vec3(-0.1, 0, 0);
    link.states = {{"engaged", pg::Engagement::Compliant, 3000.0, 0.0, 0.0, "the solenoid presses the spring in"},
                   {"released", pg::Engagement::Disconnected, 0.0, 0.0, 0.0, "the solenoid retracts"},
                   {"locked", pg::Engagement::Rigid, 0.0, 0.0, 0.0, "a pin locks the plates"}};
    link.mechanism = "solenoid";
    ASSERT_TRUE(pg::addConnection(s, link).ok());
    pg::Configuration engaged{"engaged", "Engaged", "a coupled pair", s.current, 0};
    engaged.state.connections["link"] = "engaged";
    pg::Configuration released{"released", "Released", "two independent resonators", s.current, 0};
    released.state.connections["link"] = "released";
    pg::Configuration locked{"locked", "Locked", "one body", s.current, 0};
    locked.state.connections["link"] = "locked";
    for (const pg::Configuration* c : {&engaged, &released, &locked}) {
        const Status st = pg::defineConfiguration(s, *c);
        ASSERT_TRUE(st.ok()) << st.message();
    }

    auto d = design();
    d.devices[0].network.nodes[0].physicalRef = "plate A";
    d.devices[0].network.nodes[1].physicalRef = "plate B";
    auto a = configurationFromProgrammable(d, "pair", s, "engaged", "from-engaged");
    auto b = configurationFromProgrammable(d, "pair", s, "released", "from-released");
    ASSERT_TRUE(a) << a.message();
    ASSERT_TRUE(b) << b.message();
    EXPECT_EQ(a.value().couplingParameters["k12"]["stiffness"]["value"], 3000.0);
    EXPECT_EQ(a.value().nodeParameters["r1"]["mass"]["value"], 0.12);  // the component's mass
    EXPECT_EQ(b.value().disabledCouplings, std::vector<std::string>{"k12"});
    EXPECT_EQ(a.value().provenance.derivedFrom.front(), pg::designKey(s));
    // A rigid bond is not a spring of the lumped network.
    auto c = configurationFromProgrammable(d, "pair", s, "locked", "from-locked");
    ASSERT_FALSE(c);
    EXPECT_NE(c.message().find("rigid"), std::string::npos);
    // The mapped configurations are ordinary ones: the transition between them is computed.
    d.configurations.push_back(a.value());
    d.configurations.push_back(b.value());
    ASSERT_TRUE(validateDesign(d).empty());
    TransitionOptions o;
    o.rateLimit = 20.0;
    auto t = simulateTransition(d, "from-engaged", "from-released", o);
    ASSERT_TRUE(t) << t.message();
    EXPECT_LT(t.value()["ledger"]["residual"].get<double>(), 1e-6);
}
