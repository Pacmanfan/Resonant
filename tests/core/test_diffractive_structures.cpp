// Diffractive structures (REQ-CHAT-20261206-023, RES-WOPT-006, -007, -014; prompt sections 7 and
// 29.1): every primitive's local period and orientation against its definition; a sampled
// grating's diffraction orders (the Fourier coefficients of the sampled transmission) against
// the scalar efficiencies of GratingOptics; quantization to L levels against sinc²(1/L); a
// crossed grating as the product of its two gratings; regions; the relief and back; a relief's
// phase at another wavelength; validity and sampling refusals; JSON round trips.
#include "dsp/FourierTransform.h"
#include "optics/DiffractiveStructure.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

// The power in each Fourier order m of one row of a sampled transmission whose period spans
// `samplesPerPeriod` samples (a whole number of periods across the row).
std::vector<double> rowOrders(const WaveField& t, std::size_t row, int maxOrder, std::size_t periods)
{
    std::vector<std::complex<double>> line(t.nx);
    for (std::size_t i = 0; i < t.nx; ++i)
        line[i] = t.at(i, row);
    resonant::dsp::FftPlan plan(t.nx);
    plan.forward(line);
    double total = 0.0;
    for (const auto& c : line)
        total += std::norm(c);
    std::vector<double> out;
    for (int m = -maxOrder; m <= maxOrder; ++m) {
        const long k = static_cast<long>(m) * static_cast<long>(periods);
        const std::size_t index = static_cast<std::size_t>((k % static_cast<long>(t.nx) + static_cast<long>(t.nx)) % static_cast<long>(t.nx));
        out.push_back(std::norm(line[index]) / total);
    }
    return out;
}

WaveGrid gridOf(std::size_t nx, std::size_t ny, double dx)
{
    WaveGrid g;
    g.nx = nx;
    g.ny = ny;
    g.dx = dx;
    g.dy = dx;
    g.wavelength = 633e-9;
    return g;
}

}  // namespace

// Each carrier's local period and orientation is 1/|∇u| and the direction of ∇u, exactly.
TEST(DiffractiveStructures, LocalPeriodsAndOrientationsFollowTheirDefinitions)
{
    DiffractiveStructure linear;
    linear.period = 8e-6;
    linear.orientation = 0.4;
    StructurePoint p = evaluateStructure(linear, 13e-6, -5e-6);
    EXPECT_NEAR(p.localPeriod, 8e-6, 1e-18);
    EXPECT_NEAR(p.localOrientation, 0.4, 1e-12);

    DiffractiveStructure chirped = linear;
    chirped.primitive = "variable-period-grating";
    chirped.orientation = 0.0;
    chirped.chirp = 2e9;  // 1/m²: the frequency rises by 2000 lines/mm per mm
    for (double s : {-50e-6, 0.0, 70e-6})
        EXPECT_NEAR(evaluateStructure(chirped, s, 3e-6).localPeriod, 1.0 / (1.0 / 8e-6 + 2e9 * s), 1e-15) << s;

    DiffractiveStructure curved = linear;
    curved.primitive = "variable-orientation-grating";
    curved.orientation = 0.0;
    curved.bend = 500.0;  // 1/m
    const double t = 400e-6;
    p = evaluateStructure(curved, 0.0, t);
    EXPECT_NEAR(p.localOrientation, std::atan(500.0 * t), 1e-12);
    EXPECT_NEAR(p.localPeriod, 8e-6 / std::hypot(1.0, 500.0 * t), 1e-15);

    DiffractiveStructure radial;
    radial.primitive = "radial-grating";
    radial.spokes = 360;
    p = evaluateStructure(radial, 0.0, 1e-3);
    EXPECT_NEAR(p.localPeriod, 2.0 * kPi * 1e-3 / 360.0, 1e-15);

    DiffractiveStructure rings;
    rings.primitive = "concentric-grating";
    rings.period = 5e-6;
    p = evaluateStructure(rings, 30e-6, 40e-6);
    EXPECT_NEAR(p.localPeriod, 5e-6, 1e-18);
    EXPECT_NEAR(p.localOrientation, std::atan2(40.0, 30.0), 1e-12);

    DiffractiveStructure plate;
    plate.primitive = "zone-plate";
    plate.zonePlate.wavelength = 633e-9;
    plate.zonePlate.focalLength = 0.05;
    plate.zonePlate.zoneCount = 50;
    const double r = 1.0e-3;
    EXPECT_NEAR(evaluateStructure(plate, r, 0.0).localPeriod, 633e-9 * std::hypot(r, 0.05) / r, 1e-15);
}

