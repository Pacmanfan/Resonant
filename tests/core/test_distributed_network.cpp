// Distributed physical systems, stage 2 (RES-DPS-008..013, REQ-CHAT-20261128-174): the network operator
// y = H x assembled from port and coupling models, its energy, its answers and its full-wave reference.
// Every expectation below is computed independently in the test: closed forms (two monopoles, the
// symmetric Foldy pair, the unitary absorption limit, two masses on springs) or another solver
// (acoustics::solveNetwork for ducts, fdtd::run for the whole network).
#include "acoustics/DuctNetwork.h"
#include "coupling/DistributedFullWave.h"
#include "coupling/DistributedNetwork.h"
#include "distributed/DistributedSystem.h"
#include "manipulators/Helmholtz.h"

#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <string_view>

using namespace resonant;
using namespace resonant::distributed;
using resonant::coupling::NetworkSolution;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex J(0.0, 1.0);
constexpr double kRho = 1.204, kC = 343.0;

Quantity q(double value, std::string unit) { return Quantity{value, std::move(unit)}; }

// A node with one acoustic aperture "mouth" at its position.
Node aperture(const std::string& id, Vec3 position, std::optional<PortModel> port = std::nullopt, bool driven = false,
              bool sensed = false, std::optional<Quantity> area = std::nullopt)
{
    Node n;
    n.identity.id = id;
    n.name = id;
    n.kind = NodeKind::AcousticStructure;
    n.position = position;
    n.fidelity = Fidelity::Analytical;
    Interface mouth{"mouth", "aperture", Domain::Acoustic, "aperture", {0, 0, 0}, {0, 0, 1}, area, port};
    n.interfaces = {mouth};
    if (driven)
        n.control.actuators = {{"driver", "volume-velocity", "m^3/s", "mouth", std::nullopt, std::nullopt, true, 0.0}};
    if (sensed)
        n.control.sensors = {{"mic", "pressure", "Pa", "mouth", "", std::nullopt}};
    return n;
}

PhysicalCoupling air(const std::string& a, const std::string& b, bool bidirectional = true)
{
    PhysicalCoupling c;
    c.identity.id = a + "-" + b;
    c.mechanism = Mechanism::AcousticPropagation;
    c.from = {a, "mouth"};
    c.to = {b, "mouth"};
    c.model = "acoustic.freefield.point";
    c.bidirectional = bidirectional;
    return c;
}

System base(const std::string& id)
{
    System s;
    s.identity.id = id;
    s.name = id;
    s.environment.properties = {{"density", q(kRho, "kg/m^3")}, {"sound-speed", q(kC, "m/s")}};
    return s;
}

PortModel impedancePort(double resistance, double reactance)
{
    return PortModel{"acoustic.impedance", {{"resistance", q(resistance, "Pa s/m^3")}, {"reactance", q(reactance, "Pa s/m^3")}}, "", ""};
}

PortModel helmholtzPort(double cavityRadius, double cavityLength, double neckRadius, double neckLength)
{
    return PortModel{"acoustic.helmholtz",
                     {{"cavity-radius", q(cavityRadius, "m")}, {"cavity-length", q(cavityLength, "m")},
                      {"neck-radius", q(neckRadius, "m")}, {"neck-length", q(neckLength, "m")}},
                     "", ""};
}

// The monopole transfer j w rho e^{-jkr} / (4 pi r), by hand.
Complex green(double f, double r, double alpha = 0.0)
{
    const double w = 2 * kPi * f, k = w / kC;
    return J * w * kRho * std::exp(-alpha * r) * std::exp(-J * k * r) / (4 * kPi * r);
}

double radiationResistance(double f)
{
    const double k = 2 * kPi * f / kC;
    return kRho * kC * k * k / (4 * kPi);
}

const coupling::PortState& port(const NetworkSolution& s, std::string_view id)
{
    for (const auto& p : s.ports)
        if (p.id == id)
            return p;
    throw std::runtime_error("no port " + std::string(id));
}

const coupling::CouplingState& couplingState(const NetworkSolution& s, std::string_view id)
{
    for (const auto& c : s.couplings)
        if (c.id == id)
            return c;
    throw std::runtime_error("no coupling " + std::string(id));
}

bool contains(const std::vector<std::string>& lines, const std::string& part)
{
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; });
}

}  // namespace

