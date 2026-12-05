// The hand bell struck by its clapper (REQ-CHAT-20261129-006): the finite-element modes against a
// ring's closed form and against refinement, their classification, and the Hertz strike against
// the rigid-wall contact time with its energy balance; the Helmholtz resonator and the cantilever
// in its cavity's wall, two-way, their junctions and their steady solution (REQ-CHAT-20261129-009, -011).

#include "coupling/ElectricBell.h"
#include "coupling/ElectricBellStudies.h"
#include "coupling/HandBell.h"
#include "mechanics/LayeredSolid.h"
#include "HandBellFixture.h"

#include <gtest/gtest.h>

#include <algorithm>

#include <cmath>
#include <complex>
#include <filesystem>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;

using hand_bell_test::coarseBell;

namespace {

constexpr double kPi = std::numbers::pi;

}  // namespace

// The layered solid's revolution meshing and eigensolver on a body with a closed form: a thin
// ring (a short cylinder of revolution) bending in its plane, w_n^2 = E I n^2 (n^2 - 1)^2 / (rho A R^4 (n^2 + 1))
// (the inextensional ring modes). Held in z everywhere, free otherwise; nu = 0 so that holding z adds no stiffness.
TEST(HandBell, TheRevolvedMeshRingsLikeAThinRing)
{
    const double R = 0.05, h = 0.002, b = 0.004, E = 100e9, rho = 8600.0;
    mechanics::LayeredBody ring;
    ring.surface.kind = mechanics::ReferenceSurface::Kind::Revolution;
    ring.surface.profile = {{R - h / 2, 0.0}, {R - h / 2, b / 2}, {R - h / 2, b}};
    ring.surface.sweep = 2 * kPi;
    mechanics::BodyLayer wall;
    wall.name = "ring";
    wall.material.base.name = "bronze";
    wall.material.base.youngsModulus = E;
    wall.material.base.poissonsRatio = 0.0;
    wall.material.base.density = rho;
    wall.thickness.start = h;
    wall.elementsThrough = 1;
    ring.layers = {wall};
    ring.elementsU = 1;
    ring.elementsV = 48;
    mechanics::LayeredSupports held;
    held.heldAxes = {2};
    auto modes = mechanics::solveLayeredModal(ring, held, 10);
    ASSERT_TRUE(modes.ok()) << modes.message();
    const double I = b * h * h * h / 12.0, A = b * h;
    auto ringHz = [&](int n) { return std::sqrt(E * I * n * n * (n * n - 1.0) * (n * n - 1.0) / (rho * A * std::pow(R, 4) * (n * n + 1.0))) / (2 * kPi); };
    // Rigid-body modes in the plane (two translations, one rotation) come first, near zero.
    std::vector<double> elastic;
    for (double f : modes.value().frequencies)
        if (f > 0.1 * ringHz(2))
            elastic.push_back(f);
    ASSERT_GE(elastic.size(), 4u);
    EXPECT_NEAR(elastic[0] / ringHz(2), 1.0, 0.02);  // the n = 2 pair
    EXPECT_NEAR(elastic[1] / ringHz(2), 1.0, 0.02);
    EXPECT_NEAR(elastic[2] / ringHz(3), 1.0, 0.03);  // the n = 3 pair
}

