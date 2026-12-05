// Acoustic assembly and the VMA-1 reference study (REQ-CHAT-20261130-015, Prompt 40 stage 5,
// RES-VMF-040..044). The references are computed here: the targets' geometry, the least-travel
// assignment against every permutation, the rigid alignment of a moved arrangement, the radiated power
// against the intensity integrated over a far sphere, and a bead's fall when the field is switched off
// against the one-dimensional fall with the same drag law.

#include "coupling/AcousticAssembly.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numeric>
#include <chrono>
#include <random>

using namespace resonant;
using namespace resonant::coupling;

namespace {

constexpr double kPi = 3.14159265358979323846;

double cost(const std::vector<Vec3>& from, const std::vector<Vec3>& to, const std::vector<int>& assignment)
{
    double c = 0.0;
    for (size_t i = 0; i < from.size(); ++i)
        c += (from[i] - to[static_cast<size_t>(assignment[i])]).squaredNorm();
    return c;
}

}  // namespace

TEST(AcousticAssembly, TargetsHaveTheirShapes)
{
    const AssemblyTarget line = lineTarget(Vec3(0, 0, 0), Vec3(0.006, 0, 0), 4, 1e-4);
    ASSERT_EQ(line.positions.size(), 4u);
    EXPECT_NEAR((line.positions[1] - line.positions[0]).norm(), 0.002, 1e-15);
    const AssemblyTarget ring = ringTarget(Vec3(0, 0, 0.001), 0.004, Vec3(1, 1, 0), 6, 1e-4);
    for (size_t i = 0; i < 6; ++i) {
        EXPECT_NEAR((ring.positions[i] - Vec3(0, 0, 0.001)).norm(), 0.004, 1e-15);
        EXPECT_NEAR((ring.positions[i] - Vec3(0, 0, 0.001)).dot(Vec3(1, 1, 0).normalized()), 0.0, 1e-15);
        EXPECT_NEAR((ring.positions[(i + 1) % 6] - ring.positions[i]).norm(), 0.004, 1e-12);  // a hexagon's side is its radius
    }
    const AssemblyTarget square = squareLatticeTarget(Vec3::Zero(), 0.003, 3, 2, Vec3::UnitZ(), 1e-4);
    EXPECT_EQ(square.positions.size(), 6u);
    EXPECT_NEAR(square.centroid().norm(), 0.0, 1e-15);
    const AssemblyTarget grid = gridTarget(Vec3(0.001, 0, 0), Vec3(0.002, 0.003, 0.004), 2, 3, 2, 1e-4);
    EXPECT_EQ(grid.positions.size(), 12u);
    EXPECT_NEAR((grid.centroid() - Vec3(0.001, 0, 0)).norm(), 0.0, 1e-15);
    // A rigid turn keeps every distance; a scale multiplies them.
    const AssemblyTarget turned = transformedTarget(grid, Vec3(1, 2, 3), 0.7, 1.5, Vec3(0.01, 0, 0));
    for (size_t i = 0; i < grid.positions.size(); ++i)
        for (size_t j = 0; j < i; ++j)
            EXPECT_NEAR((turned.positions[i] - turned.positions[j]).norm(), 1.5 * (grid.positions[i] - grid.positions[j]).norm(), 1e-15);
    double angle = 0.0;
    EXPECT_NEAR(alignedDeviation(transformedTarget(grid, Vec3(1, 2, 3), 0.7, 1.0, Vec3(0.01, 0.002, 0)).positions, grid.positions, &angle), 0.0,
                1e-15);
    EXPECT_NEAR(angle, 0.7, 1e-12);
    // A user-defined object, written and read.
    const AssemblyTarget object = objectTarget("tripod", {Vec3(0, 0, 0), Vec3(0.002, 0, 0), Vec3(0, 0.002, 0), Vec3(0, 0, 0.002)}, 2e-4);
    auto back = AssemblyTarget::fromJson(object.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().positions, object.positions);
    EXPECT_EQ(back.value().kind, "object");
    // Refused: no position, no tolerance, positions closer than a diameter.
    EXPECT_FALSE(objectTarget("empty", {}, 1e-4).validate());
    EXPECT_FALSE(objectTarget("loose", {Vec3::Zero()}, 0.0).validate());
    EXPECT_FALSE(line.validate(1.1e-3));
    EXPECT_TRUE(line.validate(0.9e-3));
}