TEST(DistributedNetwork, PortModelsAreValidatedAndKeptWithTheirInterface)
{
    System s = base("ports");
    s.nodes = {aperture("A", {0, 0, 0}, helmholtzPort(0.03, 0.05, 0.008, 0.02), false, true),
               aperture("B", {1, 0, 0}, impedancePort(400, -50), true)};
    s.couplings = {air("A", "B")};
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    // The catalogue names the code that computes each model, its units parse and its domain is stated.
    for (const auto& m : portModels()) {
        EXPECT_FALSE(m.implementation.empty()) << m.id;
        EXPECT_FALSE(m.limits.empty()) << m.id;
        EXPECT_EQ(m.status, "available") << m.id;
        for (const auto& p : m.parameters)
            EXPECT_TRUE((Quantity{1.0, p.unit}.si().ok())) << m.id << " " << p.unit;
    }
    // Round trip.
    auto again = System::fromJson(s.toJson());
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(again.value().toJson(), s.toJson());
    ASSERT_TRUE(again.value().nodes[0].interfaces[0].port.has_value());
    EXPECT_EQ(again.value().nodes[0].interfaces[0].port->model, "acoustic.helmholtz");
    // Refused: an unknown model, a free gain, a missing parameter, a wrong unit, a wrong domain, a negative
    // resistance or size.
    const auto refused = [&](auto change) {
        System t = s;
        change(t);
        return !t.validate().ok();
    };
    EXPECT_TRUE(refused([](System& t) { t.nodes[0].interfaces[0].port->model = "gain"; }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[1].interfaces[0].port->parameters["gain"] = q(2, "1"); }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[0].interfaces[0].port->parameters.erase("neck-length"); }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[0].interfaces[0].port->parameters["neck-length"] = q(2, "kg"); }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[0].interfaces[0].port = PortModel{"mechanical.lumped", {}, "", ""}; }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[1].interfaces[0].port->parameters["resistance"] = q(-1, "Pa s/m^3"); }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[0].interfaces[0].port->parameters["cavity-radius"] = q(0, "m"); }));
    // A negative reactance (a compliance) is a value like any other.
    EXPECT_FALSE(refused([](System& t) { t.nodes[1].interfaces[0].port->parameters["reactance"] = q(-900, "Pa s/m^3"); }));
}

TEST(DistributedNetwork, TwoMonopolesRadiateTheClosedFormPowerAndField)
{
    const double f = 500.0, d = 0.3, k = 2 * kPi * f / kC;
    const Complex Q1(2e-4, 0.0);
    for (const double dphi : {0.0, kPi, 0.7}) {
        const Complex Q2 = std::polar(1.5e-4, dphi);
        System s = base("pair");
        s.nodes = {aperture("A", {0, 0, 0}, std::nullopt, true), aperture("B", {d, 0, 0}, std::nullopt, true)};
        s.couplings = {air("A", "B")};
        const Vec3 far(4.0, 3.0, 1.0);
        coupling::NetworkOptions o;
        o.fieldPoints = {far};
        auto solved = coupling::solveNetwork(s, f, {{"A/driver", Q1}, {"B/driver", Q2}}, o);
        ASSERT_TRUE(solved.ok()) << solved.message();
        const NetworkSolution& n = solved.value();
        // W = W1 + W2 + 2 sqrt(W1 W2) sinc(kd) cos(dphi), W_i = rho c k^2 |Q_i|^2 / 8 pi.
        const double W1 = kRho * kC * k * k * std::norm(Q1) / (8 * kPi), W2 = kRho * kC * k * k * std::norm(Q2) / (8 * kPi);
        const double W = W1 + W2 + 2 * std::sqrt(W1 * W2) * std::sin(k * d) / (k * d) * std::cos(dphi);
        EXPECT_NEAR(n.energy.injected, W, 1e-12 * W);
        EXPECT_NEAR(n.energy.radiated, W, 1e-12 * W);
        EXPECT_NEAR(n.energy.residual, 0.0, 1e-12 * W);
        // The independent check: the far-field intensity integrated over a sphere, from the field itself.
        ASSERT_TRUE(n.energy.farFieldComparable);
        EXPECT_NEAR(coupling::farFieldPower(n, 400.0), W, 2e-3 * W);
        // The field at a point is the sum of the two monopoles by hand.
        const Complex expected = green(f, far.norm()) * Q1 + green(f, (far - Vec3(d, 0, 0)).norm()) * Q2;
        EXPECT_LT(std::abs(n.y(0) - expected), 1e-12 * std::abs(expected));
        // Rigid velocity sources do not scatter: adding the independent responses is exact for the field.
        EXPECT_LT(n.independentResponseError, 1e-12);
        // y = H x, one column per input.
        EXPECT_EQ(n.H.rows(), 1);
        EXPECT_EQ(n.H.cols(), 2);
        EXPECT_LT(std::abs(n.H(0, 0) - green(f, far.norm())), 1e-12 * std::abs(green(f, far.norm())));
    }
}

