// Scalar-field visualization (REQ-CHAT-20261128-013, RES-VIS-013..017, ADR-000253): colour maps
// and their perceptual properties, colour scales (linear, logarithmic, symmetric, bands,
// thresholds, cyclic wrapping), automatic ranges, ticks and legends, contour lines and filled
// contours against closed forms (straight level lines of a linear field, the circle of r^2, band
// areas of a linear field, the saddle resolved by the bilinear centre), and density maps against
// hand counts.
#include "visualization/ColorMap.h"
#include "visualization/Contours.h"
#include "visualization/DensityMap.h"
#include "visualization/DerivedQuantities.h"

#include <gtest/gtest.h>

#include <cmath>
#include <set>

using namespace resonant;
using namespace resonant::visualization;

namespace {

Metadata metadata(const std::string& id, const std::string& unit, Interpolation interpolation = Interpolation::Linear)
{
    Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {id, id, unit};
    m.spacing = 0.1;
    m.computedPrecision = "double";
    m.provenance = Provenance::Synthetic;
    m.interpolation = interpolation;
    m.declareUnknown("uncertainty", "constructed values");
    return m;
}

// f(x, y) on an n x n grid over [x0, x0 + size] x [y0, y0 + size] in the XY plane.
template <typename F>
FieldDataset planeField(int n, double size, F&& f, const std::string& unit = "Pa", double x0 = 0.0, double y0 = 0.0)
{
    StructuredGrid g;
    g.origin = Vec3(x0, y0, 0);
    g.axisU = Vec3(size, 0, 0);
    g.axisV = Vec3(0, size, 0);
    g.axisW = Vec3::Zero();
    g.nu = g.nv = n;
    FieldDataset d;
    d.name = "plane";
    d.metadata = metadata("pressure", unit);
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    std::vector<double> v;
    for (std::size_t i = 0; i < g.pointCount(); ++i) {
        const Vec3 p = d.geometry->position(i);
        v.push_back(f(p.x(), p.y()));
    }
    d.frames.push_back({0.0, {ValueView::own(v)}});
    return d;
}

double totalLength(const ContourLine& line)
{
    double l = 0.0;
    for (const auto& s : line.segments)
        l += (s[1] - s[0]).norm();
    return l;
}

}  // namespace

// --- colour maps ---------------------------------------------------------------------------------

TEST(VisualizationScalar, BuiltInMapsAreValidAndSayWhatTheyAreFor)
{
    std::set<std::string> kinds;
    for (const ColorMap& m : builtInColorMaps()) {
        EXPECT_TRUE(m.validate()) << m.id << ": " << m.validate().message();
        EXPECT_FALSE(m.description.empty()) << m.id;
        kinds.insert(std::string(toString(m.kind)));
        if (m.kind == ColorMapKind::Cyclic) {
            EXPECT_EQ(m.at(0.0), m.at(1.0)) << m.id;
            EXPECT_EQ(m.at(0.25), m.at(1.25)) << m.id;  // wraps, does not clamp
        }
    }
    EXPECT_EQ(kinds, (std::set<std::string>{"sequential", "diverging", "cyclic", "qualitative"}));
    // Viridis is the render layers' palette: linear between its tenths.
    const ColorMap& v = *findColorMap("viridis");
    const Rgb mid = v.at(0.05);
    EXPECT_NEAR(mid.r, 0.5 * (0.267 + 0.283), 1e-12);
    EXPECT_NEAR(mid.b, 0.5 * (0.329 + 0.458), 1e-12);
    EXPECT_EQ(v.at(-3.0), v.at(0.0));  // a sequential map clamps
}