TEST(AcousticAssembly, TheAssignmentIsTheLeastTravelAgainstEveryPermutation)
{
    std::mt19937 random(7);
    std::uniform_real_distribution<double> u(-0.01, 0.01);
    for (int trial = 0; trial < 5; ++trial) {
        const int n = 6, m = trial < 3 ? 6 : 7;
        std::vector<Vec3> from(n), to(m);
        for (Vec3& p : from)
            p = Vec3(u(random), u(random), u(random));
        for (Vec3& p : to)
            p = Vec3(u(random), u(random), u(random));
        const std::vector<int> a = assignTargets(from, to);
        ASSERT_EQ(a.size(), static_cast<size_t>(n));
        std::vector<int> distinct = a;
        std::sort(distinct.begin(), distinct.end());
        EXPECT_EQ(std::unique(distinct.begin(), distinct.end()), distinct.end());
        // Every injection of n particles into m targets.
        std::vector<int> targets(m);
        std::iota(targets.begin(), targets.end(), 0);
        double best = std::numeric_limits<double>::infinity();
        do {
            best = std::min(best, cost(from, to, std::vector<int>(targets.begin(), targets.begin() + n)));
        } while (std::next_permutation(targets.begin(), targets.end()));
        EXPECT_NEAR(cost(from, to, a), best, 1e-15) << trial;
    }
    EXPECT_TRUE(assignTargets({Vec3::Zero(), Vec3::Zero()}, {Vec3::Zero()}).empty());  // more particles than targets
}

TEST(AcousticAssembly, TheAlignedDeviationRemovesARigidMotionAndKeepsTheRest)
{
    std::mt19937 random(3);
    std::normal_distribution<double> noise(0.0, 1e-5);
    const AssemblyTarget cube = gridTarget(Vec3::Zero(), Vec3::Constant(0.004), 2, 2, 2, 1e-4);
    const AssemblyTarget moved = transformedTarget(cube, Vec3(0.3, -1, 0.2), 1.1, 1.0, Vec3(0.003, -0.001, 0.002));
    std::vector<Vec3> noisy = moved.positions;
    double rms = 0.0;
    for (Vec3& p : noisy) {
        const Vec3 d(noise(random), noise(random), noise(random));
        p += d;
        rms += d.squaredNorm();
    }
    rms = std::sqrt(rms / 8.0);
    const double deviation = alignedDeviation(noisy, cube.positions);
    // The best rigid motion does at least as well as the true one, and cannot remove what is not rigid.
    EXPECT_LE(deviation, rms * (1 + 1e-12));
    EXPECT_GT(deviation, 0.5 * rms);
    std::printf("noise %.3e m RMS: aligned deviation %.3e m\n", rms, deviation);
}

TEST(AcousticAssembly, TheRadiatedPowerIsTheIntensityThroughAFarSphere)
{
    // Four point sources of arbitrary complex strength: the power through a sphere of 20 m radius,
    // integrated from P = sum A exp(-j k r) / r (Gauss-Legendre in cos theta, the trapezoid rule in phi).
    acoustics::Medium air = airCarrier().medium;
    const double f = 40e3, k = 2 * kPi * f / air.soundSpeed;
    const std::vector<Vec3> x = {Vec3(0, 0, 0), Vec3(0.004, 0, 0.001), Vec3(-0.002, 0.005, 0), Vec3(0.001, -0.003, -0.004)};
    const std::vector<Complex> A = {Complex(1.0, 0.0), std::polar(0.7, 1.1), std::polar(1.3, -2.0), std::polar(0.4, 0.3)};
    const double R = 20.0;
    // Gauss-Legendre nodes by Newton on P_n.
    const int nt = 200, np = 400;
    std::vector<double> mu(nt), w(nt);
    for (int i = 0; i < nt; ++i) {
        double z = std::cos(kPi * (i + 0.75) / (nt + 0.5)), dp = 0.0;
        for (int it = 0; it < 100; ++it) {
            double p0 = 1.0, p1 = z;
            for (int j = 2; j <= nt; ++j) {
                const double p2 = ((2 * j - 1) * z * p1 - (j - 1) * p0) / j;
                p0 = p1;
                p1 = p2;
            }
            dp = nt * (z * p1 - p0) / (z * z - 1);
            const double dz = p1 / dp;
            z -= dz;
            if (std::abs(dz) < 1e-15)
                break;
        }
        mu[i] = z;
        w[i] = 2.0 / ((1 - z * z) * dp * dp);
    }
    double power = 0.0;
    for (int i = 0; i < nt; ++i)
        for (int j = 0; j < np; ++j) {
            const double st = std::sqrt(1 - mu[i] * mu[i]), phi = 2 * kPi * j / np;
            const Vec3 p = R * Vec3(st * std::cos(phi), st * std::sin(phi), mu[i]);
            Complex P(0.0, 0.0);
            for (size_t s = 0; s < x.size(); ++s) {
                const double r = (p - x[s]).norm();
                P += A[s] * std::exp(Complex(0.0, -k * r)) / r;
            }
            power += std::norm(P) / (2 * air.impedance()) * R * R * w[i] * (2 * kPi / np);
        }
    const double formula = radiatedPower(x, A, f, air);
    std::printf("radiated power %.6e W, through the sphere %.6e W (%+.2e)\n", formula, power, formula / power - 1);
    EXPECT_NEAR(formula / power, 1.0, 1e-3);
    // One source: 2 pi A^2 / (rho c).
    EXPECT_NEAR(radiatedPower({Vec3::Zero()}, {Complex(2.0, 0.0)}, f, air), 2 * kPi * 4.0 / air.impedance(), 1e-15);
}

