#include "BellPresentationController.h"

#include "DocumentController.h"
#include "ViewportWidget.h"
#include "coupling/ElectricBellSpatial.h"
#include "coupling/ElectricBellWorkspace.h"
#include "demo/Demo.h"
#include "foundation/Log.h"
#include "geometry/Geometry.h"
#include "project/ProjectSerializer.h"

#include <QDir>
#include <QFile>
#include <QPainter>
#include <QLinearGradient>
#include <QPainterPath>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>

using namespace resonant;
using namespace resonant::coupling;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

// A value with an SI prefix and `digits` significant figures: "19.8 µm", "2.90 µW", "224 Hz".
QString si(double value, const QString& unit, int digits = 3)
{
    if (!std::isfinite(value))
        return QStringLiteral("-");
    if (value == 0.0)
        return QStringLiteral("0 ") + unit;
    static const std::pair<int, const char*> prefixes[] = {{-12, "p"}, {-9, "n"}, {-6, "µ"}, {-3, "m"}, {0, ""}, {3, "k"}, {6, "M"}, {9, "G"}};
    const double magnitude = std::abs(value);
    int exponent = 0;
    for (const auto& [e, p] : prefixes)
        if (magnitude >= std::pow(10.0, e) * 0.9995)
            exponent = e;
    if (magnitude < 1e-12)
        exponent = -12;
    const double mantissa = value / std::pow(10.0, exponent);
    const int before = std::abs(mantissa) >= 100.0 ? 3 : std::abs(mantissa) >= 10.0 ? 2 : 1;
    const int decimals = std::max(0, digits - before);
    const char* prefix = "";
    for (const auto& [e, p] : prefixes)
        if (e == exponent)
            prefix = p;
    return QStringLiteral("%1 %2%3").arg(mantissa, 0, 'f', decimals).arg(QString::fromUtf8(prefix), unit);
}

QString percent(double fraction, int decimals = 1)
{
    return QStringLiteral("%1 %").arg(100.0 * fraction, 0, 'f', decimals);
}

QColor rgb(const Eigen::Vector3f& c, int alpha = 255)
{
    return QColor::fromRgbF(std::clamp(c.x(), 0.0f, 1.0f), std::clamp(c.y(), 0.0f, 1.0f), std::clamp(c.z(), 0.0f, 1.0f), alpha / 255.0f);
}

render::CameraPose poseOf(const json& c, const render::CameraPose& base)
{
    render::CameraPose q = base;
    if (c.contains("yaw"))
        q.yaw = c["yaw"].get<double>() * kPi / 180.0;
    if (c.contains("pitch"))
        q.pitch = c["pitch"].get<double>() * kPi / 180.0;
    if (c.contains("distance"))
        q.distance = c["distance"].get<double>();
    if (c.contains("target") && c["target"].is_array() && c["target"].size() == 3)
        q.target = Vec3(c["target"][0].get<double>(), c["target"][1].get<double>(), c["target"][2].get<double>());
    return q;
}

// A box mesh between two corners, flat-shaded.
std::shared_ptr<TriangleMesh> boxMesh(const Vec3& a, const Vec3& b)
{
    auto mesh = std::make_shared<TriangleMesh>();
    const Vec3 lo = a.cwiseMin(b), hi = a.cwiseMax(b);
    const auto face = [&](const Vec3& n, const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3) {
        const auto i0 = mesh->addVertex(p0, n), i1 = mesh->addVertex(p1, n), i2 = mesh->addVertex(p2, n), i3 = mesh->addVertex(p3, n);
        mesh->addTriangle(i0, i1, i2);
        mesh->addTriangle(i0, i2, i3);
    };
    const Vec3 c[8] = {{lo.x(), lo.y(), lo.z()}, {hi.x(), lo.y(), lo.z()}, {hi.x(), hi.y(), lo.z()}, {lo.x(), hi.y(), lo.z()},
                       {lo.x(), lo.y(), hi.z()}, {hi.x(), lo.y(), hi.z()}, {hi.x(), hi.y(), hi.z()}, {lo.x(), hi.y(), hi.z()}};
    face(Vec3(0, 0, -1), c[0], c[3], c[2], c[1]);
    face(Vec3(0, 0, 1), c[4], c[5], c[6], c[7]);
    face(Vec3(0, -1, 0), c[0], c[1], c[5], c[4]);
    face(Vec3(0, 1, 0), c[3], c[7], c[6], c[2]);
    face(Vec3(-1, 0, 0), c[0], c[4], c[7], c[3]);
    face(Vec3(1, 0, 0), c[1], c[2], c[6], c[5]);
    return mesh;
}

std::shared_ptr<TriangleMesh> primitive(const char* kind, std::initializer_list<std::pair<const char*, double>> parameters)
{
    auto g = Geometry::create(kind);
    if (!g.ok())
        return std::make_shared<TriangleMesh>();
    Geometry geometry = g.take();
    for (const auto& [key, value] : parameters)
        (void)geometry.setParameter(key, value);
    return std::make_shared<TriangleMesh>(geometry.tessellate({48}));
}

Eigen::Matrix4d placed(const Vec3& at, const Eigen::Matrix3d& rotation = Eigen::Matrix3d::Identity())
{
    Eigen::Matrix4d m = Eigen::Matrix4d::Identity();
    m.block<3, 3>(0, 0) = rotation;
    m.block<3, 1>(0, 3) = at;
    return m;
}

// The largest |value| of a series.
template <class T, class F>
double largest(const std::vector<T>& v, F f)
{
    double m = 0.0;
    for (const T& x : v)
        m = std::max(m, std::abs(f(x)));
    return m;
}

// A "nice" number at or below x: 1, 2, 2.5 or 5 times a power of ten.
double niceBelow(double x)
{
    if (!(x > 0.0))
        return 1.0;
    const double decade = std::pow(10.0, std::floor(std::log10(x)));
    for (const double step : {5.0, 2.5, 2.0, 1.0})
        if (step * decade <= x)
            return step * decade;
    return decade;
}

// --- the overlay's look ---------------------------------------------------------------

struct Look {
    double k = 1.0;
    QFont small, normal, large, title, mono, monoSmall;
    QColor ink{232, 238, 245}, dim{150, 165, 182}, accent{255, 209, 64}, warn{255, 120, 90}, cool{110, 190, 255}, green{140, 230, 160},
        violet{200, 150, 255}, panel{8, 12, 20, 178};
    int margin = 26;
    int px(double v) const { return static_cast<int>(std::lround(v * k)); }
};

Look lookFor(const QFont& base, const QSize& size)
{
    Look l;
    l.k = std::clamp(size.height() / 900.0, 0.6, 2.2);
    l.small = base;
    l.small.setPixelSize(l.px(14));
    l.normal = base;
    l.normal.setPixelSize(l.px(17));
    l.large = base;
    l.large.setPixelSize(l.px(30));
    l.large.setLetterSpacing(QFont::AbsoluteSpacing, 2.0 * l.k);
    l.title = base;
    l.title.setPixelSize(l.px(21));
    l.mono = QFont(QStringLiteral("monospace"));
    l.mono.setStyleHint(QFont::Monospace);
    l.mono.setPixelSize(l.px(14));
    l.monoSmall = l.mono;
    l.monoSmall.setPixelSize(l.px(12));
    l.margin = l.px(26);
    return l;
}

void panelBox(QPainter& p, const Look& l, const QRectF& r)
{
    p.setPen(Qt::NoPen);
    p.setBrush(l.panel);
    p.drawRoundedRect(r, l.px(6), l.px(6));
}

struct Series {
    std::vector<QPointF> points;  // in data units
    QColor color;
    QString name;
    double width = 1.6;
    bool dashed = false;
};

struct Marker {
    double x = 0.0;
    QString label;
    QColor color;
};

// A plot in a panel: axes, ticks at the ends, the series, vertical markers and a cursor.
void plot(QPainter& p, const Look& l, const QRectF& outer, const QString& title, const QString& xUnit, const QString& yUnit, double x0, double x1,
          double y0, double y1, const std::vector<Series>& series, const std::vector<Marker>& markers = {}, std::optional<double> cursor = {},
          bool logX = false, const std::function<QString(double)>& xText = {}, const std::function<QString(double)>& yText = {})
{
    panelBox(p, l, outer);
    const QRectF r = outer.adjusted(l.px(54), l.px(34), -l.px(16), -l.px(40));
    const auto X = [&](double x) {
        const double t = logX ? (std::log10(x) - std::log10(x0)) / (std::log10(x1) - std::log10(x0)) : (x - x0) / (x1 - x0);
        return r.left() + r.width() * std::clamp(t, -0.02, 1.02);
    };
    const auto Y = [&](double y) { return r.bottom() - r.height() * std::clamp((y - y0) / (y1 - y0), -0.05, 1.05); };
    p.setFont(l.small);
    p.setPen(l.ink);
    p.drawText(QPointF(outer.left() + l.px(12), outer.top() + l.px(22)), title);
    p.setPen(QPen(l.dim, 1));
    p.drawLine(QPointF(r.left(), r.bottom()), QPointF(r.right(), r.bottom()));
    p.drawLine(QPointF(r.left(), r.top()), QPointF(r.left(), r.bottom()));
    if (y0 < 0.0 && y1 > 0.0) {
        p.setPen(QPen(QColor(90, 100, 115), 1, Qt::DotLine));
        p.drawLine(QPointF(r.left(), Y(0.0)), QPointF(r.right(), Y(0.0)));
    }
    p.setFont(l.monoSmall);
    p.setPen(l.dim);
    const auto xt = [&](double x) { return xText ? xText(x) : QString::number(x, 'g', 4); };
    const auto yt = [&](double y) { return yText ? yText(y) : QString::number(y, 'g', 3); };
    p.drawText(QPointF(r.left(), r.bottom() + l.px(16)), xt(x0));
    const QString right = xt(x1) + QStringLiteral("  ") + xUnit;
    p.drawText(QPointF(r.right() - p.fontMetrics().horizontalAdvance(right), r.bottom() + l.px(16)), right);
    p.drawText(QRectF(outer.left() + l.px(2), r.top() - l.px(8), l.px(50), l.px(16)), Qt::AlignRight | Qt::AlignVCenter, yt(y1));
    p.drawText(QRectF(outer.left() + l.px(2), r.bottom() - l.px(8), l.px(50), l.px(16)), Qt::AlignRight | Qt::AlignVCenter, yt(y0));
    if (!yUnit.isEmpty())
        p.drawText(QPointF(r.left() + l.px(4), r.top() - l.px(4)), yUnit);
    for (size_t i = 0; i < markers.size(); ++i) {
        const Marker& m = markers[i];
        p.setPen(QPen(m.color, 1, Qt::DashLine));
        p.drawLine(QPointF(X(m.x), r.top()), QPointF(X(m.x), r.bottom()));
        p.setPen(m.color);
        // Staggered, and on the side with room, so neighbouring markers' labels do not overlap.
        const double width = p.fontMetrics().horizontalAdvance(m.label);
        const bool left = X(m.x) + width + l.px(6) > r.right();
        p.drawText(QPointF(left ? X(m.x) - width - l.px(4) : X(m.x) + l.px(4), r.top() + l.px(11) + double(i) * l.px(14)), m.label);
    }
    p.save();
    p.setClipRect(r.adjusted(-2, -4, 2, 4));
    for (const Series& s : series) {
        if (s.points.size() < 2)
            continue;
        QPainterPath path;
        for (size_t i = 0; i < s.points.size(); ++i) {
            const QPointF q(X(s.points[i].x()), Y(s.points[i].y()));
            i == 0 ? path.moveTo(q) : path.lineTo(q);
        }
        p.setPen(QPen(s.color, s.width * l.k, s.dashed ? Qt::DashLine : Qt::SolidLine));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }
    p.restore();
    if (cursor) {
        p.setPen(QPen(l.ink, 1, Qt::DashLine));
        p.drawLine(QPointF(X(*cursor), r.top()), QPointF(X(*cursor), r.bottom()));
    }
    // The legend, under the plot.
    double x = r.left();
    p.setFont(l.small);
    for (const Series& s : series) {
        if (s.name.isEmpty())
            continue;
        p.setPen(QPen(s.color, 2.0 * l.k, s.dashed ? Qt::DashLine : Qt::SolidLine));
        p.drawLine(QPointF(x, r.bottom() + l.px(30)), QPointF(x + l.px(18), r.bottom() + l.px(30)));
        p.setPen(l.ink);
        p.drawText(QPointF(x + l.px(24), r.bottom() + l.px(34)), s.name);
        x += l.px(36) + p.fontMetrics().horizontalAdvance(s.name);
    }
}

// Rows of "label   value" in a panel.
QRectF table(QPainter& p, const Look& l, const QPointF& topLeft, const QStringList& rows, const QString& heading = {}, bool alignRight = false,
             double right = 0.0)
{
    p.setFont(l.mono);
    int width = heading.isEmpty() ? 0 : QFontMetrics(l.normal).horizontalAdvance(heading);
    for (const QString& row : rows)
        width = std::max(width, p.fontMetrics().horizontalAdvance(row));
    const int rowHeight = l.px(21);
    const double h = rowHeight * rows.size() + l.px(18) + (heading.isEmpty() ? 0 : l.px(26));
    const double w = width + l.px(28);
    const QRectF box(alignRight ? right - w : topLeft.x(), topLeft.y(), w, h);
    panelBox(p, l, box);
    double y = box.top() + l.px(24);
    if (!heading.isEmpty()) {
        p.setFont(l.normal);
        p.setPen(l.accent);
        p.drawText(QPointF(box.left() + l.px(14), y), heading);
        y += l.px(26);
        p.setFont(l.mono);
    }
    for (const QString& row : rows) {
        p.setPen(row.startsWith(QStringLiteral("  ")) ? l.dim : l.ink);
        p.drawText(QPointF(box.left() + l.px(14), y), row);
        y += rowHeight;
    }
    return box;
}

