#include "BellPresentationController.h"

#include "DocumentController.h"
#include "ViewportWidget.h"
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
#include <complex>
#include <cstdlib>
#include <functional>
#include <map>

using namespace resonant;
using namespace resonant::coupling;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kStrobeCycle = 0.9;  // s of playback per drawn cycle of the prime on the run clock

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


// A smooth triangle mesh of the bell's surface on given node positions (world), for drawing.
std::shared_ptr<TriangleMesh> surfaceMesh(const HandBellSurface& surface, const std::vector<Vec3>& positions)
{
    auto mesh = std::make_shared<TriangleMesh>();
    std::vector<Vec3> normals(positions.size(), Vec3::Zero());
    for (const auto& t : surface.triangles) {
        const Vec3 n = (positions[size_t(t[1])] - positions[size_t(t[0])]).cross(positions[size_t(t[2])] - positions[size_t(t[0])]);
        for (int k : t)
            normals[size_t(k)] += n;
    }
    std::vector<int> index(positions.size(), -1);
    for (const auto& t : surface.triangles) {
        std::array<std::uint32_t, 3> v{};
        for (size_t j = 0; j < 3; ++j) {
            const size_t k = size_t(t[j]);
            if (index[k] < 0)
                index[k] = int(mesh->addVertex(positions[k], normals[k].norm() > 0.0 ? Vec3(normals[k].normalized()) : Vec3::UnitZ()));
            v[j] = std::uint32_t(index[k]);
        }
        mesh->addTriangle(v[0], v[1], v[2]);
    }
    return mesh;
}

// Half of a cylindrical shell (the half towards +e2), radius r, from z0 to z1 along n: the far half of
// a tube cut along its axis, so its inside shows. Open surfaces are drawn from both sides.
std::shared_ptr<TriangleMesh> halfTube(const Vec3& centre, const Vec3& e1, const Vec3& e2, const Vec3& n, double r, double z0, double z1)
{
    auto mesh = std::make_shared<TriangleMesh>();
    const int segments = 32;
    for (int k = 0; k < segments; ++k) {
        const double a0 = kPi * k / segments, a1 = kPi * (k + 1) / segments;
        const Vec3 d0 = std::cos(a0) * e1 + std::sin(a0) * e2, d1 = std::cos(a1) * e1 + std::sin(a1) * e2;
        const Vec3 normal = (-(d0 + d1)).normalized();  // facing the axis: the inside is what shows
        const auto i0 = mesh->addVertex(centre + r * d0 + z0 * n, normal), i1 = mesh->addVertex(centre + r * d1 + z0 * n, normal);
        const auto i2 = mesh->addVertex(centre + r * d1 + z1 * n, normal), i3 = mesh->addVertex(centre + r * d0 + z1 * n, normal);
        mesh->addTriangle(i0, i1, i2);
        mesh->addTriangle(i0, i2, i3);
    }
    return mesh;
}

// Half of a flat ring (the half towards +e2) between radii r0 and r1, at height z along n.
std::shared_ptr<TriangleMesh> halfRing(const Vec3& centre, const Vec3& e1, const Vec3& e2, const Vec3& n, double r0, double r1, double z)
{
    auto mesh = std::make_shared<TriangleMesh>();
    const int segments = 32;
    for (int k = 0; k < segments; ++k) {
        const double a0 = kPi * k / segments, a1 = kPi * (k + 1) / segments;
        const Vec3 d0 = std::cos(a0) * e1 + std::sin(a0) * e2, d1 = std::cos(a1) * e1 + std::sin(a1) * e2;
        const auto i0 = mesh->addVertex(centre + r0 * d0 + z * n, n), i1 = mesh->addVertex(centre + r1 * d0 + z * n, n);
        const auto i2 = mesh->addVertex(centre + r1 * d1 + z * n, n), i3 = mesh->addVertex(centre + r0 * d1 + z * n, n);
        mesh->addTriangle(i0, i1, i2);
        mesh->addTriangle(i0, i2, i3);
    }
    return mesh;
}

// The largest translation of a full-dof shape (3 dofs per node), m per unit coordinate.
double largestTranslation(const Eigen::VectorXd& shape)
{
    double m = 0.0;
    for (Eigen::Index i = 0; i + 2 < shape.size(); i += 3)
        m = std::max(m, shape.segment<3>(i).norm());
    return m;
}

// The chain's sample at or before t.
const BellTransientSample* sampleAt(const BellTransientResult& r, double t)
{
    if (r.samples.empty())
        return nullptr;
    const auto at = std::upper_bound(r.samples.begin(), r.samples.end(), t, [](double x, const BellTransientSample& s) { return x < s.time; });
    return &*(at == r.samples.begin() ? at : at - 1);
}

// The largest |value| of the chain's samples over [t - window, t].
template <class F>
double crestOf(const BellTransientResult& r, double t, double window, F value)
{
    double best = 0.0;
    const auto at = std::upper_bound(r.samples.begin(), r.samples.end(), t, [](double x, const BellTransientSample& s) { return x < s.time; });
    for (auto it = at; it != r.samples.begin();) {
        --it;
        if (it->time < t - window)
            break;
        best = std::max(best, std::abs(value(*it)));
    }
    return best;
}

// The session's struck-bell results, one per configuration (the system, the bell and the options):
// opening the same configuration again in this session shows the same calculation, and says so.
std::map<size_t, std::shared_ptr<const StruckBellDemonstration>>& sessionResults()
{
    static std::map<size_t, std::shared_ptr<const StruckBellDemonstration>> results;
    return results;
}

}  // namespace

// --- the calculation as background jobs ------------------------------------------------------

class StruckBellPreviewJob final : public Job {
public:
    StruckBellPreviewJob(ElectricBellSystem system, HandBell bell, StruckBellOptions options)
        : system_(std::move(system)), bell_(std::move(bell)), options_(std::move(options)) {}
    std::string name() const override { return "The Electric Bell: the bell's modes and the clapper's strike"; }
    JobEnd run(JobContext& context) override
    {
        context.reportProgress(0.05, "the bell's modes and the strike");
        auto r = computeStruckBellPreview(system_, bell_, options_);
        if (!r.ok())
            return JobEnd::failed(r.message());
        result = std::make_shared<const StruckBellPreview>(r.take());
        context.reportProgress(1.0, "done");
        return JobEnd::completed("calculated in " + std::to_string(result->seconds) + " s");
    }
    std::shared_ptr<const StruckBellPreview> result;

private:
    ElectricBellSystem system_;
    HandBell bell_;
    StruckBellOptions options_;
};

class StruckBellJob final : public Job {
public:
    StruckBellJob(ElectricBellSystem system, HandBell bell, StruckBellOptions options)
        : system_(std::move(system)), bell_(std::move(bell)), options_(std::move(options)) {}
    std::string name() const override { return "The Electric Bell: the struck bell's sound, its chain and the readings"; }
    JobEnd run(JobContext& context) override
    {
        context.reportProgress(0.02, "the bell's partials radiated by the full-wave solver, then the chain they drive");
        auto r = computeStruckBellDemonstration(system_, bell_, options_);
        if (!r.ok())
            return JobEnd::failed(r.message());
        result = std::make_shared<const StruckBellDemonstration>(r.take());
        context.reportProgress(1.0, "done");
        return JobEnd::completed("calculated in " + std::to_string(result->seconds) + " s");
    }
    std::shared_ptr<const StruckBellDemonstration> result;

private:
    ElectricBellSystem system_;
    HandBell bell_;
    StruckBellOptions options_;
};

// --- construction ----------------------------------------------------------------------------

BellPresentationController::BellPresentationController(DocumentController* document, ViewportWidget* viewport, QObject* parent)
    : QObject(parent), document_(document), viewport_(viewport), bell_(HandBell::reference()), fieldSamples_(std::make_shared<std::vector<float>>())
{
    // Four seconds of ringing: the heard sound is not cut off while it is still loud (the full-wave runs are
    // harmonic, so their cost does not depend on the duration; only the time series and the chain do).
    options_.ringing.duration = 4.0;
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
    return std::hash<std::string>{}(system.toJson().dump() + bell_.toJson().dump() + options_.toJson().dump());
}

void BellPresentationController::reload()
{
    const bool hadSystem = system_.has_value();
    const size_t before = hadSystem ? fingerprintOf(*system_) : 0;
    if (active_)
        setActive(false);
    system_.reset();
    problem_.clear();
    segment_.reset();
    if (awaiting_) {
        awaiting_.reset();
        emit preparationFinished(false);
    }
    auto workspace = bellWorkspaceOf(document_->project());
    if (!workspace.ok())
        problem_ = qs(workspace.message());
    else if (workspace.value().systems.empty())
        problem_ = QStringLiteral("the project holds no Electric Bell system (project extension \"electricBell\")");
    else
        system_ = workspace.value().systems.front();
    // The same configuration opened again keeps its calculation (finished or still running); another one
    // drops it, so nothing of a different system is ever shown.
    const bool same = hadSystem && system_ && before == fingerprintOf(*system_);
    if (!same) {
        cancel();
        previewJob_.reset();
        ringingJob_.reset();
        preview_.reset();
        struck_.reset();
        origin_.clear();
        parts_.clear();
    }
    setStatus(system_ ? (isCurrent() ? origin_ : QStringLiteral("%1: not calculated yet").arg(qs(system_->name))) : problem_);
    // The struck bell takes tens of seconds (a full-wave run per partial): it starts in the background as
    // soon as a project with an Electric Bell is opened; the bell and its strike are ready in seconds.
    if (system_)
        prepare();
}

bool BellPresentationController::isCurrent() const
{
    return struck_ && system_ && dataFingerprint_ == fingerprintOf(*system_);
}

bool BellPresentationController::partReady(Part part) const
{
    if (part == Part::Preview)
        return preview() != nullptr;
    return isCurrent();
}

bool BellPresentationController::prepare()
{
    if (!system_) {
        setStatus(problem_);
        return false;
    }
    if (isCurrent())
        return true;
    const size_t key = fingerprintOf(*system_);
    if (auto it = sessionResults().find(key); it != sessionResults().end()) {
        adoptResult(it->second, true);
        return true;
    }
    if (!previewJob_ && !preview_) {
        previewJob_ = std::make_shared<StruckBellPreviewJob>(*system_, bell_, options_);
        previewJobId_ = document_->submitJob(previewJob_);
    }
    if (!ringingJob_) {
        ringingJob_ = std::make_shared<StruckBellJob>(*system_, bell_, options_);
        ringingJobId_ = document_->submitJob(ringingJob_);
    }
    setStatus(QStringLiteral("calculating: the bell's modes and the strike, then its partials' sound (full-wave) and the chain ..."));
    return true;
}

void BellPresentationController::cancel()
{
    if (previewJob_)
        document_->cancelJob(previewJobId_);
    if (ringingJob_)
        document_->cancelJob(ringingJobId_);
}

void BellPresentationController::onJobChanged(const JobInfo& info)
{
    if (!isFinished(info.state))
        return;
    if (previewJob_ && info.id == previewJobId_) {
        const std::shared_ptr<StruckBellPreviewJob> job = std::move(previewJob_);
        previewJob_.reset();
        if (info.state != JobState::Completed || !job->result) {
            setStatus(QStringLiteral("the bell's modes or the strike failed: %1").arg(qs(info.message)));
            if (awaiting_) {
                awaiting_.reset();
                emit preparationFinished(false);
            }
            return;
        }
        if (!struck_)
            adoptPreview(job->result);
        return;
    }
    if (ringingJob_ && info.id == ringingJobId_) {
        const std::shared_ptr<StruckBellJob> job = std::move(ringingJob_);
        ringingJob_.reset();
        if (info.state != JobState::Completed || !job->result) {
            setStatus(QStringLiteral("the struck bell's calculation failed: %1").arg(qs(info.message)));
            if (awaiting_) {
                awaiting_.reset();
                emit preparationFinished(false);
            }
            return;
        }
        sessionResults()[fingerprintOf(job->result->system)] = job->result;
        adoptResult(job->result, false);
    }
}

void BellPresentationController::adoptPreview(std::shared_ptr<const StruckBellPreview> preview)
{
    preview_ = std::move(preview);
    // The bell's deformation is drawn larger than calculated, by one factor for the whole demonstration:
    // its largest displacement in the first milliseconds after the strike shown as about 4 mm.
    double largestDisplacement = 0.0;
    const HandBellRinging& motion = preview_->motion;
    for (const double t : {1e-4, 3e-4, 1e-3, 2e-3, 3e-3, 5e-3})
        largestDisplacement = std::max(largestDisplacement, motion.displacementAt(motion.strike.contactDuration + t).cwiseAbs().maxCoeff());
    bellExaggeration_ = largestDisplacement > 0.0 ? niceBelow(0.004 / largestDisplacement) : 1.0;
    setStatus(QStringLiteral("the bell and its strike calculated (%1 s); its sound and the chain are being calculated ...").arg(preview_->seconds, 0, 'f', 1));
    buildParts();
    if (active_) {
        applyScene();
        applyFrame();
    }
    if (awaiting_ == Part::Preview) {
        awaiting_.reset();
        emit preparationFinished(true);
    }
}

void BellPresentationController::adoptResult(std::shared_ptr<const StruckBellDemonstration> result, bool cached)
{
    struck_ = std::move(result);
    dataFingerprint_ = fingerprintOf(struck_->system);
    if (!preview_)
        adoptPreview(std::make_shared<const StruckBellPreview>(struck_->preview));
    // The beam's deflection: its largest tip deflection under the bell's sound shown as about a sixth of its length.
    exaggeration_ = struck_->peakTip > 0.0 ? niceBelow(struck_->driven.resonator.length / 6.0 / struck_->peakTip) : 1.0;
    fieldFrame_ = struck_->field;
    // One colour scale for the sound: the largest pressure at the cantilever's face (nearer the bell it is louder: clipped).
    fieldScale_ = std::max(1e-9, struck_->peakFacePressure);
    origin_ = cached ? QStringLiteral("calculated earlier in this session from the same configuration (%1 s)").arg(struck_->seconds, 0, 'f', 1)
                     : QStringLiteral("calculated in this run (%1 s)").arg(struck_->seconds, 0, 'f', 1);
    buildParts();
    setStatus(origin_);
    logInfo("bell", "the struck hand bell " + origin_.toStdString());
    if (active_) {
        applyScene();
        applyFrame();
    }
    if (awaiting_) {
        awaiting_.reset();
        emit preparationFinished(true);
    }
}

// --- presentation ------------------------------------------------------------------------------

