// Particle dynamics in acoustic fields and programmable trapping fields (REQ-CHAT-20261130-014,
// Prompt 40 stage 4b, RES-VMF-034..039). The references are computed here, independently of the code:
// the rigid plane's boundary condition, the phases of a focus, the one-dimensional standing wave's
// equilibria, stiffness and barriers with gravity, Hertz's collision (duration and largest overlap),
// a bead dropped on a wall, a trapped bead's oscillation and drag decay, Bruus's closed-form
// acoustophoresis trajectory in the overdamped limit, and the energy ledger of a moving trap.

#include "acoustics/FieldEvaluator.h"
#include "acoustics/PlaneWaveField.h"
#include "coupling/AcousticRadiationForce.h"
#include "coupling/ParticleDynamics.h"
#include "coupling/TrappingField.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <cstdio>
#include <memory>

using namespace resonant;
using namespace resonant::coupling;
using resonant::acoustics::FieldEvaluator;
using resonant::acoustics::PlaneWaveEvaluator;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::shared_ptr<const FieldEvaluator> standing(double P0, double f, const acoustics::Medium& medium, const Vec3& origin = Vec3::Zero())
{
    return std::make_shared<PlaneWaveEvaluator>(acoustics::standingPlaneWave(P0, f, medium, Vec3::UnitZ(), origin));
}

DynamicParticle bead(const Vec3& position, const Vec3& velocity = Vec3::Zero())
{
    DynamicParticle p;
    p.particle = expandedPolystyreneBead(0.5e-3);
    p.material = expandedPolystyreneContact();
    p.position = position;
    p.velocity = velocity;
    return p;
}

// An almost empty carrier (density 1e-9 kg/m^3, viscosity 1e-15 Pa s): the collision tests without drag,
// buoyancy or added mass, at Reynolds numbers inside the drag law's range.
CarrierFluid inviscidAir()
{
    CarrierFluid f = airCarrier();
    f.medium.name = "almost empty";
    f.medium.density = 1e-9;
    f.dynamicViscosity = 1e-15;
    return f;
}

ParticleRunSettings settingsFor(const CarrierFluid& fluid, double duration, int frames)
{
    ParticleRunSettings s;
    s.fluid = fluid;
    s.duration = duration;
    s.frames = frames;
    s.regionLower = Vec3::Constant(-0.02);
    s.regionUpper = Vec3::Constant(0.02);
    return s;
}

}  // namespace

TEST(TrappingField, ARigidWallsImagesGiveZeroNormalVelocityAndTwiceThePressure)
{
    // One element 30 mm above an infinite rigid plane: the image source makes the normal particle
    // velocity vanish on the plane, and directly below the element the pressure is twice the free field's.
    TrappingSetup setup;
    setup.medium = airCarrier().medium;
    setup.attenuation = false;
    PhasedArray one;
    one.rows = one.columns = 1;
    one.centre = Vec3(0.0, 0.0, 0.03);
    one.facing = -Vec3::UnitZ();
    setup.arrays = {one};
    auto free = trappingField(setup, {Complex(2.0, 0.5)});
    setup.wall = RigidPlane{"floor", Vec3::Zero(), Vec3::UnitZ()};
    auto wall = trappingField(setup, {Complex(2.0, 0.5)});
    ASSERT_TRUE(free && wall);
    EXPECT_EQ(wall.value()->sources().size(), 2u);
    for (const Vec3& x : {Vec3(0.0, 0.0, 0.0), Vec3(0.01, 0.004, 0.0), Vec3(-0.02, 0.013, 0.0)}) {
        const Eigen::Vector3cd v = wall.value()->particleVelocity(x);
        EXPECT_LT(std::abs(v.z()), 1e-12 * v.norm() + 1e-15) << x.transpose();
    }
    EXPECT_NEAR(std::abs(wall.value()->pressure(Vec3::Zero())) / std::abs(free.value()->pressure(Vec3::Zero())), 2.0, 1e-12);
    // An element behind the wall is refused.
    setup.arrays.front().centre.z() = -0.01;
    EXPECT_FALSE(trappingField(setup, {Complex(1.0, 0.0)}));
}

