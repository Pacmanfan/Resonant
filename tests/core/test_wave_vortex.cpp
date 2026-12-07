// Vortices (REQ-CHAT-20261206-024, RES-WOPT-009, prompt §29.5): Laguerre-Gaussian beams against
// their closed form as they propagate (radius, ring, Gouy phase), the phase winding and the
// azimuthal spectrum read off the computed field, and a Gaussian beam through a spiral phase plate (the engine's radial grating
// with a blazed 2π profile) in a lens's focal plane against an independent Hankel-transform
// quadrature.
#include "compute/ThreadPool.h"
#include "optics/DiffractiveStructure.h"
#include "optics/WaveFieldAnalysis.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

WaveGrid grid(std::size_t n, double dx, double lambda) {
    WaveGrid g;
    g.nx = g.ny = n;
    g.dx = g.dy = dx;
    g.wavelength = lambda;
    return g;
}

}  // namespace

TEST(WaveVortices, TheLaguerrePolynomialsFollowTheirRecurrence) {
    // L_0^a = 1, L_1^a = 1 + a − x, L_2^a = ((a+1)(a+2) − 2(a+2)x + x²)/2.
    for (double a : {0.0, 1.0, 3.0})
        for (double x : {0.0, 0.7, 2.5}) {
            EXPECT_DOUBLE_EQ(laguerrePolynomial(0, a, x), 1.0);
            EXPECT_NEAR(laguerrePolynomial(1, a, x), 1.0 + a - x, 1e-14);
            EXPECT_NEAR(laguerrePolynomial(2, a, x), ((a + 1) * (a + 2) - 2 * (a + 2) * x + x * x) / 2.0, 1e-13);
        }
}

TEST(WaveVortices, ALaguerreGaussBeamCarriesItsPowerChargeAndRing) {
    const double w = 0.2e-3;
    for (int l : {1, 2, -3})
        for (int p : {0, 1}) {
            LaguerreGaussBeam b;
            b.power = 2e-3;
            b.waist = w;
            b.azimuthalIndex = l;
            b.radialIndex = p;
            // The window spans ±6.4 w: it holds every mode here to better than 10⁻⁹ of its power.
            const WaveField f = laguerreGaussBeam(grid(256, 10e-6, 633e-9), b).take();
            EXPECT_NEAR(f.power(), b.power, 1e-6 * b.power) << l << " " << p;
            // The phase winds l times around the axis, at any radius inside the light.
            const auto wind = phaseWinding(f, 0.0, 0.0, 0.6 * w);
            ASSERT_TRUE(wind.ok()) << wind.message();
            EXPECT_EQ(wind.value().charge, l);
            EXPECT_NEAR(wind.value().winding, l, 1e-9);
            // The axis is dark.
            const auto profile = radialProfile(f, 0.0, 0.0, 2.5 * w, 100);
            ASSERT_TRUE(profile.ok());
            EXPECT_LT(profile.value().centreIrradiance, 1e-6 * profile.value().peakIrradiance);
            // All of its power in the harmonic m = l.
            const auto spectrum = azimuthalSpectrum(f, 0.0, 0.0, 4.0 * w, 80, 128);
            ASSERT_TRUE(spectrum.ok());
            EXPECT_GT(spectrum.value().share(l), 0.999) << l << " " << p;
            EXPECT_NEAR(spectrum.value().total, b.power, 1e-2 * b.power);  // the rings' quadrature of the power
            if (p == 0) {  // the brightest ring at w √(|l|/2)
                const double ring = w * std::sqrt(std::abs(l) / 2.0);
                EXPECT_NEAR(profile.value().peakRadius, ring, 0.02 * ring) << l;
            }
        }
    LaguerreGaussBeam bad;
    bad.radialIndex = -1;
    EXPECT_FALSE(laguerreGaussBeam(grid(64, 5e-6, 633e-9), bad).ok());
}

