// Optical measurement analysis (REQ-CHAT-20261206-028, RES-OFAB-010). Every "measurement" here is
// synthetic: computed by the wave engine (a Gaussian beam, a grating's far field, a focus through
// a z-stack) or written by the test, and labelled so; the analysis must recover what made it.
#include "optics/OpticalMeasurement.h"

#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <string>

using namespace resonant::optics;

namespace {

constexpr double kPi = 3.14159265358979323846;

Raster irradianceOf(const WaveField& f)
{
    Raster r(int(f.nx), int(f.ny));
    const std::vector<double> e = f.irradiance();
    for (std::size_t k = 0; k < e.size(); ++k)
        r.v[k] = e[k];
    return r;
}

Raster gaussianSpot(int n, double cx, double cy, double sigma, double amplitude = 1.0)
{
    Raster r(n, n);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i)
            r.at(i, j) = amplitude * std::exp(-(std::pow(i + 0.5 - cx, 2) + std::pow(j + 0.5 - cy, 2)) / (2.0 * sigma * sigma));
    return r;
}

// A 16-bit binary PGM (big-endian samples), first row the top.
std::string pgm16(const Raster& r, double scale)
{
    std::string s = "P5\n" + std::to_string(r.nx) + " " + std::to_string(r.ny) + "\n65535\n";
    for (int j = r.ny - 1; j >= 0; --j)
        for (int i = 0; i < r.nx; ++i) {
            const auto v = static_cast<unsigned>(std::lround(std::clamp(r.at(i, j) * scale, 0.0, 65535.0)));
            s.push_back(char(v >> 8));
            s.push_back(char(v & 0xff));
        }
    return s;
}

}  // namespace

TEST(OpticalMeasurement, ImportKeepsTheValuesTheirDepthAndTheirProvenance)
{
    // A 16-bit camera frame: the values are taken as stored, as a fraction of the full scale.
    Raster frame = gaussianSpot(40, 20.0, 15.0, 4.0);
    const std::string bytes = pgm16(frame, 60000.0);
    MeasurementImportOptions o;
    o.fileName = "spot.pgm";
    o.provenance = "synthetic";
    o.pixelPitch = 5.5e-6;
    auto m = importMeasurement(bytes, o);
    ASSERT_TRUE(m) << m.message();
    EXPECT_EQ(m.value().bitDepth, 16);
    EXPECT_EQ(m.value().values.nx, 40);
    EXPECT_EQ(m.value().values.ny, 40);
    // Row 0 is the bottom: the spot's centre (y = 15 from the bottom) is where it was.
    EXPECT_NEAR(m.value().values.at(19, 14), frame.at(19, 14) * 60000.0 / 65535.0, 2.0 / 65535.0);
    EXPECT_EQ(m.value().provenance, "synthetic");
    EXPECT_EQ(m.value().sha256.size(), 64u);
    EXPECT_EQ(m.value().saturated, 0u);
    EXPECT_DOUBLE_EQ(m.value().pixelPitch, 5.5e-6);

    // Saturated pixels are counted and said.
    auto hot = importMeasurement(pgm16(frame, 80000.0), o);
    ASSERT_TRUE(hot);
    EXPECT_GT(hot.value().saturated, 0u);
    bool said = false;
    for (const std::string& n : hot.value().notes)
        said = said || n.find("saturated") != std::string::npos;
    EXPECT_TRUE(said);

    // A CSV grid with its metadata; the first row is the top.
    const std::string csv = "# pitch: 2 um\n# provenance: measured\n# unit: W/m2\nx0,x1,x2\n1,2,3\n4,5,6\n";
    MeasurementImportOptions c;
    c.fileName = "grid.csv";
    auto g = importMeasurement(csv, c);
    ASSERT_TRUE(g) << g.message();
    EXPECT_EQ(g.value().values.nx, 3);
    EXPECT_EQ(g.value().values.ny, 2);
    EXPECT_DOUBLE_EQ(g.value().values.at(0, 1), 1.0);  // the top left
    EXPECT_DOUBLE_EQ(g.value().values.at(2, 0), 6.0);
    EXPECT_DOUBLE_EQ(g.value().pixelPitch, 2e-6);
    EXPECT_EQ(g.value().provenance, "measured");
    EXPECT_EQ(g.value().unit, "W/m2");
    // It reads back what it writes.
    auto back = importMeasurement(measurementGridCsv(g.value().values, {{"pitch", "2 um"}}), c);
    ASSERT_TRUE(back);
    EXPECT_EQ(back.value().values.v, g.value().values.v);

    // What cannot be read is refused with the reason.
    EXPECT_FALSE(importMeasurement("1,2\n3\n", c));
    EXPECT_FALSE(importMeasurement("1,2\n3,abc\n", c));
    MeasurementImportOptions bad = c;
    bad.provenance = "rumour";
    EXPECT_FALSE(importMeasurement(csv, bad));
    EXPECT_FALSE(importMeasurement("", c));
    EXPECT_FALSE(importMeasurement("not a picture", o));
}