TEST(TrappingField, AFocusArrivesInPhaseAndANodeCancelsBetweenOpposedArrays)
{
    const CarrierFluid air = airCarrier();
    TrappingSetup setup = opposedArrays(40e3, air.medium, 0.06, 6, 0.0105, 1.5);
    setup.attenuation = false;
    const Vec3 target(0.003, -0.002, 0.004);
    auto drive = programDrive(setup, {TrapSpec{target, TrapSignature::Focus}});
    ASSERT_TRUE(drive) << drive.message();
    auto focus = trappingField(setup, drive.value());
    ASSERT_TRUE(focus);
    // Every element's wave arrives with phase zero: |P| is the sum of the amplitudes over the distances.
    double sum = 0.0;
    for (const Vec3& e : setup.elementPositions())
        sum += 1.5 / (e - target).norm();
    EXPECT_NEAR(std::abs(focus.value()->pressure(target)) / sum, 1.0, 1e-12);
    EXPECT_NEAR(std::arg(focus.value()->pressure(target)), 0.0, 1e-9);
    // A node at the centre: the opposed arrays in antiphase cancel exactly there (symmetry).
    auto node = trappingField(setup, programDrive(setup, {TrapSpec{Vec3::Zero(), TrapSignature::Node, Vec3::UnitZ()}}).value());
    ASSERT_TRUE(node);
    EXPECT_LT(std::abs(node.value()->pressure(Vec3::Zero())), 1e-12 * sum);
    std::printf("focus at (3, -2, 4) mm: |P| %.1f Pa; node at the centre: |P| %.2e Pa\n", sum, std::abs(node.value()->pressure(Vec3::Zero())));
    // Two node traps 8 mm apart by phase-only superposition: a trap is found near each (no gravity).
    auto model = RadiationForceModel::create(expandedPolystyreneBead(0.5e-3), air, 40e3);
    ASSERT_TRUE(model);
    const double lambda = 2 * kPi / model.value().wavenumber();
    const std::vector<TrapSpec> twin = {TrapSpec{Vec3(-0.004, 0, 0), TrapSignature::Node, Vec3::UnitZ()},
                                        TrapSpec{Vec3(0.004, 0, 0), TrapSignature::Node, Vec3::UnitZ()}};
    auto two = trappingField(airLevitatorSetup(), programDrive(airLevitatorSetup(), twin).value());
    ASSERT_TRUE(two);
    TrapSearchRegion region;
    region.lower = Vec3(-0.007, -0.002, -0.002);
    region.upper = Vec3(0.007, 0.002, 0.002);
    region.spacing = lambda / 30;
    auto search = findTraps(model.value(), *two.value(), region, Vec3::Zero());
    ASSERT_TRUE(search) << search.message();
    for (const TrapSpec& spec : twin) {
        double nearest = 1.0;
        const Trap* found = nullptr;
        for (const Trap& t : search.value().traps)
            if ((t.position - spec.point).norm() < nearest) {
                nearest = (t.position - spec.point).norm();
                found = &t;
            }
        ASSERT_NE(found, nullptr);
        std::printf("twin trap programmed at x %+.1f mm: found %.3f mm away, stiffness %.3e %.3e %.3e N/m\n", spec.point.x() * 1e3, nearest * 1e3,
                    found->stiffnessValues.x(), found->stiffnessValues.y(), found->stiffnessValues.z());
        EXPECT_LT(nearest, lambda / 10);
    }
}