const char* BellPresentationController::sceneName(Scene scene)
{
    switch (scene) {
    case Scene::Overview: return "overview";
    case Scene::Strike: return "strike";
    case Scene::Ringing: return "ringing";
    case Scene::Radiation: return "radiation";
    case Scene::Resonator: return "resonator";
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
    for (Scene s : {Scene::Overview, Scene::Strike, Scene::Ringing, Scene::Radiation, Scene::Resonator, Scene::Mechanics, Scene::Transducer, Scene::Electrical,
                    Scene::Energy, Scene::Exploration, Scene::Conclusion})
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
    time_ = clock == Clock::Strike ? seconds : std::max(0.0, seconds);
    applyFrame();
}

void BellPresentationController::buildParts()
{
    parts_.clear();
    partLines_.clear();
    if (!system_)
        return;
    // The parts, drawn from the definitions (not from the scene's objects), so the picture is always the
    // configuration that was calculated: the wall with the cantilever's slot, the bell's handle, the load.
    const StruckBellPreview* pv = preview();
    const ElectricBellSystem& s = struck_ ? struck_->driven : pv ? pv->driven : *system_;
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
    const Eigen::Vector4f wallColor(0.085f, 0.095f, 0.115f, 1.0f), slotColor(0.02f, 0.02f, 0.025f, 1.0f);
    const Eigen::Vector4f resonatorColor(0.52f, 0.60f, 0.70f, 1.0f);
    partLines_.clear();
    const double gap = 0.0015, plate = 0.006;
    const double half = 0.30;
    // The resonator as the ringing solved it, or (before the ringing is in) as the preview chose it the same way.
    const manipulators::HelmholtzSpec* resonatorSpec = struck_ ? (struck_->ringing.helmholtz ? &struck_->ringing.helmholtz->spec : nullptr)
                                                               : (pv && pv->resonator ? &*pv->resonator : nullptr);
    if (resonatorSpec) {
        // The resonator from its definition: the neck through the wall at the mouth (where the face was),
        // the cavity behind the wall, the cantilever in the cavity's back wall. Cut away along the plane
        // through the mouth's axis and the beam (the near half not drawn), so its inside shows.
        const manipulators::HelmholtzSpec& spec = *resonatorSpec;
        // The mouth where the given system's face was (as the ringing puts it); the retuned beam keeps its root.
        const Vec3 mouth = system_->resonator.faceCentre();
        const double t = spec.neckLength, rn = spec.neckRadius, rc = spec.cavityRadius, depth = spec.neckLength + spec.cavityLength;
        const double xc = (mouth - root).dot(axis), cut = rc + 0.004;
        // The wall, thick enough to hold the resonator, in the beam's frame at the root: the far half (y >= 0) whole
        // but for the neck, the cavity and the beam's slot; the near half only away from the resonator (the cut).
        const double T = depth + 0.006, xmax = L + 0.5 * half;
        const double bx0 = -gap, bx1 = L + gap, by1 = 0.5 * b + gap;
        std::vector<std::pair<Vec3, Vec3>> pieces = {
            {{-half, rc, -T}, {xmax, half, 0.0}},                      // far half beyond the cavity
            {{-half, 0.0, -T}, {xc - rc, rc, 0.0}},                    // beside the cavity
            {{xc + rc, 0.0, -T}, {xmax, rc, 0.0}},
            {{xc - rc, rn, -t}, {xc + rc, rc, 0.0}},                   // around the neck
            {{xc - rc, 0.0, -t}, {xc - rn, rn, 0.0}},
            {{xc + rn, 0.0, -t}, {xc + rc, rn, 0.0}},
            {{xc - rc, by1, -T}, {xc + rc, rc, -depth}},               // the cavity's back wall, with the beam's slot
            {{std::max(xc - rc, bx1), 0.0, -T}, {xc + rc, by1, -depth}},
            {{bx0, 0.0, -T}, {bx1, by1, -depth - 0.004}},
            {{-half, -half, -T}, {xc - cut, 0.0, 0.0}},                // near half, away from the cut
            {{xc + cut, -half, -T}, {xmax, 0.0, 0.0}}};
        if (xc - rc < bx0)
            pieces.push_back({{xc - rc, 0.0, -T}, {bx0, by1, -depth}});
        for (const auto& [a, c] : pieces)
            if ((c - a).minCoeff() > 0.0)
                items.push_back({boxMesh(a, c), placed(root, frame), wallColor, false});
        items.push_back({halfTube(mouth, axis, across, n, rn, -t, 0.0), Eigen::Matrix4d::Identity(), resonatorColor, false});
        items.push_back({halfTube(mouth, axis, across, n, rc, -depth, -t), Eigen::Matrix4d::Identity(), resonatorColor, false});
        items.push_back({halfRing(mouth, axis, across, n, rn, rc, -t), Eigen::Matrix4d::Identity(), resonatorColor, false});
        // A light outline along the cut, so the neck and the cavity read against the wall.
        const Eigen::Vector4f edge(0.80f, 0.90f, 1.0f, 1.0f);
        const auto arc = [&](double r, double z) {
            for (int k = 0; k < 24; ++k) {
                const double a0 = kPi * k / 24.0, a1 = kPi * (k + 1) / 24.0;
                partLines_.push_back({mouth + r * (std::cos(a0) * axis + std::sin(a0) * across) + z * n, mouth + r * (std::cos(a1) * axis + std::sin(a1) * across) + z * n, edge});
            }
        };
        for (const double side : {-1.0, 1.0}) {
            partLines_.push_back({mouth + side * rn * axis, mouth + side * rn * axis - t * n, edge});
            partLines_.push_back({mouth + side * rc * axis - t * n, mouth + side * rc * axis - depth * n, edge});
            partLines_.push_back({mouth + side * rn * axis - t * n, mouth + side * rc * axis - t * n, edge});
            partLines_.push_back({mouth + side * rc * axis - depth * n, mouth - depth * n + side * 0.0 * axis, edge});
        }
        arc(rn, 0.0);
        arc(rn, -t);
        arc(rc, -t);
        arc(rc, -depth);
        // Before the chain is calculated, the beam at rest in the cavity's back wall, its layers from the definition.
        if (!struck_)
            if (auto section = bellSection(s); section.ok())
                for (size_t layer = 0; layer < section.value().bottom.size(); ++layer) {
                    const double h0 = section.value().bottom[layer] - section.value().thickness(), h1 = section.value().top[layer] - section.value().thickness();
                    const bool piezo = int(layer) == section.value().transducerLayer;
                    items.push_back({boxMesh({0.0, -0.5 * b, h0}, {L, 0.5 * b, h1}), placed(root - depth * n, frame),
                                     piezo ? Eigen::Vector4f(0.62f, 0.64f, 0.70f, 1.0f) : Eigen::Vector4f(0.74f, 0.56f, 0.24f, 1.0f), false});
                }
    } else if (s.resonator.mounting == "baffle") {
        const double x0 = -gap, x1 = L + gap, y0 = -0.5 * b - gap, y1 = 0.5 * b + gap;
        // The wall reaches further to the bell's side (towards -axis), where the bell hangs.
        const std::array<std::pair<Vec3, Vec3>, 4> pieces = {{{{-half, -half, -plate}, {x0, half, 0.0}},
                                                               {{x1, -half, -plate}, {L + 0.5 * half, half, 0.0}},
                                                               {{x0, -half, -plate}, {x1, y0, 0.0}},
                                                               {{x0, y1, -plate}, {x1, half, 0.0}}}};
        for (const auto& [a, c] : pieces)
            items.push_back({boxMesh(a, c), placed(root, frame), wallColor, false});
        items.push_back({boxMesh({x0, y0, -plate - 0.004}, {x1, y1, -plate}), placed(root, frame), slotColor, false});
    } else {
        items.push_back({boxMesh({-gap, -0.5 * b - gap, -0.02}, {L + gap, 0.5 * b + gap, -h - 0.0005}), placed(root, frame), wallColor, false});
    }
    // The handle above the crown: rigid, as in the sound's model (its size is that of the rigid body there).
    if (pv) {
        static const auto cylinder = primitive("cylinder", {{"radius", 1.0}, {"height", 1.0}});
        const HandBell& bell = pv->bell();
        const double crownZ = bell.profile.back()[1], radius = bell.profile.back()[0] + bell.crownThickness;
        Eigen::Matrix4d handle = placed(pv->placement.world(Vec3(0.0, 0.0, crownZ + 0.025)), pv->placement.rotation);
        handle.block<3, 3>(0, 0) = pv->placement.rotation * Eigen::DiagonalMatrix<double, 3>(radius, radius, 0.05);
        items.push_back({cylinder, handle, Eigen::Vector4f(0.42f, 0.27f, 0.15f, 1.0f), false});
    }
    // The load: a resistor near the root, schematic (its size and the leads are not modelled).
    static const auto cylinder = primitive("cylinder", {{"radius", 1.0}, {"height", 1.0}});
    Eigen::Matrix3d lying;
    lying.col(0) = across;
    lying.col(1) = n;
    lying.col(2) = axis;  // the cylinder's Z along the beam axis
    const Vec3 resistorAt = resistorPosition();
    Eigen::Matrix4d resistorModel = placed(resistorAt, lying);
    resistorModel.block<3, 3>(0, 0) = lying * Eigen::DiagonalMatrix<double, 3>(0.0015, 0.0015, 0.008);
    items.push_back({cylinder, resistorModel, Eigen::Vector4f(0.80f, 0.62f, 0.38f, 1.0f), false});
    parts_ = std::move(items);
}

resonant::Vec3 BellPresentationController::resistorPosition() const
{
    // In the open cut below the resonator's cavity when there is one (so it is seen), else beside the root on the wall.
    const StruckBellPreview* pv = preview();
    const ElectricBellSystem& s = struck_ ? struck_->driven : pv ? pv->driven : *system_;
    const Vec3 n = s.resonator.normal.normalized(), axis = s.resonator.axis.normalized(), across = n.cross(axis).normalized();
    const manipulators::HelmholtzSpec* spec = struck_ ? (struck_->ringing.helmholtz ? &struck_->ringing.helmholtz->spec : nullptr)
                                                      : (pv && pv->resonator ? &*pv->resonator : nullptr);
    if (spec)
        return s.resonator.position - (spec->neckLength + spec->cavityLength + 0.010) * n + 0.006 * axis - 0.006 * across;
    return s.resonator.position - 0.014 * axis + 0.012 * across + 0.0016 * n;
}

void BellPresentationController::applyScene()
{
    if (!active_)
        return;
    render::Renderer& renderer = viewport_->renderer();
    viewport_->setSceneVisible(false);
    renderer.background = Eigen::Vector3f(0.012f, 0.015f, 0.024f);
    viewport_->setGridVisible(false);
    viewport_->setAxesVisible(false);
    // The sound: a slab through the bell's axis and the face, shown as its middle slice.
    render::VolumeLayer& volume = renderer.volume(0);
    render::VolumeDisplay d = volume.display();
    d.visible = fieldOpacity_ > 0.0;
    d.showVolume = false;
    d.showField = true;
    d.quantity = render::VolumeQuantity::Signed;
    d.scale = fieldScale_;
    d.fieldOpacity = 0.75 * fieldOpacity_;
    d.opacityExponent = 1.0;
    d.materialOpacity = 0.0;
    d.cutAxis = -1;
    d.showSliceU = d.showSliceW = false;
    d.showSliceV = true;
    d.sliceV = 0.5;
    d.steps = 120;
    volume.setDisplay(d);
    volume.setMaterial({});
    renderer.volume(1).setField({});
    viewport_->update();
}

Eigen::VectorXd BellPresentationController::shownBellDisplacement() const
{
    const StruckBellPreview* pv = preview();
    if (!pv)
        return {};
    const HandBellRinging& motion = struck_ ? struck_->ringing : pv->motion;
    const size_t dofs = motion.modes.mesh.structure.nodes.size() * 3;
    switch (clock_) {
    case Clock::Strike:
    case Clock::Ring:
        // The bell's own free vibration after the clapper leaves the lip (zero before).
        return motion.displacementAt(time_);
    case Clock::Mode: {
        // One partial's shape at its struck amplitude, through its cycle.
        if (!struck_ || struck_->ringing.partials.empty())
            return Eigen::VectorXd::Zero(Eigen::Index(dofs));
        const HandBellPartial& p = struck_->ringing.partials[size_t(std::clamp(partial_, 0, int(struck_->ringing.partials.size()) - 1))];
        return std::abs(p.amplitude) * std::cos(2.0 * kPi * time_) * struck_->ringing.modes.modes[size_t(p.mode)].shape;
    }
    case Clock::Run: {
        // Stroboscopic: the tuned partial at the crest of each of its cycles (the other partials are not drawn here).
        if (!struck_ || struck_->tunedPartial < 0)
            return Eigen::VectorXd::Zero(Eigen::Index(dofs));
        const HandBellPartial& p = struck_->ringing.partials[size_t(struck_->tunedPartial)];
        const double tau = time_ - motion.strike.contactDuration;
        if (tau < 0.0)
            return Eigen::VectorXd::Zero(Eigen::Index(dofs));
        // Its shape cycles slowly (one cycle in kStrobeCycle seconds of playback) at its true decaying amplitude: the
        // motion itself is too fast to draw, and a picture that stood still would hide that the bell rings.
        const double omega = 2.0 * kPi * p.frequency;
        const double cycle = std::cos(2.0 * kPi * (segment_ ? segmentElapsed_ : 0.0) / kStrobeCycle);
        return cycle * std::abs(p.amplitude) * std::exp(-p.dampingRatio * omega * tau) * struck_->ringing.modes.modes[size_t(p.mode)].shape;
    }
    case Clock::Cycle:
        break;
    }
    return Eigen::VectorXd::Zero(Eigen::Index(dofs));
}

double BellPresentationController::shownBellFactor() const
{
    // A partial's shape is drawn at its own factor (its largest displacement about 5 mm); the strike and the true
    // motion at one factor for the whole demonstration. The factor in use is always on screen.
    if (struck_ && (clock_ == Clock::Mode || clock_ == Clock::Run)) {
        const auto& partials = struck_->ringing.partials;
        const int k = clock_ == Clock::Mode ? std::clamp(partial_, 0, int(partials.size()) - 1) : struck_->tunedPartial;
        if (k >= 0) {
            const double largest = std::abs(partials[size_t(k)].amplitude) * largestTranslation(struck_->ringing.modes.modes[size_t(partials[size_t(k)].mode)].shape);
            return largest > 0.0 ? niceBelow(0.005 / largest) : 1.0;
        }
    }
    return bellExaggeration_;
}

double BellPresentationController::shownBellScale() const
{
    // The colour scale: a partial's largest displacement at its struck amplitude; otherwise half the largest the bell
    // has in its first milliseconds (2 mm drawn), so the strike's waves show (larger values are clipped).
    if (struck_ && (clock_ == Clock::Mode || clock_ == Clock::Run)) {
        const auto& partials = struck_->ringing.partials;
        const int k = clock_ == Clock::Mode ? std::clamp(partial_, 0, int(partials.size()) - 1) : struck_->tunedPartial;
        if (k >= 0)
            return std::abs(partials[size_t(k)].amplitude) * largestTranslation(struck_->ringing.modes.modes[size_t(partials[size_t(k)].mode)].shape);
    }
    return 0.002 / std::max(1e-12, bellExaggeration_);
}

std::optional<Vec3> BellPresentationController::shownClapper() const
{
    const StruckBellPreview* pv = preview();
    if (!pv)
        return std::nullopt;
    // The strike's record: on its way, pressed in, then leaving at its rebound velocity. Its later swing is not
    // modelled, so on the ringing clock it is drawn only while it is still near the lip (a few milliseconds).
    if (clock_ == Clock::Strike || (clock_ == Clock::Ring && time_ <= 0.012))
        return pv->clapperAt(time_, bellExaggeration_);
    return std::nullopt;
}

const BellTransientResult* BellPresentationController::chainRun() const
{
    return struck_ ? &struck_->detail : nullptr;
}

std::vector<double> BellPresentationController::shownCoordinates() const
{
    const BellTransientResult* t = chainRun();
    if (!t || t->samples.empty())
        return {0.0};
    if (clock_ == Clock::Cycle) {
        // The beam's harmonic shape at the tuned partial, at the largest tip deflection the bell's sound gave it.
        const BellHarmonicResult& r = struck_->readings.drive;
        const double scale = std::abs(r.tipDisplacement) > 0.0 ? struck_->peakTip / std::abs(r.tipDisplacement) : 0.0;
        std::vector<double> q = bellCoordinatesAt(r, 2.0 * kPi * struck_->driven.source.frequency * time_);
        for (double& x : q)
            x *= scale;
        return q;
    }
    if (clock_ == Clock::Mode)
        return {0.0};
    if (clock_ == Clock::Run) {
        // Stroboscopic: the largest deflection of the cycle that ends at the clock.
        const double period = 1.0 / struck_->driven.source.frequency;
        return {crestOf(*t, time_, period, [](const BellTransientSample& s) { return s.tipDisplacement; })};
    }
    const BellTransientSample* s = sampleAt(*t, time_);
    return {s ? s->tipDisplacement : 0.0};
}

double BellPresentationController::shownVoltage() const
{
    const BellTransientResult* t = chainRun();
    if (!t || t->samples.empty())
        return 0.0;
    if (clock_ == Clock::Cycle) {
        const BellHarmonicResult& r = struck_->readings.drive;
        const double scale = std::abs(r.tipDisplacement) > 0.0 ? struck_->peakTip / std::abs(r.tipDisplacement) : 0.0;
        return scale * bellVoltageAt(r, 2.0 * kPi * struck_->driven.source.frequency * time_);
    }
    if (clock_ == Clock::Run) {
        const double period = 1.0 / struck_->driven.source.frequency;
        return crestOf(*t, time_, period, [](const BellTransientSample& s) { return s.voltage; });
    }
    const BellTransientSample* s = sampleAt(*t, time_);
    return s ? s->voltage : 0.0;
}

void BellPresentationController::updateField()
{
    render::VolumeLayer& volume = viewport_->renderer().volume(0);
    if (!struck_ || fieldOpacity_ <= 0.0) {
        volume.setField({});
        return;
    }
    std::vector<float> samples;
    if (clock_ == Clock::Mode) {
        // One partial's own radiation, through its cycle at its struck amplitude (no decay, no onset).
        const auto& partials = struck_->ringing.partials;
        const HandBellPartial& p = partials[size_t(std::clamp(partial_, 0, int(partials.size()) - 1))];
        const double omega = 2.0 * kPi * p.frequency;
        const std::complex<double> v = std::complex<double>(0.0, omega) * p.amplitude * std::polar(1.0, 2.0 * kPi * time_);
        samples.resize(p.fieldTransfer.size());
        for (size_t i = 0; i < samples.size(); ++i)
            samples[i] = float(std::real(p.fieldTransfer[i] * v));
    } else if (clock_ == Clock::Cycle) {
        volume.setField({});
        return;
    } else {
        samples = struck_->ringing.fieldAt(time_);
        if (samples.size() != fieldFrame_.pointCount()) {
            volume.setField({});
            return;
        }
    }
    // A new buffer each frame: the layer keeps the one it shows alive through the grid's owner.
    auto buffer = std::make_shared<std::vector<float>>(std::move(samples));
    fieldSamples_ = buffer;
    render::ScalarFieldGrid grid;
    grid.origin = fieldFrame_.origin;
    grid.axisU = fieldFrame_.axisU;
    grid.axisV = fieldFrame_.axisV;
    grid.axisW = fieldFrame_.axisW;
    grid.nu = fieldFrame_.nu;
    grid.nv = fieldFrame_.nv;
    grid.nw = fieldFrame_.nw;
    grid.owner = buffer;
    grid.samples = buffer->data();
    volume.setField(grid);
}

void BellPresentationController::updateMeshes()
{
    const StruckBellPreview* pv = preview();
    if (!pv) {
        viewport_->setScalarMesh(nullptr);
        viewport_->setPresentationItems(parts_);
        viewport_->setPresentationLines({});
        return;
    }
    std::vector<render::DrawItem> items = parts_;
    std::vector<render::LineItem> lines;
    auto mesh = std::make_shared<render::ScalarMesh>();
    mesh->diverging = true;
    mesh->scale = 1.0f;  // every part's values are given over its own scale (stated in the overlay)
    const HandBellPlacement& place = pv->placement;
    const auto& nodes = pv->modes().mesh.structure.nodes;
    // The bell: coloured by its displacement along the wall's normal in the bell scenes, bronze where it rests.
    const bool bellMoves = scene_ == Scene::Strike || scene_ == Scene::Ringing || scene_ == Scene::Radiation ||
                           (struck_ && (clock_ == Clock::Run || clock_ == Clock::Mode) && scene_ != Scene::Overview);
    const Eigen::VectorXd u = shownBellDisplacement();
    const double factor = shownBellFactor();
    std::vector<Vec3> positions(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i) {
        const Vec3 d = u.size() == Eigen::Index(3 * nodes.size()) ? Vec3(u.segment<3>(Eigen::Index(3 * i))) : Vec3::Zero();
        positions[i] = place.world(nodes[i] + factor * d);
    }
    if (bellMoves) {
        // The colour: the displacement's component along the outward normal of the wall's surface at each
        // node, over the scale the colour bar states.
        const float scale = static_cast<float>(std::max(1e-15, shownBellScale()));
        std::vector<Vec3> normals(nodes.size(), Vec3::Zero());
        for (const auto& t : pv->surface.triangles) {
            const Vec3 n = (nodes[size_t(t[1])] - nodes[size_t(t[0])]).cross(nodes[size_t(t[2])] - nodes[size_t(t[0])]);
            for (int k : t)
                normals[size_t(k)] += n;
        }
        // In the strike scene the bell is cut along the plane through its axis and the strike point, and its near
        // half (towards the camera's side, the bell's -y) is not drawn, so the clapper shows inside it.
        const bool cut = scene_ == Scene::Strike;
        std::vector<int> index(nodes.size(), -1);
        for (const auto& t : pv->surface.triangles) {
            if (cut && nodes[size_t(t[0])].y() < -1e-9 && nodes[size_t(t[1])].y() < -1e-9 && nodes[size_t(t[2])].y() < -1e-9)
                continue;
            if (cut && (nodes[size_t(t[0])].y() + nodes[size_t(t[1])].y() + nodes[size_t(t[2])].y()) < -1e-9)
                continue;
            for (int k : t) {
                if (index[size_t(k)] >= 0)
                    continue;
                const Vec3 nl = normals[size_t(k)].norm() > 0.0 ? Vec3(normals[size_t(k)].normalized()) : Vec3::UnitZ();
                const Vec3 d = u.size() == Eigen::Index(3 * nodes.size()) ? Vec3(u.segment<3>(Eigen::Index(3 * size_t(k)))) : Vec3::Zero();
                mesh->positions.push_back(positions[size_t(k)].cast<float>());
                mesh->normals.push_back(place.worldVector(nl).cast<float>());
                mesh->values.push_back(static_cast<float>(d.dot(nl)) / scale);
                index[size_t(k)] = int(mesh->positions.size() - 1);
            }
            for (int k : t)
                mesh->indices.push_back(std::uint32_t(index[size_t(k)]));
        }
    } else {
        items.push_back({surfaceMesh(pv->surface, positions), Eigen::Matrix4d::Identity(), Eigen::Vector4f(0.78f, 0.56f, 0.26f, 1.0f), false});
    }
    // The clapper: its ball as calculated (the indentation drawn larger by the bell's factor) on a rod
    // from the crown's inside (the rod and its pivot are schematic: only the ball's strike is modelled).
    if (const auto ball = shownClapper()) {
        static const auto sphere = primitive("sphere", {{"radius", 1.0}});
        Eigen::Matrix4d model = placed(*ball);
        model.block<3, 3>(0, 0) *= pv->bell().clapperRadius;
        items.push_back({sphere, model, Eigen::Vector4f(0.72f, 0.74f, 0.78f, 1.0f), false});
        const Vec3 pivot = place.world(Vec3(0.0, 0.0, pv->bell().profile.back()[1] - 0.006));
        lines.push_back({pivot, *ball, Eigen::Vector4f(0.55f, 0.58f, 0.62f, 1.0f)});
    } else if (scene_ == Scene::Overview) {
        // Before the strike (its rest and swing are not modelled): drawn where the strike scene's approach begins,
        // 6 mm from the lip, so the overview shows it inside the bell.
        static const auto sphere = primitive("sphere", {{"radius", 1.0}});
        const Vec3 rest = pv->clapperAt(-0.006);
        Eigen::Matrix4d model = placed(rest);
        model.block<3, 3>(0, 0) *= pv->bell().clapperRadius;
        items.push_back({sphere, model, Eigen::Vector4f(0.72f, 0.74f, 0.78f, 1.0f), false});
        const Vec3 pivot = place.world(Vec3(0.0, 0.0, pv->bell().profile.back()[1] - 0.006));
        lines.push_back({pivot, rest, Eigen::Vector4f(0.55f, 0.58f, 0.62f, 1.0f)});
    }
    // The beam, from the chain's state (once the chain is calculated).
    if (struck_) {
        const ElectricBellSystem& s = struck_->driven;
        const BellDemonstration& data = struck_->readings;
        const BellSection& sec = data.section;
        const Vec3 n = s.resonator.normal.normalized();
        const Vec3 axis = s.resonator.axis.normalized();
        const Vec3 across = n.cross(axis).normalized();
        // In the resonator's cavity: the beam in its back wall (drawn where the definition puts it; the coupling is lumped).
        const auto& hz = struck_->ringing.helmholtz;
        const Vec3 root = s.resonator.position - (hz ? hz->spec.neckLength + hz->spec.cavityLength : 0.0) * n;
        const double L = sec.length, b = sec.width, h = sec.thickness();
        const std::vector<double> q = shownCoordinates();
        const BellFidelity shapes = data.drive.fidelity;
        const int segments = 60;
        const std::vector<BellBeamPoint> profile = bellBeamProfile(data, shapes, q, shownVoltage(), segments + 1);
        // The colours: the deflection over the largest the bell's sound gives, or on the transducer the
        // bending strain through the section over its largest.
        const bool strain = scene_ == Scene::Transducer;
        const double strainScale = std::max(1e-15, data.drive.maxStrain * (std::abs(data.drive.tipDisplacement) > 0.0 ? struck_->peakTip / std::abs(data.drive.tipDisplacement) : 0.0));
        const double deflectionScale = std::max(1e-15, struck_->peakTip);
        const auto vertex = [&](double x, double y, double z, double w, double value, const Vec3& normal) {
            const Vec3 p = root + x * axis + y * across + (z - h + exaggeration_ * w) * n;
            mesh->positions.push_back(p.cast<float>());
            mesh->normals.push_back(normal.cast<float>());
            mesh->values.push_back(static_cast<float>(value / (strain ? strainScale : deflectionScale)));
            return static_cast<std::uint32_t>(mesh->positions.size() - 1);
        };
        const auto value = [&](const BellBeamPoint& pt, double z) {
            if (!strain)
                return pt.deflection;
            return sec.offset != 0.0 ? pt.strain * (z - sec.neutralAxis) / sec.offset : 0.0;
        };
        const auto quad = [&](std::uint32_t a, std::uint32_t b2, std::uint32_t c, std::uint32_t d) {
            for (const std::uint32_t i : {a, b2, c, a, c, d})
                mesh->indices.push_back(i);
        };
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
            const Vec3 resistorAt = resistorPosition();
            const Vec3 endA = resistorAt + 0.004 * axis, endB = resistorAt - 0.004 * axis;
            const double v = shownVoltage();
            const double vmax = std::max(1e-12, struck_->peakVoltage);
            const float glow = static_cast<float>(0.35 + 0.65 * std::min(1.0, std::abs(v) / vmax));
            const Eigen::Vector4f lead(1.0f * glow, 0.85f * glow, 0.35f * glow, 1.0f), ground(0.55f, 0.65f, 0.75f, 1.0f);
            const Vec3 a = at(0.0008, 0.25 * b, top), c = at(0.0008, -0.25 * b, bottom);
            lines.push_back({a, Vec3(a + (endA - a).dot(n) * n), lead});
            lines.push_back({Vec3(a + (endA - a).dot(n) * n), endA, lead});
            lines.push_back({c, Vec3(c + (endB - c).dot(n) * n), ground});
            lines.push_back({Vec3(c + (endB - c).dot(n) * n), endB, ground});
        }
    }
    lines.insert(lines.end(), partLines_.begin(), partLines_.end());
    viewport_->setPresentationItems(std::move(items));
    viewport_->setScalarMesh(mesh->empty() ? nullptr : mesh, {});
    viewport_->setPresentationLines(std::move(lines));
}

