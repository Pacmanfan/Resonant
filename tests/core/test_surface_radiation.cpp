// The sound radiated by a vibrating surface (coupling/SurfaceRadiation.h), by the acoustic
// FDTD solver, against closed forms: the pulsating sphere (amplitude, phase and power), the
// oscillating rigid sphere (the dipole: its cos(theta) pattern, its null, its amplitude and
// power), and a monopole on a rigid wall (a pulsating hemisphere on the wall radiates the
// pressure of the whole sphere with half its volume velocity: the wall doubles it).
// docs/verification/REFERENCE_RESULTS.md records what each check reaches; every tolerance here
// sits above the error found (stated next to it), never in place of it.
#include "coupling/SurfaceRadiation.h"

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kRho = 1.204, kC = 343.2;
using C = std::complex<double>;
const C kJ(0.0, 1.0);

// Patches of a sphere of radius a about `centre` on a Fibonacci lattice, equal areas, normals
// outward, the normal velocity of each from its normal. `upper`: only the half z > centre.z
// (a hemisphere standing on the plane through the centre).
VibratingSurface sphere(const Vec3& centre, double a, int count, const std::function<C(const Vec3&)>& velocity, bool upper = false)
{
    VibratingSurface s;
    const double golden = kPi * (3.0 - std::sqrt(5.0));
    for (int m = 0; m < count; ++m) {
        const double z = 1.0 - (2.0 * m + 1.0) / count, r = std::sqrt(1.0 - z * z), phi = golden * m;
        if (upper && z <= 0.0)
            continue;
        const Vec3 n(r * std::cos(phi), r * std::sin(phi), z);
        s.points.push_back(centre + a * n);
        s.normals.push_back(n);
        s.areas.push_back(4.0 * kPi * a * a / count);
        s.normalVelocity.push_back(velocity(n));
    }
    return s;
}

SurfaceRadiationOptions options(double f, double cellsPerWavelength, double margin)
{
    SurfaceRadiationOptions o;
    o.frequencyHz = f;
    o.density = kRho;
    o.soundSpeed = kC;
    o.cellsPerWavelength = cellsPerWavelength;
    o.margin = margin;
    o.compute.threads = 2;
    return o;
}

// Spherical Hankel function of the second kind (outgoing with e^{+j w t}) and its derivative.
C hankel2(int n, double x)
{
    return {std::sph_bessel(static_cast<unsigned>(n), x), -std::sph_neumann(static_cast<unsigned>(n), x)};
}
C hankel2Derivative(int n, double x)
{
    return hankel2(n - 1, x) - static_cast<double>(n + 1) / x * hankel2(n, x);
}

// The pulsating sphere: p = j w rho a^2 U e^{-jk(r-a)} / (r (1 + j k a)).
C pulsatingSphere(double a, double U, double k, double r)
{
    return kJ * k * kC * kRho * a * a * U * std::exp(-kJ * k * (r - a)) / (r * (1.0 + kJ * k * a));
}
// Its power: 2 pi a^2 rho c U^2 (ka)^2 / (1 + (ka)^2).
double pulsatingSpherePower(double a, double U, double k)
{
    const double ka = k * a;
    return 2.0 * kPi * a * a * kRho * kC * U * U * ka * ka / (1.0 + ka * ka);
}

struct RadiationRun {
    SurfaceRadiationResult result;
    double amplitudeError = 0.0, phaseError = 0.0;  // worst over the probes: | |p| / |exact| - 1 |, |arg(p / exact)|
    double seconds = 0.0;
};