// A note under a panel, wrapped to its width.
void footnote(QPainter& p, const Look& l, const QRectF& panel, const QString& text)
{
    p.setFont(l.small);
    p.setPen(l.dim);
    p.drawText(QRectF(panel.left() + l.px(4), panel.bottom() + l.px(6), panel.width() - l.px(8), l.px(48)), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, text);
}

QString row(const QString& label, const QString& value, int width = 26)
{
    return QStringLiteral("%1%2").arg(label, -width).arg(value);
}

}  // namespace

// --- the calculation as a background job ---------------------------------------------------

class BellDemonstrationJob final : public Job {
public:
    explicit BellDemonstrationJob(ElectricBellSystem system) : system_(std::move(system)) {}
    std::string name() const override { return "The Electric Bell: the demonstration's calculation"; }
    JobEnd run(JobContext& context) override
    {
        context.reportProgress(0.05, "solving the chain, the sweeps and the response from rest");
        auto r = computeBellDemonstration(system_);
        if (!r.ok())
            return JobEnd::failed(r.message());
        result = std::make_shared<const BellDemonstration>(r.take());
        context.reportProgress(1.0, "done");
        return JobEnd::completed("calculated in " + std::to_string(result->seconds) + " s");
    }
    std::shared_ptr<const BellDemonstration> result;

private:
    ElectricBellSystem system_;
};

// --- construction ----------------------------------------------------------------------------

BellPresentationController::BellPresentationController(DocumentController* document, ViewportWidget* viewport, QObject* parent)
    : QObject(parent), document_(document), viewport_(viewport), fieldSamples_(std::make_shared<std::vector<float>>())
{
    timer_.setInterval(16);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &BellPresentationController::tick);
    connect(document_, &DocumentController::projectReplaced, this, &BellPresentationController::reload);
    connect(document_, &DocumentController::jobChanged, this, &BellPresentationController::onJobChanged);
    // The documented playback hook of the demonstrations (docs/demos/LIVING_WAVE_ENGINE.md): segments
    // play this many times faster; no result and no simulated time shown changes.
    bool ok = false;
    const double faster = qEnvironmentVariable("RESONANT_WAVE_PLAYBACK_SCALE").toDouble(&ok);
    if (ok && faster > 0.0)
        segmentTimeScale_ = faster;
    reload();
}

BellPresentationController::~BellPresentationController() = default;

void BellPresentationController::setStatus(const QString& text)
{
    status_ = text;
    emit changed();
}

size_t BellPresentationController::fingerprintOf(const ElectricBellSystem& system) const
{
    return std::hash<std::string>{}(system.toJson().dump());
}

void BellPresentationController::reload()
{
    if (pending_) {
        document_->cancelJob(pendingId_);
        pending_.reset();
    }
    if (active_)
        setActive(false);
    system_.reset();
    problem_.clear();
    segment_.reset();
    auto workspace = bellWorkspaceOf(document_->project());
    if (!workspace.ok())
        problem_ = qs(workspace.message());
    else if (workspace.value().systems.empty())
        problem_ = QStringLiteral("the project holds no Electric Bell system (project extension \"electricBell\")");
    else
        system_ = workspace.value().systems.front();
    setStatus(system_ ? QStringLiteral("%1: not calculated yet").arg(qs(system_->name)) : problem_);
    // The calculation takes well under a second: it starts in the background as soon as a project with
    // an Electric Bell is opened, so a presentation never waits for it (nothing is shown until asked).
    if (system_)
        prepare();
}

bool BellPresentationController::isCurrent() const
{
    return data_ && system_ && dataFingerprint_ == fingerprintOf(*system_);
}

bool BellPresentationController::prepare()
{
    if (!system_) {
        setStatus(problem_);
        return false;
    }
    if (pending_)
        return true;
    if (isCurrent()) {
        setStatus(QStringLiteral("calculated in this run (%1 s)").arg(data_->seconds, 0, 'f', 2));
        emit preparationFinished(true);
        return true;
    }
    pending_ = std::make_shared<BellDemonstrationJob>(*system_);
    pendingId_ = document_->submitJob(pending_);
    setStatus(QStringLiteral("calculating the chain, its sweeps and its response from rest ..."));
    return true;
}

void BellPresentationController::cancel()
{
    if (pending_)
        document_->cancelJob(pendingId_);
}

void BellPresentationController::onJobChanged(const JobInfo& info)
{
    if (!pending_ || info.id != pendingId_ || !isFinished(info.state))
        return;
    const std::shared_ptr<BellDemonstrationJob> job = std::move(pending_);
    pending_.reset();
    if (info.state != JobState::Completed || !job->result) {
        setStatus(QStringLiteral("the calculation failed: %1").arg(qs(info.message)));
        emit preparationFinished(false);
        return;
    }
    data_ = job->result;
    dataFingerprint_ = fingerprintOf(data_->system);
    // The deflection is drawn larger than calculated, by one factor for the whole demonstration:
    // the reference tip amplitude shown as about a sixth of the length.
    const double tip = std::abs(data_->drive.tipDisplacement);
    exaggeration_ = tip > 0.0 ? niceBelow(data_->system.resonator.length / 6.0 / tip) : 1.0;
    // The field's grid: a box in front of the mounting around the face and the source.
    const ElectricBellSystem& s = data_->system;
    const Vec3 n = s.resonator.normal.normalized();
    const Vec3 axis = s.resonator.axis.normalized();
    const Vec3 across = n.cross(axis).normalized();
    const Vec3 centre = s.resonator.faceCentre();
    // About one and a half wavelengths up and three across, so the wavefronts and their reflection show;
    // the V axis points to the camera's side, so cutting it at the middle opens the box at the source's plane.
    const double wavelength = data_->description.wavelength > 0.0 ? data_->description.wavelength : 1.0;
    const double height = std::max(1.6 * wavelength, 2.0 * std::abs((s.source.position - centre).dot(n)));
    const double half = 1.3 * wavelength;
    fieldFrame_ = acoustics::GridFrame{};
    fieldFrame_.origin = centre - half * axis + half * across + 0.002 * n;
    fieldFrame_.axisU = 2.0 * half * axis;
    fieldFrame_.axisV = -2.0 * half * across;
    fieldFrame_.axisW = height * n;
    fieldFrame_.nu = 96;
    fieldFrame_.nv = 96;
    fieldFrame_.nw = 64;
    // One colour scale for the whole demonstration: the blocked pressure's amplitude at the face.
    fieldScale_ = std::max(1e-9, std::abs(data_->acoustic.load.blockedPressure));
    buildParts();
    setStatus(QStringLiteral("calculated in this run (%1 s)").arg(data_->seconds, 0, 'f', 2));
    logInfo("bell", "the Electric Bell demonstration calculated in " + std::to_string(data_->seconds) + " s");
    if (active_) {
        applyScene();
        applyFrame();
    }
    emit preparationFinished(true);
}

// --- presentation ------------------------------------------------------------------------------

const char* BellPresentationController::sceneName(Scene scene)
{
    switch (scene) {
    case Scene::Overview: return "overview";
    case Scene::Excitation: return "excitation";
    case Scene::Mechanics: return "mechanics";
    case Scene::Transducer: return "transducer";
    case Scene::Electrical: return "electrical";
    case Scene::Energy: return "energy";
    case Scene::Exploration: return "exploration";
    case Scene::Conclusion: return "conclusion";
    }
    return "";
}

std::optional<BellPresentationController::Scene> BellPresentationController::sceneOf(const std::string& name)
{
    for (Scene s : {Scene::Overview, Scene::Excitation, Scene::Mechanics, Scene::Transducer, Scene::Electrical, Scene::Energy, Scene::Exploration,
                    Scene::Conclusion})
        if (name == sceneName(s))
            return s;
    return std::nullopt;
}

void BellPresentationController::setActive(bool active)
{
    if (active == active_)
        return;
    active_ = active;
    render::Renderer& renderer = viewport_->renderer();
    if (active_) {
        savedBackground_ = renderer.background;
        savedGrid_ = viewport_->gridVisible();
        savedAxes_ = viewport_->axesVisible();
        viewport_->setOverlay([this](QPainter& painter, const QSize& size) { paintOverlay(painter, size); });
        applyScene();
        applyFrame();
    } else {
        segment_.reset();
        timer_.stop();
        renderer.volume(0).setField({});
        renderer.background = savedBackground_;
        viewport_->setGridVisible(savedGrid_);
        viewport_->setAxesVisible(savedAxes_);
        viewport_->setOverlay(nullptr);
        viewport_->setPresentationLines({});
        viewport_->setPresentationItems({});
        viewport_->setScalarMesh(nullptr);
        viewport_->setSceneVisible(true);
    }
    emit changed();
    viewport_->update();
}

void BellPresentationController::setScene(Scene scene)
{
    scene_ = scene;
    applyScene();
    applyFrame();
    emit changed();
}

void BellPresentationController::setFieldOpacity(double opacity)
{
    fieldOpacity_ = std::clamp(opacity, 0.0, 1.0);
    applyScene();
    applyFrame();
}

void BellPresentationController::setTime(Clock clock, double seconds)
{
    clock_ = clock;
    time_ = std::max(0.0, seconds);
    applyFrame();
}

void BellPresentationController::buildParts()
{
    parts_.clear();
    if (!data_)
        return;
    const ElectricBellSystem& s = data_->system;
    // The parts, drawn from the system's definition (not from the scene's objects), so the picture is
    // always the configuration that was calculated.
    const Vec3 n = s.resonator.normal.normalized();
    const Vec3 axis = s.resonator.axis.normalized();
    const Vec3 across = n.cross(axis).normalized();
    Eigen::Matrix3d frame;
    frame.col(0) = axis;
    frame.col(1) = across;
    frame.col(2) = n;
    const Vec3 root = s.resonator.position;
    const double L = s.resonator.length, b = s.resonator.width, h = s.resonator.thickness();
    std::vector<render::DrawItem> items;
    const Eigen::Vector4f baffleColor(0.085f, 0.095f, 0.115f, 1.0f), slotColor(0.02f, 0.02f, 0.025f, 1.0f);
    // The baffle (a rigid plane, drawn as a square with the resonator's slot) or the housing.
    const double gap = 0.0015, plate = 0.006;
    if (s.resonator.mounting == "baffle") {
        const double half = 1.3 * std::max(0.5, data_->description.wavelength);
        const double x0 = -gap, x1 = L + gap, y0 = -0.5 * b - gap, y1 = 0.5 * b + gap;
        const double cx = 0.5 * L;
        const std::array<std::pair<Vec3, Vec3>, 4> pieces = {{{{cx - half, -half, -plate}, {x0, half, 0.0}},
                                                               {{x1, -half, -plate}, {cx + half, half, 0.0}},
                                                               {{x0, -half, -plate}, {x1, y0, 0.0}},
                                                               {{x0, y1, -plate}, {x1, half, 0.0}}}};
        for (const auto& [a, c] : pieces)
            items.push_back({boxMesh(a, c), placed(root, frame), baffleColor, false});
        items.push_back({boxMesh({x0, y0, -plate - 0.004}, {x1, y1, -plate}), placed(root, frame), slotColor, false});
    } else {
        items.push_back({boxMesh({-gap, -0.5 * b - gap, -0.02}, {L + gap, 0.5 * b + gap, -h - 0.0005}), placed(root, frame), baffleColor, false});
    }
    // The source: a point source, drawn as a small sphere (its size is not modelled).
    static const auto sphere = primitive("sphere", {{"radius", 1.0}});
    Eigen::Matrix4d sourceModel = placed(s.source.position);
    sourceModel.block<3, 3>(0, 0) *= 0.012;
    items.push_back({sphere, sourceModel, Eigen::Vector4f(1.0f, 0.78f, 0.35f, 1.0f), false});
    // The load: a resistor beside the root, schematic (its size and the leads are not modelled).
    static const auto cylinder = primitive("cylinder", {{"radius", 1.0}, {"height", 1.0}});
    Eigen::Matrix3d lying;
    lying.col(0) = across;
    lying.col(1) = n;
    lying.col(2) = axis;  // the cylinder's Z along the beam axis
    const Vec3 resistorAt = root - 0.014 * axis + 0.012 * across + 0.0016 * n;
    Eigen::Matrix4d resistorModel = placed(resistorAt, lying);
    resistorModel.block<3, 3>(0, 0) = lying * Eigen::DiagonalMatrix<double, 3>(0.0015, 0.0015, 0.008);
    items.push_back({cylinder, resistorModel, Eigen::Vector4f(0.80f, 0.62f, 0.38f, 1.0f), false});
    parts_ = std::move(items);
}

void BellPresentationController::applyScene()
{
    if (!active_ || !data_)
        return;
    render::Renderer& renderer = viewport_->renderer();
    viewport_->setSceneVisible(false);
    renderer.background = Eigen::Vector3f(0.012f, 0.015f, 0.024f);
    viewport_->setGridVisible(false);
    viewport_->setAxesVisible(false);

    viewport_->setPresentationItems(parts_);

    // The field volume.
    render::VolumeLayer& volume = renderer.volume(0);
    render::VolumeDisplay d = volume.display();
    d.visible = fieldOpacity_ > 0.0;
    d.showVolume = true;
    d.showField = true;
    d.quantity = render::VolumeQuantity::Signed;
    d.scale = fieldScale_;
    d.fieldOpacity = 0.55 * fieldOpacity_;
    d.opacityExponent = 1.8;
    d.materialOpacity = 0.0;
    // The near half is cut away and the cut is a slice through the source and the resonator: the
    // rings of the wavefronts on it, the volume behind it for depth.
    d.cutAxis = 1;
    d.cutPosition = 0.5;
    d.showSliceU = d.showSliceW = false;
    d.showSliceV = fieldOpacity_ >= 0.5;
    d.sliceV = 0.5;
    d.showVolume = volume.volumeAvailable();
    d.steps = 200;
    volume.setDisplay(d);
    volume.setMaterial({});
    renderer.volume(1).setField({});
    viewport_->update();
}

