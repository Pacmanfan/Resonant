// The Electric Bell demonstration's calculation (REQ-CHAT-20261128-070, -048, RES-BELLDEMO-002, -003, -008..010):
// every reading is the chain's own solution, the reconstruction along the beam follows the
// model (its charge over the electrode is the model's theta q, computed independently by
// quadrature of the strain), and the field on the face is the blocked pressure.
#include "coupling/BellDemonstration.h"
#include "coupling/ElectricBellSpatial.h"
#include "HandBellFixture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <map>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;

using hand_bell_test::coarseBell;

namespace {

constexpr double kPi = std::numbers::pi;

BellDemonstrationOptions quick()
{
    BellDemonstrationOptions o;
    o.sweepPoints = 41;
    o.loadPoints = 31;
    o.transientPeriods = 60;
    o.transientSamples = 600;
    return o;
}

const BellDemonstration& reference()
{
    static const BellDemonstration d = [] {
        auto r = computeBellDemonstration(ElectricBellSystem::reference(), quick());
        EXPECT_TRUE(r.ok()) << r.message();
        return r.take();
    }();
    return d;
}

}  // namespace

TEST(BellDemonstration, EveryReadingIsTheChainsOwnSolution)
{
    const BellDemonstration& d = reference();
    const ElectricBellSystem s = ElectricBellSystem::reference();
    // The drive, the modal check and an operating condition, against direct solutions.
    auto direct = solveBellHarmonic(s);
    ASSERT_TRUE(direct.ok());
    EXPECT_DOUBLE_EQ(d.drive.loadPower, direct.value().loadPower);
    EXPECT_DOUBLE_EQ(std::abs(d.drive.voltage), std::abs(direct.value().voltage));
    BellSolveOptions modal;
    modal.fidelity = BellFidelity::Modal;
    modal.modes = 3;
    auto modalDirect = solveBellHarmonic(s, 0.0, modal);
    ASSERT_TRUE(modalDirect.ok());
    EXPECT_DOUBLE_EQ(d.modalDrive.loadPower, modalDirect.value().loadPower);
    ASSERT_EQ(d.conditions.size(), 3u);
    EXPECT_EQ(d.conditions.front().id, "reference");
    EXPECT_DOUBLE_EQ(d.conditions.front().result.loadPower, d.drive.loadPower);
    ElectricBellSystem tenfold = s;
    tenfold.circuit.resistance *= 10.0;
    auto loaded = solveBellHarmonic(tenfold);
    ASSERT_TRUE(loaded.ok());
    EXPECT_DOUBLE_EQ(d.conditions[2].result.loadPower, loaded.value().loadPower);
    EXPECT_NEAR(d.conditions[1].frequency, 0.95 * s.source.frequency, 1e-9);
    // The response's middle point is the drive itself.
    const BellFrequencyPoint& middle = d.response[d.response.size() / 2];
    EXPECT_NEAR(middle.frequency, s.source.frequency, 1e-9);
    EXPECT_NEAR(middle.loadPower, d.drive.loadPower, 1e-12 * d.drive.loadPower);
    // Open and short circuited, the tip amplitude peaks at the lumped model's open- and
    // short-circuit resonances, within one step of the sweep's grid.
    const double step = 2.0 * 0.15 * s.source.frequency / 40.0;
    EXPECT_NEAR(d.openPeak, d.description.model.openCircuitHz, step);
    EXPECT_NEAR(d.shortPeak, d.description.model.shortCircuitHz, step);
    // Most power and best efficiency: a closed form for weak coupling puts the best efficiency
    // near R = 1 / (omega C); the most power lies at a lower resistance here (one step of the grid).
    const double factor = std::pow(1e4, 1.0 / 30.0);
    EXPECT_LT(d.bestPowerResistance, d.bestEfficiencyResistance);
    EXPECT_NEAR(std::log(d.bestEfficiencyResistance), std::log(d.description.matchedResistance), std::log(factor) * 1.01);
    // The response from rest settles onto the steady state and balances.
    double late = 0.0;
    for (const auto& x : d.transient.samples)
        if (x.time > 0.9 * d.transient.duration)
            late = std::max(late, std::abs(x.tipDisplacement));
    EXPECT_NEAR(late, std::abs(d.drive.tipDisplacement), 0.02 * std::abs(d.drive.tipDisplacement));
    EXPECT_TRUE(d.transient.balanced);
    EXPECT_TRUE(d.steadyEnergy.withinTolerance);
    EXPECT_TRUE(d.runEnergy.withinTolerance);
    // The report carries what is shown, and no time samples.
    const nlohmann::json j = d.toJson();
    for (const char* key : {"system", "description", "acoustic", "drive", "modalDrive", "frequencyResponse", "loadSweep", "transient", "energy", "conditions",
                            "modes", "provenance"})
        EXPECT_TRUE(j.contains(key)) << key;
    EXPECT_FALSE(j["transient"].contains("samples"));
}