RadiationRun radiate(const char* label, const VibratingSurface& surface, const std::function<bool(const Vec3&)>& inside, const SurfaceRadiationOptions& o,
            const std::function<C(const Vec3&)>& exact)
{
    RadiationRun run;
    const auto start = std::chrono::steady_clock::now();
    auto result = radiateSurface(surface, inside, o);
    run.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    EXPECT_TRUE(result.ok()) << result.message();
    if (!result.ok())
        return run;
    run.result = result.take();
    for (size_t q = 0; q < o.probes.size(); ++q) {
        const C want = exact(o.probes[q]), got = run.result.probePressure[q];
        run.amplitudeError = std::max(run.amplitudeError, std::abs(std::abs(got) / std::abs(want) - 1.0));
        run.phaseError = std::max(run.phaseError, std::abs(std::arg(got / want)));
    }
    std::printf("%s: dx %.2f mm, %d x %d x %d cells, %d steps, %.2f s: amplitude %.4f, phase %.4f rad, steadiness %.1e\n", label,
                run.result.dx * 1e3, run.result.cells[0], run.result.cells[1], run.result.cells[2], run.result.steps, run.seconds,
                run.amplitudeError, run.phaseError, run.result.steadiness);
    for (const auto& w : run.result.warnings)
        std::printf("  warning: %s\n", w.c_str());
    return run;
}

// Probes at 2, 3 and 4 radii in five directions (three axes, a body diagonal, a face diagonal).
std::vector<Vec3> sphereProbes(const Vec3& centre, double a)
{
    std::vector<Vec3> probes;
    for (const double r : {2.0 * a, 3.0 * a, 4.0 * a})
        for (const Vec3& d : {Vec3(1, 0, 0), Vec3(0, -1, 0), Vec3(0, 0, 1), Vec3(1, 1, 1).normalized(), Vec3(-1, 1, 0).normalized()})
            probes.push_back(centre + r * d);
    return probes;
}

// Where the body falls on the grid changes its staircase, and the result with it: each check runs
// with the body's centre at three sub-cell positions (a cell corner, a cell centre, a generic point),
// fixed by an extra box of whole cells around it, and reports the worst.
const std::array<Vec3, 3> kShifts = {Vec3(0.0, 0.0, 0.0), Vec3(0.5, 0.5, 0.5), Vec3(0.23, 0.61, 0.87)};

void pin(SurfaceRadiationOptions& o, const Vec3& centre, double reach, const Vec3& shift)
{
    const double dx = o.soundSpeed / o.frequencyHz / o.cellsPerWavelength;
    const double half = std::ceil(reach / dx) * dx;
    o.margin = 2.0 * dx;
    o.extraBox = {{centre + dx * shift - Vec3::Constant(half), centre + dx * shift + Vec3::Constant(half)}};
}

struct Worst {
    double amplitude = 0.0, phase = 0.0;          // over every probe and position
    double powerLow = 1e9, powerHigh = 0.0;       // radiatedPower / exact, the range over the positions
    double balance = 0.0;                         // |radiatedPower - surfacePower| / exact, worst
    double seconds = 0.0;                         // the longest run
    double power() const { return std::max(std::abs(powerLow - 1.0), std::abs(powerHigh - 1.0)); }
    void add(const RadiationRun& run, double exactPower)
    {
        amplitude = std::max(amplitude, run.amplitudeError);
        phase = std::max(phase, run.phaseError);
        powerLow = std::min(powerLow, run.result.radiatedPower / exactPower);
        powerHigh = std::max(powerHigh, run.result.radiatedPower / exactPower);
        balance = std::max(balance, std::abs(run.result.radiatedPower - run.result.surfacePower) / exactPower);
        seconds = std::max(seconds, run.seconds);
    }
    void print(const char* what) const
    {
        std::printf("%s: worst amplitude %.4f, phase %.4f rad, power %.4f .. %.4f of exact, box - surface %.1e, longest run %.2f s\n", what, amplitude,
                    phase, powerLow, powerHigh, balance, seconds);
    }
};

