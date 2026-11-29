// The volume layer with transfer functions, clipping and empty-space skipping
// (REQ-CHAT-20261128-015, RES-VIS-024, RES-VIS-025) through the real OpenGL 4.5 Core pipeline:
// a uniform medium seen through its depth has the emission-absorption colour of its extinction
// per metre (independent of the step count), a clipping plane and a clipping box remove what they
// cut, empty-space skipping changes nothing in the picture, a packed single-precision dataset is
// uploaded from its own memory, and the existing display without a transfer function is unchanged.
#include "render/Renderer.h"
#include "render/VolumeLayer.h"

#include "visualization/ColorMap.h"
#include "visualization/TransferFunction.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
namespace vis = resonant::visualization;

namespace {

vis::Metadata metadata()
{
    vis::Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {"energy_density", "energy density", "J/m^3"};
    m.spacing = 0.1;
    m.computedPrecision = "single";
    m.provenance = vis::Provenance::Synthetic;
    m.declareUnknown("uncertainty", "constructed values");
    return m;
}

// f on an n^3 grid filling the box [-0.5, 0.5]^3, stored as packed floats.
template <typename F>
std::shared_ptr<vis::FieldDataset> box(int n, F&& f)
{
    vis::StructuredGrid g;
    g.origin = Vec3(-0.5, -0.5, -0.5);
    g.axisU = Vec3(1, 0, 0);
    g.axisV = Vec3(0, 1, 0);
    g.axisW = Vec3(0, 0, 1);
    g.nu = g.nv = g.nw = n;
    auto d = std::make_shared<vis::FieldDataset>();
    d->name = "box";
    d->metadata = metadata();
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    std::vector<float> v;
    for (std::size_t i = 0; i < g.pointCount(); ++i)
        v.push_back(static_cast<float>(f(d->geometry->position(i))));
    d->frames.push_back({0.0, {vis::ValueView::own(v)}});
    return d;
}

render::VolumeDisplay::Transfer flat(double opacity, double density, const vis::Rgb& c)
{
    render::VolumeDisplay::Transfer t;
    t.table.assign(256, {static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b), static_cast<float>(opacity)});
    t.minimum = 0.0;
    t.maximum = 1.0;
    t.density = density;
    return t;
}

class VolumeRender : public ::testing::Test {
protected:
    void SetUp() override
    {
        context_.setFormat(render::requiredSurfaceFormat());
        ASSERT_TRUE(context_.create());
        surface_.setFormat(context_.format());
        surface_.create();
        ASSERT_TRUE(context_.makeCurrent(&surface_));
        ASSERT_TRUE(renderer_.initialize(&context_)) << renderer_.lastError();
        renderer_.grid().showGrid = false;
        renderer_.grid().showAxes = false;
        renderer_.background = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::Depth);
        framebuffer_ = std::make_unique<QOpenGLFramebufferObject>(QSize(kSize, kSize), format);
        renderer_.resize(kSize, kSize);
        // Looking straight down the z axis (nearly): the rays cross the box's 1 m depth.
        camera_.target = Vec3::Zero();
        camera_.distance = 4.0;
        camera_.yaw = -1.5707963267948966;
        camera_.pitch = 1.5607963267948966;
    }

    void TearDown() override
    {
        framebuffer_.reset();
        renderer_.shutdown();
        context_.doneCurrent();
    }

    void draw()
    {
        framebuffer_->bind();
        renderer_.render(camera_);
        framebuffer_->release();
        image_ = framebuffer_->toImage().convertToFormat(QImage::Format_RGB32);
    }

    QColor at(const Vec3& world) const
    {
        const Eigen::Vector4d clip = camera_.projectionMatrix(1.0) * camera_.viewMatrix() * Eigen::Vector4d(world.x(), world.y(), world.z(), 1.0);
        const double x = (clip.x() / clip.w() + 1.0) * 0.5 * kSize, y = (1.0 - clip.y() / clip.w()) * 0.5 * kSize;
        return image_.pixelColor(std::clamp(static_cast<int>(x), 0, kSize - 1), std::clamp(static_cast<int>(y), 0, kSize - 1));
    }

    render::VolumeLayer& volume() { return renderer_.volume(0); }

    static constexpr int kSize = 192;
    QOpenGLContext context_;
    QOffscreenSurface surface_;
    render::Renderer renderer_;
    render::Camera camera_;
    std::unique_ptr<QOpenGLFramebufferObject> framebuffer_;
    QImage image_;
};

}  // namespace