// A grating sampled on a grid diffracts as scalar theory says: a binary phase grating's orders
// are exactly the discrete Fourier coefficients of its sampled staircase, and every profile's
// orders approach the continuous scalar efficiencies of GratingOptics within the sampling's
// O((πm/N)²) difference, for several duty cycles and phase depths.
TEST(DiffractiveStructures, ASampledGratingDiffractsAsScalarTheorySays)
{
    const std::size_t samplesPerPeriod = 128, periods = 8, n = samplesPerPeriod * periods;
    const double dx = 0.125e-6;
    for (double duty : {0.5, 0.25})
        for (double depth : {kPi, 2.0})
            for (const char* profile : {"binary", "sinusoidal", "blazed"}) {
                DiffractiveStructure s;
                s.period = samplesPerPeriod * dx;
                s.profile = profile;
                s.dutyCycle = duty;
                s.phaseDepth = std::string(profile) == "blazed" ? 2.0 * kPi : depth;
                // The fringes start on a sample boundary, so each sample is wholly inside or outside.
                s.centreX = -0.5 * dx;
                auto sampled = sampleStructure(s, gridOf(n, 4, dx), 1.0, 1);
                ASSERT_TRUE(sampled) << sampled.message();
                const auto orders = rowOrders(sampled.value().transmission, 1, 3, periods);
                LinearGrating g;
                g.period = s.period;
                g.dutyCycle = duty;
                g.profile = std::string(profile) == "binary" ? GratingProfile::BinaryPhase
                            : std::string(profile) == "sinusoidal" ? GratingProfile::SinusoidalPhase
                                                                   : GratingProfile::Blazed;
                GratingConditions c;
                c.wavelength = 633e-9;
                g.depth = depthForPhase(s.phaseDepth, c.wavelength, GratingMode::Transmission, c.nStructure, c.nExit);
                for (const GratingOrder& o : gratingOrders(g, c, 3))
                    EXPECT_NEAR(orders[static_cast<std::size_t>(o.m + 3)], o.efficiency, 1e-3)
                        << profile << " duty " << duty << " depth " << depth << " order " << o.m;
                if (std::string(profile) != "binary")
                    continue;
                // The sampled staircase exactly: K raised samples of N a period,
                // |c_m|² = |e^{iφ} − 1|² sin²(πmK/N) / (N² sin²(πm/N)) for m ≠ 0.
                double raised = 0.0;
                for (std::size_t k = 0; k < samplesPerPeriod; ++k)
                    raised += (k + 0.5) / samplesPerPeriod < duty ? 1.0 : 0.0;
                const double big = static_cast<double>(samplesPerPeriod);
                for (int m = 1; m <= 3; ++m) {
                    const double exact = std::norm(std::polar(1.0, depth) - 1.0) * std::pow(std::sin(kPi * m * raised / big), 2.0) /
                                         (big * big * std::pow(std::sin(kPi * m / big), 2.0));
                    EXPECT_NEAR(orders[static_cast<std::size_t>(m + 3)], exact, 1e-12) << "duty " << duty << " order " << m;
                }
            }
}

