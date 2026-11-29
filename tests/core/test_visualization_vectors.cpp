// Vector glyphs (REQ-CHAT-20261128-014, RES-VIS-019, RES-VIS-020, ADR-000254): glyphs point
// along the field and are as long as the stated scale makes them, sampling by stride or by
// resampling reads the data by its interpolation, masked and zero vectors are left out and
// counted, normalization and direction-only glyphs say what they are, axes are required for
// principal directions, and harmonic phasors are refused until an instant is chosen.
#include "visualization/DerivedQuantities.h"
#include "visualization/Glyphs.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::visualization;

namespace {

Metadata metadata(const std::string& id, const std::string& unit)
{
    Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {id, id, unit};
    m.spacing = 0.1;
    m.computedPrecision = "double";
    m.provenance = Provenance::Synthetic;
    m.declareUnknown("uncertainty", "constructed values");
    return m;
}

// The rotation field v = (-y, x, 0) (times `k`) on an n x n grid over [-1, 1]^2.
FieldDataset rotation(int n, double k = 1.0)
{
    StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.nu = g.nv = n;
    FieldDataset d;
    d.name = "rotation";
    d.metadata = metadata("velocity", "m/s");
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    d.layout = ComponentLayout::vector();
    std::vector<double> x, y, z;
    for (std::size_t i = 0; i < g.pointCount(); ++i) {
        const Vec3 p = d.geometry->position(i);
        x.push_back(-k * p.y());
        y.push_back(k * p.x());
        z.push_back(0.0);
    }
    d.frames.push_back({0.0, {ValueView::own(x), ValueView::own(y), ValueView::own(z)}});
    return d;
}

}  // namespace

TEST(VisualizationVectors, GlyphsPointAlongTheFieldAndAreAsLongAsTheStatedScale)
{
    const FieldDataset d = rotation(11, 3.0);
    GlyphOptions o;
    o.scale = 0.05;  // m per (m/s)
    auto set = vectorGlyphs(d, 0, o);
    ASSERT_TRUE(set) << set.message();
    // 121 samples, the centre one is zero: left out and counted.
    EXPECT_EQ(set.value().glyphs.size(), 120u);
    EXPECT_EQ(set.value().leftOut, 1u);
    for (const Glyph& g : set.value().glyphs) {
        const Vec3 v(-3.0 * g.base.y(), 3.0 * g.base.x(), 0.0);
        EXPECT_NEAR((g.direction - v.normalized()).norm(), 0.0, 1e-12);
        EXPECT_NEAR(g.magnitude, v.norm(), 1e-12);
        EXPECT_NEAR(g.length, 0.05 * v.norm(), 1e-12);
        EXPECT_NEAR(g.colorValue, v.norm(), 1e-12);
    }
    EXPECT_DOUBLE_EQ(set.value().scale, 0.05);
    EXPECT_NE(set.value().notes.front().find("a glyph 1 m long is 20 m/s"), std::string::npos);
    // The automatic scale makes the largest glyph as long as the spacing (0.2 m).
    auto automatic = vectorGlyphs(d, 0, {});
    ASSERT_TRUE(automatic);
    double longest = 0.0;
    for (const Glyph& g : automatic.value().glyphs)
        longest = std::max(longest, g.length);
    EXPECT_NEAR(longest, 0.2, 1e-12);
    EXPECT_NEAR(automatic.value().largest, 3.0 * std::sqrt(2.0), 1e-12);
}

TEST(VisualizationVectors, SamplingByStrideOrResamplingReadsTheDataByItsInterpolation)
{
    const FieldDataset d = rotation(21);
    GlyphOptions strided;
    strided.stride = 4;  // samples 0, 4, ... 20 along each axis: 6 x 6
    auto s = vectorGlyphs(d, 0, strided);
    ASSERT_TRUE(s);
    EXPECT_EQ(s.value().glyphs.size() + s.value().leftOut, 36u);
    EXPECT_NEAR(s.value().spacing, 0.4, 1e-12);
    // Resampled at points between the samples: the linear field is read exactly.
    StructuredGrid at;
    at.origin = Vec3(-0.83, -0.71, 0);
    at.axisU = Vec3(1.5, 0, 0);
    at.axisV = Vec3(0, 1.3, 0);
    at.nu = 4;
    at.nv = 3;
    GlyphOptions resampled;
    resampled.resample = at;
    resampled.scale = 1.0;
    auto r = vectorGlyphs(d, 0, resampled);
    ASSERT_TRUE(r) << r.message();
    ASSERT_EQ(r.value().glyphs.size(), 12u);
    for (const Glyph& g : r.value().glyphs) {
        EXPECT_NEAR(g.length, std::hypot(g.base.x(), g.base.y()), 1e-12);
        EXPECT_NEAR(g.direction.dot(Vec3(-g.base.y(), g.base.x(), 0).normalized()), 1.0, 1e-12);
    }
    // Points outside the data are left out, not extrapolated.
    at.origin = Vec3(0.5, 0.5, 0);
    resampled.resample = at;
    auto outside = vectorGlyphs(d, 0, resampled);
    ASSERT_TRUE(outside);
    EXPECT_GT(outside.value().leftOut, 0u);
    for (const Glyph& g : outside.value().glyphs)
        EXPECT_LE(g.base.cwiseAbs().maxCoeff(), 1.0 + 1e-12);
}