void BellPresentationController::applyFrame()
{
    if (!active_)
        return;
    updateField();
    updateMeshes();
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
    time_ = clock_ == Clock::Strike ? segment.from : std::max(0.0, segment.from);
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
    if (frameLocked_)
        return;  // the recording's frames move it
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
    return {"bell.diameter", "bell.height", "bell.modulus", "bell.density", "bell.damping", "clapper.diameter", "clapper.mass", "clapper.speed",
            "clapper.rebound", "strike.contact", "strike.force.peak", "strike.indentation.peak", "strike.energy.in", "strike.energy.bell",
            "strike.energy.clapper", "strike.residual", "strike.share.bell", "modes.count", "partials.count", "partial.<k>.frequency", "partial.<k>.n",
            "partial.<k>.m", "partial.<k>.amplitude", "partial.<k>.decay", "prime.frequency", "prime.n", "prime.m", "prime.decay", "bell.exaggeration",
            "exaggeration", "pressure.mouth.peak", "pressure.listener.peak", "pressure.cavity.peak", "uncertainty.face", "uncertainty.listener",
            "uncertainty.power", "grid.cell", "grid.cellsAcrossRadius", "time.arrival.mouth", "energy.strike", "energy.bell", "energy.radiated",
            "energy.damped", "energy.mouth", "energy.face", "energy.load", "helmholtz.frequency", "helmholtz.quality", "helmholtz.gain",
            "helmholtz.neck.radius", "helmholtz.neck.length", "helmholtz.cavity.radius", "helmholtz.cavity.length", "helmholtz.volume",
            "helmholtz.reradiated", "helmholtz.viscous", "helmholtz.compliance", "helmholtz.coupledGain", "energy.beam", "coupled.peak.1",
            "coupled.peak.2", "efficiency.strikeToLoad", "efficiency.beamToLoad", "efficiency.mouthToLoad", "cantilever.length", "cantilever.givenLength", "frequency.tuned", "frequency.shortCircuit", "frequency.openCircuit",
            "tip.peak", "tip.peak.time", "voltage.peak", "power.peak", "run.duration", "run.residual.relative", "run.structural", "run.radiated",
            "untuned.energy.load", "untuned.ratio", "heavier.energy.load", "heavier.ratio", "noResonator.energy.load", "noResonator.ratio", "loadFactor",
            "resistance", "resistance.bestPower", "resistance.bestEfficiency", "efficiency.bestLoad", "listener.distance", "sound.duration",
            "calculation.seconds"};
}

