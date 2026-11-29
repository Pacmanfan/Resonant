// The scalar-field render layer and the colour legend (REQ-CHAT-20261128-013, RES-VIS-015,
// RES-VIS-018) through the real OpenGL 4.5 Core pipeline: the colour at a world point is the
// colour map's colour of the value there (values are interpolated, not colours), thresholds
// and masks leave the background, bands give one colour each, cell values stay sharp at the
// cell boundary, quadrilaterals interpolate bilinearly, opacity blends, a scale change uploads
// only the colour table and a new frame only the values; the legend draws the legend's colours.
#include "ColorLegendWidget.h"
#include "render/Renderer.h"
#include "render/ScalarFieldLayer.h"

#include "visualization/ColorMap.h"
#include "visualization/Contours.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>

#include <gtest/gtest.h>

#include <cmath>
#include <set>

using namespace resonant;
namespace vis = resonant::visualization;

namespace {

vis::Metadata metadata(vis::Interpolation interpolation = vis::Interpolation::Linear)
{
    vis::Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {"pressure", "pressure", "Pa"};
    m.spacing = 0.1;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Synthetic;
    m.interpolation = interpolation;
    m.declareUnknown("uncertainty", "constructed values");
    return m;
}

// f(x, y) on an n x n grid over [-1, 1]^2 in the plane z = 0.
template <typename F>
std::shared_ptr<vis::FieldDataset> plane(int n, F&& f, vis::Interpolation interpolation = vis::Interpolation::Linear)
{
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.axisW = Vec3::Zero();
    g.nu = g.nv = n;
    auto d = std::make_shared<vis::FieldDataset>();
    d->name = "plane";
    d->metadata = metadata(interpolation);
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    std::vector<double> v;
    for (std::size_t i = 0; i < g.pointCount(); ++i) {
        const Vec3 p = d->geometry->position(i);
        v.push_back(f(p.x(), p.y()));
    }
    d->frames.push_back({0.0, {vis::ValueView::own(v)}});
    return d;
}

vis::ColorScale fixed(double lo, double hi, const std::string& map = "viridis")
{
    vis::ColorScale s;
    s.colorMap = map;
    s.automaticRange = false;
    s.minimum = lo;
    s.maximum = hi;
    return s;
}

class ScalarFieldRender : public ::testing::Test {
protected:
    void SetUp() override
    {
        context_.setFormat(render::requiredSurfaceFormat());
        ASSERT_TRUE(context_.create()) << "could not create an OpenGL context";
        surface_.setFormat(context_.format());
        surface_.create();
        ASSERT_TRUE(context_.makeCurrent(&surface_));
        ASSERT_TRUE(renderer_.initialize(&context_)) << renderer_.lastError();
        renderer_.grid().showGrid = false;
        renderer_.grid().showAxes = false;
        layer_ = static_cast<render::ScalarFieldLayer*>(renderer_.addLayer(std::make_unique<render::ScalarFieldLayer>()));
        ASSERT_NE(layer_, nullptr);
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::Depth);
        framebuffer_ = std::make_unique<QOpenGLFramebufferObject>(QSize(kSize, kSize), format);
        renderer_.resize(kSize, kSize);
        // Straight down onto the plane z = 0.
        camera_.target = Vec3::Zero();
        camera_.distance = 3.0;
        camera_.yaw = -1.5707963267948966;
        camera_.pitch = 1.5;
    }

    void TearDown() override
    {
        framebuffer_.reset();
        renderer_.shutdown();
        context_.doneCurrent();
    }

    QImage draw()
    {
        framebuffer_->bind();
        renderer_.render(camera_);
        framebuffer_->release();
        image_ = framebuffer_->toImage().convertToFormat(QImage::Format_RGB32);
        return image_;
    }