TEST(VisualizationScalar, ThePerceptualMapsHaveThePropertiesTheyClaim)
{
    // OKLab: white is L = 1 with no chroma, black L = 0 (Ottosson's definition), and the conversion inverts.
    const Oklab white = toOklab({1, 1, 1}), black = toOklab({0, 0, 0});
    EXPECT_NEAR(white.l, 1.0, 1e-4);
    EXPECT_NEAR(std::hypot(white.a, white.b), 0.0, 1e-4);
    EXPECT_NEAR(black.l, 0.0, 1e-9);
    for (const Rgb c : {Rgb{0.2, 0.5, 0.7}, Rgb{0.9, 0.1, 0.3}, Rgb{0.4, 0.4, 0.05}}) {
        const Rgb back = fromOklab(toOklab(c));
        EXPECT_NEAR(back.r, c.r, 1e-6);
        EXPECT_NEAR(back.g, c.g, 1e-6);
        EXPECT_NEAR(back.b, c.b, 1e-6);
    }
    // The phase circle is isoluminant and its hue advances in equal steps.
    const ColorMap& phase = *findColorMap("phase-circle");
    double previous = std::atan2(toOklab(phase.stops[0].color).b, toOklab(phase.stops[0].color).a);
    for (std::size_t i = 0; i < phase.stops.size(); ++i) {
        const Oklab c = toOklab(phase.stops[i].color);
        EXPECT_NEAR(c.l, 0.72, 0.005) << i;  // inside the sRGB gamut: nothing clipped
        EXPECT_NEAR(std::hypot(c.a, c.b), 0.11, 0.005) << i;
        if (i > 0) {
            const double h = std::atan2(c.b, c.a);
            EXPECT_NEAR(wrapPhase(h - previous), 10.0 * kPi / 180.0, 1e-3) << i;
            previous = h;
        }
    }
    // Grey rises in lightness only; blue-orange is symmetric in lightness about its white centre.
    const ColorMap& gray = *findColorMap("gray");
    for (std::size_t i = 1; i < gray.stops.size(); ++i)
        EXPECT_NEAR(toOklab(gray.stops[i].color).l - toOklab(gray.stops[i - 1].color).l, 0.08, 1e-4);
    const ColorMap& bo = *findColorMap("blue-orange");
    for (double t : {0.0, 0.1, 0.25, 0.4}) {
        EXPECT_NEAR(toOklab(bo.at(t)).l, toOklab(bo.at(1.0 - t)).l, 0.01) << t;
        EXPECT_LT(toOklab(bo.at(t)).l, toOklab(bo.at(t + 0.05)).l) << t;
    }
}

TEST(VisualizationScalar, CustomMapsRoundTripAndBadDefinitionsAreRefused)
{
    const nlohmann::json ok = {{"id", "my-ramp"}, {"kind", "sequential"}, {"stops", {{0, 0, 0, 0}, {0.3, 0.2, 0.4, 0.6}, {1, 1, 1, 1}}}};
    auto m = colorMapFromJson(ok);
    ASSERT_TRUE(m) << m.message();
    EXPECT_NEAR(m.value().at(0.15).g, 0.2, 1e-12);
    auto back = colorMapFromJson(toJson(m.value()));
    ASSERT_TRUE(back);
    EXPECT_EQ(back.value().stops.size(), 3u);
    nlohmann::json bad = ok;
    bad["stops"] = {{0, 0, 0, 0}, {0.6, 0, 0, 0}, {0.5, 0, 0, 0}, {1, 1, 1, 1}};
    EXPECT_FALSE(colorMapFromJson(bad));  // not increasing
    bad = ok;
    bad["kind"] = "cyclic";
    EXPECT_FALSE(colorMapFromJson(bad));  // ends in another colour than it starts
    bad = ok;
    bad["stops"] = {{0, 0, 0, 0}, {1, 1.5, 1, 1}};
    EXPECT_FALSE(colorMapFromJson(bad));
    bad = ok;
    bad["id"] = "viridis";
    EXPECT_FALSE(colorMapFromJson(bad));  // a built-in's id
    bad = ok;
    bad["kind"] = "rainbow";
    EXPECT_FALSE(colorMapFromJson(bad));
}

// --- scales ---------------------------------------------------------------------------------------

