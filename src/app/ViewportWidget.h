// The 3D viewport: an OpenGL 4.5 Core widget that shows the scene through
// the rendering subsystem and turns mouse input into camera navigation and
// selection.
//
//   left drag          orbit            wheel            zoom
//   right / middle drag  pan            left click       select (Ctrl: toggle)
#pragma once

#include "SceneRenderBridge.h"
#include "render/Renderer.h"

#include <QOpenGLWidget>
#include <QPoint>

#include <functional>

class QPainter;

class DocumentController;

class ViewportWidget : public QOpenGLWidget {
    Q_OBJECT
public:
    explicit ViewportWidget(QWidget* parent = nullptr);
    ~ViewportWidget() override;

    void setController(DocumentController* controller);

    resonant::render::Camera& camera() { return camera_; }
    resonant::render::Renderer& renderer() { return renderer_; }
    SceneRenderBridge& bridge() { return bridge_; }
    // The field to display (an empty grid hides it) and how.
    void setField(const resonant::render::ComplexFieldGrid& grid, const resonant::render::FieldDisplay& display);
    // The field shown (empty: none), for a demonstration's camera to focus on its features (RES-DEMO-024).
    const resonant::render::ComplexFieldGrid& shownField() const { return field_; }
    // A coloured surface drawn in world coordinates (a deformed structure), and
    // lines drawn with it (its undeformed outline). Null clears both.
    void setScalarMesh(std::shared_ptr<const resonant::render::ScalarMesh> mesh, std::vector<resonant::render::LineItem> lines = {});
    const resonant::render::ScalarMesh* scalarMesh() const;
    // Extra solids drawn with the scene (experiment sensors, actuators and
    // measured points); not pickable.
    void setExtraItems(std::vector<resonant::render::DrawItem> items);
    size_t extraItemCount() const { return extraItems_.size(); }
    // A presentation takes the viewport over: the scene's own meshes, markers
    // and outlines are not drawn while it is hidden (the scene itself is not
    // changed and stays selectable in the scene tree), and the presentation's
    // lines and its painted overlay (text, scales, plots, drawn over the 3D
    // frame in widget coordinates) are shown instead.
    void setSceneVisible(bool visible);
    bool sceneVisible() const { return sceneVisible_; }
    void setPresentationLines(std::vector<resonant::render::LineItem> lines);
    // Solids that belong to a presentation, drawn lit also while the scene is hidden (not pickable).
    void setPresentationItems(std::vector<resonant::render::DrawItem> items);
    size_t presentationItemCount() const { return presentationItems_.size(); }
    void setOverlay(std::function<void(QPainter&, const QSize&)> painter);
    // When set, each frame's drawing time is measured to completion on the GPU (lastFrameMilliseconds).
    void setFrameTiming(bool measure) { measureFrames_ = measure; }
    double lastFrameMilliseconds() const { return lastFrameMs_; }
    quint64 frameCount() const { return frameCount_; }
    // The widget position (pixels) of a world point, and whether it lies in front of the camera.
    bool project(const resonant::Vec3& world, QPointF& position) const;
    bool graphicsReady() const { return renderer_.isInitialized(); }
    QString graphicsError() const { return graphicsError_; }

    bool gridVisible() const { return renderer_.grid().showGrid; }
    bool axesVisible() const { return renderer_.grid().showAxes; }

    // The id of the object under a widget position, or a null id.
    resonant::Id objectAt(const QPoint& position);

public slots:
    void setGridVisible(bool visible);
    void setAxesVisible(bool visible);
    void frameAll();
    void frameSelection();
    // The visible scene objects' bounds (not the extra items), and framing any box.
    resonant::Aabb sceneBounds();
    void frameBox(const resonant::Aabb& box);
    void resetCamera();
    void viewTop();
    void viewFront();
    void viewRight();
    // Marks the scene content stale and schedules a repaint.
    void refresh();

signals:
    void graphicsInitialized(const QString& description);
    void graphicsFailed(const QString& message);

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    void releaseGraphics();
    void rebuildFrame();

    DocumentController* controller_ = nullptr;
    resonant::render::Renderer renderer_;
    resonant::render::Camera camera_;
    SceneRenderBridge bridge_;
    SceneRenderBridge::Frame frame_;
    bool frameStale_ = true;
    resonant::render::ComplexFieldGrid field_;
    std::vector<resonant::render::LineItem> extraLines_;
    std::vector<resonant::render::DrawItem> extraItems_;
    std::vector<resonant::render::LineItem> presentationLines_;
    std::vector<resonant::render::DrawItem> presentationItems_;
    std::function<void(QPainter&, const QSize&)> overlay_;
    bool sceneVisible_ = true;
    bool measureFrames_ = false;
    double lastFrameMs_ = 0.0;
    quint64 frameCount_ = 0;
    QString graphicsError_;
    QMetaObject::Connection contextConnection_;

    QPoint pressPosition_;
    QPoint lastPosition_;
    bool dragging_ = false;
};
