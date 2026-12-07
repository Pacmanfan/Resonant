#include "OpticalSceneView.h"

#include "fabrication/ReliefExport.h"

#include <QMouseEvent>
#include <QOpenGLContext>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <memory>

namespace lumaforge {

namespace optics = resonant::optics;
namespace render = resonant::render;
using resonant::Aabb;
using resonant::Mat4;
using resonant::TriangleMesh;

namespace {

// Scene frame (light +z, image up +y) to the view's world (x along the light, z up).
Vec3 toWorld(const Vec3& p)
{
    return {p.z(), p.x(), p.y()};
}

Mat4 sceneToWorld()
{
    Mat4 m = Mat4::Zero();
    m(0, 2) = 1;
    m(1, 0) = 1;
    m(2, 1) = 1;
    m(3, 3) = 1;
    return m;
}

void addLine(SceneDrawing& d, const Vec3& a, const Vec3& b, const Eigen::Vector4f& color)
{
    render::LineItem l;
    l.from = toWorld(a);
    l.to = toWorld(b);
    l.color = color;
    d.lines.push_back(l);
    d.bounds.extend(l.from);
    d.bounds.extend(l.to);
}

void addOutline(SceneDrawing& d, const Vec3& center, const Vec3& u, const Vec3& v, double width, double height, const Eigen::Vector4f& color)
{
    const Vec3 a = center - 0.5 * width * u - 0.5 * height * v, b = center + 0.5 * width * u - 0.5 * height * v;
    const Vec3 c = center + 0.5 * width * u + 0.5 * height * v, e = center - 0.5 * width * u + 0.5 * height * v;
    addLine(d, a, b, color);
    addLine(d, b, c, color);
    addLine(d, c, e, color);
    addLine(d, e, a, color);
}

void addMesh(SceneDrawing& d, const optics::OpticalSurface& surface, const Eigen::Vector4f& color)
{
    auto mesh = std::make_shared<TriangleMesh>(surface.tessellate(surface.shape() == optics::SurfaceShape::Plane ? 2 : 65));
    if (mesh->empty())
        return;
    const Aabb box = mesh->bounds();
    d.bounds.extend(toWorld(box.min));
    d.bounds.extend(toWorld(box.max));
    render::DrawItem item;
    item.mesh = std::move(mesh);
    item.model = sceneToWorld();
    item.color = color;
    d.meshes.push_back(std::move(item));
    ++d.surfaces;
}

}  // namespace

Eigen::Vector4f wavelengthColor(double wavelength, float alpha)
{
    const double nm = wavelength * 1e9;
    double r = 0, g = 0, b = 0;
    if (nm < 440)
        r = (440 - nm) / 60, b = 1;
    else if (nm < 490)
        g = (nm - 440) / 50, b = 1;
    else if (nm < 510)
        g = 1, b = (510 - nm) / 20;
    else if (nm < 580)
        r = (nm - 510) / 70, g = 1;
    else if (nm < 645)
        r = 1, g = (645 - nm) / 65;
    else
        r = 1;
    auto c = [](double v) { return float(std::clamp(0.25 + 0.75 * v, 0.0, 1.0)); };
    return {c(r), c(g), c(b), alpha};
}

Eigen::Vector4f solidRoleColor(const std::string& role)
{
    if (role == "optic")
        return {0.55f, 0.78f, 0.95f, 1.0f};
    if (role == "mold")
        return {0.86f, 0.62f, 0.36f, 1.0f};
    if (role == "master")
        return {0.93f, 0.82f, 0.45f, 1.0f};
    if (role == "mold-box")
        return {0.62f, 0.64f, 0.68f, 1.0f};
    if (role == "parting-plate")
        return {0.55f, 0.8f, 0.6f, 1.0f};
    return {0.7f, 0.72f, 0.75f, 1.0f};
}

SceneDrawing geometryDrawing(const GeneratedGeometry& geometry)
{
    SceneDrawing d;
    double x = 0.0;
    for (const auto& s : geometry.result.solids) {
        const auto& solid = s.solid;
        if (solid.triangles.empty())
            continue;
        Aabb box;
        for (const Vec3& p : solid.positions)
            box.extend(p);
        const double gap = 0.15 * std::max(box.size().x(), 0.01);
        const Vec3 offset(x - box.min.x() + (d.meshes.empty() ? 0.0 : gap), -box.center().y(), 0.0);
        x = offset.x() + box.max.x();
        auto mesh = std::make_shared<TriangleMesh>();
        mesh->positions.reserve(3 * solid.triangles.size());
        mesh->normals.reserve(3 * solid.triangles.size());
        mesh->indices.reserve(3 * solid.triangles.size());
        for (const auto& t : solid.triangles) {
            const Vec3 a = solid.positions[t[0]], b = solid.positions[t[1]], c = solid.positions[t[2]];
            const Vec3 n = (b - a).cross(c - a);
            if (n.norm() <= 0.0)
                continue;
            const Vec3 unit = n.normalized();
            const std::uint32_t i = mesh->addVertex(a + offset, unit), j = mesh->addVertex(b + offset, unit), k = mesh->addVertex(c + offset, unit);
            mesh->addTriangle(i, j, k);
        }
        if (mesh->empty())
            continue;
        d.bounds.extend(box.min + offset);
        d.bounds.extend(box.max + offset);
        render::DrawItem item;
        item.mesh = std::move(mesh);
        item.color = solidRoleColor(s.role);
        d.meshes.push_back(std::move(item));
        ++d.surfaces;
    }
    return d;
}

SceneDrawing reliefDrawing(const resonant::fabrication::MicroRelief& relief, double exaggeration, double* used, std::size_t maxSide)
{
    SceneDrawing d;
    if (relief.nx < 2 || relief.ny < 2 || relief.height.size() != relief.nx * relief.ny)
        return d;
    const std::size_t step = std::max<std::size_t>(1, (std::max(relief.nx, relief.ny) + maxSide - 1) / std::max<std::size_t>(1, maxSide));
    resonant::fabrication::MicroRelief shown;
    shown.nx = std::max<std::size_t>(2, relief.nx / step);
    shown.ny = std::max<std::size_t>(2, relief.ny / step);
    shown.dx = relief.dx * static_cast<double>(step);
    shown.dy = relief.dy * static_cast<double>(step);
    shown.name = relief.name;
    shown.height.resize(shown.nx * shown.ny);
    const auto [lo, hi] = std::minmax_element(relief.height.begin(), relief.height.end());
    const double depth = *hi - *lo;
    const double width = std::max(static_cast<double>(shown.nx) * shown.dx, static_cast<double>(shown.ny) * shown.dy);
    const double factor = exaggeration > 0.0 ? exaggeration : (depth > 0.0 ? width / (12.0 * depth) : 1.0);
    if (used)
        *used = factor;
    for (std::size_t j = 0; j < shown.ny; ++j)
        for (std::size_t i = 0; i < shown.nx; ++i)
            shown.height[i + shown.nx * j] = (relief.at(std::min(i * step, relief.nx - 1), std::min(j * step, relief.ny - 1)) - *lo) * factor;
    auto solid = resonant::fabrication::reliefSolid(shown, 0.02 * width);
    if (!solid)
        return d;
    const auto& s = solid.value();
    auto mesh = std::make_shared<TriangleMesh>();
    mesh->positions.reserve(3 * s.triangles.size());
    mesh->normals.reserve(3 * s.triangles.size());
    mesh->indices.reserve(3 * s.triangles.size());
    Aabb box;
    for (const auto& t : s.triangles) {
        const Vec3 a = s.positions[t[0]], b = s.positions[t[1]], c = s.positions[t[2]];
        const Vec3 n = (b - a).cross(c - a);
        if (n.norm() <= 0.0)
            continue;
        const Vec3 unit = n.normalized();
        const std::uint32_t i = mesh->addVertex(a, unit), j = mesh->addVertex(b, unit), k = mesh->addVertex(c, unit);
        mesh->addTriangle(i, j, k);
        box.extend(a);
        box.extend(b);
        box.extend(c);
    }
    if (mesh->empty())
        return d;
    d.bounds = box;
    render::DrawItem item;
    item.mesh = std::move(mesh);
    item.color = Eigen::Vector4f(0.62f, 0.78f, 0.95f, 1.0f);
    d.meshes.push_back(std::move(item));
    d.surfaces = 1;
    return d;
}

SceneDrawing sceneDrawing(const PreparedSimulation& prepared, const std::vector<RaySegment>& rays)
{
    SceneDrawing d;
    const optics::CompiledScene& scene = prepared.compiled;
    for (const optics::OpticalBoundary& b : scene.boundaries) {
        Eigen::Vector4f color(0.55f, 0.78f, 0.95f, 1.0f);
        if (b.kind == "mirror")
            color = {0.82f, 0.84f, 0.88f, 1.0f};
        else if (b.kind == "absorber")
            color = {0.18f, 0.18f, 0.2f, 1.0f};
        addMesh(d, b.surface, color);
    }
    for (const optics::OpticalTarget& t : scene.targets)
        addMesh(d, t.surface, {0.42f, 0.42f, 0.40f, 1.0f});

    // The intended image on the projection surface.
    const ScreenFrame& s = prepared.built.screen;
    const Vec3 w = s.normal.normalized(), v = s.up.normalized(), u = v.cross(w).normalized();
    addOutline(d, s.center + 1e-4 * w, u, v, s.imageWidth, s.imageHeight, {0.95f, 0.75f, 0.25f, 1.0f});

    // The light: its aperture or emitter, and its axis.
    const Eigen::Vector4f warm(1.0f, 0.86f, 0.35f, 1.0f);
    for (const optics::OpticalSource& src : scene.sources) {
        const Vec3 dir = src.direction.normalized();
        Vec3 up = src.up - src.up.dot(dir) * dir;
        if (up.norm() < 1e-9)
            up = std::abs(dir.y()) < 0.9 ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
        up.normalize();
        const Vec3 side = up.cross(dir).normalized();
        const double size = std::max({src.apertureWidth, src.apertureHeight, 2 * src.waist, 0.005});
        if (src.kind == optics::SourceKind::Laser)
            addOutline(d, src.position, side, up, 2 * src.waist, 2 * src.waist, warm);
        else
            addOutline(d, src.position, side, up, std::max(src.apertureWidth, 0.002),
                       std::max(src.apertureShape == "disc" ? src.apertureWidth : src.apertureHeight, 0.002), warm);
        addLine(d, src.position, src.position + 0.6 * size * dir, warm);
    }

    // Rays in their wavelength's colour; a broad spectrum's rays are paled towards white, so
    // white light reads as white light with the colours of its parts.
    const bool broadband = !scene.sources.empty() && !scene.sources.front().spectrum.isDiscrete();
    for (const RaySegment& r : rays) {
        Eigen::Vector4f c = wavelengthColor(r.wavelength, float(0.08 + 0.92 * std::clamp(r.power, 0.0, 1.0)));
        if (broadband)
            for (int k = 0; k < 3; ++k)
                c[k] = 0.35f * c[k] + 0.65f;
        addLine(d, r.from, r.to, c);
        ++d.raySegments;
    }
    return d;
}

OpticalSceneView::OpticalSceneView(QWidget* parent) : QOpenGLWidget(parent)
{
    setObjectName(QStringLiteral("opticalSceneView"));
    setAccessibleName(QStringLiteral("Optical setup in 3D"));
    setMinimumSize(320, 240);
    renderer_.grid().showGrid = false;
    renderer_.grid().showAxes = false;
    renderer_.background = Eigen::Vector3f(0.07f, 0.08f, 0.10f);
}

OpticalSceneView::~OpticalSceneView()
{
    // QOpenGLWidget destroys its context after this destructor has run; the context's
    // aboutToBeDestroyed must not reach this object then.
    disconnect(contextConnection_);
    release();
}

void OpticalSceneView::setDrawing(SceneDrawing drawing, bool frame)
{
    drawing_ = std::move(drawing);
    stale_ = true;
    if (frame)
        resetView();
    update();
}

void OpticalSceneView::resetView()
{
    camera_.reset();
    // From the side of the light's path, a little above and behind the light: the light runs
    // from left to right towards the surface.
    camera_.yaw = -1.95;
    camera_.pitch = 0.42;
    if (drawing_.bounds.isValid())
        camera_.frame(drawing_.bounds);
    update();
}

void OpticalSceneView::initializeGL()
{
    disconnect(contextConnection_);
    contextConnection_ = connect(context(), &QOpenGLContext::aboutToBeDestroyed, this, &OpticalSceneView::release);
    if (renderer_.initialize(context())) {
        error_.clear();
        stale_ = true;
    } else {
        error_ = QString::fromStdString(renderer_.lastError());
        emit graphicsFailed(error_);
    }
}

void OpticalSceneView::release()
{
    if (!renderer_.isInitialized())
        return;
    makeCurrent();
    renderer_.shutdown();
    doneCurrent();
}

void OpticalSceneView::resizeGL(int width, int height)
{
    const qreal ratio = devicePixelRatioF();
    renderer_.resize(int(width * ratio), int(height * ratio));
}

void OpticalSceneView::upload()
{
    renderer_.meshes().setItems(drawing_.meshes);
    renderer_.lines().setLines(drawing_.lines);
    stale_ = false;
}

void OpticalSceneView::paintGL()
{
    if (!renderer_.isInitialized())
        return;
    if (stale_)
        upload();
    renderer_.render(camera_);
}

void OpticalSceneView::mousePressEvent(QMouseEvent* event)
{
    last_ = event->position().toPoint();
}

void OpticalSceneView::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint p = event->position().toPoint();
    const QPoint delta = p - last_;
    last_ = p;
    if (event->buttons() & Qt::LeftButton)
        camera_.orbit(-0.01 * delta.x(), 0.01 * delta.y());
    else if (event->buttons() & (Qt::RightButton | Qt::MiddleButton))
        camera_.pan(-double(delta.x()) / std::max(1, height()), double(delta.y()) / std::max(1, height()));
    update();
}

void OpticalSceneView::wheelEvent(QWheelEvent* event)
{
    camera_.zoom(event->angleDelta().y() > 0 ? 0.85 : 1.0 / 0.85);
    update();
}

}  // namespace lumaforge