TEST(VisualizationScalar, ScalesNormalizeLinearlyLogarithmicallyAndSymmetrically)
{
    const ColorMap& viridis = *findColorMap("viridis");
    ColorScale s;
    s.automaticRange = false;
    s.minimum = 2.0;
    s.maximum = 10.0;
    EXPECT_DOUBLE_EQ(*normalized(s, viridis, 2.0), 0.0);
    EXPECT_DOUBLE_EQ(*normalized(s, viridis, 6.0), 0.5);
    EXPECT_DOUBLE_EQ(*normalized(s, viridis, 40.0), 1.0);  // clamped, the legend says so
    s.scaling = Scaling::Logarithmic;
    s.minimum = 1e-3;
    s.maximum = 10.0;
    EXPECT_NEAR(*normalized(s, viridis, 0.1), 0.5, 1e-12);  // the geometric mean
    EXPECT_FALSE(normalized(s, viridis, 0.0));
    EXPECT_FALSE(normalized(s, viridis, -1.0));
    s.scaling = Scaling::Linear;
    s.minimum = 0.0;
    s.maximum = 1.0;
    s.below = 0.2;
    s.above = 0.9;
    EXPECT_FALSE(normalized(s, viridis, 0.1));
    EXPECT_FALSE(normalized(s, viridis, 0.95));
    EXPECT_TRUE(normalized(s, viridis, 0.5));
    s.below.reset();
    s.above.reset();
    s.bands = 4;
    for (double v : {0.0, 0.1, 0.3, 0.6, 0.99, 1.0})
        EXPECT_NEAR(*normalized(s, viridis, v), (std::min(std::floor(v * 4), 3.0) + 0.5) / 4, 1e-12) << v;
    s.bands = 0;
    EXPECT_FALSE(normalized(s, viridis, std::nan("")));
    // A cyclic map wraps: a phase of 3 pi / 2 on [-pi, pi] is the colour of -pi / 2.
    const ColorMap& circle = *findColorMap("phase-circle");
    ColorScale p;
    p.colorMap = circle.id;
    p.automaticRange = false;
    p.minimum = -kPi;
    p.maximum = kPi;
    EXPECT_NEAR(*normalized(p, circle, 1.5 * kPi), 1.25, 1e-12);
    EXPECT_EQ(circle.at(*normalized(p, circle, 1.5 * kPi)), circle.at(*normalized(p, circle, -0.5 * kPi)));
    // Invalid scales are refused.
    ColorScale wrong;
    wrong.automaticRange = false;
    wrong.minimum = 1.0;
    wrong.maximum = 1.0;
    EXPECT_FALSE(wrong.validate());
    wrong.maximum = 2.0;
    wrong.bands = 1;
    EXPECT_FALSE(wrong.validate());
    wrong.bands = 0;
    wrong.opacity = 1.5;
    EXPECT_FALSE(wrong.validate());
    wrong.opacity = 1.0;
    wrong.scaling = Scaling::Logarithmic;
    wrong.minimum = 0.0;
    EXPECT_FALSE(wrong.validate());
}

TEST(VisualizationScalar, AutomaticRangesReadOnlyValidValues)
{
    FieldDataset d = planeField(3, 1.0, [](double x, double y) { return 10.0 * x - 4.0 * y; });
    std::vector<std::uint8_t> mask(9, 0);
    mask[8] = 1;  // the largest value (x = 1, y = 1: 6) and ...
    d.mask = Mask{ValueView::own(mask), false, "inside a source"};
    auto r = resolve(ColorScale{}, d);
    ASSERT_TRUE(r) << r.message();
    EXPECT_DOUBLE_EQ(r.value().minimum, -4.0);
    EXPECT_DOUBLE_EQ(r.value().maximum, 10.0);  // x = 1, y = 0; the masked 6 does not count either way
    ColorScale symmetric;
    symmetric.scaling = Scaling::Symmetric;
    auto s = resolve(symmetric, d);
    ASSERT_TRUE(s);
    EXPECT_DOUBLE_EQ(s.value().minimum, -10.0);
    EXPECT_DOUBLE_EQ(s.value().maximum, 10.0);
    ColorScale log;
    log.scaling = Scaling::Logarithmic;
    auto l = resolve(log, d);
    ASSERT_TRUE(l);
    EXPECT_DOUBLE_EQ(l.value().minimum, 1.0);  // the smallest positive value (x = 0.5, y = 1)
    // A vector or a complex dataset is refused: a scale maps a real scalar.
    FieldDataset c = d;
    c.complex = true;
    c.frames[0].components[0] = ValueView::own(std::vector<std::complex<double>>(9));
    c.metadata.time = {TimeKind::Harmonic, 1.0, "e^{+j omega t}", "peak", "", ""};
    EXPECT_FALSE(resolve(ColorScale{}, c));
}

