// The Electric Bell, spatially resolved (Prompt 30, Part IV.2; REQ-CHAT-20261128-065; RES-BELL-018,
// -022): the resonator as a three-dimensional piezoelectric body against the reduced models, and
// the source's field in space.

#include "coupling/ElectricBellSpatial.h"
#include "mechanics/Laminate.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

BellSpatialOptions coarse()
{
    BellSpatialOptions o;
    o.elementsAlong = 12;
    o.elementsAcross = 1;
    o.elementsThrough = 1;
    return o;
}

}  // namespace

// Two formulations of the same resonator: three-dimensional elements with the full tensor, and
// the narrow beam with the uniaxial reduction. The reference strip is 25 times wider than it is
// thick, so it bends partly like a plate: stiffer than a narrow beam by up to 1 / (1 - nu^2) in
// EI (3 to 6 % in frequency), and more strongly coupled, by up to (1 + nu) / (1 - nu). The
// finite-element values lie between the narrow-beam values and those plate bounds: that is the
// size of the reduced models' narrow-beam error for this geometry, and it is documented.
TEST(ElectricBellSpatial, TheFiniteElementModesLieBetweenTheNarrowBeamAndThePlateBounds)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto modes = bellSpatialModes(s, 2, coarse());
    ASSERT_TRUE(modes.ok()) << modes.message();
    const auto beam = bellModalModel(s, 2).value();
    const double fsc = modes.value().shortCircuitHz[0];
    const double nu = 0.35;  // the larger of the layers' Poisson ratios
    EXPECT_GT(fsc, beam.shortCircuitHz[0]);
    EXPECT_LT(fsc, beam.shortCircuitHz[0] / std::sqrt(1 - nu * nu) * 1.01);
    EXPECT_GT(modes.value().openCircuitHz[0], fsc);
    // The device coupling of the first mode: theta_1^2 / (k_1 C) of the modal beam.
    const double beamCoupling = beam.theta[0] * beam.theta[0] / (beam.stiffness[0] * beam.capacitance);
    EXPECT_GT(modes.value().couplingSquared, beamCoupling);
    EXPECT_LT(modes.value().couplingSquared, beamCoupling * (1 + nu) / (1 - nu));
    // The second bending mode near 6.27 times the first.
    EXPECT_NEAR(modes.value().shortCircuitHz[1] / fsc, 6.27, 0.5);
    // Mesh refinement along the beam changes the first frequency by less than a percent.
    BellSpatialOptions finer = coarse();
    finer.elementsAlong = 16;
    auto refined = bellSpatialModes(s, 1, finer);
    ASSERT_TRUE(refined.ok());
    EXPECT_NEAR(refined.value().shortCircuitHz[0], fsc, 0.01 * fsc);
}