TEST(TrappingField, TrapsInAStandingWaveWithGravityMatchTheClosedForm)
{
    // p = P0 cos(k z) along the vertical, an expanded polystyrene bead (Phi > 0) and its buoyant weight w:
    // U + U_g = V E_ac (f1 cos^2 kz - 3/2 f2 sin^2 kz) + w z, F = F0 sin(2 k z) - w, F0 = 4 pi a^3 Phi k E_ac.
    // The traps sit below the nodes, sin(2 k z) = w / F0 with cos(2 k z) < 0; the stiffness is
    // -2 k F0 cos(2 k z); the depth is the barrier to the trap below (computed here by dense sampling).
    const CarrierFluid air = airCarrier();
    const double f = 40e3, P0 = 600.0;
    auto model = RadiationForceModel::create(expandedPolystyreneBead(0.5e-3), air, f);
    ASSERT_TRUE(model) << model.message();
    const auto& m = model.value();
    const double k = m.wavenumber(), lambda = 2 * kPi / k;
    const double rho = air.medium.density, c = air.medium.soundSpeed;
    const double Eac = P0 * P0 / (4 * rho * c * c);
    const double a = m.particle().radius, V = m.particle().volume();
    const double F0 = 4 * kPi * a * a * a * m.contrast().phi * k * Eac;
    const double w = (m.particle().mass() - rho * V) * 9.81;
    const auto field = standing(P0, f, air.medium);
    TrapSearchRegion region;
    region.lower = Vec3(0, 0, -1.2 * lambda);
    region.upper = Vec3(0, 0, 1.2 * lambda);
    region.spacing = lambda / 400;
    auto search = findTraps(m, *field, region, Vec3(0, 0, -9.81));
    ASSERT_TRUE(search) << search.message();
    const auto& traps = search.value().traps;
    ASSERT_GE(traps.size(), 2u);
    const auto Utot = [&](double z) {
        const double ck = std::cos(k * z), sk = std::sin(k * z);
        return V * Eac * (m.contrast().f1 * ck * ck - 1.5 * m.contrast().f2 * sk * sk) + w * z;
    };
    std::printf("F0 %.4e N, weight %.4e N (w / F0 %.4f); %zu traps\n", F0, w, w / F0, traps.size());
    for (const Trap& t : traps) {
        const double z = t.position.z();
        // The equilibrium and the stability.
        EXPECT_NEAR(F0 * std::sin(2 * k * z), w, 1e-6 * F0) << z;
        EXPECT_LT(std::cos(2 * k * z), 0.0);
        EXPECT_NEAR(t.position.x(), 0.0, 0.0);
        EXPECT_NEAR(t.stiffnessValues.x() / (-2 * k * F0 * std::cos(2 * k * z)), 1.0, 1e-4);
        EXPECT_EQ(search.value().searchedAxes, 1);
        // The holding force: F0, the largest upward force below.
        EXPECT_NEAR(t.holdingForce / F0, 1.0, 1e-4);
        EXPECT_NEAR(t.holdingRatio, F0 / w, 1e-4 * F0 / w);
        // The depth: the barrier below (to the next trap, or the region's edge for the lowest).
        double barrier = Utot(z);
        bool reachedEdge = true;
        for (double y = z; y > region.lower.z(); y -= lambda / 20000) {
            const double u = Utot(y);
            if (u < barrier - 1e-30 && y < z - lambda / 8) {
                reachedEdge = false;
                break;
            }
            barrier = std::max(barrier, u);
        }
        if (reachedEdge)
            continue;  // no descent below within the region
        const double depth = barrier - t.potential;
        std::printf("trap at z %+.4f mm (%+.4f lambda): stiffness %.4e N/m, depth %.4e J (dense %.4e J), escape %s, %.2f Hz, "
                    "holding ratio %.2f\n",
                    z * 1e3, z / lambda, t.stiffnessValues.x(), t.depth, depth, t.escape.c_str(), t.naturalFrequencies.x(), t.holdingRatio);
        EXPECT_NEAR(t.depth / depth, 1.0, 2e-3);
        if (z > region.lower.z() + 0.6 * lambda)
            EXPECT_EQ(t.escape, "over a saddle inside the region");  // the lowest escapes through the region's edge
    }
}

TEST(TrappingField, OpposedArraysHoldABeadAndTheTrapFollowsItsTarget)
{
    // The air regime's reference levitator: two 6 x 6 arrays of omnidirectional elements, 10.5 mm pitch,
    // 60 mm apart, 40 kHz, 1.5 Pa at 1 m per element; an expanded polystyrene bead 1 mm across.
    const CarrierFluid air = airCarrier();
    const TrappingSetup setup = opposedArrays(40e3, air.medium, 0.06, 6, 0.0105, 1.5);
    auto model = RadiationForceModel::create(expandedPolystyreneBead(0.5e-3), air, 40e3);
    ASSERT_TRUE(model);
    const auto& m = model.value();
    const double lambda = 2 * kPi / m.wavenumber();
    for (const Vec3& target : {Vec3(0, 0, 0), Vec3(0.002, -0.001, 0.003)}) {
        auto field = trappingField(setup, programDrive(setup, {TrapSpec{target, TrapSignature::Node, Vec3::UnitZ()}}).value());
        ASSERT_TRUE(field);
        TrapSearchRegion region;
        region.lower = target - Vec3(2e-3, 2e-3, 2e-3);
        region.upper = target + Vec3(2e-3, 2e-3, 2e-3);
        region.spacing = lambda / 40;
        auto weightless = findTraps(m, *field.value(), region, Vec3::Zero());
        auto heavy = findTraps(m, *field.value(), region, Vec3(0, 0, -9.81));
        ASSERT_TRUE(weightless && heavy) << weightless.message() << heavy.message();
        ASSERT_FALSE(weightless.value().traps.empty());
        ASSERT_FALSE(heavy.value().traps.empty());
        const Trap& t0 = weightless.value().traps.front();
        const Trap& t = heavy.value().traps.front();
        // Without weight the trap is at the programmed node; with it, it sags by about w / k_z.
        EXPECT_LT((t0.position - target).norm(), lambda / 50) << (t0.position - target).transpose();
        const double w = heavy.value().weight.norm();
        const double kz = t.stiffness(2, 2);
        EXPECT_NEAR((t0.position.z() - t.position.z()) / (w / kz), 1.0, 0.1);
        EXPECT_GT(t.holdingRatio, 1.0);
        for (int i = 0; i < 3; ++i)
            EXPECT_GT(t.stiffnessValues[i], 0.0);
        std::printf("target (%.1f, %.1f, %.1f) mm: trap at (%.4f, %.4f, %.4f) mm (no weight: %.4f mm from the target); stiffness %.3e "
                    "%.3e %.3e N/m (%.1f %.1f %.1f Hz, damping ratios %.4f %.4f %.4f); sag %.4f mm (w / k_z %.4f mm); holding ratio %.2f; "
                    "depth %.3e J (%s, %.2e k_B T); escape flow %.3f m/s\n",
                    target.x() * 1e3, target.y() * 1e3, target.z() * 1e3, t.position.x() * 1e3, t.position.y() * 1e3, t.position.z() * 1e3,
                    (t0.position - target).norm() * 1e3, t.stiffnessValues.x(), t.stiffnessValues.y(), t.stiffnessValues.z(),
                    t.naturalFrequencies.x(), t.naturalFrequencies.y(), t.naturalFrequencies.z(), t.dampingRatios.x(), t.dampingRatios.y(),
                    t.dampingRatios.z(), (t0.position.z() - t.position.z()) * 1e3, w / kz * 1e3, t.holdingRatio, t.depth, t.escape.c_str(),
                    t.thermalRatio, t.escapeFlowSpeed);
    }
}