TEST(VisualizationVectors, MaskedNormalizedAndDirectionOnlyGlyphsSayWhatTheyAre)
{
    FieldDataset d = rotation(5);
    std::vector<std::uint8_t> mask(25, 0);
    mask[0] = mask[24] = 1;
    d.mask = Mask{ValueView::own(mask), false, "inside a source"};
    GlyphOptions normalized;
    normalized.normalize = true;
    normalized.scale = 0.3;
    auto n = vectorGlyphs(d, 0, normalized);
    ASSERT_TRUE(n);
    EXPECT_EQ(n.value().leftOut, 3u);  // two masked, the zero centre
    double longest = 0.0;
    for (const Glyph& g : n.value().glyphs)
        longest = std::max(longest, g.length);
    EXPECT_NEAR(longest, 0.3, 1e-12);
    bool said = false;
    for (const std::string& note : n.value().notes)
        said = said || note.find("normalized by the largest magnitude") != std::string::npos;
    EXPECT_TRUE(said);
    GlyphOptions fixed;
    fixed.length = GlyphLength::Fixed;
    fixed.fixedLength = 0.1;
    fixed.minimumMagnitude = 0.6;
    auto f = vectorGlyphs(d, 0, fixed);
    ASSERT_TRUE(f);
    for (const Glyph& g : f.value().glyphs) {
        EXPECT_DOUBLE_EQ(g.length, 0.1);
        EXPECT_GE(g.magnitude, 0.6);
    }
    EXPECT_NE(f.value().notes.front().find("direction only"), std::string::npos);
}

TEST(VisualizationVectors, PrincipalDirectionsAreAxesAndPhasorsNeedAnInstant)
{
    // A uniaxial stress along (1, 1, 0) / sqrt 2: its first principal direction, drawn as an axis.
    auto points = std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{{0, 0, 0}, {1, 0, 0}});
    FieldDataset s;
    s.name = "stress";
    s.metadata = metadata("stress", "Pa");
    s.metadata.interpolation = Interpolation::Nearest;
    s.geometry = std::make_shared<const Geometry>(Geometry::ofPoints(points));
    s.layout = ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"});
    FieldFrame frame;
    for (double v : {50.0, 50.0, 0.0, 50.0, 0.0, 0.0})
        frame.components.push_back(ValueView::own(std::vector<double>{v, v}));
    s.frames.push_back(frame);
    auto direction = principalDirection(s, 0);
    ASSERT_TRUE(direction) << direction.message();
    EXPECT_FALSE(vectorGlyphs(direction.value(), 0, {}));  // an arrow would claim a sign
    GlyphOptions axes;
    axes.shape = GlyphShape::Axis;
    axes.scale = 0.5;
    auto a = vectorGlyphs(direction.value(), 0, axes);
    ASSERT_TRUE(a) << a.message();
    ASSERT_EQ(a.value().glyphs.size(), 2u);
    EXPECT_NEAR(std::abs(a.value().glyphs[0].direction.dot(Vec3(1, 1, 0).normalized())), 1.0, 1e-12);
    EXPECT_DOUBLE_EQ(a.value().glyphs[0].length, 0.5);

    // A harmonic E field: refused as phasors, drawn at a chosen instant.
    FieldDataset e;
    e.name = "E";
    e.metadata = metadata("electric_field", "V/m");
    e.metadata.interpolation = Interpolation::Nearest;
    e.metadata.time = {TimeKind::Harmonic, 1e9, "e^{+j omega t}", "peak", "", ""};
    e.geometry = std::make_shared<const Geometry>(Geometry::ofPoints(points));
    e.layout = ComponentLayout::vector();
    e.complex = true;
    e.frames.push_back({0.0,
                        {ValueView::own(std::vector<std::complex<double>>{{1, 0}, {1, 0}}), ValueView::own(std::vector<std::complex<double>>{{0, -1}, {0, -1}}),
                         ValueView::own(std::vector<std::complex<double>>{{0, 0}, {0, 0}})}});
    auto refused = vectorGlyphs(e, 0, {});
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("instant"), std::string::npos);
    auto quarter = instantaneous(e, kPi / 2);
    ASSERT_TRUE(quarter);
    auto g = vectorGlyphs(quarter.value(), 0, {});
    ASSERT_TRUE(g) << g.message();
    EXPECT_NEAR((g.value().glyphs[0].direction - Vec3(0, 1, 0)).norm(), 0.0, 1e-9);  // Re{(1, -j) j} = (0, 1)
}

TEST(VisualizationVectors, GlyphsCanBeColouredByAnotherQuantity)
{
    const FieldDataset v = rotation(5);
    auto temperature = std::make_shared<FieldDataset>();
    temperature->name = "temperature";
    temperature->metadata = metadata("temperature", "K");
    temperature->geometry = v.geometry;
    std::vector<double> t;
    for (std::size_t i = 0; i < v.tupleCount(); ++i)
        t.push_back(300.0 + 10.0 * v.geometry->position(i).x());
    temperature->frames.push_back({0.0, {ValueView::own(t)}});
    GlyphOptions o;
    o.color = GlyphColor::Dataset;
    o.colorDataset = temperature;
    auto set = vectorGlyphs(v, 0, o);
    ASSERT_TRUE(set) << set.message();
    EXPECT_EQ(set.value().colorUnit, "K");
    for (const Glyph& g : set.value().glyphs)
        EXPECT_NEAR(g.colorValue, 300.0 + 10.0 * g.base.x(), 1e-12);
    // A colour dataset that is not a real scalar is refused.
    o.colorDataset = std::make_shared<FieldDataset>(v);
    EXPECT_FALSE(vectorGlyphs(v, 0, o));
}
