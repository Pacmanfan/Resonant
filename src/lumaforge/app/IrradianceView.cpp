#include "IrradianceView.h"

#include "LumaTheme.h"

#include "visualization/ColorMap.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace lumaforge {

namespace {

QString formatIrradiance(double v)
{
    if (v >= 1000)
        return QStringLiteral("%1 kW/m²").arg(v / 1000.0, 0, 'g', 3);
    if (v >= 1 || v == 0)
        return QStringLiteral("%1 W/m²").arg(v, 0, 'g', 3);
    return QStringLiteral("%1 mW/m²").arg(v * 1000.0, 0, 'g', 3);
}

QString formatLength(double metres)
{
    if (metres >= 1.0)
        return QStringLiteral("%1 m").arg(metres, 0, 'g', 3);
    if (metres >= 0.01)
        return QStringLiteral("%1 cm").arg(metres * 100.0, 0, 'g', 3);
    return QStringLiteral("%1 mm").arg(metres * 1000.0, 0, 'g', 3);
}

}  // namespace

IrradianceView::IrradianceView(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("irradianceView"));
    setAccessibleName(QStringLiteral("Simulated projection"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    message_ = QStringLiteral("No simulation yet.");
}

QSize IrradianceView::sizeHint() const
{
    return {280, 280};
}

QSize IrradianceView::minimumSizeHint() const
{
    return {160, 160};
}

QImage IrradianceView::render(const ScreenImage& image, Mode mode)
{
    if (image.nx <= 0 || image.ny <= 0 || image.irradiance.size() != std::size_t(image.nx) * std::size_t(image.ny))
        return {};
    QImage out(image.nx, image.ny, QImage::Format_RGB32);
    const double peak = image.peak();
    const resonant::visualization::ColorMap* viridis = resonant::visualization::findColorMap("viridis");
    for (int j = 0; j < image.ny; ++j) {
        auto* row = reinterpret_cast<QRgb*>(out.scanLine(image.ny - 1 - j));
        for (int i = 0; i < image.nx; ++i) {
            const double t = peak > 0 ? std::clamp(image.irradiance[std::size_t(j) * image.nx + i] / peak, 0.0, 1.0) : 0.0;
            if (mode == Mode::Heatmap && viridis) {
                const auto c = viridis->at(t);
                row[i] = qRgb(int(std::lround(255 * c.r)), int(std::lround(255 * c.g)), int(std::lround(255 * c.b)));
            } else {
                const int g = int(std::lround(255.0 * std::pow(t, 1.0 / 2.2)));
                row[i] = qRgb(g, g, g);
            }
        }
    }
    return out;
}

void IrradianceView::setImage(const ScreenImage& image, bool current)
{
    image_ = image;
    current_ = current;
    message_.clear();
    pixels_ = render(image_, mode_);
    update();
}

void IrradianceView::clear(const QString& message)
{
    image_ = {};
    pixels_ = {};
    message_ = message;
    update();
}

void IrradianceView::setMode(Mode mode)
{
    if (mode_ == mode)
        return;
    mode_ = mode;
    pixels_ = render(image_, mode_);
    update();
}

void IrradianceView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const LumaPalette pal = lumaPalette(currentLumaTheme());
    const QRectF all = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.fillRect(all, QColor(0, 0, 0));
    if (pixels_.isNull()) {
        p.setPen(pal.secondary);
        p.drawText(all.adjusted(12, 12, -12, -12), Qt::AlignCenter | Qt::TextWordWrap, message_);
        return;
    }
    const bool legend = mode_ == Mode::Heatmap;
    const double legendWidth = legend ? 84 : 0;
    const QRectF area = all.adjusted(8, 8, -8 - legendWidth, -24);
    const double aspect = image_.height > 0 ? image_.width / image_.height : 1.0;
    QRectF frame = area;
    if (area.width() / area.height() > aspect)
        frame.setWidth(area.height() * aspect);
    else
        frame.setHeight(area.width() / aspect);
    frame.moveCenter(area.center());
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(frame, pixels_);

    // Where the intended image belongs.
    if (image_.width > 0 && image_.height > 0) {
        const double fx = image_.imageWidth / image_.width, fy = image_.imageHeight / image_.height;
        QRectF intended(0, 0, frame.width() * fx, frame.height() * fy);
        intended.moveCenter(frame.center());
        QPen pen(pal.accent, 1.0, Qt::DashLine);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(intended);
    }
    p.setPen(pal.secondary);
    QFont small = font();
    small.setPointSizeF(std::max(7.0, small.pointSizeF() - 1.5));
    p.setFont(small);
    p.drawText(QRectF(area.left(), frame.bottom() + 4, area.width(), 16), Qt::AlignHCenter | Qt::AlignVCenter,
               QStringLiteral("%1 × %2 surface").arg(formatLength(image_.width), formatLength(image_.height)));

    if (legend) {
        const auto* viridis = resonant::visualization::findColorMap("viridis");
        const QRectF bar(area.right() + 8, frame.top(), 12, frame.height());
        for (int y = 0; y < int(bar.height()); ++y) {
            const double t = 1.0 - double(y) / std::max(1.0, bar.height() - 1);
            const auto c = viridis ? viridis->at(t) : resonant::visualization::Rgb{t, t, t};
            p.setPen(QColor::fromRgbF(float(c.r), float(c.g), float(c.b)));
            p.drawLine(QPointF(bar.left(), bar.top() + y), QPointF(bar.right(), bar.top() + y));
        }
        p.setPen(pal.secondary);
        QFont tiny = small;
        tiny.setPointSizeF(std::max(6.5, small.pointSizeF() - 0.5));
        p.setFont(tiny);
        p.drawText(QRectF(bar.right() + 4, bar.top() - 2, legendWidth - 18, 14), Qt::AlignLeft | Qt::AlignTop, formatIrradiance(image_.peak()));
        p.drawText(QRectF(bar.right() + 4, bar.bottom() - 12, legendWidth - 18, 14), Qt::AlignLeft | Qt::AlignBottom, formatIrradiance(0));
    }
    if (!current_) {
        const QRectF banner(frame.left(), frame.top(), frame.width(), 22);
        p.fillRect(banner, QColor(0, 0, 0, 170));
        p.setPen(pal.warning);
        p.drawText(banner, Qt::AlignCenter, QStringLiteral("From an earlier setup: simulate again"));
    }
}

}  // namespace lumaforge