TEST(ParticleDynamics, HertzCollisionsLastHertzsTimeAndRestoreTheirRestitution)
{
    // Two beads head-on, no field, no drag, no gravity: an elastic collision (e = 1) lasts Hertz's time
    // 2.868 (m*^2 / (R* E*^2 v))^(1/5) and reaches Hertz's overlap; with e = 0.5 the separation speed is half
    // the approach speed at every impact speed (Tsuji's dashpot), and the energy lost is (1 - e^2) m* v^2 / 2.
    EXPECT_NEAR(tsujiRestitution(tsujiAlpha(0.5)), 0.5, 1e-6);
    EXPECT_NEAR(tsujiRestitution(0.0), 1.0, 1e-6);
    const CarrierFluid fluid = inviscidAir();
    const auto field = standing(0.0, 40e3, fluid.medium);
    for (double e : {1.0, 0.5})
        for (double v : {0.05, 0.4}) {
            ParticleRunSettings s = settingsFor(fluid, 0.0, 2);
            s.gravity = Vec3::Zero();
            s.checkFields = false;
            DynamicParticle a = bead(Vec3(-0.5e-3 - 5e-6, 0, 0), Vec3(v / 2, 0, 0));
            DynamicParticle b = bead(Vec3(0.5e-3 + 5e-6, 0, 0), Vec3(-v / 2, 0, 0));
            a.material.restitution = b.material.restitution = e;
            s.particles = {a, b};
            const HertzContact hc = hertzContact(0.5e-3, a.particle.mass() + 0.5 * fluid.medium.density * a.particle.volume(), a.material, 0.5e-3,
                                                 b.particle.mass() + 0.5 * fluid.medium.density * b.particle.volume(), b.material);
            const double tc = hertzContactTime(hc, v), meet = 1e-5 / v;
            s.duration = meet + 2.0 * tc;
            s.frames = 8001;
            auto run = runParticles(constantField(field), s);
            ASSERT_TRUE(run) << run.message();
            const auto& r = run.value();
            EXPECT_EQ(r.regime, "inertial");
            EXPECT_EQ(r.collisions, 1);
            int touching = 0;
            double largest = 0.0;
            for (const auto& frame : r.positions) {
                const double overlap = 1e-3 - (frame[1] - frame[0]).norm();
                touching += overlap > 0.0 ? 1 : 0;
                largest = std::max(largest, overlap);
            }
            const double frame = s.duration / (s.frames - 1);
            const double separation = (r.velocities.back()[1] - r.velocities.back()[0]).x();
            std::printf("e %.1f, v %.2f m/s: contact %.4e s (Hertz %.4e s), overlap %.4e m (Hertz %.4e m), separation %.5f m/s, "
                        "contact loss %.4e J (expected %.4e J), residual %.1e\n",
                        e, v, touching * frame, tc, largest, hertzMaximumOverlap(hc, v), separation, r.ledger.contactDissipation,
                        0.5 * (1 - e * e) * hc.reducedMass * v * v, r.ledger.relativeResidual);
            EXPECT_NEAR(separation / v, e, 2e-3);
            EXPECT_NEAR(r.ledger.contactDissipation, 0.5 * (1 - e * e) * hc.reducedMass * v * v, 3e-3 * hc.reducedMass * v * v);
            EXPECT_LT(r.ledger.relativeResidual, 1e-5);
            if (e == 1.0) {
                EXPECT_NEAR(touching * frame / tc, 1.0, 2.0 * frame / tc + 1e-3);
                EXPECT_NEAR(largest / hertzMaximumOverlap(hc, v), 1.0, 2e-3);
            }
        }
}