// A blazed phase quantized to L levels puts sinc²(1/L) of the light in the first order.
TEST(DiffractiveStructures, QuantizationToLevelsGivesTheStaircaseEfficiency)
{
    const std::size_t samplesPerPeriod = 64, periods = 8, n = samplesPerPeriod * periods;
    const double dx = 0.25e-6;
    for (int levels : {2, 4, 8, 16}) {
        DiffractiveStructure blaze;
        blaze.primitive = "blazed-grating";
        blaze.period = samplesPerPeriod * dx;
        blaze.phaseDepth = 2.0 * kPi;
        blaze.centreX = -0.5 * dx;
        DiffractiveStructure relief;
        relief.primitive = levels == 2 ? "binary-relief" : "multilevel-relief";
        relief.levels = levels;
        relief.children = {blaze};
        auto sampled = sampleStructure(relief, gridOf(n, 2, dx), 1.0, 1);
        ASSERT_TRUE(sampled) << sampled.message();
        const auto orders = rowOrders(sampled.value().transmission, 0, 1, periods);
        // Exactly, for N/L samples a step: (L/N)² sin²(π/L) / sin²(π/N); within the sampling's
        // O((π/N)²) of the continuous sinc²(1/L).
        const double big = static_cast<double>(samplesPerPeriod), l = static_cast<double>(levels);
        const double exact = std::pow(l / big * std::sin(kPi / l) / std::sin(kPi / big), 2.0);
        EXPECT_NEAR(orders[2], exact, 1e-12) << levels << " levels";
        EXPECT_NEAR(orders[2], quantizationEfficiency(levels), 1e-3) << levels << " levels";
    }
    EXPECT_NEAR(quantizationEfficiency(2), 4.0 / (kPi * kPi), 1e-15);
    EXPECT_NEAR(quantizationEfficiency(0), 1.0, 0.0);
    EXPECT_NEAR(quantizePhase(2.0 * kPi - 1e-9, 4), 1.5 * kPi, 1e-12);
    EXPECT_NEAR(quantizePhase(-0.1, 4), 1.5 * kPi, 1e-12);
}

// A crossed grating is the product of its two gratings: its 2D orders' powers are the products
// of the 1D efficiencies.
TEST(DiffractiveStructures, ACrossedGratingIsTheProductOfItsTwoGratings)
{
    const std::size_t samplesPerPeriod = 32, periods = 8, n = samplesPerPeriod * periods;
    const double dx = 0.5e-6;
    DiffractiveStructure s;
    s.primitive = "crossed-grating";
    s.period = s.period2 = samplesPerPeriod * dx;
    s.orientation = 0.0;
    s.orientation2 = kPi / 2.0;
    s.phaseDepth = 2.0;
    s.centreX = s.centreY = -0.5 * dx;
    auto sampled = sampleStructure(s, gridOf(n, n, dx), 1.0, 1);
    ASSERT_TRUE(sampled) << sampled.message();
    std::vector<std::complex<double>> data = sampled.value().transmission.u;
    resonant::dsp::FftPlan2D plan(n, n);
    plan.forward(data);
    double total = 0.0;
    for (const auto& c : data)
        total += std::norm(c);
    auto power = [&](int m1, int m2) {
        const std::size_t i = static_cast<std::size_t>((m1 * static_cast<int>(periods) + static_cast<int>(n)) % static_cast<int>(n));
        const std::size_t j = static_cast<std::size_t>((m2 * static_cast<int>(periods) + static_cast<int>(n)) % static_cast<int>(n));
        return std::norm(data[i + n * j]) / total;
    };
    // The same grating alone, along one axis: the crossed grating's orders are the products.
    DiffractiveStructure single = s;
    single.primitive = "linear-grating";
    auto row = sampleStructure(single, gridOf(n, 2, dx), 1.0, 1);
    ASSERT_TRUE(row);
    const auto eta = rowOrders(row.value().transmission, 0, 2, periods);  // orders -2..2
    for (int m1 = -2; m1 <= 2; ++m1)
        for (int m2 = -2; m2 <= 2; ++m2)
            EXPECT_NEAR(power(m1, m2), eta[static_cast<std::size_t>(m1 + 2)] * eta[static_cast<std::size_t>(m2 + 2)], 1e-12)
                << m1 << ", " << m2;
    // And close to the continuous scalar values: cos²(φ/2) and 4 sin²(φ/2)/π² for φ = 2.
    const double eta0 = std::pow(std::cos(1.0), 2.0), eta1 = 4.0 * std::pow(std::sin(1.0), 2.0) / (kPi * kPi);
    EXPECT_NEAR(power(0, 0), eta0 * eta0, 2e-3);
    EXPECT_NEAR(power(1, -1), eta1 * eta1, 2e-3);
    EXPECT_NEAR(power(2, 0), 0.0, 1e-12);
}