TEST(BellDemonstration, TheReconstructedChargeIsTheModelsCoupling)
{
    // The charge the bending strain generates on the electrode, integrated by quadrature of the
    // reconstructed strain, against the model's theta (a closed-form slope difference in
    // mechanics/PiezoelectricBeam and mechanics/ModalHarvester).
    for (const double start : {0.0, 0.2}) {
        ElectricBellSystem s = ElectricBellSystem::reference();
        s.transducers.front().electrodeStart = start;
        s.transducers.front().electrodeEnd = 0.9;
        auto r = computeBellDemonstration(s, quick());
        ASSERT_TRUE(r.ok()) << r.message();
        const BellDemonstration& d = r.value();
        const std::vector<double> q = {1.3e-5};
        EXPECT_NEAR(bellGeneratedCharge(d, BellFidelity::ReducedOrder, q), d.description.model.theta * q[0],
                    1e-10 * std::abs(d.description.model.theta * q[0]));
        const std::vector<double> qm = {1.0e-5, -2.0e-7, 4.0e-8};
        double expected = 0.0;
        for (size_t i = 0; i < qm.size(); ++i)
            expected += d.modal.theta[i] * qm[i];
        EXPECT_NEAR(bellGeneratedCharge(d, BellFidelity::Modal, qm), expected, 1e-9 * std::abs(expected));
    }
}

TEST(BellDemonstration, TheProfileFollowsTheModel)
{
    const BellDemonstration& d = reference();
    const double phase = 0.7;
    const std::vector<double> q = bellCoordinatesAt(d.drive, phase);
    const double v = bellVoltageAt(d.drive, phase);
    ASSERT_EQ(q.size(), 1u);
    EXPECT_NEAR(q[0], (d.drive.tipDisplacement * std::polar(1.0, phase)).real(), 1e-18);
    const auto profile = bellBeamProfile(d, BellFidelity::ReducedOrder, q, v, 31);
    ASSERT_EQ(profile.size(), 31u);
    EXPECT_DOUBLE_EQ(profile.front().deflection, 0.0);
    EXPECT_NEAR(profile.back().deflection, q[0], 1e-15);
    // The strain at the root's outer fibre is the chain's largest strain (its amplitude, at the
    // phase where the root strain is largest).
    const BellSection& sec = d.section;
    const double outer = std::max(sec.neutralAxis, sec.thickness() - sec.neutralAxis);
    const auto crest = bellBeamProfile(d, BellFidelity::ReducedOrder, {std::abs(d.drive.tipDisplacement)}, 0.0, 3);
    EXPECT_NEAR(std::abs(crest.front().strain) * outer / sec.offset, d.drive.maxStrain, 1e-9 * d.drive.maxStrain);
    // The field across the layer is the terminal voltage over its thickness; no field off the electrode.
    const double h = sec.top[size_t(sec.transducerLayer)] - sec.bottom[size_t(sec.transducerLayer)];
    EXPECT_NEAR(profile[10].electricField, -v / h, 1e-12 * std::abs(v / h));
    ElectricBellSystem partial = ElectricBellSystem::reference();
    partial.transducers.front().electrodeEnd = 0.5;
    auto r = computeBellDemonstration(partial, quick());
    ASSERT_TRUE(r.ok());
    const auto half = bellBeamProfile(r.value(), BellFidelity::ReducedOrder, q, v, 21);
    EXPECT_EQ(half.back().chargeDensity, 0.0);
    EXPECT_EQ(half.back().electricField, 0.0);
    EXPECT_NE(half.front().chargeDensity, 0.0);
}

TEST(BellDemonstration, RefusesWhatItCannotShow)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    s.circuit.kind = "rectifier-storage";
    s.circuit.storageCapacitance = 1e-6;
    s.circuit.diodeDrop = 0.2;
    auto r = computeBellDemonstration(s, quick());
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.message().find("rectifier"), std::string::npos);
    BellDemonstrationOptions bad = quick();
    bad.sweepPoints = 2;
    EXPECT_FALSE(computeBellDemonstration(ElectricBellSystem::reference(), bad).ok());
    bad = quick();
    bad.loadTo = bad.loadFrom;
    EXPECT_FALSE(computeBellDemonstration(ElectricBellSystem::reference(), bad).ok());
}

