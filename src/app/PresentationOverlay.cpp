#include "PresentationOverlay.h"

#include "geometry/Geometry.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

using namespace resonant;
using json = nlohmann::json;

namespace presentation {

namespace {
constexpr double kPi = 3.14159265358979323846;
}  // namespace

int Look::px(double v) const
{
    return static_cast<int>(std::lround(v * k));
}

// A value with an SI prefix and `digits` significant figures: "19.8 µm", "2.90 µW", "224 Hz".
QString si(double value, const QString& unit, int digits)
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

QString percent(double fraction, int decimals)
{
    return QStringLiteral("%1 %").arg(100.0 * fraction, 0, 'f', decimals);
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

Eigen::Matrix4d placed(const Vec3& at, const Eigen::Matrix3d& rotation)
{
    Eigen::Matrix4d m = Eigen::Matrix4d::Identity();
    m.block<3, 3>(0, 0) = rotation;
    m.block<3, 1>(0, 3) = at;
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

// A plot in a panel: axes, ticks at the ends, the series, vertical markers and a cursor.
void plot(QPainter& p, const Look& l, const QRectF& outer, const QString& title, const QString& xUnit, const QString& yUnit, double x0, double x1,
          double y0, double y1, const std::vector<Series>& series, const std::vector<Marker>& markers, std::optional<double> cursor,
          bool logX, const std::function<QString(double)>& xText, const std::function<QString(double)>& yText)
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

// The size table() gives these rows (the painter's font is kept).
QSizeF tableSize(QPainter& p, const Look& l, const QStringList& rows, const QString& heading)
{
    const QFont font = p.font();
    p.setFont(l.mono);
    int width = heading.isEmpty() ? 0 : QFontMetrics(l.normal).horizontalAdvance(heading);
    for (const QString& row : rows)
        width = std::max(width, p.fontMetrics().horizontalAdvance(row));
    p.setFont(font);
    return {double(width + l.px(28)), double(l.px(21) * rows.size() + l.px(18) + (heading.isEmpty() ? 0 : l.px(26)))};
}

// Rows of "label   value" in a panel.
QRectF table(QPainter& p, const Look& l, const QPointF& topLeft, const QStringList& rows, const QString& heading, bool alignRight,
             double right)
{
    const QSizeF size = tableSize(p, l, rows, heading);
    p.setFont(l.mono);
    const int rowHeight = l.px(21);
    const QRectF box(alignRight ? right - size.width() : topLeft.x(), topLeft.y(), size.width(), size.height());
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

QString row(const QString& label, const QString& value, int width)
{
    return QStringLiteral("%1%2").arg(label, -width).arg(value);
}

}  // namespace presentation
