// Water in the singing bowl (REQ-CHAT-20261130-012, Prompt 40 stage 3b, RES-VMF-025..029): the
// dispersion relation, the viscous damping against Lamb's limits, the complex Bessel function, the
// added mass against the analytic potential flow in a cylinder, the wall's boundary layer, the piston
// wavemaker, the damped Mathieu threshold by Floquet integration, the Faraday onset against Terwagne
// and Bush's measurements, and the water in the reference bowl.

#include "coupling/BowlWater.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace resonant;
using namespace resonant::coupling;
using Complex = std::complex<double>;

namespace {

constexpr double kPi = 3.14159265358979323846;

// Water as Terwagne and Bush state it.
WaterProperties tbWater()
{
    WaterProperties w;
    w.density = 1000.0;
    w.surfaceTension = 0.072;
    w.kinematicViscosity = 1.0e-6;
    w.surface = "inextensible";
    return w;
}

// I_{n+1}(x) / I_n(x) by its continued fraction (no overflow at large x).
double besselIRatio(int n, double x)
{
    double f = 0.0;
    const int levels = std::min(40000, 100 + 2 * static_cast<int>(x));
    for (int k = levels; k >= 1; --k)
        f = 1.0 / (2.0 * (n + k) / x + f);
    return f;
}

// The analytic potential flow in a cylindrical container of radius R and depth h, rigid bottom,
// free surface at zero potential, the side wall's normal velocity V(z) cos n theta: phi = sum a_m
// I_n(kappa_m r) cos(kappa_m z) cos n theta, kappa_m h = (m - 1/2) pi. Returns rho * pi * R * the
// integral of phi V over the wall, and fills the wall's tangential slip integrals for the boundary
// layer (pi * the integral of (phi_z^2 + (n phi / R)^2) R dz on the side, and of (phi_r^2 + (n phi /
// r)^2) r dr on the bottom).
double cylinderAddedMass(double radius, double depth, int n, const std::function<double(double)>& velocity, double density,
                         double* slip = nullptr)
{
    const int terms = 800, points = 16000;
    std::vector<double> coefficient(terms), ratio(terms), kappa(terms);  // a_m I_n(kappa R), I_n / I_n' at R
    for (int m = 0; m < terms; ++m) {
        kappa[size_t(m)] = (m + 0.5) * kPi / depth;
        const double x = kappa[size_t(m)] * radius;
        const double r1 = besselIRatio(n, x);   // I_{n+1} / I_n
        const double dlog = r1 + n / x;         // I_n' / I_n
        // The projection of V on cos(kappa z): (2 / h) * integral (Simpson).
        double proj = 0.0;
        for (int i = 0; i <= points; ++i) {
            const double z = depth * i / points;
            const double wgt = (i == 0 || i == points) ? 1.0 : (i % 2 ? 4.0 : 2.0);
            proj += wgt * velocity(z) * std::cos(kappa[size_t(m)] * z);
        }
        proj *= depth / points / 3.0 * 2.0 / depth;
        // a_m kappa I_n'(kappa R) = proj: the potential at the wall a_m I_n(kappa R) = proj / (kappa dlog).
        coefficient[size_t(m)] = proj / (kappa[size_t(m)] * dlog);
        ratio[size_t(m)] = dlog;
    }
    const auto phiWall = [&](double z) {
        double s = 0.0;
        for (int m = 0; m < terms; ++m)
            s += coefficient[size_t(m)] * std::cos(kappa[size_t(m)] * z);
        return s;
    };
    double mass = 0.0;
    for (int i = 0; i <= points; ++i) {
        const double z = depth * i / points;
        const double wgt = (i == 0 || i == points) ? 1.0 : (i % 2 ? 4.0 : 2.0);
        mass += wgt * phiWall(z) * velocity(z);
    }
    mass *= depth / points / 3.0;
    if (slip) {
        // The side: phi_z and n phi / R.
        double side = 0.0;
        for (int i = 0; i <= points; ++i) {
            const double z = depth * i / points;
            double pz = 0.0;
            for (int m = 0; m < terms; ++m)
                pz -= coefficient[size_t(m)] * kappa[size_t(m)] * std::sin(kappa[size_t(m)] * z);
            const double p = phiWall(z);
            const double wgt = (i == 0 || i == points) ? 1.0 : (i % 2 ? 4.0 : 2.0);
            side += wgt * (pz * pz + n * n * p * p / (radius * radius)) * radius;
        }
        side *= depth / points / 3.0;
        // The bottom (z = 0): phi(r, 0) = sum a_m I_n(kappa r), from the wall value through I_n(kappa r) / I_n(kappa R).
        double floor = 0.0;
        const int rp = 1000;
        for (int i = 1; i <= rp; ++i) {
            const double r = radius * (i - 0.5) / rp;
            double p = 0.0, pr = 0.0;
            for (int m = 0; m < terms; ++m) {
                const double x = kappa[size_t(m)] * r, X = kappa[size_t(m)] * radius;
                if (X > 600.0)
                    break;  // beyond: negligible on the bottom, and I_n would overflow
                const double scale = std::cyl_bessel_i(n, x) / std::cyl_bessel_i(n, X);
                p += coefficient[size_t(m)] * scale;
                pr += coefficient[size_t(m)] * scale * kappa[size_t(m)] * (besselIRatio(n, x) + n / x);
            }
            floor += (pr * pr + n * n * p * p / (r * r)) * r * (radius / rp);
        }
        *slip = kPi * (side + floor);
    }
    return density * kPi * radius * mass;
}

// The cylinder as a water section: the bottom from the axis, then the side wall up to the waterline.
WaterSection cylinderSection(double radius, double depth, int n, const std::function<double(double)>& velocity)
{
    WaterSection s;
    s.harmonic = n;
    const int bottom = 40, side = 80;
    for (int i = 0; i < bottom; ++i) {
        s.wall.push_back({radius * i / bottom, 0.0});
        s.normal.push_back(0.0);
    }
    for (int i = 0; i <= side; ++i) {
        const double z = depth * i / side;
        s.wall.push_back({radius, z});
        s.normal.push_back(velocity(z));
    }
    return s;
}

}  // namespace