std::vector<double> BellPresentationController::shownCoordinates() const
{
    if (!data_)
        return {};
    const BellTransientResult& t = data_->transient;
    if (clock_ == Clock::Cycle || t.samples.empty())
        return bellCoordinatesAt(data_->drive, 2.0 * kPi * data_->system.source.frequency * time_);
    // Along the response from rest. The Run clock is stroboscopic: the largest deflection of the
    // cycle that ends at the clock (a picture per cycle at its crest), so a motion that is too fast
    // to be drawn is not shown aliased.
    const auto at = std::upper_bound(t.samples.begin(), t.samples.end(), time_, [](double x, const BellTransientSample& s) { return x < s.time; });
    size_t i = at == t.samples.begin() ? 0 : size_t(at - t.samples.begin()) - 1;
    if (clock_ == Clock::Run) {
        const double period = 1.0 / data_->system.source.frequency;
        size_t best = i;
        for (size_t j = i; j > 0 && t.samples[j].time > time_ - period; --j)
            if (std::abs(t.samples[j].tipDisplacement) > std::abs(t.samples[best].tipDisplacement))
                best = j;
        return {std::abs(t.samples[best].tipDisplacement)};
    }
    return {t.samples[i].tipDisplacement};
}

double BellPresentationController::shownVoltage() const
{
    if (!data_)
        return 0.0;
    const BellTransientResult& t = data_->transient;
    if (clock_ == Clock::Cycle || t.samples.empty())
        return bellVoltageAt(data_->drive, 2.0 * kPi * data_->system.source.frequency * time_);
    const auto at = std::upper_bound(t.samples.begin(), t.samples.end(), time_, [](double x, const BellTransientSample& s) { return x < s.time; });
    const size_t i = at == t.samples.begin() ? 0 : size_t(at - t.samples.begin()) - 1;
    return t.samples[i].voltage;
}

void BellPresentationController::updateField()
{
    render::VolumeLayer& volume = viewport_->renderer().volume(0);
    if (!data_ || fieldOpacity_ <= 0.0) {
        volume.setField({});
        return;
    }
    // The field at the clock: from the switch-on (the wavefront, then the steady field) on the
    // field and run clocks; the steady state on the cycle clock (the same field once the
    // wavefront has passed: it is drawn at the time after the switch-on that has the same phase).
    double t = time_;
    if (clock_ == Clock::Cycle) {
        const double period = 1.0 / data_->system.source.frequency;
        const double settled = std::ceil(3.0 * fieldFrame_.axisW.norm() / data_->system.medium.soundSpeed / period + 1.0) * period;
        t = settled + std::fmod(time_, period);
    }
    auto snapshot = bellPressureSnapshot(data_->system, t, fieldFrame_);
    if (!snapshot.ok()) {
        volume.setField({});
        return;
    }
    // A new buffer each frame: the layer keeps the one it shows alive through the grid's owner.
    auto samples = std::make_shared<std::vector<float>>(std::move(snapshot.value().pressure));
    fieldSamples_ = samples;
    render::ScalarFieldGrid grid;
    grid.origin = fieldFrame_.origin;
    grid.axisU = fieldFrame_.axisU;
    grid.axisV = fieldFrame_.axisV;
    grid.axisW = fieldFrame_.axisW;
    grid.nu = fieldFrame_.nu;
    grid.nv = fieldFrame_.nv;
    grid.nw = fieldFrame_.nw;
    grid.owner = samples;
    grid.samples = samples->data();
    volume.setField(grid);
}

void BellPresentationController::updateBeam()
{
    if (!data_) {
        viewport_->setScalarMesh(nullptr);
        return;
    }
    const ElectricBellSystem& s = data_->system;
    const BellSection& sec = data_->section;
    const Vec3 n = s.resonator.normal.normalized();
    const Vec3 axis = s.resonator.axis.normalized();
    const Vec3 across = n.cross(axis).normalized();
    const Vec3 root = s.resonator.position;
    const double L = sec.length, b = sec.width, h = sec.thickness();
    const std::vector<double> q = shownCoordinates();
    const BellFidelity shapes = data_->drive.fidelity;
    const int segments = 60;
    const std::vector<BellBeamPoint> profile = bellBeamProfile(*data_, shapes, q, shownVoltage(), segments + 1);
    // What the colours show: the deflection (calculated, not exaggerated), or on the transducer the
    // bending strain through the section, -(z - z_n) w''.
    const bool strain = scene_ == Scene::Transducer;
    const double tipAmplitude = std::abs(data_->drive.tipDisplacement);
    auto mesh = std::make_shared<render::ScalarMesh>();
    mesh->diverging = true;
    mesh->scale = static_cast<float>(strain ? std::max(1e-12, data_->drive.maxStrain) : std::max(1e-15, tipAmplitude));
    const auto vertex = [&](double x, double y, double z, double w, double value, const Vec3& normal) {
        const Vec3 p = root + x * axis + y * across + (z - h + exaggeration_ * w) * n;
        mesh->positions.push_back(p.cast<float>());
        mesh->normals.push_back(normal.cast<float>());
        mesh->values.push_back(static_cast<float>(value));
        return static_cast<std::uint32_t>(mesh->positions.size() - 1);
    };
    const auto value = [&](const BellBeamPoint& pt, double z) {
        if (!strain)
            return pt.deflection;
        // The section's strain from the profile's strain at the transducer layer's mid-height.
        return sec.offset != 0.0 ? pt.strain * (z - sec.neutralAxis) / sec.offset : 0.0;
    };
    const auto quad = [&](std::uint32_t a, std::uint32_t b2, std::uint32_t c, std::uint32_t d) {
        for (const std::uint32_t i : {a, b2, c, a, c, d})
            mesh->indices.push_back(i);
    };
    // Top (exposed face), bottom (back face) and the two sides, one strip each; the tip and the root ends.
    for (int k = 0; k < segments; ++k) {
        const BellBeamPoint& p0 = profile[size_t(k)];
        const BellBeamPoint& p1 = profile[size_t(k + 1)];
        const double x0 = p0.s * L, x1 = p1.s * L;
        const Vec3 up = n;
        quad(vertex(x0, -0.5 * b, h, p0.deflection, value(p0, h), up), vertex(x1, -0.5 * b, h, p1.deflection, value(p1, h), up),
             vertex(x1, 0.5 * b, h, p1.deflection, value(p1, h), up), vertex(x0, 0.5 * b, h, p0.deflection, value(p0, h), up));
        quad(vertex(x0, -0.5 * b, 0.0, p0.deflection, value(p0, 0.0), -up), vertex(x0, 0.5 * b, 0.0, p0.deflection, value(p0, 0.0), -up),
             vertex(x1, 0.5 * b, 0.0, p1.deflection, value(p1, 0.0), -up), vertex(x1, -0.5 * b, 0.0, p1.deflection, value(p1, 0.0), -up));
        for (const double y : {-0.5 * b, 0.5 * b}) {
            const Vec3 side = y < 0.0 ? -across : across;
            // Each layer's side as its own band, so the layers show.
            for (size_t layer = 0; layer < sec.bottom.size(); ++layer) {
                const double z0 = sec.bottom[layer], z1 = sec.top[layer];
                quad(vertex(x0, y, z0, p0.deflection, value(p0, z0), side), vertex(x1, y, z0, p1.deflection, value(p1, z0), side),
                     vertex(x1, y, z1, p1.deflection, value(p1, z1), side), vertex(x0, y, z1, p0.deflection, value(p0, z1), side));
            }
        }
    }
    const BellBeamPoint& tip = profile.back();
    quad(vertex(L, -0.5 * b, 0.0, tip.deflection, value(tip, 0.0), axis), vertex(L, 0.5 * b, 0.0, tip.deflection, value(tip, 0.0), axis),
         vertex(L, 0.5 * b, h, tip.deflection, value(tip, h), axis), vertex(L, -0.5 * b, h, tip.deflection, value(tip, h), axis));
    // The undeformed outline, and the electrode edges.
    std::vector<render::LineItem> lines;
    const Eigen::Vector4f outline(0.42f, 0.50f, 0.60f, 1.0f);
    const auto at = [&](double x, double y, double z) { return Vec3(root + x * axis + y * across + (z - h) * n); };
    if (scene_ == Scene::Mechanics || scene_ == Scene::Transducer || scene_ == Scene::Exploration) {
        for (const double y : {-0.5 * b, 0.5 * b}) {
            lines.push_back({at(0, y, h), at(L, y, h), outline});
            lines.push_back({at(0, y, 0), at(L, y, 0), outline});
        }
        lines.push_back({at(L, -0.5 * b, h), at(L, 0.5 * b, h), outline});
    }
    // The leads from the electrodes at the root to the load (schematic: their length and resistance are not modelled).
    if (sec.transducerLayer >= 0) {
        const double top = sec.top[size_t(sec.transducerLayer)], bottom = sec.bottom[size_t(sec.transducerLayer)];
        const Vec3 resistorAt = root - 0.014 * axis + 0.012 * across + 0.0016 * n;
        const Vec3 endA = resistorAt + 0.004 * axis, endB = resistorAt - 0.004 * axis;
        const double v = shownVoltage();
        const double vmax = std::max(1e-12, std::abs(data_->drive.voltage));
        const float glow = static_cast<float>(0.35 + 0.65 * std::min(1.0, std::abs(v) / vmax));
        const Eigen::Vector4f lead(1.0f * glow, 0.85f * glow, 0.35f * glow, 1.0f), ground(0.55f, 0.65f, 0.75f, 1.0f);
        const Vec3 a = at(0.0008, 0.25 * b, top), c = at(0.0008, -0.25 * b, bottom);
        const Vec3 bend1 = a + 0.003 * n + (-0.006) * axis, bend2 = c - 0.002 * n - 0.007 * axis;
        lines.push_back({a, bend1, lead});
        lines.push_back({bend1, endA + 0.0015 * n, lead});
        lines.push_back({endA + 0.0015 * n, endA, lead});
        lines.push_back({c, bend2, ground});
        lines.push_back({bend2, endB - 0.0016 * n + 0.004 * across, ground});
        lines.push_back({endB - 0.0016 * n + 0.004 * across, endB, ground});
    }
    viewport_->setScalarMesh(mesh, {});
    viewport_->setPresentationLines(std::move(lines));
}

void BellPresentationController::applyFrame()
{
    if (!active_ || !data_)
        return;
    updateField();
    updateBeam();
    viewport_->update();
    emit frameChanged();
}

// --- playback ----------------------------------------------------------------------------------

void BellPresentationController::playSegment(const Segment& segment)
{
    segment_ = segment;
    segment_->seconds = std::max(0.0, segment.seconds);
    segmentElapsed_ = 0.0;
    segmentStart_ = render::CameraPose::of(viewport_->camera());
    segmentFieldStart_ = fieldOpacity_;
    clock_ = segment.clock;
    time_ = std::max(0.0, segment.from);
    clockTimer_.restart();
    applyFrame();
    timer_.start();
    if (segment_->seconds <= 0.0)
        advance(0.0);
}

void BellPresentationController::tick()
{
    const double elapsed = static_cast<double>(clockTimer_.nsecsElapsed()) * 1e-9;
    clockTimer_.restart();
    // The presentation follows the wall clock, which is also the recording's clock (each captured frame
    // is placed at the time it was taken), so a segment lasts as long as written whatever the frame rate.
    // Only a stall of the event loop longer than a second is not played back in one jump.
    advance(std::min(elapsed, 1.0));
}

void BellPresentationController::advance(double playbackSeconds)
{
    if (!segment_) {
        timer_.stop();
        return;
    }
    segmentElapsed_ += playbackSeconds * segmentTimeScale_;
    const double s = segment_->seconds > 0.0 ? std::clamp(segmentElapsed_ / segment_->seconds, 0.0, 1.0) : 1.0;
    time_ = segment_->from + (segment_->to - segment_->from) * s;
    if (segment_->camera)
        render::blend(segmentStart_, *segment_->camera, render::smootherStep(s)).applyTo(viewport_->camera());
    if (segment_->fieldTo) {
        // A fade: the field's opacity eases over the segment (a display choice; the field is unchanged).
        const double o = segmentFieldStart_ + (*segment_->fieldTo - segmentFieldStart_) * render::smootherStep(std::min(1.0, 1.6 * s));
        if (std::abs(o - fieldOpacity_) > 1e-6) {
            fieldOpacity_ = std::clamp(o, 0.0, 1.0);
            applyScene();
        }
    }
    applyFrame();
    if (s >= 1.0) {
        segment_.reset();
        timer_.stop();
        emit segmentFinished();
    }
}

// --- the record by key, and the check of what a narration says ------------------------------------

std::vector<std::string> BellPresentationController::quantityKeys()
{
    return {"frequency.drive", "frequency.shortCircuit", "frequency.openCircuit", "frequency.modal.1", "frequency.modal.2", "frequency.modal.3",
            "frequency.responsePeak", "pressure.incident", "pressure.blocked", "level.incident", "time.arrival", "wavelength", "distance",
            "tip.amplitude", "strain.max", "exaggeration", "voltage.amplitude", "current.amplitude", "field.electric", "power.input",
            "power.radiated", "power.structural", "power.transferred", "power.load", "power.peak", "efficiency", "capacitance", "coupling",
            "resistance", "resistance.bestPower", "resistance.bestEfficiency", "power.bestLoad", "efficiency.bestLoad", "source.power",
            "ratio.capture", "ratio.source", "modal.power.load", "modal.efficiency", "modal.tip.amplitude", "run.duration", "run.work",
            "run.useful", "run.structural", "run.radiated", "run.stored", "run.efficiency", "run.residual.relative", "run.residual.max",
            "steady.residual.relative",
            "condition.<id>.frequency", "condition.<id>.resistance", "condition.<id>.power.load", "condition.<id>.voltage.amplitude",
            "condition.<id>.tip.amplitude", "condition.<id>.efficiency", "calculation.seconds"};
}