Worst pulsate(double ka, double cellsPerWavelength)
{
    const double a = 0.05, U = 1e-3, k = ka / a, f = k * kC / (2.0 * kPi);
    const Vec3 centre(0.013, -0.007, 0.004);
    Worst worst;
    for (const Vec3& shift : kShifts) {
        SurfaceRadiationOptions o = options(f, cellsPerWavelength, 0.0);
        o.probes = sphereProbes(centre, a);
        pin(o, centre, 4.0 * a + 3.5 * kC / f / cellsPerWavelength, shift);
        char label[128];
        std::snprintf(label, sizeof label, "pulsating sphere ka %.1f, %.0f cells per wavelength (a = %.1f cells), shift (%.2f %.2f %.2f)", ka,
                      cellsPerWavelength, cellsPerWavelength * ka / (2.0 * kPi), shift.x(), shift.y(), shift.z());
        const RadiationRun run = radiate(
            label, sphere(centre, a, 4000, [&](const Vec3&) { return C(U, 0.0); }), [&](const Vec3& x) { return (x - centre).norm() < a; }, o,
            [&](const Vec3& x) { return pulsatingSphere(a, U, k, (x - centre).norm()); });
        worst.add(run, pulsatingSpherePower(a, U, k));
        EXPECT_LT(run.result.steadiness, 1e-6);
    }
    char what[96];
    std::snprintf(what, sizeof what, "pulsating sphere ka %.1f at %.0f cells per wavelength", ka, cellsPerWavelength);
    worst.print(what);
    return worst;
}

// The oscillating rigid sphere: exact p = -j rho c U cos(theta) h1(kr) / h1'(ka) (h1 the outgoing spherical Hankel
// function), power 1/2 Re(-j rho c U^2 h1(ka) / h1'(ka)) 4 pi a^2 / 3.
struct DipoleWorst {
    Worst field;            // amplitude and phase where |cos(theta)| > 0.3, power
    double pattern = 0.0;   // | |p(theta)| / |p(0)| - |cos(theta)| |
    double null = 0.0;      // |p(90 degrees)| / |p(0)|, three azimuths
    double flip = 0.0;      // | arg(p(180) / p(0)) - pi |
};

DipoleWorst oscillate(double ka, double cellsPerWavelength)
{
    const double a = 0.05, U = 1e-3, k = ka / a, f = k * kC / (2.0 * kPi), r = 3.0 * a;
    const Vec3 centre(-0.006, 0.011, 0.003);
    const auto exact = [&](const Vec3& x) {
        const Vec3 d = x - centre;
        return -kJ * kRho * kC * U * (d.z() / d.norm()) * hankel2(1, k * d.norm()) / hankel2Derivative(1, ka);
    };
    const double power = 0.5 * std::real(-kJ * kRho * kC * U * U * hankel2(1, ka) / hankel2Derivative(1, ka)) * 4.0 * kPi * a * a / 3.0;
    DipoleWorst worst;
    for (const Vec3& shift : kShifts) {
        SurfaceRadiationOptions o = options(f, cellsPerWavelength, 0.0);
        std::vector<double> angles;
        for (int deg = 0; deg <= 180; deg += 30) {
            angles.push_back(deg * kPi / 180.0);
            o.probes.push_back(centre + r * Vec3(std::sin(angles.back()), 0.0, std::cos(angles.back())));
        }
        o.probes.push_back(centre + r * Vec3(0.0, 1.0, 0.0));  // the null in two more azimuths
        o.probes.push_back(centre + r * Vec3(-1.0, -1.0, 0.0).normalized());
        pin(o, centre, r + 3.5 * kC / f / cellsPerWavelength, shift);
        const auto start = std::chrono::steady_clock::now();
        auto result = radiateSurface(sphere(centre, a, 4000, [&](const Vec3& n) { return C(U * n.z(), 0.0); }),
                                     [&](const Vec3& x) { return (x - centre).norm() < a; }, o);
        RadiationRun run;
        run.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        EXPECT_TRUE(result.ok()) << result.message();
        if (!result.ok())
            return worst;
        run.result = result.take();
        const std::vector<C>& p = run.result.probePressure;
        for (size_t q = 0; q < angles.size(); ++q) {
            worst.pattern = std::max(worst.pattern, std::abs(std::abs(p[q]) / std::abs(p[0]) - std::abs(std::cos(angles[q]))));
            if (std::abs(std::cos(angles[q])) > 0.3) {
                run.amplitudeError = std::max(run.amplitudeError, std::abs(std::abs(p[q]) / std::abs(exact(o.probes[q])) - 1.0));
                run.phaseError = std::max(run.phaseError, std::abs(std::arg(p[q] / exact(o.probes[q]))));
            }
        }
        for (const size_t q : {size_t{3}, angles.size(), angles.size() + 1})
            worst.null = std::max(worst.null, std::abs(p[q]) / std::abs(p[0]));
        worst.flip = std::max(worst.flip, std::abs(std::abs(std::arg(p[angles.size() - 1] / p[0])) - kPi));
        worst.field.add(run, power);
        std::printf("oscillating sphere ka %.1f, %.0f cells per wavelength, shift (%.2f %.2f %.2f): %d steps, %.2f s: amplitude %.4f, phase %.4f, power "
                    "%.4f\n",
                    ka, cellsPerWavelength, shift.x(), shift.y(), shift.z(), run.result.steps, run.seconds, run.amplitudeError, run.phaseError,
                    run.result.radiatedPower / power);
        for (const auto& w : run.result.warnings)
            std::printf("  warning: %s\n", w.c_str());
    }
    char what[128];
    std::snprintf(what, sizeof what, "oscillating sphere ka %.1f at %.0f cells per wavelength (pattern %.4f, null %.1e, front-back %.4f rad off pi)", ka,
                  cellsPerWavelength, worst.pattern, worst.null, worst.flip);
    worst.field.print(what);
    return worst;
}

}  // namespace