TEST(OpticalMeasurement, BackgroundNormalizationAndContrast)
{
    // A spot on a tilted background.
    Raster r = gaussianSpot(64, 32.0, 32.0, 3.0, 10.0);
    for (int j = 0; j < 64; ++j)
        for (int i = 0; i < 64; ++i)
            r.at(i, j) += 2.0 + 0.01 * (i + 0.5 - 32.0) - 0.02 * (j + 0.5 - 32.0);
    BackgroundCorrection applied;
    BackgroundOptions plane;
    plane.method = "plane";
    auto flat = correctBackground(r, plane, &applied);
    ASSERT_TRUE(flat) << flat.message();
    EXPECT_NEAR(applied.level, 2.0, 1e-6);
    EXPECT_NEAR(applied.slopeX, 0.01, 1e-6);
    EXPECT_NEAR(applied.slopeY, -0.02, 1e-6);
    EXPECT_NEAR(flat.value().at(0, 0), 0.0, 1e-6);
    EXPECT_NEAR(flat.value().at(31, 31), 10.0 * std::exp(-0.25 / 9.0), 1e-3);

    BackgroundOptions border;
    auto b = correctBackground(r, border, &applied);
    ASSERT_TRUE(b);
    EXPECT_NEAR(applied.level, 2.0, 0.1);  // the median of a tilted border
    Raster dark(64, 64, 2.0);
    BackgroundOptions d;
    d.method = "dark";
    d.dark = &dark;
    ASSERT_TRUE(correctBackground(r, d));
    Raster other(8, 8);
    d.dark = &other;
    EXPECT_FALSE(correctBackground(r, d));
    BackgroundOptions unknown;
    unknown.method = "magic";
    EXPECT_FALSE(correctBackground(r, unknown));

    double factor = 0.0;
    auto peak = normalizedImage(flat.value(), "peak", &factor);
    ASSERT_TRUE(peak);
    EXPECT_NEAR(*std::max_element(peak.value().v.begin(), peak.value().v.end()), 1.0, 1e-12);
    auto total = normalizedImage(flat.value(), "total");
    ASSERT_TRUE(total);
    EXPECT_NEAR(std::accumulate(total.value().v.begin(), total.value().v.end(), 0.0), 1.0, 1e-9);
    EXPECT_FALSE(normalizedImage(Raster(4, 4, 0.0), "peak"));

    // Fringes 1 + 0.5 cos: Michelson contrast 0.5 (between the 1st and 99th percentiles).
    Raster fringes(128, 16);
    for (int j = 0; j < 16; ++j)
        for (int i = 0; i < 128; ++i)
            fringes.at(i, j) = 1.0 + 0.5 * std::cos(2.0 * kPi * i / 16.0);
    const ContrastStatistics c = contrastStatistics(fringes);
    EXPECT_NEAR(c.michelson, 0.5, 0.01);
    EXPECT_NEAR(c.mean, 1.0, 1e-9);
    EXPECT_NEAR(c.rms, 0.5 / std::sqrt(2.0), 0.01);
}

