// The glyph render layer (REQ-CHAT-20261128-014, RES-VIS-021) through the real OpenGL 4.5 Core
// pipeline: an instanced arrow covers the pixels along its direction and its length and leaves
// the others, its colour is the scale's colour of its value, two layers (two vector fields) are
// drawn together each in its own style, a camera-facing ribbon is visible from above, and a
// scale change uploads only the colour table.
#include "render/GlyphLayer.h"
#include "render/Renderer.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
namespace vis = resonant::visualization;

namespace {

class GlyphRender : public ::testing::Test {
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
        first_ = static_cast<render::GlyphLayer*>(renderer_.addLayer(std::make_unique<render::GlyphLayer>()));
        second_ = static_cast<render::GlyphLayer*>(renderer_.addLayer(std::make_unique<render::GlyphLayer>()));
        ASSERT_TRUE(first_ && second_);
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::Depth);
        framebuffer_ = std::make_unique<QOpenGLFramebufferObject>(QSize(kSize, kSize), format);
        renderer_.resize(kSize, kSize);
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

    bool isBackground(const QColor& c) const
    {
        return std::abs(c.redF() - renderer_.background.x()) < 0.03 && std::abs(c.greenF() - renderer_.background.y()) < 0.03 &&
               std::abs(c.blueF() - renderer_.background.z()) < 0.03;
    }

    static vis::GlyphSet arrow(const Vec3& base, const Vec3& direction, double length, double value, vis::GlyphShape shape = vis::GlyphShape::Arrow)
    {
        vis::GlyphSet set;
        set.shape = shape;
        set.width = 0.12;
        set.glyphs.push_back({base, direction.normalized(), length, length, value});
        return set;
    }

    static constexpr int kSize = 256;
    QOpenGLContext context_;
    QOffscreenSurface surface_;
    render::Renderer renderer_;
    render::Camera camera_;
    render::GlyphLayer* first_ = nullptr;
    render::GlyphLayer* second_ = nullptr;
    std::unique_ptr<QOpenGLFramebufferObject> framebuffer_;
    QImage image_;
};

}  // namespace

TEST_F(GlyphRender, AnArrowCoversItsLengthAlongItsDirectionInTheScalesColour)
{
    ASSERT_TRUE(first_->setGlyphs(arrow(Vec3(-0.5, 0, 0), Vec3(1, 0, 0), 1.0, 0.75)));
    vis::ColorScale scale;
    scale.automaticRange = false;
    scale.minimum = 0.0;
    scale.maximum = 1.0;
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    ASSERT_TRUE(first_->setScale(scale, viridis));
    draw();
    for (double x : {-0.4, 0.0, 0.3, 0.4})
        EXPECT_FALSE(isBackground(at(Vec3(x, 0, 0)))) << x;
    EXPECT_TRUE(isBackground(at(Vec3(0.62, 0, 0))));   // beyond its tip
    EXPECT_TRUE(isBackground(at(Vec3(-0.62, 0, 0))));  // behind its base
    EXPECT_TRUE(isBackground(at(Vec3(0.0, 0.25, 0)))); // beside its shaft
    // The head is wider than the shaft.
    EXPECT_FALSE(isBackground(at(Vec3(0.25, 0.04, 0))));
    EXPECT_TRUE(isBackground(at(Vec3(0.0, 0.05, 0))));
    // The colour is the map's colour of the value, shaded by at most the headlight's 38 %.
    const QColor c = at(Vec3(0.0, 0.0, 0));
    const vis::Rgb want = viridis.at(0.75);
    const double shade = c.greenF() / want.g;
    EXPECT_GT(shade, 0.6);
    EXPECT_LE(shade, 1.02);
    EXPECT_NEAR(c.redF() / want.r, shade, 0.05);
    EXPECT_NEAR(c.blueF() / want.b, shade, 0.05);
}

TEST_F(GlyphRender, TwoFieldsAreDrawnTogetherEachInItsOwnStyle)
{
    ASSERT_TRUE(first_->setGlyphs(arrow(Vec3(-0.5, -0.5, 0), Vec3(1, 0, 0), 0.8, 1.0)));
    first_->setColor(Eigen::Vector4f(1.0f, 0.1f, 0.1f, 1.0f));
    ASSERT_TRUE(second_->setGlyphs(arrow(Vec3(0.5, -0.5, 0), Vec3(0, 1, 0), 0.8, 1.0, vis::GlyphShape::Cone)));
    second_->setColor(Eigen::Vector4f(0.1f, 0.3f, 1.0f, 1.0f));
    draw();
    const QColor red = at(Vec3(-0.2, -0.5, 0)), blue = at(Vec3(0.5, -0.4, 0));
    EXPECT_GT(red.redF(), 2.0 * red.blueF());
    EXPECT_GT(blue.blueF(), 2.0 * blue.redF());
    EXPECT_EQ(first_->glyphCount(), 1u);
    EXPECT_EQ(second_->shape(), vis::GlyphShape::Cone);
    // Hiding one leaves the other.
    first_->setVisible(false);
    draw();
    EXPECT_TRUE(isBackground(at(Vec3(-0.2, -0.5, 0))));
    EXPECT_FALSE(isBackground(at(Vec3(0.5, -0.4, 0))));
}

TEST_F(GlyphRender, ManyGlyphsAreOneInstancedDrawAndAScaleChangeUploadsOnlyTheTable)
{
    vis::GlyphSet set;
    set.shape = vis::GlyphShape::Ribbon;
    set.width = 0.03;
    for (int i = 0; i < 20; ++i)
        for (int j = 0; j < 20; ++j)
            set.glyphs.push_back({Vec3(-0.95 + 0.1 * i, -0.95 + 0.1 * j, 0), Vec3(1, 1, 0).normalized(), 0.07, 0.07, 0.05 * i});
    ASSERT_TRUE(first_->setGlyphs(set));
    vis::ColorScale scale;
    scale.automaticRange = false;
    scale.minimum = 0.0;
    scale.maximum = 1.0;
    ASSERT_TRUE(first_->setScale(scale, *vis::findColorMap("viridis")));
    draw();
    EXPECT_EQ(first_->glyphCount(), 400u);
    EXPECT_FALSE(isBackground(at(Vec3(-0.95 + 0.02, -0.95 + 0.02, 0))));  // a ribbon seen from above
    const int instances = first_->instanceUploads(), tables = first_->tableUploads();
    ASSERT_TRUE(first_->setScale(scale, *vis::findColorMap("blue-orange")));
    draw();
    EXPECT_EQ(first_->instanceUploads(), instances);
    EXPECT_GT(first_->tableUploads(), tables);
}