// Regions: each child acts in its own region, the light passes elsewhere; a product composite
// adds the phases of its children.
TEST(DiffractiveStructures, CompositesCombineByRegionsOrByProduct)
{
    DiffractiveStructure left, right;
    left.period = 10e-6;
    left.region = "rectangle";
    left.regionWidth = 100e-6;
    left.regionHeight = 100e-6;
    left.centreX = -60e-6;
    right = left;
    right.centreX = 60e-6;
    right.period = 4e-6;
    DiffractiveStructure both;
    both.primitive = "composite";
    both.combine = "regions";
    both.children = {left, right};
    EXPECT_NEAR(evaluateStructure(both, -60e-6, 0.0).localPeriod, 10e-6, 1e-18);
    EXPECT_NEAR(evaluateStructure(both, 60e-6, 0.0).localPeriod, 4e-6, 1e-18);
    const StructurePoint outside = evaluateStructure(both, 0.0, 200e-6);
    EXPECT_FALSE(outside.inside);
    EXPECT_EQ(outside.transmission, std::complex<double>(1.0, 0.0));

    DiffractiveStructure a, b;
    a.profile = b.profile = "blazed";
    a.phaseDepth = 2.0;
    b.phaseDepth = 2.0;
    a.period = 20e-6;
    b.period = 7e-6;
    DiffractiveStructure product;
    product.primitive = "composite";
    product.children = {a, b};
    for (double x : {1e-6, 5.5e-6, 13e-6}) {
        const StructurePoint q = evaluateStructure(product, x, 0.0);
        EXPECT_NEAR(q.phase, evaluateStructure(a, x, 0.0).phase + evaluateStructure(b, x, 0.0).phase, 1e-12);
        EXPECT_NEAR(std::arg(q.transmission * std::polar(1.0, -q.phase)), 0.0, 1e-12);
        EXPECT_NEAR(q.localPeriod, 7e-6, 1e-18);  // the finer of the two
    }
}

// The relief and back: the heights give the design phase again through reliefPhase, in
// transmission and in reflection; an amplitude structure is refused as a relief.
TEST(DiffractiveStructures, TheReliefReturnsTheDesignPhase)
{
    DiffractiveStructure s;
    s.primitive = "blazed-grating";
    s.period = 16e-6;
    s.phaseDepth = 2.0 * kPi;
    s.designWavelength = 532e-9;
    const WaveGrid grid = gridOf(64, 8, 1e-6);
    for (GratingMode mode : {GratingMode::Transmission, GratingMode::Reflection}) {
        ReliefConversion c;
        c.mode = mode;
        c.nStructure = 1.5;
        c.incidence = mode == GratingMode::Reflection ? 0.3 : 0.0;
        auto h = structureHeights(s, grid, c);
        ASSERT_TRUE(h) << h.message();
        for (std::size_t i = 0; i < grid.nx; ++i) {
            const double x = (static_cast<double>(i) - static_cast<double>(grid.nx / 2)) * grid.dx;
            const double phase = reliefPhase(h.value()[i], 532e-9, mode, 1.5, 1.0, c.incidence);
            EXPECT_NEAR(phase, evaluateStructure(s, x, 0.0).phase, 1e-9) << i;
        }
    }
    DiffractiveStructure mask = s;
    mask.primitive = "linear-grating";
    mask.modulation = "amplitude";
    EXPECT_FALSE(structureHeights(mask, grid, ReliefConversion{}));
}

// A π relief designed at 633 nm, lit at 450 nm: its phase is (633/450)(n(450) − 1)/(n(633) − 1) π
// and the zero order carries cos²(φ/2) - computed, not assumed.
TEST(DiffractiveStructures, AReliefsPhaseScalesWithTheWavelengthAndTheMaterial)
{
    const double nDesign = 1.4915, nBlue = 1.4978;  // a PMMA-like dispersion
    const double scale = reliefPhaseScale(633e-9, 450e-9, GratingMode::Transmission, nDesign, nBlue, 1.0);
    EXPECT_NEAR(scale, (633.0 / 450.0) * (nBlue - 1.0) / (nDesign - 1.0), 1e-15);
    EXPECT_NEAR(reliefPhaseScale(633e-9, 450e-9, GratingMode::Reflection, nDesign, nBlue, 1.0), 633.0 / 450.0, 1e-15);
    const std::size_t samplesPerPeriod = 32, periods = 8, n = samplesPerPeriod * periods;
    DiffractiveStructure s;
    s.period = samplesPerPeriod * 0.5e-6;
    s.centreX = -0.25e-6;
    auto sampled = sampleStructure(s, gridOf(n, 2, 0.5e-6), scale, 1);
    ASSERT_TRUE(sampled);
    const auto orders = rowOrders(sampled.value().transmission, 0, 1, periods);
    EXPECT_NEAR(orders[1], std::pow(std::cos(0.5 * kPi * scale), 2.0), 1e-12);
}