TEST(BowlWater, TheDispersionRelationHasItsClosedFormLimits)
{
    const WaterProperties w = tbWater();
    // The minimum phase speed of capillary-gravity waves: c_min = (4 g sigma / rho)^(1/4) at
    // k = sqrt(rho g / sigma) (Lamb section 267).
    double best = 1e300, kBest = 0.0;
    for (double k = 100.0; k < 1000.0; k += 0.05) {
        const double c = surfaceWaveFrequency(w, k) / k;
        if (c < best) {
            best = c;
            kBest = k;
        }
    }
    const double cMin = std::pow(4 * w.gravity * w.surfaceTension / w.density, 0.25), kMin = std::sqrt(w.density * w.gravity / w.surfaceTension);
    std::printf("minimum phase speed %.5f m/s at %.3f mm (closed form %.5f m/s at %.3f mm)\n", best, 2e3 * kPi / kBest, cMin, 2e3 * kPi / kMin);
    EXPECT_NEAR(best / cMin, 1.0, 1e-6);
    EXPECT_NEAR(kBest / kMin, 1.0, 1e-3);
    // The limits: deep gravity waves, capillary waves, shallow water.
    WaterProperties g = w;
    g.surfaceTension = 0.0;
    EXPECT_NEAR(surfaceWaveFrequency(g, 2.0), std::sqrt(w.gravity * 2.0), 1e-12);
    EXPECT_NEAR(surfaceWaveFrequency(g, 0.01, 0.1) / (0.01 * std::sqrt(w.gravity * 0.1)), 1.0, 1e-4);
    EXPECT_NEAR(surfaceWaveFrequency(w, 1e5) / std::sqrt(w.surfaceTension * 1e15 / w.density), 1.0, 1e-4);
    // The inverse and the group velocity (3/2 of the phase speed for capillary waves, 1/2 for gravity waves).
    for (double omega : {5.0, 300.0, 2200.0})
        EXPECT_NEAR(surfaceWaveFrequency(w, surfaceWaveNumber(w, omega, 0.03), 0.03) / omega, 1.0, 1e-12);
    EXPECT_NEAR(surfaceWaveGroupVelocity(w, 1e5) / (surfaceWaveFrequency(w, 1e5) / 1e5), 1.5, 1e-3);
    EXPECT_NEAR(surfaceWaveGroupVelocity(g, 2.0) / (surfaceWaveFrequency(g, 2.0) / 2.0), 0.5, 1e-6);
}