TEST(ParticleDynamics, ABeadDroppedOnAWallReboundsToESquaredItsHeight)
{
    const CarrierFluid fluid = inviscidAir();
    const auto field = standing(0.0, 40e3, fluid.medium);
    ParticleRunSettings s = settingsFor(fluid, 0.0, 6001);
    s.checkFields = false;
    const double h = 5e-3;
    DynamicParticle p = bead(Vec3(0, 0, 0.5e-3 + h));
    p.material.restitution = 0.7;
    s.particles = {p};
    s.walls = {ContactWall{RigidPlane{"floor", Vec3(0, 0, 0), Vec3::UnitZ()}, acrylicWall()}};
    const double fall = std::sqrt(2 * h / 9.81);
    s.duration = 2.2 * fall;  // past the rebound's top, before the second bounce
    auto run = runParticles(constantField(field), s);
    ASSERT_TRUE(run) << run.message();
    const auto& r = run.value();
    // The highest point after the bounce.
    double top = 0.0, firstBounce = 0.0;
    for (size_t f = 1; f < r.times.size(); ++f) {
        if (firstBounce == 0.0 && r.velocities[f][0].z() > 0.0)
            firstBounce = r.times[f];
        if (firstBounce > 0.0)
            top = std::max(top, r.positions[f][0].z() - 0.5e-3);
    }
    const double e = 0.7;  // min(bead 0.7, acrylic 0.8)
    std::printf("dropped from %.3f mm: rebound to %.4f mm (e^2 h = %.4f mm), wall collisions %ld, residual %.1e\n", h * 1e3, top * 1e3,
                e * e * h * 1e3, r.wallCollisions, r.ledger.relativeResidual);
    EXPECT_EQ(r.wallCollisions, 1);
    EXPECT_NEAR(top / (e * e * h), 1.0, 5e-3);
    EXPECT_LT(r.ledger.relativeResidual, 1e-5);
}

TEST(ParticleDynamics, ATrappedBeadOscillatesAtTheTrapsFrequencyAndDecaysByItsDrag)
{
    // The air regime: a bead released 2 um above its trap in a 600 Pa standing wave oscillates at
    // sqrt(k_z / (m + m_a)) and decays at gamma / (2 (m + m_a)), gamma the drag coefficient at its speed.
    const CarrierFluid air = airCarrier();
    const double f = 40e3, P0 = 600.0;
    const auto field = standing(P0, f, air.medium);
    auto model = RadiationForceModel::create(expandedPolystyreneBead(0.5e-3), air, f);
    ASSERT_TRUE(model);
    const double lambda = 2 * kPi / model.value().wavenumber();
    TrapSearchRegion region;
    region.lower = Vec3(0, 0, 0.0);
    region.upper = Vec3(0, 0, 0.5 * lambda);
    region.spacing = lambda / 400;
    auto search = findTraps(model.value(), *field, region, Vec3(0, 0, -9.81));
    ASSERT_TRUE(search && !search.value().traps.empty());
    const Trap& trap = search.value().traps.front();
    ParticleRunSettings s = settingsFor(air, 0.5, 5001);
    s.particles = {bead(trap.position + Vec3(0, 0, 2e-6))};
    auto run = runParticles(constantField(field), s);
    ASSERT_TRUE(run) << run.message();
    const auto& r = run.value();
    EXPECT_EQ(r.regime, "inertial");
    // Upward zero crossings and the peaks of z - z_trap.
    std::vector<double> crossings, peaks, peakTimes;
    for (size_t i = 1; i + 1 < r.times.size(); ++i) {
        const double a = r.positions[i - 1][0].z() - trap.position.z(), b = r.positions[i][0].z() - trap.position.z();
        const double next = r.positions[i + 1][0].z() - trap.position.z();
        if (a < 0.0 && b >= 0.0)
            crossings.push_back(r.times[i - 1] + (r.times[i] - r.times[i - 1]) * (-a) / (b - a));
        if (b > a && b >= next && b > 0.0) {
            peaks.push_back(b);
            peakTimes.push_back(r.times[i]);
        }
    }
    ASSERT_GE(crossings.size(), 5u);
    const double period = (crossings.back() - crossings.front()) / (crossings.size() - 1);
    const double meff = s.particles[0].particle.mass() + 0.5 * air.medium.density * s.particles[0].particle.volume();
    const double gamma = stokesDragCoefficient(air, 0.5e-3);
    const double beta = gamma / (2 * meff);
    const double omega = std::sqrt(trap.stiffnessValues.x() / meff - beta * beta);
    // The decay from the peaks: a least-squares line through ln(peak).
    double st = 0, sy = 0, stt = 0, sty = 0;
    for (size_t i = 0; i < peaks.size(); ++i) {
        const double y = std::log(peaks[i]);
        st += peakTimes[i];
        sy += y;
        stt += peakTimes[i] * peakTimes[i];
        sty += peakTimes[i] * y;
    }
    const double np = static_cast<double>(peaks.size());
    const double decay = -(np * sty - st * sy) / (np * stt - st * st);
    std::printf("trap %.3f Hz (damped %.3f Hz): simulated %.3f Hz; decay %.4f /s against Stokes %.4f /s (largest Re %.4f); ledger: drag %.4e J, "
                "residual %.1e\n",
                std::sqrt(trap.stiffnessValues.x() / meff) / (2 * kPi), omega / (2 * kPi), 1.0 / period, decay, beta, r.largestReynolds,
                r.ledger.dragDissipation, r.ledger.relativeResidual);
    EXPECT_NEAR(1.0 / period / (omega / (2 * kPi)), 1.0, 2e-3);
    EXPECT_NEAR(decay / beta, 1.0, 0.03);
    EXPECT_GT(decay / beta, 1.0);  // the finite-Reynolds correction only adds drag
    EXPECT_LT(r.ledger.relativeResidual, 1e-5);
}