TEST(BellDemonstrationField, TheFieldOnTheFaceIsTheBlockedPressure)
{
    // The field the demonstration draws (REQ-CHAT-20261128-065's): on the face of a baffled
    // resonator it is the blocked pressure the chain loads the face with.
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto load = bellAcousticLoad(s);
    ASSERT_TRUE(load.ok());
    const Complex blocked = load.value().load.blockedPressure;
    acoustics::GridFrame point;
    point.origin = s.resonator.faceCentre();
    point.axisU = Vec3(1e-6, 0, 0);
    point.axisV = Vec3(0, 1e-6, 0);
    point.axisW = Vec3(0, 0, 1e-6);
    point.nu = point.nv = point.nw = 2;
    auto harmonic = bellPressureField(s, 0.0, point, "face");
    ASSERT_TRUE(harmonic.ok()) << harmonic.message();
    const std::complex<float> p = harmonic.value()->pressure[point.index(0, 0, 0)];
    EXPECT_NEAR(std::abs(Complex(p.real(), p.imag()) - blocked), 0.0, 1e-5 * std::abs(blocked));
    // From the switch-on: nothing before the sound arrives, the steady value after it has.
    const double arrival = (s.source.position - s.resonator.faceCentre()).norm() / s.medium.soundSpeed;
    auto before = bellPressureSnapshot(s, 0.9 * arrival, point);
    ASSERT_TRUE(before.ok());
    EXPECT_EQ(before.value().pressure[point.index(0, 0, 0)], 0.0f);
    const double t = arrival + 10.25 / s.source.frequency;
    auto after = bellPressureSnapshot(s, t, point);
    ASSERT_TRUE(after.ok());
    const double steady = (blocked * std::polar(1.0, 2.0 * kPi * s.source.frequency * t)).real();
    EXPECT_NEAR(after.value().pressure[point.index(0, 0, 0)], steady, 1e-4 * std::abs(blocked));
    // Behind the baffle nothing is calculated.
    acoustics::GridFrame behind = point;
    behind.origin = s.resonator.faceCentre() - Vec3(0, 0, 0.01);
    auto hidden = bellPressureSnapshot(s, t, behind);
    ASSERT_TRUE(hidden.ok());
    EXPECT_EQ(hidden.value().calculated[behind.index(0, 0, 0)], 0);
}

// --- the struck hand bell (REQ-CHAT-20261128-048, RES-BELLDEMO-008..010) -----------------------

namespace {

// Quick settings: the prime pair alone, on the coarsest grid its modes allow, a short ringing.
StruckBellOptions quickStrike()
{
    StruckBellOptions o;
    o.ringing.modes = 2;
    o.ringing.minimumFrequency = 500.0;
    o.ringing.duration = 0.3;
    o.ringing.cellSize = 0.008;
    o.ringing.threads = 4;
    o.fieldU = 12;
    o.fieldW = 9;
    o.readings = quick();
    o.detailSamples = 12000;
    return o;
}

const StruckBellDemonstration& struck()
{
    static const StruckBellDemonstration d = [] {
        auto r = computeStruckBellDemonstration(ElectricBellSystem::reference(), coarseBell(), quickStrike());
        EXPECT_TRUE(r.ok()) << r.message();
        return r.take();
    }();
    return d;
}

}  // namespace

TEST(BellDemonstration, TheBellsSurfaceIsTheBoundaryOfItsMesh)
{
    auto preview = computeStruckBellPreview(ElectricBellSystem::reference(), coarseBell(), quickStrike());
    ASSERT_TRUE(preview.ok()) << preview.message();
    const StruckBellPreview& p = preview.value();
    const HandBell& b = p.bell();
    // One element through the wall: its inner and outer faces, and the lip's and the crown's rings.
    EXPECT_EQ(p.surface.faces, 2 * b.elementsAlong * b.elementsAround + 2 * b.elementsAround);
    EXPECT_EQ(p.surface.triangles.size(), size_t(6 * p.surface.faces));
    // Closed: every edge of the triangulation is shared by exactly two triangles (the seam of the revolution included).
    std::map<std::pair<int, int>, int> edges;
    for (const auto& t : p.surface.triangles)
        for (int k = 0; k < 3; ++k) {
            const int a = t[size_t(k)], c = t[size_t((k + 1) % 3)];
            ++edges[{std::min(a, c), std::max(a, c)}];
        }
    for (const auto& [edge, count] : edges)
        ASSERT_EQ(count, 2) << "edge " << edge.first << "-" << edge.second;
    // Facing away from the wall's material: the outer face's normals point away from the axis.
    const auto& nodes = p.modes().mesh.structure.nodes;
    int outward = 0, considered = 0;
    for (const auto& t : p.surface.triangles) {
        const Vec3 c = (nodes[size_t(t[0])] + nodes[size_t(t[1])] + nodes[size_t(t[2])]) / 3.0;
        const Vec3 n = (nodes[size_t(t[1])] - nodes[size_t(t[0])]).cross(nodes[size_t(t[2])] - nodes[size_t(t[0])]);
        const double r = std::hypot(c.x(), c.y());
        const double profile = b.profile.front()[0];  // the inner lip radius: the outer face lies outside it near the lip
        if (c.z() < 0.01 && r > profile + 0.6 * b.lipThickness) {
            ++considered;
            outward += n.dot(Vec3(c.x(), c.y(), 0.0)) > 0.0;
        }
    }
    ASSERT_GT(considered, 0);
    EXPECT_EQ(outward, considered);
}

