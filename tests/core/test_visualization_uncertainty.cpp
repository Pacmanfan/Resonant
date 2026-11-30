// Uncertainty, sensitivity and residual visualization (REQ-CHAT-20261128-023, RES-VIS-057..060,
// ADR-000266): categories are never conflated, the per-sample standard uncertainty is the
// root-sum-square of what is stated, bands are value +- k u, a dataset without a stated
// uncertainty shows none, sensitivities are central differences, influences are ranked, and
// residuals are formed at the measured samples with relative residuals masked at near-zero
// measurements and normalized residuals from both uncertainties.
#include "visualization/UncertaintyDisplay.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::visualization;

namespace {

FieldDataset onAxis(const std::vector<double>& x, const std::vector<double>& values, const std::string& unit = "Pa")
{
    SampledAxis axis;
    axis.quantity = {"frequency", "frequency", "Hz"};
    axis.count = x.size();
    axis.values = ValueView::own(x);
    FieldDataset d;
    d.name = "response";
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {"pressure", "pressure", unit};
    d.metadata.spacing = 1.0;
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = Provenance::Measured;
    d.metadata.interpolation = Interpolation::Linear;
    d.metadata.declareUnknown("uncertainty", "not stated for this test series");
    d.geometry = std::make_shared<const Geometry>(Geometry::ofAxis(axis));
    d.frames.push_back({0.0, {ValueView::own(values)}});
    return d;
}

}  // namespace

TEST(VisualizationUncertainty, CategoriesAreKeptApartAndCombinedOnlyWhenAsked)
{
    FieldDataset d = onAxis({100, 200, 300}, {10.0, -4.0, 0.0});
    d.metadata.uncertainty = {{UncertaintyCategory::Measurement, "calibration", 0.0, 0.05, std::nullopt},
                              {UncertaintyCategory::Measurement, "noise", 0.3, 0.0, std::nullopt},
                              {UncertaintyCategory::Model, "plane-wave model", 1.0, 0.0, std::nullopt}};
    auto m = standardUncertainty(d, {UncertaintyCategory::Measurement});
    ASSERT_TRUE(m) << m.message();
    EXPECT_NEAR(m.value().real(0, 0), std::hypot(0.05 * 10.0, 0.3), 1e-12);
    EXPECT_NEAR(m.value().real(0, 2), 0.3, 1e-12);
    auto both = standardUncertainty(d, {UncertaintyCategory::Measurement, UncertaintyCategory::Model});
    ASSERT_TRUE(both);
    EXPECT_NEAR(both.value().real(0, 1), std::sqrt(0.2 * 0.2 + 0.3 * 0.3 + 1.0), 1e-12);
    EXPECT_NE(both.value().metadata.derivation.back().find("uncorrelated"), std::string::npos);
    // Nothing stated in a category: nothing shown, and the reason.
    auto parameter = standardUncertainty(d, {UncertaintyCategory::Parameter});
    ASSERT_FALSE(parameter);
    EXPECT_NE(parameter.message().find("states no parameter uncertainty"), std::string::npos);
    // Bands and relative uncertainty; zero has no relative uncertainty.
    auto band = uncertaintyBand(d, {UncertaintyCategory::Model}, 2.0);
    ASSERT_TRUE(band);
    EXPECT_DOUBLE_EQ(band.value().lower.real(0, 0), 8.0);
    EXPECT_DOUBLE_EQ(band.value().upper.real(0, 1), -2.0);
    auto rel = relativeUncertainty(d, {UncertaintyCategory::Model});
    ASSERT_TRUE(rel);
    EXPECT_DOUBLE_EQ(rel.value().real(0, 0), 0.1);
    EXPECT_FALSE(rel.value().valid(2));
    auto opacity = uncertaintyOpacity(d, {UncertaintyCategory::Model}, 0.5, 0.2);
    ASSERT_TRUE(opacity);
    EXPECT_NEAR(opacity.value()[0], 1.0 - 0.8 * 0.2, 1e-12);
    EXPECT_NEAR(opacity.value()[1], 0.6, 1e-12);  // 25 %: half way to the full-scale 50 %
}

TEST(VisualizationUncertainty, SensitivitiesAreCentralDifferencesAndInfluencesAreRanked)
{
    // output = a x^2 at a = 3 +- 0.1: d/da = x^2, normalized = 1.
    const std::vector<double> x = {1, 2, 3};
    std::vector<double> lo, hi;
    for (double v : x) {
        lo.push_back(2.9 * v * v);
        hi.push_back(3.1 * v * v);
    }
    auto s = localSensitivity(onAxis(x, lo), onAxis(x, hi), "a", "1/m", 3.0, 0.1);
    ASSERT_TRUE(s) << s.message();
    EXPECT_NEAR(s.value().real(0, 2), 9.0, 1e-9);
    EXPECT_EQ(s.value().metadata.quantity.unit, "(Pa)/(1/m)");
    auto n = localSensitivity(onAxis(x, lo), onAxis(x, hi), "a", "1/m", 3.0, 0.1, true);
    ASSERT_TRUE(n);
    EXPECT_NEAR(n.value().real(0, 1), 1.0, 1e-9);
    const auto ranked = rankInfluence({{"density", 0.2, "|S|"}, {"stiffness", -0.9, "|S|"}, {"damping", 0.05, "|S|"}});
    EXPECT_EQ(ranked.front().parameter, "stiffness");
    EXPECT_EQ(ranked.back().parameter, "damping");
}

TEST(VisualizationUncertainty, ResidualsAreFormedAtTheMeasuredSamplesWithoutDividingByZero)
{
    FieldDataset measured = onAxis({100, 150, 200, 260}, {1.0, 2.0, 0.0, 5.0});
    measured.metadata.uncertainty = {{UncertaintyCategory::Measurement, "sensor", 0.1, 0.0, std::nullopt}};
    FieldDataset predicted = onAxis({100, 200, 300}, {1.1, 0.2, 3.0});
    predicted.metadata.provenance = Provenance::Computed;
    predicted.metadata.uncertainty = {{UncertaintyCategory::Numerical, "discretization", 0.2, 0.0, std::nullopt}};
    auto r = residuals(measured, predicted, 0.01);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(r.value().compared, 4u);
    EXPECT_NEAR(r.value().residual.real(0, 0), -0.1, 1e-12);
    EXPECT_NEAR(r.value().residual.real(0, 1), 2.0 - 0.65, 1e-12);  // the prediction read linearly at 150 Hz
    EXPECT_NEAR(r.value().residual.real(0, 3), 5.0 - 1.88, 1e-12);  // 0.2 + 0.6 x 2.8 at 260 Hz
    EXPECT_FALSE(r.value().relative.valid(2));  // measured zero: no relative residual
    EXPECT_NEAR(r.value().relative.real(0, 0), 0.1, 1e-12);
    ASSERT_TRUE(r.value().normalized);
    EXPECT_NEAR(r.value().normalized->real(0, 0), -0.1 / std::hypot(0.1, 0.2), 1e-12);
    // A prediction in another unit is converted; one of another quantity is refused.
    FieldDataset kpa = onAxis({100, 200, 300}, {0.0011, 0.0002, 0.003}, "kPa");
    auto converted = residuals(measured, kpa, 0.01);
    ASSERT_TRUE(converted) << converted.message();
    EXPECT_NEAR(converted.value().residual.real(0, 0), -0.1, 1e-9);
    EXPECT_FALSE(residuals(measured, onAxis({100, 200}, {1, 2}, "m"), 0.01));
}