TEST(AcousticAssembly, BalancedTrapsShareTheDriveInsteadOfCancelling)
{
    // Two node traps on the axis of opposed arrays, half a wavelength apart: a node trap's column already
    // has a node there, so with equal phases their drives arrive in antiphase at every element and cancel.
    // Balanced (iterative backpropagation), their phases differ by about pi and both are nodes of a strong
    // standing wave.
    const TrappingSetup setup = opposedArrays(40e3, airCarrier().medium, 0.06, 6, 0.0105, 1.0);
    const double lambda = setup.medium.soundSpeed / setup.frequencyHz, k = setup.wavenumber();
    const std::vector<TrapSpec> plain = {TrapSpec{Vec3(0, 0, -0.25 * lambda), TrapSignature::Node, Vec3::UnitZ(), 1.0},
                                   TrapSpec{Vec3(0, 0, 0.25 * lambda), TrapSignature::Node, Vec3::UnitZ(), 1.0}};
    const std::vector<TrapSpec> balanced = balanceTraps(setup, plain);
    // Each trap's share: its signature-corrected focus sum over the drive, per element.
    const auto shares = [&](const std::vector<TrapSpec>& traps) {
        const std::vector<Complex> drive = programDrive(setup, traps).value();
        std::vector<double> share;
        for (const TrapSpec& t : traps) {
            Complex sum(0.0, 0.0);
            size_t e = 0;
            for (const PhasedArray& a : setup.arrays)
                for (const Vec3& p : a.elementPositions()) {
                    const double sigma = (p - t.point).dot(t.nodeNormal) > 0.0 ? kPi : 0.0;
                    sum += std::polar(1.0, -(k * (p - t.point).norm() + sigma)) * drive[e++] / std::abs(drive[0]);
                }
            share.push_back(std::abs(sum) / static_cast<double>(e));
        }
        return share;
    };
    const auto sp = shares(plain), sb = shares(balanced);
    const double phaseDifference = std::abs(std::arg(std::polar(1.0, balanced[1].phase - balanced[0].phase)));
    std::printf("shares: equal phases %.3f %.3f; balanced %.3f %.3f (phase difference %.4f rad)\n", sp[0], sp[1], sb[0], sb[1], phaseDifference);
    EXPECT_GT(std::min(sb[0], sb[1]), 0.9);                     // nearly the whole drive serves both
    EXPECT_GT(std::min(sb[0], sb[1]), 2.0 * std::max(sp[0], sp[1]));
    EXPECT_NEAR(sb[0] / sb[1], 1.0, 0.02);                      // equalised
    EXPECT_NEAR(phaseDifference, kPi, 0.3);
    // The balanced field has true nodes near both points - not at them: on arrays this wide (the elements up
    // to 46 degrees off the axis) the oblique waves' axial wavenumber k cos(theta) is below k, so the nodes
    // are further apart than half a wavelength (designDrive accounts for that) - while the equal phases' field
    // has no node near them at all.
    for (const auto* traps : {&plain, &balanced}) {
        auto field = trappingField(setup, programDrive(setup, *traps).value());
        ASSERT_TRUE(field) << field.message();
        double peak = 0.0;
        std::vector<double> z, p;
        for (int i = -400; i <= 400; ++i) {
            z.push_back(0.4 * lambda * i / 400.0);
            p.push_back(std::abs(field.value()->derivatives(Vec3(0, 0, z.back())).pressure));
            peak = std::max(peak, p.back());
        }
        for (const TrapSpec& t : *traps) {
            size_t best = 0;
            for (size_t i = 0; i < z.size(); ++i)
                if (std::abs(z[i] - t.point.z()) < lambda / 8 && (best == 0 || p[i] < p[best]))
                    best = i;
            std::printf("%s: the axial minimum near z = %+.2f mm is at %+.3f mm, %.1f Pa (%.3f of the peak %.0f Pa)\n",
                        traps == &plain ? "equal phases" : "balanced", t.point.z() * 1e3, z[best] * 1e3, p[best], p[best] / peak, peak);
            if (traps == &balanced) {
                EXPECT_LT(std::abs(z[best] - t.point.z()), lambda / 12);
                EXPECT_LT(p[best], 0.1 * peak);
                EXPECT_GT(std::abs(z[best]), std::abs(t.point.z()));  // further apart than lambda / 2
            } else {
                EXPECT_GT(p[best], 0.4 * peak);
            }
        }
    }
}

