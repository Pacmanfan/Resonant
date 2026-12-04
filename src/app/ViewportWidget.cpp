#include "ViewportWidget.h"

#include "DocumentController.h"
#include "foundation/Units.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QPainter>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLPaintDevice>
#include <QWheelEvent>

using namespace resonant;

ViewportWidget::ViewportWidget(QWidget* parent) : QOpenGLWidget(parent)
{
    setFormat(render::requiredSurfaceFormat());
    setFocusPolicy(Qt::StrongFocus);
}

ViewportWidget::~ViewportWidget()
{
    // The base class destroys the context after this destructor has run;
    // by then the slot below must no longer be connected.
    disconnect(contextConnection_);
    releaseGraphics();
}

void ViewportWidget::setController(DocumentController* controller)
{
    controller_ = controller;
    connect(controller_, &DocumentController::sceneChanged, this, &ViewportWidget::refresh);
    connect(controller_, &DocumentController::selectionChanged, this, &ViewportWidget::refresh);
    connect(controller_, &DocumentController::projectReplaced, this, [this] {
        bridge_.clear();
        refresh();
    });
    refresh();
}

void ViewportWidget::setField(const render::ComplexFieldGrid& grid, const render::FieldDisplay& display)
{
    field_ = grid;
    renderer_.field().setField(grid);
    renderer_.field().setDisplay(display);
    update();
}

void ViewportWidget::setScalarMesh(std::shared_ptr<const render::ScalarMesh> mesh, std::vector<render::LineItem> lines)
{
    renderer_.scalarMesh().setMesh(std::move(mesh));
    extraLines_ = std::move(lines);
    frameStale_ = true;
    update();
}

const render::ScalarMesh* ViewportWidget::scalarMesh() const
{
    return renderer_.scalarMesh().mesh();
}

void ViewportWidget::refresh()
{
    frameStale_ = true;
    update();
}

void ViewportWidget::setExtraItems(std::vector<render::DrawItem> items)
{
    extraItems_ = std::move(items);
    frameStale_ = true;
    update();
}

void ViewportWidget::rebuildFrame()
{
    if (!controller_)
        return;
    frame_ = bridge_.build(controller_->scene(), controller_->selection());
    std::vector<render::DrawItem> items;
    std::vector<render::LineItem> lines;
    if (sceneVisible_) {
        items = frame_.items;
        items.insert(items.end(), extraItems_.begin(), extraItems_.end());
        lines = frame_.lines;
        lines.insert(lines.end(), extraLines_.begin(), extraLines_.end());
    }
    items.insert(items.end(), presentationItems_.begin(), presentationItems_.end());
    renderer_.meshes().setItems(items);
    renderer_.lines().setLines(lines);
    renderer_.overlayLines().setLines(presentationLines_);  // over the volumes, which would otherwise tint them
    frameStale_ = false;
}

void ViewportWidget::initializeGL()
{
    // The context can be destroyed and recreated (for example when the
    // widget is re-docked); release GPU resources with the old one.
    disconnect(contextConnection_);
    contextConnection_ =
        connect(context(), &QOpenGLContext::aboutToBeDestroyed, this, &ViewportWidget::releaseGraphics);
    if (renderer_.initialize(context())) {
        graphicsError_.clear();
        emit graphicsInitialized(QString::fromStdString(renderer_.contextDescription()));
    } else {
        graphicsError_ = QString::fromStdString(renderer_.lastError());
        emit graphicsFailed(graphicsError_);
    }
}

void ViewportWidget::releaseGraphics()
{
    if (!renderer_.isInitialized())
        return;
    makeCurrent();
    renderer_.shutdown();
    doneCurrent();
}

void ViewportWidget::resizeGL(int width, int height)
{
    const qreal ratio = devicePixelRatioF();
    renderer_.resize(static_cast<int>(width * ratio), static_cast<int>(height * ratio));
}

void ViewportWidget::paintGL()
{
    if (!renderer_.isInitialized())
        return;
    if (frameStale_)
        rebuildFrame();
    QElapsedTimer timer;
    timer.start();
    renderer_.render(camera_);
    if (measureFrames_) {
        context()->functions()->glFinish();
        lastFrameMs_ = static_cast<double>(timer.nsecsElapsed()) * 1e-6;
    }
    ++frameCount_;
    if (overlay_) {
        // Text, scales and plots over the 3D frame, painted with OpenGL into the
        // framebuffer this frame is drawn into (also when the widget is being
        // grabbed into an image: a painter on the widget itself would then
        // paint somewhere else). The renderer sets its own state every frame.
        QOpenGLPaintDevice device(size() * devicePixelRatioF());
        device.setDevicePixelRatio(devicePixelRatioF());
        QPainter painter(&device);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::TextAntialiasing);
        overlay_(painter, size());
        painter.end();
    }
}

