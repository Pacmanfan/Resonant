// Programmable structures, stage 10 (REQ-CHAT-20261128-142, RES-PGM-045): the verification items
// of section 22 that the earlier stages did not check against an independent reference. Each
// expectation below is a closed form computed in the test from the inputs, never a value read
// back from the code under test:
//
//   22.2  a connection created and removed: the graph, its connected components, the path
//         graph's algebraic connectivity 2 (1 - cos(pi / n)), and the configurations that named it
//   22.4  one cantilever in five configurations (a switchable tip stop, a tip spring, a compliant
//         root, a hooked tip weight): Euler-Bernoulli statics, root stress, strain energy,
//         reactions, the frequency equations of each boundary condition and the exact tip
//         receptance of the beam
//   22.5  a gate that closes a branch of a T junction turns it into a quarter-wave stub: the
//         junction's 1/9 and 4/9 split open, 4 cot^2 / (1 + 4 cot^2) closed, lossless
//   22.6  a transition the drive cannot make is refused and changes nothing; a feasible one is
//         completed and kept with the project
//   22.8  a structure created and deleted through the service, as undoable steps
//   23    every capability states its fidelity class, and the classes it does not claim
#include "coupling/ProgrammableMechanics.h"
#include "coupling/ProgrammableOperations.h"
#include "coupling/ProgrammableTransitions.h"
#include "coupling/ProgrammableWaves.h"
#include "materials/Material.h"
#include "programmable/Configurations.h"
#include "programmable/Connectivity.h"
#include "programmable/Serialization.h"
#include "programmable/StructureDesign.h"
#include "programmable/TransitionPlanning.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <set>

using namespace resonant;
using namespace resonant::programmable;
using nlohmann::json;
namespace pg = resonant::programmable;

namespace {

constexpr double pi = std::numbers::pi;

// The root of f in [a, b] by bisection (f(a) and f(b) of opposite signs): the reference values
// of the frequency equations are found here, independently of the finite-element model.
double bisect(const std::function<double(double)>& f, double a, double b)
{
    double fa = f(a);
    EXPECT_LT(fa * f(b), 0.0) << "no sign change in [" << a << ", " << b << "]";
    for (int i = 0; i < 200; ++i) {
        const double m = 0.5 * (a + b);
        const double fm = f(m);
        if ((fm < 0) == (fa < 0)) {
            a = m;
            fa = fm;
        } else {
            b = m;
        }
    }
    return 0.5 * (a + b);
}

pg::Component body(const std::string& id, double mass)
{
    pg::Component c;
    c.id = id;
    c.kind = ComponentKind::PointMass;
    c.mass.mass = mass;
    return c;
}

// ---- 22.4: a cantilever whose boundary conditions and attached mass are configuration states.
// A 1 m steel bar of 20 mm square section (illustrative generic properties), clamped or on a
// compliant mount at its root; at its tip a stop that is free, sprung or clamped, and a hook
// that carries a 0.5 kg weight or not.
constexpr double L = 1.0, t = 0.02, E = 200e9, rho = 7850.0;
constexpr double A = t * t, I = t * t * t * t / 12.0;
constexpr double kTip = 8000.0;                   // N/m: equal to the cantilever's own 3 E I / L^3
constexpr double kRoot = 2.0e4, kRootTurn = 4.0e3; // N/m and N m/rad of the compliant mount
constexpr double M = 0.5;                         // kg, the tip weight
constexpr double P = 10.0;                        // N, the static load

MaterialLibrary steel()
{
    Material m{Id("steel"), "steel"};
    auto value = [](double v) {
        PropertyValue p;
        p.value = v;
        p.provenance = Provenance::Illustrative;
        p.source = "illustrative generic value for a verification test";
        return p;
    };
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Mechanical, "density", value(rho)).ok());
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Mechanical, "youngsModulus", value(E)).ok());
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Mechanical, "poissonsRatio", value(0.3)).ok());
    MaterialLibrary lib;
    EXPECT_TRUE(lib.add(m).ok());
    return lib;
}