// Validity and sampling: a 1 µm period at 633 nm is outside the comfortable scalar range; a grid
// too coarse for the structure is refused with the pitch that would carry it; a radial grating's
// converging centre is tolerated while it is a small share of the grid.
TEST(DiffractiveStructures, ValidityAndSamplingAreStatedAndEnforced)
{
    DiffractiveStructure fine;
    fine.period = 1.0e-6;
    EXPECT_TRUE(structureValidity(fine, 50e-6, 50e-6, 633e-9).unreliable);
    fine.period = 10e-6;
    EXPECT_TRUE(structureValidity(fine, 50e-6, 50e-6, 633e-9).comfortable);

    fine.period = 3e-6;
    auto refused = sampleStructure(fine, gridOf(64, 64, 2e-6));
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("at most 1.5 µm"), std::string::npos) << refused.message();

    DiffractiveStructure radial;
    radial.primitive = "radial-grating";
    radial.spokes = 32;
    auto sampled = sampleStructure(radial, gridOf(256, 256, 1e-6));
    ASSERT_TRUE(sampled) << sampled.message();
    EXPECT_GT(sampled.value().undersampledFraction, 0.0);
    EXPECT_LE(sampled.value().undersampledFraction, 0.01);

    DiffractiveStructure bad;
    bad.dutyCycle = 1.2;
    EXPECT_FALSE(validateStructure(bad));
    bad = DiffractiveStructure{};
    bad.primitive = "composite";
    EXPECT_FALSE(validateStructure(bad));
    bad.primitive = "no-such-thing";
    EXPECT_FALSE(validateStructure(bad));
}

// Every primitive survives a JSON round trip unchanged (the same transmission everywhere).
TEST(DiffractiveStructures, EveryPrimitiveRoundTripsThroughJson)
{
    DiffractiveStructure base;
    base.period = 6e-6;
    std::vector<DiffractiveStructure> all;
    for (const std::string& p : structurePrimitives()) {
        DiffractiveStructure s = base;
        s.primitive = p;
        s.spokes = 90;
        s.chirp = 1e9;
        s.bend = 300.0;
        s.levels = 4;
        if (p == "zone-plate") {
            s.zonePlate.zoneCount = 20;
            s.zonePlate.focalLength = 0.02;
            s.zonePlate.type = ZonePlateType::Multilevel;
        }
        if (p == "phase-map") {
            s.mapNx = 3;
            s.mapNy = 2;
            s.mapDx = s.mapDy = 2e-6;
            s.phaseMap = {0.1, 0.2, 0.3, 1.0, 2.0, 3.0};
        }
        if (p == "binary-relief" || p == "multilevel-relief" || p == "continuous-relief")
            s.children = {base};
        if (p == "composite")
            s.children = {base, base};
        ASSERT_TRUE(validateStructure(s)) << p << ": " << validateStructure(s).message();
        EXPECT_FALSE(structurePrimitiveSummary(p).empty()) << p;
        auto back = structureFromJson(toJson(s));
        ASSERT_TRUE(back) << p << ": " << back.message();
        for (double x : {-3.3e-6, 0.7e-6, 2.9e-6})
            for (double y : {-1.1e-6, 1.3e-6}) {
                const auto a = evaluateStructure(s, x, y, 1.0), b = evaluateStructure(back.value(), x, y, 1.0);
                EXPECT_NEAR(std::abs(a.transmission - b.transmission), 0.0, 1e-15) << p;
            }
    }
    EXPECT_FALSE(structureFromJson(nlohmann::json{{"primitive", "linear-grating"}, {"period", "wide"}}));
}