TEST(AcousticAssembly, ABeadIsCarriedToItsTargetAndFallsWhenTheFieldIsOff)
{
    AssemblySettings s;
    s.setup = airLevitatorSetup();
    s.particle = expandedPolystyreneBead(0.5e-3);
    s.material = expandedPolystyreneContact();
    s.fluid = airCarrier();
    s.target = objectTarget("one", {Vec3(-0.001, 0.0, 0.001)}, 0.5e-3);
    s.initialPositions = {Vec3(0.002, 0.001, -0.001)};
    s.reconfigured.reset();
    s.rampDownTime = 0.0;  // switched off at once
    s.offTime = 0.03;
    s.framesPerSecond = 2000;
    auto run = runAssembly(s);
    ASSERT_TRUE(run) << run.message();
    const AssemblyRun& a = run.value();
    const AssemblyMetrics& m = a.metrics;
    std::printf("%s; error %.4f mm; arrival %.1f ms; trap stiffness %.3e N/m, holding %.1f; |P| %.0f Pa, E %.3f J/m^3; force %.3e N; "
                "control energy %.3e J (peak %.3e W); dissipation %.3e J; %s\n",
                a.verdict.c_str(), m.largestError * 1e3, m.arrivalTimes[0] * 1e3, m.weakestStiffness, m.smallestHoldingRatio, m.peakPressure,
                m.energyDensity, m.largestRadiationForce, m.controlEnergy, m.peakRadiatedPower, m.dissipation, m.stability.c_str());
    EXPECT_TRUE(a.assembled);
    EXPECT_EQ(m.placed, 1);
    EXPECT_LT(m.largestError, 0.1e-3);
    EXPECT_GE(m.arrivalTimes[0], 0.0);
    EXPECT_EQ(m.trapsFound, 1);
    EXPECT_GT(m.smallestHoldingRatio, 1.0);
    EXPECT_GT(m.controlEnergy, 0.0);
    EXPECT_EQ(a.label, "temporary (held by the field)");
    EXPECT_LT(a.run->ledger.relativeResidual, 1e-4);
    // The fall: from where the bead was when the field went off, under its buoyant weight, added mass and the
    // same drag law, to the tolerance below its target.
    const ParticleRun& r = *a.run;
    const double off = a.phases.back().second;
    size_t f0 = 0;
    while (r.times[f0] < off - 1e-12)
        ++f0;
    const CarrierFluid air = airCarrier();
    const double mass = s.particle.mass(), mf = air.medium.density * s.particle.volume();
    const double meff = mass + 0.5 * mf, weight = (mass - mf) * 9.81;
    double z = r.positions[f0][0].z(), v = r.velocities[f0][0].z(), t = 0.0;
    const double h = 1e-7, bottom = s.target.positions[0].z() - s.target.tolerance;
    while (z > bottom && t < 0.1) {
        const auto acc = [&](double vel) {
            return (-weight - stokesDragCoefficient(air, 0.5e-3) * dragCorrection(particleReynolds(air, 0.5e-3, vel)) * vel) / meff;
        };
        const double k1 = acc(v), k2 = acc(v + 0.5 * h * k1), k3 = acc(v + 0.5 * h * k2), k4 = acc(v + h * k3);
        z += h * (v + h / 6 * (k1 + k2 + k3));
        v += h / 6 * (k1 + 2 * k2 + 2 * k3 + k4);
        t += h;
    }
    std::printf("the fall: leaves its tolerance %.3f ms after the field is off (the 1-D fall %.3f ms; frames every %.1f ms)\n", m.stabilityTime * 1e3,
                t * 1e3, 1e3 / s.framesPerSecond);
    // Only the vertical matters if the bead is not displaced sideways; the frames resolve 0.5 ms.
    EXPECT_NEAR(m.stabilityTime, t, 0.6e-3);
}

