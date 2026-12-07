// Light as fields (REQ-CHAT-20261206-022, RES-WOPT-009): the sources' fields against their
// closed forms, and the beam carried to its waist by the propagation.
#include "optics/OpticalSpectrum.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

// The 1/e² radius from the second moment along x: for a Gaussian, <x²> = w²/4.
double secondMomentRadius(const WaveField& f) {
    double sum = 0.0, moment = 0.0;
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double p = std::norm(f.at(i, j));
            sum += p;
            moment += p * f.x(i) * f.x(i);
        }
    return 2.0 * std::sqrt(moment / sum);
}

}  // namespace

TEST(WaveSources, AGaussianBeamReachesItsWaistWhereItWasPlaced) {
    WaveGrid grid;
    grid.nx = grid.ny = 256;
    grid.dx = grid.dy = 10e-6;
    grid.wavelength = 633e-9;
    GaussianBeam beam;
    beam.power = 2e-3;
    beam.waist = 0.2e-3;
    beam.waistDistance = 0.2;  // the waist lies 200 mm beyond the plane
    const WaveField start = gaussianBeam(grid, beam).take();
    EXPECT_NEAR(start.power(), beam.power, 1e-6 * beam.power);
    const double expectedStart = gaussianRadius(beam, grid.wavelength, -beam.waistDistance);
    EXPECT_GT(expectedStart, 1.4 * beam.waist);  // the plane is a Rayleigh range from the waist
    EXPECT_NEAR(secondMomentRadius(start), expectedStart, 0.005 * expectedStart);

    PropagationRequest request;
    request.distance = beam.waistDistance;
    request.method = PropagationMethod::AngularSpectrum;
    request.padding = 2;
    const auto carried = propagate(start, request);
    ASSERT_TRUE(carried) << carried.message();
    const WaveField& waist = carried.value().field;
    EXPECT_NEAR(secondMomentRadius(waist), beam.waist, 0.01 * beam.waist);
    EXPECT_NEAR(waist.power(), beam.power, 1e-3 * beam.power);
    // At the waist the wavefront is flat: the phase is the same across the beam's core.
    const std::size_t c = waist.nx / 2;
    const std::size_t off = static_cast<std::size_t>(std::lround(0.5 * beam.waist / waist.dx));
    const double centre = std::arg(waist.at(c, c));
    EXPECT_NEAR(std::remainder(std::arg(waist.at(c + off, c)) - centre, 2.0 * kPi), 0.0, 0.02);
    EXPECT_NEAR(std::remainder(std::arg(waist.at(c, c + off)) - centre, 2.0 * kPi), 0.0, 0.02);
}

TEST(WaveSources, APlaneWaveTravelsInItsDirectionWithItsIrradiance) {
    WaveGrid grid;
    grid.nx = grid.ny = 128;
    grid.dx = grid.dy = 2e-6;
    grid.wavelength = 500e-9;
    const double alpha = 0.1, irradiance = 50.0;
    const WaveField f = planeWave(grid, irradiance, alpha, 0.0).take();
    EXPECT_NEAR(f.peakIrradiance(), irradiance, 1e-9 * irradiance);
    EXPECT_NEAR(f.power(), irradiance * f.widthX() * f.widthY(), 1e-9 * f.power());
    const DirectionSpectrum d = directionSpectrum(f, 1).take();
    std::size_t best = 0;
    for (std::size_t k = 1; k < d.power.size(); ++k)
        if (d.power[k] > d.power[best]) best = k;
    EXPECT_NEAR(d.alpha(best % d.nx), alpha, d.dAlpha);
    EXPECT_NEAR(d.beta(best / d.nx), 0.0, d.dBeta);
    // All its power lies around its direction (the window's sinc² leaks a little beyond a cell).
    double total = 0.0;
    for (double p : d.power) total += p;
    EXPECT_NEAR(total, f.power(), 1e-9 * f.power());
    EXPECT_GT(d.powerNear(alpha, 0.0, 3.0 * d.dAlpha), 0.95 * total);
    EXPECT_LT(d.powerNear(-alpha, 0.0, 3.0 * d.dAlpha), 1e-3 * total);
    EXPECT_FALSE(planeWave(grid, 1.0, 0.8, 0.7));  // not a direction
}

