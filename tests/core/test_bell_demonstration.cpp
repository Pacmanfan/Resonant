// The Electric Bell demonstration's calculation (REQ-CHAT-20261128-070, RES-BELLDEMO-002, -003):
// every reading is the chain's own solution, the reconstruction along the beam follows the
// model (its charge over the electrode is the model's theta q, computed independently by
// quadrature of the strain), and the field on the face is the blocked pressure.
#include "coupling/BellDemonstration.h"
#include "coupling/ElectricBellSpatial.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;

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