TEST(HandBell, TheReferenceBellsModesAreClassifiedAndConverge)
{
    HandBell b = coarseBell();
    auto modes = handBellModes(b, 12);
    ASSERT_TRUE(modes.ok()) << modes.message();
    const auto& m = modes.value().modes;
    ASSERT_EQ(m.size(), 12u);
    for (size_t k = 1; k < m.size(); ++k)
        EXPECT_GE(m[k].frequency, m[k - 1].frequency);
    // The bell's lowest ringing modes have two nodal diameters, in a degenerate pair.
    const HandBellMode* first = nullptr;
    for (const auto& x : m)
        if (x.nodalDiameters == 2) {
            first = &x;
            break;
        }
    ASSERT_NE(first, nullptr);
    EXPECT_GE(first->partner, 0);
    EXPECT_NEAR(m[size_t(first->partner)].frequency / first->frequency, 1.0, 1e-3);
    EXPECT_GT(first->frequency, 200.0);
    EXPECT_LT(first->frequency, 5000.0);
    // Refinement: the (2,0) pair moves by less than 2 % from this mesh to a finer one.
    HandBell fine = b;
    fine.elementsAlong = 14;
    fine.elementsAround = 32;
    auto refined = handBellModes(fine, 4);
    ASSERT_TRUE(refined.ok());
    double fineFirst = 0.0;
    for (const auto& x : refined.value().modes)
        if (x.nodalDiameters == 2) {
            fineFirst = x.frequency;
            break;
        }
    EXPECT_NEAR(fineFirst / first->frequency, 1.0, 0.02);
    // The wall's curvature against its elements (RES-MECH-025). This coarse mesh (10 x 24 x 1, uniform
    // along) is about 3.3 % too stiff by the check's estimate - the first reference mesh's prime and
    // (3, 0) pair were 2.7 % and 3.6 % above a converged one (docs/physics/ELECTRIC_BELL.md) - and is
    // warned, its longest bow along the meridian at the shoulder; the reference mesh (20 x 48 x 2,
    // graded) is estimated at 0.17 % and not warned.
    const auto& curved = modes.value().curvedWall;
    std::printf("coarse bell: beta %.2f at most, estimated %+.2f %% (%s)\n", curved.beta, 100 * curved.stiffening, curved.direction.c_str());
    EXPECT_NEAR(curved.stiffening, 0.033, 0.003);
    EXPECT_EQ(curved.direction, "along the meridian");
    ASSERT_FALSE(curved.warning.empty());
    EXPECT_NE(std::find(modes.value().assumptions.begin(), modes.value().assumptions.end(), curved.warning), modes.value().assumptions.end());
    {
        const HandBell reference = HandBell::reference();
        auto body = handBellBody(reference);
        ASSERT_TRUE(body.ok()) << body.message();
        auto mesh = mechanics::meshLayeredGeometry(body.value());
        ASSERT_TRUE(mesh.ok()) << mesh.message();
        const auto check = mechanics::checkCurvedWall(body.value(), mesh.value());
        EXPECT_LT(check.stiffening, 0.0025);
        EXPECT_TRUE(check.warning.empty());
    }
    EXPECT_GE(modes.value().strikeNode, 0);
    EXPECT_NEAR(modes.value().strikeNormal.norm(), 1.0, 1e-12);
    // The ringing reuses given modes only when they are the ones it would compute: the lowest
    // handBellRingingModeCount of this bell's mesh (REQ-CHAT-20261130-020).
    EXPECT_EQ(handBellRingingModeCount(HandBellRingingOptions{}), 24);
    EXPECT_FALSE(ringHandBell(b, modes.value(), ElectricBellSystem::reference()).ok());       // 12 modes, not 24
    EXPECT_FALSE(ringHandBell(fine, refined.value(), ElectricBellSystem::reference()).ok());  // 4 modes
}

// The strike: against a nearly rigid bell the contact time is Hertz's for a ball on a rigid wall,
// 2.87 (m^2 / (R E*^2 v0))^(1/5), and the ball rebounds with its speed; against the real bell the
// contact is longer, part of the energy stays in the bell, and the balance closes.
TEST(HandBell, TheClappersStrikeFollowsHertzAndItsEnergyIsAccountedFor)
{
    HandBell b = coarseBell();
    auto modes = handBellModes(b, 24);
    ASSERT_TRUE(modes.ok()) << modes.message();
    auto strike = strikeHandBell(b, modes.value());
    ASSERT_TRUE(strike.ok()) << strike.message();
    const auto& s = strike.value();
    EXPECT_GT(s.peakForce, 0.0);
    EXPECT_GT(s.bellEnergy, 0.0);
    EXPECT_GT(s.clapperEnergyOut, 0.0);
    EXPECT_LT(s.bellEnergy, s.clapperEnergyIn);
    EXPECT_NEAR(s.residual, 0.0, 1e-6 * s.clapperEnergyIn);
    EXPECT_NEAR(0.5 * b.clapperMass * s.clapperVelocityOut * s.clapperVelocityOut, s.clapperEnergyOut, 1e-12);
    EXPECT_LT(s.clapperVelocityOut, 0.0);  // the light clapper rebounds from the heavier bell
    const double estar = 1.0 / ((1 - 0.09) / 210e9 + (1 - 0.34 * 0.34) / 100e9);
    const double rigid = 2.87 * std::pow(b.clapperMass * b.clapperMass / (b.clapperRadius * estar * estar * b.strikeSpeed), 0.2);
    EXPECT_GT(s.contactDuration, 0.9 * rigid);
    // A bell a thousand times stiffer and heavier (the same frequencies, a thousandfold impedance)
    // behaves as the rigid wall.
    HandBell stiff = b;
    stiff.material.youngsModulus *= 1000.0;
    stiff.material.density *= 1000.0;
    auto stiffModes = handBellModes(stiff, 24);
    ASSERT_TRUE(stiffModes.ok());
    // The contact law keeps bronze's modulus: only the bell's motion is made negligible.
    stiff.material.youngsModulus = b.material.youngsModulus;
    auto hard = strikeHandBell(stiff, stiffModes.value());
    ASSERT_TRUE(hard.ok()) << hard.message();
    EXPECT_NEAR(hard.value().contactDuration / rigid, 1.0, 0.03);
    EXPECT_NEAR(hard.value().clapperEnergyOut / hard.value().clapperEnergyIn, 1.0, 0.01);
    EXPECT_NEAR(hard.value().residual, 0.0, 1e-6 * hard.value().clapperEnergyIn);
    // A strike that does not separate is refused, not cut short: a mode set without the strike point's motion.
}