std::optional<double> BellPresentationController::quantity(const std::string& key) const
{
    if (!data_)
        return std::nullopt;
    const BellDemonstration& d = *data_;
    const BellHarmonicResult& r = d.drive;
    const auto ratio = [](const std::vector<BellRatio>& ratios, const char* id) -> std::optional<double> {
        for (const BellRatio& x : ratios)
            if (x.id == id)
                return x.value;
        return std::nullopt;
    };
    const auto modal = [&](size_t i) -> std::optional<double> {
        return i < d.modal.shortCircuitHz.size() ? std::optional<double>(d.modal.shortCircuitHz[i]) : std::nullopt;
    };
    const auto bestLoad = [&]() -> const BellLoadPoint* {
        for (const BellLoadPoint& p : d.loads)
            if (p.resistance == d.bestPowerResistance)
                return &p;
        return nullptr;
    };
    if (key.rfind("condition.", 0) == 0) {
        const size_t dot = key.find('.', 10);
        if (dot == std::string::npos)
            return std::nullopt;
        const std::string id = key.substr(10, dot - 10), what = key.substr(dot + 1);
        for (const BellOperatingCondition& c : d.conditions) {
            if (c.id != id)
                continue;
            if (what == "frequency")
                return c.frequency;
            if (what == "resistance")
                return c.resistance;
            if (what == "power.load")
                return c.result.loadPower;
            if (what == "voltage.amplitude")
                return std::abs(c.result.voltage);
            if (what == "tip.amplitude")
                return std::abs(c.result.tipDisplacement);
            if (what == "efficiency")
                return c.result.inputPower > 0.0 ? c.result.loadPower / c.result.inputPower : 0.0;
        }
        return std::nullopt;
    }
    const BellTransientResult& t = d.transient;
    const int layer = d.section.transducerLayer;
    const double hp = layer >= 0 ? d.section.top[size_t(layer)] - d.section.bottom[size_t(layer)] : 0.0;
    static const std::map<std::string, int> index = [] {
        std::map<std::string, int> m;
        int i = 0;
        for (const std::string& k : quantityKeys())
            m[k] = i++;
        return m;
    }();
    if (!index.count(key))
        return std::nullopt;
    if (key == "frequency.drive") return d.system.source.frequency;
    if (key == "frequency.shortCircuit") return d.description.model.shortCircuitHz;
    if (key == "frequency.openCircuit") return d.description.model.openCircuitHz;
    if (key == "frequency.modal.1") return modal(0);
    if (key == "frequency.modal.2") return modal(1);
    if (key == "frequency.modal.3") return modal(2);
    if (key == "frequency.responsePeak") return d.responsePeak;
    if (key == "pressure.incident") return std::abs(d.acoustic.load.centrePressure);
    if (key == "pressure.blocked") return std::abs(d.acoustic.load.blockedPressure);
    if (key == "level.incident") return d.acoustic.soundPressureLevel;
    if (key == "time.arrival") return t.arrival;
    if (key == "wavelength") return d.description.wavelength;
    if (key == "distance") return d.description.distance;
    if (key == "tip.amplitude") return std::abs(r.tipDisplacement);
    if (key == "strain.max") return r.maxStrain;
    if (key == "exaggeration") return exaggeration_;
    if (key == "voltage.amplitude") return std::abs(r.voltage);
    if (key == "current.amplitude") return std::abs(r.current);
    if (key == "field.electric") return hp > 0.0 ? std::abs(r.voltage) / hp : 0.0;
    if (key == "power.input") return r.inputPower;
    if (key == "power.radiated") return r.radiatedPower;
    if (key == "power.structural") return r.structuralLoss;
    if (key == "power.transferred") return r.transferredPower;
    if (key == "power.load") return r.loadPower;
    if (key == "power.peak") return r.peakLoadPower;
    if (key == "efficiency") return r.inputPower > 0.0 ? r.loadPower / r.inputPower : 0.0;
    if (key == "capacitance") return d.description.model.capacitance;
    if (key == "coupling") return d.description.model.couplingSquared;
    if (key == "resistance") return d.system.circuit.resistance;
    if (key == "resistance.bestPower") return d.bestPowerResistance;
    if (key == "resistance.bestEfficiency") return d.bestEfficiencyResistance;
    if (key == "power.bestLoad") return bestLoad() ? std::optional<double>(bestLoad()->loadPower) : std::nullopt;
    if (key == "efficiency.bestLoad") return bestLoad() ? std::optional<double>(bestLoad()->efficiency) : std::nullopt;
    if (key == "source.power") return d.acoustic.sourcePower;
    if (key == "ratio.capture") return ratio(r.ratios, "capture-ratio");
    if (key == "ratio.source") return ratio(r.ratios, "source-fraction");
    if (key == "modal.power.load") return d.modalDrive.loadPower;
    if (key == "modal.efficiency") return d.modalDrive.inputPower > 0.0 ? d.modalDrive.loadPower / d.modalDrive.inputPower : 0.0;
    if (key == "modal.tip.amplitude") return std::abs(d.modalDrive.tipDisplacement);
    if (key == "run.duration") return t.duration;
    if (key == "run.work") return t.work;
    if (key == "run.useful") return t.useful;
    if (key == "run.structural") return t.structuralLoss;
    if (key == "run.radiated") return t.radiated;
    if (key == "run.stored") return t.storedMechanical + t.storedElectrical;
    if (key == "run.efficiency") return t.work > 0.0 ? t.useful / t.work : 0.0;
    if (key == "run.residual.relative") return t.relativeResidual;
    if (key == "run.residual.max") return t.maxResidual;
    if (key == "steady.residual.relative") return d.steadyEnergy.relativeResidual;
    if (key == "calculation.seconds") return d.seconds;
    return std::nullopt;
}

namespace {

// The factor of a stated unit to SI: "uW" -> 1e-6 (W), "%" -> 0.01, "kohm" -> 1e3.
std::optional<double> unitFactor(const std::string& unit)
{
    static const std::vector<std::string> bases = {"Hz", "Pa", "dB", "m", "s", "V/m", "V", "A", "W", "J", "ohm", "F", ""};
    if (unit == "%")
        return 0.01;
    for (const std::string& base : bases)
        if (unit == base)
            return 1.0;
    static const std::map<std::string, double> prefixes = {{"p", 1e-12}, {"n", 1e-9}, {"u", 1e-6}, {"µ", 1e-6}, {"m", 1e-3}, {"k", 1e3}, {"M", 1e6}};
    for (const auto& [prefix, factor] : prefixes)
        if (unit.size() > prefix.size() && unit.compare(0, prefix.size(), prefix) == 0) {
            const std::string rest = unit.substr(prefix.size());
            for (const std::string& base : bases)
                if (!base.empty() && rest == base && base != "dB")
                    return factor;
        }
    return std::nullopt;
}

}  // namespace

resonant::Status BellPresentationController::checkSays(const json& says, json& checked) const
{
    // Each number a narration states is checked against what this run calculated: a narration that
    // says something the calculation did not give fails its step (to the stated significant digits).
    checked = json::array();
    for (const json& item : says) {
        const std::string key = item.value("key", std::string());
        const double stated = item.value("value", 0.0);
        const int digits = item.value("digits", 3);
        const std::string unit = item.value("unit", std::string());
        const auto factor = unitFactor(unit);
        if (!factor)
            return Status::failure("a narrated number has the unit '" + unit + "', which the check does not know");
        const auto value = quantity(key);
        if (!value)
            return Status::failure("a narrated number names '" + key + "', which this run did not calculate");
        const double computed = *value / *factor;
        const double tolerance = stated != 0.0 ? 0.5 * std::pow(10.0, std::floor(std::log10(std::abs(stated))) - digits + 1) : 0.5 * std::pow(10.0, -digits);
        const bool ok = std::abs(computed - stated) <= tolerance * (1.0 + 1e-9);
        checked.push_back({{"key", key}, {"stated", stated}, {"unit", unit}, {"computed", computed}, {"agrees", ok}});
        if (!ok)
            return Status::failure("the narration states " + key + " = " + std::to_string(stated) + " " + unit + ", the run calculated " +
                                   std::to_string(computed) + " " + unit);
    }
    return Status::success();
}

// --- the record ----------------------------------------------------------------------------------

json BellPresentationController::report() const
{
    json r = data_ ? data_->toJson() : json::object();
    r["display"] = {{"exaggeration", exaggeration_},
                    {"exaggerationNote", "the deflection is drawn this many times larger than calculated; every number is the calculated one"},
                    {"fieldScale", {{"value", fieldScale_}, {"unit", "Pa"}, {"note", "the end of the pressure colour scale: the blocked pressure at the face"}}},
                    {"fieldGrid", {{"samples", json::array({fieldFrame_.nu, fieldFrame_.nv, fieldFrame_.nw})},
                                   {"size", json::array({fieldFrame_.axisU.norm(), fieldFrame_.axisV.norm(), fieldFrame_.axisW.norm()})},
                                   {"source", "coupling::bellPressureSnapshot: the prescribed source and its image in the baffle; not a solution of the air "
                                              "around the resonator"}}},
                    {"reconstruction", "strain, field and charge along the beam are reconstructed from the lumped or modal state with the bending-layer "
                                       "constants of the models (coupling::bellBeamProfile)"},
                    {"schematic", "the leads and the resistor are drawn as a schematic: their size and resistance are not modelled"}};
    return r;
}

// --- the overlay ----------------------------------------------------------------------------------

void BellPresentationController::paintOverlay(QPainter& painter, const QSize& size) const
{
    if (!active_)
        return;
    const Look l = lookFor(painter.font(), size);
    paintHeader(painter, size);
    if (!data_) {
        painter.setFont(l.normal);
        painter.setPen(isPreparing() ? l.accent : l.warn);
        painter.drawText(l.margin, l.margin + l.px(110), isPreparing() ? status_ : QStringLiteral("Not calculated yet: nothing is shown. ") + status_);
        return;
    }
    // A changed scene's panels fade in over half a second (a display transition; nothing else changes).
    const double fade = sceneShown_.isValid() ? std::clamp(static_cast<double>(sceneShown_.elapsed()) / 500.0, 0.0, 1.0) : 1.0;
    painter.setOpacity(fade);
    paintLabels(painter);
    paintInstruments(painter, size);
    paintSceneBody(painter, size);
    paintColourBar(painter, size);
    paintHeadline(painter, size);
    painter.setOpacity(1.0);
    if (fade < 1.0)
        QTimer::singleShot(30, viewport_, [v = viewport_] { v->update(); });
}

void BellPresentationController::paintHeader(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    p.setPen(l.ink);
    p.setFont(l.large);
    p.drawText(l.margin, l.margin + l.px(28), QStringLiteral("THE ELECTRIC BELL"));
    p.setFont(l.normal);
    p.setPen(l.dim);
    p.drawText(l.margin, l.margin + l.px(52), QStringLiteral("Multiphysics energy conversion: sound → motion → electricity"));
    // The chain, with this scene's stages lit.
    static const char* stages[] = {"sound source", "air", "resonator", "piezoelectric layer", "load"};
    std::array<bool, 5> lit{};
    switch (scene_) {
    case Scene::Excitation: lit = {true, true, false, false, false}; break;
    case Scene::Mechanics: lit = {false, false, true, false, false}; break;
    case Scene::Transducer: lit = {false, false, true, true, false}; break;
    case Scene::Electrical: lit = {false, false, false, true, true}; break;
    default: lit = {true, true, true, true, true}; break;
    }
    p.setFont(l.small);
    double x = l.margin;
    const double y = l.margin + l.px(70);
    for (int i = 0; i < 5; ++i) {
        const QString name = QString::fromUtf8(stages[i]);
        const double w = p.fontMetrics().horizontalAdvance(name) + l.px(18);
        const QRectF box(x, y, w, l.px(24));
        p.setPen(Qt::NoPen);
        p.setBrush(lit[size_t(i)] ? QColor(255, 209, 64, 60) : QColor(8, 12, 20, 150));
        p.drawRoundedRect(box, l.px(12), l.px(12));
        p.setPen(lit[size_t(i)] ? l.accent : l.dim);
        p.drawText(box, Qt::AlignCenter, name);
        x += w;
        if (i < 4) {
            p.setPen(l.dim);
            p.drawText(QRectF(x, y, l.px(22), l.px(24)), Qt::AlignCenter, QStringLiteral("→"));
            x += l.px(22);
        }
    }
    // The model's fidelity and limits, always on screen.
    if (data_) {
        p.setFont(l.small);
        p.setPen(l.dim);
        p.drawText(QPointF(l.margin, y + l.px(44)), QStringLiteral("MODEL  %1 · a prescribed tone (the bell's shell is not modelled)")
                                                        .arg(qs(std::string(toString(data_->drive.fidelity))).toUpper()));
        p.drawText(QPointF(l.margin, y + l.px(62)), QStringLiteral("air not solved around the resonator · no Helmholtz resonator in this chain · computed in this run (%1 s)")
                                                        .arg(data_->seconds, 0, 'f', 2));
    }
}