TEST(SurfaceRadiation, APulsatingSphereMatchesTheClosedFormInAmplitudePhaseAndPower)
{
    // Each tolerance sits above the error found, the worst over 15 probes at 2 to 4 radii and three
    // positions of the sphere on the grid (the numbers are in docs/verification/REFERENCE_RESULTS.md).
    // ka = 1.5 at 10 cells per wavelength: the sphere is 2.4 cells in radius. Found: amplitude 6.7 %,
    // phase 0.069 rad, power 0.978 .. 0.993 of exact.
    const Worst coarse = pulsate(1.5, 10.0);
    EXPECT_LT(coarse.amplitude, 0.08);
    EXPECT_LT(coarse.phase, 0.08);
    EXPECT_LT(coarse.power(), 0.03);
    // The two powers are equal in any steady state (the scheme's energy balance over the lossless air
    // between the patches and the box): their agreement shows the run steady and the box closed; it is
    // not a second accuracy check.
    EXPECT_LT(coarse.balance, 1e-6);

    // At 20 cells per wavelength (4.8 cells of radius). Found: amplitude 2.6 %, phase 0.020 rad, power
    // 0.972 .. 0.994. The field's error falls by 2.6 for half the cell; the power's does not fall: it
    // follows where the staircase puts the sphere's effective radius (the power of a given volume
    // velocity goes as 1 / (1 + (ka)^2), so 0.2 cell of radius is 3 % at ka = 1.5).
    const Worst fine = pulsate(1.5, 20.0);
    EXPECT_LT(fine.amplitude, 0.035);
    EXPECT_LT(fine.phase, 0.03);
    EXPECT_LT(fine.power(), 0.035);
    EXPECT_LT(fine.balance, 1e-6);
    EXPECT_LT(fine.amplitude, coarse.amplitude / 2.0);

    // ka = 0.5: the sphere is small against the wavelength and must still be resolved in cells:
    // 40 cells per wavelength give 3.2 cells of radius. Found: amplitude 0.87 %, phase 0.014 rad, power
    // 0.988 .. 0.999.
    const Worst small = pulsate(0.5, 40.0);
    EXPECT_LT(small.amplitude, 0.012);
    EXPECT_LT(small.phase, 0.02);
    EXPECT_LT(small.power(), 0.016);
    EXPECT_LT(small.balance, 1e-6);
}