void ViewportWidget::setSceneVisible(bool visible)
{
    if (sceneVisible_ == visible)
        return;
    sceneVisible_ = visible;
    frameStale_ = true;
    update();
}

void ViewportWidget::setPresentationLines(std::vector<render::LineItem> lines)
{
    presentationLines_ = std::move(lines);
    frameStale_ = true;
    update();
}

void ViewportWidget::setPresentationItems(std::vector<render::DrawItem> items)
{
    presentationItems_ = std::move(items);
    frameStale_ = true;
    update();
}

void ViewportWidget::setOverlay(std::function<void(QPainter&, const QSize&)> painter)
{
    overlay_ = std::move(painter);
    update();
}

bool ViewportWidget::project(const Vec3& world, QPointF& position) const
{
    const double w = std::max(1, width()), h = std::max(1, height());
    const Eigen::Vector4d clip = camera_.projectionMatrix(w / h) * camera_.viewMatrix() * Eigen::Vector4d(world.x(), world.y(), world.z(), 1.0);
    if (clip.w() <= 1e-9)
        return false;
    position = QPointF((clip.x() / clip.w() * 0.5 + 0.5) * w, (0.5 - clip.y() / clip.w() * 0.5) * h);
    return true;
}

Id ViewportWidget::objectAt(const QPoint& position)
{
    if (frameStale_)
        rebuildFrame();
    const double w = std::max(1, width());
    const double h = std::max(1, height());
    const double ndcX = 2.0 * (position.x() + 0.5) / w - 1.0;
    const double ndcY = 1.0 - 2.0 * (position.y() + 0.5) / h;
    return bridge_.pick(camera_.pickRay(ndcX, ndcY, w / h));
}

void ViewportWidget::mousePressEvent(QMouseEvent* event)
{
    pressPosition_ = lastPosition_ = event->pos();
    dragging_ = false;
}

void ViewportWidget::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint delta = event->pos() - lastPosition_;
    if (!dragging_ && (event->pos() - pressPosition_).manhattanLength() < QApplication::startDragDistance())
        return;
    dragging_ = true;
    lastPosition_ = event->pos();

    if (event->buttons() & Qt::LeftButton) {
        camera_.orbit(-delta.x() * 0.008, delta.y() * 0.008);
    } else if (event->buttons() & (Qt::RightButton | Qt::MiddleButton)) {
        const double h = std::max(1, height());
        camera_.pan(delta.x() / h, delta.y() / h);
    }
    update();
}

void ViewportWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (!dragging_ && event->button() == Qt::LeftButton && controller_) {
        const Id id = objectAt(event->pos());
        const bool toggle = event->modifiers() & Qt::ControlModifier;
        if (toggle) {
            if (!id.isNull())
                controller_->select(id, true);
        } else {
            controller_->select(id);
        }
    }
    dragging_ = false;
}

void ViewportWidget::wheelEvent(QWheelEvent* event)
{
    const double steps = event->angleDelta().y() / 120.0;
    camera_.zoom(std::pow(0.88, steps));
    update();
}

void ViewportWidget::setGridVisible(bool visible)
{
    renderer_.grid().showGrid = visible;
    update();
}

void ViewportWidget::setAxesVisible(bool visible)
{
    renderer_.grid().showAxes = visible;
    update();
}

void ViewportWidget::frameAll()
{
    if (frameStale_)
        rebuildFrame();
    if (frame_.bounds.isValid())
        camera_.frame(frame_.bounds);
    else
        camera_.reset();
    update();
}

resonant::Aabb ViewportWidget::sceneBounds()
{
    if (frameStale_)
        rebuildFrame();
    return frame_.bounds;
}

void ViewportWidget::frameBox(const resonant::Aabb& box)
{
    if (box.isValid())
        camera_.frame(box);
    update();
}

void ViewportWidget::frameSelection()
{
    if (frameStale_)
        rebuildFrame();
    if (frame_.selectionBounds.isValid())
        camera_.frame(frame_.selectionBounds);
    else
        frameAll();
    update();
}

void ViewportWidget::resetCamera()
{
    camera_.reset();
    update();
}

void ViewportWidget::viewTop()
{
    camera_.yaw = -units::pi / 2.0;
    camera_.pitch = units::degreesToRadians(89.0);
    update();
}

void ViewportWidget::viewFront()
{
    camera_.yaw = -units::pi / 2.0;  // eye on the -Y side, looking along +Y
    camera_.pitch = 0.0;
    update();
}

void ViewportWidget::viewRight()
{
    camera_.yaw = 0.0;  // eye on the +X side, looking along -X
    camera_.pitch = 0.0;
    update();
}
