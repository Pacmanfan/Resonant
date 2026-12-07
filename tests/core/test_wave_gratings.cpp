// Gratings (REQ-CHAT-20261206-022, RES-WOPT-007, -014; prompt section 29.1): the order directions
// against the grating equation for several wavelengths, periods, incidence angles and orders,
// in transmission and reflection; the closed-form scalar efficiencies against the numerical
// Fourier coefficients of the same profiles; and a finite grating lit by a Gaussian beam,
// propagated by the wave engine, putting its orders where the equation says with the power the
// efficiencies say.
#include "optics/GratingOptics.h"
#include "optics/WavePropagation.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {
constexpr double kPi = 3.141592653589793238462643383280;
}

// d (n_out sin θ_m − n_in sin θ_i) = m λ, for 3 wavelengths × 3 periods × 4 incidence angles ×
// orders −3..3, transmission into glass and reflection: the computed sines satisfy the equation
// to 1e-12, and exactly the orders with |sin θ_m| ≥ 1 are evanescent.
TEST(WaveGratings, OrderDirectionsFollowTheGratingEquation) {
    for (double lambda : {405e-9, 532e-9, 1064e-9})
        for (double d : {1.2e-6, 3.3e-6, 10e-6})
            for (double incidence : {0.0, 0.2, -0.35, 0.6})
                for (GratingMode mode : {GratingMode::Transmission, GratingMode::Reflection}) {
                    LinearGrating g;
                    g.period = d;
                    g.mode = mode;
                    GratingConditions c;
                    c.wavelength = lambda;
                    c.incidence = incidence;
                    c.nIncident = 1.0;
                    c.nExit = mode == GratingMode::Transmission ? 1.5 : 1.0;
                    for (const GratingOrder& o : gratingOrders(g, c, 3)) {
                        const double nOut = mode == GratingMode::Transmission ? 1.5 : 1.0;
                        EXPECT_NEAR(d * (nOut * o.sine - std::sin(incidence)), o.m * lambda, 1e-12 * d);
                        EXPECT_EQ(o.propagating, std::abs(o.sine) < 1.0);
                        if (o.propagating) {
                            EXPECT_NEAR(std::sin(o.angle), o.sine, 1e-12);
                        }
                    }
                }
    // The specular order of a reflection grating leaves at the angle it arrived.
    LinearGrating mirror;
    mirror.mode = GratingMode::Reflection;
    GratingConditions c;
    c.incidence = 0.3;
    EXPECT_NEAR(gratingOrders(mirror, c, 0).front().angle, 0.3, 1e-15);
}

// The closed forms agree with the Fourier coefficients of the profiles they describe, to 1e-5
// (the numerical transform's sampling): binary phase (40.5 % in each first order at duty 0.5 and
// depth π), binary amplitude, sinusoidal phase (J_m²), blazed (all power in order 1 at 2π) and
// multilevel staircases (81.1 % at four levels, 95.0 % at eight).
TEST(WaveGratings, ScalarEfficienciesMatchTheProfilesFourierCoefficients) {
    GratingConditions c;
    c.wavelength = 633e-9;
    c.nStructure = 1.5;
    c.nExit = 1.0;
    const auto check = [&](const LinearGrating& g, const std::function<std::complex<double>(double)>& t) {
        const auto orders = gratingOrders(g, c, 5);
        const auto numeric = orderEfficiencies(t, 5, 1 << 16);
        for (std::size_t k = 0; k < orders.size(); ++k)
            EXPECT_NEAR(orders[k].efficiency, numeric[k], 1e-5)
                << gratingProfileId(g.profile) << " order " << orders[k].m;
    };
    LinearGrating binary;
    binary.period = 20e-6;
    binary.profile = GratingProfile::BinaryPhase;
    binary.dutyCycle = 0.5;
    binary.depth = depthForPhase(kPi, c.wavelength, GratingMode::Transmission, 1.5, 1.0);
    check(binary, [](double x) { return x < 0.5 ? std::polar(1.0, kPi) : std::complex<double>(1.0); });
    const auto binaryOrders = gratingOrders(binary, c, 1);
    EXPECT_NEAR(binaryOrders[0].efficiency, 4.0 / (kPi * kPi), 1e-12);
    EXPECT_NEAR(binaryOrders[1].efficiency, 0.0, 1e-12);

    binary.dutyCycle = 0.3;
    binary.depth = depthForPhase(2.0, c.wavelength, GratingMode::Transmission, 1.5, 1.0);
    check(binary, [](double x) { return x < 0.3 ? std::polar(1.0, 2.0) : std::complex<double>(1.0); });

    LinearGrating amplitude;
    amplitude.profile = GratingProfile::BinaryAmplitude;
    amplitude.dutyCycle = 0.4;
    check(amplitude, [](double x) { return std::complex<double>(x < 0.4 ? 1.0 : 0.0); });

    LinearGrating sinusoid;
    sinusoid.profile = GratingProfile::SinusoidalPhase;
    sinusoid.depth = depthForPhase(3.0, c.wavelength, GratingMode::Transmission, 1.5, 1.0);
    check(sinusoid, [](double x) { return std::polar(1.0, 1.5 * std::sin(2.0 * kPi * x)); });

    LinearGrating blazed;
    blazed.profile = GratingProfile::Blazed;
    blazed.depth = depthForPhase(2.0 * kPi, c.wavelength, GratingMode::Transmission, 1.5, 1.0);
    check(blazed, [](double x) { return std::polar(1.0, 2.0 * kPi * x); });
    EXPECT_NEAR(gratingOrders(blazed, c, 1)[2].efficiency, 1.0, 1e-12);

    for (int levels : {2, 4, 8}) {
        LinearGrating staircase;
        staircase.profile = GratingProfile::Multilevel;
        staircase.levels = levels;
        staircase.depth = blazed.depth;
        check(staircase, [levels](double x) {
            return std::polar(1.0, 2.0 * kPi * std::floor(x * levels) / levels);
        });
        const double sincValue = std::sin(kPi / levels) / (kPi / levels);
        EXPECT_NEAR(gratingOrders(staircase, c, 1)[2].efficiency, sincValue * sincValue, 1e-12) << levels << " levels";
    }
}