TEST(BowlWater, TheViscousDampingIsLambsForACleanAndForAnInextensibleSurface)
{
    // The exact linear dispersion relations' roots against their classical limits, where the limits
    // hold (a viscosity a hundredth of water's): 2 nu k^2 for a clean surface (Lamb section 349) and
    // k sqrt(nu omega) / (2 sqrt 2) for an inextensible film (Lamb section 351).
    {
        WaterProperties thin = tbWater();
        thin.kinematicViscosity = 1e-8;
        for (double k : {1700.0, 3700.0}) {
            const double omega = surfaceWaveFrequency(thin, k);
            const double clean = viscousSurfaceWave(thin, k, "clean").value().damping;
            const double film = viscousSurfaceWave(thin, k, "inextensible").value().damping;
            EXPECT_NEAR(clean / (2 * thin.kinematicViscosity * k * k), 1.0, 0.01) << k;
            EXPECT_NEAR(film / (k * std::sqrt(thin.kinematicViscosity * omega) / (2 * std::sqrt(2.0))), 1.0, 0.01) << k;
        }
    }
    // At water's viscosity the next term of Lamb's relation matters at these wavelengths (about 5 %):
    // beta = 2 nu k^2 (1 - sqrt(nu k^2 / (2 omega))) for the clean surface.
    const WaterProperties w = tbWater();
    for (double k : {1700.0, 2600.0, 3700.0}) {
        const double omega = surfaceWaveFrequency(w, k);
        auto clean = viscousSurfaceWave(w, k, "clean");
        auto film = viscousSurfaceWave(w, k, "inextensible");
        ASSERT_TRUE(clean) << clean.message();
        ASSERT_TRUE(film) << film.message();
        const double lambClean = 2 * w.kinematicViscosity * k * k;
        const double lambFilm = k * std::sqrt(w.kinematicViscosity * omega) / (2 * std::sqrt(2.0));
        std::printf("k %.0f /m (%.1f Hz): clean %.3f /s (2 nu k^2 %.3f), inextensible %.3f /s (Lamb %.3f), ratio %.2f\n", k,
                    omega / (2 * kPi), clean.value().damping, lambClean, film.value().damping, lambFilm,
                    film.value().damping / clean.value().damping);
        const double nextClean = lambClean * (1 - std::sqrt(w.kinematicViscosity * k * k / (2 * omega)));
        EXPECT_NEAR(clean.value().damping / nextClean, 1.0, 0.005);
        EXPECT_NEAR(film.value().damping / lambFilm, 1.0, 0.1);
        EXPECT_NEAR(clean.value().frequency / omega, 1.0, 0.01);
    }
}

TEST(BowlWater, TheComplexBesselFunctionAgreesWithTheLibraryAndItsSeries)
{
    for (int n : {0, 1, 2, 5})
        for (double x : {0.3, 4.0, 17.0, 24.9, 25.1, 80.0, 300.0})
            EXPECT_NEAR(besselJ(n, Complex(x, 0.0)).real(), std::cyl_bessel_j(n, x), 1e-9 * (1 + std::abs(std::cyl_bessel_j(n, x)))) << n << " " << x;
    // Off the real axis: the power series for moderate |z|, continuity across |z| = 25.
    const auto series = [](int n, Complex z) {
        Complex term = std::pow(0.5 * z, n) / std::tgamma(n + 1.0), sum = term;
        for (int k = 1; k < 200; ++k) {
            term *= -(0.25 * z * z) / (double(k) * (k + n));
            sum += term;
        }
        return sum;
    };
    for (int n : {2, 3})
        for (Complex z : {Complex(3.0, 0.5), Complex(10.0, 2.0), Complex(18.0, -3.0)})
            EXPECT_LT(std::abs(besselJ(n, z) - series(n, z)), 1e-9 * std::abs(series(n, z))) << n << " " << z;
    // Either side of the switch from Miller's recurrence to Hankel's expansion (|z| = 25).
    for (int n : {2, 4})
        for (Complex z : {Complex(24.8, 2.4), Complex(24.95, 2.4), Complex(25.1, 2.4)})
            EXPECT_LT(std::abs(besselJ(n, z) - series(n, z)), 1e-5 * std::abs(series(n, z))) << n << " " << z;
    // The recurrence J_{n-1} + J_{n+1} = (2 n / z) J_n far out, where Hankel's expansion serves.
    for (int n : {2, 3})
        for (Complex z : {Complex(60.0, 5.0), Complex(300.0, 3.0)}) {
            const Complex lhs = besselJ(n - 1, z) + besselJ(n + 1, z), rhs = 2.0 * n / z * besselJ(n, z);
            EXPECT_LT(std::abs(lhs - rhs), 1e-10 * (std::abs(lhs) + std::abs(besselJ(n, z)))) << n << " " << z;
        }
}

