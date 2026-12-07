// Broadband and partially coherent light in the wave engine (REQ-CHAT-20261206-026, RES-WOPT-009,
// prompt §10): the source's samples carry its power and cover its disc; its coherence length and
// width follow from its spectrum and size; an extended source blurs a grating's order by its own
// angular size; two wavelengths put a grating's first order in two places; the sum carries no phase.
#include "optics/BroadbandWave.h"
#include "optics/DiffractiveStructure.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;
using resonant::Result;
using resonant::Status;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

// A binary phase grating of period Λ (π deep) on N × N samples of dx, lit by a tilted plane wave.
Result<WaveField> litGrating(const IncoherentSample& s, std::size_t n, double dx, double period) {
    WaveGrid g;
    g.nx = g.ny = n;
    g.dx = g.dy = dx;
    g.wavelength = s.wavelength;
    auto f = planeWave(g, 1.0, s.alpha, s.beta);
    if (!f) return f;
    WaveField field = f.take();
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double xi = std::fmod(field.x(i) / period + 1000.0, 1.0);
            if (xi >= 0.5) field.at(i, j) *= -1.0;
        }
    return field;
}

}  // namespace

TEST(BroadbandWave, SamplesCarryThePowerAndCoverTheDisc) {
    auto s = partiallyCoherentSamples(Spectrum::blackbody(5778.0, 400e-9, 700e-9), 8, 4.65e-3, 3);
    ASSERT_TRUE(s) << s.message();
    EXPECT_EQ(s.value().size(), 8u * (1u + 6u + 12u + 18u));
    double sum = 0.0, meanA = 0.0, maxR = 0.0, second = 0.0;
    for (const IncoherentSample& q : s.value()) {
        sum += q.weight;
        meanA += q.weight * q.alpha;
        maxR = std::max(maxR, std::hypot(q.alpha, q.beta));
        second += q.weight * (q.alpha * q.alpha + q.beta * q.beta);
    }
    EXPECT_NEAR(sum, 1.0, 1e-12);
    EXPECT_NEAR(meanA, 0.0, 1e-12);
    EXPECT_NEAR(maxR, std::sin(4.65e-3), 1e-12);
    // A uniform disc's mean square radius is ρ²/2 (the rings' weights follow their areas).
    EXPECT_NEAR(second, 0.5 * 4.65e-3 * 4.65e-3, 0.08 * 0.5 * 4.65e-3 * 4.65e-3);
    // A laser, collimated: one sample.
    auto laser = partiallyCoherentSamples(Spectrum::monochromatic(633e-9), 8, 0.0, 3);
    ASSERT_TRUE(laser);
    ASSERT_EQ(laser.value().size(), 1u);
    EXPECT_DOUBLE_EQ(laser.value()[0].weight, 1.0);
    EXPECT_FALSE(partiallyCoherentSamples(Spectrum::monochromatic(633e-9), 8, 0.6, 3));
    EXPECT_FALSE(partiallyCoherentSamples(Spectrum::blackbody(5778.0), 256, 0.01, 16));
}

TEST(BroadbandWave, CoherenceFollowsTheSpectrumAndTheSourcesSize) {
    const CoherenceEstimate sun = coherenceOf(Spectrum::blackbody(5778.0, 400e-9, 700e-9), 4.65e-3);
    // 0.16 λ̄/ρ: about 19 µm for the sun; a coherence length of about a micrometre.
    EXPECT_NEAR(sun.coherenceWidth, 0.16 * sun.meanWavelength / 4.65e-3, 1e-12);
    EXPECT_GT(sun.coherenceWidth, 15e-6);
    EXPECT_LT(sun.coherenceWidth, 23e-6);
    EXPECT_GT(sun.coherenceLength, 0.5e-6);
    EXPECT_LT(sun.coherenceLength, 3e-6);
    const CoherenceEstimate laser = coherenceOf(Spectrum::monochromatic(633e-9), 0.0);
    EXPECT_EQ(laser.coherenceLength, 0.0);
    EXPECT_EQ(laser.coherenceWidth, 0.0);
    EXPECT_NE(laser.statement.find("temporally coherent"), std::string::npos);
    EXPECT_NE(laser.statement.find("spatially coherent"), std::string::npos);
}