TEST(AcousticAssembly, WhatCannotBeAssembledIsRefused)
{
    AssemblySettings s;
    s.setup = airLevitatorSetup();
    s.particle = expandedPolystyreneBead(0.5e-3);
    s.material = expandedPolystyreneContact();
    s.fluid = airCarrier();
    s.target = objectTarget("two", {Vec3(-0.002, 0, 0), Vec3(0.002, 0, 0)}, 0.5e-3);
    s.initialPositions = {Vec3(0, 0, 0.003), Vec3(0, 0, -0.003), Vec3(0.003, 0, 0)};
    EXPECT_FALSE(runAssembly(s));  // three particles, two targets
    s.initialPositions.pop_back();
    s.reconfigured = objectTarget("one", {Vec3::Zero()}, 0.5e-3);
    EXPECT_FALSE(runAssembly(s));  // the reconfiguration has another count
    s.reconfigured.reset();
    s.target.positions[1] = Vec3(-0.0012, 0, 0);
    EXPECT_FALSE(runAssembly(s));  // targets closer than a diameter
}

TEST(AcousticAssembly, Vma1AssemblesAnOpenLatticeOrReducesTheCount)
{
    auto study = runVma1Study();
    ASSERT_TRUE(study) << study.message();
    const auto& j = study.value();
    for (const auto& a : j["attempts"])
        std::printf("VMA-1 attempt: %s, %d particles: %s\n", a["target"].get<std::string>().c_str(), a["particles"].get<int>(),
                    a["verdict"].get<std::string>().c_str());
    ASSERT_TRUE(j["result"]["assembled"].get<bool>()) << j["result"].dump();
    std::printf("result: %s\n", j["result"]["statement"].get<std::string>().c_str());
    const auto& m = j["metrics"];
    std::printf("metrics: %s\n", m.dump().c_str());
    std::printf("answer: %s\n", j["answer"].get<std::string>().c_str());
    // The study's fabrication record (stage 6): reads back, no consolidation, the cube temporary.
    auto record = FabricationRecord::fromJson(j["record"]);
    ASSERT_TRUE(record) << record.message();
    EXPECT_EQ(record.value().consolidation.mechanism, "none modelled");
    EXPECT_EQ(record.value().structure.label, "temporary arrangement held by the field");
    EXPECT_EQ(record.value().structure.geometry.size(), static_cast<size_t>(j["metrics"]["particles"].get<int>()));
    EXPECT_EQ(j["steps"][9]["mechanism"], "none modelled");
    const auto& run = j["run"];
    const auto worst = [](const nlohmann::json& errors) {
        double w = 0.0;
        for (const auto& e : errors)
            w = e.get<double>() < 0.0 ? 1e9 : std::max(w, e.get<double>());
        return w * 1e3;
    };
    std::printf("start draw %d; %ld designs, largest equilibrium offset %.4f mm; traps from their points: capture %.4f, targets %.4f, "
                "reconfigured %.4f mm\n",
                run["startDraw"].get<int>(), run["designs"].get<long>(), run["largestEquilibriumOffset"].get<double>() * 1e3,
                worst(run["placement"]["capture"]["errors"]), worst(run["placement"]["goal"]["errors"]),
                worst(run["placement"]["reconfigured"]["errors"]));
    std::printf("step 3: %zu traps near the particles; step 4: largest speed %.4f m/s; steps 6-7: %d placed, largest error %.4f mm, "
                "deviation %.4f mm\n",
                j["steps"][2]["traps"].size(), j["steps"][3]["largestSpeed"].get<double>(), j["steps"][5]["placed"].get<int>(),
                j["steps"][5]["largestError"].get<double>() * 1e3, j["steps"][6]["geometricDeviation"].get<double>() * 1e3);
    // Every attempt before the last failed and is reported as failed; the last assembled.
    const auto& attempts = j["attempts"];
    for (size_t i = 0; i + 1 < attempts.size(); ++i)
        EXPECT_FALSE(attempts[i]["assembled"].get<bool>());
    EXPECT_TRUE(attempts.back()["assembled"].get<bool>());
    EXPECT_EQ(j["result"]["particles"].get<int>() + j["result"]["reducedBy"].get<int>(), 8);
    // The ten steps, the last stating that nothing is consolidated.
    ASSERT_EQ(j["steps"].size(), 10u);
    EXPECT_NE(j["steps"][9]["statement"].get<std::string>().find("not performed"), std::string::npos);
    EXPECT_EQ(j["steps"][8]["arrangement"], "temporary (held by the field)");
    EXPECT_EQ(m["placed"].get<int>(), m["particles"].get<int>());
    EXPECT_EQ(m["lost"].get<int>(), 0);
    EXPECT_GE(m["stabilityAfterRemoval"]["time"].get<double>(), 0.0);
    EXPECT_EQ(j["label"], "simulated");
}