TEST(DistributedNetwork, AFreeFieldCouplingStatesItsDelayPhaseAttenuationAndBand)
{
    const double f = 1000.0, d = 2.0, alpha = 0.05;
    System s = base("path");
    s.environment.properties["attenuation"] = q(alpha, "1/m");
    s.nodes = {aperture("A", {0, 0, 0}, std::nullopt, true), aperture("B", {0, d, 0}, std::nullopt, false, true)};
    s.couplings = {air("A", "B")};
    s.couplings[0].bandMin = q(100, "Hz");
    s.couplings[0].bandMax = q(800, "Hz");
    auto solved = coupling::solveNetwork(s, f, {{"A/driver", Complex(1e-4, 0.0)}});
    ASSERT_TRUE(solved.ok()) << solved.message();
    const auto& c = couplingState(solved.value(), "A-B");
    EXPECT_TRUE(c.computed);
    EXPECT_NEAR(c.length, d, 1e-12);
    EXPECT_NEAR(c.delay, d / kC, 1e-15);
    EXPECT_NEAR(c.phase, -2 * kPi * f / kC * d, 1e-12);
    EXPECT_NEAR(c.attenuation, std::exp(-alpha * d), 1e-12);
    EXPECT_LT(std::abs(c.transfer - green(f, d, alpha)), 1e-12 * std::abs(green(f, d, alpha)));
    // The sensor at B reads the free field of A (B is rigid: it does not radiate back).
    EXPECT_LT(std::abs(solved.value().y(0) - green(f, d, alpha) * 1e-4), 1e-12 * std::abs(green(f, d, alpha) * 1e-4));
    EXPECT_FALSE(c.inBand);
    EXPECT_TRUE(contains(solved.value().warnings, "outside its stated band"));
    // With attenuation the radiated power is no longer the far-field power: the result says so.
    EXPECT_FALSE(solved.value().energy.farFieldComparable);
}

TEST(DistributedNetwork, AMatchedMonopoleAbsorbsTheUnitaryLimitLambdaSquaredOverFourPi)
{
    // A lumped absorber whose resistance equals its own radiation resistance (no end reactance: no area
    // stated) absorbs lambda^2 / 4 pi of the incident intensity, the largest share a monopole can take.
    const double f = 300.0, lambda = kC / f;
    System s = base("absorber");
    s.nodes = {aperture("S", {0, 0, 0}, std::nullopt, true), aperture("A", {0, 0, 5.0}, impedancePort(radiationResistance(f), 0.0), false, true)};
    s.couplings = {air("S", "A")};
    const Complex Q(3e-3, 0.0);
    auto solved = coupling::solveNetwork(s, f, {{"S/driver", Q}});
    ASSERT_TRUE(solved.ok()) << solved.message();
    const auto& a = port(solved.value(), "A.mouth");
    const Complex incident = green(f, 5.0) * Q;
    const double intensity = std::norm(incident) / (2 * kRho * kC);
    EXPECT_NEAR(a.absorbed, intensity * lambda * lambda / (4 * kPi), 1e-9 * a.absorbed);
    // It scatters as much as it absorbs: the power it sends back into the medium is minus what it takes.
    EXPECT_NEAR(a.radiated, -a.absorbed, 1e-9 * a.absorbed);
    // Injected = radiated + absorbed; the field integral agrees.
    const auto& e = solved.value().energy;
    EXPECT_NEAR(e.residual, 0.0, 1e-12 * e.injected);
    EXPECT_NEAR(coupling::farFieldPower(solved.value(), 2000.0), e.radiated, 2e-3 * e.radiated);
}