Structure cantilever()
{
    Structure s = makeStructure("cantilever", "Reconfigurable cantilever");
    EXPECT_TRUE(addMechanism(s, {"fitter", "Fitter", MechanismKind::Manual, "", json::object(), "the mount is changed by hand"}).ok());
    EXPECT_TRUE(addMechanism(s, {"stop-latch", "Tip stop latch", MechanismKind::Actuator, "switch", {{"switchTime", 0.05}, {"switchEnergy", 0.1}}, ""}).ok());
    EXPECT_TRUE(addMechanism(s, {"hook-latch", "Hook latch", MechanismKind::Actuator, "switch", {{"switchTime", 0.05}, {"switchEnergy", 0.1}}, ""}).ok());
    pg::Component arm;
    arm.id = "arm";
    arm.kind = ComponentKind::Beam;
    arm.shape = {ShapeKind::Box, Vec3(L / 2, t / 2, t / 2), 0, 0};
    arm.frame.position = Vec3(L / 2, 0, 0);
    arm.material = {"library", "steel", "", ""};
    EXPECT_TRUE(addComponent(s, arm).ok());
    pg::Component weight = body("weight", M);
    weight.frame.position = Vec3(L, 0, 0);
    EXPECT_TRUE(addComponent(s, weight).ok());

    Connection root;
    root.id = "root";
    root.a = "arm";
    root.pointA = Vec3(-L / 2, 0, 0);
    root.b = kGround;
    root.pointB = Vec3::Zero();
    root.states = {{"clamped", Engagement::Rigid, 0, 0, 0, "bolted to the wall"},
                   {"mounted", Engagement::Compliant, kRoot, 0, kRootTurn, "on an elastomer mount"}};
    root.mechanism = "fitter";
    EXPECT_TRUE(addConnection(s, root).ok());
    Connection stop;
    stop.id = "tip-stop";
    stop.a = "arm";
    stop.pointA = Vec3(L / 2, 0, 0);
    stop.b = kGround;
    stop.pointB = Vec3(L, 0, 0);
    stop.states = {{"free", Engagement::Disconnected, 0, 0, 0, "the stop is withdrawn"},
                   {"sprung", Engagement::Compliant, kTip, 0, 0, "the stop's spring touches the tip"},
                   {"clamped", Engagement::Rigid, 0, 0, 0, "the stop's jaws grip the tip"}};
    stop.mechanism = "stop-latch";
    EXPECT_TRUE(addConnection(s, stop).ok());
    Connection hook;
    hook.id = "hook";
    hook.a = "weight";
    hook.b = "arm";
    hook.pointB = Vec3(L / 2, 0, 0);
    hook.states = {{"off", Engagement::Disconnected, 0, 0, 0, "the weight rests on its shelf"},
                   {"on", Engagement::Rigid, 0, 0, 0, "the weight hangs from the tip"}};
    hook.mechanism = "hook-latch";
    EXPECT_TRUE(addConnection(s, hook).ok());

    auto state = [&](const std::string& rootState, const std::string& stopState, const std::string& hookState) {
        ConfigurationState st = s.current;
        st.connections["root"] = rootState;
        st.connections["tip-stop"] = stopState;
        st.connections["hook"] = hookState;
        return st;
    };
    EXPECT_TRUE(defineConfiguration(s, {"cantilever", "Cantilever", "free tip", state("clamped", "free", "off"), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"sprung", "Sprung tip", "the stop's spring", state("clamped", "sprung", "off"), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"mounted", "Mounted", "compliant root", state("mounted", "free", "off"), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"held", "Held at both ends", "tip clamped", state("clamped", "clamped", "off"), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"weighted", "Weighted tip", "the weight hooked on", state("clamped", "free", "on"), 0}).ok());
    return s;
}

coupling::StructuralSettings frameSettings(const Vec3& monitorPoint)
{
    coupling::StructuralSettings settings;
    settings.frame.planar = true;
    settings.frame.elementsPerBeam = 20;
    settings.buckling = false;  // no axial load: nothing to buckle
    settings.modes = 4;
    settings.monitor = coupling::Monitor{"arm", monitorPoint, -Vec3::UnitY()};
    return settings;
}

coupling::LoadCase downAt(const Vec3& point)
{
    coupling::LoadCase load;
    load.name = "down";
    load.loads = {{"arm", point, Vec3(0, -P, 0)}};
    return load;
}

const coupling::MemberResult& armOf(const coupling::StructuralResult& r)
{
    for (const coupling::MemberResult& m : r.members)
        if (m.component == "arm")
            return m;
    static const coupling::MemberResult none;
    ADD_FAILURE() << "no member result for the arm";
    return none;
}

// ---- 22.5: a T junction of three equal square channels; the side branch has a gate 0.1 m from
// the junction that is either retracted (stowed) or shut (open area zero).
constexpr double W = 0.04, S = W * W, stub = 0.1;

pg::Component channel(const std::string& id, const Vec3& from, const Vec3& to)
{
    pg::Component c;
    c.id = id;
    c.kind = ComponentKind::Channel;
    const Vec3 d = to - from;
    c.shape = {ShapeKind::Box, Vec3(d.norm() / 2, W / 2, W / 2), 0, 0};
    c.frame.position = (from + to) / 2;
    c.frame.rotation = Vec3(0, 0, std::atan2(d.y(), d.x()));
    return c;
}