TEST(ParticleDynamics, TheOverdampedLimitFollowsTheAnalyticAcoustophoresis)
{
    // The liquid regime: a polystyrene particle 10 um in radius in water, a 2 MHz standing wave, no gravity.
    // Overdamped and Stokes: dz/dt = (F0 / gamma) sin(2 k z), so tan(k z) = tan(k z0) exp(2 k F0 t / gamma)
    // (Bruus, Lab Chip 12 (2012) 1014). With Schiller and Naumann's correction, the time to each position is
    // the integral of dz / v(z), computed here by Simpson's rule.
    const CarrierFluid water = waterCarrier();
    const double f = 2e6;
    auto model = RadiationForceModel::create(polystyreneParticle(10e-6), water, f);
    ASSERT_TRUE(model) << model.message();
    const double k = model.value().wavenumber();
    const double gamma = stokesDragCoefficient(water, 10e-6);
    for (double P0 : {1e5, 5e5}) {
        const auto field = standing(P0, f, water.medium);
        const double Eac = P0 * P0 / (4 * water.medium.density * water.medium.soundSpeed * water.medium.soundSpeed);
        const double F0 = 4 * kPi * 1e-15 * model.value().contrast().phi * k * Eac;
        const double z0 = 0.3 / k;
        const double rate = 2 * k * F0 / gamma;
        ParticleRunSettings s = settingsFor(water, 3.0 / rate, 31);
        s.gravity = Vec3::Zero();
        s.regionLower = Vec3::Constant(-1e-3);
        s.regionUpper = Vec3::Constant(1e-3);
        DynamicParticle p;
        p.particle = polystyreneParticle(10e-6);
        p.material = polystyreneContact();
        p.position = Vec3(0, 0, z0);
        s.particles = {p};
        auto run = runParticles(constantField(field), s);
        ASSERT_TRUE(run) << run.message();
        const auto& r = run.value();
        EXPECT_EQ(r.regime, "overdamped");
        double worstStokes = 0.0, worstCorrected = 0.0;
        for (size_t i = 1; i < r.times.size(); ++i) {
            const double z = r.positions[i][0].z();
            const double stokes = std::atan(std::tan(k * z0) * std::exp(rate * r.times[i])) / k;
            worstStokes = std::max(worstStokes, std::abs(z - stokes) * k);
            // The corrected drag: t(z) = integral dz / v, v from gamma v (1 + 0.15 Re^0.687) = F0 sin 2kz.
            const int nS = 2000;
            double t = 0.0;
            for (int j = 0; j <= nS; ++j) {
                const double y = z0 + (z - z0) * j / nS;
                const double v = terminalSpeed(water, 10e-6, F0 * std::sin(2 * k * y));
                t += (j == 0 || j == nS ? 1 : (j % 2 ? 4 : 2)) / v;
            }
            t *= (z - z0) / nS / 3;
            worstCorrected = std::max(worstCorrected, std::abs(t - r.times[i]) / r.times[i]);
        }
        std::printf("P0 %.0f kPa: F0 %.3e N, largest Re %.4f; against Bruus's Stokes trajectory %.2e (k z); against the corrected drag "
                    "%.2e (relative time); response time %.3e s, %s; drag %.4e J, residual %.1e\n",
                    P0 / 1e3, F0, r.largestReynolds, worstStokes, worstCorrected, r.responseTime, r.regimeReason.c_str(), r.ledger.dragDissipation,
                    r.ledger.relativeResidual);
        EXPECT_LT(worstCorrected, 1e-4);
        if (P0 == 1e5)
            EXPECT_LT(worstStokes, 3e-3);
        EXPECT_LT(r.ledger.relativeResidual, 1e-6);
        // The inertial integration agrees: the limit holds.
        if (P0 == 1e5) {
            s.regime = ParticleRegime::Inertial;
            auto inertial = runParticles(constantField(field), s);
            ASSERT_TRUE(inertial) << inertial.message();
            double worst = 0.0;
            for (size_t i = 0; i < r.times.size(); ++i)
                worst = std::max(worst, std::abs(inertial.value().positions[i][0].z() - r.positions[i][0].z()) * k);
            std::printf("inertial against overdamped: %.2e (k z)\n", worst);
            EXPECT_LT(worst, 1e-3);
        }
    }
}