    // The pixel colour at a world point.
    QColor at(const Vec3& world) const
    {
        const Eigen::Vector4d clip = camera_.projectionMatrix(1.0) * camera_.viewMatrix() * Eigen::Vector4d(world.x(), world.y(), world.z(), 1.0);
        const double x = (clip.x() / clip.w() + 1.0) * 0.5 * kSize, y = (1.0 - clip.y() / clip.w()) * 0.5 * kSize;
        return image_.pixelColor(std::clamp(static_cast<int>(x), 0, kSize - 1), std::clamp(static_cast<int>(y), 0, kSize - 1));
    }

    // Whether a pixel within one of the world point's pixel is dark (a line drawn there).
    bool darkNear(const Vec3& world) const
    {
        const Eigen::Vector4d clip = camera_.projectionMatrix(1.0) * camera_.viewMatrix() * Eigen::Vector4d(world.x(), world.y(), world.z(), 1.0);
        const int x = static_cast<int>((clip.x() / clip.w() + 1.0) * 0.5 * kSize), y = static_cast<int>((1.0 - clip.y() / clip.w()) * 0.5 * kSize);
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const QColor c = image_.pixelColor(std::clamp(x + dx, 0, kSize - 1), std::clamp(y + dy, 0, kSize - 1));
                if (c.red() + c.green() + c.blue() < 60)
                    return true;
            }
        return false;
    }

    static bool near(const QColor& a, const vis::Rgb& b, int tolerance = 6)
    {
        return std::abs(a.red() - static_cast<int>(std::lround(b.r * 255))) <= tolerance &&
               std::abs(a.green() - static_cast<int>(std::lround(b.g * 255))) <= tolerance &&
               std::abs(a.blue() - static_cast<int>(std::lround(b.b * 255))) <= tolerance;
    }

    vis::Rgb background() const { return {renderer_.background.x(), renderer_.background.y(), renderer_.background.z()}; }

    void show(std::shared_ptr<vis::FieldDataset> d, const vis::ColorScale& scale)
    {
        ASSERT_TRUE(layer_->setDataset(d)) << layer_->setDataset(d).message();
        const vis::ColorMap& map = *vis::findColorMap(scale.colorMap);
        auto r = vis::resolve(scale, *d);
        ASSERT_TRUE(r) << r.message();
        ASSERT_TRUE(layer_->setScale(r.value(), map));
    }

    static constexpr int kSize = 256;
    QOpenGLContext context_;
    QOffscreenSurface surface_;
    render::Renderer renderer_;
    render::Camera camera_;
    render::ScalarFieldLayer* layer_ = nullptr;
    std::unique_ptr<QOpenGLFramebufferObject> framebuffer_;
    QImage image_;
};

}  // namespace

TEST_F(ScalarFieldRender, TheColourAtAPointIsTheMapsColourOfTheValueThere)
{
    auto d = plane(21, [](double x, double) { return x; });
    show(d, fixed(-1.0, 1.0));
    draw();
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    for (double x : {-0.83, -0.5, -0.12, 0.0, 0.37, 0.75}) {
        const QColor c = at(Vec3(x, 0.3, 0));
        EXPECT_TRUE(near(c, viridis.at((x + 1.0) / 2.0))) << x << ": " << c.name().toStdString();
    }
    EXPECT_TRUE(near(at(Vec3(1.15, 0, 0)), background()));  // outside the grid
}