Structure tee()
{
    Structure s = makeStructure("tee", "T junction with a gate");
    EXPECT_TRUE(addMechanism(s, {"gate-drive", "Gate drive", MechanismKind::Actuator, "switch", {{"switchTime", 0.1}, {"switchEnergy", 0.2}}, ""}).ok());
    EXPECT_TRUE(addComponent(s, channel("inlet", Vec3(-0.3, 0, 0), Vec3(0, 0, 0))).ok());
    EXPECT_TRUE(addComponent(s, channel("through", Vec3(0, 0, 0), Vec3(0.3, 0, 0))).ok());
    EXPECT_TRUE(addComponent(s, channel("stub", Vec3(0, 0, 0), Vec3(0, stub, 0))).ok());
    EXPECT_TRUE(addComponent(s, channel("side", Vec3(0, stub, 0), Vec3(0, 0.4, 0))).ok());
    pg::Component gate;
    gate.id = "gate";
    gate.kind = ComponentKind::Aperture;
    gate.frame.position = Vec3(0, stub, 0);
    gate.frame.rotation = Vec3(0, 0, pi / 2);
    gate.parameters = {{"openArea", {0.0, "m^2"}}, {"thickness", {0.002, "m"}}};
    gate.stowMechanism = "gate-drive";
    EXPECT_TRUE(addComponent(s, gate).ok());
    const std::vector<std::string> names{"inlet", "through", "stub", "side"};
    for (std::size_t i = 0; i < names.size(); ++i)
        for (std::size_t k = i + 1; k < names.size(); ++k)
            EXPECT_TRUE(addAllowance(s, {names[i], names[k], "joined channels"}).ok());
    ConfigurationState open = s.current, shut = s.current;
    open.stowed = {"gate"};
    shut.stowed.clear();
    EXPECT_TRUE(defineConfiguration(s, {"open", "Gate retracted", "both branches", open, 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"shut", "Gate shut", "the through branch only", shut, 0}).ok());
    return s;
}

coupling::WaveSettings teePorts()
{
    coupling::WaveSettings w;
    w.wallLosses = false;  // the closed forms are lossless
    w.ports = {{"source", "inlet", 0, "source", 1.0}, {"through", "through", 1, "anechoic", 0}, {"side", "side", 1, "anechoic", 0}};
    return w;
}

// ---- 22.6: a 2 kg carriage on a 0.1 m horizontal guide with 1 N of Coulomb friction, driven by a
// linear actuator limited to 0.2 m/s and 1 m/s^2.
Structure carriage(double maxForce)
{
    Structure s = makeStructure("carriage", "Carriage");
    EXPECT_TRUE(addMechanism(s, {"drive", "Drive", MechanismKind::Actuator, "linear",
                                 {{"maxForce", maxForce}, {"maxSpeed", 0.2}, {"maxAcceleration", 1.0}, {"efficiency", 0.8}}, ""})
                    .ok());
    EXPECT_TRUE(addComponent(s, body("cart", 2.0)).ok());
    Joint slide;
    slide.id = "slide";
    slide.kind = JointKind::Prismatic;
    slide.parent = kGround;
    slide.child = "cart";
    slide.axis = Vec3::UnitX();
    slide.lower = 0.0;
    slide.upper = 0.1;
    slide.friction = 1.0;
    slide.mechanism = "drive";
    EXPECT_TRUE(addJoint(s, slide).ok());
    ConfigurationState home = s.current, out = s.current;
    home.joints["slide"] = 0.0;
    out.joints["slide"] = 0.1;
    EXPECT_TRUE(defineConfiguration(s, {"home", "Home", "", home, 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"out", "Out", "", out, 0}).ok());
    EXPECT_TRUE(restoreConfiguration(s, "home").ok());
    return s;
}

}  // namespace