void BellPresentationController::paintLabels(QPainter& p) const
{
    const Look l = lookFor(p.font(), QSize(viewport_->width(), viewport_->height()));
    const ElectricBellSystem& s = data_->system;
    const Vec3 n = s.resonator.normal.normalized();
    const Vec3 axis = s.resonator.axis.normalized();
    const Vec3 across = n.cross(axis).normalized();
    const Vec3 root = s.resonator.position;
    const auto label = [&](const Vec3& world, const QString& title, const QString& detail, const QColor& color, const QPointF& offset) {
        QPointF at;
        if (!viewport_->project(world, at))
            return;
        if (at.x() < 0 || at.y() < 0 || at.x() > viewport_->width() || at.y() > viewport_->height())
            return;
        const QPointF to = at + offset;
        p.setPen(QPen(QColor(color.red(), color.green(), color.blue(), 150), 1));
        p.drawLine(at, to);
        p.setFont(l.normal);
        const double w = std::max(QFontMetrics(l.normal).horizontalAdvance(title), QFontMetrics(l.small).horizontalAdvance(detail)) + l.px(16);
        const QRectF box(offset.x() >= 0 ? to.x() : to.x() - w, to.y() - l.px(20), w, detail.isEmpty() ? l.px(26) : l.px(44));
        panelBox(p, l, box);
        p.setPen(color);
        p.drawText(QPointF(box.left() + l.px(8), box.top() + l.px(19)), title);
        if (!detail.isEmpty()) {
            p.setFont(l.small);
            p.setPen(l.ink);
            p.drawText(QPointF(box.left() + l.px(8), box.top() + l.px(37)), detail);
        }
    };
    const bool wide = viewport_->camera().distance > 0.3;
    const BellLayer& piezo = s.resonator.layers[size_t(std::max(0, data_->section.transducerLayer))];
    if (scene_ == Scene::Overview || scene_ == Scene::Excitation) {
        label(s.source.position, QStringLiteral("Sound source"),
              QStringLiteral("prescribed %1 · %2 · %3 at 1 m").arg(qs(s.source.model), si(s.source.frequency, QStringLiteral("Hz"), 3), si(s.source.amplitude, QStringLiteral("Pa"), 2)),
              l.accent, QPointF(-l.px(60), -l.px(40)));
        if (wide) {
            label(s.resonator.faceCentre(), QStringLiteral("Resonator"),
                  QStringLiteral("%1 × %2 mm cantilever, flush in the baffle").arg(s.resonator.length * 1e3, 0, 'g', 3).arg(s.resonator.width * 1e3, 0, 'g', 3),
                  l.ink, QPointF(l.px(90), l.px(70)));
            label(root + 0.38 * axis - 0.30 * across, s.resonator.mounting == "baffle" ? QStringLiteral("Rigid baffle") : QStringLiteral("Sealed housing"),
                  s.resonator.mounting == "baffle" ? QStringLiteral("an infinite rigid plane: it reflects the sound") : QString(), l.dim,
                  QPointF(-l.px(60), l.px(50)));
        }
    }
    if (scene_ == Scene::Overview && !wide) {
        label(root + 0.75 * s.resonator.length * axis, QStringLiteral("Resonator: %1 / %2").arg(qs(s.resonator.layers.front().material), qs(piezo.material)),
              QStringLiteral("%1 + %2 mm, clamped at the root").arg(s.resonator.layers.front().thickness * 1e3, 0, 'g', 2).arg(piezo.thickness * 1e3, 0, 'g', 2),
              l.ink, QPointF(l.px(70), -l.px(60)));
        label(root - 0.014 * axis + 0.012 * across, QStringLiteral("Load"), si(s.circuit.resistance, QStringLiteral("Ω"), 2) + QStringLiteral(" resistor (schematic)"),
              QColor(240, 180, 110), QPointF(-l.px(40), -l.px(70)));
    }
    if (scene_ == Scene::Electrical) {
        label(root - 0.014 * axis + 0.012 * across + 0.002 * n, QStringLiteral("Load resistor"),
              si(s.circuit.resistance, QStringLiteral("Ω"), 2) + QStringLiteral(" · leads and resistor drawn schematically"), QColor(240, 180, 110),
              QPointF(-l.px(90), l.px(110)));
        label(root + 0.002 * axis, QStringLiteral("Electrodes"), QStringLiteral("upper face of %1 to +, the brass to −").arg(qs(piezo.material)), l.green,
              QPointF(l.px(60), l.px(170)));
    }
    if (scene_ == Scene::Mechanics || scene_ == Scene::Transducer || scene_ == Scene::Exploration) {
        label(root + 0.35 * s.resonator.length * axis, QStringLiteral("deflection drawn ×%1").arg(exaggeration_, 0, 'g', 4),
              QStringLiteral("true tip amplitude %1").arg(si(std::abs(data_->drive.tipDisplacement), QStringLiteral("m"), 3)), l.warn,
              QPointF(-l.px(150), -l.px(120)));
    }
}

void BellPresentationController::paintInstruments(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    const BellDemonstration& d = *data_;
    const ElectricBellSystem& s = d.system;
    const BellHarmonicResult& r = d.drive;
    QStringList rows;
    const double f = s.source.frequency;
    const auto clockRow = [&]() {
        if (clock_ == Clock::Field)
            rows << row(QStringLiteral("time after switch-on"), si(time_, QStringLiteral("s"), 3));
        else if (clock_ == Clock::Run)
            rows << row(QStringLiteral("time from rest"), si(time_, QStringLiteral("s"), 3));
        else
            rows << row(QStringLiteral("steady state, phase"), QStringLiteral("%1°").arg(std::fmod(360.0 * f * time_, 360.0), 0, 'f', 0));
    };
    switch (scene_) {
    case Scene::Overview:
        rows << row(QStringLiteral("medium"), qs(s.medium.name));
        rows << row(QStringLiteral("source to face"), si(d.description.distance, QStringLiteral("m"), 3));
        rows << row(QStringLiteral("drive frequency"), si(f, QStringLiteral("Hz"), 4));
        rows << row(QStringLiteral("wavelength"), si(d.description.wavelength, QStringLiteral("m"), 3));
        rows << row(QStringLiteral("resonator / wavelength"), QStringLiteral("k L = %1").arg(d.description.compactness, 0, 'f', 3));
        rows << row(QStringLiteral("load"), si(s.circuit.resistance, QStringLiteral("Ω"), 2));
        break;
    case Scene::Excitation:
        clockRow();
        rows << row(QStringLiteral("slow motion"), QStringLiteral("1 s shows %1").arg(si(segment_ ? (segment_->to - segment_->from) / segment_->seconds : 1e-3, QStringLiteral("s"), 3)));
        rows << row(QStringLiteral("arrival at the face"), si(d.transient.arrival, QStringLiteral("s"), 4));
        rows << row(QStringLiteral("incident at the face"), si(std::abs(d.acoustic.load.centrePressure), QStringLiteral("Pa"), 3) +
                                                                 QStringLiteral(" (%1 dB)").arg(d.acoustic.soundPressureLevel, 0, 'f', 1));
        rows << row(QStringLiteral("blocked (with baffle)"), si(std::abs(d.acoustic.load.blockedPressure), QStringLiteral("Pa"), 3));
        rows << row(QStringLiteral("source power"), si(d.acoustic.sourcePower, QStringLiteral("W"), 3));
        break;
    case Scene::Mechanics:
        clockRow();
        rows << row(QStringLiteral("excitation"), si(f, QStringLiteral("Hz"), 4));
        rows << row(QStringLiteral("natural, short circuit"), si(d.description.model.shortCircuitHz, QStringLiteral("Hz"), 4));
        rows << row(QStringLiteral("natural, open circuit"), si(d.description.model.openCircuitHz, QStringLiteral("Hz"), 4));
        rows << row(QStringLiteral("tip amplitude"), si(std::abs(r.tipDisplacement), QStringLiteral("m"), 3));
        rows << row(QStringLiteral("largest strain"), QStringLiteral("%1").arg(r.maxStrain, 0, 'e', 2));
        rows << row(QStringLiteral("quality factor"), QStringLiteral("%1 (ζ = %2)").arg(1.0 / (2.0 * d.description.model.dampingRatio), 0, 'f', 0).arg(d.description.model.dampingRatio));
        break;
    case Scene::Transducer: {
        clockRow();
        const int layer = d.section.transducerLayer;
        const double hp = d.section.top[size_t(layer)] - d.section.bottom[size_t(layer)];
        rows << row(QStringLiteral("voltage amplitude"), si(std::abs(r.voltage), QStringLiteral("V"), 3));
        rows << row(QStringLiteral("field in the layer"), si(std::abs(r.voltage) / hp, QStringLiteral("V/m"), 3));
        rows << row(QStringLiteral("e31 (bending layer)"), QStringLiteral("%1 C/m²").arg(d.section.e31, 0, 'f', 2));
        rows << row(QStringLiteral("capacitance"), si(d.description.model.capacitance, QStringLiteral("F"), 3));
        rows << row(QStringLiteral("coupling k²"), QStringLiteral("%1").arg(d.description.model.couplingSquared, 0, 'f', 4));
        rows << row(QStringLiteral("force factor θ"), QStringLiteral("%1 N/V").arg(d.description.model.theta, 0, 'e', 3));
        break;
    }
    case Scene::Electrical:
        clockRow();
        rows << row(QStringLiteral("voltage amplitude"), si(std::abs(r.voltage), QStringLiteral("V"), 3));
        rows << row(QStringLiteral("current amplitude"), si(std::abs(r.current), QStringLiteral("A"), 3));
        rows << row(QStringLiteral("average power"), si(r.loadPower, QStringLiteral("W"), 3));
        rows << row(QStringLiteral("peak power"), si(r.peakLoadPower, QStringLiteral("W"), 3));
        rows << row(QStringLiteral("now"), QStringLiteral("v %1, p %2").arg(si(shownVoltage(), QStringLiteral("V"), 3), si(shownVoltage() * shownVoltage() / s.circuit.resistance, QStringLiteral("W"), 3)));
        break;
    case Scene::Energy:
        if (focus_ == QLatin1String("time"))
            clockRow();
        rows << row(QStringLiteral("sound's work on the face"), si(r.inputPower, QStringLiteral("W"), 3));
        rows << row(QStringLiteral("  structural loss (heat)"), si(r.structuralLoss, QStringLiteral("W"), 3));
        rows << row(QStringLiteral("  radiated back (sound)"), si(r.radiatedPower, QStringLiteral("W"), 3));
        rows << row(QStringLiteral("  into the load (useful)"), si(r.loadPower, QStringLiteral("W"), 3));
        rows << row(QStringLiteral("residual"), si(r.inputPower - r.structuralLoss - r.radiatedPower - r.loadPower - r.solution.energy.otherLoss, QStringLiteral("W"), 2));
        break;
    case Scene::Exploration:
    case Scene::Conclusion:
        break;
    }
    if (rows.isEmpty())
        return;
    table(p, l, QPointF(0, l.margin), rows, QString(), true, size.width() - l.margin);
}

void BellPresentationController::paintHeadline(QPainter& p, const QSize& size) const
{
    // The scene's key number, large enough to read in a recording, with what it is.
    const Look l = lookFor(p.font(), size);
    const BellDemonstration& d = *data_;
    const BellHarmonicResult& r = d.drive;
    QString value, label;
    switch (scene_) {
    case Scene::Excitation:
        value = si(std::abs(d.acoustic.load.blockedPressure), QStringLiteral("Pa"), 3);
        label = QStringLiteral("on the cantilever's face: twice the incident %1").arg(si(std::abs(d.acoustic.load.centrePressure), QStringLiteral("Pa"), 3));
        break;
    case Scene::Mechanics:
        value = si(std::abs(r.tipDisplacement), QStringLiteral("m"), 3);
        label = QStringLiteral("tip amplitude at %1").arg(si(d.system.source.frequency, QStringLiteral("Hz"), 3));
        break;
    case Scene::Transducer:
        value = si(std::abs(r.voltage), QStringLiteral("V"), 3);
        label = QStringLiteral("amplitude across the piezoelectric layer");
        break;
    case Scene::Electrical:
        value = si(r.loadPower, QStringLiteral("W"), 3);
        label = QStringLiteral("average power in the %1 load").arg(si(d.system.circuit.resistance, QStringLiteral("Ω"), 2));
        break;
    case Scene::Energy:
        value = percent(r.inputPower > 0.0 ? r.loadPower / r.inputPower : 0.0);
        label = QStringLiteral("of the sound's work on the face reaches the load");
        break;
    case Scene::Exploration:
        if (focus_ == QLatin1String("load")) {
            value = si(d.bestPowerResistance, QStringLiteral("Ω"), 3) + QStringLiteral("  ≠  ") + si(d.bestEfficiencyResistance, QStringLiteral("Ω"), 3);
            label = QStringLiteral("the load for the most power is not the load for the best efficiency");
        } else if (d.conditions.size() > 1 && r.loadPower > 0.0) {
            value = QStringLiteral("%1 %").arg(100.0 * (d.conditions[1].result.loadPower - r.loadPower) / r.loadPower, 0, 'f', 0);
            label = QStringLiteral("load power, %1").arg(qs(d.conditions[1].label));
        }
        break;
    default:
        break;
    }
    if (value.isEmpty())
        return;
    QFont big = l.large;
    big.setPixelSize(l.px(46));
    big.setLetterSpacing(QFont::AbsoluteSpacing, 0.0);
    const double y = size.height() - l.px(290);
    p.setFont(big);
    const double w = std::max(QFontMetrics(big).horizontalAdvance(value), QFontMetrics(l.normal).horizontalAdvance(label)) + l.px(28);
    panelBox(p, l, QRectF(l.margin, y - l.px(54), w, l.px(86)));
    p.setPen(l.accent);
    p.drawText(QPointF(l.margin + l.px(14), y), value);
    p.setFont(l.normal);
    p.setPen(l.ink);
    p.drawText(QPointF(l.margin + l.px(14), y + l.px(24)), label);
}