TEST_F(VolumeRender, AUniformMediumHasTheEmissionAbsorptionColourOfItsExtinctionPerMetre)
{
    auto d = box(17, [](const Vec3&) { return 0.5; });
    ASSERT_TRUE(volume().setDataset(d));
    EXPECT_TRUE(static_cast<const void*>(volume().field().samples) == d->frames[0].components[0].data());  // packed floats: the dataset's own memory
    // Extinction 1.2 / m over the 1 m depth: alpha = 1 - exp(-1.2) = 0.70, colour = c * alpha (premultiplied, black background).
    for (int steps : {64, 400}) {
        render::VolumeDisplay display;
        display.transfer = flat(1.0, 1.2, {0.8, 0.4, 0.2});
        display.steps = steps;
        display.showField = true;
        volume().setDisplay(display);
        draw();
        const QColor c = at(Vec3(0.05, 0.02, 0.5));
        const double alpha = 1.0 - std::exp(-1.2);
        EXPECT_NEAR(c.redF(), 0.8 * alpha, 0.035) << steps;
        EXPECT_NEAR(c.greenF(), 0.4 * alpha, 0.035) << steps;
        EXPECT_NEAR(c.blueF(), 0.2 * alpha, 0.035) << steps;
    }
    EXPECT_GT(volume().gpuBytes(), 17u * 17u * 17u * 4u);
}

TEST_F(VolumeRender, ClippingPlanesAndBoxesRemoveWhatTheyCut)
{
    auto d = box(17, [](const Vec3&) { return 0.5; });
    ASSERT_TRUE(volume().setDataset(d));
    render::VolumeDisplay display;
    display.transfer = flat(1.0, 3.0, {1.0, 1.0, 1.0});
    display.clipPlanes = {Eigen::Vector4d(-1, 0, 0, 0)};  // keep x <= 0
    volume().setDisplay(display);
    draw();
    EXPECT_GT(at(Vec3(-0.25, 0, 0.5)).redF(), 0.5);
    EXPECT_LT(at(Vec3(0.25, 0, 0.5)).redF(), 0.02);
    // A box keeping y >= 0.75 of the box coordinates (world y >= 0.25).
    display.clipPlanes.clear();
    display.clipMin = Eigen::Vector3d(0.0, 0.75, 0.0);
    volume().setDisplay(display);
    draw();
    EXPECT_GT(at(Vec3(0.0, 0.37, 0.5)).redF(), 0.5);
    EXPECT_LT(at(Vec3(0.0, 0.0, 0.5)).redF(), 0.02);
}

TEST_F(VolumeRender, EmptySpaceSkippingDoesNotChangeThePicture)
{
    // A ball of value 1 inside a box of zeros; a table transparent below 0.3.
    auto d = box(33, [](const Vec3& p) { return p.norm() < 0.3 ? 1.0 : 0.0; });
    ASSERT_TRUE(volume().setDataset(d));
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    vis::TransferFunction tf;
    tf.scale.automaticRange = false;
    tf.scale.minimum = 0.0;
    tf.scale.maximum = 1.0;
    tf.opacity = {{0.0, 0.0}, {0.3, 0.0}, {1.0, 1.0}};
    tf.density = 8.0;
    render::VolumeDisplay display;
    display.transfer = render::VolumeDisplay::Transfer{tf.table(viridis), 0.0, 1.0, false, tf.density, 1.0, 0.0};
    display.skipEmptySpace = false;
    volume().setDisplay(display);
    draw();
    const QImage full = image_;
    display.skipEmptySpace = true;
    volume().setDisplay(display);
    draw();
    long difference = 0;
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x) {
            const QColor a = full.pixelColor(x, y), b = image_.pixelColor(x, y);
            difference += std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue());
        }
    EXPECT_LT(difference, kSize * kSize / 50);  // the same picture (rounding at most)
    EXPECT_GT(at(Vec3(0, 0, 0.5)).greenF(), 0.1);  // the ball
    EXPECT_LT(at(Vec3(0.42, 0.42, 0.5)).greenF(), 0.02);  // the empty corner
}

TEST_F(VolumeRender, WithoutATransferFunctionTheExistingDisplayIsUnchanged)
{
    // The same field through setField (the Living Wave Engine's path) and through setDataset gives the same picture.
    auto d = box(17, [](const Vec3& p) { return std::sin(6.0 * p.x()) * 0.8; });
    ASSERT_TRUE(volume().setDataset(d));
    render::VolumeDisplay display;
    display.scale = 1.0;
    volume().setDisplay(display);
    draw();
    const QImage viaDataset = image_;
    render::ScalarFieldGrid grid;
    const auto& g = d->geometry->grid;
    grid.origin = g.origin;
    grid.axisU = g.axisU;
    grid.axisV = g.axisV;
    grid.axisW = g.axisW;
    grid.nu = g.nu;
    grid.nv = g.nv;
    grid.nw = g.nw;
    grid.owner = d;
    grid.samples = static_cast<const float*>(d->frames[0].components[0].data());
    volume().setField(grid);
    draw();
    EXPECT_TRUE(viaDataset == image_);
    // A complex or a vector dataset is refused.
    auto complex = std::make_shared<vis::FieldDataset>(*d);
    complex->layout = vis::ComponentLayout::vector();
    EXPECT_FALSE(volume().setDataset(complex));
}