TEST(ProgrammableVerification, AConnectionAddedAndRemovedChangesTheGraphAndTheConfigurationsThatNamedIt)
{
    // Ground - a - b - c: a spring to the ground, a switchable link a-b, a spring b-c.
    Structure s = makeStructure("chain", "Switchable chain");
    ASSERT_TRUE(addMechanism(s, {"latch", "Latch", MechanismKind::Actuator, "switch", {{"switchTime", 0.05}, {"switchEnergy", 0.1}}, ""}).ok());
    for (const char* id : {"a", "b", "c"})
        ASSERT_TRUE(addComponent(s, body(id, 1.0)).ok());
    Connection ka;
    ka.id = "ka";
    ka.a = kGround;
    ka.b = "a";
    ka.states = {{"on", Engagement::Compliant, 100, 0, 0, ""}};
    ASSERT_TRUE(addConnection(s, ka).ok());
    Connection kc;
    kc.id = "kc";
    kc.a = "b";
    kc.b = "c";
    kc.states = {{"on", Engagement::Compliant, 100, 0, 0, ""}};
    ASSERT_TRUE(addConnection(s, kc).ok());
    auto before = connectivity(s, s.current);
    ASSERT_TRUE(before.ok()) << before.message();
    const TopologyMetrics m0 = analyzeTopology(before.value());
    EXPECT_EQ(m0.nodes, 4);
    EXPECT_EQ(m0.edges, 2);
    EXPECT_EQ(m0.connectedComponents, 2);
    EXPECT_EQ(m0.detachedFromGround, (std::vector<std::string>{"b", "c"}));

    // Creation: one design revision; a switchable connection starts in its first state.
    const int revision = s.revision;
    Connection link;
    link.id = "link";
    link.a = "a";
    link.b = "b";
    link.states = {{"open", Engagement::Disconnected, 0, 0, 0, "the latch is open"}, {"locked", Engagement::Rigid, 0, 0, 0, "the latch is locked"}};
    link.mechanism = "latch";
    ASSERT_TRUE(addConnection(s, link).ok());
    EXPECT_EQ(s.revision, revision + 1);
    EXPECT_EQ(s.current.connections.at("link"), "open");
    EXPECT_EQ(analyzeTopology(connectivity(s, s.current).value()).connectedComponents, 2);  // open: no edge yet
    ConfigurationState joined = s.current;
    joined.connections["link"] = "locked";
    ASSERT_TRUE(defineConfiguration(s, {"joined", "Joined", "the chain is one", joined, 0}).ok());
    auto after = connectivity(s, joined);
    ASSERT_TRUE(after.ok());
    const TopologyMetrics m1 = analyzeTopology(after.value());
    EXPECT_EQ(m1.edges, 3);
    EXPECT_EQ(m1.connectedComponents, 1);
    EXPECT_EQ(m1.independentLoops, 0);  // a tree: every edge is a bridge
    EXPECT_EQ(m1.bridges.size(), 3u);
    // A path graph of four nodes: lambda_2 = 2 (1 - cos(pi / 4)).
    EXPECT_NEAR(m1.algebraicConnectivity, 2 * (1 - std::cos(pi / 4)), 1e-12);
    EXPECT_EQ(pathBetween(after.value(), kGround, "c"), (std::vector<std::string>{"ka", "link", "kc"}));
    const TopologyChange change = compareTopology(before.value(), after.value());
    EXPECT_EQ(change.activated, std::vector<std::string>{"link"});
    EXPECT_EQ(change.newlyAttached, (std::vector<std::string>{"b", "c"}));
    EXPECT_EQ(change.componentsBefore, 2);
    EXPECT_EQ(change.componentsAfter, 1);

    // Removal: the edge is gone from every state, the id is retired, and the configuration that
    // named the connection no longer fits the design (stale, with the reason) - it is not rewritten.
    const int defined = s.revision;  // defining the configuration was a revision of its own
    ASSERT_TRUE(removeItem(s, "link").ok());
    EXPECT_EQ(s.revision, defined + 1);
    EXPECT_TRUE(s.retiredIds.count("link"));
    EXPECT_FALSE(s.current.connections.count("link"));
    const TopologyMetrics m2 = analyzeTopology(connectivity(s, s.current).value());
    EXPECT_EQ(m2.edges, 2);
    EXPECT_EQ(m2.connectedComponents, 2);
    const std::vector<Issue> stale = staleConfigurations(s);
    ASSERT_EQ(stale.size(), 1u);
    EXPECT_EQ(stale.front().item, "joined");
    EXPECT_NE(stale.front().message.find("link"), std::string::npos) << stale.front().message;
    EXPECT_EQ(s.configuration("joined")->state.connections.at("link"), "locked");
    EXPECT_FALSE(restoreConfiguration(s, "joined").ok());
    EXPECT_FALSE(addConnection(s, link).ok());  // a retired id is never given again
}