TEST(ParticleDynamics, OverdampedParticlesMeetAtTheNodeWithoutOverlapping)
{
    // Two polystyrene particles either side of a pressure node in water: they meet there and rest in
    // contact, the implicit elastic contact keeping them apart by their diameters.
    const CarrierFluid water = waterCarrier();
    const double f = 2e6, P0 = 5e5;
    const auto field = standing(P0, f, water.medium);
    auto model = RadiationForceModel::create(polystyreneParticle(10e-6), water, f);
    ASSERT_TRUE(model);
    const double k = model.value().wavenumber(), node = 0.5 * kPi / k;
    ParticleRunSettings s = settingsFor(water, 2.0, 41);
    s.regionLower = Vec3::Constant(-1e-3);
    s.regionUpper = Vec3::Constant(1e-3);
    DynamicParticle p;
    p.particle = polystyreneParticle(10e-6);
    p.material = polystyreneContact();
    p.position = Vec3(0, 0, node - 80e-6);
    DynamicParticle q = p;
    q.position = Vec3(0, 0, node + 60e-6);
    s.particles = {p, q};
    auto run = runParticles(constantField(field), s);
    ASSERT_TRUE(run) << run.message();
    const auto& r = run.value();
    EXPECT_EQ(r.regime, "overdamped");
    const double gap = (r.positions.back()[1] - r.positions.back()[0]).norm() - 20e-6;
    const double middle = 0.5 * (r.positions.back()[1] + r.positions.back()[0]).z() - node;
    std::printf("final gap %.3e m, pair centre %.3e m from the node (gravity sag), collisions %ld, largest overlap %.2e of the radius, "
                "residual %.1e\n",
                gap, middle, r.collisions, r.largestOverlapRatio, r.ledger.relativeResidual);
    EXPECT_EQ(r.collisions, 1);
    EXPECT_NEAR(gap, 0.0, 1e-3 * 10e-6);
    EXPECT_LT(r.largestOverlapRatio, 1e-3);
    EXPECT_LT(std::abs(middle), 2e-6);
    EXPECT_LT(r.ledger.relativeResidual, 0.02);
}

TEST(ParticleDynamics, AMovingTrapCarriesBeadsAndTheLedgerCloses)
{
    // The air levitator: a node trap moved 4 mm up in 0.2 s and held for 0.1 s; the array updates at 1 kHz.
    // Two beads, one in the trap and one in the next trap above, half a wavelength up.
    const CarrierFluid air = airCarrier();
    const TrappingSetup setup = opposedArrays(40e3, air.medium, 0.06, 6, 0.0105, 1.5);
    auto model = RadiationForceModel::create(expandedPolystyreneBead(0.5e-3), air, 40e3);
    ASSERT_TRUE(model);
    const double lambda = 2 * kPi / model.value().wavenumber();
    TrappingProgram program;
    program.updateRate = 1000.0;
    ProgramStep move;
    move.duration = 0.2;
    move.from = {TrapSpec{Vec3(0, 0, 0), TrapSignature::Node, Vec3::UnitZ()}};
    move.to = {TrapSpec{Vec3(0, 0, 0.004), TrapSignature::Node, Vec3::UnitZ()}};
    ProgramStep hold;
    hold.duration = 0.1;
    hold.from = move.to;
    program.steps = {move, hold};
    auto schedule = programSchedule(setup, program);
    ASSERT_TRUE(schedule) << schedule.message();
    EXPECT_EQ(schedule.value().fields.size(), 201u);
    // Start in the traps of the first field.
    std::vector<Vec3> starts;
    for (double z0 : {0.0, 0.5 * lambda}) {
        TrapSearchRegion region;
        region.lower = Vec3(-1e-3, -1e-3, z0 - 1.5e-3);
        region.upper = Vec3(1e-3, 1e-3, z0 + 1.5e-3);
        region.spacing = lambda / 40;
        auto search = findTraps(model.value(), *schedule.value().fields.front(), region, Vec3(0, 0, -9.81));
        ASSERT_TRUE(search && !search.value().traps.empty());
        starts.push_back(search.value().traps.front().position);
    }
    ParticleRunSettings s = settingsFor(air, program.duration(), 61);
    s.regionLower = Vec3(-0.006, -0.006, -0.012);
    s.regionUpper = Vec3(0.006, 0.006, 0.018);
    s.particles = {bead(starts[0]), bead(starts[1])};
    auto run = runParticles(schedule.value(), s);
    ASSERT_TRUE(run) << run.message();
    const auto& r = std::make_shared<const ParticleRun>(run.value());
    EXPECT_EQ(r->regime, "inertial");
    EXPECT_EQ(r->fieldUpdates, 200);
    for (size_t i = 0; i < 2; ++i) {
        const double moved = r->positions.back()[i].z() - starts[i].z();
        std::printf("bead %zu: from z %.3f mm to %.3f mm (moved %.3f mm; the trap 4 mm)\n", i + 1, starts[i].z() * 1e3, r->positions.back()[i].z() * 1e3,
                    moved * 1e3);
        EXPECT_NEAR(moved, 0.004, 0.3e-3);
        EXPECT_EQ(r->lostAtFrame[i], -1);
    }
    const EnergyLedger& e = r->ledger;
    std::printf("ledger: kinetic %.3e -> %.3e, radiation %.4e -> %.4e, gravity %.4e -> %.4e J; field work %.4e J; drag %.4e J; contact %.2e J; "
                "residual %.2e (%.1e of the largest term); %ld steps\n",
                e.kineticStart, e.kineticEnd, e.radiationStart, e.radiationEnd, e.gravityStart, e.gravityEnd, e.fieldWork, e.dragDissipation,
                e.contactDissipation, e.residual, e.relativeResidual, r->diagnostics.steps);
    EXPECT_LT(e.relativeResidual, 1e-4);
    EXPECT_GT(e.gravityEnd - e.gravityStart, 0.0);  // lifted
    EXPECT_NE(e.fieldWork, 0.0);
    // The trajectories as a particle dataset.
    auto dataset = particleTrajectories(r);
    ASSERT_TRUE(dataset) << dataset.message();
    EXPECT_EQ(dataset.value().frames.size(), 61u);
    EXPECT_EQ(dataset.value().representation, "grain");
    EXPECT_TRUE(dataset.value().simulated);
    EXPECT_NEAR(dataset.value().position(60, 1).z(), r->positions.back()[1].z(), 1e-15);
    EXPECT_NE(dataset.value().attribute("radiation_force"), nullptr);
    EXPECT_EQ(r->toJson()["label"], "simulated");
}