TEST(BroadbandWave, AnExtendedSourceBlursAnOrderByItsOwnSize) {
    // The far field of a 40 µm grating: the first order at α = λ/Λ, as wide as the source.
    const std::size_t n = 256;
    const double dx = 2e-6, period = 40e-6, rho = 5e-3;
    auto profile = [&](double radius) -> std::vector<double> {
        auto samples = partiallyCoherentSamples(Spectrum::monochromatic(633e-9), 1, radius, 4).take();
        auto sum = incoherentSum(samples, [&](const IncoherentSample& s) -> Result<std::vector<double>> {
            auto f = litGrating(s, n, dx, period);
            if (!f) return Result<std::vector<double>>::failure(f.message());
            auto d = directionSpectrum(f.value(), 4);
            if (!d) return Result<std::vector<double>>::failure(d.message());
            return d.value().power;
        });
        return sum.take();
    };
    auto rms = [&](const std::vector<double>& p) {
        // The +1 order: α within ±3ρ of λ/Λ, summed over β; its RMS width in α.
        WaveGrid g;
        g.nx = g.ny = n;
        g.dx = g.dy = dx;
        g.wavelength = 633e-9;
        const DirectionSpectrum d = directionSpectrum(planeWave(g, 1.0).take(), 4).take();
        const double centre = 633e-9 / period;
        double w = 0.0, m = 0.0, s2 = 0.0;
        for (std::size_t j = 0; j < d.ny; ++j)
            for (std::size_t i = 0; i < d.nx; ++i) {
                const double a = d.alpha(i);
                if (std::abs(a - centre) > 3.0 * rho || std::abs(d.beta(j)) > 3.0 * rho) continue;
                const double v = p[i + d.nx * j];
                w += v;
                m += v * a;
                s2 += v * a * a;
            }
        m /= w;
        return std::pair<double, double>{m, std::sqrt(std::max(0.0, s2 / w - m * m))};
    };
    const auto [coherentCentre, coherentWidth] = rms(profile(0.0));
    const auto [extendedCentre, extendedWidth] = rms(profile(rho));
    EXPECT_NEAR(coherentCentre, 633e-9 / period, 2e-4);
    EXPECT_NEAR(extendedCentre, 633e-9 / period, 2e-4);
    // A uniform disc of radius ρ projects onto α with an RMS of ρ/2, added in quadrature.
    const double expected = std::sqrt(coherentWidth * coherentWidth + 0.25 * rho * rho);
    EXPECT_NEAR(extendedWidth, expected, 0.15 * expected);
    EXPECT_GT(extendedWidth, 2.0 * coherentWidth);
}

TEST(BroadbandWave, TwoWavelengthsPutTheFirstOrderInTwoPlaces) {
    const std::size_t n = 256;
    const double dx = 2e-6, period = 40e-6;
    const Spectrum two = Spectrum::lines({{500e-9, 1.0}, {650e-9, 1.0}});
    auto samples = partiallyCoherentSamples(two, 8, 0.0, 0).take();
    ASSERT_EQ(samples.size(), 2u);
    std::vector<double> alphas;
    auto sum = incoherentSum(samples, [&](const IncoherentSample& s) -> Result<std::vector<double>> {
        auto f = litGrating(s, n, dx, period);
        if (!f) return Result<std::vector<double>>::failure(f.message());
        // The far field on a common grid of direction cosines: the cells of the shorter wavelength.
        auto d = directionSpectrum(f.value(), 4);
        if (!d) return Result<std::vector<double>>::failure(d.message());
        std::vector<double> profile(400, 0.0);  // α from 0 to 0.04 in 1e-4 steps
        for (std::size_t j = 0; j < d.value().ny; ++j)
            for (std::size_t i = 0; i < d.value().nx; ++i) {
                const long b = std::lround(d.value().alpha(i) / 1e-4);
                if (b >= 0 && b < 400) profile[static_cast<std::size_t>(b)] += d.value().power[i + d.value().nx * j];
            }
        return profile;
    });
    ASSERT_TRUE(sum) << sum.message();
    // Two first orders, at 500/40 000 and 650/40 000, each with the line's half of the power times 4/π².
    for (double lambda : {500e-9, 650e-9}) {
        const double a = lambda / period;
        double near = 0.0;
        for (std::size_t b = 0; b < 400; ++b)
            if (std::abs(b * 1e-4 - a) < 1.8e-3) near += sum.value()[b];
        const double power = 1.0 * n * dx * n * dx;  // a plane wave of unit irradiance over the window
        EXPECT_NEAR(near / power, 0.5 * 4.0 / (kPi * kPi), 0.03) << lambda;
    }
    EXPECT_FALSE(incoherentSum({}, [](const IncoherentSample&) { return Result<std::vector<double>>(std::vector<double>{}); }));
}