// The phase of a relief: 2π(n − 1)h/λ in transmission, 4πh cos θ/λ in reflection, and back.
TEST(WaveGratings, ReliefDepthAndPhaseConvertBothWays) {
    EXPECT_NEAR(reliefPhase(633e-9, 633e-9, GratingMode::Transmission, 1.5, 1.0), kPi, 1e-12);
    EXPECT_NEAR(reliefPhase(633e-9 / 4.0, 633e-9, GratingMode::Reflection, 1.5, 1.0), kPi, 1e-12);
    EXPECT_NEAR(reliefPhase(1e-6, 1064e-9, GratingMode::Reflection, 1.5, 1.0, 0.5),
                4.0 * kPi * 1e-6 * std::cos(0.5) / 1064e-9, 1e-12);
    for (GratingMode mode : {GratingMode::Transmission, GratingMode::Reflection}) {
        const double h = depthForPhase(1.234, 550e-9, mode, 1.49, 1.0, 0.2);
        EXPECT_NEAR(reliefPhase(h, 550e-9, mode, 1.49, 1.0, 0.2), 1.234, 1e-12);
    }
    EXPECT_TRUE(scalarValidity(10e-6, 633e-9).comfortable);
    EXPECT_TRUE(scalarValidity(1.0e-6, 633e-9).unreliable);
    EXPECT_FALSE(scalarValidity(2.5e-6, 633e-9).comfortable);
}

// A crossed grating's orders: the tangential wave vector adds m₁K₁ + m₂K₂; at normal incidence
// on two equal perpendicular gratings the (1, 1) order leaves with α = β = λ/d.
TEST(WaveGratings, CrossedGratingOrdersAddTheirGratingVectors) {
    const double lambda = 600e-9, d = 4e-6;
    const auto orders = crossedGratingOrders({d, 0.0}, {d, kPi / 2.0}, lambda, 0.0, 0.0, 1.0, 1.0, 2);
    bool found = false;
    for (const CrossedOrder& o : orders) {
        if (o.m1 == 1 && o.m2 == 1) {
            found = true;
            EXPECT_NEAR(o.alpha, lambda / d, 1e-12);
            EXPECT_NEAR(o.beta, lambda / d, 1e-12);
            EXPECT_NEAR(o.gamma, std::sqrt(1.0 - 2.0 * std::pow(lambda / d, 2.0)), 1e-12);
            EXPECT_TRUE(o.propagating);
        }
    }
    EXPECT_TRUE(found);
}

// A binary π-phase grating (period 20 µm, 40 samples a period) lit by a Gaussian beam of 633 nm
// (w = 0.4 mm), in the focal plane of a 100 mm lens: the computed field has its ±1st orders at
// x = λf/d (the lens maps the direction sin θ = λ/d to f sin θ) within one sample, each carrying 40.5 % of the power within 1 % (absolute), and
// no zeroth order (below 0.5 %). The spots come from propagating the grating's field, not from
// the equation.
TEST(WaveGratings, ALitGratingPutsItsOrdersWhereTheEquationSaysWithTheirEfficiencies) {
    const double lambda = 633e-9, d = 20e-6, f = 0.1, dx = 0.5e-6;
    const std::size_t n = 4096;
    WaveField field = WaveField::zeros(n, 64, dx, dx, lambda).take();
    const double w = 0.4e-3;
    for (std::size_t j = 0; j < field.ny; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double x = field.x(i);
            const double frac = x / d - std::floor(x / d);
            const double phase = frac < 0.5 ? kPi : 0.0;
            field.at(i, j) = std::polar(std::exp(-x * x / (w * w)), phase);
        }
    const auto focal = lensFourierTransform(field, f);
    ASSERT_TRUE(focal.ok()) << focal.message();
    const WaveField& out = focal.value().field;
    // Power in a window of ±6 samples around each expected order position (row 0: uniform in y).
    const auto powerNear = [&](double x0, std::size_t& peak) {
        double p = 0.0, best = -1.0;
        for (std::size_t i = 0; i < out.nx; ++i)
            if (std::abs(out.x(i) - x0) <= 6.0 * out.dx) {
                const double v = std::norm(out.at(i, 32));
                p += v;
                if (v > best) {
                    best = v;
                    peak = i;
                }
            }
        return p;
    };
    double total = 0.0;
    for (std::size_t i = 0; i < out.nx; ++i) total += std::norm(out.at(i, 32));
    const double theta = std::asin(lambda / d);
    for (int m : {-1, 1}) {
        // Paraxial lens: the order lands at x = f·sin θ in the scalar Fourier-optics model.
        const double x = m * f * std::sin(theta);
        std::size_t peak = 0;
        const double fraction = powerNear(x, peak) / total;
        EXPECT_NEAR(fraction, 4.0 / (kPi * kPi), 0.01) << "order " << m;
        EXPECT_NEAR(out.x(peak), x, out.dx) << "order " << m;
    }
    std::size_t centre = 0;
    EXPECT_LT(powerNear(0.0, centre) / total, 0.005);
}