TEST(ParticleDynamics, WhatCannotBeComputedIsRefused)
{
    const CarrierFluid air = airCarrier();
    const auto field = standing(600.0, 40e3, air.medium);
    ParticleRunSettings s = settingsFor(air, 0.01, 11);
    s.particles = {bead(Vec3(0, 0, 0.002))};
    // The overdamped limit in air, where the bead's response time is long.
    s.regime = ParticleRegime::Overdamped;
    auto overdamped = runParticles(constantField(field), s);
    ASSERT_FALSE(overdamped);
    EXPECT_NE(overdamped.message().find("overdamped limit is not valid"), std::string::npos) << overdamped.message();
    s.regime = ParticleRegime::Automatic;
    // Beyond the drag law's range.
    s.particles = {bead(Vec3(0, 0, 0.002), Vec3(60.0, 0, 0))};
    auto fast = runParticles(constantField(field), s);
    ASSERT_FALSE(fast);
    EXPECT_NE(fast.message().find("Reynolds"), std::string::npos) << fast.message();
    // A particle too large for the radiation model (k a > 0.4).
    DynamicParticle big = bead(Vec3(0, 0, 0.002));
    big.particle = expandedPolystyreneBead(1e-3);
    s.particles = {big};
    EXPECT_FALSE(runParticles(constantField(field), s));
    // Outside the region; overlapping; inside a wall.
    s.particles = {bead(Vec3(0, 0, 0.05))};
    EXPECT_FALSE(runParticles(constantField(field), s));
    s.particles = {bead(Vec3(0, 0, 0.002)), bead(Vec3(0, 0, 0.0025))};
    EXPECT_FALSE(runParticles(constantField(field), s));
    s.particles = {bead(Vec3(0, 0, 0.0002))};
    s.walls = {ContactWall{RigidPlane{"floor", Vec3::Zero(), Vec3::UnitZ()}, acrylicWall()}};
    EXPECT_FALSE(runParticles(constantField(field), s));
    s.walls.clear();
    // A travelling wave: the radiation model's region check refuses it.
    s.particles = {bead(Vec3(0, 0, 0.002))};
    auto travelling = std::make_shared<PlaneWaveEvaluator>(std::vector<acoustics::PlaneWave>{{Complex(600.0, 0.0), Vec3::UnitX()}}, 40e3, air.medium);
    auto refused = runParticles(constantField(travelling), s);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("travelling"), std::string::npos) << refused.message();
    // A program whose step moves a different number of traps.
    TrappingProgram program;
    ProgramStep step;
    step.duration = 0.01;
    step.from = {TrapSpec{}};
    step.to = {TrapSpec{}, TrapSpec{}};
    program.steps = {step};
    EXPECT_FALSE(programSchedule(opposedArrays(40e3, air.medium, 0.06, 6, 0.0105, 1.5), program));
}