// LG_0^2 propagated by the angular spectrum over one Rayleigh range matches the closed form at
// that plane, including the Gouy phase (|l| + 1) atan(z/z_R) and the curvature: the field
// differs from the formula (times the carrier e^{ikz}) by less than 10⁻³ of its peak.
TEST(WaveVortices, ALaguerreGaussBeamPropagatesAsTheClosedFormSays) {
    const double lambda = 633e-9, w0 = 100e-6;
    const double zR = kPi * w0 * w0 / lambda, z = zR;
    LaguerreGaussBeam b;
    b.waist = w0;
    b.azimuthalIndex = 2;
    const WaveGrid g = grid(512, 4e-6, lambda);
    const WaveField start = laguerreGaussBeam(g, b).take();
    resonant::compute::ThreadPool pool(4);
    PropagationRequest request;
    request.distance = z;
    request.method = PropagationMethod::AngularSpectrum;
    request.pool = &pool;
    const auto moved = propagate(start, request);
    ASSERT_TRUE(moved.ok()) << moved.message();
    const WaveField& f = moved.value().field;
    LaguerreGaussBeam there = b;
    there.waistDistance = -z;  // the waist lies behind the plane
    const WaveField expected = laguerreGaussBeam(g, there).take();
    const Amplitude carrier = std::polar(1.0, 2.0 * kPi / lambda * z);
    double peak = 0.0, worst = 0.0;
    for (std::size_t q = 0; q < f.u.size(); ++q) {
        peak = std::max(peak, std::abs(expected.u[q]));
        worst = std::max(worst, std::abs(f.u[q] - carrier * expected.u[q]));
    }
    EXPECT_LT(worst, 1e-3 * peak);
    // The ring has grown with the beam: w(z) √(|l|/2), w(z) = w₀ √2.
    const auto profile = radialProfile(f, 0.0, 0.0, 4.0 * w0, 160);
    const double ring = w0 * std::sqrt(2.0) * std::sqrt(2.0 / 2.0);
    EXPECT_NEAR(profile.value().peakRadius, ring, 0.02 * ring);
    EXPECT_EQ(phaseWinding(f, 0.0, 0.0, ring).value().charge, 2);
}

// A spiral phase plate of charge l is the engine's radial grating of l spokes with a blazed
// profile of depth 2π (φ = l θ mod 2π); a negative count turns the other way. A Gaussian beam
// through it, in the back focal plane of a lens: the light's phase winds l times, the axis is
// dark, and the radial profile is the Hankel transform of the Gaussian of order |l|,
// ∫ exp(−r²/w²) J_|l|(k ρ r/f) r dr, computed here by quadrature, independently of the FFT.
TEST(WaveVortices, AGaussianBeamThroughASpiralPlateMakesTheVortexTheHankelTransformPredicts) {
    const double lambda = 633e-9, w = 0.5e-3, f = 0.2;
    const std::size_t n = 256;
    const double dx = 4.0 * 2.0 * w / static_cast<double>(n);  // the window holds ±4 w
    resonant::compute::ThreadPool pool(4);
    for (int l : {1, 3, -2}) {
        GaussianBeam beam;
        beam.waist = w;
        WaveField field = gaussianBeam(grid(n, dx, lambda), beam).take();
        DiffractiveStructure plate;
        plate.primitive = "radial-grating";
        plate.spokes = l;
        plate.profile = "blazed";
        plate.phaseDepth = 2.0 * kPi;
        plate.designWavelength = lambda;
        auto sampled = applyStructure(field, plate);
        ASSERT_TRUE(sampled.ok()) << sampled.message();
        const WaveField through = sampled.take();
        auto padded = through.padded(2 * n, 2 * n);
        const auto focal = lensFourierTransform(padded.value(), f, &pool);
        ASSERT_TRUE(focal.ok()) << focal.message();
        const WaveField& out = focal.value().field;
        const double scale = lambda * f / (kPi * w);  // the focused Gaussian's radius
        const auto wind = phaseWinding(out, 0.0, 0.0, 1.5 * scale);
        ASSERT_TRUE(wind.ok());
        EXPECT_EQ(wind.value().charge, l);
        const auto profile = radialProfile(out, 0.0, 0.0, 5.0 * scale, 60);
        ASSERT_TRUE(profile.ok());
        EXPECT_LT(profile.value().centreIrradiance, 1e-3 * profile.value().peakIrradiance) << l;
        // The quadrature: Simpson over 0..6 w, 3000 intervals.
        const double k = 2.0 * kPi / lambda;
        auto hankel = [&](double rho) {
            const int m = 3000;
            const double h = 6.0 * w / m;
            double s = 0.0;
            for (int i = 0; i <= m; ++i) {
                const double r = i * h;
                const double v = std::exp(-r * r / (w * w)) * std::cyl_bessel_j(std::abs(l), k * rho * r / f) * r;
                s += (i == 0 || i == m ? 1.0 : (i % 2 ? 4.0 : 2.0)) * v;
            }
            return s * h / 3.0;
        };
        // The theory's ring and the computed one; and the profile's shape where it is bright.
        double best = 0.0, bestRho = 0.0;
        for (int i = 1; i < 400; ++i) {
            const double rho = 5.0 * scale * i / 400.0;
            const double v = std::pow(hankel(rho), 2);
            if (v > best) {
                best = v;
                bestRho = rho;
            }
        }
        EXPECT_NEAR(profile.value().peakRadius, bestRho, 0.03 * bestRho) << l;
        for (std::size_t b = 0; b < profile.value().radius.size(); ++b) {
            const double rho = profile.value().radius[b];
            const double theory = std::pow(hankel(rho), 2) / best;
            const double computed = profile.value().irradiance[b] / profile.value().peakIrradiance;
            if (theory > 0.2) EXPECT_NEAR(computed, theory, 0.05) << l << " at " << rho;
        }
    }
}