TEST(VisualizationScalar, TicksAreNiceAndWrittenWithTheirStep)
{
    EXPECT_EQ(niceTicks(0.0, 1.0, 5), (std::vector<double>{0.0, 0.2, 0.4, 0.6000000000000001, 0.8, 1.0}));
    EXPECT_EQ(niceTicks(-3.7, 12.2, 5), (std::vector<double>{0.0, 5.0, 10.0}));
    const auto decades = niceTicks(1e-3, 1e2, 5, Scaling::Logarithmic);
    ASSERT_EQ(decades.size(), 6u);
    EXPECT_NEAR(decades.front(), 1e-3, 1e-15);
    EXPECT_NEAR(decades.back(), 100.0, 1e-12);
    const auto fine = niceTicks(2.0, 30.0, 5, Scaling::Logarithmic);
    EXPECT_EQ(fine.size(), 4u);  // 2, 5, 10, 20
    EXPECT_EQ(formatTick(0.25, 0.25), "0.25");
    EXPECT_EQ(formatTick(2.5, 2.5), "2.5");
    EXPECT_EQ(formatTick(1500.0, 500.0), "1500");
    EXPECT_EQ(formatTick(0.0, 0.1), "0.0");
    EXPECT_EQ(formatTick(1.5e6, 5e5), "1.5e+06");
}

TEST(VisualizationScalar, LegendsStateQuantityUnitRangeTicksAndWhatChangesTheReading)
{
    FieldDataset d = planeField(5, 1.0, [](double x, double) { return 100.0 * x; });
    std::vector<std::uint8_t> mask(25, 0);
    mask[3] = 1;
    d.mask = Mask{ValueView::own(mask), false, "inside a source"};
    auto level = decibels(d, 1.0, LevelKind::RootPower);
    ASSERT_TRUE(level);
    ColorScale s;
    s.below = 10.0;
    s.bands = 5;
    auto r = resolve(s, level.value());
    ASSERT_TRUE(r) << r.message();
    const Legend l = makeLegend(r.value(), *findColorMap("viridis"), level.value());
    EXPECT_EQ(l.unit, "dB");
    EXPECT_NE(l.title.find("level"), std::string::npos);
    EXPECT_EQ(l.colors.size(), 5u);
    ASSERT_FALSE(l.ticks.empty());
    ColorScale plain = r.value();
    plain.bands = 0;
    plain.below.reset();
    for (const LegendTick& t : l.ticks) {
        EXPECT_GE(t.value, l.minimum);
        EXPECT_LE(t.value, l.maximum);
        EXPECT_NEAR(t.position, *normalized(plain, *findColorMap("viridis"), t.value), 1e-12);
        EXPECT_FALSE(t.label.empty());
    }
    const auto has = [&](const std::string& text) {
        for (const std::string& n : l.notes)
            if (n.find(text) != std::string::npos)
                return true;
        return false;
    };
    EXPECT_TRUE(has("below 10 dB are not drawn"));
    EXPECT_TRUE(has("inside a source"));
    EXPECT_TRUE(has("zero amplitude"));  // the level's own mask: zero has no level
    EXPECT_TRUE(has("5 discrete bands"));
    EXPECT_TRUE(has("derived: level 20 log10"));

    // Categories: one colour and name each.
    FieldDataset m = planeField(2, 1.0, [](double x, double) { return x > 0.5 ? 1.0 : 0.0; }, "1");
    m.metadata.interpolation = Interpolation::Nearest;
    m.categories = {"air", "steel"};
    const ColorMap& categories = defaultColorMap(m);
    EXPECT_EQ(categories.kind, ColorMapKind::Qualitative);
    const Legend ml = makeLegend(resolve(ColorScale{}, m).value(), categories, m);
    EXPECT_EQ(ml.categories, m.categories);
    EXPECT_EQ(ml.colors[1], categories.stops[1].color);
    // A phase reads with a cyclic map, a signed field with a diverging one.
    auto signedField = planeField(3, 1.0, [](double x, double) { return x - 0.5; });
    EXPECT_EQ(defaultColorMap(signedField).kind, ColorMapKind::Diverging);
}

