// The optical setup in 3D: the assembly's surfaces, the light, the projection surface and the
// ray paths a forward simulation recorded (REQ-CHAT-20261206-014, RES-LUMA-013).
//
// It draws through the shared renderer (src/render). The surfaces are the engine's own
// tessellation of the compiled scene's boundaries, and the rays are the engine's recorded
// paths, so the picture is the simulated geometry, not a separate model. The view turns the
// scene frame (light along +z, image up +y) so the light runs horizontally (world x) with the
// image's up pointing up (world z).
#pragma once

#include "LumaFabrication.h"
#include "SimulationRecord.h"
#include "fabrication/MicroRelief.h"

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
// The derived solids of generated physical geometry (RES-LUMA-015), as they will be printed (z
// up), side by side along x in the order generated, each in its role's colour; their triangles
// are the exported triangles.
SceneDrawing geometryDrawing(const GeneratedGeometry& geometry);
Eigen::Vector4f solidRoleColor(const std::string& role);
// A diffractive relief as a surface in 3D (REQ-CHAT-20261206-029, RES-LUMA-038): the fabrication
// library's own solid of the relief (reliefSolid, the triangles a mesh export writes), its heights
// multiplied by `exaggeration` (0: chosen so that the depth shows as a twelfth of the width; the
// factor used is returned through `used`), drawn from every step-th sample so that at most
// `maxSide` samples a side are drawn. An empty drawing when the relief is empty.
SceneDrawing reliefDrawing(const resonant::fabrication::MicroRelief& relief, double exaggeration = 0.0, double* used = nullptr,
                           std::size_t maxSide = 200);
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