void BellPresentationController::paintColourBar(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    const bool field = fieldOpacity_ > 0.0 && (scene_ == Scene::Overview || scene_ == Scene::Excitation || scene_ == Scene::Energy);
    const bool beam = scene_ == Scene::Mechanics || scene_ == Scene::Transducer || scene_ == Scene::Exploration;
    if (!field && !beam)
        return;
    const int barWidth = l.px(280), barHeight = l.px(12);
    const QRect bar(l.margin, size.height() - l.px(190), barWidth, barHeight);
    for (int x = 0; x < barWidth; ++x) {
        const float t = static_cast<float>(x) / static_cast<float>(barWidth - 1);
        const float v = 2.0f * t - 1.0f;
        QColor c;
        if (field) {
            Eigen::Vector3f col = render::signedColor(v);
            col *= std::min(1.0f, 0.15f + std::abs(v));
            c = rgb(col);
        } else {
            // The scalar mesh's diverging scale: blue - white - red.
            const float a = std::abs(v);
            c = v < 0 ? QColor::fromRgbF(1.0f - 0.8f * a, 1.0f - 0.55f * a, 1.0f) : QColor::fromRgbF(1.0f, 1.0f - 0.7f * a, 1.0f - 0.8f * a);
        }
        p.setPen(c);
        p.drawLine(bar.left() + x, bar.top(), bar.left() + x, bar.bottom());
    }
    p.setPen(l.dim);
    p.setBrush(Qt::NoBrush);
    p.drawRect(bar);
    p.setFont(l.small);
    p.setPen(l.ink);
    QString title, lo, hi;
    if (field) {
        title = QStringLiteral("sound pressure, Pa (clipped beyond the scale; the source's own near field is brighter)");
        lo = QStringLiteral("−%1").arg(fieldScale_, 0, 'g', 3);
        hi = QStringLiteral("+%1").arg(fieldScale_, 0, 'g', 3);
    } else if (scene_ == Scene::Transducer) {
        title = QStringLiteral("bending strain (compression − / tension +), reconstructed from the chain's state");
        lo = QStringLiteral("−%1").arg(data_->drive.maxStrain, 0, 'e', 1);
        hi = QStringLiteral("+%1").arg(data_->drive.maxStrain, 0, 'e', 1);
    } else {
        title = QStringLiteral("deflection, calculated (the shape is drawn ×%1)").arg(exaggeration_, 0, 'g', 4);
        const double a = std::abs(data_->drive.tipDisplacement);
        lo = QStringLiteral("−") + si(a, QStringLiteral("m"), 3);
        hi = QStringLiteral("+") + si(a, QStringLiteral("m"), 3);
    }
    p.drawText(bar.left(), bar.top() - l.px(7), title);
    p.drawText(bar.left(), bar.bottom() + l.px(17), lo);
    p.drawText(bar.right() - p.fontMetrics().horizontalAdvance(hi), bar.bottom() + l.px(17), hi);
    p.drawText(bar.center().x() - l.px(3), bar.bottom() + l.px(17), QStringLiteral("0"));
}