// --- contours ------------------------------------------------------------------------------------

TEST(VisualizationScalar, TheContoursOfALinearFieldAreItsExactLevelLines)
{
    const auto f = [](double x, double y) { return x + 2.0 * y; };
    const FieldDataset d = planeField(11, 1.0, f);
    auto set = contourLines(d, 0, {1.0, 0.5, 1.0});  // repeated and unsorted levels are cleaned
    ASSERT_TRUE(set) << set.message();
    ASSERT_EQ(set.value().lines.size(), 2u);
    for (const ContourLine& line : set.value().lines) {
        ASSERT_FALSE(line.segments.empty());
        for (const auto& s : line.segments)
            for (const Vec3& p : s)
                EXPECT_NEAR(f(p.x(), p.y()), line.level, 1e-12);
        // Inside the unit square x + 2y = L runs from (L, 0) to (0, L/2) for L <= 1: length sqrt(L^2 + L^2/4).
        EXPECT_NEAR(totalLength(line), std::sqrt(1.25) * line.level, 1e-12);
        EXPECT_FALSE(line.labelAnchors.empty());
        EXPECT_NE(line.label.find("Pa"), std::string::npos);
    }
    // Automatic levels: nice values strictly inside the range.
    EXPECT_EQ(automaticLevels(0.0, 10.0, 4), (std::vector<double>{2.0, 4.0, 6.0, 8.0}));
}