TEST(SurfaceRadiation, AnOscillatingSphereRadiatesTheDipoleWithItsNullAtNinetyDegrees)
{
    // A rigid sphere moving along z (v_n = U cos(theta)) at ka = 1. The pattern, its null and the
    // antiphase of front and back are resolved closely; the dipole's strength is not: the staircase
    // makes the body move more air than the sphere, an error of the first order in dx / a (where the
    // monopole's, set by the volume velocity, is of the second).
    // 20 cells per wavelength, 3.2 cells of radius. Found: |p(theta)| / |p(0)| within 0.0065 of |cos(theta)|,
    // the null 1.4e-2 of the axis, front and back in antiphase within 0.0096 rad; amplitude 9.8 % high, phase
    // 0.042 rad, power 1.13 .. 1.19 of exact.
    const DipoleWorst coarse = oscillate(1.0, 20.0);
    EXPECT_LT(coarse.pattern, 0.01);
    EXPECT_LT(coarse.null, 0.02);
    EXPECT_LT(coarse.flip, 0.015);
    EXPECT_LT(coarse.field.amplitude, 0.12);
    EXPECT_LT(coarse.field.phase, 0.055);
    EXPECT_LT(coarse.field.power(), 0.23);
    EXPECT_LT(coarse.field.balance, 1e-6);
    // 40 cells per wavelength, 6.4 cells of radius. Found: pattern 0.0036, null 3.6e-3, antiphase within
    // 0.0023 rad; amplitude 4.7 % high, phase 0.023 rad, power 1.06 .. 1.08: half the error for half the cell.
    const DipoleWorst fine = oscillate(1.0, 40.0);
    EXPECT_LT(fine.pattern, 0.006);
    EXPECT_LT(fine.null, 0.006);
    EXPECT_LT(fine.flip, 0.005);
    EXPECT_LT(fine.field.amplitude, 0.06);
    EXPECT_LT(fine.field.phase, 0.03);
    EXPECT_LT(fine.field.power(), 0.10);
    EXPECT_LT(fine.field.balance, 1e-6);
    EXPECT_LT(fine.field.amplitude, coarse.field.amplitude / 1.6);  // at least first order in dx
}