// Quantized to L levels the plate keeps its charge (the staircase is l θ to within 2π/L); the
// axis stays dark (each level fills an equal sector, and the sectors' phasors cancel).
TEST(WaveVortices, AQuantizedSpiralPlateKeepsItsCharge) {
    const double lambda = 633e-9, w = 0.5e-3, f = 0.2;
    const std::size_t n = 256;
    const double dx = 8.0 * w / static_cast<double>(n);
    resonant::compute::ThreadPool pool(4);
    GaussianBeam beam;
    beam.waist = w;
    WaveField field = gaussianBeam(grid(n, dx, lambda), beam).take();
    DiffractiveStructure plate;
    plate.primitive = "radial-grating";
    plate.spokes = 2;
    plate.profile = "multilevel";
    plate.levels = 8;
    plate.phaseDepth = 2.0 * kPi;
    plate.designWavelength = lambda;
    const WaveField through = applyStructure(field, plate).take();
    const auto focal = lensFourierTransform(through.padded(2 * n, 2 * n).value(), f, &pool);
    ASSERT_TRUE(focal.ok()) << focal.message();
    const double scale = lambda * f / (kPi * w);
    EXPECT_EQ(phaseWinding(focal.value().field, 0.0, 0.0, 1.5 * scale).value().charge, 2);
    const auto profile = radialProfile(focal.value().field, 0.0, 0.0, 5.0 * scale, 60).value();
    EXPECT_LT(profile.centreIrradiance, 1e-3 * profile.peakIrradiance);
    // The lens does not change the azimuthal spectrum: over discs holding nearly all the light,
    // the share of charge 2 is the same in the focal plane as behind the plate.
    const auto before = azimuthalSpectrum(through, 0.0, 0.0, 3.0 * w, 96, 256);
    ASSERT_TRUE(before.ok()) << before.message();
    const auto after = azimuthalSpectrum(focal.value().field, 0.0, 0.0, 30.0 * scale, 240, 512);
    ASSERT_TRUE(after.ok());
    EXPECT_GT(after.value().total, 0.97 * focal.value().field.power());  // the far harmonics spread widest
    EXPECT_NEAR(after.value().share(2), before.value().share(2), 0.01);
    // The staircase's own spectrum, read off a finely point-sampled plate (sharp steps): sinc²(1/8)
    // of the power in m = 2, and the staircase's harmonics m = 2 (1 + 8 k) with sinc²(k + 1/8).
    WaveField fine = gaussianBeam(grid(1024, 8.0 * w / 1024.0, lambda), beam).take();
    const WaveField sharp = applyStructure(fine, plate, 1.0, 1).take();
    const auto spectrum = azimuthalSpectrum(sharp, 0.0, 0.0, 3.0 * w, 96, 256);
    ASSERT_TRUE(spectrum.ok());
    auto sinc2 = [](double x) { return std::pow(std::sin(kPi * x) / (kPi * x), 2); };
    EXPECT_NEAR(spectrum.value().share(2), quantizationEfficiency(8), 0.01);
    EXPECT_NEAR(spectrum.value().share(-14), sinc2(-1.0 + 1.0 / 8.0), 0.005);
    EXPECT_NEAR(spectrum.value().share(18), sinc2(1.0 + 1.0 / 8.0), 0.005);
    // The structure reports the local period 2π r/|l| of its sectors.
    const StructurePoint at = evaluateStructure(plate, 1e-3, 0.0);
    EXPECT_NEAR(at.localPeriod, 2.0 * kPi * 1e-3 / 2.0, 1e-12);
}