TEST(VisualizationScalar, ACircleIsContouredToSecondOrderAndASaddleByTheCentreValue)
{
    const double h = 2.0 / 80;
    const FieldDataset d = planeField(81, 2.0, [](double x, double y) { return x * x + y * y; }, "Pa", -1.0, -1.0);
    auto set = contourLines(d, 0, {0.36});
    ASSERT_TRUE(set);
    const ContourLine& circle = set.value().lines.front();
    double worst = 0.0;
    for (const auto& s : circle.segments)
        for (const Vec3& p : s)
            worst = std::max(worst, std::abs(p.head<2>().norm() - 0.6));
    EXPECT_LT(worst, h * h);  // the linear crossing of a quadratic along an edge
    EXPECT_NEAR(totalLength(circle), 2.0 * kPi * 0.6, 2e-3);
    // Labels at least the stated spacing apart.
    auto labelled = contourLines(d, 0, {0.36}, 0.5);
    for (std::size_t i = 0; i < labelled.value().lines[0].labelAnchors.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            EXPECT_GE((labelled.value().lines[0].labelAnchors[i] - labelled.value().lines[0].labelAnchors[j]).norm(), 0.5);

    // A saddle cell: corners 1, 0, 1, 0 around it. At level 0.4 the centre (0.5) is above, so the two
    // high corners connect through the middle and the low corners (1 and 3) are cut off on their own.
    StructuredGrid g;
    g.axisU = Vec3(1, 0, 0);
    g.axisV = Vec3(0, 1, 0);
    g.nu = g.nv = 2;
    FieldDataset s;
    s.name = "saddle";
    s.metadata = metadata("pressure", "Pa");
    s.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    s.frames.push_back({0.0, {ValueView::own(std::vector<double>{1.0, 0.0, 0.0, 1.0})}});  // (0,0)=1, (1,0)=0, (0,1)=0, (1,1)=1
    auto low = contourLines(s, 0, {0.4});
    ASSERT_TRUE(low);
    ASSERT_EQ(low.value().lines[0].segments.size(), 2u);
    for (const auto& seg : low.value().lines[0].segments) {
        const Vec3 mid = 0.5 * (seg[0] + seg[1]);
        const double toLowCorner = std::min((mid - Vec3(1, 0, 0)).norm(), (mid - Vec3(0, 1, 0)).norm());
        const double toHighCorner = std::min((mid - Vec3(0, 0, 0)).norm(), (mid - Vec3(1, 1, 0)).norm());
        EXPECT_LT(toLowCorner, toHighCorner);
    }
    // At level 0.6 the centre is below: the high corners are cut off.
    auto high = contourLines(s, 0, {0.6});
    for (const auto& seg : high.value().lines[0].segments) {
        const Vec3 mid = 0.5 * (seg[0] + seg[1]);
        EXPECT_LT(std::min((mid - Vec3(0, 0, 0)).norm(), (mid - Vec3(1, 1, 0)).norm()),
                  std::min((mid - Vec3(1, 0, 0)).norm(), (mid - Vec3(0, 1, 0)).norm()));
    }
}

TEST(VisualizationScalar, FilledBandsPartitionTheDomainWithTheExactAreasOfALinearField)
{
    const FieldDataset d = planeField(9, 1.0, [](double x, double) { return x; });
    auto set = filledContours(d, 0, {0.25, 0.5});
    ASSERT_TRUE(set) << set.message();
    ASSERT_EQ(set.value().bands.size(), 3u);
    EXPECT_NEAR(set.value().bands[0].area, 0.25, 1e-12);
    EXPECT_NEAR(set.value().bands[1].area, 0.25, 1e-12);
    EXPECT_NEAR(set.value().bands[2].area, 0.5, 1e-12);
    EXPECT_TRUE(std::isinf(set.value().bands[0].lower));
    // The same on a triangle mesh of the unit square.
    CellMesh mesh;
    mesh.points = std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}});
    mesh.addCell(CellType::Triangle, {0, 1, 2});
    mesh.addCell(CellType::Triangle, {0, 2, 3});
    FieldDataset t;
    t.name = "triangles";
    t.metadata = metadata("pressure", "Pa");
    t.geometry = std::make_shared<const Geometry>(Geometry::ofMesh(mesh));
    t.frames.push_back({0.0, {ValueView::own(std::vector<double>{0.0, 1.0, 1.0, 0.0})}});
    auto tb = filledContours(t, 0, {0.25, 0.5});
    ASSERT_TRUE(tb) << tb.message();
    EXPECT_NEAR(tb.value().bands[1].area, 0.25, 1e-12);
    EXPECT_NEAR(tb.value().bands[0].area + tb.value().bands[1].area + tb.value().bands[2].area, 1.0, 1e-12);
}

TEST(VisualizationScalar, ContoursSkipMaskedCellsAndRefuseWhatHasNoLevelLines)
{
    FieldDataset d = planeField(5, 1.0, [](double x, double) { return x; });
    std::vector<std::uint8_t> mask(25, 0);
    mask[12] = 1;  // the centre sample: the four cells around it
    d.mask = Mask{ValueView::own(mask), false, "inside a source"};
    auto set = contourLines(d, 0, {0.3});
    ASSERT_TRUE(set);
    EXPECT_EQ(set.value().skippedCells, 4u);
    EXPECT_FALSE(set.value().notes.empty());
    // Cell-constant values, complex values and volumes are refused with the reason.
    FieldDataset cells = planeField(3, 1.0, [](double, double) { return 0.0; });
    cells.association = Association::Cell;
    cells.metadata.interpolation = Interpolation::CellConstant;
    cells.frames[0].components[0] = ValueView::own(std::vector<double>(4, 1.0));
    auto refused = contourLines(cells, 0, {0.5});
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("discrete colours"), std::string::npos);
    StructuredGrid box;
    box.axisW = Vec3(0, 0, 1);
    box.nu = box.nv = box.nw = 2;
    FieldDataset volume;
    volume.name = "volume";
    volume.metadata = metadata("pressure", "Pa");
    volume.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(box));
    volume.frames.push_back({0.0, {ValueView::own(std::vector<double>(8, 0.0))}});
    auto iso = contourLines(volume, 0, {0.5});
    ASSERT_FALSE(iso);
    EXPECT_NE(iso.message().find("isosurface"), std::string::npos);
}