// The driven solution: the whole structure with its electrodes and the load, under the source's
// blocked pressure. Its powers balance, and at the same place between its own short- and
// open-circuit resonances it delivers the power the reduced-order model delivers at its own.
TEST(ElectricBellSpatial, TheDrivenSolutionBalancesAndAgreesWithTheReducedOrderModel)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    const auto modes = bellSpatialModes(s, 1, coarse()).value();
    const double f = std::sqrt(modes.shortCircuitHz[0] * modes.openCircuitHz[0]);
    auto solved = solveBellSpatial(s, f, coarse());
    ASSERT_TRUE(solved.ok()) << solved.message();
    const BellSpatialResult& r = solved.value();
    EXPECT_EQ(r.fidelity, BellFidelity::SpatiallyResolved);
    EXPECT_GT(r.nodes, 100);
    EXPECT_EQ(r.displacement.size(), 3 * r.nodes);
    EXPECT_TRUE(r.balanced) << r.residual;
    EXPECT_NEAR(r.inputPower, r.dampingPower + r.loadPower, 1e-6 * r.inputPower);
    EXPECT_GT(r.loadPower, 0.0);
    // The applied pressure is the blocked pressure at the middle of the face: 4 Pa.
    EXPECT_NEAR(std::abs(r.blockedPressure), 4.0, 1e-9);
    EXPECT_LT(r.nonUniformity, 0.02);
    // The load: I = V / R, P = |V|^2 / 2R.
    EXPECT_NEAR(std::abs(r.current), std::abs(r.voltage) / s.circuit.resistance, 1e-6 * std::abs(r.current));
    EXPECT_NEAR(r.loadPower, std::norm(r.voltage) / (2 * s.circuit.resistance), 1e-6 * r.loadPower);
    // Against the reduced-order model at the same place in its own resonance (no radiation there either).
    const BellDescription d = describeBell(s).value();
    BellSolveOptions quiet;
    quiet.radiation = false;
    const auto reduced = solveBellHarmonic(s, std::sqrt(d.model.shortCircuitHz * d.model.openCircuitHz), quiet).value();
    EXPECT_NEAR(r.loadPower, reduced.loadPower, 0.4 * reduced.loadPower);
    EXPECT_NEAR(std::abs(r.tipDisplacement), std::abs(reduced.tipDisplacement), 0.4 * std::abs(reduced.tipDisplacement));
    EXPECT_NEAR(std::abs(r.voltage), std::abs(reduced.voltage), 0.3 * std::abs(reduced.voltage));
    // The tip is where the motion is largest.
    EXPECT_NEAR(r.maxDisplacement, std::abs(r.tipDisplacement), 0.1 * r.maxDisplacement);
    // The label and the limits travel with the result.
    const auto j = r.toJson();
    EXPECT_EQ(j["fidelity"], "spatially resolved");
    EXPECT_NE(j["fidelityStatement"].get<std::string>().find("air is not solved"), std::string::npos);
    bool uniform = false;
    for (const auto& a : r.assumptions)
        uniform = uniform || a.find("uniform") != std::string::npos;
    EXPECT_TRUE(uniform);
    // Open and short circuit at the same frequency: no power, and a voltage only when open.
    ElectricBellSystem open = s, shorted = s;
    open.circuit.kind = "open";
    shorted.circuit.kind = "short";
    auto o = solveBellSpatial(open, f, coarse()), sc = solveBellSpatial(shorted, f, coarse());
    ASSERT_TRUE(o.ok() && sc.ok()) << o.message() << sc.message();
    EXPECT_NEAR(o.value().loadPower, 0.0, 1e-9 * r.inputPower);
    EXPECT_GT(std::abs(o.value().voltage), std::abs(r.voltage));
    EXPECT_EQ(std::abs(sc.value().voltage), 0.0);
    EXPECT_NEAR(sc.value().loadPower, 0.0, 1e-9 * r.inputPower);
}

// The static picture: the stress at the root against the beam formula sigma = E c M / EI with
// M = p b L^2 / 2, and the open-circuit voltage's order against the reduced model's.
TEST(ElectricBellSpatial, TheStaticStressAndPotentialFollowTheBeamFormulas)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    BellSpatialOptions o = coarse();
    o.elementsThrough = 2;
    auto solved = solveBellSpatial(s, 50.0, o);  // far below resonance: nearly static
    ASSERT_TRUE(solved.ok()) << solved.message();
    const BellSpatialResult& r = solved.value();
    const double p = std::abs(r.blockedPressure), L = s.resonator.length, b = s.resonator.width;
    const BellDescription d = describeBell(s).value();
    const mechanics::BeamSection section = mechanics::beamSection(d.spec.plies);
    const double moment = p * b * L * L / 2;                       // at the root
    const double curvature = moment / (section.bendingStiffness * b);
    // The largest stress is in the stiffer brass at its outer fibre: E z kappa.
    const double brass = s.resonator.layers[0].youngsModulus * section.neutralAxis * curvature;
    EXPECT_GT(r.maxVonMises, 0.4 * brass);
    EXPECT_LT(r.maxVonMises, 1.6 * brass);
    ASSERT_EQ(r.staticFields.size(), size_t(r.elements));
    // The tip deflection of a uniformly loaded cantilever: p b L^4 / (8 EI); at 50 Hz the dynamic
    // amplification is 1 / (1 - (50 / 221)^2) = 1.05.
    const double staticTip = p * b * std::pow(L, 4) / (8 * section.bendingStiffness * b);
    EXPECT_NEAR(std::abs(r.tipDisplacement), 1.05 * staticTip, 0.15 * staticTip);
    // The potential: zero on the grounded electrode, the open voltage on the other; of the order of
    // the reduced model's theta x / C for the same deflection.
    EXPECT_EQ(r.staticPotential.size(), size_t(r.nodes));
    double largest = 0.0;
    for (double v : r.staticPotential)
        largest = std::max(largest, std::abs(v));
    EXPECT_NEAR(largest, std::abs(r.staticOpenVoltage), 0.5 * largest);
    const double reducedVoltage = std::abs(d.model.theta) * staticTip / d.model.capacitance;
    EXPECT_GT(std::abs(r.staticOpenVoltage), 0.3 * reducedVoltage);
    EXPECT_LT(std::abs(r.staticOpenVoltage), 3.0 * reducedVoltage);
}