void BellPresentationController::paintSceneBody(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    const BellDemonstration& d = *data_;
    const ElectricBellSystem& s = d.system;
    const BellHarmonicResult& r = d.drive;
    const double f = s.source.frequency;
    const double W = size.width(), H = size.height();
    // The plots sit on the right, under the instruments, above the narration.
    const QRectF right(W - l.margin - l.px(560), l.px(225), l.px(560), l.px(280));
    const auto hz = [](double x) { return QString::number(x, 'f', 0); };

    if (scene_ == Scene::Excitation) {
        // The incident pressure at the middle of the face against time: the chain's own input.
        std::vector<QPointF> pts;
        const double t1 = segment_ ? std::max(segment_->to, 1e-3) : std::max(time_, 0.01);
        for (const BellTransientSample& x : d.transient.samples) {
            if (x.time > t1)
                break;
            pts.push_back({x.time * 1e3, x.pressure});
        }
        const double a = std::abs(d.acoustic.load.centrePressure) * 1.25;
        plot(p, l, right, QStringLiteral("incident pressure at the face's middle: the chain's input"), QStringLiteral("ms"), QStringLiteral("Pa"), 0.0, t1 * 1e3, -a, a,
             {{pts, l.accent, QStringLiteral("p(t), from the source's model"), 1.6, false}},
             {{d.transient.arrival * 1e3, QStringLiteral("arrival"), l.cool}}, time_ * 1e3);
    } else if (scene_ == Scene::Mechanics) {
        if (focus_ == QLatin1String("time")) {
            std::vector<QPointF> pts;
            for (const BellTransientSample& x : d.transient.samples)
                pts.push_back({x.time, x.tipDisplacement * 1e6});
            const double a = std::abs(r.tipDisplacement) * 1e6 * 1.15;
            plot(p, l, right, QStringLiteral("tip deflection from rest (the response in time)"), QStringLiteral("s"), QStringLiteral("µm"), 0.0, d.transient.duration, -a, a,
                 {{pts, l.cool, QStringLiteral("w(L, t)"), 1.0, false}}, {}, time_);
            footnote(p, l, right, QStringLiteral("The beam is drawn stroboscopically: the largest deflection of each cycle (the motion itself is too fast to draw)."));
        } else if (focus_ == QLatin1String("modes")) {
            const QRectF box(right.left(), right.top(), right.width() + l.px(20), l.px(250));
            panelBox(p, l, box);
            p.setFont(l.small);
            p.setPen(l.ink);
            p.drawText(QPointF(box.left() + l.px(12), box.top() + l.px(22)), QStringLiteral("bending modes of the modal model (Rayleigh-Ritz), tip-normalized"));
            const QRectF area = box.adjusted(l.px(20), l.px(40), -l.px(20), -l.px(60));
            const QColor colours[] = {l.accent, l.cool, l.violet};
            for (size_t m = 0; m < d.modal.shapes.size() && m < 3; ++m) {
                QPainterPath path;
                for (int k = 0; k <= 80; ++k) {
                    const double sx = k / 80.0;
                    const QPointF q(area.left() + area.width() * sx, area.center().y() - 0.45 * area.height() * d.modal.shapes[m].value(sx));
                    k == 0 ? path.moveTo(q) : path.lineTo(q);
                }
                p.setPen(QPen(colours[m], (m == 0 ? 2.4 : 1.4) * l.k));
                p.drawPath(path);
                p.setPen(colours[m]);
                p.drawText(QPointF(box.left() + l.px(14) + double(m) * box.width() / 3.0, box.bottom() - l.px(16)),
                           QStringLiteral("%1: %2%3").arg(m + 1).arg(si(d.modal.shortCircuitHz[m], QStringLiteral("Hz"), 4)).arg(m == 0 ? QStringLiteral(" driven") : QString()));
            }
            p.setPen(QPen(l.dim, 1, Qt::DotLine));
            p.drawLine(QPointF(area.left(), area.center().y()), QPointF(area.right(), area.center().y()));
        } else {
            std::vector<QPointF> load, open, shorted;
            for (const auto& x : d.response)
                load.push_back({x.frequency, x.tipAmplitude * 1e6});
            for (const auto& x : d.openResponse)
                open.push_back({x.frequency, x.tipAmplitude * 1e6});
            for (const auto& x : d.shortResponse)
                shorted.push_back({x.frequency, x.tipAmplitude * 1e6});
            const double top = std::max({largest(d.response, [](const BellFrequencyPoint& x) { return x.tipAmplitude; }),
                                         largest(d.openResponse, [](const BellFrequencyPoint& x) { return x.tipAmplitude; }),
                                         largest(d.shortResponse, [](const BellFrequencyPoint& x) { return x.tipAmplitude; })}) * 1e6 * 1.1;
            plot(p, l, right, QStringLiteral("tip amplitude against frequency: the chain solved at each"), QStringLiteral("Hz"), QStringLiteral("µm"),
                 d.response.front().frequency, d.response.back().frequency, 0.0, top,
                 {{shorted, l.cool, QStringLiteral("short circuit"), 1.2, true}, {open, l.violet, QStringLiteral("open circuit"), 1.2, true},
                  {load, l.accent, si(s.circuit.resistance, QStringLiteral("Ω"), 2) + QStringLiteral(" load"), 2.0, false}},
                 {{f, QStringLiteral("drive"), l.ink}}, std::nullopt, false, hz);
        }
    } else if (scene_ == Scene::Transducer) {
        if (focus_ == QLatin1String("coupling")) {
            std::vector<QPointF> load, open, shorted;
            for (const auto& x : d.response)
                load.push_back({x.frequency, x.voltageAmplitude});
            for (const auto& x : d.openResponse)
                open.push_back({x.frequency, x.voltageAmplitude});
            const double top = std::max(largest(d.response, [](const BellFrequencyPoint& x) { return x.voltageAmplitude; }),
                                        largest(d.openResponse, [](const BellFrequencyPoint& x) { return x.voltageAmplitude; })) * 1.1;
            plot(p, l, right, QStringLiteral("terminal voltage: the load acts back on the resonance"), QStringLiteral("Hz"), QStringLiteral("V"),
                 d.response.front().frequency, d.response.back().frequency, 0.0, top,
                 {{open, l.violet, QStringLiteral("open circuit"), 1.4, true}, {load, l.accent, si(s.circuit.resistance, QStringLiteral("Ω"), 2), 2.0, false}},
                 {{d.description.model.shortCircuitHz, QStringLiteral("short circuit ") + si(d.description.model.shortCircuitHz, QStringLiteral("Hz"), 4), l.cool},
                  {d.description.model.openCircuitHz, QStringLiteral("open ") + si(d.description.model.openCircuitHz, QStringLiteral("Hz"), 4), l.violet}},
                 std::nullopt, false, hz);
        } else {
            // The section: layers, the neutral axis, the strain through the thickness, the field across
            // the transducer layer and the charge along the electrode - from the shown state.
            const QRectF box(right.left(), right.top(), right.width(), l.px(390));
            panelBox(p, l, box);
            p.setFont(l.small);
            p.setPen(l.ink);
            p.drawText(QPointF(box.left() + l.px(12), box.top() + l.px(22)), QStringLiteral("through the thickness at the root (section, not to scale)"));
            const BellSection& sec = d.section;
            const double h = sec.thickness();
            const QRectF sectionArea(box.left() + l.px(30), box.top() + l.px(44), l.px(170), l.px(150));
            const auto Z = [&](double z) { return sectionArea.bottom() - sectionArea.height() * z / h; };
            const std::vector<double> q = shownCoordinates();
            const double v = shownVoltage();
            const auto profile = bellBeamProfile(d, r.fidelity, q, v, 2);
            const double strainRoot = profile.front().strain;
            for (size_t layer = 0; layer < sec.bottom.size(); ++layer) {
                const QRectF band(sectionArea.left(), Z(sec.top[layer]), sectionArea.width(), Z(sec.bottom[layer]) - Z(sec.top[layer]));
                const bool piezo = int(layer) == sec.transducerLayer;
                p.setPen(Qt::NoPen);
                if (piezo) {
                    // The potential through the layer: linear between the electrodes, 0 below and the terminal
                    // voltage above (equipotential electrodes), on the diverging scale of the voltage amplitude.
                    const double vmax = std::max(1e-12, std::abs(r.voltage));
                    const float top = static_cast<float>(std::clamp(v / vmax, -1.0, 1.0));
                    const auto shade = [](float x) {
                        const float a = std::abs(x);
                        return x < 0 ? QColor::fromRgbF(0.30f - 0.1f * a, 0.38f + 0.1f * a, 0.50f + 0.45f * a) : QColor::fromRgbF(0.30f + 0.6f * a, 0.38f + 0.12f * a, 0.50f - 0.3f * a);
                    };
                    QLinearGradient g(band.bottomLeft(), band.topLeft());
                    g.setColorAt(0.0, shade(0.0f));
                    g.setColorAt(1.0, shade(top));
                    p.setBrush(g);
                } else {
                    p.setBrush(QColor(150, 120, 60));
                }
                p.drawRect(band);
                p.setPen(l.ink);
                p.drawText(QPointF(band.left() + l.px(6), band.center().y() + l.px(5)), qs(sec.materials[layer]));
            }
            // Electrodes and their potentials.
            if (sec.transducerLayer >= 0) {
                const double zt = sec.top[size_t(sec.transducerLayer)], zb = sec.bottom[size_t(sec.transducerLayer)];
                p.setPen(QPen(l.green, 3 * l.k));
                p.drawLine(QPointF(sectionArea.left(), Z(zt)), QPointF(sectionArea.right(), Z(zt)));
                p.drawLine(QPointF(sectionArea.left(), Z(zb)), QPointF(sectionArea.right(), Z(zb)));
                p.setFont(l.monoSmall);
                p.setPen(l.green);
                p.drawText(QPointF(sectionArea.right() + l.px(6), Z(zt) + l.px(4)), QStringLiteral("φ = %1").arg(si(v, QStringLiteral("V"), 3)));
                p.drawText(QPointF(sectionArea.right() + l.px(6), Z(zb) + l.px(4)), QStringLiteral("φ = 0"));
                // The field across the layer: arrows, their direction from the voltage's sign.
                const double e = profile.front().electricField;
                const double vmax = std::max(1e-12, std::abs(r.voltage));
                const double lengthPx = (Z(zb) - Z(zt)) * 0.7 * std::min(1.0, std::abs(v) / vmax);
                p.setPen(QPen(l.accent, 1.5 * l.k));
                for (int k = 1; k <= 5; ++k) {
                    const double x = sectionArea.left() + sectionArea.width() * k / 6.0;
                    const double mid = 0.5 * (Z(zt) + Z(zb));
                    const double dir = e > 0 ? -1.0 : 1.0;  // up the page is +z
                    const QPointF a(x, mid - dir * 0.5 * lengthPx), c(x, mid + dir * 0.5 * lengthPx);
                    if (lengthPx > 2) {
                        p.drawLine(a, c);
                        p.drawLine(c, c + QPointF(-l.px(3), -dir * l.px(4)));
                        p.drawLine(c, c + QPointF(l.px(3), -dir * l.px(4)));
                    }
                }
                p.setFont(l.small);
                p.setPen(l.accent);
                p.drawText(QPointF(sectionArea.left(), sectionArea.bottom() + l.px(22)), QStringLiteral("E = %1 now").arg(si(std::abs(e), QStringLiteral("V/m"), 3)));
            }
            // The neutral axis and the strain profile beside the section.
            p.setPen(QPen(l.dim, 1, Qt::DashLine));
            p.drawLine(QPointF(sectionArea.left() - l.px(10), Z(sec.neutralAxis)), QPointF(sectionArea.right() + l.px(10), Z(sec.neutralAxis)));
            const QRectF strainArea(sectionArea.right() + l.px(110), sectionArea.top(), l.px(170), sectionArea.height());
            p.setPen(QPen(l.dim, 1));
            p.drawLine(QPointF(strainArea.center().x(), strainArea.top()), QPointF(strainArea.center().x(), strainArea.bottom()));
            const double smax = std::max(1e-12, d.drive.maxStrain);
            const auto S = [&](double strain) { return strainArea.center().x() + 0.5 * strainArea.width() * std::clamp(strain / smax, -1.0, 1.0); };
            const double atBottom = sec.offset != 0.0 ? strainRoot * (0.0 - sec.neutralAxis) / sec.offset : 0.0;
            const double atTop = sec.offset != 0.0 ? strainRoot * (h - sec.neutralAxis) / sec.offset : 0.0;
            QPolygonF wedge;
            wedge << QPointF(strainArea.center().x(), Z(0.0)) << QPointF(S(atBottom), Z(0.0)) << QPointF(S(atTop), Z(h)) << QPointF(strainArea.center().x(), Z(h));
            p.setPen(QPen(l.cool, 1.5 * l.k));
            p.setBrush(QColor(110, 190, 255, 60));
            p.drawPolygon(wedge);
            p.setFont(l.small);
            p.setPen(l.cool);
            p.drawText(QPointF(strainArea.left(), sectionArea.bottom() + l.px(22)), QStringLiteral("strain, ±%1 full scale").arg(smax, 0, 'e', 1));
            // The charge the strain generates along the electrode, root to tip, at this instant.
            const QRectF strip(box.left() + l.px(30), sectionArea.bottom() + l.px(52), box.width() - l.px(60), l.px(70));
            const auto along = bellBeamProfile(d, r.fidelity, q, v, 61);
            double cmax = 1e-30;
            for (const auto& x : bellBeamProfile(d, r.fidelity, bellCoordinatesAt(r, 0.0), 0.0, 61))
                cmax = std::max(cmax, std::abs(x.chargeDensity));
            for (const auto& x : bellBeamProfile(d, r.fidelity, bellCoordinatesAt(r, 0.5 * kPi), 0.0, 61))
                cmax = std::max(cmax, std::abs(x.chargeDensity));
            p.setPen(QPen(l.dim, 1));
            p.drawLine(QPointF(strip.left(), strip.center().y()), QPointF(strip.right(), strip.center().y()));
            QPainterPath charge;
            charge.moveTo(strip.left(), strip.center().y());
            for (const auto& x : along)
                charge.lineTo(strip.left() + strip.width() * x.s, strip.center().y() - 0.5 * strip.height() * std::clamp(x.chargeDensity / cmax, -1.0, 1.0));
            charge.lineTo(strip.right(), strip.center().y());
            charge.closeSubpath();
            p.setPen(QPen(l.green, 1.4 * l.k));
            p.setBrush(QColor(140, 230, 160, 70));
            p.drawPath(charge);
            p.setFont(l.small);
            p.setPen(l.green);
            p.drawText(QPointF(strip.left(), strip.top() - l.px(6)),
                       QStringLiteral("charge generated along the electrode, root → tip (±%1)").arg(si(cmax, QStringLiteral("C/m²"), 2)));
            footnote(p, l, box.adjusted(0, 0, 0, -l.px(2)),
                     QStringLiteral("Reconstructed from the %1 state with the layer's constants e31 = d31/s11 and ε33 = ε33T − d31²/s11.").arg(qs(std::string(toString(r.fidelity)))));
        }
    } else if (scene_ == Scene::Electrical) {
        if (focus_ == QLatin1String("time")) {
            std::vector<QPointF> pts;
            for (const BellTransientSample& x : d.transient.samples)
                pts.push_back({x.time, x.voltage});
            const double a = std::abs(r.voltage) * 1.15;
            plot(p, l, right, QStringLiteral("terminal voltage from rest (the response in time)"), QStringLiteral("s"), QStringLiteral("V"), 0.0, d.transient.duration, -a, a,
                 {{pts, l.green, QStringLiteral("v(t)"), 1.0, false}}, {}, time_);
        } else {
            // Two periods of the steady state: voltage, current and instantaneous power with their average.
            const double period = 1.0 / f, R = s.circuit.resistance;
            std::vector<QPointF> v, i, pw;
            for (int k = 0; k <= 240; ++k) {
                const double t = 2.0 * period * k / 240.0;
                const double ph = 2.0 * kPi * f * t;
                const double vv = bellVoltageAt(r, ph);
                v.push_back({t * 1e3, vv / std::abs(r.voltage)});
                i.push_back({t * 1e3, (r.current * std::polar(1.0, ph)).real() / std::abs(r.current)});
                pw.push_back({t * 1e3, vv * vv / R * 1e6});
            }
            const QRectF upper(right.left(), right.top(), right.width(), l.px(200));
            const QRectF lower(right.left(), right.top() + l.px(212), right.width(), l.px(200));
            const double cursor = std::fmod(time_, 2.0 * period) * 1e3;
            plot(p, l, upper, QStringLiteral("voltage and current (each over its amplitude)"), QStringLiteral("ms"), QString(), 0.0, 2e3 * period, -1.2, 1.2,
                 {{v, l.green, QStringLiteral("v / ") + si(std::abs(r.voltage), QStringLiteral("V"), 3), 1.8, false},
                  {i, l.cool, QStringLiteral("i / ") + si(std::abs(r.current), QStringLiteral("A"), 3), 1.4, true}},
                 {}, cursor);
            const double pmax = r.peakLoadPower * 1e6 * 1.15;
            plot(p, l, lower, QStringLiteral("power in the resistor"), QStringLiteral("ms"), QStringLiteral("µW"), 0.0, 2e3 * period, 0.0, pmax,
                 {{pw, l.accent, QStringLiteral("instantaneous"), 1.8, false},
                  {{{0.0, r.loadPower * 1e6}, {2e3 * period, r.loadPower * 1e6}}, l.ink, QStringLiteral("average ") + si(r.loadPower, QStringLiteral("W"), 3), 1.2, true}},
                 {}, cursor);
        }
    } else if (scene_ == Scene::Energy) {
        if (focus_ == QLatin1String("time")) {
            std::vector<QPointF> work, stored, heat, useful, radiated, residual;
            for (const BellTransientSample& x : d.transient.samples) {
                work.push_back({x.time, x.work * 1e6});
                stored.push_back({x.time, (x.kinetic + x.elastic + x.electricalStored) * 1e6});
                heat.push_back({x.time, x.structuralLoss * 1e6});
                useful.push_back({x.time, x.useful * 1e6});
                radiated.push_back({x.time, x.radiated * 1e6});
            }
            const double top = d.transient.work * 1e6 * 1.08;
            const QRectF big(right.left() - l.px(60), right.top(), right.width() + l.px(60), l.px(330));
            plot(p, l, big, QStringLiteral("the ledger in time, from rest (cumulative energies)"), QStringLiteral("s"), QStringLiteral("µJ"), 0.0, d.transient.duration,
                 0.0, top,
                 {{work, l.ink, QStringLiteral("work of the sound"), 2.0, false}, {useful, l.accent, QStringLiteral("useful (load)"), 1.8, false},
                  {heat, l.warn, QStringLiteral("heat"), 1.6, false}, {stored, l.cool, QStringLiteral("stored"), 1.6, false},
                  {radiated, l.violet, QStringLiteral("radiated"), 1.2, true}},
                 {}, time_);
            footnote(p, l, big, QStringLiteral("Balance residual: largest %1, relative %2 (fourth-order Runge-Kutta; the energy integrals by the same rule).")
                                    .arg(si(d.transient.maxResidual, QStringLiteral("J"), 2))
                                    .arg(d.transient.relativeResidual, 0, 'e', 1));
        } else {
            // The flow: the sound's work into the resonator, out as heat, sound and through the transducer
            // into the load; band widths in proportion to the time-averaged powers.
            const QRectF area(W * 0.30, H * 0.30, W * 0.62, H * 0.40);
            panelBox(p, l, area.adjusted(-l.px(16), -l.px(40), l.px(16), l.px(30)));
            p.setFont(l.small);
            p.setPen(l.ink);
            p.drawText(QPointF(area.left(), area.top() - l.px(16)),
                       QStringLiteral("where the power goes, time-averaged in the steady state (band widths to scale)"));
            const double total = std::max(1e-30, r.inputPower);
            const double full = area.height() * 0.62;
            const auto band = [&](double x0, double y0, double x1, double y1, double watts, const QColor& c) {
                const double w = std::max(1.0, full * watts / total);
                QPainterPath path;
                path.moveTo(x0, y0 - w / 2);
                path.cubicTo((x0 + x1) / 2, y0 - w / 2, (x0 + x1) / 2, y1 - w / 2, x1, y1 - w / 2);
                path.lineTo(x1, y1 + w / 2);
                path.cubicTo((x0 + x1) / 2, y1 + w / 2, (x0 + x1) / 2, y0 + w / 2, x0, y0 + w / 2);
                path.closeSubpath();
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(c.red(), c.green(), c.blue(), 150));
                p.drawPath(path);
                return w;
            };
            const double xs = area.left(), xr = area.left() + area.width() * 0.33, xc = area.left() + area.width() * 0.66, xe = area.right();
            const double yc = area.center().y();
            const double wHeat = full * r.structuralLoss / total, wRad = full * r.radiatedPower / total, wTr = full * r.transferredPower / total;
            band(xs, yc, xr, yc, r.inputPower, l.ink);
            band(xr, yc - full / 2 + wHeat / 2, xe, area.top() + l.px(20), r.structuralLoss, l.warn);
            band(xr, yc - full / 2 + wHeat + wRad / 2, xe, area.top() + l.px(20) + std::max(10.0, wHeat) / 2 + l.px(40), r.radiatedPower, l.violet);
            band(xr, yc + full / 2 - wTr / 2, xc, yc + full / 2 - wTr / 2 + l.px(30), r.transferredPower, l.green);
            band(xc, yc + full / 2 - wTr / 2 + l.px(30), xe, area.bottom() - l.px(10), r.loadPower, l.accent);
            // Nodes and labels.
            const auto node = [&](double x, double y, double hgt, const QString& name) {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(220, 228, 240));
                p.drawRect(QRectF(x - l.px(3), y - hgt / 2, l.px(6), hgt));
                p.setPen(l.ink);
                p.setFont(l.small);
                p.drawText(QPointF(x - p.fontMetrics().horizontalAdvance(name) / 2.0, y - hgt / 2 - l.px(8)), name);
            };
            node(xr, yc, full, QStringLiteral("resonator"));
            node(xc, yc + full / 2 - wTr / 2 + l.px(30), std::max(8.0, wTr), QStringLiteral("piezoelectric layer → circuit"));
            const auto value = [&](double x, double y, const QString& name, double watts, const QColor& c) {
                p.setFont(l.normal);
                p.setPen(c);
                p.drawText(QPointF(x, y), name);
                p.setFont(l.mono);
                p.setPen(l.ink);
                p.drawText(QPointF(x, y + l.px(20)), si(watts, QStringLiteral("W"), 3) + QStringLiteral("  ") + percent(watts / total));
            };
            value(xs, yc - full / 2 - l.px(30), QStringLiteral("work of the sound on the face"), r.inputPower, l.ink);
            value(xe - l.px(200), area.top() + l.px(2), QStringLiteral("heat in the structure"), r.structuralLoss, l.warn);
            value(xe - l.px(200), area.top() + l.px(62) + std::max(10.0, wHeat) / 2, QStringLiteral("sound radiated back"), r.radiatedPower, l.violet);
            value(xe - l.px(200), area.bottom() - l.px(56), QStringLiteral("into the load: useful"), r.loadPower, l.accent);
            footnote(p, l, area.adjusted(-l.px(16), 0, l.px(16), l.px(32)),
                     QStringLiteral("Stored on average: %1 in motion and strain, %2 in the electric field. Outside the boundary: the source radiates %3; the load receives %4 of it.")
                         .arg(si(r.kineticEnergy + r.elasticEnergy, QStringLiteral("J"), 3), si(r.electricalEnergy, QStringLiteral("J"), 3),
                              si(d.acoustic.sourcePower, QStringLiteral("W"), 3))
                         .arg(QString::number(r.loadPower / std::max(1e-30, d.acoustic.sourcePower), 'e', 1)));
        }
    } else if (scene_ == Scene::Exploration) {
        if (focus_ == QLatin1String("load")) {
            std::vector<QPointF> power, efficiency;
            double pmax = 0.0;
            for (const auto& x : d.loads)
                pmax = std::max(pmax, x.loadPower);
            for (const auto& x : d.loads) {
                power.push_back({x.resistance, x.loadPower / pmax});
                efficiency.push_back({x.resistance, x.efficiency});
            }
            const QRectF big(right.left() - l.px(80), right.top(), right.width() + l.px(80), l.px(330));
            plot(p, l, big, QStringLiteral("at the drive frequency, against the load resistance"), QStringLiteral("Ω"), QString(), d.loads.front().resistance,
                 d.loads.back().resistance, 0.0, 1.1,
                 {{power, l.accent, QStringLiteral("load power / ") + si(pmax, QStringLiteral("W"), 3), 2.0, false},
                  {efficiency, l.green, QStringLiteral("conversion efficiency"), 2.0, true}},
                 {{d.bestPowerResistance, QStringLiteral("most power ") + si(d.bestPowerResistance, QStringLiteral("Ω"), 3), l.accent},
                  {d.bestEfficiencyResistance, QStringLiteral("best efficiency ") + si(d.bestEfficiencyResistance, QStringLiteral("Ω"), 3), l.green}},
                 std::nullopt, true, [](double x) { return si(x, QStringLiteral("Ω"), 2); });
        } else {
            // The operating conditions side by side, with the differences from the reference.
            QStringList rows;
            const BellOperatingCondition& ref = d.conditions.front();
            const auto change = [](double a, double b) { return b != 0.0 ? QStringLiteral("%1%2 %").arg(a >= b ? QStringLiteral("+") : QString()).arg(100.0 * (a - b) / b, 0, 'f', 0) : QString(); };
            QString header = QStringLiteral("%1").arg(QString(), -22);
            for (const auto& c : d.conditions)
                header += QStringLiteral("%1").arg(qs(c.label), -24);
            rows << header;
            const auto line = [&](const QString& name, const std::function<double(const BellOperatingCondition&)>& value, const QString& unit, int digits) {
                QString text = QStringLiteral("%1").arg(name, -22);
                for (const auto& c : d.conditions) {
                    QString cell = unit == QLatin1String("%") ? percent(value(c)) : si(value(c), unit, digits);
                    if (&c != &ref && unit == QLatin1String("%"))
                        cell += QStringLiteral(" (%1%2 pt)").arg(value(c) >= value(ref) ? QStringLiteral("+") : QString()).arg(100.0 * (value(c) - value(ref)), 0, 'f', 1);
                    else if (&c != &ref)
                        cell += QStringLiteral(" (") + change(value(c), value(ref)) + QStringLiteral(")");
                    text += QStringLiteral("%1").arg(cell, -24);
                }
                rows << text;
            };
            line(QStringLiteral("drive frequency"), [](const BellOperatingCondition& c) { return c.frequency; }, QStringLiteral("Hz"), 4);
            line(QStringLiteral("load"), [](const BellOperatingCondition& c) { return c.resistance; }, QStringLiteral("Ω"), 2);
            line(QStringLiteral("tip amplitude"), [](const BellOperatingCondition& c) { return std::abs(c.result.tipDisplacement); }, QStringLiteral("m"), 3);
            line(QStringLiteral("voltage amplitude"), [](const BellOperatingCondition& c) { return std::abs(c.result.voltage); }, QStringLiteral("V"), 3);
            line(QStringLiteral("power in the load"), [](const BellOperatingCondition& c) { return c.result.loadPower; }, QStringLiteral("W"), 3);
            line(QStringLiteral("efficiency"), [](const BellOperatingCondition& c) { return c.result.inputPower > 0.0 ? c.result.loadPower / c.result.inputPower : 0.0; },
                 QStringLiteral("%"), 3);
            const QRectF box = table(p, l, QPointF(0, l.px(240)), rows, QStringLiteral("operating conditions, each solved in this run"), true, W - l.margin);
            // Bars of the load power.
            double pmax = 0.0;
            for (const auto& c : d.conditions)
                pmax = std::max(pmax, c.result.loadPower);
            const double barTop = box.bottom() + l.px(20);
            p.setFont(l.small);
            for (size_t i = 0; i < d.conditions.size(); ++i) {
                const auto& c = d.conditions[i];
                const double w = (box.width() - l.px(230)) * c.result.loadPower / std::max(1e-30, pmax);
                const QRectF bar(box.left() + l.px(200), barTop + i * l.px(28), w, l.px(18));
                p.setPen(Qt::NoPen);
                p.setBrush(i == 0 ? l.accent : QColor(200, 170, 90));
                p.drawRect(bar);
                p.setPen(l.ink);
                p.drawText(QPointF(box.left(), bar.bottom() - l.px(3)), qs(c.label));
                p.drawText(QPointF(bar.right() + l.px(6), bar.bottom() - l.px(3)), si(c.result.loadPower, QStringLiteral("W"), 3));
            }
        }
    } else if (scene_ == Scene::Conclusion) {
        QStringList rows;
        const BellTransientResult& t = d.transient;
        if (focus_ == QLatin1String("limits")) {
            rows << QStringLiteral("The source is prescribed: a tone of a given level; the bell's shell is not solved.");
            rows << QStringLiteral("No Helmholtz resonator is part of this chain.");
            rows << QStringLiteral("The air is not solved around the resonator: the field is the source's with the baffle's image;");
            rows << QStringLiteral("  the face's radiation back is in the chain's ledger, not in the picture.");
            rows << QStringLiteral("%1: one lumped bending mode (the modal model with three modes gives %2 here, %3).")
                        .arg(qs(std::string(toString(r.fidelity))), si(d.modalDrive.loadPower, QStringLiteral("W"), 3),
                             QStringLiteral("%1%2 %").arg(d.modalDrive.loadPower >= r.loadPower ? QStringLiteral("+") : QString()).arg(100.0 * (d.modalDrive.loadPower - r.loadPower) / r.loadPower, 0, 'f', 0));
            rows << QStringLiteral("Linear piezoelectricity without dielectric loss; equipotential electrodes; leads not modelled.");
            rows << QStringLiteral("Handbook constants (PZT-5A batches differ by 10-20 %); an illustrative design, nothing measured.");
            table(p, l, QPointF(l.margin, l.px(250)), rows, QStringLiteral("Important limitations"));
        } else {
            const double eta = r.inputPower > 0.0 ? r.loadPower / r.inputPower : 0.0;
            rows << row(QStringLiteral("input (sound's work on the face)"), si(r.inputPower, QStringLiteral("W"), 3) + QStringLiteral(" average; ") + si(t.work, QStringLiteral("J"), 3) +
                                                                                  QStringLiteral(" over ") + si(t.duration, QStringLiteral("s"), 3) + QStringLiteral(" from rest"), 34);
            rows << row(QStringLiteral("useful electrical (in the load)"), si(r.loadPower, QStringLiteral("W"), 3) + QStringLiteral(" average; ") + si(t.useful, QStringLiteral("J"), 3) +
                                                                                 QStringLiteral(" over the run"), 34);
            rows << row(QStringLiteral("conversion efficiency"), percent(eta) + QStringLiteral(" steady; ") + percent(t.work > 0 ? t.useful / t.work : 0.0) + QStringLiteral(" over the run from rest"), 34);
            rows << row(QStringLiteral("  = load energy / work of the blocked pressure on the face; boundary: resonator, transducer, circuit"), QString(), 34);
            rows << row(QStringLiteral("resonant frequency"), si(d.description.model.shortCircuitHz, QStringLiteral("Hz"), 4) + QStringLiteral(" short circuit, ") +
                                                                   si(d.description.model.openCircuitHz, QStringLiteral("Hz"), 4) + QStringLiteral(" open; power peaks at ") +
                                                                   si(d.responsePeak, QStringLiteral("Hz"), 4), 34);
            rows << row(QStringLiteral("output power"), si(r.loadPower, QStringLiteral("W"), 3) + QStringLiteral(" average, ") + si(r.peakLoadPower, QStringLiteral("W"), 3) +
                                                             QStringLiteral(" peak, ") + si(std::abs(r.voltage), QStringLiteral("V"), 3) + QStringLiteral(" amplitude"), 34);
            const BellEnergyDiagnostics& run = d.runEnergy;
            const BellEnergyDiagnostics& steady = d.steadyEnergy;
            rows << row(QStringLiteral("energy-balance residual"), QStringLiteral("%1 relative over the run, largest %2 (%3)")
                                                                        .arg(run.relativeResidual, 0, 'e', 1)
                                                                        .arg(si(run.maxImbalance, QStringLiteral("J"), 2))
                                                                        .arg(run.withinTolerance ? QStringLiteral("within tolerance") : QStringLiteral("NOT within tolerance")), 34);
            rows << row(QStringLiteral("  steady state"), QStringLiteral("%1 relative (%2)")
                                                              .arg(steady.relativeResidual, 0, 'e', 1)
                                                              .arg(steady.withinTolerance ? QStringLiteral("within tolerance") : QStringLiteral("NOT within tolerance")), 34);
            rows << row(QStringLiteral("model fidelity"), qs(std::string(toString(r.fidelity))), 34);
            const QRectF card = table(p, l, QPointF(l.margin, l.px(250)), rows, QStringLiteral("Engineering conclusion: the reference design, calculated in this run"));
            footnote(p, l, card, QStringLiteral("Fidelity: ") + qs(std::string(fidelityStatement(r.fidelity))));
        }
    }
}