TEST(OpticalMeasurement, PhaseCorrelationRegistersAShiftedBeamToATenthOfAPixel)
{
    // A Gaussian beam from the wave engine, and the same beam displaced.
    WaveGrid grid;
    grid.nx = grid.ny = 128;
    grid.dx = grid.dy = 2e-6;
    grid.wavelength = 633e-9;
    GaussianBeam beam;
    beam.waist = 30e-6;
    auto a = gaussianBeam(grid, beam);
    beam.centreX = 3.4 * grid.dx;
    beam.centreY = -2.2 * grid.dy;
    auto b = gaussianBeam(grid, beam);
    ASSERT_TRUE(a && b);
    Raster ra = irradianceOf(a.value()), rb = irradianceOf(b.value());
    // Add a second feature, half as bright, so the pattern is not a single blob.
    const double top = *std::max_element(ra.v.begin(), ra.v.end());
    for (int j = 0; j < 128; ++j)
        for (int i = 0; i < 128; ++i) {
            ra.at(i, j) += 0.5 * top * std::exp(-(std::pow(i - 90.0, 2) + std::pow(j - 40.0, 2)) / 18.0);
            rb.at(i, j) += 0.5 * top * std::exp(-(std::pow(i - 93.4, 2) + std::pow(j - 37.8, 2)) / 18.0);
        }
    auto r = registerImages(ra, rb);
    ASSERT_TRUE(r) << r.message();
    EXPECT_NEAR(r.value().dx, 3.4, 0.1);
    EXPECT_NEAR(r.value().dy, -2.2, 0.1);
    EXPECT_GT(r.value().peak, 0.3);
    // Moved back, it lies on the reference.
    const Raster back = translated(rb, -r.value().dx, -r.value().dy);
    EXPECT_GT(compareImages(back, ra).ncc, 0.99);
    EXPECT_FALSE(registerImages(ra, Raster(64, 64, 1.0)));
}

TEST(OpticalMeasurement, TheDominantSpatialFrequencyGivesThePeriodAndOrientation)
{
    const double period = 8.5, angle = 30.0 * kPi / 180.0;
    Raster r(128, 128);
    for (int j = 0; j < 128; ++j)
        for (int i = 0; i < 128; ++i)
            r.at(i, j) = 1.0 + std::cos(2.0 * kPi * ((i + 0.5) * std::cos(angle) + (j + 0.5) * std::sin(angle)) / period);
    auto s = spatialFrequencies(r);
    ASSERT_TRUE(s) << s.message();
    EXPECT_NEAR(s.value().period, period, 0.02 * period);
    EXPECT_NEAR(s.value().orientation, angle, 1.0 * kPi / 180.0);
    EXPECT_GT(s.value().share, 0.5);
    EXPECT_EQ(s.value().power.nx, 128);
}