// The fields in the layers, each against what it must give: the electric field through the
// piezoelectric layer integrates to the terminal voltage, the electric displacement over the
// electrode to the terminal charge (an open circuit: to none), the strain changes sign across
// the neutral axis, and the frame places the body in the scene.
TEST(ElectricBellSpatial, TheFieldsInTheLayersAgreeWithTheTerminalsAndTheFrame)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    BellSpatialOptions o = coarse();
    o.elementsThrough = 2;
    const auto modes = bellSpatialModes(s, 1, o).value();
    const double f = std::sqrt(modes.shortCircuitHz[0] * modes.openCircuitHz[0]);
    auto solved = solveBellSpatial(s, f, o);
    ASSERT_TRUE(solved.ok()) << solved.message();
    const BellSpatialResult& r = solved.value();
    ASSERT_EQ(r.fields.size(), size_t(r.elements));
    ASSERT_EQ(r.potential.size(), size_t(r.nodes));
    const int layer = s.transducers[0].layer;
    const double tp = s.resonator.layers[size_t(layer)].thickness;
    const double area = s.resonator.length / o.elementsAlong * s.resonator.width / o.elementsAcross;
    Complex meanEz = 0.0, flux = 0.0;
    int piezo = 0;
    for (const auto& e : r.fields) {
        if (!e.piezoelectric) {
            EXPECT_EQ(e.electricField.norm(), 0.0);  // no field is computed in the elastic layers
            continue;
        }
        EXPECT_EQ(e.layer, layer);
        ++piezo;
        meanEz += e.electricField[2];
        flux += e.electricDisplacement[2] * area / double(o.elementsThrough);
        // P = D - eps_0 E: in a ceramic nearly all of D is polarization.
        EXPECT_NEAR(std::abs(e.polarization[2] - e.electricDisplacement[2]), 8.8541878128e-12 * std::abs(e.electricField[2]), 1e-9 * std::abs(e.electricDisplacement[2]));
    }
    ASSERT_EQ(piezo, o.elementsAlong * o.elementsAcross * o.elementsThrough);
    meanEz /= double(piezo);
    // From the grounded inner electrode to the outer one at the terminal voltage: the mean E_z times the thickness is -V.
    EXPECT_NEAR(std::abs(meanEz * tp + r.voltage), 0.0, 1e-6 * std::abs(r.voltage));
    // The electric displacement over the electrode carries the terminal's charge: the free charge on the
    // outer electrode is -D_z there. Summed over the element centres (a midpoint rule along the beam,
    // where D_z changes sign), to 8 % with twelve elements.
    EXPECT_NEAR(std::abs(flux + r.charge), 0.0, 0.08 * std::abs(r.charge));
    // Bending: the strain along the beam changes sign between the back face and the exposed face.
    const mechanics::PiezoElementField* back = nullptr;
    const mechanics::PiezoElementField* front = nullptr;
    for (const auto& e : r.fields)
        if (e.parameter[0] < 1.0 / o.elementsAlong) {
            if (!back || e.centre.z() < back->centre.z())
                back = &e;
            if (!front || e.centre.z() > front->centre.z())
                front = &e;
        }
    ASSERT_TRUE(back && front);
    EXPECT_LT(std::real(back->strain[0] * std::conj(front->strain[0])), 0.0);
    EXPECT_GT(r.maxStrain, 0.0);
    EXPECT_GT(r.maxStress, 0.0);
    EXPECT_GT(r.maxElectricField, std::abs(r.voltage) / tp * 0.5);
    // The reduced model's root strain at its own matching frequency, against the element centres (half an element from the root, inside the fibre).
    const BellDescription d = describeBell(s).value();
    BellSolveOptions quiet;
    quiet.radiation = false;
    const auto reduced = solveBellHarmonic(s, std::sqrt(d.model.shortCircuitHz * d.model.openCircuitHz), quiet).value();
    EXPECT_GT(r.maxStrain, 0.4 * reduced.maxStrain);
    EXPECT_LT(r.maxStrain, 1.2 * reduced.maxStrain);
    // The frame: the middle of the exposed face lands on the system's face centre, the body's z on the normal.
    const double t = s.resonator.thickness();
    EXPECT_LT((r.frame.worldPoint(Vec3(0.5 * s.resonator.length, 0.5 * s.resonator.width, t)) - s.resonator.faceCentre()).norm(), 1e-12);
    EXPECT_LT((r.frame.worldVector(Vec3::UnitZ()) - s.resonator.normal.normalized()).norm(), 1e-12);
    ElectricBellSystem turned = s;
    turned.resonator.axis = Vec3(0, 1, 0);
    turned.resonator.normal = Vec3(-1, 0, 0);
    turned.resonator.position = Vec3(0.1, 0.2, 0.3);
    const BellSpatialFrame tf = bellSpatialFrame(turned);
    EXPECT_LT((tf.worldPoint(Vec3(0.5 * s.resonator.length, 0.5 * s.resonator.width, t)) - turned.resonator.faceCentre()).norm(), 1e-12);
    EXPECT_NEAR(tf.rotation.determinant(), 1.0, 1e-12);
    EXPECT_EQ(r.toJson()["frame"]["z"][2], 1.0);
    // Open electrodes in the static picture: the electrode's net charge vanishes, the field does not.
    Complex net = 0.0;
    double total = 0.0;
    for (const auto& e : r.staticFields)
        if (e.piezoelectric) {
            net += e.electricDisplacement[2] * area / double(o.elementsThrough);
            total += std::abs(e.electricDisplacement[2]) * area / double(o.elementsThrough);
            EXPECT_EQ(e.strain.imag().norm(), 0.0);  // static: real
        }
    EXPECT_GT(total, 0.0);
    EXPECT_LT(std::abs(net), 0.06 * total);  // the same midpoint rule
}