// --- density maps --------------------------------------------------------------------------------

TEST(VisualizationScalar, DensityMapsCountParticlesPerCellAndSayWhatTheyLeftOut)
{
    ParticleDataset p;
    p.id = "cloud";
    p.name = "cloud";
    p.metadata = metadata("position", "m", Interpolation::None);
    p.metadata.time.kind = TimeKind::Static;
    const std::vector<Vec3> at = {{0.1, 0.1, 0.1}, {0.2, 0.3, 0.4}, {0.4, 0.4, 0.1}, {0.9, 0.9, 0.9}, {1.5, 0.5, 0.5}};
    ParticleFrame f;
    f.count = at.size();
    for (int k = 0; k < 3; ++k) {
        std::vector<double> c;
        for (const Vec3& x : at)
            c.push_back(x(k));
        f.position[static_cast<std::size_t>(k)] = ValueView::own(c);
    }
    p.frames.push_back(f);
    ParticleAttribute mass;
    mass.quantity = {"mass", "mass", "kg"};
    mass.frames.push_back({ValueView::own(std::vector<double>{1, 2, 3, 4, 5})});
    p.attributes.push_back(mass);
    ASSERT_TRUE(p.validate()) << p.validate().message();
    StructuredGrid bins;
    bins.axisU = Vec3(1, 0, 0);
    bins.axisV = Vec3(0, 1, 0);
    bins.axisW = Vec3(0, 0, 1);
    bins.nu = bins.nv = bins.nw = 3;  // 2 x 2 x 2 cells of 0.5 m: 0.125 m^3
    auto n = particleDensity(p, 0, bins);
    ASSERT_TRUE(n) << n.message();
    EXPECT_EQ(n.value().association, Association::Cell);
    EXPECT_EQ(n.value().metadata.interpolation, Interpolation::CellConstant);
    EXPECT_EQ(n.value().metadata.quantity.unit, "1/m^3");
    EXPECT_DOUBLE_EQ(n.value().real(0, 0), 3.0 / 0.125);
    EXPECT_DOUBLE_EQ(n.value().real(0, 7), 1.0 / 0.125);
    double total = 0.0;
    for (std::size_t c = 0; c < 8; ++c)
        total += n.value().real(0, c) * 0.125;
    EXPECT_DOUBLE_EQ(total, 4.0);  // the particle outside is not pushed into an edge cell
    bool reported = false;
    for (const std::string& a : n.value().metadata.assumptions)
        reported = reported || a.find("1 particle(s) outside") != std::string::npos;
    EXPECT_TRUE(reported);
    auto rho = particleDensity(p, 0, bins, {"mass", 0.0});
    ASSERT_TRUE(rho) << rho.message();
    EXPECT_EQ(rho.value().metadata.quantity.unit, "kg/m^3");
    EXPECT_DOUBLE_EQ(rho.value().real(0, 0), (1 + 2 + 3) / 0.125);
    // A plane: a column density (all particles inside the square projected) or a slab.
    StructuredGrid plane;
    plane.axisU = Vec3(1, 0, 0);
    plane.axisV = Vec3(0, 1, 0);
    plane.nu = plane.nv = 2;  // one 1 m^2 cell
    auto column = particleDensity(p, 0, plane);
    ASSERT_TRUE(column);
    EXPECT_EQ(column.value().metadata.quantity.unit, "1/m^2");
    EXPECT_DOUBLE_EQ(column.value().real(0, 0), 4.0);
    auto slab = particleDensity(p, 0, plane, {"", 0.25});
    ASSERT_TRUE(slab);
    EXPECT_DOUBLE_EQ(slab.value().real(0, 0), 2.0 / 0.25);  // z = 0.1 twice within 0.125 of the plane
    EXPECT_FALSE(particleDensity(p, 0, bins, {"charge", 0.0}));
}
