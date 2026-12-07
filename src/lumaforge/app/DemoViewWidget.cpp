#include "DemoViewWidget.h"

#include "visualization/ColorMap.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace lumaforge {

namespace {

namespace vis = resonant::visualization;

QColor toColor(const vis::Rgb& c)
{
    return QColor::fromRgbF(static_cast<float>(std::clamp(c.r, 0.0, 1.0)), static_cast<float>(std::clamp(c.g, 0.0, 1.0)),
                            static_cast<float>(std::clamp(c.b, 0.0, 1.0)));
}

// 0..1 on the view's scale: linear from 0 (or the minimum, when negative values occur) to the
// maximum; logarithmic over logDecades below the maximum.
double scaled(const DemoView& v, double value)
{
    if (v.logDecades > 0) {
        const double top = std::max(v.maximum, 1e-300);
        const double floor = top * std::pow(10.0, -v.logDecades);
        return std::log10(std::max(value, floor) / floor) / v.logDecades;
    }
    const double lo = std::min(0.0, v.minimum), hi = v.maximum;
    return hi > lo ? (value - lo) / (hi - lo) : 0.0;
}

// About `count` round tick values between lo and hi.
std::vector<double> niceTicks(double lo, double hi, int count)
{
    std::vector<double> ticks;
    if (!(hi > lo) || count < 1)
        return ticks;
    const double raw = (hi - lo) / count;
    const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
    double step = magnitude;
    for (double m : {1.0, 2.0, 2.5, 5.0, 10.0})
        if (m * magnitude >= raw) {
            step = m * magnitude;
            break;
        }
    for (double t = std::ceil(lo / step - 1e-9) * step; t <= hi + 1e-9 * step; t += step)
        ticks.push_back(std::abs(t) < 1e-12 * step ? 0.0 : t);
    return ticks;
}

QString number(double v)
{
    return QString::number(v, 'g', 4);
}

}  // namespace

DemoViewWidget::DemoViewWidget(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("demoView"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    message_ = QStringLiteral("Run the demonstration to see this view.");
}

QSize DemoViewWidget::sizeHint() const
{
    if (view_.kind == "colour")
        return {420, 150};
    return {420, 330};
}

QSize DemoViewWidget::minimumSizeHint() const
{
    return {260, view_.kind == "colour" ? 120 : 220};
}

QString DemoViewWidget::caption(const DemoView& view)
{
    const QString method = QString::fromStdString(view.method);
    if (view.normalization.empty())
        return method.isEmpty() ? QString() : tr("%1.").arg(method);
    return tr("%1. Scale: %2.").arg(method, QString::fromStdString(view.normalization));
}

void DemoViewWidget::setView(const DemoView& view)
{
    view_ = view;
    image_ = render(view_);
    setAccessibleName(QString::fromStdString(view_.title));
    QString tip = QStringLiteral("%1\nComputed by: %2").arg(QString::fromStdString(view_.title), QString::fromStdString(view_.method));
    if (!view_.normalization.empty())
        tip += QStringLiteral("\nScale: %1").arg(QString::fromStdString(view_.normalization));
    setToolTip(tip);
    message_.clear();
    updateGeometry();
    update();
}

void DemoViewWidget::clear(const QString& message)
{
    view_ = DemoView{};
    image_ = QImage();
    message_ = message;
    setToolTip({});
    update();
}

QImage DemoViewWidget::render(const DemoView& v)
{
    if (v.nx == 0 || v.ny == 0 || v.values.size() != v.nx * v.ny)
        return {};
    if (v.kind != "intensity" && v.kind != "map" && v.kind != "phase" && v.kind != "colour" && v.kind != "relief" &&
        v.kind != "difference")
        return {};
    QImage image(static_cast<int>(v.nx), static_cast<int>(v.ny), QImage::Format_RGB32);
    const vis::ColorMap* sequential = vis::findColorMap("viridis");
    const vis::ColorMap* cyclic = vis::findColorMap("phase-circle");
    const vis::ColorMap* diverging = vis::findColorMap("blue-white-red");
    // A signed difference: white at zero, symmetric about it.
    const double range = std::max({std::abs(v.minimum), std::abs(v.maximum), 1e-300});
    for (std::size_t j = 0; j < v.ny; ++j) {
        // Row 0 of the view is at the bottom; row 0 of the image at the top.
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(static_cast<int>(v.ny - 1 - j)));
        for (std::size_t i = 0; i < v.nx; ++i) {
            const std::size_t k = j * v.nx + i;
            QColor c;
            if (v.kind == "colour" && k < v.rgb.size()) {
                c = QColor::fromRgbF(static_cast<float>(std::clamp(v.rgb[k][0], 0.0, 1.0)), static_cast<float>(std::clamp(v.rgb[k][1], 0.0, 1.0)),
                                     static_cast<float>(std::clamp(v.rgb[k][2], 0.0, 1.0)));
            } else if (v.kind == "phase" && cyclic) {
                c = toColor(cyclic->at((v.values[k] + M_PI) / (2.0 * M_PI)));
            } else if (v.kind == "difference" && diverging) {
                c = toColor(diverging->at(std::clamp(0.5 + 0.5 * v.values[k] / range, 0.0, 1.0)));
            } else if (sequential) {
                c = toColor(sequential->at(std::clamp(scaled(v, v.values[k]), 0.0, 1.0)));
            } else {
                const int g = static_cast<int>(255.0 * std::clamp(scaled(v, v.values[k]), 0.0, 1.0));
                c = QColor(g, g, g);
            }
            line[i] = c.rgb();
        }
    }
    return image;
}