TEST(BowlWater, TheAddedMassMatchesThePotentialFlowInACylinder)
{
    // The fan mesh's potential flow against the analytic series, for wall velocities growing as z / h
    // and as (z / h)^2 (a bowl's wall moves most at the top, little at the bottom), n = 2 and 3.
    const double radius = 0.08, depth = 0.05, rho = 1000.0;
    for (int n : {2, 3})
        for (int profile : {0, 1}) {
            const auto v = [&](double z) { return profile == 0 ? z / depth : (z / depth) * (z / depth); };
            const double exact = cylinderAddedMass(radius, depth, n, v, rho);
            auto fe = solveWaterPotential(cylinderSection(radius, depth, n, v), rho, 120, 60);
            ASSERT_TRUE(fe) << fe.message();
            std::printf("cylinder n %d, %s: added mass %.6f kg (analytic %.6f kg): %+.3f %%\n", n, profile ? "(z/h)^2" : "z/h",
                        fe.value().addedMass, exact, 100 * (fe.value().addedMass / exact - 1));
            EXPECT_NEAR(fe.value().addedMass / exact, 1.0, 0.01);
        }
    // A deep container: each further metre of depth adds the two-dimensional interior limit rho pi
    // R^2 / n (the ends' corrections cancel in the difference).
    const auto uniform = [](double) { return 1.0; };
    const double perDepth = cylinderAddedMass(radius, 2.0, 2, uniform, rho) - cylinderAddedMass(radius, 1.0, 2, uniform, rho);
    std::printf("deep: %.5f kg/m against rho pi R^2 / n = %.5f kg/m\n", perDepth, rho * kPi * radius * radius / 2);
    EXPECT_NEAR(perDepth / (rho * kPi * radius * radius / 2), 1.0, 0.01);
}

TEST(BowlWater, TheWallsBoundaryLayerUsesTheFlowsSlipOnTheWall)
{
    // The slip of the potential flow along a cylinder's wetted wall (the wall itself still): the fan
    // mesh's wall values against the analytic series. With the wall still at the waterline the slip is
    // smooth; with the wall moving there it is singular where the wall meets the free surface (zero
    // potential against a normal velocity), and the mesh's finite differences catch it to about 6 %.
    const double radius = 0.08, depth = 0.05;
    for (int profile : {0, 1}) {
        const auto v = [&](double z) { return profile == 0 ? std::sin(kPi * z / depth) : (z / depth) * (z / depth); };
        double exact = 0.0;
        cylinderAddedMass(radius, depth, 2, v, 1000.0, &exact);
        auto fe = solveWaterPotential(cylinderSection(radius, depth, 2, v), 1000.0, 160, 60);
        ASSERT_TRUE(fe) << fe.message();
        const auto& f = fe.value();
        double sum = 0.0, previous = 0.0;
        for (size_t j = 0; j < f.arc.size(); ++j) {
            const double r = f.point[j][0];
            const double g =
                r > 0 ? kPi * (f.tangentialDerivative[j] * f.tangentialDerivative[j] + 4 * f.potential[j] * f.potential[j] / (r * r)) * r : 0.0;
            if (j > 0)
                sum += 0.5 * (g + previous) * (f.arc[j] - f.arc[j - 1]);
            previous = g;
        }
        std::printf("wall slip integral, %s: %.6e (analytic %.6e): %+.2f %%\n", profile ? "(z/h)^2" : "sin(pi z/h)", sum, exact,
                    100 * (sum / exact - 1));
        EXPECT_NEAR(sum / exact, 1.0, profile == 0 ? 0.02 : 0.08);
    }
}