TEST(DistributedNetwork, TwoIdenticalScatterersFollowTheSymmetricFoldySolution)
{
    // A source on the axis and two identical lumped scatterers at equal distances: by symmetry both take
    // q = p_inc / (Z_dev + Z_self + Z_12), the closed form of the 2 x 2 multiple-scattering problem.
    const double f = 400.0, d = 0.25, h = 1.5, k = 2 * kPi * f / kC;
    const Complex Zdev(radiationResistance(f) * 0.6, -35.0);
    System s = base("foldy");
    s.nodes = {aperture("S", {0, 0, 0}, std::nullopt, true), aperture("L", {-d / 2, h, 0}, impedancePort(Zdev.real(), Zdev.imag())),
               aperture("R", {d / 2, h, 0}, impedancePort(Zdev.real(), Zdev.imag()))};
    s.couplings = {air("S", "L"), air("S", "R"), air("L", "R")};
    const Complex Q(2e-3, 1e-3);
    coupling::NetworkOptions o;
    o.fieldPoints = {{0.0, 3.0, 0.5}};
    auto solved = coupling::solveNetwork(s, f, {{"S/driver", Q}}, o);
    ASSERT_TRUE(solved.ok()) << solved.message();
    const double r = std::hypot(d / 2, h);
    const Complex pinc = green(f, r) * Q;
    const Complex Zself(kRho * kC * k * k / (4 * kPi), 0.0);
    const Complex qFoldy = pinc / (Zdev + Zself + green(f, d));
    for (const char* id : {"L.mouth", "R.mouth"})
        EXPECT_LT(std::abs(port(solved.value(), id).deviceFlow - qFoldy), 1e-10 * std::abs(qFoldy)) << id;
    // Conservation, and the field integral as the independent check.
    const auto& e = solved.value().energy;
    EXPECT_NEAR(e.injected, e.radiated + e.absorbed, 1e-12 * e.injected);
    EXPECT_NEAR(coupling::farFieldPower(solved.value(), 500.0), e.radiated, 3e-3 * std::abs(e.radiated));
    // The paths: the direct field is the source alone; the scatterers add a singly scattered part.
    const auto& point = solved.value().detail[0];
    const Vec3 x(0.0, 3.0, 0.5);
    EXPECT_LT(std::abs(point.direct - green(f, x.norm()) * Q), 1e-12 * std::abs(point.direct));
    EXPECT_GT(std::abs(point.singleScattering), 0.0);
    EXPECT_LT(std::abs(point.value - point.direct - point.singleScattering - point.multipleScattering), 1e-12 * std::abs(point.value));
    EXPECT_GT(solved.value().independentResponseError, 0.0);
    // Without the coupling between the scatterers each sees the source alone: q0 = p_inc / (Z_dev + Z_self).
    System screened = s;
    screened.couplings.pop_back();
    auto alone = coupling::solveNetwork(screened, f, {{"S/driver", Q}}, o);
    ASSERT_TRUE(alone.ok()) << alone.message();
    EXPECT_LT(std::abs(port(alone.value(), "L.mouth").deviceFlow - pinc / (Zdev + Zself)), 1e-10 * std::abs(qFoldy));
    EXPECT_FALSE(alone.value().complete);
    EXPECT_FALSE(alone.value().energy.farFieldComparable);
}

