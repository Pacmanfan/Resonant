#include "LumaMark.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRadialGradient>

#include <cmath>

namespace lumaforge {

LumaMark::LumaMark(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAccessibleName(QStringLiteral("LumaForge"));
}

void LumaMark::paint(QPainter& painter, const QRectF& rect, bool compact)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    // Work in a 220 x 140 design box scaled into `rect`, keeping the aspect ratio.
    const double scale = std::min(rect.width() / 220.0, rect.height() / 140.0);
    painter.translate(rect.center());
    painter.scale(scale, scale);
    painter.translate(-110.0, -70.0);

    const QColor cyan(0x38, 0xd6, 0xff), warm(0xff, 0xc8, 0x61), white(0xf4, 0xf7, 0xff);
    const double lensX = 92.0, focusX = 188.0, focusY = 70.0;
    const int rays = compact ? 3 : 5;
    // Incoming parallel rays, then the rays leaving the lens toward the focal star.
    for (int i = 0; i < rays; ++i) {
        const double y = 70.0 + (i - (rays - 1) / 2.0) * (compact ? 26.0 : 15.0);
        QLinearGradient in(QPointF(8, y), QPointF(lensX, y));
        in.setColorAt(0.0, QColor(cyan.red(), cyan.green(), cyan.blue(), 30));
        in.setColorAt(1.0, cyan);
        painter.setPen(QPen(QBrush(in), compact ? 7.0 : 2.4, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(8, y), QPointF(lensX, y));
        QLinearGradient out(QPointF(lensX, y), QPointF(focusX, focusY));
        out.setColorAt(0.0, cyan);
        out.setColorAt(1.0, warm);
        painter.setPen(QPen(QBrush(out), compact ? 7.0 : 2.4, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(lensX, y), QPointF(focusX - 6.0, focusY + (y - focusY) * 0.06));
    }
    // The optic: a lens-shaped (biconvex) form.
    QPainterPath lens;
    lens.moveTo(lensX, 12);
    lens.cubicTo(lensX + 22, 34, lensX + 22, 106, lensX, 128);
    lens.cubicTo(lensX - 22, 106, lensX - 22, 34, lensX, 12);
    QLinearGradient glass(QPointF(lensX - 20, 12), QPointF(lensX + 20, 128));
    glass.setColorAt(0.0, QColor(0x9e, 0xec, 0xff, 150));
    glass.setColorAt(1.0, QColor(0x38, 0x6c, 0xff, 90));
    painter.setPen(QPen(white, compact ? 5.0 : 2.0));
    painter.setBrush(glass);
    painter.drawPath(lens);
    // The focal star.
    QRadialGradient glow(QPointF(focusX, focusY), 26);
    glow.setColorAt(0.0, QColor(255, 255, 255, 255));
    glow.setColorAt(0.25, QColor(warm.red(), warm.green(), warm.blue(), 220));
    glow.setColorAt(1.0, QColor(warm.red(), warm.green(), warm.blue(), 0));
    painter.setPen(Qt::NoPen);
    painter.setBrush(glow);
    painter.drawEllipse(QPointF(focusX, focusY), 26, 26);
    painter.setPen(QPen(white, compact ? 4.0 : 1.6, Qt::SolidLine, Qt::RoundCap));
    for (int k = 0; k < 4; ++k) {
        const double a = k * M_PI / 4.0;
        const double r = (k % 2 == 0) ? 22.0 : 13.0;
        painter.drawLine(QPointF(focusX - r * std::cos(a), focusY - r * std::sin(a)), QPointF(focusX + r * std::cos(a), focusY + r * std::sin(a)));
    }
    painter.restore();
}

QIcon LumaMark::icon()
{
    QIcon icon;
    for (int size : {16, 32, 64, 128, 256}) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x0b, 0x10, 0x20));
        painter.drawRoundedRect(QRectF(0, 0, size, size), size * 0.22, size * 0.22);
        paint(painter, QRectF(size * 0.04, size * 0.1, size * 0.92, size * 0.8), size <= 32);
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

void LumaMark::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    paint(painter, QRectF(rect()), width() < 120);
}

}  // namespace lumaforge