TEST(OpticalMeasurement, TheOrdersOfASimulatedGratingAreFoundAssignedAndGiveItsPeriod)
{
    // A binary phase grating (π/2, half duty, period 20 µm) under a Gaussian beam: the wave
    // engine's far field, drawn onto a camera 20 mm away with 5 µm pixels and blurred by a
    // two-pixel point spread (a synthetic frame).
    const double lambda = 633e-9, period = 20e-6, distance = 0.02, pixel = 5e-6;
    WaveGrid grid;
    grid.nx = grid.ny = 256;
    grid.dx = grid.dy = 2e-6;
    grid.wavelength = lambda;
    GaussianBeam beam;
    beam.waist = 150e-6;
    auto f = gaussianBeam(grid, beam);
    ASSERT_TRUE(f);
    WaveField field = f.value();
    for (std::size_t j = 0; j < field.ny; ++j)
        for (std::size_t i = 0; i < field.nx; ++i)
            if (i % 10 < 5)
                field.at(i, j) *= std::polar(1.0, 0.5 * kPi);
    auto spectrum = directionSpectrum(field, 2);
    ASSERT_TRUE(spectrum) << spectrum.message();
    const DirectionSpectrum& d = spectrum.value();
    Raster camera(400, 100, 0.0);
    const double cx = 200.0, cy = 50.0;  // where the axis meets the camera
    for (std::size_t j = 0; j < d.ny; ++j)
        for (std::size_t i = 0; i < d.nx; ++i) {
            const double a = d.alpha(i), b = d.beta(j), c2 = 1.0 - a * a - b * b;
            if (c2 <= 0.0)
                continue;
            const double X = distance * a / std::sqrt(c2) / pixel + cx, Y = distance * b / std::sqrt(c2) / pixel + cy;
            const int pi = int(std::floor(X)), pj = int(std::floor(Y));
            if (pi >= 0 && pj >= 0 && pi < camera.nx && pj < camera.ny)
                camera.at(pi, pj) += d.power[i + d.nx * j];
        }
    camera = blurred(camera, 2.0);
    ScreenGeometry g;
    g.distance = distance;
    g.pixelPitch = pixel;
    g.wavelength = lambda;
    g.periodX = period;
    // The scalar-theory efficiencies of this grating as the prediction.
    for (int m = -3; m <= 3; ++m) {
        PredictedOrder p;
        p.mx = m;
        p.sx = m * lambda / period;
        p.efficiency = m == 0 ? 0.5 : (m % 2 != 0 ? 4.0 / (kPi * kPi * m * m) * 0.5 : 0.0);
        g.predicted.push_back(p);
    }
    PeakOptions po;
    po.threshold = 0.01;
    po.separation = 8;
    po.radius = 4;
    auto a = analyzeOrders(camera, g, po);
    ASSERT_TRUE(a) << a.message();
    const OrderAnalysis& o = a.value();
    EXPECT_NEAR(o.axisX, cx + 0.5, 1.0);  // cell centres at i + 0.5
    EXPECT_NEAR(o.axisY, cy + 0.5, 1.0);
    // The zeroth and the ±1 and ±3 orders (the even ones vanish at half duty).
    auto order = [&](int m) -> const MeasuredOrder* {
        for (const MeasuredOrder& x : o.orders)
            if (x.mx == m && x.my == 0)
                return &x;
        return nullptr;
    };
    ASSERT_NE(order(0), nullptr);
    ASSERT_NE(order(1), nullptr);
    ASSERT_NE(order(-1), nullptr);
    EXPECT_NEAR(order(1)->sx, lambda / period, 0.002);
    EXPECT_LT(order(1)->positionError, 1.0);
    // The measured shares follow the predicted ones (about 0.5 : 0.2 : 0.2).
    EXPECT_NEAR(order(0)->share / order(1)->share, 0.5 / (2.0 / (kPi * kPi)), 0.2);
    EXPECT_NEAR(order(1)->share, order(1)->predictedShare, 0.05);
    // The period from the orders' directions.
    EXPECT_NEAR(o.periodX, period, 0.01 * period);
    EXPECT_EQ(o.periodY, 0.0);
    EXPECT_FALSE(o.statements.empty());

    // Without the geometry nothing is assigned.
    ScreenGeometry none;
    EXPECT_FALSE(analyzeOrders(camera, none));
}

TEST(OpticalMeasurement, ABlazedGratingsZerothOrderIsPlacedByThePredictedEfficiencies)
{
    // The first order carries most of the light: the strongest spot is not the zeroth order.
    const double lambda = 633e-9, period = 10e-6, distance = 0.005, pixel = 5e-6;
    const double efficiency[] = {0.05, 0.08, 0.80, 0.04};  // orders -1, 0, 1, 2
    Raster camera(300, 60, 0.0);
    std::vector<PredictedOrder> predicted;
    for (int m = -1; m <= 2; ++m) {
        const double sx = m * lambda / period;
        const double x = 100.0 + distance * sx / std::sqrt(1.0 - sx * sx) / pixel;
        const Raster spot = gaussianSpot(300, x, 30.0, 2.0, efficiency[m + 1]);
        for (int j = 0; j < 60; ++j)
            for (int i = 0; i < 300; ++i)
                camera.at(i, j) += spot.at(i, j);
        predicted.push_back({m, 0, sx, 0.0, efficiency[m + 1]});
    }
    ScreenGeometry g;
    g.distance = distance;
    g.pixelPitch = pixel;
    g.wavelength = lambda;
    g.predicted = predicted;
    PeakOptions po;
    po.threshold = 0.02;
    po.separation = 8;
    po.radius = 5;
    auto a = analyzeOrders(camera, g, po);
    ASSERT_TRUE(a) << a.message();
    EXPECT_NEAR(a.value().axisX, 100.0, 0.5);
    ASSERT_EQ(a.value().orders.size(), 4u);
    EXPECT_EQ(a.value().orders[2].mx, 1);
    EXPECT_NEAR(a.value().orders[2].share, 0.80 / 0.97, 0.02);
    EXPECT_NEAR(a.value().periodX, period, 0.01 * period);
    // Taking the strongest spot for the zeroth (no predicted efficiencies) misplaces the axis by one order.
    for (PredictedOrder& p : g.predicted)
        p.efficiency = -1.0;
    auto naive = analyzeOrders(camera, g, po);
    ASSERT_TRUE(naive);
    EXPECT_GT(std::abs(naive.value().axisX - 100.0), 50.0);
    // Given, it is where it is said to be.
    g.zeroX = 100.5;
    g.zeroY = 30.0;
    auto fixedZero = analyzeOrders(camera, g, po);
    ASSERT_TRUE(fixedZero);
    EXPECT_TRUE(fixedZero.value().zeroGiven);
    EXPECT_NEAR(fixedZero.value().axisX, 100.0, 0.5);
}

