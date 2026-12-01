// Transfer functions for volumes (REQ-CHAT-20261128-015, RES-VIS-022, RES-VIS-023): the opacity
// curve with its threshold, contrast and gamma, the table the GPU reads, opacity per metre (the
// same total transmission whatever the step), the presets as data-driven appearances only, and
// the JSON round trip.
#include "visualization/TransferFunction.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::visualization;

namespace {

ColorScale range(double lo, double hi, Scaling scaling = Scaling::Linear)
{
    ColorScale s;
    s.automaticRange = false;
    s.minimum = lo;
    s.maximum = hi;
    s.scaling = scaling;
    return s;
}

}  // namespace

TEST(VisualizationVolume, TheOpacityCurveIsPiecewiseLinearWithItsThresholdContrastAndGamma)
{
    TransferFunction tf;
    tf.scale = range(0.0, 1.0);
    tf.opacity = {{0.0, 0.0}, {0.5, 0.2}, {1.0, 1.0}};
    ASSERT_TRUE(tf.validate()) << tf.validate().message();
    EXPECT_DOUBLE_EQ(tf.opacityAt(0.25), 0.1);
    EXPECT_DOUBLE_EQ(tf.opacityAt(0.75), 0.6);
    EXPECT_DOUBLE_EQ(tf.opacityAt(2.0), 1.0);
    tf.threshold = 0.3;
    EXPECT_DOUBLE_EQ(tf.opacityAt(0.25), 0.0);
    EXPECT_DOUBLE_EQ(tf.opacityAt(0.75), 0.6);
    tf.threshold = 0.0;
    tf.opacityGamma = 2.0;
    EXPECT_DOUBLE_EQ(tf.opacityAt(0.75), 0.36);
    tf.opacityGamma = 1.0;
    tf.contrast = 2.0;  // the curve is read at sqrt(t)
    EXPECT_NEAR(tf.opacityAt(0.25), 0.2, 1e-12);
    // The GPU table: the map's colours and the curve's opacity at j / 255.
    tf.contrast = 1.0;
    const ColorMap& viridis = *findColorMap("viridis");
    const auto table = tf.table(viridis);
    ASSERT_EQ(table.size(), 256u);
    EXPECT_NEAR(table[51][3], tf.opacityAt(51.0 / 255.0), 1e-6);
    EXPECT_NEAR(table[255][0], viridis.at(1.0).r, 1e-6);
    // Invalid curves are refused.
    tf.opacity = {{0.0, 0.0}, {0.6, 0.5}, {0.4, 0.5}, {1.0, 1.0}};
    EXPECT_FALSE(tf.validate());
    tf.opacity = {{0.0, 0.0}, {1.0, 1.5}};
    EXPECT_FALSE(tf.validate());
    tf.opacity = {{0.1, 0.0}, {1.0, 1.0}};
    EXPECT_FALSE(tf.validate());
}

TEST(VisualizationVolume, OpacityIsPerMetreSoTheStepDoesNotChangeTheTransmission)
{
    // Through 0.4 m of a medium of extinction 5 / m the transmission is exp(-2), in one step or in many.
    const double k = 5.0, depth = 0.4;
    for (int steps : {1, 7, 100, 1000}) {
        double transmission = 1.0;
        for (int i = 0; i < steps; ++i)
            transmission *= 1.0 - sampleOpacity(k, depth / steps);
        EXPECT_NEAR(transmission, std::exp(-2.0), 1e-12) << steps;
    }
    EXPECT_DOUBLE_EQ(sampleOpacity(0.0, 1.0), 0.0);
    EXPECT_DOUBLE_EQ(sampleOpacity(-3.0, 1.0), 0.0);
}

TEST(VisualizationVolume, PresetsAreAppearancesOfTheSameData)
{
    const ColorScale s = range(0.0, 2.0);
    ASSERT_EQ(transferPresets().size(), 7u);
    for (const std::string& name : transferPresets()) {
        auto tf = transferPreset(name, s);
        ASSERT_TRUE(tf) << name << ": " << tf.message();
        EXPECT_EQ(tf.value().preset, name);
        // The range is the data's, not the preset's: a preset never rescales the values.
        EXPECT_DOUBLE_EQ(tf.value().scale.minimum, 0.0);
        EXPECT_DOUBLE_EQ(tf.value().scale.maximum, 2.0);
        EXPECT_DOUBLE_EQ(tf.value().opacityAt(0.0), 0.0) << name;  // nothing where the normalized value is zero
    }
    // Dense smoke is denser than fine mist everywhere above its threshold.
    const auto smoke = transferPreset("dense-smoke", s).value(), mist = transferPreset("fine-mist", s).value();
    for (double t : {0.2, 0.5, 0.9})
        EXPECT_GT(smoke.density * smoke.opacityAt(t), mist.density * mist.opacityAt(t)) << t;
    // The multilayer preset has three shells: opacity rises and falls three times.
    const auto layers = transferPreset("multilayer", s).value();
    int peaks = 0;
    for (int i = 1; i < 255; ++i) {
        const double a = layers.opacityAt((i - 1) / 254.0), b = layers.opacityAt(i / 254.0), c = layers.opacityAt((i + 1) / 254.0);
        peaks += b > a && b >= c;
    }
    EXPECT_EQ(peaks, 3);
    EXPECT_FALSE(transferPreset("billowing", s));
    // A signed field on a symmetric scale: transparent at zero (the table's middle), equally opaque at
    // +v and -v, coloured by the sign (REQ-CHAT-20261128-026: the layer stack draws signed volumes).
    ColorScale symmetric = range(-2.0, 2.0);
    symmetric.scaling = Scaling::Symmetric;
    const auto signedTf = transferPreset("transparent-density", symmetric).value();
    ASSERT_TRUE(signedTf.signedMagnitude);
    const auto table = signedTf.table(*findColorMap("blue-white-red"));
    EXPECT_LT(table[127][3], 0.01f);
    EXPECT_NEAR(table[0][3], table[255][3], 1e-6);
    EXPECT_GT(table[0][3], 0.9f);
    EXPECT_GT(table[0][2], table[0][0]);      // the negative end blue
    EXPECT_GT(table[255][0], table[255][2]);  // the positive end red
}

TEST(VisualizationVolume, TransferFunctionsRoundTripThroughJson)
{
    auto tf = transferPreset("high-contrast", range(1e-3, 10.0, Scaling::Logarithmic));
    ASSERT_TRUE(tf);
    tf.value().scale.below = 2e-3;
    auto back = transferFunctionFromJson(toJson(tf.value()));
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().preset, "high-contrast");
    EXPECT_EQ(back.value().scale.scaling, Scaling::Logarithmic);
    EXPECT_DOUBLE_EQ(*back.value().scale.below, 2e-3);
    EXPECT_EQ(back.value().opacity.size(), tf.value().opacity.size());
    EXPECT_DOUBLE_EQ(back.value().gradientResponse, tf.value().gradientResponse);
    nlohmann::json bad = toJson(tf.value());
    bad["opacity"] = {{0.0, 0.0}, {1.0, 2.0}};
    EXPECT_FALSE(transferFunctionFromJson(bad));
}