TEST(ProgrammableVerification, ACantileverFollowsTheEulerBernoulliClosedFormsInEveryConfiguration)
{
    const Structure s = cantilever();
    ASSERT_TRUE(validateDesign(s).valid()) << validateDesign(s).summary();
    const MaterialLibrary lib = steel();
    const Vec3 tip(L / 2, 0, 0), middle(0, 0, 0);
    const double EI = E * I, c = t / 2;
    auto analyze = [&](const std::string& configuration, const Vec3& at) {
        auto r = coupling::analyzeConfiguration(s, s.configuration(configuration)->state, lib, downAt(at), frameSettings(at));
        EXPECT_TRUE(r.ok()) << configuration << ": " << r.message();
        return r.ok() ? r.value() : coupling::StructuralResult{};
    };
    // Cubic Hermite elements are exact at the nodes for point loads on a prismatic beam: the
    // tolerance is the rounding of the solve.
    auto near = [](double value, double expected) { EXPECT_NEAR(value, expected, 1e-8 * std::abs(expected)); };

    // Cantilever, tip load: P L^3 / (3 E I), the root moment P L, sigma = P L c / I,
    // U = P^2 L^3 / (6 E I).
    const coupling::StructuralResult free = analyze("cantilever", tip);
    const double dFree = P * L * L * L / (3 * EI);
    near(free.monitoredDisplacement, dFree);
    near(free.effectiveStiffness, 3 * EI / (L * L * L));
    near(armOf(free).maxStress, P * L * c / I);
    near(free.strainEnergy, P * P * L * L * L / (6 * EI));
    ASSERT_EQ(free.reactions.size(), 1u);
    EXPECT_NEAR(free.reactions.front().force.y(), P, 1e-8 * P);
    EXPECT_NEAR(std::abs(free.reactions.front().moment.z()), P * L, 1e-8 * P * L);
    near(free.mass, rho * A * L);

    // The stop's spring in parallel with the cantilever: P / (k + 3 E I / L^3); the root carries
    // what the spring does not, (P - k d) L.
    const coupling::StructuralResult sprung = analyze("sprung", tip);
    const double dSprung = P / (kTip + 3 * EI / (L * L * L));
    near(sprung.monitoredDisplacement, dSprung);
    near(armOf(sprung).maxStress, (P - kTip * dSprung) * L * c / I);
    EXPECT_GT(sprung.effectiveStiffness, free.effectiveStiffness);

    // A boundary-condition change at the root, the elastomer mount: its translation, its rotation
    // (carried to the tip by the arm's length) and the bending add up,
    // P / k_t + P L^2 / k_r + P L^3 / (3 E I). The moment at the root is unchanged.
    const coupling::StructuralResult mounted = analyze("mounted", tip);
    near(mounted.monitoredDisplacement, P / kRoot + P * L * L / kRootTurn + dFree);
    near(armOf(mounted).maxStress, P * L * c / I);
    EXPECT_LT(mounted.effectiveStiffness, free.effectiveStiffness);

    // Held at both ends, load at mid-span: P L^3 / (192 E I), end and mid-span moments P L / 8,
    // the reactions P / 2 each.
    const coupling::StructuralResult held = analyze("held", middle);
    near(held.monitoredDisplacement, P * L * L * L / (192 * EI));
    near(armOf(held).maxStress, P * L / 8 * c / I);
    near(held.strainEnergy, 0.5 * P * held.monitoredDisplacement);
    ASSERT_EQ(held.reactions.size(), 2u);
    for (const coupling::ReactionResult& r : held.reactions)
        EXPECT_NEAR(r.force.y(), P / 2, 1e-8 * P);

    // The hooked weight changes the mass and not the static stiffness (no gravity in this load case).
    const coupling::StructuralResult weighted = analyze("weighted", tip);
    near(weighted.mass, rho * A * L + M);
    near(weighted.monitoredDisplacement, dFree);
}