TEST(OpticalMeasurement, TheBeamProfileOfAGaussianBeamIsItsDiameter)
{
    WaveGrid grid;
    grid.nx = grid.ny = 256;
    grid.dx = grid.dy = 2e-6;
    grid.wavelength = 633e-9;
    GaussianBeam beam;
    beam.waist = 50e-6;
    beam.centreX = 20e-6;
    auto f = gaussianBeam(grid, beam);
    ASSERT_TRUE(f);
    auto b = beamProfile(irradianceOf(f.value()), grid.dx);
    ASSERT_TRUE(b) << b.message();
    // D4σ of a Gaussian beam is its 1/e² diameter.
    EXPECT_NEAR(b.value().d4SigmaX, 100e-6, 1e-6);
    EXPECT_NEAR(b.value().d4SigmaY, 100e-6, 1e-6);
    EXPECT_NEAR(b.value().ellipticity, 1.0, 0.01);
    EXPECT_NEAR(b.value().centroidX, 256e-6 + 20e-6, 2e-6);

    // An elliptical spot turned by 30°: the principal axes and the angle.
    Raster e(128, 128);
    const double t = 30.0 * kPi / 180.0;
    for (int j = 0; j < 128; ++j)
        for (int i = 0; i < 128; ++i) {
            const double x = i + 0.5 - 64.0, y = j + 0.5 - 64.0;
            const double u = x * std::cos(t) + y * std::sin(t), v = -x * std::sin(t) + y * std::cos(t);
            e.at(i, j) = std::exp(-2.0 * (u * u / 400.0 + v * v / 100.0));  // 1/e² radii 20 and 10 cells
        }
    auto be = beamProfile(e);
    ASSERT_TRUE(be);
    EXPECT_NEAR(be.value().d4SigmaMajor, 40.0, 0.5);
    EXPECT_NEAR(be.value().d4SigmaMinor, 20.0, 0.5);
    EXPECT_NEAR(be.value().angle, t, 0.01);
    EXPECT_FALSE(beamProfile(Raster(8, 8, 0.0)));
}

TEST(OpticalMeasurement, AZStackThroughAPropagatedBeamFindsItsFocus)
{
    // A Gaussian beam converging to a 25 µm waist 4 mm after the first plane, propagated by the
    // wave engine to nine planes from 0 to 8 mm.
    WaveGrid grid;
    grid.nx = grid.ny = 256;
    grid.dx = grid.dy = 2e-6;
    grid.wavelength = 633e-9;
    GaussianBeam beam;
    beam.waist = 25e-6;
    beam.waistDistance = 4e-3;
    auto f = gaussianBeam(grid, beam);
    ASSERT_TRUE(f);
    std::vector<Raster> frames;
    std::vector<double> z;
    for (int k = 0; k <= 8; ++k) {
        PropagationRequest q;
        q.distance = k * 1e-3;
        q.method = PropagationMethod::AngularSpectrum;
        Raster r;
        if (k == 0) {
            r = irradianceOf(f.value());
        } else {
            auto p = propagate(f.value(), q);
            ASSERT_TRUE(p) << p.message();
            r = irradianceOf(p.value().field);
        }
        frames.push_back(r);
        z.push_back(k * 1e-3);
    }
    BackgroundOptions none;
    none.method = "none";
    auto s = focusFromStack(frames, z, grid.dx, none);
    ASSERT_TRUE(s) << s.message();
    EXPECT_EQ(s.value().method, "parabola fit of w²");
    EXPECT_NEAR(s.value().focus, 4e-3, 0.05e-3);
    EXPECT_NEAR(s.value().waist, 50e-6, 2e-6);  // D4σ = 2 w0
    const double zR = kPi * 25e-6 * 25e-6 / 633e-9;
    EXPECT_NEAR(s.value().rayleighRange, zR, 0.1 * zR);
    EXPECT_FALSE(focusFromStack({frames[0]}, {0.0}, grid.dx));
}

