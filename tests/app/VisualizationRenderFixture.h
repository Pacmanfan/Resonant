// A render fixture for the visualization layers' GPU tests (REQ-CHAT-20261128-017 and later): an
// OpenGL 4.5 Core context on an offscreen surface, the renderer without grid and axes, a camera
// looking (nearly) straight down onto z = 0, and the pixel colour at a world point.
#pragma once

#include "render/Renderer.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>

namespace visualization_test {

using namespace resonant;

class VisualizationRender : public ::testing::Test {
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

    template <typename Layer>
    Layer* add()
    {
        return static_cast<Layer*>(renderer_.addLayer(std::make_unique<Layer>()));
    }

    void draw()
    {
        framebuffer_->bind();
        renderer_.render(camera_);
        framebuffer_->release();
        image_ = framebuffer_->toImage().convertToFormat(QImage::Format_RGB32);
    }

    QPoint pixel(const Vec3& world) const
    {
        const Eigen::Vector4d clip = camera_.projectionMatrix(1.0) * camera_.viewMatrix() * Eigen::Vector4d(world.x(), world.y(), world.z(), 1.0);
        const double x = (clip.x() / clip.w() + 1.0) * 0.5 * kSize, y = (1.0 - clip.y() / clip.w()) * 0.5 * kSize;
        return {std::clamp(static_cast<int>(x), 0, kSize - 1), std::clamp(static_cast<int>(y), 0, kSize - 1)};
    }

    QColor at(const Vec3& world) const { return image_.pixelColor(pixel(world)); }

    bool isBackground(const QColor& c) const
    {
        return std::abs(c.redF() - renderer_.background.x()) < 0.03 && std::abs(c.greenF() - renderer_.background.y()) < 0.03 &&
               std::abs(c.blueF() - renderer_.background.z()) < 0.03;
    }

    // Whether a pixel within one of the world point's is not the background.
    bool drawnNear(const Vec3& world) const
    {
        const QPoint p = pixel(world);
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (!isBackground(image_.pixelColor(std::clamp(p.x() + dx, 0, kSize - 1), std::clamp(p.y() + dy, 0, kSize - 1))))
                    return true;
        return false;
    }

    static constexpr int kSize = 256;
    QOpenGLContext context_;
    QOffscreenSurface surface_;
    render::Renderer renderer_;
    render::Camera camera_;
    std::unique_ptr<QOpenGLFramebufferObject> framebuffer_;
    QImage image_;
};

}  // namespace visualization_test