TEST(ProgrammableVerification, ItsModesAndForcedResponseFollowTheFrequencyEquationsOfEachConfiguration)
{
    const Structure s = cantilever();
    const MaterialLibrary lib = steel();
    const Vec3 tip(L / 2, 0, 0);
    const double EI = E * I, mBeam = rho * A * L, mu = M / mBeam;
    // f = lambda^2 / (2 pi L^2) sqrt(E I / (rho A)), lambda the first root of each equation.
    auto hz = [&](double lambda) { return lambda * lambda / (2 * pi * L * L) * std::sqrt(EI / (rho * A)); };
    const double lFree = bisect([](double x) { return 1 + std::cos(x) * std::cosh(x); }, 1.0, 3.0);
    const double lHeld = bisect([](double x) { return std::cos(x) * std::cosh(x) - 1; }, 4.0, 5.5);
    const double lWeighted = bisect(
        [&](double x) { return 1 + std::cos(x) * std::cosh(x) + mu * x * (std::cos(x) * std::sinh(x) - std::sin(x) * std::cosh(x)); }, 0.5,
        lFree);
    // A tip spring k enters as -k where a tip mass enters as M w^2: k L^3 / (E I lambda^3).
    const double kappa = kTip * L * L * L / EI;
    const double lSprung = bisect(
        [&](double x) { return 1 + std::cos(x) * std::cosh(x) - kappa / (x * x * x) * (std::cos(x) * std::sinh(x) - std::sin(x) * std::cosh(x)); },
        lFree, 3.9);
    EXPECT_NEAR(lFree, 1.8751040687, 1e-9);   // the tabulated value, as a check of the bisection
    EXPECT_NEAR(lHeld, 4.7300407449, 1e-9);
    const std::vector<std::pair<std::string, double>> expected{
        {"cantilever", hz(lFree)}, {"held", hz(lHeld)}, {"weighted", hz(lWeighted)}, {"sprung", hz(lSprung)}};
    for (const auto& [configuration, f1] : expected) {
        auto r = coupling::analyzeConfiguration(s, s.configuration(configuration)->state, lib, downAt(tip), frameSettings(tip));
        ASSERT_TRUE(r.ok()) << configuration << ": " << r.message();
        ASSERT_FALSE(r.value().frequenciesHz.empty());
        // Twenty consistent-mass elements: the discretization error of the first mode is far below 1e-5.
        EXPECT_NEAR(r.value().frequenciesHz.front(), f1, 1e-5 * f1) << configuration;
    }

    // The tip receptance of the beam, exact: L^3 / (E I lambda^3) (sin cosh - cos sinh) / (1 + cos cosh)
    // with lambda^4 = rho A w^2 L^4 / (E I); the weight adds -M w^2 to its dynamic stiffness.
    auto receptance = [&](double f, double tipMass) {
        const double w = 2 * pi * f;
        const double x = std::pow(rho * A * w * w * std::pow(L, 4) / EI, 0.25);
        const double h = L * L * L / (EI * x * x * x) * (std::sin(x) * std::cosh(x) - std::cos(x) * std::sinh(x)) / (1 + std::cos(x) * std::cosh(x));
        return std::abs(1.0 / (1.0 / h - tipMass * w * w));
    };
    const coupling::Monitor monitor{"arm", tip, Vec3::UnitY()};
    const coupling::PointLoad unit{"arm", tip, Vec3(0, 1, 0)};
    for (const auto& [configuration, tipMass, f1] : {std::tuple{"cantilever", 0.0, hz(lFree)}, std::tuple{"weighted", M, hz(lWeighted)}}) {
        const std::vector<double> f{0.5 * f1, 3.0 * f1};
        // A light modal damping (1e-4) changes the amplitude away from resonance by less than 1e-7.
        auto forced = coupling::forcedResponse(s, s.configuration(configuration)->state, lib, unit, monitor, f, 1e-4, frameSettings(tip).frame);
        ASSERT_TRUE(forced.ok()) << forced.message();
        for (std::size_t k = 0; k < f.size(); ++k) {
            const double exact = receptance(f[k], tipMass);
            EXPECT_NEAR(forced.value().amplitude[k], exact, 1e-4 * exact) << configuration << " at " << f[k] << " Hz";
        }
    }
}

TEST(ProgrammableVerification, AGateThatShutsABranchTurnsItIntoAQuarterWaveStub)
{
    const Structure s = tee();
    ASSERT_TRUE(validateDesign(s).valid()) << validateDesign(s).summary();
    const coupling::WaveSettings w = teePorts();
    const double c = w.medium.soundSpeed;
    // The lossless network refuses a duct of an exact number of half wavelengths (its two-port is
    // singular there): the frequencies avoid them for the 0.1 m stub and the 0.3 m channels.
    const double quarter = c / (4 * stub);
    const std::vector<double> f{0.35 * quarter, 0.7 * quarter, quarter, 1.4 * quarter, 1.9 * quarter};
    ASSERT_LT(f.back(), c / (2 * W));  // the plane-wave model holds below the channels' cut-off
    auto open = coupling::waveResponse(s, s.configuration("open")->state, w, f);
    auto shut = coupling::waveResponse(s, s.configuration("shut")->state, w, f);
    ASSERT_TRUE(open.ok()) << open.message();
    ASSERT_TRUE(shut.ok()) << shut.message();
    for (std::size_t k = 0; k < f.size(); ++k) {
        // Retracted: three equal channels at a junction, every frequency alike,
        // R = ((S - 2S) / 3S)^2 = 1/9, T = 4 S S / (3S)^2 = 4/9 to each branch.
        EXPECT_NEAR(open.value().reflection[k], 1.0 / 9, 1e-9);
        EXPECT_NEAR(open.value().transmission.at("through")[k], 4.0 / 9, 1e-9);
        EXPECT_NEAR(open.value().transmission.at("side")[k], 4.0 / 9, 1e-9);
        // Shut: a closed stub of length l in shunt, Y = j (S / rho c) tan(k l):
        // R = 1 / (1 + 4 cot^2(k l)), T = 4 cot^2 / (1 + 4 cot^2), nothing to the side.
        const double kl = 2 * pi * f[k] / c * stub;
        const double cot2 = std::pow(std::cos(kl) / std::sin(kl), 2);
        EXPECT_NEAR(shut.value().reflection[k], 1 / (1 + 4 * cot2), 1e-9) << f[k] << " Hz";
        EXPECT_NEAR(shut.value().transmission.at("through")[k], 4 * cot2 / (1 + 4 * cot2), 1e-9) << f[k] << " Hz";
        EXPECT_LT(shut.value().transmission.at("side")[k], 1e-12);
        // Lossless: everything incident is reflected or transmitted.
        for (const coupling::WaveResponse* r : {&open.value(), &shut.value()}) {
            EXPECT_LT(std::abs(r->absorption[k]), 1e-12);
            EXPECT_LT(std::abs(r->residual[k]), 1e-10);
        }
    }
    // The configuration-dependent resonance: the shut gate's quarter-wave stop reflects all, and
    // near the half wave the stub passes almost everything (cot(0.95 pi)^2 = 39.8: T = 0.994).
    EXPECT_LT(shut.value().transmission.at("through")[2], 1e-12);
    EXPECT_GT(shut.value().transmission.at("through")[4], 0.99);
    // The configurations differ by one named physical change: the gate, stowed by its drive.
    auto diff = compareConfigurations(s, "open", "shut");
    ASSERT_TRUE(diff.ok()) << diff.message();
    EXPECT_TRUE(diff.value().unexplained.empty());
    EXPECT_TRUE(std::any_of(diff.value().differences.begin(), diff.value().differences.end(),
                            [](const Difference& d) { return d.item == "gate" && d.mechanisms == std::vector<std::string>{"gate-drive"}; }));
}