TEST(BowlWater, HavelocksPistonGivesTwiceItsStrokeInDeepWaterAndKhInShallow)
{
    EXPECT_DOUBLE_EQ(pistonWaveFactor(3000.0, 0.0), 2.0);
    EXPECT_NEAR(pistonWaveFactor(3000.0, 0.03), 2.0, 1e-12);
    EXPECT_NEAR(pistonWaveFactor(0.01, 0.1) / (0.01 * 0.1), 1.0, 1e-3);
    // The projection of a uniform piston on the progressive mode cosh k(z + h), done numerically.
    for (double kh : {0.3, 1.0, 2.5}) {
        double num = 0.0, den = 0.0;
        const int steps = 20000;
        for (int i = 0; i < steps; ++i) {
            const double z = (i + 0.5) / steps;  // z / h from the bottom
            num += std::cosh(kh * z) / steps;
            den += std::cosh(kh * z) * std::cosh(kh * z) / steps;
        }
        // The kinematic condition turns the mode's coefficient into the elevation: A / X = sinh(kh) *
        // (integral of cosh) / (integral of cosh^2).
        EXPECT_NEAR(num / den * std::sinh(kh), pistonWaveFactor(kh, 1.0), 1e-6) << kh;
    }
}

TEST(BowlWater, TheDampedMathieuThresholdMatchesFloquetIntegration)
{
    // a'' + 2 beta a' + w^2 (1 - 2 gamma cos 2 w t) a = 0: unstable for gamma > 2 beta / w (first
    // order), found here by integrating one forcing period (RK4) and bisecting on the largest Floquet
    // multiplier.
    const double w = 600.0;
    for (double beta : {3.0, 13.0, 40.0}) {
        const auto multiplier = [&](double gamma) {
            const double period = kPi / w;
            const int steps = 4000;
            const double dt = period / steps;
            double m[2][2];
            for (int col = 0; col < 2; ++col) {
                double a = col == 0 ? 1.0 : 0.0, v = col == 0 ? 0.0 : 1.0, t = 0.0;
                const auto acc = [&](double tt, double aa, double vv) { return -2 * beta * vv - w * w * (1 - 2 * gamma * std::cos(2 * w * tt)) * aa; };
                for (int i = 0; i < steps; ++i) {
                    const double k1a = v, k1v = acc(t, a, v);
                    const double k2a = v + 0.5 * dt * k1v, k2v = acc(t + 0.5 * dt, a + 0.5 * dt * k1a, v + 0.5 * dt * k1v);
                    const double k3a = v + 0.5 * dt * k2v, k3v = acc(t + 0.5 * dt, a + 0.5 * dt * k2a, v + 0.5 * dt * k2v);
                    const double k4a = v + dt * k3v, k4v = acc(t + dt, a + dt * k3a, v + dt * k3v);
                    a += dt / 6 * (k1a + 2 * k2a + 2 * k3a + k4a);
                    v += dt / 6 * (k1v + 2 * k2v + 2 * k3v + k4v);
                    t += dt;
                }
                m[0][col] = a;
                m[1][col] = v;
            }
            const double tr = m[0][0] + m[1][1], det = m[0][0] * m[1][1] - m[0][1] * m[1][0];
            const double disc = tr * tr / 4 - det;
            return disc >= 0 ? std::abs(tr / 2) + std::sqrt(disc) : std::sqrt(det);
        };
        double lo = 0.0, hi = 0.5;
        for (int i = 0; i < 50; ++i) {
            const double mid = 0.5 * (lo + hi);
            (multiplier(mid) < 1.0 ? lo : hi) = mid;
        }
        const double floquet = 0.5 * (lo + hi), first = 2 * beta / w;
        std::printf("beta / w %.4f: Floquet threshold %.6f, 2 beta / w %.6f (%+.3f %%)\n", beta / w, floquet, first, 100 * (floquet / first - 1));
        EXPECT_NEAR(floquet / first, 1.0, 0.01);
    }
}