std::optional<double> BellPresentationController::quantity(const std::string& key) const
{
    const StruckBellPreview* pv = preview();
    if (!pv)
        return std::nullopt;
    const HandBell& b = pv->bell();
    const HandBellStrike& st = pv->strike();
    // The preview's quantities: the bell, the clapper, the strike.
    if (key == "bell.diameter") return 2.0 * b.profile.front()[0];
    if (key == "bell.height") return b.profile.back()[1] - b.profile.front()[1];
    if (key == "bell.modulus") return b.material.youngsModulus;
    if (key == "bell.density") return b.material.density;
    if (key == "bell.damping") return b.dampingRatio;
    if (key == "clapper.diameter") return 2.0 * b.clapperRadius;
    if (key == "clapper.mass") return b.clapperMass;
    if (key == "clapper.speed") return b.strikeSpeed;
    if (key == "clapper.rebound") return st.clapperVelocityOut;
    if (key == "strike.contact") return st.contactDuration;
    if (key == "strike.force.peak") return st.peakForce;
    if (key == "strike.indentation.peak") return st.indentation.empty() ? 0.0 : *std::max_element(st.indentation.begin(), st.indentation.end());
    if (key == "strike.energy.in") return st.clapperEnergyIn;
    if (key == "strike.energy.bell") return st.bellEnergy;
    if (key == "strike.energy.clapper") return st.clapperEnergyOut;
    if (key == "strike.residual") return st.residual;
    if (key == "strike.share.bell") return st.clapperEnergyIn > 0.0 ? st.bellEnergy / st.clapperEnergyIn : 0.0;
    if (key == "modes.count") return double(pv->modes().modes.size());
    if (key == "bell.exaggeration") return bellExaggeration_;
    if (!struck_)
        return std::nullopt;
    // The ringing and the chain.
    const StruckBellDemonstration& d = *struck_;
    const HandBellRinging& r = d.ringing;
    const auto partialValue = [&](size_t k, const std::string& what) -> std::optional<double> {
        if (k >= r.partials.size())
            return std::nullopt;
        const HandBellPartial& p = r.partials[k];
        const HandBellMode& m = r.modes.modes[size_t(p.mode)];
        if (what == "frequency") return p.frequency;
        if (what == "n") return double(m.nodalDiameters);
        if (what == "m") return double(m.nodalCircles);
        if (what == "amplitude") return std::abs(p.amplitude);
        if (what == "decay") return p.dampingRatio > 0.0 ? 1.0 / (p.dampingRatio * 2.0 * kPi * p.frequency) : 0.0;
        return std::nullopt;
    };
    if (key.rfind("partial.", 0) == 0) {
        const size_t dot = key.find('.', 8);
        if (dot == std::string::npos)
            return std::nullopt;
        const int k = std::atoi(key.substr(8, dot - 8).c_str()) - 1;  // narrated partials count from 1
        return k >= 0 ? partialValue(size_t(k), key.substr(dot + 1)) : std::nullopt;
    }
    if (key.rfind("prime.", 0) == 0)
        return d.tunedPartial >= 0 ? partialValue(size_t(d.tunedPartial), key.substr(6)) : std::nullopt;
    const auto& h = r.helmholtz;
    const auto peakOf = [](const std::vector<double>& v) {
        double m = 0.0;
        for (double x : v)
            m = std::max(m, std::abs(x));
        return m;
    };
    const BellTransientResult& c = d.detail;
    const auto bestLoad = [&]() -> const BellLoadPoint* {
        for (const BellLoadPoint& p : d.readings.loads)
            if (p.resistance == d.readings.bestEfficiencyResistance)
                return &p;
        return nullptr;
    };
    if (key == "partials.count") return double(r.partials.size());
    if (key == "exaggeration") return exaggeration_;
    if (key == "pressure.mouth.peak") return d.peakFacePressure;
    if (key == "pressure.listener.peak") return d.peakListenerPressure;
    if (key == "pressure.cavity.peak") return h ? std::optional<double>(peakOf(h->cavityPressure)) : std::nullopt;
    if (key == "uncertainty.face") return r.faceUncertainty;
    if (key == "uncertainty.listener") return r.listenerUncertainty;
    if (key == "uncertainty.power") return r.powerUncertainty;
    if (key == "grid.cell") return r.cellSize;
    if (key == "grid.cellsAcrossRadius") return r.cellsAcrossRadius;
    if (key == "time.arrival.mouth")
        return st.contactDuration + (d.system.resonator.faceCentre() - d.bellCentre).norm() / d.system.medium.soundSpeed;
    if (key == "energy.strike") return r.strikeEnergy;
    if (key == "energy.bell") return r.bellEnergy;
    if (key == "energy.radiated") return r.radiatedEnergy;
    if (key == "energy.damped") return r.dampedEnergy;
    if (key == "energy.mouth") return h ? std::optional<double>(h->mouthWork) : std::nullopt;
    if (key == "energy.face") return r.faceWork;
    if (key == "energy.load") return r.loadEnergy;
    if (key.rfind("helmholtz.", 0) == 0) {
        if (!h)
            return std::nullopt;
        if (key == "helmholtz.frequency") return h->analysis.frequencyHz;
        if (key == "helmholtz.quality") return h->analysis.quality;
        if (key == "helmholtz.gain") return h->gainAtPartial;
        if (key == "helmholtz.neck.radius") return h->spec.neckRadius;
        if (key == "helmholtz.neck.length") return h->spec.neckLength;
        if (key == "helmholtz.cavity.radius") return h->spec.cavityRadius;
        if (key == "helmholtz.cavity.length") return h->spec.cavityLength;
        if (key == "helmholtz.volume") return h->analysis.volume;
        if (key == "helmholtz.reradiated") return h->reradiated;
        if (key == "helmholtz.viscous") return h->viscousLoss;
        if (key == "helmholtz.compliance") return h->complianceRatio;
        if (key == "helmholtz.coupledGain") return h->coupledGain;
        return std::nullopt;
    }
    if (key == "efficiency.strikeToLoad") return r.strikeEnergy > 0.0 ? r.loadEnergy / r.strikeEnergy : 0.0;
    if (key == "energy.beam") return h ? h->workOnBeam : r.faceWork;
    if (key == "efficiency.beamToLoad") {
        const double beam = h ? h->workOnBeam : r.faceWork;
        return beam > 0.0 ? r.loadEnergy / beam : 0.0;
    }
    if (key == "coupled.peak.1") return d.coupledPeaks.size() > 0 ? std::optional<double>(d.coupledPeaks[0]) : std::nullopt;
    if (key == "coupled.peak.2") return d.coupledPeaks.size() > 1 ? std::optional<double>(d.coupledPeaks[1]) : std::nullopt;
    if (key == "efficiency.mouthToLoad") return h && h->mouthWork > 0.0 ? std::optional<double>(r.loadEnergy / h->mouthWork) : std::nullopt;
    if (key == "cantilever.length") return d.driven.resonator.length;
    if (key == "cantilever.givenLength") return d.system.resonator.length;
    if (key == "frequency.tuned") return d.driven.source.frequency;
    if (key == "frequency.shortCircuit") return d.readings.description.model.shortCircuitHz;
    if (key == "frequency.openCircuit") return d.readings.description.model.openCircuitHz;
    if (key == "tip.peak") return d.peakTip;
    if (key == "tip.peak.time") return d.peakTipTime;
    if (key == "voltage.peak") return d.peakVoltage;
    if (key == "power.peak") return d.peakLoadPower;
    if (key == "run.duration") return c.duration;
    if (key == "run.residual.relative") return c.relativeResidual;
    if (key == "run.structural") return c.structuralLoss;
    if (key == "run.radiated") return c.radiated;
    if (key == "untuned.energy.load") return d.untuned.useful;
    if (key == "untuned.ratio") return d.untuned.useful > 0.0 ? r.loadEnergy / d.untuned.useful : 0.0;
    if (key == "heavier.energy.load") return d.heavierLoad.useful;
    if (key == "heavier.ratio") return d.heavierLoad.useful > 0.0 ? r.loadEnergy / d.heavierLoad.useful : 0.0;
    if (key == "noResonator.energy.load") return d.withoutResonator.useful;
    if (key == "noResonator.ratio") return d.withoutResonator.useful > 0.0 ? r.loadEnergy / d.withoutResonator.useful : 0.0;
    if (key == "loadFactor") return d.options.loadFactor;
    if (key == "resistance") return d.driven.circuit.resistance;
    if (key == "resistance.bestPower") return d.readings.bestPowerResistance;
    if (key == "resistance.bestEfficiency") return d.readings.bestEfficiencyResistance;
    if (key == "efficiency.bestLoad") return bestLoad() ? std::optional<double>(bestLoad()->efficiency) : std::nullopt;
    if (key == "listener.distance") return (d.options.ringing.listener - d.bellCentre).norm();
    if (key == "sound.duration") return r.time.empty() ? 0.0 : r.time.back();
    if (key == "calculation.seconds") return d.seconds;
    return std::nullopt;
}