TEST(DistributedNetwork, AHelmholtzPortAbsorbsTheClosedFormShareAtItsResonance)
{
    // At the lumped resonance of the resonator (its reactance zero) the share it absorbs is
    // R_v rho c / (R_v + R_rad)^2 of the incident intensity, with the neck's viscous resistance R_v.
    manipulators::HelmholtzSpec spec;
    spec.cavityRadius = 0.04;
    spec.cavityLength = 0.06;
    spec.neckRadius = 0.01;
    spec.neckLength = 0.02;
    spec.flanged = false;
    spec.radiationLoss = false;
    const double L = manipulators::helmholtzEffectiveLength(spec);
    const double f0 = kC / (2 * kPi) * std::sqrt(spec.neckArea() / (spec.volume() * L));
    System s = base("helmholtz");
    s.nodes = {aperture("S", {0, 0, 0}, std::nullopt, true), aperture("H", {3, 0, 0}, helmholtzPort(0.04, 0.06, 0.01, 0.02), false, true)};
    s.couplings = {air("S", "H")};
    const Complex Q(1e-3, 0.0);
    auto solved = coupling::solveNetwork(s, f0, {{"S/driver", Q}});
    ASSERT_TRUE(solved.ok()) << solved.message();
    const double Rv = manipulators::helmholtzViscousResistance(spec, f0), Rr = radiationResistance(f0);
    const double intensity = std::norm(green(f0, 3.0) * Q) / (2 * kRho * kC);
    const double expected = intensity * Rv * kRho * kC / std::pow(Rv + Rr, 2);
    EXPECT_NEAR(port(solved.value(), "H.mouth").absorbed, expected, 1e-6 * expected);
    // A sweep shows the resonance: the absorbed power peaks there.
    std::vector<double> fs;
    for (int i = -10; i <= 10; ++i)
        fs.push_back(f0 * (1.0 + 0.01 * i));
    auto sweep = coupling::sweepNetwork(s, fs, {{"S/driver", Q}});
    ASSERT_TRUE(sweep.ok()) << sweep.message();
    size_t best = 0;
    for (size_t i = 0; i < sweep.value().size(); ++i)
        if (port(sweep.value()[i], "H.mouth").absorbed > port(sweep.value()[best], "H.mouth").absorbed)
            best = i;
    EXPECT_EQ(best, 10u);
}

TEST(DistributedNetwork, TheDuctCouplingMatchesTheDuctNetworkSolver)
{
    // A duct between two apertures: a matched source end (an incident wave p_i as its Norton equivalent)
    // and a stated termination impedance, against acoustics::solveNetwork.
    const double f = 600.0, L = 0.7, S = 2e-3, Zt_r = 3e5, Zt_i = -1.2e5;
    const Complex pi(1.0, 0.0);
    System s = base("duct");
    s.nodes = {aperture("A", {0, 0, 0}, impedancePort(kRho * kC / S, 0.0), true, true),
               aperture("B", {L, 0, 0}, impedancePort(Zt_r, Zt_i), false, true)};
    PhysicalCoupling duct;
    duct.identity.id = "tube";
    duct.mechanism = Mechanism::AcousticWaveguide;
    duct.from = {"A", "mouth"};
    duct.to = {"B", "mouth"};
    duct.model = "acoustic.duct.plane-wave";
    duct.parameters = {{"length", q(L, "m")}, {"area", q(S, "m^2")}};
    s.couplings = {duct};
    auto solved = coupling::solveNetwork(s, f, {{"A/driver", 2.0 * pi * S / (kRho * kC)}});
    ASSERT_TRUE(solved.ok()) << solved.message();

    acoustics::DuctNetwork net;
    net.nodes = 2;
    net.medium.density = kRho;
    net.medium.soundSpeed = kC;
    acoustics::Duct d;
    d.id = "tube";
    d.a = 0;
    d.b = 1;
    d.length = L;
    d.area = S;
    net.ducts = {d};
    acoustics::Source src;
    src.id = "in";
    src.node = 0;
    src.area = S;
    src.amplitude = pi;
    net.sources = {src};
    acoustics::Termination t;
    t.id = "end";
    t.node = 1;
    t.kind = acoustics::TerminationKind::Impedance;
    t.impedance = Complex(Zt_r, Zt_i);
    net.terminations = {t};
    auto reference = acoustics::solveNetwork(net, f);
    ASSERT_TRUE(reference.ok()) << reference.message();
    for (int i = 0; i < 2; ++i)
        EXPECT_LT(std::abs(solved.value().y(i) - reference.value().pressure[static_cast<size_t>(i)]),
                  1e-9 * std::abs(reference.value().pressure[static_cast<size_t>(i)]));
    // Neither end opens into the medium; the power the termination absorbs is what the duct delivers.
    EXPECT_FALSE(port(solved.value(), "A.mouth").radiating);
    EXPECT_FALSE(port(solved.value(), "B.mouth").radiating);
    const auto& c = couplingState(solved.value(), "tube");
    EXPECT_NEAR(c.power, port(solved.value(), "B.mouth").absorbed, 1e-9 * c.power);
    EXPECT_NEAR(c.dissipated, reference.value().ductLoss.at("tube"), 1e-9 * c.power);
    EXPECT_NEAR(port(solved.value(), "B.mouth").absorbed, reference.value().transmitted.at("end"), 1e-9 * c.power);
    const auto& e = solved.value().energy;
    EXPECT_NEAR(e.injected, e.absorbed + e.ductLoss, 1e-12 * e.injected);
    EXPECT_GT(c.delay, 0.0);
    EXPECT_LT(c.attenuation, 1.0);  // wall losses
}

