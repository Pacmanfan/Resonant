// The particle render layer (REQ-CHAT-20261128-016, RES-VIS-028) through the real OpenGL 4.5 Core
// pipeline: spheres are drawn where the particles are with the scale's colours and leave the
// background elsewhere, a nearer sphere hides a farther one (impostors write their depth),
// streaks need directions, trails are drawn, and a large population is one instanced draw whose
// GPU time is measured (the number is reported, not asserted).
#include "render/ParticleLayer.h"
#include "render/Renderer.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <iostream>
#include <random>

using namespace resonant;
namespace vis = resonant::visualization;

namespace {

vis::ParticleView viewOf(const std::vector<Vec3>& positions, double radius, const std::vector<double>& values)
{
    vis::ParticleView v;
    v.positions = positions;
    for (std::size_t i = 0; i < positions.size(); ++i)
        v.indices.push_back(i);
    v.radii.assign(positions.size(), radius);
    v.colorValues = values;
    v.opacities.assign(positions.size(), 1.0);
    return v;
}

class ParticleRender : public ::testing::Test {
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
        layer_ = static_cast<render::ParticleLayer*>(renderer_.addLayer(std::make_unique<render::ParticleLayer>()));
        ASSERT_NE(layer_, nullptr);
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::Depth);
        framebuffer_ = std::make_unique<QOpenGLFramebufferObject>(QSize(kSize, kSize), format);
        renderer_.resize(kSize, kSize);
        camera_.target = Vec3::Zero();
        camera_.distance = 3.0;
        camera_.yaw = -1.5707963267948966;
        camera_.pitch = 1.5;
        vis::ColorScale scale;
        scale.automaticRange = false;
        scale.minimum = 0.0;
        scale.maximum = 1.0;
        ASSERT_TRUE(layer_->setScale(scale, *vis::findColorMap("viridis")));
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

    static constexpr int kSize = 256;
    QOpenGLContext context_;
    QOffscreenSurface surface_;
    render::Renderer renderer_;
    render::Camera camera_;
    render::ParticleLayer* layer_ = nullptr;
    std::unique_ptr<QOpenGLFramebufferObject> framebuffer_;
    QImage image_;
};

}  // namespace

TEST_F(ParticleRender, SpheresAreDrawnWhereTheParticlesAreInTheirColours)
{
    ASSERT_TRUE(layer_->setParticles(viewOf({Vec3(-0.5, 0, 0), Vec3(0.5, 0, 0)}, 0.15, {0.0, 1.0})));
    draw();
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    // The sphere's centre faces the camera: unshaded (z = 1), the map's colour.
    const QColor left = at(Vec3(-0.5, 0, 0.15)), right = at(Vec3(0.5, 0, 0.15));
    EXPECT_NEAR(left.redF(), viridis.at(0.0).r, 0.06);
    EXPECT_NEAR(right.greenF(), viridis.at(1.0).g, 0.06);
    EXPECT_TRUE(isBackground(at(Vec3(0, 0, 0))));
    EXPECT_TRUE(isBackground(at(Vec3(-0.5, 0.3, 0))));
    EXPECT_EQ(layer_->particleCount(), 2u);
}

TEST_F(ParticleRender, ANearerSphereHidesAFartherOneAndStreaksNeedDirections)
{
    // Two overlapping spheres, the red one above (nearer the camera looking down).
    auto v = viewOf({Vec3(0, 0, 0), Vec3(0.05, 0, 0.4)}, 0.2, {0.0, 1.0});
    ASSERT_TRUE(layer_->setParticles(v));
    draw();
    const QColor top = at(Vec3(0.05, 0, 0.6));
    const vis::Rgb near = vis::findColorMap("viridis")->at(1.0);
    EXPECT_NEAR(top.greenF(), near.g, 0.08);
    // Streaks without directions are refused; with directions they are drawn.
    EXPECT_FALSE(layer_->setParticles(v, render::ParticleShape::Streaks));
    v.directions = {Vec3::UnitX(), Vec3::UnitY()};
    ASSERT_TRUE(layer_->setParticles(v, render::ParticleShape::Streaks));
    draw();
    EXPECT_FALSE(isBackground(at(Vec3(0.45, 0, 0))));  // a streak reaches three radii along x
}

TEST_F(ParticleRender, TrailsAreDrawnAndALargePopulationIsOneMeasuredDraw)
{
    auto v = viewOf({Vec3(0.6, 0.6, 0)}, 0.03, {0.5});
    v.trails = {{Vec3(-0.6, 0.6, 0), Vec3(0.0, 0.6, 0), Vec3(0.6, 0.6, 0)}};
    ASSERT_TRUE(layer_->setParticles(v));
    draw();
    EXPECT_FALSE(isBackground(at(Vec3(-0.3, 0.6, 0))));
    // 200 000 particles: one instanced draw.
    std::mt19937 rng(3);
    std::uniform_real_distribution<double> u(-1.0, 1.0);
    std::vector<Vec3> positions;
    std::vector<double> values;
    for (int i = 0; i < 200000; ++i) {
        positions.emplace_back(u(rng), u(rng), 0.2 * u(rng));
        values.push_back(0.5 * (u(rng) + 1.0));
    }
    ASSERT_TRUE(layer_->setParticles(viewOf(positions, 0.004, values)));
    const auto start = std::chrono::steady_clock::now();
    for (int frame = 0; frame < 4; ++frame)
        draw();
    const double wall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 4.0;
    EXPECT_EQ(layer_->particleCount(), 200000u);
    EXPECT_EQ(layer_->instanceUploads(), 2);  // the trail view and the large one: never per frame
    // Reported for the benchmark record (docs/visualization/PERFORMANCE.md), not asserted.
    std::cout << "[ benchmark ] 200000 particle spheres at " << kSize << "x" << kSize << ": " << wall << " ms per frame (wall, with readback)";
    if (layer_->lastDrawMilliseconds())
        std::cout << ", GPU draw " << *layer_->lastDrawMilliseconds() << " ms";
    std::cout << " on " << renderer_.contextDescription() << "\n";
}