TEST(SurfaceRadiation, ARigidWallDoublesTheMonopoleStandingOnIt)
{
    // A pulsating hemisphere standing on a rigid wall: by symmetry its field is the whole pulsating
    // sphere's, from half the volume velocity, so per unit volume velocity the wall doubles the pressure
    // and the power (the image source). The wall z = 0 is the grid's own face; the sphere in free space,
    // the hemisphere and its mirror image, is run on the same cells mirrored.
    const double a = 0.05, U = 1e-3, ka = 1.5, k = ka / a, f = k * kC / (2.0 * kPi), cpw = 20.0, dx = kC / f / cpw;
    const Vec3 centre(0.009, -0.004, 0.0);
    SurfaceRadiationOptions o = options(f, cpw, 0.0);
    o.rigidPlane = std::make_pair(Vec3(0.0, 0.0, 0.0), Vec3(0.0, 0.0, 1.0));
    for (const double r : {2.0 * a, 3.0 * a, 4.0 * a})
        for (const double deg : {0.0, 45.0, 80.0, 90.0}) {  // 90: on the wall
            const double t = deg * kPi / 180.0, phi = 0.7 * r / a;
            o.probes.push_back(centre + r * Vec3(std::sin(t) * std::cos(phi), std::sin(t) * std::sin(phi), std::cos(t)));
        }
    pin(o, centre, 4.0 * a + 3.5 * dx, kShifts[2] - Vec3(0.0, 0.0, kShifts[2].z()));  // z = 0 stays a face of the cells
    const VibratingSurface hemisphere = sphere(centre, a, 4000, [&](const Vec3&) { return C(U, 0.0); }, true);
    VibratingSurface whole = hemisphere;
    double volumeVelocity = 0.0;
    for (size_t m = 0; m < hemisphere.points.size(); ++m) {
        volumeVelocity += hemisphere.areas[m] * U;
        whole.points.push_back(Vec3(hemisphere.points[m].x(), hemisphere.points[m].y(), -hemisphere.points[m].z()));
        whole.normals.push_back(Vec3(hemisphere.normals[m].x(), hemisphere.normals[m].y(), -hemisphere.normals[m].z()));
        whole.areas.push_back(hemisphere.areas[m]);
        whole.normalVelocity.push_back(hemisphere.normalVelocity[m]);
    }
    EXPECT_NEAR(volumeVelocity, 2.0 * kPi * a * a * U, 1e-12);
    const auto inside = [&](const Vec3& x) { return (x - centre).norm() < a; };
    const auto exact = [&](const Vec3& x) { return pulsatingSphere(a, U, k, (x - centre).norm()); };
    const RadiationRun wall = radiate("pulsating hemisphere on a rigid wall, ka 1.5 at 20 cells per wavelength", hemisphere, inside, o, exact);
    SurfaceRadiationOptions free = o;
    free.rigidPlane.reset();
    free.extraBox[0].first.z() = -free.extraBox[0].second.z();
    const RadiationRun open = radiate("the whole sphere in free space on the mirrored cells", whole, inside, free, exact);
    // Per unit volume velocity the wall's pressure over the free one is 2 (Q_wall = Q_free / 2, the same p).
    double doubling = 0.0;
    for (size_t q = 0; q < o.probes.size(); ++q)
        doubling = std::max(doubling, std::abs(wall.result.probePressure[q] / open.result.probePressure[q] - 1.0));
    const double power = pulsatingSpherePower(a, U, k);
    std::printf("  wall against free space, per unit volume velocity: pressure %.2e off twice; power on the wall %.5f of half the sphere's (surface "
                "%.5f), in free space %.5f of the sphere's\n",
                doubling, wall.result.radiatedPower / (0.5 * power), wall.result.surfacePower / (0.5 * power), open.result.radiatedPower / power);
    // Found at this position: the hemisphere against the closed form within 1.3 % in amplitude and 0.016 rad
    // in phase (the probes on the wall included); the wall's pressure per unit volume velocity twice the free
    // sphere's within 1.8e-3 (the patches at the rim, where the wall's face and the mirrored body differ);
    // the power on the wall 0.997 of half the sphere's. Elsewhere on the grid the closed-form errors vary as
    // the free sphere's (the first test).
    EXPECT_LT(wall.amplitudeError, 0.02);
    EXPECT_LT(wall.phaseError, 0.025);
    EXPECT_LT(doubling, 0.005);
    EXPECT_NEAR(wall.result.radiatedPower, 0.5 * power, 0.01 * 0.5 * power);
    EXPECT_NEAR(wall.result.surfacePower, wall.result.radiatedPower, 1e-6 * power);
    EXPECT_NEAR(wall.result.radiatedPower / (0.5 * power), open.result.radiatedPower / power, 0.005);
    EXPECT_EQ(2 * wall.result.cells[2], open.result.cells[2]);  // the wall is the grid's face: nothing behind it
}