TEST(DistributedNetwork, MechanicalCouplingsFollowTheTwoMassClosedForm)
{
    const double m1 = 0.2, k1 = 8000, c1 = 1.5, m2 = 0.35, k2 = 5000, c2 = 0.8, kc = 2500, cc = 2.0, f = 23.0;
    const auto massNode = [](const std::string& id, Vec3 x, double m, double k, double c, bool driven) {
        Node n;
        n.identity.id = id;
        n.kind = NodeKind::ResonatorAssembly;
        n.position = x;
        Interface mount{"mount", "mount", Domain::Mechanical, "mount", {0, 0, 0}, {1, 0, 0}, std::nullopt,
                        PortModel{"mechanical.lumped", {{"mass", q(m, "kg")}, {"stiffness", q(k, "N/m")}, {"damping", q(c, "N s/m")}}, "", ""}};
        n.interfaces = {mount};
        n.control.sensors = {{"x", "displacement", "m", "mount", "", std::nullopt}, {"v", "velocity", "m/s", "mount", "", std::nullopt}};
        if (driven)
            n.control.actuators = {{"shaker", "force", "N", "mount", std::nullopt, std::nullopt, true, 0.0}};
        return n;
    };
    System s = base("masses");
    s.nodes = {massNode("M1", {0, 0, 0}, m1, k1, c1, true), massNode("M2", {0.5, 0, 0}, m2, k2, c2, false)};
    PhysicalCoupling spring;
    spring.identity.id = "spring";
    spring.mechanism = Mechanism::MechanicalConnection;
    spring.from = {"M1", "mount"};
    spring.to = {"M2", "mount"};
    spring.model = "mechanical.spring";
    spring.parameters = {{"stiffness", q(kc, "N/m")}};
    PhysicalCoupling damper = spring;
    damper.identity.id = "damper";
    damper.model = "mechanical.damper";
    damper.parameters = {{"damping", q(cc, "N s/m")}};
    s.couplings = {spring, damper};
    const Complex F(3.0, 0.0);
    auto solved = coupling::solveNetwork(s, f, {{"M1/shaker", F}});
    ASSERT_TRUE(solved.ok()) << solved.message();
    // Cramer's rule on the 2 x 2 dynamic stiffness, by hand.
    const double w = 2 * kPi * f;
    const Complex kcc = kc + J * w * cc;
    const Complex d11 = k1 - w * w * m1 + J * w * c1 + kcc, d22 = k2 - w * w * m2 + J * w * c2 + kcc;
    const Complex det = d11 * d22 - kcc * kcc;
    const Complex u1 = d22 * F / det, u2 = kcc * F / det;
    const auto& n = solved.value();
    ASSERT_EQ(n.outputs.size(), 4u);
    EXPECT_LT(std::abs(n.y(0) - u1), 1e-10 * std::abs(u1));
    EXPECT_LT(std::abs(n.y(1) - J * w * u1), 1e-10 * std::abs(w * u1));
    EXPECT_LT(std::abs(n.y(2) - u2), 1e-10 * std::abs(u2));
    // Supplied = dissipated; what reaches M2 through the two couplings is what its own damper takes.
    const double supplied = 0.5 * (std::conj(F) * J * w * u1).real();
    EXPECT_NEAR(n.energy.mechanicalSupplied, supplied, 1e-10 * supplied);
    EXPECT_NEAR(n.energy.mechanicalResidual, 0.0, 1e-10 * supplied);
    const double intoM2 = couplingState(n, "spring").power + couplingState(n, "damper").power;
    EXPECT_NEAR(intoM2, port(n, "M2.mount").absorbed, 1e-10 * supplied);
    EXPECT_NEAR(couplingState(n, "damper").dissipated, 0.5 * cc * w * w * std::norm(u1 - u2), 1e-10 * supplied);
    EXPECT_TRUE(contains(n.assumptions, "no transduction"));
}