TEST(ProgrammableVerification, AFailedTransitionChangesNothingAndACompletedOneIsKeptWithTheProject)
{
    // The drive needs m a + F_c = 2 kg x 1 m/s^2 + 1 N = 3 N while it accelerates; at 2.5 N it cannot.
    Structure weak = carriage(2.5);
    const json before = toJson(weak);
    auto plan = planTransition(weak, "home", "out");
    ASSERT_TRUE(plan.ok()) << plan.message();
    auto failed = coupling::simulateTransition(weak, plan.value());
    ASSERT_TRUE(failed.ok()) << failed.message();
    EXPECT_FALSE(failed.value().feasible);
    ASSERT_FALSE(failed.value().reasons.empty());
    EXPECT_NE(failed.value().reasons.front().find("drive"), std::string::npos) << failed.value().reasons.front();
    EXPECT_FALSE(coupling::performTransition(weak, failed.value()).ok());
    EXPECT_EQ(toJson(weak), before);  // state, configuration, history: nothing changed
    EXPECT_EQ(weak.currentConfiguration, "home");

    // A drive that can: completed at the end of the trapezoid 0.1 / 0.2 + 0.2 / 1 = 0.7 s, with
    // the friction F_c d = 0.1 J as the net work, recorded as a dynamic transition.
    Structure strong = carriage(50.0);
    auto planned = planTransition(strong, "home", "out");
    ASSERT_TRUE(planned.ok());
    EXPECT_NEAR(planned.value().duration, 0.7, 1e-12);
    auto done = coupling::simulateTransition(strong, planned.value());
    ASSERT_TRUE(done.ok());
    ASSERT_TRUE(done.value().feasible) << (done.value().reasons.empty() ? "" : done.value().reasons.front());
    EXPECT_NEAR(done.value().actuators.front().peakForce, 3.0, 0.01);
    EXPECT_NEAR(done.value().energy.actuatorWork, 0.1, 0.002);
    const std::size_t history = strong.transitions.size();
    ASSERT_TRUE(coupling::performTransition(strong, done.value()).ok());
    EXPECT_EQ(strong.currentConfiguration, "out");
    EXPECT_DOUBLE_EQ(strong.current.joints.at("slide"), 0.1);
    ASSERT_EQ(strong.transitions.size(), history + 1);
    EXPECT_EQ(strong.transitions.back().fidelity, TransitionFidelity::Dynamic);
    EXPECT_EQ(strong.transitions.back().from, "home");
    EXPECT_EQ(strong.transitions.back().to, "out");

    // The project file keeps the configuration and the transition history as they were.
    auto project = Project::createNew("verification");
    ASSERT_TRUE(storeStructure(*project, strong).ok());
    auto loaded = deserializeProject(serializeProject(*project));
    ASSERT_TRUE(loaded.ok()) << loaded.message();
    auto structures = structuresOf(*loaded.value().project);
    ASSERT_TRUE(structures.ok()) << structures.message();
    ASSERT_EQ(structures.value().size(), 1u);
    const Structure& back = structures.value().front();
    EXPECT_EQ(toJson(back), toJson(strong));
    EXPECT_EQ(back.currentConfiguration, "out");
    ASSERT_EQ(back.transitions.size(), history + 1);
    EXPECT_EQ(back.transitions.back().fidelity, TransitionFidelity::Dynamic);
    EXPECT_EQ(back.transitions.back().details, strong.transitions.back().details);
}