TEST(AcousticAssembly, DesignedDrivesFormTheTrapsWhereSuperpositionCannot)
{
    // Eight traps in disorder between opposed 16 x 16 arrays: the balanced superposition of node traps at
    // the points forms its traps up to a millimetre away (or none), and moving the programmed points does not
    // converge; the drive designed from the radiation force puts every trap at its point, stable in every
    // direction. The design's force is the radiation model's.
    auto model = RadiationForceModel::create(expandedPolystyreneBead(0.5e-3), airCarrier(), 40e3);
    ASSERT_TRUE(model) << model.message();
    const TrappingSetup setup = opposedArrays(40e3, airCarrier().medium, 0.06, 16, 0.0105, 3.0);
    const double lambda = setup.medium.soundSpeed / setup.frequencyHz;
    const Vec3 g(0, 0, -9.81);
    std::mt19937 random(3);
    std::uniform_real_distribution<double> u(-1.0, 1.0);
    std::vector<Vec3> p;
    for (int attempt = 0; p.size() < 8 && attempt < 100000; ++attempt) {
        const Vec3 x(0.009 * u(random), 0.009 * u(random), 0.5 * lambda * u(random));
        bool clear = true;
        for (const Vec3& y : p)
            clear = clear && (x - y).norm() >= 0.75 * lambda;
        if (clear)
            p.push_back(x);
    }
    ASSERT_EQ(p.size(), 8u);
    std::vector<TrapSpec> specs;
    for (const Vec3& x : p)
        specs.push_back(TrapSpec{x, TrapSignature::Node, Vec3::UnitZ(), 1.0});
    auto superposed = trappingField(setup, programDrive(setup, balanceTraps(setup, specs)).value());
    auto before = findTrapsNear(model.value(), *superposed.value(), p, g);
    ASSERT_TRUE(before) << before.message();
    auto design = designDrive(setup, model.value(), p, g);
    ASSERT_TRUE(design) << design.message();
    const DriveDesign& d = design.value();
    auto designed = trappingField(setup, d.drive);
    auto after = findTrapsNear(model.value(), *designed.value(), p, g);
    ASSERT_TRUE(after) << after.message();
    const SmallParticle bead = expandedPolystyreneBead(0.5e-3);
    const Vec3 W = (bead.mass() - airCarrier().medium.density * bead.volume()) * g;
    double offset = 0.0, weakest = 1e9, forceError = 0.0;
    for (size_t t = 0; t < p.size(); ++t) {
        const Vec3 F = model.value().force(*designed.value(), p[t]);
        forceError = std::max(forceError, (d.netForce[t] - W - F).norm() / F.norm());
        offset = std::max(offset, d.netForce[t].norm() / d.stiffness[t].minCoeff());
        weakest = std::min(weakest, d.stiffness[t].minCoeff());
    }
    std::printf("superposed: worst trap %.3f mm (inf: a trap missing); designed: worst %.4f mm, J %.3e -> %.3e in %d iterations, "
                "largest offset |F + W| / k_min %.4f mm, weakest stiffness %.3e N/m (k_ref %.3e); force against the model %.1e\n",
                before.value().worst() * 1e3, after.value().worst() * 1e3, d.startObjective, d.objective, d.iterations, offset * 1e3, weakest,
                d.referenceStiffness, forceError);
    EXPECT_GT(before.value().worst(), 0.5e-3);   // superposition misses the tolerance of a bead's radius
    EXPECT_LT(after.value().worst(), 0.02e-3);   // the designed traps are at their points
    EXPECT_LT(offset, 0.02e-3);
    EXPECT_GT(weakest, 0.0);                     // stable in every direction
    EXPECT_LT(d.objective, 1e-3 * d.startObjective);
    EXPECT_LT(forceError, 1e-9);
}