TEST(ElectricBellSpatial, WhatTheFiniteElementModelCannotRepresentIsRefused)
{
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    auto refused = [&](auto change, const char* word) {
        ElectricBellSystem s = ref;
        change(s);
        auto m = bellSpatialModel(s, coarse());
        ASSERT_FALSE(m.ok()) << word;
        EXPECT_NE(m.message().find(word), std::string::npos) << m.message();
    };
    refused([](auto& s) { s.circuit.kind = "capacitive"; s.circuit.capacitance = 1e-8; }, "open, shorted or loaded by a resistor");
    refused([](auto& s) { s.circuit.kind = "rectifier-storage"; s.circuit.storageCapacitance = 1e-6; }, "open, shorted or loaded by a resistor");
    refused([](auto& s) { s.transducers[0].material = "a ceramic of my own"; }, "full tensor");
    refused([](auto& s) { s.resonator.rootStiffness = 1.0; }, "support of finite stiffness");
    refused([](auto& s) { s.resonator.tipMass = 1e-3; }, "tip mass");
    // A source so near that the pressure varies strongly over the face: the uniform load would misstate it.
    ElectricBellSystem near = ref;
    near.source.position = Vec3(0.0, 0.0, 0.035);
    auto solved = solveBellSpatial(near, 0.0, coarse());
    ASSERT_FALSE(solved.ok());
    EXPECT_NE(solved.message().find("varies by"), std::string::npos);
    BellSpatialOptions bad = coarse();
    bad.elementsAlong = 1;
    EXPECT_FALSE(bellSpatialModel(ref, bad).ok());
    // A partial electrode is carried into the body.
    ElectricBellSystem half = ref;
    half.transducers[0].electrodeEnd = 0.5;
    auto model = bellSpatialModel(half, coarse());
    ASSERT_TRUE(model.ok()) << model.message();
    ASSERT_TRUE(model.value().body.electrodes[1].region.has_value());
    EXPECT_EQ(model.value().body.electrodes[1].region->u1, 0.5);
}