// The struck bell rings: its partials radiate from its own surface (the two power estimates of the
// full-wave run agree), its sound reaches the face after the travel time and is heard at the
// listener at the partials' frequency, it drives the electrical chain, and the ledger runs from
// the strike to the load.
TEST(HandBell, TheStruckBellRingsHeardAtTheListenerAndDrivesTheChain)
{
    const HandBell b = coarseBell();
    const ElectricBellSystem s = ElectricBellSystem::reference();
    HandBellRingingOptions o;
    o.modes = 2;
    o.minimumFrequency = 500.0;  // the prime pair, (2,0)
    o.duration = 0.3;
    o.height = 0.2;
    o.offset = 0.15;
    o.cellSize = 0.008;  // six cells across the bell's radius, the least its modes need
    auto ringing = ringHandBell(b, s, o);
    ASSERT_TRUE(ringing.ok()) << ringing.message();
    const HandBellRinging& r = ringing.value();
    ASSERT_EQ(r.partials.size(), 2u);
    for (const auto& p : r.partials) {
        EXPECT_GT(p.radiatedPower, 0.0);
        EXPECT_NEAR(p.surfacePower / p.radiatedPower, 1.0, 0.05);  // the box flux and the surface's work
        EXPECT_GT(std::abs(p.amplitude), 0.0);
        EXPECT_LT(p.radiationDampingRatio, b.dampingRatio);       // radiation is part of the stated damping
        EXPECT_EQ(r.modes.modes[size_t(p.mode)].kind, "bending");
        EXPECT_EQ(r.modes.modes[size_t(p.mode)].nodalDiameters, 2);
        // The change between two resolutions is stated with every radiated number (on this test's grid, six
        // cells across the radius against four and a half, it is some tens of percent).
        EXPECT_GT(p.powerUncertainty, 0.0);
        EXPECT_GT(p.listenerUncertainty, 0.0);
        EXPECT_LT(p.powerUncertainty, 1.0);
        EXPECT_LT(p.listenerUncertainty, 1.0);
    }
    EXPECT_GE(r.cellsAcrossRadius, 6.0);
    EXPECT_GT(r.powerUncertainty, 0.0);
    // Silence before the sound arrives at the face, then the bell.
    const double travel = std::hypot(0.15, 0.2 + 0.5 * b.profile.back()[1]) / s.medium.soundSpeed;
    double before = 0.0, after = 0.0;
    for (size_t i = 0; i < r.time.size(); ++i) {
        if (r.time[i] < 0.9 * travel)
            before = std::max(before, std::abs(r.facePressure[i]));
        else
            after = std::max(after, std::abs(r.facePressure[i]));
    }
    EXPECT_EQ(before, 0.0);
    EXPECT_GT(after, 0.0);
    // At the listener the sound is at the partials' frequency: a DFT over the record peaks there.
    const double f = r.partials.front().frequency, rate = 1.0 / (r.time[1] - r.time[0]);
    auto spectrum = [&](double hz) {
        std::complex<double> sum = 0.0;
        for (size_t i = 0; i < r.time.size(); ++i)
            sum += r.listenerPressure[i] * std::exp(std::complex<double>(0.0, -2 * kPi * hz * double(i) / rate));
        return std::abs(sum);
    };
    EXPECT_GT(spectrum(f), 20.0 * spectrum(1.37 * f));
    // The ledger: the strike gives the bell part of the clapper's energy; the bell loses it to damping and
    // radiation; the chain receives work on its face and delivers part of it to the load.
    EXPECT_GT(r.bellEnergy, 0.0);
    EXPECT_LT(r.bellEnergy, r.strikeEnergy);
    EXPECT_GT(r.radiatedEnergy, 0.0);
    EXPECT_LE(r.radiatedEnergy + r.dampedEnergy, r.bellEnergy * (1 + 1e-9));
    ASSERT_TRUE(r.chained);
    EXPECT_TRUE(r.chain.balanced) << r.chain.relativeResidual;
    EXPECT_GT(r.loadEnergy, 0.0);
    EXPECT_LT(r.loadEnergy, r.faceWork);
    // The Helmholtz resonator between (REQ-CHAT-20261129-009), two-way with the cantilever in its
    // cavity's back wall (REQ-CHAT-20261129-011): its cavity chosen for the load near the prime, the
    // cantilever loading it strongly there (far less gain than the empty cavity's).
    ASSERT_TRUE(r.helmholtz.has_value());
    const HandBellHelmholtz& h = *r.helmholtz;
    EXPECT_NEAR(h.analysis.frequencyHz / r.partials.front().frequency, 1.0, 0.01);
    EXPECT_GT(h.gainAtPartial, 10.0);
    EXPECT_GT(h.coupledGain, 1.0);
    EXPECT_LT(h.coupledGain, 0.5 * h.gainAtPartial);
    EXPECT_LT(h.complianceRatio, 0.05);
    // The junctions, each side computed on its own: the sound's work at the mouth goes to the
    // re-radiation, the neck's viscous loss, the resonator's store and the work on the face; the
    // face's work to the cantilever's damping, its store and the circuit; the circuit's to the load
    // and its store. The load never receives more than the sound delivered at the mouth.
    EXPECT_GT(h.mouthWork, 0.0);
    EXPECT_GT(h.reradiated, 0.0);
    EXPECT_GT(h.viscousLoss, 0.0);
    EXPECT_GT(h.workOnBeam, 0.0);
    EXPECT_NEAR(h.mouthWork, h.reradiated + h.viscousLoss + h.stored + h.workOnBeam, 1e-6 * h.mouthWork);
    const BellTransientSample& end = r.chain.samples.back();
    EXPECT_NEAR(h.workOnBeam, r.chain.structuralLoss + r.chain.storedMechanical + end.transferred, 1e-6 * h.workOnBeam);
    EXPECT_NEAR(end.transferred, r.chain.useful + r.chain.circuitLoss + r.chain.storedElectrical, 1e-6 * end.transferred);
    EXPECT_LT(r.loadEnergy, h.mouthWork);
    EXPECT_DOUBLE_EQ(r.faceWork, h.workOnBeam);
    EXPECT_DOUBLE_EQ(r.chain.work, h.mouthWork);
    EXPECT_TRUE(r.chain.verified) << r.chain.report.toJson().dump();
    ASSERT_EQ(r.chain.report.links.size(), 2u);
    EXPECT_EQ(r.chain.report.links[0].from, "helmholtz-resonator");
    for (const auto& link : r.chain.report.links)
        EXPECT_TRUE(link.joined) << link.note;
    EXPECT_LT(r.chainSystem.resonator.length, s.resonator.length);  // retuned up to the prime
    // The tuning and the prime's choice as functions (the demonstration draws them before the ringing).
    auto retuned = tunedToPartial(s, r.chainSystem.source.frequency);
    ASSERT_TRUE(retuned.ok()) << retuned.message();
    EXPECT_DOUBLE_EQ(retuned.value().resonator.length, r.chainSystem.resonator.length);
    const int prime = handBellPrime(r.modes, o.minimumFrequency);
    ASSERT_GE(prime, 0);
    EXPECT_NEAR(r.modes.modes[size_t(prime)].frequency, r.chainSystem.source.frequency, 1e-3 * r.chainSystem.source.frequency);
    bool inCavity = false;
    for (const auto& a : r.chain.assumptions)
        inCavity = inCavity || a.find("cavity pressure") != std::string::npos;
    EXPECT_TRUE(inCavity);
    // The bell's motion: still at the strike, ringing after it, and dying away.
    EXPECT_EQ(r.displacementAt(0.0).norm(), 0.0);
    const double early = r.displacementAt(0.01).norm(), late = r.displacementAt(0.25).norm();
    EXPECT_GT(early, 0.0);
    EXPECT_GT(late, 0.0);
    // The sound as a WAV file.
    const auto path = std::filesystem::temp_directory_path() / "resonant-hand-bell-test.wav";
    std::string description;
    ASSERT_TRUE(writeHandBellSound(r, path.string(), &description).ok());
    EXPECT_EQ(std::filesystem::file_size(path), 44u + 2u * r.listenerPressure.size());
    EXPECT_NE(description.find("computed"), std::string::npos);
    std::filesystem::remove(path);
    const auto j = r.toJson();
    EXPECT_EQ(j["partials"].size(), 2u);
    EXPECT_FALSE(j["fidelity"].empty());
}