TEST_F(ScalarFieldRender, LogarithmicAndBandedScalesAndThresholdsAreDrawnAsDefined)
{
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    // A value of 10^(x + 1) on a logarithmic scale 1 .. 100 runs through the map linearly in x.
    auto d = plane(41, [](double x, double) { return std::pow(10.0, x + 1.0); });
    vis::ColorScale log = fixed(1.0, 100.0);
    log.scaling = vis::Scaling::Logarithmic;
    show(d, log);
    draw();
    for (double x : {-0.6, 0.0, 0.45})
        EXPECT_TRUE(near(at(Vec3(x, 0, 0)), viridis.at((x + 1.0) / 2.0), 10)) << x;
    // Four bands: a single colour inside each band, the band's centre colour.
    auto ramp = plane(21, [](double x, double) { return x; });
    vis::ColorScale bands = fixed(-1.0, 1.0);
    bands.bands = 4;
    show(ramp, bands);
    draw();
    for (int b = 0; b < 4; ++b) {
        const double x = -1.0 + 0.5 * b + 0.25;
        EXPECT_TRUE(near(at(Vec3(x - 0.1, 0, 0)), viridis.at((b + 0.5) / 4)));
        EXPECT_TRUE(near(at(Vec3(x + 0.1, 0, 0)), viridis.at((b + 0.5) / 4)));
    }
    // Thresholds leave the background where the values are outside them.
    vis::ColorScale threshold = fixed(-1.0, 1.0);
    threshold.below = 0.0;
    show(ramp, threshold);
    draw();
    EXPECT_TRUE(near(at(Vec3(-0.5, 0, 0)), background()));
    EXPECT_FALSE(near(at(Vec3(0.5, 0, 0)), background()));
}

TEST_F(ScalarFieldRender, MaskedSamplesAreNotDrawnAndCellValuesStaySharp)
{
    auto d = plane(11, [](double x, double) { return x; });
    std::vector<std::uint8_t> mask(121, 0);
    mask[5 + 11 * 5] = 1;  // the centre sample (0, 0)
    d->mask = vis::Mask{vis::ValueView::own(mask), false, "inside a source"};
    show(d, fixed(-1.0, 1.0));
    draw();
    EXPECT_TRUE(near(at(Vec3(0.02, 0.02, 0)), background()));  // touches the masked sample
    EXPECT_FALSE(near(at(Vec3(0.5, 0.5, 0)), background()));

    // Two cells, 0 and 1: on either side of their shared face, the cells' own colours.
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.nu = 3;
    g.nv = 2;
    auto cells = std::make_shared<vis::FieldDataset>();
    cells->name = "cells";
    cells->metadata = metadata(vis::Interpolation::CellConstant);
    cells->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    cells->association = vis::Association::Cell;
    cells->frames.push_back({0.0, {vis::ValueView::own(std::vector<double>{0.0, 1.0})}});
    show(cells, fixed(0.0, 1.0));
    draw();
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    EXPECT_TRUE(near(at(Vec3(-0.03, 0, 0)), viridis.at(0.0)));
    EXPECT_TRUE(near(at(Vec3(0.03, 0, 0)), viridis.at(1.0)));
}

TEST_F(ScalarFieldRender, AQuadrilateralInterpolatesBilinearlyAndOpacityBlends)
{
    auto points = std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}});
    vis::CellMesh mesh;
    mesh.points = points;
    mesh.addCell(vis::CellType::Quad, {0, 1, 2, 3});
    auto d = std::make_shared<vis::FieldDataset>();
    d->name = "quad";
    d->metadata = metadata();
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(mesh));
    // A saddle 1, 0, 1, 0: bilinear gives 0.5 at the centre and along both midlines; two triangles would give 1 or 0 on a diagonal.
    d->frames.push_back({0.0, {vis::ValueView::own(std::vector<double>{1.0, 0.0, 1.0, 0.0})}});
    show(d, fixed(0.0, 1.0));
    draw();
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    for (const Vec3& p : {Vec3(0, 0, 0), Vec3(0.5, 0, 0), Vec3(0, -0.6, 0)})
        EXPECT_TRUE(near(at(p), viridis.at(0.5))) << p.transpose();
    // At (0.5, 0.5): (0.5 * 0.5 * 1 + 1.5 * 1.5 * 1) / 4 = 0.625.
    EXPECT_TRUE(near(at(Vec3(0.5, 0.5, 0)), viridis.at(0.625)));
    // Half opacity over the background.
    vis::ColorScale half = fixed(0.0, 1.0);
    half.opacity = 0.5;
    show(d, half);
    draw();
    const vis::Rgb c = viridis.at(0.5), b = background();
    EXPECT_TRUE(near(at(Vec3(0, 0, 0)), {0.5 * c.r + 0.5 * b.r, 0.5 * c.g + 0.5 * b.g, 0.5 * c.b + 0.5 * b.b}, 8));
}