// The source's field in space: on the baffle the image doubles it; in front, source and image
// interfere, |p| = A |e^{-jkr1}/r1 + e^{-jkr2}/r2|; behind the baffle nothing is calculated.
TEST(ElectricBellSpatial, TheSourcesFieldIsSampledInSpaceWithTheBafflesImage)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    acoustics::GridFrame frame;
    frame.origin = Vec3(-0.2, 0.0, -0.1);
    frame.axisU = Vec3(0.4, 0, 0);
    frame.axisW = Vec3(0, 0, 0.5);
    frame.axisV = Vec3(0, 0, 0);
    frame.nu = 41;
    frame.nv = 1;
    frame.nw = 51;
    auto field = bellPressureField(s, 0.0, frame, "bell");
    ASSERT_TRUE(field.ok()) << field.message();
    const auto& f = *field.value();
    EXPECT_EQ(f.frequencyHz, s.source.frequency);
    EXPECT_EQ(f.pressure.size(), frame.pointCount());
    const double k = 2 * kPi * s.source.frequency / s.medium.soundSpeed;
    int behind = 0, checked = 0;
    for (int w = 0; w < frame.nw; ++w)
        for (int u = 0; u < frame.nu; ++u) {
            const Vec3 x = frame.point(u, 0, w);
            const size_t i = frame.index(u, 0, w);
            if (x.z() < -1e-12) {
                EXPECT_EQ(f.nearSource[i], 1);
                ++behind;
                continue;
            }
            const double r1 = (x - s.source.position).norm(), r2 = (x - Vec3(s.source.position.x(), 0, -s.source.position.z())).norm();
            if (r1 < 0.01)
                continue;
            const Complex expected = s.source.amplitude * (std::exp(-kJ * k * r1) / r1 + std::exp(-kJ * k * r2) / r2);
            EXPECT_NEAR(std::abs(Complex(f.pressure[i].real(), f.pressure[i].imag()) - expected), 0.0, 1e-5 * std::abs(expected) + 1e-6);
            ++checked;
        }
    EXPECT_GT(behind, 100);
    EXPECT_GT(checked, 1000);
    EXPECT_EQ(f.metadata.solverId, "coupling.electric-bell.source-field");
    // Over a housing there is no image, and the field is the source's own everywhere.
    ElectricBellSystem housing = s;
    housing.resonator.mounting = "housing";
    auto free = bellPressureField(housing, 0.0, frame, "bell");
    ASSERT_TRUE(free.ok());
    const size_t centre = frame.index(21, 0, 10);  // x = 0.01, z = 0
    const double r = (frame.point(21, 0, 10) - s.source.position).norm();
    EXPECT_NEAR(std::abs(Complex(free.value()->pressure[centre].real(), free.value()->pressure[centre].imag())), s.source.amplitude / r, 1e-5);
    EXPECT_NEAR(std::abs(Complex(f.pressure[centre].real(), f.pressure[centre].imag())), 2 * s.source.amplitude / r, 2e-5);
}