TEST(BowlWater, TheFaradayOnsetLiesBetweenItsBoundsAndNearTerwagneAndBushsMeasurement)
{
    // Terwagne and Bush (2011) measured the onset of edge-induced Faraday waves in water-filled bowls
    // as Gamma_F = 3.5e-4 f^(5/3) (f in Hz). The model's onset for an inextensible surface lies within
    // 15 % of it from 144 to 300 Hz; a clean surface's is 2 to 3.2 times lower.
    const WaterProperties w = tbWater();
    for (double f : {144.0, 188.0, 300.0}) {
        const double omegaF = kPi * f;  // half the forcing
        const double k = surfaceWaveNumber(w, omegaF);
        const double bond1 = w.surfaceTension * k * k / (w.density * w.gravity);
        const double gClean = 4 * viscousSurfaceWave(w, k, "clean").value().damping * (1 + bond1) / omegaF;
        const double gFilm = 4 * viscousSurfaceWave(w, k, "inextensible").value().damping * (1 + bond1) / omegaF;
        const double measured = 3.5e-4 * std::pow(f, 5.0 / 3.0);
        std::printf("%.0f Hz: Gamma_F clean %.3f, inextensible %.3f, measured fit %.3f (inextensible %+.1f %%, clean / measured %.2f)\n", f,
                    gClean, gFilm, measured, 100 * (gFilm / measured - 1), gClean / measured);
        EXPECT_NEAR(gFilm / measured, 1.0, 0.15) << f;
        EXPECT_GT(measured / gClean, 2.0) << f;
        EXPECT_LT(measured / gClean, 3.2) << f;
    }
}

TEST(BowlWater, TheWaterLowersTheSingingFrequencyAndTheModelStatesItsOnsets)
{
    SingingBowl bowl = SingingBowl::reference();
    bowl.elementsAlong = 12;
    bowl.elementsAround = 32;
    auto dry = singingBowlModes(bowl, 16);
    ASSERT_TRUE(dry) << dry.message();
    BowlWaterSettings s;
    s.water = tbWater();
    s.rimAmplitude = 5e-6;
    double previousShift = 0.0;
    for (double fill : {0.02, 0.04, 0.06}) {
        s.fillDepth = fill;
        auto r = bowlWater(bowl, dry.value(), s);
        ASSERT_TRUE(r) << r.message();
        const auto& b = r.value();
        const double shift = std::pow(b.driven.dryFrequency / b.driven.wetFrequency, 2) - 1;
        std::printf("fill %.0f mm: %.3f kg of water, waterline r %.1f mm; (2, 0) %.1f -> %.1f Hz (mu %.4f, French %.4f);", fill * 1e3, b.mass,
                    b.waterlineRadius * 1e3, b.driven.dryFrequency, b.driven.wetFrequency, shift, b.driven.frenchRatio);
        for (const auto& m : b.modes)
            std::printf(" (%d,0) %.1f->%.1f", m.n, m.dryFrequency, m.wetFrequency);
        std::printf("\n");
        EXPECT_GT(shift, previousShift);  // more water, a lower note
        previousShift = shift;
        for (const auto& m : b.modes)
            EXPECT_LT(m.wetFrequency, m.dryFrequency);
    }
    // At 40 mm: the waves, the ledger and the onsets.
    s.fillDepth = 0.04;
    auto r = bowlWater(bowl, dry.value(), s);
    ASSERT_TRUE(r) << r.message();
    const auto& b = r.value();
    std::printf("direct waves %.1f Hz: lambda %.3f mm, damping %.2f /s, decay %.1f mm, k h %.0f; steepness %.4f at the drive\n", b.frequency,
                b.wavelength * 1e3, b.damping, b.decayLength * 1e3, b.depthNumber, b.steepness);
    std::printf("power: wall %.3e W, waves %.3e W, boundary layer %.3e W; loss factors wall %.5f, water %.5f\n", b.powerWall, b.powerWaves,
                b.powerBoundaryLayer, b.wallLossFactor, b.waterLossFactor);
    std::printf("Faraday %.1f Hz (lambda %.3f mm): Gamma_F %.3f (clean %.3f, inextensible %.3f, measured fit %.3f); onsets: Faraday at %.2f um, "
                "steepness at %.2f um of rim amplitude, first %s; Gamma at the drive %.3f: %s\n",
                b.faradayFrequency, b.faradayWavelength * 1e3, b.faradayThreshold, b.faradayThresholdClean, b.faradayThresholdInextensible,
                b.faradayMeasuredFit, b.faradayOnsetRim * 1e6, b.steepnessOnsetRim * 1e6, b.firstOnset.c_str(), b.gamma, b.regime.c_str());
    // The Faraday wavelength against Terwagne and Bush's capillary limit (their eq. 11),
    // lambda_F = (2 pi)^(1/3) (sigma / rho)^(1/3) (f / 2)^(-2/3), gravity adding under 2 %.
    const double lambdaTB = std::cbrt(2 * kPi) * std::cbrt(s.water.surfaceTension / s.water.density) * std::pow(b.faradayFrequency, -2.0 / 3.0);
    EXPECT_NEAR(b.faradayWavelength / lambdaTB, 1.0, 0.02);
    // Capillary waves at the singing frequency, in deep water.
    EXPECT_GT(b.depthNumber, 10.0);
    EXPECT_NEAR(b.pistonFactor, 2.0, 1e-9);
    EXPECT_NEAR(b.wavelength, 2 * kPi / surfaceWaveNumber(s.water, 2 * kPi * b.frequency), 1e-12);
    // The waves' dissipation equals the flux the wall sends into them, within the reflections.
    EXPECT_NEAR(b.wavePowerPerAmplitude2 / b.wallFluxPerAmplitude2, 1.0, 0.1);
    // The ledger closes: the input sustains the wall's, the waves' and the boundary layer's losses.
    EXPECT_NEAR(b.powerInput, b.powerWall + b.powerWaves + b.powerBoundaryLayer, 1e-15);
    EXPECT_GT(b.powerWaves, 0.0);
    EXPECT_GT(b.powerBoundaryLayer, 0.0);
    // The onsets scale with the drive: at the computed Faraday onset Gamma equals the threshold.
    BowlWaterSettings at = s;
    at.rimAmplitude = b.faradayOnsetRim * 1.001;
    auto above = bowlWater(bowl, dry.value(), at);
    ASSERT_TRUE(above) << above.message();
    EXPECT_NEAR(above.value().gamma / b.faradayThreshold, 1.001, 1e-9);
    EXPECT_NE(above.value().regime.find("predicts nonlinear behaviour"), std::string::npos);
    at.rimAmplitude = std::min(b.faradayOnsetRim, b.steepnessOnsetRim) * 0.5;
    auto below = bowlWater(bowl, dry.value(), at);
    ASSERT_TRUE(below) << below.message();
    EXPECT_EQ(below.value().regime.rfind("linear", 0), 0u);
    // A clean surface's onset is lower than an inextensible one's.
    EXPECT_LT(b.faradayThresholdClean, b.faradayThresholdInextensible);
    // It says what it is.
    const auto j = b.toJson();
    EXPECT_EQ(j["label"], "simulated");
    EXPECT_NE(j["fidelity"].get<std::string>().find("Level 2"), std::string::npos);
    EXPECT_NE(j["droplets"].get<std::string>().find("not calculated"), std::string::npos);
}

