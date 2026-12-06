// The optical setup in 3D: the assembly's surfaces, the light, the projection surface and the
// ray paths a forward simulation recorded (REQ-CHAT-20261206-014, RES-LUMA-013).
//
// It draws through the shared renderer (src/render). The surfaces are the engine's own
// tessellation of the compiled scene's boundaries, and the rays are the engine's recorded
// paths, so the picture is the simulated geometry, not a separate model. The view turns the
// scene frame (light along +z, image up +y) so the light runs horizontally (world x) with the
// image's up pointing up (world z).
#pragma once

#include "SimulationRecord.h"

#include "render/Camera.h"
#include "render/Layers.h"
#include "render/Renderer.h"

#include <QOpenGLWidget>
#include <QPoint>

#include <vector>

namespace lumaforge {

struct SceneDrawing {
    std::vector<resonant::render::DrawItem> meshes;
    std::vector<resonant::render::LineItem> lines;
    resonant::Aabb bounds;
    int surfaces = 0, raySegments = 0;
};

// What the view draws for a prepared scene and the rays of a run (may be empty).
SceneDrawing sceneDrawing(const PreparedSimulation& prepared, const std::vector<RaySegment>& rays);
// The display colour of a wavelength (m), roughly as the eye sees it.
Eigen::Vector4f wavelengthColor(double wavelength, float alpha = 1.0f);

class OpticalSceneView : public QOpenGLWidget {
    Q_OBJECT
public:
    explicit OpticalSceneView(QWidget* parent = nullptr);
    ~OpticalSceneView() override;

    void setDrawing(SceneDrawing drawing, bool frame);
    const SceneDrawing& drawing() const { return drawing_; }
    void resetView();
    bool graphicsReady() const { return renderer_.isInitialized(); }
    QString graphicsError() const { return error_; }

signals:
    void graphicsFailed(const QString& error);

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    void release();
    void upload();

    resonant::render::Renderer renderer_;
    resonant::render::Camera camera_;
    SceneDrawing drawing_;
    bool stale_ = true;
    QString error_;
    QPoint last_;
    QMetaObject::Connection contextConnection_;
};

}  // namespace lumaforge