TEST_F(ScalarFieldRender, AScaleChangeUploadsOnlyTheTableAndContoursAreDrawnOverTheField)
{
    auto d = plane(21, [](double x, double y) { return x * x + y * y; });
    show(d, fixed(0.0, 2.0));
    draw();
    const int values = layer_->valueUploads(), geometry = layer_->geometryUploads(), tables = layer_->tableUploads();
    show(d, fixed(0.0, 1.0, "blue-orange"));
    draw();
    EXPECT_EQ(layer_->valueUploads(), values + 1);  // setDataset again: the values only
    EXPECT_EQ(layer_->geometryUploads(), geometry);
    EXPECT_GT(layer_->tableUploads(), tables);
    // A second frame of the same geometry replaces the values in place.
    auto two = std::make_shared<vis::FieldDataset>(*d);
    two->metadata.time = {vis::TimeKind::Series, 0.0, "", "", "the start", ""};
    two->frames.push_back({1.0, {vis::ValueView::own(std::vector<double>(441, 0.5))}});
    ASSERT_TRUE(layer_->setDataset(two, 1));
    draw();
    EXPECT_EQ(layer_->geometryUploads(), geometry);
    EXPECT_TRUE(near(at(Vec3(0.7, -0.2, 0)), vis::findColorMap("blue-orange")->at(0.5)));
    // The contour r = 0.5 drawn in black over the field.
    ASSERT_TRUE(layer_->setDataset(d));
    auto contours = vis::contourLines(*d, 0, {0.25});
    ASSERT_TRUE(contours);
    layer_->setContours(contours.value(), Eigen::Vector4f(0, 0, 0, 1));
    draw();
    int dark = 0;
    for (int k = 0; k < 36; ++k) {
        const double a = k * 3.14159265358979 / 18.0;
        dark += darkNear(Vec3(0.5 * std::cos(a), 0.5 * std::sin(a), 0));
    }
    EXPECT_GE(dark, 34);
    EXPECT_FALSE(darkNear(Vec3(0.25, 0.0, 0)));  // the field itself is not dark there
}

TEST(ColorLegend, TheBarShowsTheLegendsColoursTicksAndNotes)
{
    auto d = plane(5, [](double x, double) { return 50.0 * (x + 1.0); });
    vis::ColorScale s;
    s.bands = 5;
    s.below = 5.0;
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    auto r = vis::resolve(s, *d);
    ASSERT_TRUE(r);
    const vis::Legend legend = vis::makeLegend(r.value(), viridis, *d);
    ColorLegendWidget widget;
    widget.resize(200, 300);
    widget.setLegend(legend);
    EXPECT_EQ(widget.titleText().toStdString(), "pressure [Pa]");
    QImage image(widget.size(), QImage::Format_RGB32);
    widget.render(&image);
    const QRect bar = widget.barRect();
    // Each band of the bar is the legend's colour of that band, bottom to top.
    for (int b = 0; b < 5; ++b) {
        const int y = bar.bottom() - static_cast<int>((b + 0.5) * bar.height() / 5);
        const QColor c = image.pixelColor(bar.center().x(), y);
        const vis::Rgb want = legend.colors[static_cast<std::size_t>(b)];
        EXPECT_NEAR(c.red(), want.r * 255, 2) << b;
        EXPECT_NEAR(c.green(), want.g * 255, 2) << b;
        EXPECT_NEAR(c.blue(), want.b * 255, 2) << b;
    }
    EXPECT_FALSE(legend.ticks.empty());
    EXPECT_GE(legend.notes.size(), 2u);  // the bands and the threshold
}