// --- Demo Studio ----------------------------------------------------------------------------------

resonant::Status BellPresentationController::demoStep(const json& p, const QString& runDirectory, json& result, bool& waits)
{
    waits = false;
    const std::string op = p.value("op", std::string());
    if (!system_)
        return Status::failure("the project has no Electric Bell system: " + problem_.toStdString());
    const auto says = [&]() -> Status {
        if (!p.contains("says"))
            return Status::success();
        if (!data_)
            return Status::failure("a narration states numbers before the calculation is done");
        json checked;
        Status s = checkSays(p["says"], checked);
        result["says"] = checked;
        return s;
    };
    if (op == "prepare") {
        // Starts the calculation and goes on at once: it runs while the opening is narrated.
        if (!prepare())
            return Status::failure("the calculation could not be started: " + status_.toStdString());
        result = {{"status", status_.toStdString()}, {"background", true}};
        return Status::success();
    }
    if (op == "await") {
        if (isCurrent()) {
            result = {{"status", status_.toStdString()}, {"seconds", data_->seconds}};
            return says();
        }
        if (!pending_ && !prepare())
            return Status::failure("the calculation could not be started: " + status_.toStdString());
        waits = true;
        result = {{"status", "waiting for the calculation"}};
        return Status::success();
    }
    if (op == "show") {
        if (!data_ && !pending_)
            return Status::failure("nothing is calculated: a 'prepare' step comes first");
        const Scene previousScene = scene_;
        const QString previousFocus = focus_;
        if (p.contains("scene")) {
            const auto scene = sceneOf(p["scene"].get<std::string>());
            if (!scene)
                return Status::failure("unknown scene '" + p["scene"].get<std::string>() + "'");
            scene_ = *scene;
        }
        focus_ = qs(p.value("focus", std::string()));
        if (scene_ != previousScene || focus_ != previousFocus || !active_)
            sceneShown_.restart();
        if (p.contains("field"))
            fieldOpacity_ = std::clamp(p["field"].get<double>(), 0.0, 1.0);
        if (p.contains("clock")) {
            const std::string c = p["clock"].get<std::string>();
            clock_ = c == "field" ? Clock::Field : c == "run" ? Clock::Run : Clock::Cycle;
        }
        if (p.contains("time"))
            time_ = std::max(0.0, p["time"].get<double>());
        if (p.contains("camera"))
            poseOf(p["camera"], render::CameraPose::of(viewport_->camera())).applyTo(viewport_->camera());
        if (!active_)
            setActive(true);
        applyScene();
        applyFrame();
        emit changed();
        result = {{"scene", sceneName(scene_)}, {"focus", focus_.toStdString()}};
        return says();
    }
    if (op == "play") {
        if (!active_ || !data_)
            return Status::failure("the presentation is not shown: a 'show' step after the calculation comes first");
        if (Status s = says(); !s)
            return s;
        Segment segment;
        segment.seconds = p.value("seconds", 4.0);
        const std::string c = p.value("clock", std::string(clock_ == Clock::Field ? "field" : clock_ == Clock::Run ? "run" : "cycle"));
        segment.clock = c == "field" ? Clock::Field : c == "run" ? Clock::Run : Clock::Cycle;
        // Times in seconds; a cycle clock can also count periods of the drive; "end" is the end of the run.
        const double period = 1.0 / data_->system.source.frequency;
        const auto timeOf = [&](const char* seconds, const char* periods, double fallback) {
            if (p.contains(seconds)) {
                if (p[seconds].is_string() && p[seconds].get<std::string>() == "end")
                    return data_->transient.duration;
                return p[seconds].get<double>();
            }
            if (p.contains(periods))
                return p[periods].get<double>() * period;
            return fallback;
        };
        segment.from = timeOf("from", "fromPeriods", segment.clock == clock_ ? time_ : 0.0);
        segment.to = timeOf("to", "toPeriods", segment.from);
        // "periods": a length in periods of the drive from where the clock is, so the motion continues
        // from one step to the next without a jump of phase.
        if (p.contains("periods"))
            segment.to = segment.from + p["periods"].get<double>() * period;
        if (p.contains("camera"))
            segment.camera = poseOf(p["camera"], render::CameraPose::of(viewport_->camera()));
        if (p.contains("field"))
            segment.fieldTo = std::clamp(p["field"].get<double>(), 0.0, 1.0);
        result["playbackSeconds"] = segment.seconds;
        result["simulatedFrom"] = segment.from;
        result["simulatedTo"] = segment.to;
        result["clock"] = c;
        waits = segment.seconds > 0.0;
        playSegment(segment);
        return Status::success();
    }
    if (op == "export") {
        if (!data_)
            return Status::failure("nothing has been calculated yet");
        const std::string file = p.value("file", std::string("electric-bell-report.json"));
        const QString path = QDir(runDirectory).absoluteFilePath(qs(file));
        QFile out(path);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return Status::failure("the report could not be written");
        const QByteArray bytes = QByteArray::fromStdString(report().dump(2));
        out.write(bytes);
        out.close();
        result = {{"file", file}, {"method", "electric-bell.demonstration-report"}, {"bytes", bytes.size()},
                  {"sha256", demo::sha256OfFile(path.toStdString())}, {"exported", true}};
        return Status::success();
    }
    if (op == "expect") {
        // Checks of the calculation itself: every balance and join within tolerance, the response from rest
        // balanced and settled onto the steady state.
        if (!data_)
            return Status::failure("nothing has been calculated yet");
        if (!isCurrent())
            return Status::failure("the result is stale: the project's system changed since it was calculated");
        const BellDemonstration& d = *data_;
        if (!d.drive.verified)
            return Status::failure("the steady state's stage balances are not within tolerance");
        for (const auto& c : d.conditions)
            if (!c.result.verified)
                return Status::failure("the operating condition '" + c.id + "' is not balanced within tolerance");
        if (!d.steadyEnergy.withinTolerance)
            return Status::failure("the steady state's energy balance is not within its tolerance: " + d.steadyEnergy.toleranceBasis);
        if (!d.runEnergy.withinTolerance)
            return Status::failure("the response from rest's energy balance is not within its tolerance: " + d.runEnergy.toleranceBasis);
        const double limit = p.value("maxRelativeResidual", 1e-6);
        if (!d.transient.balanced || d.transient.relativeResidual > limit)
            return Status::failure("the response from rest is not balanced: relative residual " + std::to_string(d.transient.relativeResidual));
        double late = 0.0;
        for (const auto& s : d.transient.samples)
            if (s.time > 0.9 * d.transient.duration)
                late = std::max(late, std::abs(s.tipDisplacement));
        const double steady = std::abs(d.drive.tipDisplacement);
        const double settle = steady > 0.0 ? std::abs(late - steady) / steady : 1.0;
        if (settle > p.value("maxSettling", 0.02))
            return Status::failure("the response from rest has not settled onto the steady state: " + std::to_string(settle));
        result = {{"verified", true}, {"relativeResidual", d.transient.relativeResidual}, {"settling", settle}, {"conditions", d.conditions.size()}};
        return says();
    }
    if (op == "close") {
        setActive(false);
        return Status::success();
    }
    return Status::failure("unknown bell operation '" + op + "'");
}