TEST(ProgrammableVerification, TheServiceCreatesAndDeletesAStructureThroughTheCoresChecksAsUndoableSteps)
{
    using namespace resonant::services;
    OwnedProjectHost host(Project::createNew("creation"), 2);
    Session session{host};
    host.setSession(&session);
    Services& s = session.services();
    const CallContext local{};
    auto count = [&] { return structuresOf(session.project()).value().size(); };
    ASSERT_EQ(count(), 0u);
    // Created from its document: validated, one undoable step.
    ASSERT_TRUE(s.programmable.setStructure(local, toJson(carriage(50.0))));
    ASSERT_EQ(count(), 1u);
    EXPECT_EQ(structuresOf(session.project()).value().front().configurations.size(), 2u);
    ASSERT_TRUE(s.project.undo(local));
    EXPECT_EQ(count(), 0u);
    ASSERT_TRUE(s.project.redo(local));
    EXPECT_EQ(count(), 1u);
    // A document that breaks the design is refused and stores nothing.
    json broken = toJson(carriage(50.0));
    broken["id"] = "broken";
    broken["joints"][0]["child"] = "nothing";
    EXPECT_FALSE(s.programmable.setStructure(local, broken));
    EXPECT_EQ(count(), 1u);
    // Deleted as one step, and undone.
    ASSERT_TRUE(s.programmable.deleteStructure(local, "carriage"));
    EXPECT_EQ(count(), 0u);
    ASSERT_TRUE(s.project.undo(local));
    EXPECT_EQ(count(), 1u);
}

TEST(ProgrammableVerification, EveryCapabilityStatesItsFidelityClassAndWhatItDoesNotClaim)
{
    const json catalog = coupling::programmableCatalog();
    ASSERT_TRUE(catalog.contains("fidelityClasses")) << catalog.dump();
    const json& classes = catalog["fidelityClasses"];
    std::set<std::string> vocabulary;
    for (const json& v : catalog["fidelityVocabulary"])
        vocabulary.insert(v.get<std::string>());
    // The classification of section 23, with no class outside it.
    for (const char* name : {"geometric configuration only", "kinematic transition", "dynamic mechanical transition", "quasi-static reconfiguration",
                             "fully simulated transition", "static wave analysis", "configuration-dependent wave analysis",
                             "time-dependent wave analysis", "homogenized material model", "explicit unit-cell model", "finite-structure model",
                             "experimentally calibrated", "independently validated", "graph-level connection change", "idealized switch"})
        EXPECT_TRUE(vocabulary.count(name)) << name;
    std::set<std::string> claimed;
    for (const auto& [capability, entry] : classes.items()) {
        ASSERT_TRUE(entry.contains("classes") && entry.contains("model")) << capability;
        ASSERT_FALSE(entry["classes"].empty()) << capability;
        for (const json& c : entry["classes"]) {
            EXPECT_TRUE(vocabulary.count(c.get<std::string>())) << capability << ": " << c;
            claimed.insert(c.get<std::string>());
        }
    }
    for (const char* capability : {"configuration", "designerStateChange", "connectionSwitch", "manualTransition", "actuatedTransition", "structural",
                                   "wave", "cell", "laboratory"})
        EXPECT_TRUE(classes.contains(capability)) << capability;
    // What no capability does is stated as not claimed, and no capability claims it.
    std::set<std::string> notClaimed;
    for (const json& c : catalog["notClaimed"]) {
        notClaimed.insert(c.get<std::string>());
        EXPECT_FALSE(claimed.count(c.get<std::string>())) << c;
    }
    for (const char* name : {"fully simulated transition", "time-dependent wave analysis", "experimentally calibrated", "independently validated"})
        EXPECT_TRUE(notClaimed.count(name)) << name;
    for (const std::string& v : vocabulary)
        EXPECT_TRUE(claimed.count(v) || notClaimed.count(v)) << v << " is neither claimed nor disclaimed";
    // The classes agree with what the models report: an actuated transition is simulated as
    // rigid-body dynamics, a manual one only kinematically.
    EXPECT_EQ(classes["actuatedTransition"]["classes"], json::array({"dynamic mechanical transition"}));
    EXPECT_EQ(classes["manualTransition"]["classes"], json::array({"kinematic transition"}));
    Structure strong = carriage(50.0);
    auto planned = planTransition(strong, "home", "out");
    ASSERT_TRUE(planned.ok());
    auto done = coupling::simulateTransition(strong, planned.value());
    ASSERT_TRUE(done.ok());
    EXPECT_EQ(done.value().fidelity.rfind("dynamic", 0), 0u) << done.value().fidelity;
    EXPECT_EQ(classes["wave"]["model"], coupling::WaveResponse{}.fidelity);
    EXPECT_EQ(classes["structural"]["model"], coupling::StructuralResult{}.fidelity);
}