TEST(BellDemonstration, TheClapperFollowsTheStrikesRecord)
{
    auto preview = computeStruckBellPreview(ElectricBellSystem::reference(), coarseBell(), quickStrike());
    ASSERT_TRUE(preview.ok()) << preview.message();
    const StruckBellPreview& p = preview.value();
    const HandBellStrike& s = p.strike();
    const Vec3 n = p.strikeNormal(), touch = p.strikePoint() - p.bell().clapperRadius * n;
    // On its way at the strike speed, touching at t = 0.
    EXPECT_NEAR((p.clapperAt(-0.002) - touch).dot(n), -0.002 * p.bell().strikeSpeed, 1e-12);
    EXPECT_NEAR((p.clapperAt(0.0) - touch).norm(), 0.0, 1e-9);
    // During the contact pressed in by the indentation (drawn larger by the given scale).
    const size_t peak = size_t(std::max_element(s.force.begin(), s.force.end()) - s.force.begin());
    EXPECT_NEAR((p.clapperAt(s.time[peak], 100.0) - touch).dot(n), 100.0 * s.indentation[peak], 1e-12);
    // Then leaving at its own velocity: it rebounds (the strike's record says so).
    EXPECT_LT(s.clapperVelocityOut, 0.0);
    EXPECT_NEAR((p.clapperAt(s.contactDuration + 1e-3) - touch).dot(n), 1e-3 * s.clapperVelocityOut, 1e-12);
    // The strike point is on the bell's inner wall where the ringing hangs it, on the side towards the face.
    const ElectricBellSystem sys = ElectricBellSystem::reference();
    EXPECT_GT((p.strikePoint() - p.placement.origin).dot(sys.resonator.axis.normalized()), 0.0);
}