namespace {

// The factor of a stated unit to SI: "uW" -> 1e-6 (W), "%" -> 0.01, "kohm" -> 1e3, "g" -> 1e-3 (kg).
std::optional<double> unitFactor(const std::string& unit)
{
    static const std::vector<std::string> bases = {"Hz", "Pa", "dB", "m/s", "m", "s", "V/m", "V", "A", "W", "J", "N", "ohm", "F", ""};
    if (unit == "%")
        return 0.01;
    if (unit == "ppm")
        return 1e-6;
    if (unit == "kg")
        return 1.0;
    if (unit == "g")
        return 1e-3;
    for (const std::string& base : bases)
        if (unit == base)
            return 1.0;
    static const std::map<std::string, double> prefixes = {{"p", 1e-12}, {"n", 1e-9}, {"u", 1e-6}, {"µ", 1e-6}, {"m", 1e-3},
                                                           {"k", 1e3},   {"M", 1e6},  {"G", 1e9}};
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
    json r = struck_ ? struck_->toJson() : json::object();
    if (!struck_ && preview())
        r["preview"] = {{"modes", preview()->modes().toJson()}, {"strike", preview()->strike().toJson()}};
    r["origin"] = origin_.toStdString();
    r["display"] = {{"bellExaggeration", bellExaggeration_},
                    {"exaggeration", exaggeration_},
                    {"exaggerationNote", "the bell's deformation and the clapper's indentation are drawn bellExaggeration times larger, the beam's deflection "
                                         "exaggeration times larger than calculated; every number is the calculated one"},
                    {"fieldScale", {{"value", fieldScale_}, {"unit", "Pa"}, {"note", "the end of the pressure colour scale: the largest pressure at the mouth"}}},
                    {"schematic", "the clapper's rod and pivot, the handle's look, the leads and the resistor are drawn as a schematic; the resonator's "
                                  "cavity and the cantilever in its back wall are drawn from the resonator's definition (the coupling is lumped)"},
                    {"reconstruction", "strain, field and charge along the beam are reconstructed from the chain's state with the bending-layer constants "
                                       "of the models (coupling::bellBeamProfile)"}};
    return r;
}

// --- the overlay ----------------------------------------------------------------------------------

void BellPresentationController::paintOverlay(QPainter& painter, const QSize& size) const
{
    if (!active_)
        return;
    const Look l = lookFor(painter.font(), size);
    paintHeader(painter, size);
    if (!preview()) {
        painter.setFont(l.normal);
        painter.setPen(isPreparing() ? l.accent : l.warn);
        painter.drawText(l.margin, l.margin + l.px(130), isPreparing() ? status_ : QStringLiteral("Not calculated yet: nothing is shown. ") + status_);
        return;
    }
    // A changed scene's panels fade in over half a second (a display transition; nothing else changes).
    const double fade = sceneShown_.isValid() ? std::clamp(static_cast<double>(sceneShown_.elapsed()) / 500.0, 0.0, 1.0) : 1.0;
    painter.setOpacity(fade);
    paintLabels(painter);
    paintInstruments(painter, size);
    paintBellBody(painter, size);
    if (struck_)
        paintChainBody(painter, size);
    paintColourBar(painter, size);
    paintHeadline(painter, size);
    painter.setOpacity(1.0);
    if (!struck_ && scene_ != Scene::Overview) {
        painter.setFont(l.small);
        painter.setPen(l.accent);
        painter.drawText(QPointF(l.margin, l.margin + l.px(178)), status_);
    }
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
    p.drawText(l.margin, l.margin + l.px(52), QStringLiteral("A struck hand bell: its sound → a resonator → electricity"));
    // The chain, with this scene's stages lit.
    static const char* stages[] = {"hand bell", "air", "Helmholtz resonator", "cantilever", "piezoelectric layer", "load"};
    std::array<bool, 6> lit{};
    switch (scene_) {
    case Scene::Strike:
    case Scene::Ringing: lit = {true, false, false, false, false, false}; break;
    case Scene::Radiation: lit = {true, true, false, false, false, false}; break;
    case Scene::Resonator: lit = {false, true, true, false, false, false}; break;
    case Scene::Mechanics: lit = {false, false, true, true, false, false}; break;
    case Scene::Transducer: lit = {false, false, false, true, true, false}; break;
    case Scene::Electrical: lit = {false, false, false, false, true, true}; break;
    default: lit = {true, true, true, true, true, true}; break;
    }
    const bool resonator = struck_ && struck_->ringing.helmholtz.has_value();
    p.setFont(l.small);
    double x = l.margin;
    const double y = l.margin + l.px(70);
    for (int i = 0; i < 6; ++i) {
        if (i == 2 && struck_ && !resonator)
            continue;  // the chain as calculated: without a resonator when it has none
        const QString name = QString::fromUtf8(stages[i]);
        const double w = p.fontMetrics().horizontalAdvance(name) + l.px(18);
        const QRectF box(x, y, w, l.px(24));
        p.setPen(Qt::NoPen);
        p.setBrush(lit[size_t(i)] ? QColor(255, 209, 64, 60) : QColor(8, 12, 20, 150));
        p.drawRoundedRect(box, l.px(12), l.px(12));
        p.setPen(lit[size_t(i)] ? l.accent : l.dim);
        p.drawText(box, Qt::AlignCenter, name);
        x += w;
        if (i < 5) {
            p.setPen(l.dim);
            p.drawText(QRectF(x, y, l.px(22), l.px(24)), Qt::AlignCenter, QStringLiteral("→"));
            x += l.px(22);
        }
    }
    // The model's fidelity and limits, always on screen.
    p.setFont(l.small);
    p.setPen(l.dim);
    if (const StruckBellPreview* pv = preview()) {
        const QString line1 = QStringLiteral("MODEL  bell: %1 shell modes (20-node elements), an illustrative bronze profile, Hertz strike, damping assumed")
                                  .arg(pv->modes().modes.size());
        QString line2 = QStringLiteral("sound: being calculated (a full-wave run per partial) ...");
        QString line3;
        if (struck_) {
            const HandBellRinging& r = struck_->ringing;
            line2 = QStringLiteral("sound: a full-wave run per partial; grid uncertainty ±%1 at the mouth, ±%2 at the listener")
                        .arg(percent(r.faceUncertainty, 0), percent(r.listenerUncertainty, 0));
            line3 = QStringLiteral("%1 · cantilever: %2 · %3")
                        .arg(resonator ? QStringLiteral("resonator: lumped Helmholtz") : QStringLiteral("no Helmholtz resonator in this chain"),
                             qs(std::string(toString(r.chain.fidelity))), origin_);
        }
        p.drawText(QPointF(l.margin, y + l.px(44)), line1);
        p.drawText(QPointF(l.margin, y + l.px(62)), line2);
        if (!line3.isEmpty())
            p.drawText(QPointF(l.margin, y + l.px(80)), line3);
    }
}

void BellPresentationController::paintLabels(QPainter& p) const
{
    const Look l = lookFor(p.font(), QSize(viewport_->width(), viewport_->height()));
    const StruckBellPreview* pv = preview();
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
    const HandBell& b = pv->bell();
    const HandBellPlacement& place = pv->placement;
    const double crown = b.profile.back()[1];
    const ElectricBellSystem& s = struck_ ? struck_->driven : pv->driven;
    const Vec3 n = s.resonator.normal.normalized();
    const Vec3 axis = s.resonator.axis.normalized();
    const Vec3 across = n.cross(axis).normalized();
    const Vec3 root = s.resonator.position;
    const bool hasResonator = struck_ ? struck_->ringing.helmholtz.has_value() : pv->resonator.has_value();
    if (scene_ == Scene::Overview) {
        label(place.world(Vec3(-b.profile.front()[0], 0.0, 0.5 * crown)), QStringLiteral("Hand bell (illustrative profile)"),
              QStringLiteral("bronze, %1 across the lip; held by its handle").arg(si(2.0 * b.profile.front()[0], QStringLiteral("m"), 3)), QColor(235, 190, 140),
              QPointF(-l.px(70), -l.px(60)));
        label(pv->strikePoint(), QStringLiteral("Clapper"),
              QStringLiteral("steel ball %1, %2 · strikes at %3").arg(si(2.0 * b.clapperRadius, QStringLiteral("m"), 2), si(b.clapperMass * 1e3, QStringLiteral("g"), 2),
                                                                      QStringLiteral("%1 m/s").arg(b.strikeSpeed, 0, 'f', 2)),
              l.ink, QPointF(-l.px(160), l.px(150)));
        label(system_->resonator.faceCentre(), hasResonator ? QStringLiteral("Helmholtz resonator → cantilever") : QStringLiteral("Cantilever"),
              QStringLiteral("%1 brass / PZT-5A beam, tuned to the bell").arg(si(s.resonator.length, QStringLiteral("m"), 3)), l.cool,
              QPointF(l.px(140), -l.px(150)));
        label(resistorPosition(), QStringLiteral("Load"), si(s.circuit.resistance, QStringLiteral("Ω"), 2) + QStringLiteral(" resistor (schematic)"),
              QColor(240, 185, 140), QPointF(l.px(170), -l.px(30)));
    }
    if (scene_ == Scene::Strike)
        label(pv->strikePoint(), QStringLiteral("clapper strikes the lip"),
              QStringLiteral("bell cut away to show it · deformation and indentation ×%1 · rod schematic").arg(bellExaggeration_, 0, 'g', 4), l.warn,
              QPointF(-l.px(330), -l.px(170)));
    if (scene_ == Scene::Ringing && clock_ == Clock::Mode && struck_) {
        const HandBellPartial& q = struck_->ringing.partials[size_t(std::clamp(partial_, 0, int(struck_->ringing.partials.size()) - 1))];
        const HandBellMode& m = struck_->ringing.modes.modes[size_t(q.mode)];
        label(place.world(Vec3(b.profile.front()[0], 0.0, 0.3 * crown)), QStringLiteral("n = %1, m = %2 · %3").arg(m.nodalDiameters).arg(m.nodalCircles).arg(si(q.frequency, QStringLiteral("Hz"), 4)),
              QStringLiteral("%1 nodal meridians, %2 nodal circle%3 · drawn ×%4").arg(2 * m.nodalDiameters).arg(m.nodalCircles).arg(m.nodalCircles == 1 ? QString() : QStringLiteral("s")).arg(shownBellFactor(), 0, 'g', 4),
              l.accent, QPointF(-l.px(420), -l.px(160)));
    }
    if (scene_ == Scene::Resonator && struck_ && struck_->ringing.helmholtz) {
        const auto& h = *struck_->ringing.helmholtz;
        label(struck_->system.resonator.faceCentre(), QStringLiteral("mouth: neck %1 × %2").arg(si(2.0 * h.spec.neckRadius, QStringLiteral("m"), 2), si(h.spec.neckLength, QStringLiteral("m"), 2)),
              QStringLiteral("flush in the wall where the sound arrives"), l.cool, QPointF(-l.px(80), -l.px(80)));
        label(struck_->system.resonator.faceCentre() - (h.spec.neckLength + 0.5 * h.spec.cavityLength) * n + h.spec.cavityRadius * across,
              QStringLiteral("cavity %1 across, %2 deep").arg(si(2.0 * h.spec.cavityRadius, QStringLiteral("m"), 2), si(h.spec.cavityLength, QStringLiteral("m"), 3)),
              QStringLiteral("the cantilever in its back wall (cut away to show it)"), l.ink, QPointF(-l.px(260), -l.px(60)));
    }
    if ((scene_ == Scene::Mechanics || scene_ == Scene::Transducer || scene_ == Scene::Exploration) && struck_) {
        label(root + 0.35 * s.resonator.length * axis, QStringLiteral("deflection drawn ×%1").arg(exaggeration_, 0, 'g', 4),
              QStringLiteral("true largest tip deflection %1").arg(si(struck_->peakTip, QStringLiteral("m"), 3)), l.warn, QPointF(-l.px(150), -l.px(120)));
    }
    if (scene_ == Scene::Electrical && struck_)
        label(resistorPosition(), QStringLiteral("Load resistor"),
              si(s.circuit.resistance, QStringLiteral("Ω"), 2) + QStringLiteral(" · leads and resistor drawn schematically"), QColor(240, 185, 140),
              QPointF(-l.px(90), l.px(110)));
}

void BellPresentationController::paintInstruments(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    const StruckBellPreview& pv = *preview();
    const HandBell& b = pv.bell();
    const HandBellStrike& st = pv.strike();
    QStringList rows;
    const auto rate = [&]() {
        return segment_ && segment_->seconds > 0.0 ? (segment_->to - segment_->from) / segment_->seconds : 0.0;
    };
    switch (scene_) {
    case Scene::Overview:
        rows << row(QStringLiteral("bell, across the lip"), si(2.0 * b.profile.front()[0], QStringLiteral("m"), 3));
        rows << row(QStringLiteral("bell metal (typical)"), QStringLiteral("E %1, ρ %2 kg/m³").arg(si(b.material.youngsModulus, QStringLiteral("Pa"), 3)).arg(b.material.density, 0, 'f', 0));
        rows << row(QStringLiteral("damping (assumed)"), QStringLiteral("ζ = %1").arg(b.dampingRatio, 0, 'g', 2));
        rows << row(QStringLiteral("clapper"), QStringLiteral("%1 steel, %2 at %3 m/s").arg(si(2.0 * b.clapperRadius, QStringLiteral("m"), 2), si(b.clapperMass * 1e3, QStringLiteral("g"), 2)).arg(b.strikeSpeed, 0, 'f', 2));
        rows << row(QStringLiteral("bell's lip above the wall"), si(options_.ringing.height, QStringLiteral("m"), 3));
        rows << row(QStringLiteral("axis beside the mouth"), si(options_.ringing.offset, QStringLiteral("m"), 3));
        if (pv.primeFrequency > 0.0) {
            if (pv.resonator)
                rows << row(QStringLiteral("Helmholtz resonator"), QStringLiteral("tuned to the prime, %1").arg(si(pv.primeFrequency, QStringLiteral("Hz"), 4)));
            rows << row(QStringLiteral("cantilever"), QStringLiteral("%1 (retuned from %2)").arg(si(pv.driven.resonator.length, QStringLiteral("m"), 3), si(system_->resonator.length, QStringLiteral("m"), 3)));
        }
        rows << row(QStringLiteral("load"), si(pv.driven.circuit.resistance, QStringLiteral("Ω"), 2));
        break;
    case Scene::Strike:
        rows << row(QStringLiteral("time from first touch"), si(time_, QStringLiteral("s"), 3));
        rows << row(QStringLiteral("slow motion"), QStringLiteral("1 s shows %1").arg(si(rate(), QStringLiteral("s"), 3)));
        rows << row(QStringLiteral("contact lasts"), si(st.contactDuration, QStringLiteral("s"), 3));
        rows << row(QStringLiteral("largest force"), si(st.peakForce, QStringLiteral("N"), 3));
        rows << row(QStringLiteral("clapper brings"), si(st.clapperEnergyIn, QStringLiteral("J"), 3));
        rows << row(QStringLiteral("  into the bell"), si(st.bellEnergy, QStringLiteral("J"), 3) + QStringLiteral(" (") + percent(st.bellEnergy / st.clapperEnergyIn, 0) + QStringLiteral(")"));
        rows << row(QStringLiteral("  kept by the clapper"), si(st.clapperEnergyOut, QStringLiteral("J"), 3) + QStringLiteral(" (rebounds at %1 m/s)").arg(std::abs(st.clapperVelocityOut), 0, 'f', 2));
        rows << row(QStringLiteral("  balance residual"), si(st.residual, QStringLiteral("J"), 2));
        break;
    case Scene::Ringing:
        if (struck_ && clock_ == Clock::Mode) {
            const HandBellPartial& q = struck_->ringing.partials[size_t(std::clamp(partial_, 0, int(struck_->ringing.partials.size()) - 1))];
            const HandBellMode& m = struck_->ringing.modes.modes[size_t(q.mode)];
            rows << row(QStringLiteral("partial"), QStringLiteral("%1 of %2").arg(partial_ + 1).arg(struck_->ringing.partials.size()));
            rows << row(QStringLiteral("frequency"), si(q.frequency, QStringLiteral("Hz"), 4));
            rows << row(QStringLiteral("nodal diameters, circles"), QStringLiteral("n = %1, m = %2").arg(m.nodalDiameters).arg(m.nodalCircles));
            rows << row(QStringLiteral("struck amplitude"), si(std::abs(q.amplitude), QStringLiteral("m"), 3) + QStringLiteral(" (modal)"));
            rows << row(QStringLiteral("decay time 1/(ζω)"), si(1.0 / (q.dampingRatio * 2.0 * kPi * q.frequency), QStringLiteral("s"), 3));
            rows << row(QStringLiteral("shape drawn"), QStringLiteral("×%1").arg(shownBellFactor(), 0, 'g', 4));
        } else {
            rows << row(QStringLiteral("time after the strike"), si(time_, QStringLiteral("s"), 3));
            rows << row(QStringLiteral("modes of the bell"), QString::number(pv.modes().modes.size()));
            if (struck_)
                rows << row(QStringLiteral("partials in the sound"), QString::number(struck_->ringing.partials.size()));
        }
        break;
    case Scene::Radiation:
        rows << row(QStringLiteral("time after the strike"), si(time_, QStringLiteral("s"), 3));
        rows << row(QStringLiteral("slow motion"), QStringLiteral("1 s shows %1").arg(si(rate(), QStringLiteral("s"), 3)));
        if (struck_) {
            const HandBellRinging& r = struck_->ringing;
            rows << row(QStringLiteral("peak at the mouth"), si(struck_->peakFacePressure, QStringLiteral("Pa"), 3) + QStringLiteral(" ± ") + percent(r.faceUncertainty, 0));
            rows << row(QStringLiteral("peak at the listener"), si(struck_->peakListenerPressure, QStringLiteral("Pa"), 3) + QStringLiteral(" ± ") + percent(r.listenerUncertainty, 0));
            rows << row(QStringLiteral("sound radiated (%1)").arg(si(r.time.empty() ? 0.0 : r.time.back(), QStringLiteral("s"), 2)), si(r.radiatedEnergy, QStringLiteral("J"), 3) + QStringLiteral(" ± ") + percent(r.powerUncertainty, 0));
            rows << row(QStringLiteral("grid"), QStringLiteral("%1 cells, %2 across the radius").arg(si(r.cellSize, QStringLiteral("m"), 2)).arg(r.cellsAcrossRadius, 0, 'f', 1));
            rows << row(QStringLiteral("  checked against"), QStringLiteral("a grid %1 × coarser").arg(options_.ringing.resolutionCheck, 0, 'g', 3));
        }
        break;
    case Scene::Resonator:
        if (struck_ && struck_->ringing.helmholtz) {
            const auto& h = *struck_->ringing.helmholtz;
            rows << row(QStringLiteral("time after the strike"), si(time_, QStringLiteral("s"), 3));
            rows << row(QStringLiteral("tuned to"), si(h.analysis.frequencyHz, QStringLiteral("Hz"), 4) + QStringLiteral(" (the prime ") + si(h.tunedTo, QStringLiteral("Hz"), 4) + QStringLiteral(")"));
            rows << row(QStringLiteral("quality factor (empty)"), QStringLiteral("%1").arg(h.analysis.quality, 0, 'f', 1));
            rows << row(QStringLiteral("gain, empty / loaded"), QStringLiteral("%1 / %2").arg(h.gainAtPartial, 0, 'f', 0).arg(h.coupledGain, 0, 'f', 1));
            rows << row(QStringLiteral("neck"), QStringLiteral("%1 × %2").arg(si(2.0 * h.spec.neckRadius, QStringLiteral("m"), 2), si(h.spec.neckLength, QStringLiteral("m"), 2)));
            rows << row(QStringLiteral("cavity"), QStringLiteral("%1 across, %2 deep").arg(si(2.0 * h.spec.cavityRadius, QStringLiteral("m"), 2), si(h.spec.cavityLength, QStringLiteral("m"), 3)));
            rows << row(QStringLiteral("sound's work at the mouth"), si(h.mouthWork, QStringLiteral("J"), 3));
            rows << row(QStringLiteral("  re-radiated, viscous"), si(h.reradiated, QStringLiteral("J"), 3) + QStringLiteral(", ") + si(h.viscousLoss, QStringLiteral("J"), 3));
            rows << row(QStringLiteral("  work on the cantilever"), si(h.workOnBeam, QStringLiteral("J"), 3));
        }
        break;
    case Scene::Mechanics:
        if (struck_) {
            const BellDemonstration& d = struck_->readings;
            rows << row(QStringLiteral("time after the strike"), si(time_, QStringLiteral("s"), 3));
            rows << row(QStringLiteral("tuned to the prime"), si(struck_->driven.source.frequency, QStringLiteral("Hz"), 4));
            rows << row(QStringLiteral("natural, short / open"), si(d.description.model.shortCircuitHz, QStringLiteral("Hz"), 4) + QStringLiteral(" / ") + si(d.description.model.openCircuitHz, QStringLiteral("Hz"), 4));
            if (struck_->coupledPeaks.size() >= 2)
                rows << row(QStringLiteral("with the resonator"), si(struck_->coupledPeaks[0], QStringLiteral("Hz"), 3) + QStringLiteral(" and ") + si(struck_->coupledPeaks[1], QStringLiteral("Hz"), 3));
            rows << row(QStringLiteral("length"), QStringLiteral("%1 (retuned from %2)").arg(si(struck_->driven.resonator.length, QStringLiteral("m"), 3), si(struck_->system.resonator.length, QStringLiteral("m"), 3)));
            rows << row(QStringLiteral("largest tip deflection"), si(struck_->peakTip, QStringLiteral("m"), 3) + QStringLiteral(" at ") + si(struck_->peakTipTime, QStringLiteral("s"), 3));
            if (struck_->ringing.helmholtz && !struck_->ringing.time.empty()) {
                // The pressure driving it: the cavity's, at the crest of the cycle that ends at the clock.
                const auto& t = struck_->ringing.time;
                const auto& pc = struck_->ringing.helmholtz->cavityPressure;
                const double period = 1.0 / struck_->driven.source.frequency;
                double crest = 0.0, largestCavity = 0.0;
                for (size_t i = 0; i < t.size() && i < pc.size(); ++i) {
                    largestCavity = std::max(largestCavity, std::abs(pc[i]));
                    if (t[i] <= time_ && t[i] > time_ - period)
                        crest = std::max(crest, std::abs(pc[i]));
                }
                rows << row(QStringLiteral("cavity pressure now"), si(crest, QStringLiteral("Pa"), 3) + QStringLiteral(" (largest ") + si(largestCavity, QStringLiteral("Pa"), 3) + QStringLiteral(")"));
            }
            rows << row(QStringLiteral("quality factor"), QStringLiteral("%1 (ζ = %2)").arg(1.0 / (2.0 * d.description.model.dampingRatio), 0, 'f', 0).arg(d.description.model.dampingRatio));
        }
        break;
    case Scene::Transducer:
        if (struck_) {
            const BellDemonstration& d = struck_->readings;
            const int layer = d.section.transducerLayer;
            const double hp = d.section.top[size_t(layer)] - d.section.bottom[size_t(layer)];
            rows << row(QStringLiteral("time after the strike"), si(time_, QStringLiteral("s"), 3));
            rows << row(QStringLiteral("largest voltage"), si(struck_->peakVoltage, QStringLiteral("V"), 3));
            rows << row(QStringLiteral("largest field (layer)"), si(struck_->peakVoltage / hp, QStringLiteral("V/m"), 3));
            rows << row(QStringLiteral("e31 (bending layer)"), QStringLiteral("%1 C/m²").arg(d.section.e31, 0, 'f', 2));
            rows << row(QStringLiteral("capacitance"), si(d.description.model.capacitance, QStringLiteral("F"), 3));
            rows << row(QStringLiteral("coupling k²"), QStringLiteral("%1").arg(d.description.model.couplingSquared, 0, 'f', 4));
        }
        break;
    case Scene::Electrical:
        if (struck_) {
            const BellTransientSample* now = sampleAt(struck_->detail, time_);
            rows << row(QStringLiteral("time after the strike"), si(time_, QStringLiteral("s"), 3));
            rows << row(QStringLiteral("largest voltage"), si(struck_->peakVoltage, QStringLiteral("V"), 3));
            rows << row(QStringLiteral("largest power"), si(struck_->peakLoadPower, QStringLiteral("W"), 3));
            rows << row(QStringLiteral("energy into the load"), si(struck_->ringing.loadEnergy, QStringLiteral("J"), 3) + QStringLiteral(" in ") + si(struck_->detail.duration, QStringLiteral("s"), 2));
            if (now)
                rows << row(QStringLiteral("so far"), si(now->useful, QStringLiteral("J"), 3));
        }
        break;
    case Scene::Energy:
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
    const StruckBellPreview& pv = *preview();
    QString value, label;
    switch (scene_) {
    case Scene::Strike:
        value = si(pv.strike().peakForce, QStringLiteral("N"), 3);
        label = QStringLiteral("the clapper's blow, over %1").arg(si(pv.strike().contactDuration, QStringLiteral("s"), 3));
        break;
    case Scene::Ringing:
        if (struck_ && struck_->tunedPartial >= 0) {
            const HandBellPartial& q = struck_->ringing.partials[size_t(struck_->tunedPartial)];
            const HandBellMode& m = struck_->ringing.modes.modes[size_t(q.mode)];
            value = si(q.frequency, QStringLiteral("Hz"), 3);
            label = QStringLiteral("the prime (n = %1, m = %2): the partial the chain is tuned to").arg(m.nodalDiameters).arg(m.nodalCircles);
        }
        break;
    case Scene::Radiation:
        if (struck_) {
            value = si(struck_->peakFacePressure, QStringLiteral("Pa"), 3) + QStringLiteral(" ± ") + percent(struck_->ringing.faceUncertainty, 0);
            label = QStringLiteral("largest sound pressure at the resonator's mouth (full-wave, grid uncertainty)");
        }
        break;
    case Scene::Resonator:
        if (struck_ && struck_->ringing.helmholtz) {
            value = QStringLiteral("× %1").arg(struck_->ringing.helmholtz->coupledGain, 0, 'f', 1);
            label = QStringLiteral("cavity over mouth pressure at %1, the cantilever acting back").arg(si(struck_->ringing.helmholtz->tunedTo, QStringLiteral("Hz"), 3));
        }
        break;
    case Scene::Mechanics:
        if (struck_) {
            value = si(struck_->peakTip, QStringLiteral("m"), 3);
            label = QStringLiteral("largest tip deflection, %1 after the strike").arg(si(struck_->peakTipTime, QStringLiteral("s"), 3));
        }
        break;
    case Scene::Transducer:
        if (struck_) {
            value = si(struck_->peakVoltage, QStringLiteral("V"), 3);
            label = QStringLiteral("largest voltage across the piezoelectric layer");
        }
        break;
    case Scene::Electrical:
        if (struck_) {
            value = si(struck_->ringing.loadEnergy, QStringLiteral("J"), 3);
            label = QStringLiteral("into the %1 load from one strike").arg(si(struck_->driven.circuit.resistance, QStringLiteral("Ω"), 2));
        }
        break;
    case Scene::Energy:
        if (struck_ && struck_->ringing.strikeEnergy > 0.0) {
            value = QStringLiteral("%1 %").arg(100.0 * struck_->ringing.loadEnergy / struck_->ringing.strikeEnergy, 0, 'g', 2);
            label = QStringLiteral("of the clapper's energy reaches the load");
        }
        break;
    case Scene::Exploration:
        if (struck_ && focus_ != QLatin1String("load") && struck_->withoutResonator.useful > 0.0) {
            value = QStringLiteral("× %1").arg(struck_->ringing.loadEnergy / struck_->withoutResonator.useful, 0, 'f', 0);
            label = QStringLiteral("energy in the load with the resonator, against without it");
        } else if (struck_ && focus_ == QLatin1String("load")) {
            value = si(struck_->readings.bestPowerResistance, QStringLiteral("Ω"), 3) + QStringLiteral("  ≠  ") + si(struck_->readings.bestEfficiencyResistance, QStringLiteral("Ω"), 3);
            label = QStringLiteral("at the prime: the load for the most power is not the load for the best efficiency");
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
    const bool field = fieldOpacity_ > 0.0 && struck_ && clock_ != Clock::Cycle;
    const bool bell = !field && (scene_ == Scene::Strike || scene_ == Scene::Ringing);
    const bool beam = !field && struck_ && (scene_ == Scene::Mechanics || scene_ == Scene::Transducer || scene_ == Scene::Exploration);
    if (!field && !bell && !beam)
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
        title = QStringLiteral("sound pressure on the slice through the bell and the mouth (full-wave; clipped beyond: the bell's near field is louder)");
        lo = QStringLiteral("−") + si(fieldScale_, QStringLiteral("Pa"), 3);
        hi = QStringLiteral("+") + si(fieldScale_, QStringLiteral("Pa"), 3);
    } else if (bell) {
        const double a = shownBellScale();
        title = QStringLiteral("the bell's displacement along its wall's normal, calculated (the shape drawn ×%1; clipped beyond)").arg(shownBellFactor(), 0, 'g', 4);
        lo = QStringLiteral("−") + si(a, QStringLiteral("m"), 3);
        hi = QStringLiteral("+") + si(a, QStringLiteral("m"), 3);
    } else if (scene_ == Scene::Transducer) {
        const BellDemonstration& d = struck_->readings;
        const double strain = d.drive.maxStrain * (std::abs(d.drive.tipDisplacement) > 0.0 ? struck_->peakTip / std::abs(d.drive.tipDisplacement) : 0.0);
        title = QStringLiteral("bending strain (compression − / tension +), reconstructed from the chain's state");
        lo = QStringLiteral("−%1").arg(strain, 0, 'e', 1);
        hi = QStringLiteral("+%1").arg(strain, 0, 'e', 1);
    } else {
        title = QStringLiteral("deflection, calculated (the shape is drawn ×%1)").arg(exaggeration_, 0, 'g', 4);
        lo = QStringLiteral("−") + si(struck_->peakTip, QStringLiteral("m"), 3);
        hi = QStringLiteral("+") + si(struck_->peakTip, QStringLiteral("m"), 3);
    }
    p.drawText(bar.left(), bar.top() - l.px(7), title);
    p.drawText(bar.left(), bar.bottom() + l.px(17), lo);
    p.drawText(bar.right() - p.fontMetrics().horizontalAdvance(hi), bar.bottom() + l.px(17), hi);
    p.drawText(bar.center().x() - l.px(3), bar.bottom() + l.px(17), QStringLiteral("0"));
}

void BellPresentationController::paintBellBody(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    const StruckBellPreview& pv = *preview();
    const double W = size.width();
    const QRectF right(W - l.margin - l.px(560), l.px(300), l.px(560), l.px(260));
    if (scene_ == Scene::Strike) {
        // The contact force in time: the Hertz contact of the ball on the lip.
        const HandBellStrike& st = pv.strike();
        std::vector<QPointF> force;
        for (size_t i = 0; i < st.time.size(); ++i)
            force.push_back({st.time[i] * 1e6, st.force[i]});
        const double t1 = st.contactDuration * 1e6 * 1.15;
        plot(p, l, right, QStringLiteral("contact force between the clapper and the lip (Hertz)"), QStringLiteral("µs"), QStringLiteral("N"), 0.0, t1, 0.0, st.peakForce * 1.15,
             {{force, l.accent, QStringLiteral("F(t) = K d^3/2"), 2.0, false}}, {{st.contactDuration * 1e6, QStringLiteral("separation"), l.cool}},
             std::clamp(time_ * 1e6, 0.0, t1));
        footnote(p, l, right, QStringLiteral("Elastic contact, no contact loss; the bell's response through its %1 lowest modes during the contact.").arg(pv.modes().modes.size()));
        return;
    }
    if (!struck_)
        return;
    const HandBellRinging& r = struck_->ringing;
    if (scene_ == Scene::Ringing) {
        if (clock_ == Clock::Mode || focus_ == QLatin1String("modes")) {
            QStringList rows;
            rows << QStringLiteral("%1%2%3%4").arg(QStringLiteral("  "), -4).arg(QStringLiteral("frequency"), -14).arg(QStringLiteral("n, m"), -10).arg(QStringLiteral("decay 1/(ζω)"));
            for (size_t k = 0; k < r.partials.size(); ++k) {
                const HandBellPartial& q = r.partials[k];
                const HandBellMode& m = r.modes.modes[size_t(q.mode)];
                const QString mark = int(k) == partial_ && clock_ == Clock::Mode ? QStringLiteral("▶ ") : int(k) == struck_->tunedPartial ? QStringLiteral("● ") : QStringLiteral("  ");
                rows << QStringLiteral("%1%2%3%4").arg(mark, -4).arg(si(q.frequency, QStringLiteral("Hz"), 4), -14).arg(QStringLiteral("%1, %2").arg(m.nodalDiameters).arg(m.nodalCircles), -10)
                            .arg(si(1.0 / (q.dampingRatio * 2.0 * kPi * q.frequency), QStringLiteral("s"), 3));
            }
            const QRectF box = table(p, l, QPointF(0, l.px(300)), rows, QStringLiteral("the bell's partials in its sound (● the prime)"), true, W - l.margin);
            footnote(p, l, box, QStringLiteral("n: nodal diameters (2n nodal meridians); m: nodal circles. Degenerate pairs ring at the same frequency, turned by 90/n degrees."));
        } else {
            // The decay: each tone's level at the listener (a degenerate pair rings as one tone), in decibels so that
            // every decay is a straight line; what is heard is their sum.
            std::vector<Series> series;
            const QColor colours[] = {l.cool, l.accent, l.violet, l.green, l.warn, l.ink};
            const double t1 = r.time.empty() ? 1.0 : r.time.back();
            std::vector<double> tones;
            for (const HandBellPartial& q : r.partials)
                if (std::none_of(tones.begin(), tones.end(), [&](double f) { return std::abs(f - q.frequency) <= 1e-9 * f; }))
                    tones.push_back(q.frequency);
            double top = -1e9;
            const double tunedFrequency = struck_->tunedPartial >= 0 ? r.partials[size_t(struck_->tunedPartial)].frequency : 0.0;
            for (size_t k = 0; k < tones.size(); ++k) {
                Series s;
                for (int i = 1; i <= 200; ++i) {
                    const double t = t1 * i / 200.0;
                    const double e = struckBellToneEnvelope(*struck_, tones[k], t);
                    if (e <= 0.0)
                        continue;
                    const double level = 20.0 * std::log10(e / 20e-6);
                    top = std::max(top, level);
                    s.points.push_back({t, level});
                }
                const HandBellMode* m = nullptr;
                for (const HandBellPartial& q : r.partials)
                    if (std::abs(q.frequency - tones[k]) <= 1e-9 * tones[k])
                        m = &r.modes.modes[size_t(q.mode)];
                s.color = colours[k % 6];
                s.name = si(tones[k], QStringLiteral("Hz"), 3) + (m ? QStringLiteral(" (%1, %2)").arg(m->nodalDiameters).arg(m->nodalCircles) : QString());
                s.width = std::abs(tones[k] - tunedFrequency) <= 1e-9 * tunedFrequency ? 2.4 : 1.4;
                series.push_back(s);
            }
            const double ceiling = 10.0 * std::ceil(top / 10.0 + 0.05);
            plot(p, l, right.adjusted(0, 0, 0, l.px(40)), QStringLiteral("each tone's level at the listener (dB re 20 µPa): the ringing decays"), QStringLiteral("s"), QStringLiteral("dB"),
                 0.0, t1, ceiling - 60.0, ceiling, series, {}, time_);
            footnote(p, l, right.adjusted(0, 0, 0, l.px(40)),
                     QStringLiteral("Heard: the listener's pressure, computed in this run (%1 away), normalized to its peak of %2 ± %3. The bell: its prime's shape cycling slowly at its true decaying amplitude.")
                         .arg(si((struck_->options.ringing.listener - struck_->bellCentre).norm(), QStringLiteral("m"), 2), si(struck_->peakListenerPressure, QStringLiteral("Pa"), 3),
                              percent(r.listenerUncertainty, 0)));
        }
        return;
    }
    if (scene_ == Scene::Radiation) {
        // The pressure at the mouth in time: the sound arriving.
        std::vector<QPointF> pts;
        const double t1 = std::max(0.005, segment_ ? std::max(segment_->to, 0.005) : time_);
        for (size_t i = 0; i < r.time.size() && r.time[i] <= t1; ++i)
            pts.push_back({r.time[i] * 1e3, r.facePressure[i]});
        const double a = struck_->peakFacePressure * 1.2;
        const double arrival = (r.strike.contactDuration + (struck_->system.resonator.faceCentre() - struck_->bellCentre).norm() / struck_->system.medium.soundSpeed) * 1e3;
        plot(p, l, right, QStringLiteral("the bell's sound at the resonator's mouth (blocked pressure)"), QStringLiteral("ms"), QStringLiteral("Pa"), 0.0, t1 * 1e3, -a, a,
             {{pts, l.accent, QStringLiteral("p(t): the kept partials' sum"), 1.6, false}}, {{arrival, QStringLiteral("arrives"), l.cool}}, time_ * 1e3);
        footnote(p, l, right, QStringLiteral("Each partial radiated by its own full-wave run from the bell's vibrating surface; ± %1 is the change on a grid %2 × coarser.")
                                  .arg(percent(r.faceUncertainty, 0)).arg(options_.ringing.resolutionCheck, 0, 'g', 3));
        return;
    }
    if (scene_ == Scene::Resonator) {
        if (!r.helmholtz) {
            const QStringList rows = {QStringLiteral("This chain has no Helmholtz resonator: the bell's sound acts on the cantilever's face directly.")};
            table(p, l, QPointF(0, l.px(300)), rows, QStringLiteral("the resonator"), true, W - l.margin);
            return;
        }
        const auto& h = *r.helmholtz;
        std::vector<QPointF> mouth, cavity;
        const double t1 = 0.05;
        double top = 0.0;
        for (size_t i = 0; i < r.time.size() && r.time[i] <= t1; i += 4) {
            mouth.push_back({r.time[i] * 1e3, h.mouthPressure[i]});
            cavity.push_back({r.time[i] * 1e3, h.cavityPressure[i]});
            top = std::max(top, std::abs(h.cavityPressure[i]));
        }
        plot(p, l, right, QStringLiteral("pressure at the mouth and in the cavity: the resonator rings up"), QStringLiteral("ms"), QStringLiteral("Pa"), 0.0, t1 * 1e3, -top * 1.15,
             top * 1.15, {{cavity, l.cool, QStringLiteral("in the cavity"), 1.4, false}, {mouth, l.accent, QStringLiteral("at the mouth (blocked)"), 1.8, false}}, {},
             std::clamp(time_ * 1e3, 0.0, t1 * 1e3));
        footnote(p, l, right, QStringLiteral("Lumped Helmholtz model (neck ka %1), solved together with the cantilever: its swept volume loads the cavity (two-way).")
                                  .arg(h.analysis.neckKa, 0, 'f', 3));
    }
}


void BellPresentationController::paintChainBody(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    const StruckBellDemonstration& sd = *struck_;
    const BellDemonstration& d = sd.readings;
    const ElectricBellSystem& s = sd.driven;
    const BellTransientResult& t = sd.detail;
    const HandBellRinging& rg = sd.ringing;
    const double W = size.width(), H = size.height();
    const QRectF right(W - l.margin - l.px(560), l.px(300), l.px(560), l.px(260));
    const auto hz = [](double x) { return QString::number(x, 'f', 0); };
    // A series of the chain's samples, thinned to about `points`.
    const auto series = [&](double scale, const std::function<double(const BellTransientSample&)>& value, size_t points = 1600) {
        std::vector<QPointF> out;
        const size_t step = std::max<size_t>(1, t.samples.size() / points);
        for (size_t i = 0; i < t.samples.size(); i += step) {
            // The crest of each thinned interval, so a fast oscillation shows as its envelope, not aliased.
            double best = 0.0;
            for (size_t j = i; j < std::min(t.samples.size(), i + step); ++j)
                if (std::abs(value(t.samples[j])) > std::abs(best))
                    best = value(t.samples[j]);
            out.push_back({t.samples[i].time, best * scale});
        }
        return out;
    };
    const QString drive = rg.helmholtz ? QStringLiteral("the cavity's pressure") : QStringLiteral("the bell's sound on its face");

    if (scene_ == Scene::Mechanics) {
        if (focus_ == QLatin1String("response")) {
            // The cantilever's response per pascal on its face, with the bell's partials marked: why the prime is the one that counts.
            std::vector<QPointF> load, open, shorted;
            const double perPa = sd.blockedPerSource > 0.0 ? 1.0 / sd.blockedPerSource : 0.0;
            for (const auto& x : d.response)
                load.push_back({x.frequency, x.tipAmplitude * perPa * 1e6});
            for (const auto& x : d.openResponse)
                open.push_back({x.frequency, x.tipAmplitude * perPa * 1e6});
            for (const auto& x : d.shortResponse)
                shorted.push_back({x.frequency, x.tipAmplitude * perPa * 1e6});
            const double top = std::max({largest(d.response, [](const BellFrequencyPoint& x) { return x.tipAmplitude; }),
                                         largest(d.openResponse, [](const BellFrequencyPoint& x) { return x.tipAmplitude; }),
                                         largest(d.shortResponse, [](const BellFrequencyPoint& x) { return x.tipAmplitude; })}) * perPa * 1e6 * 1.1;
            std::vector<Marker> marks;
            for (const HandBellPartial& q : rg.partials)
                if (q.frequency >= d.response.front().frequency && q.frequency <= d.response.back().frequency &&
                    std::none_of(marks.begin(), marks.end(), [&](const Marker& m) { return std::abs(m.x - q.frequency) <= 1e-9 * q.frequency; }))
                    marks.push_back({q.frequency, QStringLiteral("bell ") + si(q.frequency, QStringLiteral("Hz"), 3), l.accent});
            if (!sd.coupledResponse.empty()) {
                // With the resonator: the cavity and the cantilever together, per pascal at the mouth; the beam alone dashed.
                std::vector<QPointF> coupled;
                double coupledTop = 0.0;
                for (const auto& x : sd.coupledResponse) {
                    coupled.push_back({x.frequency, x.tipPerPascal * 1e6});
                    coupledTop = std::max(coupledTop, x.tipPerPascal * 1e6);
                }
                std::vector<Marker> peaks = marks;
                for (double f : sd.coupledPeaks)
                    peaks.push_back({f, si(f, QStringLiteral("Hz"), 3), l.cool});
                plot(p, l, right, QStringLiteral("tip per pascal at the mouth: resonator and cantilever together"), QStringLiteral("Hz"), QStringLiteral("µm/Pa"),
                     d.response.front().frequency, d.response.back().frequency, 0.0, std::max(top, coupledTop * 1.1),
                     {{load, l.dim, QStringLiteral("the beam alone, per Pa on its face"), 1.2, true},
                      {coupled, l.cool, QStringLiteral("with the resonator"), 2.2, false}},
                     peaks, std::nullopt, false, hz);
                footnote(p, l, right, QStringLiteral("Coupled, the resonator and the cantilever ring together at two frequencies either side of the prime. The bell's other partials lie outside this band."));
            } else {
                plot(p, l, right, QStringLiteral("tip deflection per pascal on the face, against frequency"), QStringLiteral("Hz"), QStringLiteral("µm/Pa"),
                     d.response.front().frequency, d.response.back().frequency, 0.0, top,
                     {{shorted, l.cool, QStringLiteral("short circuit"), 1.2, true}, {open, l.violet, QStringLiteral("open circuit"), 1.2, true},
                      {load, l.ink, si(s.circuit.resistance, QStringLiteral("Ω"), 2) + QStringLiteral(" load"), 2.0, false}},
                     marks, std::nullopt, false, hz);
                footnote(p, l, right, QStringLiteral("The chain solved at each frequency (linear: per pascal of the face's pressure). The bell's other partials lie outside this band."));
            }
        } else if (focus_ == QLatin1String("modes")) {
            const QRectF box(right.left(), right.top(), right.width() + l.px(20), l.px(250));
            panelBox(p, l, box);
            p.setFont(l.small);
            p.setPen(l.ink);
            p.drawText(QPointF(box.left() + l.px(12), box.top() + l.px(22)), QStringLiteral("bending modes of the cantilever's modal model (Rayleigh-Ritz), tip-normalized"));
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
            const auto pts = series(1e6, [](const BellTransientSample& x) { return x.tipDisplacement; });
            const double a = sd.peakTip * 1e6 * 1.15;
            plot(p, l, right, QStringLiteral("tip deflection after the strike, driven by ") + drive, QStringLiteral("s"), QStringLiteral("µm"), 0.0, t.duration, -a, a,
                 {{pts, l.cool, QStringLiteral("w(L, t)"), 1.0, false}}, {{sd.peakTipTime, QStringLiteral("largest"), l.accent}}, time_);
            footnote(p, l, right, QStringLiteral("The beam is drawn at the crest of each cycle (the motion itself is too fast to draw); the bell at the crest of its prime."));
        }
        return;
    }
    if (scene_ == Scene::Transducer) {
        if (focus_ == QLatin1String("coupling")) {
            std::vector<QPointF> load, open;
            const double perPa = sd.blockedPerSource > 0.0 ? 1.0 / sd.blockedPerSource : 0.0;
            for (const auto& x : d.response)
                load.push_back({x.frequency, x.voltageAmplitude * perPa});
            for (const auto& x : d.openResponse)
                open.push_back({x.frequency, x.voltageAmplitude * perPa});
            const double top = std::max(largest(d.response, [](const BellFrequencyPoint& x) { return x.voltageAmplitude; }),
                                        largest(d.openResponse, [](const BellFrequencyPoint& x) { return x.voltageAmplitude; })) * perPa * 1.1;
            plot(p, l, right, QStringLiteral("terminal voltage per pascal: the load acts back on the resonance"), QStringLiteral("Hz"), QStringLiteral("V/Pa"),
                 d.response.front().frequency, d.response.back().frequency, 0.0, top,
                 {{open, l.violet, QStringLiteral("open circuit"), 1.4, true}, {load, l.accent, si(s.circuit.resistance, QStringLiteral("Ω"), 2), 2.0, false}},
                 {{d.description.model.shortCircuitHz, QStringLiteral("short circuit ") + si(d.description.model.shortCircuitHz, QStringLiteral("Hz"), 4), l.cool},
                  {d.description.model.openCircuitHz, QStringLiteral("open ") + si(d.description.model.openCircuitHz, QStringLiteral("Hz"), 4), l.violet}},
                 std::nullopt, false, hz);
            return;
        }
        // The section at the root: the layers, the strain through the thickness, the potential and field
        // across the transducer layer, the charge along the electrode - from the shown state.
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
        const BellFidelity fidelity = d.drive.fidelity;
        const auto profile = bellBeamProfile(d, fidelity, q, v, 2);
        const double strainRoot = profile.front().strain;
        const double vmax = std::max(1e-12, sd.peakVoltage);
        for (size_t layer = 0; layer < sec.bottom.size(); ++layer) {
            const QRectF band(sectionArea.left(), Z(sec.top[layer]), sectionArea.width(), Z(sec.bottom[layer]) - Z(sec.top[layer]));
            const bool piezo = int(layer) == sec.transducerLayer;
            p.setPen(Qt::NoPen);
            if (piezo) {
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
        if (sec.transducerLayer >= 0) {
            const double zt = sec.top[size_t(sec.transducerLayer)], zb = sec.bottom[size_t(sec.transducerLayer)];
            p.setPen(QPen(l.green, 3 * l.k));
            p.drawLine(QPointF(sectionArea.left(), Z(zt)), QPointF(sectionArea.right(), Z(zt)));
            p.drawLine(QPointF(sectionArea.left(), Z(zb)), QPointF(sectionArea.right(), Z(zb)));
            p.setFont(l.monoSmall);
            p.setPen(l.green);
            p.drawText(QPointF(sectionArea.right() + l.px(6), Z(zt) + l.px(4)), QStringLiteral("φ = %1").arg(si(v, QStringLiteral("V"), 3)));
            p.drawText(QPointF(sectionArea.right() + l.px(6), Z(zb) + l.px(4)), QStringLiteral("φ = 0"));
            const double e = profile.front().electricField;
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
        p.setPen(QPen(l.dim, 1, Qt::DashLine));
        p.drawLine(QPointF(sectionArea.left() - l.px(10), Z(sec.neutralAxis)), QPointF(sectionArea.right() + l.px(10), Z(sec.neutralAxis)));
        const QRectF strainArea(sectionArea.right() + l.px(110), sectionArea.top(), l.px(170), sectionArea.height());
        p.setPen(QPen(l.dim, 1));
        p.drawLine(QPointF(strainArea.center().x(), strainArea.top()), QPointF(strainArea.center().x(), strainArea.bottom()));
        const double smax = std::max(1e-15, d.drive.maxStrain * (std::abs(d.drive.tipDisplacement) > 0.0 ? sd.peakTip / std::abs(d.drive.tipDisplacement) : 0.0));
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
        const QRectF strip(box.left() + l.px(30), sectionArea.bottom() + l.px(52), box.width() - l.px(60), l.px(70));
        const auto along = bellBeamProfile(d, fidelity, q, v, 61);
        double cmax = 1e-30;
        for (const auto& x : bellBeamProfile(d, fidelity, {sd.peakTip}, 0.0, 61))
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
        p.drawText(QPointF(strip.left(), strip.top() - l.px(6)), QStringLiteral("charge generated along the electrode, root → tip (±%1)").arg(si(cmax, QStringLiteral("C/m²"), 2)));
        footnote(p, l, box.adjusted(0, 0, 0, -l.px(2)),
                 QStringLiteral("Reconstructed from the %1 state with the layer's constants e31 = d31/s11 and ε33 = ε33T − d31²/s11.").arg(qs(std::string(toString(fidelity)))));
        return;
    }
    if (scene_ == Scene::Electrical) {
        const QRectF upper(right.left(), right.top(), right.width(), l.px(200));
        const QRectF lower(right.left(), right.top() + l.px(212), right.width(), l.px(200));
        const auto v = series(1e3, [](const BellTransientSample& x) { return x.voltage; });
        const bool nano = sd.peakLoadPower < 1e-6;  // the unit that keeps the numbers readable
        const double powerScale = nano ? 1e9 : 1e6;
        const auto pw = series(powerScale, [](const BellTransientSample& x) { return x.loadPower; });
        plot(p, l, upper, QStringLiteral("terminal voltage after the strike"), QStringLiteral("s"), QStringLiteral("mV"), 0.0, t.duration, -sd.peakVoltage * 1e3 * 1.15,
             sd.peakVoltage * 1e3 * 1.15, {{v, l.green, QStringLiteral("v(t)"), 1.0, false}}, {}, time_);
        plot(p, l, lower, QStringLiteral("power in the resistor"), QStringLiteral("s"), nano ? QStringLiteral("nW") : QStringLiteral("µW"), 0.0, t.duration, 0.0,
             sd.peakLoadPower * powerScale * 1.15,
             {{pw, l.accent, QStringLiteral("instantaneous (crest of each interval)"), 1.0, false}}, {}, time_);
        return;
    }
    if (scene_ == Scene::Energy) {
        if (focus_ == QLatin1String("time")) {
            const double scale = 1e9;
            std::vector<QPointF> work = series(scale, [](const BellTransientSample& x) { return x.work; }, 400);
            std::vector<QPointF> useful = series(scale, [](const BellTransientSample& x) { return x.useful; }, 400);
            std::vector<QPointF> heat = series(scale, [](const BellTransientSample& x) { return x.structuralLoss; }, 400);
            std::vector<QPointF> stored = series(scale, [](const BellTransientSample& x) { return x.kinetic + x.elastic + x.electricalStored; }, 400);
            const QRectF big(right.left() - l.px(60), right.top(), right.width() + l.px(60), l.px(330));
            plot(p, l, big, QStringLiteral("the chain's ledger after the strike (cumulative energies)"), QStringLiteral("s"), QStringLiteral("nJ"), 0.0, t.duration, 0.0,
                 t.work * scale * 1.08,
                 {{work, l.ink, rg.helmholtz ? QStringLiteral("sound's work at the mouth") : QStringLiteral("work of ") + drive, 2.0, false}, {useful, l.accent, QStringLiteral("useful (load)"), 1.8, false},
                  {heat, l.warn, QStringLiteral("heat"), 1.6, false}, {stored, l.cool, QStringLiteral("stored"), 1.6, false}},
                 {}, time_);
            footnote(p, l, big, QStringLiteral("Balance residual: largest %1, relative %2 (fourth-order Runge-Kutta; the energy integrals by the same rule).")
                                    .arg(si(t.maxResidual, QStringLiteral("J"), 2))
                                    .arg(t.relativeResidual, 0, 'e', 1));
            return;
        }
        // The cascade from the clapper to the load: each stage's energy over the ringing, and its share of the one before.
        QStringList rows;
        const auto stage = [&](const QString& name, double joules, double previous, const QString& note = {}) {
            QString share = previous > 0.0 ? QStringLiteral("%1 of the stage before").arg(QString::number(100.0 * joules / previous, 'g', 3) + QStringLiteral(" %")) : QString();
            rows << QStringLiteral("%1%2%3").arg(name, -40).arg(si(joules, QStringLiteral("J"), 3) + note, -24).arg(share);
        };
        stage(QStringLiteral("clapper's kinetic energy"), rg.strikeEnergy, 0.0);
        stage(QStringLiteral("  → into the bell (the strike)"), rg.bellEnergy, rg.strikeEnergy);
        stage(QStringLiteral("    → heat in the bronze"), rg.dampedEnergy, rg.bellEnergy);
        stage(QStringLiteral("    → sound radiated"), rg.radiatedEnergy, rg.bellEnergy, QStringLiteral(" ±") + percent(rg.powerUncertainty, 0));
        const double beam = rg.helmholtz ? rg.helmholtz->workOnBeam : rg.faceWork;
        if (rg.helmholtz) {
            stage(QStringLiteral("      → work at the resonator's mouth"), rg.helmholtz->mouthWork, rg.radiatedEnergy);
            stage(QStringLiteral("        → re-radiated, viscous loss"), rg.helmholtz->reradiated + rg.helmholtz->viscousLoss, rg.helmholtz->mouthWork);
            stage(QStringLiteral("        → work on the cantilever"), beam, rg.helmholtz->mouthWork);
        } else {
            stage(QStringLiteral("      → work on the cantilever's face"), beam, rg.radiatedEnergy);
        }
        stage(QStringLiteral("          → heat in the cantilever"), t.structuralLoss, beam);
        stage(QStringLiteral("          → into the load (useful)"), rg.loadEnergy, beam);
        const QRectF box = table(p, l, QPointF(W * 0.30, H * 0.30), rows, QStringLiteral("where the clapper's energy goes: one strike, the first %1").arg(si(t.duration, QStringLiteral("s"), 2)));
        footnote(p, l, box, QStringLiteral("Strike balance residual %1; the chain's relative residual %2. The air is one-way: what the resonator takes is not removed from the bell's sound.")
                                .arg(si(rg.strike.residual, QStringLiteral("J"), 2))
                                .arg(t.relativeResidual, 0, 'e', 1));
        return;
    }
    if (scene_ == Scene::Exploration) {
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
            plot(p, l, big, QStringLiteral("at the prime, against the load resistance"), QStringLiteral("Ω"), QString(), d.loads.front().resistance, d.loads.back().resistance, 0.0, 1.1,
                 {{power, l.accent, QStringLiteral("load power (relative)"), 2.0, false}, {efficiency, l.green, QStringLiteral("conversion efficiency"), 2.0, true}},
                 {{d.bestPowerResistance, QStringLiteral("most power ") + si(d.bestPowerResistance, QStringLiteral("Ω"), 3), l.accent},
                  {d.bestEfficiencyResistance, QStringLiteral("best efficiency ") + si(d.bestEfficiencyResistance, QStringLiteral("Ω"), 3), l.green}},
                 std::nullopt, true, [](double x) { return si(x, QStringLiteral("Ω"), 2); });
            return;
        }
        // The same bell, the same strike: what the design choices do to the energy in the load.
        struct Case {
            QString name;
            const BellTransientResult* run;
        };
        const std::vector<Case> cases = {{QStringLiteral("as designed"), &sd.detail},
                                         {rg.helmholtz ? QStringLiteral("without the resonator") : QString(), &sd.withoutResonator},
                                         {QStringLiteral("the %1 cantilever, not retuned").arg(si(sd.system.resonator.length, QStringLiteral("m"), 3)), &sd.untuned},
                                         {QStringLiteral("%1 × the load").arg(sd.options.loadFactor, 0, 'g', 3), &sd.heavierLoad}};
        QStringList rows;
        rows << QStringLiteral("%1%2%3%4").arg(QString(), -40).arg(QStringLiteral("into the load"), -16).arg(QStringLiteral("sound's work in"), -19).arg(QStringLiteral("load / work in"));
        double most = 0.0;
        for (const Case& c : cases)
            if (!c.name.isEmpty()) {
                most = std::max(most, c.run->useful);
                rows << QStringLiteral("%1%2%3%4").arg(c.name, -40).arg(si(c.run->useful, QStringLiteral("J"), 3), -16).arg(si(c.run->work, QStringLiteral("J"), 3), -19)
                            .arg(c.run->work > 0.0 ? percent(c.run->useful / c.run->work) : QStringLiteral("-"));
            }
        const QRectF box = table(p, l, QPointF(0, l.px(300)), rows, QStringLiteral("one strike of the same bell, each chain solved in this run"), true, W - l.margin);
        // Bars of the load energy on a logarithmic scale (they span orders of magnitude).
        const double barTop = box.bottom() + l.px(20);
        p.setFont(l.small);
        int i = 0;
        for (const Case& c : cases) {
            if (c.name.isEmpty())
                continue;
            const double decades = 6.0;
            const double frac = c.run->useful > 0.0 && most > 0.0 ? std::clamp(1.0 + std::log10(c.run->useful / most) / decades, 0.02, 1.0) : 0.02;
            const QRectF bar(box.left() + l.px(250), barTop + i * l.px(28), (box.width() - l.px(300)) * frac, l.px(18));
            p.setPen(Qt::NoPen);
            p.setBrush(i == 0 ? l.accent : QColor(200, 170, 90));
            p.drawRect(bar);
            p.setPen(l.ink);
            p.drawText(QPointF(box.left(), bar.bottom() - l.px(3)), c.name);
            p.drawText(QPointF(bar.right() + l.px(6), bar.bottom() - l.px(3)), si(c.run->useful, QStringLiteral("J"), 3));
            ++i;
        }
        p.setPen(l.dim);
        p.drawText(QPointF(box.left() + l.px(250), barTop + i * l.px(28) + l.px(12)), QStringLiteral("bars on a logarithmic scale: six decades"));
        return;
    }
    if (scene_ == Scene::Conclusion) {
        QStringList rows;
        if (focus_ == QLatin1String("limits")) {
            rows << QStringLiteral("An illustrative bronze hand bell (no particular bell copied); its damping is assumed, not measured.");
            rows << QStringLiteral("The bell's sound: its %1 most strongly struck partials, each radiated by a full-wave run; ± %2 at the mouth from the grid.")
                        .arg(rg.partials.size()).arg(percent(rg.faceUncertainty, 0));
            rows << QStringLiteral("One-way coupling: the air does not act back on the bell, nor the cantilever on the resonator's cavity.");
            if (rg.helmholtz)
                rows << QStringLiteral("The Helmholtz resonator is lumped (neck and cavity small against the wavelength); its drawing follows its definition.");
            rows << QStringLiteral("The cantilever is %1: one lumped bending mode, a lumped transducer and circuit.").arg(qs(std::string(toString(t.fidelity))));
            rows << QStringLiteral("Linear piezoelectricity without dielectric loss; equipotential electrodes; leads and resistor schematic.");
            rows << QStringLiteral("Handbook constants (PZT-5A batches differ by 10-20 %); nothing was measured.");
            table(p, l, QPointF(l.margin, l.px(250)), rows, QStringLiteral("Important limitations"));
            return;
        }
        rows << row(QStringLiteral("the strike"), si(rg.strikeEnergy, QStringLiteral("J"), 3) + QStringLiteral(" from the clapper, ") + si(rg.bellEnergy, QStringLiteral("J"), 3) + QStringLiteral(" into the bell"), 34);
        if (sd.tunedPartial >= 0)
            rows << row(QStringLiteral("the prime"), si(rg.partials[size_t(sd.tunedPartial)].frequency, QStringLiteral("Hz"), 4) + QStringLiteral(", rings for about ") +
                                                         si(1.0 / (rg.partials[size_t(sd.tunedPartial)].dampingRatio * 2.0 * kPi * rg.partials[size_t(sd.tunedPartial)].frequency), QStringLiteral("s"), 2), 34);
        rows << row(QStringLiteral("the sound"), si(rg.radiatedEnergy, QStringLiteral("J"), 3) + QStringLiteral(" radiated ± ") + percent(rg.powerUncertainty, 0) + QStringLiteral(", ") +
                                                     si(sd.peakFacePressure, QStringLiteral("Pa"), 3) + QStringLiteral(" at the mouth ± ") + percent(rg.faceUncertainty, 0), 34);
        if (rg.helmholtz)
            rows << row(QStringLiteral("the resonator"), QStringLiteral("gain %1 at %2 with the cantilever acting back (%3 empty)").arg(rg.helmholtz->coupledGain, 0, 'f', 1).arg(si(rg.helmholtz->tunedTo, QStringLiteral("Hz"), 4)).arg(rg.helmholtz->gainAtPartial, 0, 'f', 0), 34);
        rows << row(QStringLiteral("the cantilever"), si(sd.peakTip, QStringLiteral("m"), 3) + QStringLiteral(" largest tip deflection, ") + si(sd.peakVoltage, QStringLiteral("V"), 3) + QStringLiteral(" largest voltage"), 34);
        rows << row(QStringLiteral("useful electrical energy"), si(rg.loadEnergy, QStringLiteral("J"), 3) + QStringLiteral(" in the load (largest power ") + si(sd.peakLoadPower, QStringLiteral("W"), 3) + QStringLiteral(")"), 34);
        const double beamWork = rg.helmholtz ? rg.helmholtz->workOnBeam : rg.faceWork;
        rows << row(QStringLiteral("conversion"), percent(beamWork > 0.0 ? rg.loadEnergy / beamWork : 0.0) + QStringLiteral(" of the work on the beam; ") +
                                                      QStringLiteral("%1 % of the clapper's energy").arg(100.0 * rg.loadEnergy / std::max(1e-30, rg.strikeEnergy), 0, 'g', 2), 34);
        rows << row(QStringLiteral("energy-balance residual"), QStringLiteral("strike %1; chain %2 relative").arg(si(rg.strike.residual, QStringLiteral("J"), 2)).arg(t.relativeResidual, 0, 'e', 1), 34);
        const QRectF card = table(p, l, QPointF(l.margin, l.px(250)), rows, QStringLiteral("Engineering conclusion: one strike of the bell, calculated ") + (origin_.startsWith(QStringLiteral("calculated in")) ? QStringLiteral("in this run") : QStringLiteral("in this session")));
        footnote(p, l, card, QStringLiteral("Fidelity: the bell's shell modes (20-node elements) and a Hertz strike; its sound by a full-wave run per partial; %1; the cantilever %2 (one lumped bending mode, a lumped transducer and circuit).")
                                 .arg(rg.helmholtz ? QStringLiteral("a lumped Helmholtz resonator") : QStringLiteral("no resonator"), qs(std::string(toString(t.fidelity)))));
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
        if (!preview())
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
        const Part part = p.value("part", std::string("ringing")) == "preview" ? Part::Preview : Part::Ringing;
        if (partReady(part)) {
            result = {{"status", status_.toStdString()}, {"part", part == Part::Preview ? "preview" : "ringing"}};
            if (part == Part::Ringing)
                result["seconds"] = struck_->seconds, result["origin"] = origin_.toStdString();
            return says();
        }
        if (!isPreparing() && !prepare())
            return Status::failure("the calculation could not be started: " + status_.toStdString());
        if (!isPreparing() && !partReady(part))
            return Status::failure("the calculation is not running: " + status_.toStdString());
        awaiting_ = part;
        waits = true;
        result = {{"status", "waiting for the calculation"}, {"part", part == Part::Preview ? "preview" : "ringing"}};
        return Status::success();
    }
    // Which part a step needs: the bell's scenes the preview, the others the whole calculation.
    const auto needs = [&](Scene scene) { return scene == Scene::Overview || scene == Scene::Strike ? Part::Preview : Part::Ringing; };
    if (op == "show") {
        const Scene previousScene = scene_;
        const QString previousFocus = focus_;
        Scene next = scene_;
        if (p.contains("scene")) {
            const auto scene = sceneOf(p["scene"].get<std::string>());
            if (!scene)
                return Status::failure("unknown scene '" + p["scene"].get<std::string>() + "'");
            next = *scene;
        }
        if (!partReady(needs(next)))
            return Status::failure(std::string("the scene '") + sceneName(next) + "' needs a calculation that is not done: an 'await' step comes first");
        scene_ = next;
        focus_ = qs(p.value("focus", std::string()));
        if (p.contains("partial"))
            partial_ = std::max(0, p["partial"].get<int>() - 1);  // narrated partials count from 1
        if (scene_ != previousScene || focus_ != previousFocus || !active_)
            sceneShown_.restart();
        if (p.contains("field"))
            fieldOpacity_ = std::clamp(p["field"].get<double>(), 0.0, 1.0);
        if (p.contains("clock")) {
            const std::string c = p["clock"].get<std::string>();
            clock_ = c == "strike" ? Clock::Strike : c == "ring" ? Clock::Ring : c == "run" ? Clock::Run : c == "mode" ? Clock::Mode : Clock::Cycle;
        }
        if (p.contains("time"))
            time_ = clock_ == Clock::Strike ? p["time"].get<double>() : std::max(0.0, p["time"].get<double>());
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
        if (!active_ || !partReady(needs(scene_)))
            return Status::failure("the presentation is not shown: a 'show' step after the calculation comes first");
        if (Status s = says(); !s)
            return s;
        Segment segment;
        segment.seconds = p.value("seconds", 4.0);
        static const std::map<std::string, Clock> clocks = {{"strike", Clock::Strike}, {"ring", Clock::Ring}, {"run", Clock::Run}, {"mode", Clock::Mode}, {"cycle", Clock::Cycle}};
        const auto nameOf = [&](Clock c) {
            for (const auto& [name, value] : clocks)
                if (value == c)
                    return name;
            return std::string("cycle");
        };
        const std::string c = p.value("clock", nameOf(clock_));
        if (!clocks.count(c))
            return Status::failure("unknown clock '" + c + "'");
        segment.clock = clocks.at(c);
        if (p.contains("partial"))
            partial_ = std::max(0, p["partial"].get<int>() - 1);
        // Times in seconds ("end": the end of the ringing); the cycle clock can also count periods of the tuned partial.
        const double period = struck_ ? 1.0 / struck_->driven.source.frequency : 0.0;
        const auto timeOf = [&](const char* seconds, const char* periods, double fallback) {
            if (p.contains(seconds)) {
                if (p[seconds].is_string() && p[seconds].get<std::string>() == "end")
                    return struck_ ? struck_->detail.duration : 0.0;
                return p[seconds].get<double>();
            }
            if (p.contains(periods))
                return p[periods].get<double>() * period;
            return fallback;
        };
        segment.from = timeOf("from", "fromPeriods", segment.clock == clock_ ? time_ : 0.0);
        segment.to = timeOf("to", "toPeriods", segment.from);
        // "periods" (cycle clock) or "cycles" (mode clock): a length from where the clock is, so the motion continues.
        if (p.contains("periods"))
            segment.to = segment.from + p["periods"].get<double>() * period;
        if (p.contains("cycles"))
            segment.to = segment.from + p["cycles"].get<double>();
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
    if (op == "sound") {
        // The bell's computed sound at the listener, written into the run folder (a computed sound, RES-BELLDEMO-009).
        if (!isCurrent())
            return Status::failure("the bell's sound is not calculated yet: an 'await' step comes first");
        const std::string file = p.value("file", std::string("hand-bell-listener.wav"));
        if (file.empty() || file.find("..") != std::string::npos || file.find('/') != std::string::npos || file.size() < 5 || file.substr(file.size() - 4) != ".wav")
            return Status::failure("the sound is written as a .wav file directly in the run folder");
        const QString path = QDir(runDirectory).absoluteFilePath(qs(file));
        std::string description;
        if (Status s = writeHandBellSound(struck_->ringing, path.toStdString(), &description); !s)
            return Status::failure("the bell's sound could not be written: " + s.message());
        QFile f(path);
        result = {{"file", file}, {"method", "hand-bell.computed-sound"}, {"bytes", f.size()}, {"sha256", demo::sha256OfFile(path.toStdString())}, {"exported", true},
                  {"provenance", "computed"}, {"description", description},
                  {"seconds", struck_->ringing.time.empty() ? 0.0 : struck_->ringing.time.back()},
                  {"origin", origin_.toStdString()}};
        return says();
    }
    if (op == "export") {
        if (!preview())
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
        // Checks of the calculation itself: the strike's balance, the chain's balance, the radiation's uncertainty stated.
        if (!isCurrent())
            return Status::failure("the struck bell is not calculated from the project's system as it is now");
        const StruckBellDemonstration& d = *struck_;
        const HandBellStrike& st = d.ringing.strike;
        const double strikeLimit = p.value("maxStrikeResidual", 1e-6);
        if (!(st.clapperEnergyIn > 0.0) || std::abs(st.residual) > strikeLimit * st.clapperEnergyIn)
            return Status::failure("the strike's energy balance is not closed: residual " + std::to_string(st.residual) + " J");
        const double limit = p.value("maxRelativeResidual", 1e-6);
        for (const BellTransientResult* t : {&d.ringing.chain, &d.detail, &d.untuned, &d.heavierLoad, &d.withoutResonator})
            if (!t->balanced || t->relativeResidual > limit)
                return Status::failure("a chain driven by the bell's sound is not balanced: relative residual " + std::to_string(t->relativeResidual));
        if (!(d.ringing.faceUncertainty > 0.0) || !(d.ringing.powerUncertainty > 0.0))
            return Status::failure("the radiated numbers carry no uncertainty (the resolution check did not run)");
        if (std::abs(d.detail.useful - d.ringing.chain.useful) > 1e-9 * std::max(1e-30, d.ringing.chain.useful))
            return Status::failure("the finely sampled chain is not the ringing's own solution");
        result = {{"verified", true}, {"strikeResidual", st.residual}, {"relativeResidual", d.ringing.chain.relativeResidual},
                  {"uncertainty", {{"face", d.ringing.faceUncertainty}, {"listener", d.ringing.listenerUncertainty}, {"power", d.ringing.powerUncertainty}}}};
        return says();
    }
    if (op == "close") {
        setActive(false);
        return Status::success();
    }
    return Status::failure("unknown bell operation '" + op + "'");
}