TEST(WaveSources, AperturesPassTheLightOverTheirArea) {
    WaveGrid grid;
    grid.nx = grid.ny = 256;
    grid.dx = grid.dy = 5e-6;
    WaveField disc = planeWave(grid, 1.0).take();
    applyAperture(disc, {ApertureShape::Disc, 0.8e-3, 0.0});
    // A sample the edge crosses at a random place loses t(1 − t) of its power on average (t its
    // share inside), 1/6: the disc passes its area less a sixth of a sample along its rim.
    const double discArea = kPi * 0.4e-3 * 0.4e-3, rim = 2.0 * kPi * 0.4e-3;
    EXPECT_NEAR(disc.power(), discArea - rim * grid.dx / 6.0, 0.001 * discArea);
    // A sample the edge crosses carries the fraction of it inside the opening as its amplitude
    // (the field averaged over the sample), so it passes that fraction squared of its power: at
    // most a quarter of a sample's width along the edge is lost.
    const double dx = grid.dx;
    WaveField rectangle = planeWave(grid, 1.0).take();
    applyAperture(rectangle, {ApertureShape::Rectangle, 0.3e-3, 0.51e-3});
    const double area = 0.3e-3 * 0.51e-3, perimeter = 2.0 * (0.3e-3 + 0.51e-3);
    EXPECT_LE(rectangle.power(), area * (1.0 + 1e-12));
    EXPECT_GE(rectangle.power(), area - perimeter * dx / 4.0 * (1.0 + 1e-12));
    // Edges on the samples' borders pass exactly the area.
    WaveField aligned = planeWave(grid, 1.0).take();
    applyAperture(aligned, {ApertureShape::Rectangle, 0.305e-3, 0.505e-3});
    EXPECT_NEAR(aligned.power(), 0.305e-3 * 0.505e-3, 1e-9 * 0.305e-3 * 0.505e-3);
    WaveField slit = planeWave(grid, 1.0).take();
    applyAperture(slit, {ApertureShape::Slit, 0.1e-3, 0.0});
    EXPECT_LE(slit.power(), 0.1e-3 * slit.widthY() * (1.0 + 1e-12));
    EXPECT_GE(slit.power(), (0.1e-3 - 2.0 * dx / 4.0) * slit.widthY() * (1.0 - 1e-12));
}

TEST(WaveSources, SpectraBecomeWavelengthsWithTheirShares) {
    const auto mono = spectralSamples(Spectrum::monochromatic(532e-9), 8);
    ASSERT_EQ(mono.size(), 1u);
    EXPECT_DOUBLE_EQ(mono[0].wavelength, 532e-9);
    EXPECT_DOUBLE_EQ(mono[0].weight, 1.0);
    const auto lines = spectralSamples(Spectrum::lines({{450e-9, 1.0}, {650e-9, 3.0}}), 8);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_NEAR(lines[0].weight + lines[1].weight, 1.0, 1e-12);
    EXPECT_NEAR(lines[1].weight, 0.75, 1e-12);
    const auto white = spectralSamples(Spectrum::blackbody(5778.0), 12);
    ASSERT_EQ(white.size(), 12u);
    double total = 0.0;
    for (std::size_t k = 0; k < white.size(); ++k) {
        total += white[k].weight;
        EXPECT_GE(white[k].wavelength, 380e-9);
        EXPECT_LE(white[k].wavelength, 780e-9);
        if (k > 0) {
            EXPECT_GT(white[k].wavelength, white[k - 1].wavelength);
        }
    }
    EXPECT_NEAR(total, 1.0, 1e-12);
}