// The source's field at an instant, from switch-on: nothing before the sound arrives, and once
// the source and its image have both arrived, the steady field Re(p e^{j omega t}) of the harmonic
// solution - two formulations of the same field (the waveform in time, the phasor).
TEST(ElectricBellSpatial, TheSnapshotShowsTheWavefrontAndThenTheSteadyField)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    acoustics::GridFrame frame;
    frame.origin = Vec3(-0.2, 0.0, -0.1);
    frame.axisU = Vec3(0.4, 0, 0);
    frame.axisW = Vec3(0, 0, 0.5);
    frame.axisV = Vec3(0, 0, 0);
    frame.nu = 21;
    frame.nv = 1;
    frame.nw = 26;
    const double c = s.medium.soundSpeed, f = s.source.frequency;
    // Early: the wavefront has travelled 0.2 m from the source.
    const double early = 0.2 / c;
    auto first = bellPressureSnapshot(s, early, frame);
    ASSERT_TRUE(first.ok()) << first.message();
    int ahead = 0, behind = 0;
    for (int w = 0; w < frame.nw; ++w)
        for (int u = 0; u < frame.nu; ++u) {
            const size_t i = frame.index(u, 0, w);
            const Vec3 x = frame.point(u, 0, w);
            if (x.z() < -1e-12) {
                EXPECT_EQ(first.value().calculated[i], 0);
                ++behind;
                continue;
            }
            const double r1 = (x - s.source.position).norm(), r2 = (x - Vec3(s.source.position.x(), 0, -s.source.position.z())).norm();
            if (r1 > 0.2 + 1e-9 && r2 > 0.2 + 1e-9) {
                EXPECT_EQ(first.value().pressure[i], 0.0f) << "ahead of the wavefront";
                ++ahead;
            }
        }
    EXPECT_GT(ahead, 50);
    EXPECT_GT(behind, 50);
    // Late: every point of the grid has the steady field.
    auto steady = bellPressureField(s, 0.0, frame, "steady");
    ASSERT_TRUE(steady.ok());
    const double late = 0.01 + std::floor(0.05 * f) / f;  // after every arrival from source and image
    auto second = bellPressureSnapshot(s, late, frame);
    ASSERT_TRUE(second.ok());
    const Complex rotation = std::exp(kJ * (2 * kPi * f * late));
    int compared = 0;
    for (size_t i = 0; i < frame.pointCount(); ++i) {
        if (!second.value().calculated[i] || steady.value()->nearSource[i])
            continue;
        const Complex p(steady.value()->pressure[i].real(), steady.value()->pressure[i].imag());
        EXPECT_NEAR(second.value().pressure[i], std::real(p * rotation), 1e-4 * std::abs(p) + 1e-6);
        ++compared;
    }
    EXPECT_GT(compared, 200);
    EXPECT_GT(second.value().maxMagnitude, 0.0);
    // An attenuating medium has no single delay: refused, not approximated.
    ElectricBellSystem lossy = s;
    lossy.medium.attenuation = 0.01;
    EXPECT_FALSE(bellPressureSnapshot(lossy, late, frame).ok());
}

// The intensity of the source's field: a monopole's is radial with |p|^2 / (2 rho c) at any
// distance (its reactive part is imaginary); on a rigid baffle the image cancels the normal
// velocity, so no power crosses the baffle.
TEST(ElectricBellSpatial, TheIntensityIsRadialInAFreeFieldAndTangentialOnTheBaffle)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    acoustics::GridFrame frame;
    frame.origin = Vec3(-0.2, -0.1, 0.0);
    frame.axisU = Vec3(0.4, 0, 0);
    frame.axisV = Vec3(0, 0.2, 0);
    frame.axisW = Vec3(0, 0, 0.4);
    frame.nu = 9;
    frame.nv = 5;
    frame.nw = 9;
    ElectricBellSystem housing = s;
    housing.resonator.mounting = "housing";
    auto free = bellIntensityField(housing, 0.0, frame);
    ASSERT_TRUE(free.ok()) << free.message();
    const double z = s.medium.impedance();
    int checked = 0;
    for (size_t i = 0; i < frame.pointCount(); ++i) {
        if (!free.value().calculated[i])
            continue;
        const Vec3 x = frame.point(int(i % 9), int((i / 9) % 5), int(i / 45));
        const Vec3 r = x - s.source.position;
        const double expected = s.source.amplitude * s.source.amplitude / (2 * z * r.squaredNorm());
        EXPECT_NEAR(free.value().intensity[i].norm(), expected, 1e-9 * expected);
        EXPECT_NEAR(free.value().intensity[i].normalized().dot(r.normalized()), 1.0, 1e-9);
        ++checked;
    }
    EXPECT_GT(checked, 300);
    auto baffled = bellIntensityField(s, 0.0, frame);
    ASSERT_TRUE(baffled.ok());
    const Vec3 n = s.resonator.normal.normalized();
    int onPlane = 0;
    for (int v = 0; v < frame.nv; ++v)
        for (int u = 0; u < frame.nu; ++u) {
            const size_t i = frame.index(u, v, 0);  // z = 0: the baffle's plane
            if (!baffled.value().calculated[i])
                continue;
            EXPECT_LT(std::abs(baffled.value().intensity[i].dot(n)), 1e-9 * baffled.value().intensity[i].norm() + 1e-15);
            ++onPlane;
        }
    EXPECT_GT(onPlane, 30);
    EXPECT_LT((bellImageExcitation(s).position - Vec3(s.source.position.x(), s.source.position.y(), -s.source.position.z())).norm(), 1e-12);
}