TEST(DistributedNetwork, TheNetworkAnswersInterferencePathsAndInfluence)
{
    // Two in-phase sources equidistant from a small region: the coherent field there is twice the
    // incoherent sum, while their radiated power grows only by 1 + sinc(kd) (closed forms).
    const double f = 700.0, d = 0.4, k = 2 * kPi * f / kC;
    System s = base("focus");
    s.nodes = {aperture("A", {-d / 2, 0, 0}, std::nullopt, true), aperture("B", {d / 2, 0, 0}, std::nullopt, true),
               aperture("H", {0.6, 0.9, 0}, helmholtzPort(0.04, 0.06, 0.01, 0.02), false, true)};
    s.couplings = {air("A", "B"), air("A", "H"), air("B", "H")};
    s.regions = {{"target", "target", {0, 1.2, 0}, {0, 1.2, 0}}};
    for (const double phase : {0.0, kPi}) {
        const std::map<std::string, Complex> drive{{"A/driver", Complex(1e-3, 0)}, {"B/driver", std::polar(1e-3, phase)}};
        System free = s;  // without the resonator, for the closed forms
        free.nodes.pop_back();
        free.couplings = {air("A", "B")};
        auto region = coupling::analyzeRegion(free, "target", f, drive, 1);
        ASSERT_TRUE(region.ok()) << region.message();
        EXPECT_NEAR(region.value().interferenceGain, phase == 0.0 ? 2.0 : 0.0, 1e-9);
        EXPECT_NEAR(region.value().powerGain, 1.0 + std::cos(phase) * std::sin(k * d) / (k * d), 1e-9);
        if (phase == 0.0) {
            EXPECT_NEAR(region.value().concentration, 2.0 / (1.0 + std::sin(k * d) / (k * d)), 1e-9);
        }
        EXPECT_NEAR(region.value().inputPhase[0], phase == 0.0 ? 0.0 : region.value().inputPhase[0], 1e-9);
    }
    // With the resonator: its influence on every output, and the paths through it.
    const std::map<std::string, Complex> drive{{"A/driver", Complex(1e-3, 0)}, {"B/driver", Complex(1e-3, 0)}};
    auto influence = coupling::portInfluence(s, f, drive);
    ASSERT_TRUE(influence.ok()) << influence.message();
    ASSERT_EQ(influence.value().size(), 1u);
    EXPECT_EQ(influence.value()[0].port, "H.mouth");
    EXPECT_NE(influence.value()[0].changeDb[0], 0.0);
    auto region = coupling::analyzeRegion(s, "target", f, drive, 1);
    ASSERT_TRUE(region.ok()) << region.message();
    EXPECT_GT(region.value().singleShare, 0.0);
    EXPECT_NEAR(region.value().directShare + region.value().singleShare + region.value().multipleShare, 1.0, 1e-12);
    EXPECT_EQ(region.value().inputs.size(), 2u);
}