TEST(SurfaceRadiation, AShellThinnerThanACellIsReportedAndInvalidInputIsRefused)
{
    // A disc 1 mm thick, its two faces moving together along z, on a grid of 17 mm cells: no cell
    // centre is inside it, so nothing holds the faces' volume velocities apart. The result says so.
    const double f = 2000.0, radius = 0.05, U = 1e-3;
    VibratingSurface disc;
    for (int i = -6; i <= 6; ++i)
        for (int j = -6; j <= 6; ++j) {
            const Vec3 x(i * radius / 6.0, j * radius / 6.0, 0.0);
            if (x.norm() > radius)
                continue;
            for (const double side : {1.0, -1.0}) {
                disc.points.push_back(x + Vec3(0.0, 0.0, side * 0.5e-3));
                disc.normals.push_back(Vec3(0.0, 0.0, side));
                disc.areas.push_back(radius * radius / 36.0);
                disc.normalVelocity.push_back(C(side * U, 0.0));
            }
        }
    const auto thin = [&](const Vec3& x) { return std::hypot(x.x(), x.y()) < radius && std::abs(x.z()) < 0.5e-3; };
    SurfaceRadiationOptions o = options(f, 10.0, 0.05);
    o.probes = {Vec3(0.0, 0.0, 0.1)};
    auto result = radiateSurface(disc, thin, o);
    ASSERT_TRUE(result.ok()) << result.message();
    const auto said = [&](const std::string& words) {
        for (const auto& w : result.value().warnings)
            if (w.find(words) != std::string::npos)
                return true;
        return false;
    };
    EXPECT_EQ(result.value().rigidCells, 0);
    EXPECT_TRUE(said("occupies no cell"));
    EXPECT_TRUE(said("opposite orientation"));
    EXPECT_TRUE(said("no rigid cell within 1.5 cells behind them"));
    // Thickened to a cell, the body holds them apart: no such warning.
    const double dx = result.value().dx;
    auto thick = radiateSurface(disc, [&](const Vec3& x) { return std::hypot(x.x(), x.y()) < radius && std::abs(x.z()) < 0.75 * dx; }, o);
    ASSERT_TRUE(thick.ok()) << thick.message();
    EXPECT_GT(thick.value().rigidCells, 0);
    for (const auto& w : thick.value().warnings) {
        EXPECT_EQ(w.find("opposite orientation"), std::string::npos) << w;
        EXPECT_EQ(w.find("occupies no cell"), std::string::npos) << w;
    }
    EXPECT_FALSE(thick.value().fidelity.empty());
    EXPECT_GE(thick.value().assumptions.size(), 5u);

    // A probe behind a rigid wall has no air around it: zero, and said. A wall not along a grid axis is
    // staircased: its cells are rigid, and the assumptions say so.
    SurfaceRadiationOptions walled = o;
    walled.rigidPlane = std::make_pair(Vec3(0.0, 0.0, -0.03), Vec3(0.0, 0.0, 1.0));
    walled.probes.push_back(Vec3(0.0, 0.0, -0.05));
    auto behindProbe = radiateSurface(disc, [&](const Vec3& x) { return std::hypot(x.x(), x.y()) < radius && std::abs(x.z()) < 0.75 * dx; }, walled);
    ASSERT_TRUE(behindProbe.ok()) << behindProbe.message();
    EXPECT_EQ(behindProbe.value().probePressure[1], C(0.0, 0.0));
    EXPECT_NE(std::abs(behindProbe.value().probePressure[0]), 0.0);
    bool told = false;
    for (const auto& w : behindProbe.value().warnings)
        told = told || w.find("behind the rigid plane") != std::string::npos;
    EXPECT_TRUE(told);
    SurfaceRadiationOptions tilted = o;
    tilted.rigidPlane = std::make_pair(Vec3(0.0, 0.0, -0.03), Vec3(0.3, 0.0, 1.0).normalized());
    auto stair = radiateSurface(disc, [&](const Vec3& x) { return std::hypot(x.x(), x.y()) < radius && std::abs(x.z()) < 0.75 * dx; }, tilted);
    ASSERT_TRUE(stair.ok()) << stair.message();
    EXPECT_GT(stair.value().rigidCells, thick.value().rigidCells);
    EXPECT_TRUE(std::isfinite(stair.value().radiatedPower));
    EXPECT_NE(stair.value().assumptions.back().find("staircased"), std::string::npos);

    // Refused.
    SurfaceRadiationOptions cuda = o;
    cuda.compute.backend = compute::ComputeBackend::Cuda;
    EXPECT_FALSE(radiateSurface(disc, thin, cuda).ok());
    VibratingSurface broken = disc;
    broken.areas.pop_back();
    EXPECT_FALSE(radiateSurface(broken, thin, o).ok());
    broken = disc;
    broken.normals[0] = Vec3::Zero();
    EXPECT_FALSE(radiateSurface(broken, thin, o).ok());
    SurfaceRadiationOptions coarse = o;
    coarse.cellsPerWavelength = 3.0;
    EXPECT_FALSE(radiateSurface(disc, thin, coarse).ok());
    SurfaceRadiationOptions none = o;
    none.frequencyHz = 0.0;
    EXPECT_FALSE(radiateSurface(disc, thin, none).ok());
    SurfaceRadiationOptions behind = o;
    behind.rigidPlane = std::make_pair(Vec3(0.0, 0.0, 0.02), Vec3(0.0, 0.0, 1.0));
    const auto refused = radiateSurface(disc, thin, behind);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("behind the rigid plane"), std::string::npos) << refused.message();
}