TEST(BowlWater, WhatCannotBeComputedIsRefused)
{
    WaterProperties w;
    EXPECT_TRUE(w.validate());
    w.surface = "oily";
    EXPECT_FALSE(w.validate());
    EXPECT_FALSE(viscousSurfaceWave(WaterProperties{}, -1.0, "clean"));
    // A wave so short and viscous it cannot oscillate.
    WaterProperties syrup;
    syrup.kinematicViscosity = 1.0;
    EXPECT_FALSE(viscousSurfaceWave(syrup, 5000.0, "clean"));
    BowlWaterSettings s;
    EXPECT_FALSE(s.validate());  // no water
    s.fillDepth = 0.03;
    EXPECT_TRUE(s.validate());
    s.harmonic = 1;
    EXPECT_FALSE(s.validate());
    // A section that overhangs, or does not start on the axis.
    WaterSection bad;
    bad.harmonic = 2;
    bad.wall = {{0.01, 0.0}, {0.05, 0.02}};
    bad.normal = {0.0, 1.0};
    EXPECT_FALSE(solveWaterPotential(bad, 1000.0));
    bad.wall = {{0.0, 0.0}, {0.05, 0.0}, {0.02, 0.015}, {0.06, 0.03}};
    bad.normal = {0.0, 0.0, 1.0, 1.0};
    EXPECT_FALSE(solveWaterPotential(bad, 1000.0));
}