int DemoViewWidget::barLabelLines(const QFontMetrics& metrics, const std::vector<std::string>& labels, double slot)
{
    for (const std::string& label : labels)
        if (metrics.horizontalAdvance(QString::fromStdString(label)) > slot - 4.0)
            return 2;
    return 1;
}

void DemoViewWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().color(QPalette::Base));
    const QFontMetrics fm(font());
    if (!hasView()) {
        p.setPen(palette().color(QPalette::PlaceholderText));
        p.drawText(rect().adjusted(12, 12, -12, -12), Qt::AlignCenter | Qt::TextWordWrap, message_);
        return;
    }
    const DemoView& v = view_;
    const bool image = !image_.isNull();
    const bool colourBar = image && v.kind != "colour";
    const int left = fm.horizontalAdvance(QStringLiteral("−0.000")) + fm.height() + 10;
    const int right = colourBar ? fm.horizontalAdvance(QStringLiteral("1e-04")) + 34 : 14;
    // A bar chart's labels take a second line when they do not fit under their bars.
    const int labelLines = v.kind == "bars" && !v.values.empty()
                               ? barLabelLines(fm, v.labels, std::max(40, width() - left - right) / static_cast<double>(v.values.size()))
                               : 1;
    const int top = fm.height() + 10, bottom = (1 + labelLines) * fm.height() + 12;
    QRectF plot(left, top, std::max(40, width() - left - right), std::max(30, height() - top - bottom));

    // The title.
    p.setPen(palette().color(QPalette::Text));
    QFont titleFont = font();
    titleFont.setBold(true);
    p.setFont(titleFont);
    // A title wider than the view is shortened; the tooltip carries the whole of it.
    p.drawText(QRectF(0, 2, width(), fm.height() + 4), Qt::AlignHCenter | Qt::AlignVCenter,
               QFontMetrics(titleFont).elidedText(QString::fromStdString(v.title), Qt::ElideRight, width() - 8));
    p.setFont(font());

    // The axes' ranges.
    double xLo = v.x0 - 0.5 * v.dx, xHi = v.x0 + (static_cast<double>(v.nx) - 0.5) * v.dx;
    double yLo = v.y0 - 0.5 * v.dy, yHi = v.y0 + (static_cast<double>(v.ny) - 0.5) * v.dy;
    if (v.kind == "plot") {
        xLo = v.x0;
        xHi = v.x0 + static_cast<double>(v.nx - 1) * v.dx;
        yLo = std::min(0.0, v.minimum);
        yHi = v.maximum;
        for (double r : v.reference) {
            yLo = std::min(yLo, r);
            yHi = std::max(yHi, r);
        }
        if (!(yHi > yLo))
            yHi = yLo + 1.0;
        yHi += 0.05 * (yHi - yLo);
    } else if (v.kind == "bars") {
        xLo = 0.0;
        xHi = static_cast<double>(v.values.size());
        yLo = 0.0;
        yHi = v.maximum;
        for (double r : v.reference)
            yHi = std::max(yHi, r);
        yHi = yHi > 0.0 ? 1.1 * yHi : 1.0;
    } else if (v.kind == "colour") {
        plot.setHeight(std::min(plot.height(), 70.0));
    }
    if (v.kind == "intensity" || v.kind == "phase" || v.kind == "relief" || v.kind == "difference") {
        // Square samples in the units of the axes.
        const double w = xHi - xLo, h = yHi - yLo;
        if (w > 0 && h > 0) {
            const double scale = std::min(plot.width() / w, plot.height() / h);
            const QSizeF size(w * scale, h * scale);
            plot = QRectF(plot.center() - QPointF(size.width() / 2, size.height() / 2), size);
        }
    }
    const auto px = [&](double x) { return plot.left() + (x - xLo) / (xHi - xLo) * plot.width(); };
    const auto py = [&](double y) { return plot.bottom() - (y - yLo) / (yHi - yLo) * plot.height(); };

    // The content.
    if (image) {
        p.setRenderHint(QPainter::SmoothPixmapTransform, image_.width() > plot.width());
        p.drawImage(plot, image_);
    } else if (v.kind == "plot") {
        const auto curve = [&](const std::vector<double>& values) {
            QPainterPath path;
            for (std::size_t i = 0; i < values.size(); ++i) {
                const QPointF point(px(v.x0 + static_cast<double>(i) * v.dx), py(values[i]));
                if (i == 0)
                    path.moveTo(point);
                else
                    path.lineTo(point);
            }
            return path;
        };
        if (!v.reference.empty()) {
            p.setPen(QPen(palette().color(QPalette::PlaceholderText), 1.5, Qt::DashLine));
            p.drawPath(curve(v.reference));
        }
        p.setPen(QPen(palette().color(QPalette::Highlight), 2.0));
        p.drawPath(curve(v.values));
    } else if (v.kind == "bars") {
        const double slot = plot.width() / static_cast<double>(v.values.size());
        for (std::size_t i = 0; i < v.values.size(); ++i) {
            const double x = plot.left() + slot * static_cast<double>(i);
            const QRectF bar(x + 0.2 * slot, py(v.values[i]), 0.6 * slot, plot.bottom() - py(v.values[i]));
            p.fillRect(bar, palette().color(QPalette::Highlight));
            if (i < v.reference.size()) {
                p.setPen(QPen(palette().color(QPalette::Text), 2.0));
                p.drawLine(QPointF(x + 0.1 * slot, py(v.reference[i])), QPointF(x + 0.9 * slot, py(v.reference[i])));
            }
            if (i < v.labels.size()) {
                // On two lines the labels alternate, and each may be as wide as two bars.
                const double line = labelLines > 1 ? static_cast<double>(i % 2) * fm.height() : 0.0;
                const double reach = labelLines > 1 ? 0.5 * slot : 0.0;
                p.setPen(palette().color(QPalette::Text));
                p.drawText(QRectF(x - reach, plot.bottom() + 2 + line, slot + 2 * reach, fm.height() + 2), Qt::AlignHCenter | Qt::AlignTop,
                           QString::fromStdString(v.labels[i]));
            }
        }
    }

    // The frame, the ticks and the labels.
    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(plot);
    p.setPen(palette().color(QPalette::Text));
    if (v.kind != "bars")
        for (double t : niceTicks(xLo, xHi, std::max(2, static_cast<int>(plot.width() / 80)))) {
            const double x = px(t);
            p.drawLine(QPointF(x, plot.bottom()), QPointF(x, plot.bottom() + 4));
            p.drawText(QRectF(x - 40, plot.bottom() + 5, 80, fm.height()), Qt::AlignHCenter | Qt::AlignTop, number(t));
        }
    if (v.kind != "colour")
        for (double t : niceTicks(yLo, yHi, std::max(2, static_cast<int>(plot.height() / 50)))) {
            const double y = py(t);
            p.drawLine(QPointF(plot.left() - 4, y), QPointF(plot.left(), y));
            p.drawText(QRectF(0, y - fm.height() / 2.0, plot.left() - 6, fm.height()), Qt::AlignRight | Qt::AlignVCenter, number(t));
        }
    const QString xLabel = QString::fromStdString(v.xLabel);
    p.drawText(QRectF(plot.left(), plot.bottom() + labelLines * fm.height() + 6, plot.width(), fm.height() + 2), Qt::AlignHCenter | Qt::AlignTop,
               v.kind == "bars" ? QString::fromStdString(v.quantity) + (v.unit.empty() ? QString() : QStringLiteral(" [%1]").arg(QString::fromStdString(v.unit)))
                                : xLabel);
    if (v.kind != "colour" && v.kind != "bars") {
        p.save();
        p.translate(fm.height() / 2.0 + 2, plot.center().y());
        p.rotate(-90);
        p.drawText(QRectF(-plot.height() / 2, -fm.height() / 2.0, plot.height(), fm.height() + 2), Qt::AlignCenter,
                   QString::fromStdString(v.yLabel));
        p.restore();
    }

    // The colour bar with the scale.
    if (colourBar) {
        const QRectF barRect(plot.right() + 10, plot.top(), 12, plot.height());
        const vis::ColorMap* map = vis::findColorMap(v.kind == "phase"        ? "phase-circle"
                                                     : v.kind == "difference" ? "blue-white-red"
                                                                              : "viridis");
        for (int k = 0; k < static_cast<int>(barRect.height()); ++k) {
            const double t = 1.0 - k / std::max(1.0, barRect.height() - 1.0);
            p.setPen(map ? toColor(map->at(t)) : QColor::fromRgbF(static_cast<float>(t), static_cast<float>(t), static_cast<float>(t)));
            p.drawLine(QPointF(barRect.left(), barRect.top() + k), QPointF(barRect.right(), barRect.top() + k));
        }
        p.setPen(QPen(palette().color(QPalette::Mid), 1));
        p.drawRect(barRect);
        p.setPen(palette().color(QPalette::Text));
        QString topText, bottomText;
        if (v.kind == "phase") {
            topText = QStringLiteral("π");
            bottomText = QStringLiteral("−π");
        } else if (v.kind == "difference") {
            const double range = std::max(std::abs(v.minimum), std::abs(v.maximum));
            topText = QStringLiteral("+") + number(range);
            bottomText = QStringLiteral("−") + number(range);
        } else if (v.logDecades > 0) {
            topText = QStringLiteral("1");
            bottomText = QStringLiteral("1e-%1").arg(v.logDecades);
        } else {
            topText = number(v.maximum);
            bottomText = number(std::min(0.0, v.minimum));
        }
        p.drawText(QRectF(barRect.right() + 3, barRect.top() - 2, right, fm.height()), Qt::AlignLeft | Qt::AlignTop, topText);
        p.drawText(QRectF(barRect.right() + 3, barRect.bottom() - fm.height() + 2, right, fm.height()), Qt::AlignLeft | Qt::AlignBottom,
                   bottomText);
    }
}

}  // namespace lumaforge
