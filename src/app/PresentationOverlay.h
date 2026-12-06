// Drawing helpers shared by the viewport presentations (the Electric Bell, REQ-CHAT-20261128-070;
// the Resonant Pendulum, REQ-CHAT-20261128-053, ADR-000300): numbers with SI prefixes, camera poses
// read from a step, simple solids for presentation items, and the painted overlay's look - panels,
// line plots with a cursor, tables of rows and footnotes. They draw what they are given and
// compute nothing.
#pragma once

#include "geometry/TriangleMesh.h"
#include "render/CameraPath.h"

#include <QColor>
#include <QFont>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>

#include <nlohmann/json.hpp>

#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class QPainter;

namespace presentation {

// A value with an SI prefix and `digits` significant figures: "19.8 µm", "2.90 µW", "224 Hz".
QString si(double value, const QString& unit, int digits = 3);
QString percent(double fraction, int decimals = 1);
// A camera pose from a step's {"yaw", "pitch" (degrees), "distance", "target"}, the rest from `base`.
resonant::render::CameraPose poseOf(const nlohmann::json& c, const resonant::render::CameraPose& base);
// A box mesh between two corners, flat-shaded.
std::shared_ptr<resonant::TriangleMesh> boxMesh(const resonant::Vec3& a, const resonant::Vec3& b);
// A primitive of the geometry library ("sphere", "cylinder", ...) with its parameters, tessellated.
std::shared_ptr<resonant::TriangleMesh> primitive(const char* kind, std::initializer_list<std::pair<const char*, double>> parameters);
Eigen::Matrix4d placed(const resonant::Vec3& at, const Eigen::Matrix3d& rotation = Eigen::Matrix3d::Identity());
// A "nice" number at or below x: 1, 2, 2.5 or 5 times a power of ten.
double niceBelow(double x);

// --- the overlay's look -----------------------------------------------------------------

struct Look {
    double k = 1.0;
    QFont small, normal, large, title, mono, monoSmall;
    QColor ink{232, 238, 245}, dim{150, 165, 182}, accent{255, 209, 64}, warn{255, 120, 90}, cool{110, 190, 255}, green{140, 230, 160},
        violet{200, 150, 255}, panel{8, 12, 20, 178};
    int margin = 26;
    int px(double v) const;
};
Look lookFor(const QFont& base, const QSize& size);
void panelBox(QPainter& p, const Look& l, const QRectF& r);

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
          bool logX = false, const std::function<QString(double)>& xText = {}, const std::function<QString(double)>& yText = {});
// The size table() gives these rows (to keep other text clear of it).
QSizeF tableSize(QPainter& p, const Look& l, const QStringList& rows, const QString& heading = {});
// Rows of "label   value" in a panel.
QRectF table(QPainter& p, const Look& l, const QPointF& topLeft, const QStringList& rows, const QString& heading = {}, bool alignRight = false,
             double right = 0.0);
// A note under a panel, wrapped to its width.
void footnote(QPainter& p, const Look& l, const QRectF& panel, const QString& text);
QString row(const QString& label, const QString& value, int width = 26);

}  // namespace presentation