TEST(BellDemonstration, TheStruckBellsReadingsAreTheRingingsOwn)
{
    const StruckBellDemonstration& d = struck();
    const HandBellRinging& r = d.ringing;
    // The preview's modes and strike are the ringing's (the same calculation, deterministic).
    ASSERT_EQ(d.preview.modes().modes.size(), r.modes.modes.size());
    for (size_t k = 0; k < r.modes.modes.size(); ++k)
        EXPECT_DOUBLE_EQ(d.preview.modes().modes[k].frequency, r.modes.modes[k].frequency);
    EXPECT_DOUBLE_EQ(d.preview.strike().bellEnergy, r.strike.bellEnergy);
    // The bell is drawn where it rang.
    EXPECT_LT((d.preview.placement.origin - r.origin).norm(), 1e-12);
    EXPECT_LT((d.preview.placement.rotation - r.rotation).norm(), 1e-12);
    // The chain as driven is the ringing's; the tuned partial is one of its partials.
    EXPECT_DOUBLE_EQ(d.driven.resonator.length, r.chainSystem.resonator.length);
    ASSERT_GE(d.tunedPartial, 0);
    EXPECT_DOUBLE_EQ(r.partials[size_t(d.tunedPartial)].frequency, d.driven.source.frequency);
    // The finely sampled chain is the same solution: the same work and the same energy in the load.
    EXPECT_NEAR(d.detail.work, r.chain.work, 1e-9 * r.chain.work);
    EXPECT_NEAR(d.detail.useful, r.chain.useful, 1e-9 * r.chain.useful);
    EXPECT_GT(d.detail.samples.size(), r.chain.samples.size());
    // The peaks are the samples' own.
    double tip = 0.0, voltage = 0.0;
    for (const auto& x : d.detail.samples) {
        tip = std::max(tip, std::abs(x.tipDisplacement));
        voltage = std::max(voltage, std::abs(x.voltage));
    }
    EXPECT_GE(d.peakTip, tip);
    EXPECT_GE(d.peakVoltage, voltage);
    double face = 0.0;
    for (double p : r.facePressure)
        face = std::max(face, std::abs(p));
    EXPECT_DOUBLE_EQ(d.peakFacePressure, face);
    // The display grid is the ringing's field: silent before the strike ends, the sound after it.
    ASSERT_TRUE(r.fieldFrame.has_value());
    EXPECT_EQ(r.fieldFrame->pointCount(), d.field.pointCount());
    for (float x : r.fieldAt(0.5 * r.strike.contactDuration))
        EXPECT_EQ(x, 0.0f);
    double loud = 0.0;
    for (float x : r.fieldAt(0.004))
        loud = std::max(loud, double(std::abs(x)));
    EXPECT_GT(loud, 0.0);
    // With the resonator, the finely sampled chain is the coupled solve's own, and the coupled pair rings either side of the prime.
    if (r.helmholtz) {
        EXPECT_NEAR(d.detailWorkOnBeam, r.helmholtz->workOnBeam, 1e-9 * r.helmholtz->workOnBeam);
        EXPECT_LE(r.helmholtz->workOnBeam, r.helmholtz->mouthWork);  // two-way: the beam takes no more than the mouth gave
        ASSERT_EQ(d.coupledResponse.size(), d.readings.response.size());
        ASSERT_GE(d.coupledPeaks.size(), 2u);
        EXPECT_LT(d.coupledPeaks.front(), d.driven.source.frequency);
        EXPECT_GT(d.coupledPeaks.back(), d.driven.source.frequency);
    }
    // Every comparison is balanced, and the cantilever not retuned to the bell takes far less.
    for (const BellTransientResult* t : {&d.detail, &d.untuned, &d.heavierLoad, &d.withoutResonator})
        EXPECT_TRUE(t->balanced) << t->relativeResidual;
    EXPECT_LT(d.untuned.useful, 0.1 * r.chain.useful);
    // A partial's envelope at the listener: zero before it arrives, then decaying at its own rate.
    const double arrival = r.strike.contactDuration + (d.options.ringing.listener - d.bellCentre).norm() / d.system.medium.soundSpeed;
    EXPECT_EQ(struckBellPartialEnvelope(d, 0, 0.99 * arrival), 0.0);
    const double e1 = struckBellPartialEnvelope(d, 0, arrival + 0.01), e2 = struckBellPartialEnvelope(d, 0, arrival + 0.11);
    const HandBellPartial& p0 = r.partials.front();
    EXPECT_NEAR(e2 / e1, std::exp(-p0.dampingRatio * 2.0 * kPi * p0.frequency * 0.1), 1e-9);
    EXPECT_NEAR(e1, std::abs(p0.listenerTransfer * std::complex<double>(-p0.dampingRatio, 1.0) * 2.0 * kPi * p0.frequency * p0.amplitude) *
                        std::exp(-p0.dampingRatio * 2.0 * kPi * p0.frequency * 0.01), 1e-3 * e1);
    // A degenerate pair rings as one tone at the listener: its envelope is that of their sum, at most the sum of theirs.
    const double tone = struckBellToneEnvelope(d, p0.frequency, arrival + 0.01);
    double both = 0.0;
    for (size_t k = 0; k < r.partials.size(); ++k)
        if (std::abs(r.partials[k].frequency - p0.frequency) <= 1e-9 * p0.frequency)  // the partners: equal but for rounding
            both += struckBellPartialEnvelope(d, k, arrival + 0.01);
    EXPECT_GT(tone, 0.0);
    EXPECT_LE(tone, both * (1.0 + 1e-12));
    EXPECT_EQ(struckBellToneEnvelope(d, p0.frequency, 0.99 * arrival), 0.0);
}

TEST(BellDemonstration, TheStruckBellRefusesWhatItCannotShow)
{
    StruckBellOptions o = quickStrike();
    o.fieldU = 1;
    EXPECT_FALSE(computeStruckBellDemonstration(ElectricBellSystem::reference(), coarseBell(), o).ok());
    o = quickStrike();
    o.loadFactor = 0.0;
    EXPECT_FALSE(computeStruckBellDemonstration(ElectricBellSystem::reference(), coarseBell(), o).ok());
    HandBell b = coarseBell();
    b.clapperMass = 0.0;
    EXPECT_FALSE(computeStruckBellPreview(ElectricBellSystem::reference(), b, quickStrike()).ok());
}