TEST(OpticalMeasurement, AReconstructionIsComparedWithItsPredictionAfterRegistration)
{
    // The prediction: two spots and a bar. The "measurement": brighter, displaced, on another
    // grid, with a little background.
    Raster predicted(96, 96, 0.0);
    for (int j = 0; j < 96; ++j)
        for (int i = 0; i < 96; ++i)
            predicted.at(i, j) = std::exp(-(std::pow(i - 30.0, 2) + std::pow(j - 60.0, 2)) / 20.0) +
                                 0.7 * std::exp(-(std::pow(i - 66.0, 2) + std::pow(j - 30.0, 2)) / 30.0) +
                                 (j > 70 && j < 76 && i > 40 && i < 80 ? 0.5 : 0.0);
    const Raster shifted = translated(predicted, 4.0, -3.0);
    Raster measured(96, 96);
    for (std::size_t k = 0; k < measured.v.size(); ++k)
        measured.v[k] = 3.0 * shifted.v[k];
    auto c = compareReconstruction(measured, predicted);
    ASSERT_TRUE(c) << c.message();
    EXPECT_NEAR(c.value().registration.dx, 4.0, 0.15);
    EXPECT_NEAR(c.value().registration.dy, -3.0, 0.15);
    EXPECT_GT(c.value().metrics.ncc, 0.98);
    EXPECT_GT(c.value().metrics.ssim, 0.9);
    EXPECT_EQ(c.value().error.nx, 96);
    // A prediction on a coarser grid is resampled over the same rectangle.
    auto coarse = compareReconstruction(measured, resampled(predicted, 48, 48));
    ASSERT_TRUE(coarse);
    EXPECT_TRUE(coarse.value().resampled);
    EXPECT_GT(coarse.value().metrics.ncc, 0.95);
    // Without registration the displaced picture matches worse.
    ReconstructionOptions fixed;
    fixed.registerShift = false;
    auto unregistered = compareReconstruction(measured, predicted, fixed);
    ASSERT_TRUE(unregistered);
    EXPECT_LT(unregistered.value().metrics.ncc, c.value().metrics.ncc);
}

TEST(OpticalMeasurement, SpectraAreSummarizedAndCompared)
{
    std::string csv = "# provenance: synthetic\nwavelength [nm], reflectance\n";
    std::string predictedCsv = "wavelength [nm], reflectance\n";
    const double sigma = 20.0;
    for (int w = 400; w <= 700; w += 2) {
        csv += std::to_string(w) + "," + std::to_string(std::exp(-std::pow(w - 555.0, 2) / (2 * sigma * sigma))) + "\n";
        predictedCsv += std::to_string(w) + "," + std::to_string(0.5 * std::exp(-std::pow(w - 550.0, 2) / (2 * sigma * sigma))) + "\n";
    }
    auto m = importSpectrum(csv, "measured.csv");
    auto p = importSpectrum(predictedCsv, "predicted.csv", "synthetic");
    ASSERT_TRUE(m) << m.message();
    ASSERT_TRUE(p);
    EXPECT_EQ(m.value().provenance, "synthetic");
    auto s = summarizeSpectrum(m.value());
    ASSERT_TRUE(s);
    EXPECT_NEAR(s.value().peakWavelength, 555e-9, 1.1e-9);
    EXPECT_NEAR(s.value().fwhm, 2.3548 * sigma * 1e-9, 0.5e-9);
    EXPECT_NEAR(s.value().centroid, 555e-9, 0.5e-9);
    auto c = compareSpectra(m.value(), p.value());
    ASSERT_TRUE(c) << c.message();
    EXPECT_NEAR(c.value().peakShift, 5e-9, 2.1e-9);
    EXPECT_GT(c.value().correlation, 0.9);
    EXPECT_FALSE(importSpectrum("1,2\n", "x.csv"));
    EXPECT_FALSE(importSpectrum("a,b\n1,2\n1,3\n2,4\n", "x.csv"));
}