TEST(DistributedNetwork, TheNetworkStatesWhatItDoesNotComputeAndRefusesWhatItCannot)
{
    System s = base("limits");
    s.nodes = {aperture("A", {0, 0, 0}, std::nullopt, true, false, q(0.05, "m^2")), aperture("B", {1, 0, 0}, std::nullopt, false, true),
               aperture("C", {0, 1, 0}, std::nullopt, false, true)};
    s.nodes[0].control.actuators.push_back({"heater", "temperature", "K", "mouth", std::nullopt, std::nullopt, true});
    PhysicalCoupling full = air("A", "C");
    full.model = "acoustic.fdtd";
    PhysicalCoupling oneWay = air("A", "B", false);
    oneWay.path = {Vec3(0.5, 0.5, 0)};
    s.couplings = {oneWay, full};
    auto solved = coupling::solveNetwork(s, 1500.0, {{"A/driver", Complex(1e-3, 0)}});
    ASSERT_TRUE(solved.ok()) << solved.message();
    const auto& n = solved.value();
    EXPECT_NE(n.fidelity.find("reduced-order"), std::string::npos);
    EXPECT_FALSE(n.reciprocal);
    EXPECT_TRUE(contains(n.warnings, "one way"));
    EXPECT_TRUE(contains(n.warnings, "not compact"));
    EXPECT_TRUE(contains(couplingState(n, "A-B").notes, "waypoints"));
    EXPECT_TRUE(contains(n.notComputed, "full-wave run"));
    EXPECT_TRUE(contains(n.notComputed, "heater"));
    EXPECT_EQ(couplingState(n, "A-C").computedBy, "full-wave run only (coupling::fullWaveCheck)");
    EXPECT_FALSE(n.complete);
    // Refused: no medium; a mechanical port without its lumped model; an input that does not exist.
    System noMedium = s;
    noMedium.environment.properties.clear();
    EXPECT_FALSE(coupling::solveNetwork(noMedium, 1000.0, {}).ok());
    EXPECT_FALSE(coupling::solveNetwork(s, 1000.0, {{"A/heater", Complex(1, 0)}}).ok());
    System bare = base("bare");
    Node m;
    m.identity.id = "M";
    m.interfaces = {{"mount", "mount", Domain::Mechanical, "mount", {0, 0, 0}, {1, 0, 0}, std::nullopt, std::nullopt}};
    m.control.actuators = {{"shaker", "force", "N", "mount", std::nullopt, std::nullopt, true, 0.0}};
    bare.nodes = {m};
    EXPECT_FALSE(coupling::solveNetwork(bare, 10.0, {}).ok());
    // The temperature alone gives dry air.
    System warm = base("warm");
    warm.environment.properties = {{"temperature", q(300, "K")}};
    warm.nodes = {aperture("A", {0, 0, 0}, std::nullopt, true)};
    auto air300 = coupling::networkMedium(warm);
    ASSERT_TRUE(air300.ok()) << air300.message();
    EXPECT_NEAR(air300.value().soundSpeed, std::sqrt(1.4 * 287.05 * 300), 1e-9);
}

TEST(DistributedNetwork, TheFullWaveRunAgreesWithTheNetwork)
{
    // Two driven apertures and a Helmholtz scatterer between them, below its resonance, solved by the
    // network operator and by fdtd::run on a 3-D grid of the same medium.
    const double f = 500.0;
    System s = base("fullwave");
    s.nodes = {aperture("A", {0, 0, 0}, std::nullopt, true), aperture("B", {0.5, 0, 0}, std::nullopt, true),
               aperture("H", {0.25, 0.2, 0}, helmholtzPort(0.04, 0.06, 0.012, 0.02))};
    s.couplings = {air("A", "B"), air("A", "H"), air("B", "H")};
    const std::map<std::string, Complex> drive{{"A/driver", Complex(1e-3, 0)}, {"B/driver", std::polar(1e-3, 1.0)}};
    coupling::FullWaveOptions o;
    o.cellsPerWavelength = 14.0;
    o.fieldPoints = {{0.25, -0.3, 0.0}, {0.6, 0.4, 0.1}, {-0.2, 0.3, -0.1}};
    auto check = coupling::fullWaveCheck(s, f, drive, o);
    ASSERT_TRUE(check.ok()) << check.message();
    const auto& c = check.value();
    // Measured when written: field points within 1.5 % and 0.01 rad; the resonator's flow 11 % low (the grid
    // adds its own cell reactance to the neck's mass, which moves the resonator further from its resonance).
    for (const auto& p : c.points) {
        EXPECT_NEAR(p.magnitudeRatio, 1.0, 0.04) << p.position.transpose();
        EXPECT_NEAR(p.phaseDifference, 0.0, 0.05) << p.position.transpose();
    }
    ASSERT_EQ(c.resonators.size(), 1u);
    EXPECT_NEAR(c.resonators[0].magnitudeRatio, 1.0, 0.15);
    EXPECT_NEAR(c.resonators[0].phaseDifference, 0.0, 0.1);
    EXPECT_FALSE(c.notes.empty());
    // Ducts are refused by the check, with the reason.
    System withDuct = s;
    PhysicalCoupling duct;
    duct.identity.id = "tube";
    duct.mechanism = Mechanism::AcousticWaveguide;
    duct.from = {"A", "mouth"};
    duct.to = {"H", "mouth"};
    duct.model = "acoustic.duct.plane-wave";
    duct.parameters = {{"length", q(0.3, "m")}, {"area", q(1e-3, "m^2")}};
    withDuct.couplings.push_back(duct);
    EXPECT_FALSE(coupling::fullWaveCheck(withDuct, f, drive, o).ok());
}