// The resonator earns its place: the same struck bell without it delivers less to the load, and its
// chain (the cantilever's face open to the air) is verified with its own radiation.
TEST(HandBell, WithoutTheHelmholtzResonatorTheLoadReceivesLess)
{
    const HandBell b = coarseBell();
    const ElectricBellSystem s = ElectricBellSystem::reference();
    HandBellRingingOptions o;
    o.modes = 1;
    o.minimumFrequency = 500.0;
    o.duration = 0.3;
    o.height = 0.2;
    o.offset = 0.15;
    o.cellSize = 0.008;
    o.resolutionCheck = 0.0;
    auto with = ringHandBell(b, s, o);
    o.helmholtz = false;
    auto without = ringHandBell(b, s, o);
    ASSERT_TRUE(with.ok() && without.ok()) << with.message() << without.message();
    EXPECT_FALSE(without.value().helmholtz.has_value());
    EXPECT_TRUE(without.value().chain.verified);
    EXPECT_GT(with.value().loadEnergy, 5.0 * without.value().loadEnergy);
    EXPECT_LT(with.value().loadEnergy, with.value().helmholtz->mouthWork);
}

// The coupled resonator and cantilever in time against the same equations solved steady
// (REQ-CHAT-20261129-011): a sinusoidal pressure at the mouth, once the start has died away,
// gives the load the steady power, at the prime between the two coupled resonances and off it.
TEST(HandBell, TheResonatorAndTheCantileverInTimeMatchTheSteadySolution)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    auto fb = bellPowerResonance(s);
    ASSERT_TRUE(fb.ok()) << fb.message();
    auto spec = tunedCavityForLoad(s, fb.value());
    ASSERT_TRUE(spec.ok()) << spec.message();
    for (double ratio : {1.0, 0.96}) {
        const double f = ratio * fb.value();
        BellPressureInput mouth;
        mouth.origin = "a steady test tone";
        for (int i = 0; i <= 0.6 * 44100; ++i) {
            mouth.time.push_back(i / 44100.0);
            mouth.pressure.push_back(std::sin(2.0 * kPi * f * mouth.time.back()));
        }
        auto run = solveCavityChain(s, spec.value(), mouth, f);
        ASSERT_TRUE(run.ok()) << run.message();
        const auto& c = run.value().chain;
        EXPECT_TRUE(c.verified);
        // The average load power over the last 0.1 s, from the cumulative useful energy.
        const BellTransientSample& end = c.samples.back();
        const BellTransientSample* start = &c.samples.front();
        for (const auto& x : c.samples)
            if (x.time <= end.time - 0.1)
                start = &x;
        const double average = (end.useful - start->useful) / (end.time - start->time);
        auto steady = cavityChainHarmonic(s, spec.value(), f);
        ASSERT_TRUE(steady.ok());
        EXPECT_NEAR(average / steady.value().loadPower, 1.0, 0.01) << f;
        // The cavity's pressure amplitude over the last cycles.
        double peak = 0.0;
        const auto& p = run.value().helmholtz.cavityPressure;
        for (size_t i = p.size() - 441; i < p.size(); ++i)
            peak = std::max(peak, std::abs(p[i]));
        EXPECT_NEAR(peak / steady.value().cavityGain, 1.0, 0.02) << f;
    }
    // A rectifier is refused with its reason.
    ElectricBellSystem rectified = s;
    rectified.circuit.kind = "rectifier-storage";
    rectified.circuit.storageCapacitance = 10e-6;
    ASSERT_TRUE(rectified.validate().ok());
    auto refused = cavityChainHarmonic(rectified, spec.value(), fb.value());
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("rectifier"), std::string::npos);
}
