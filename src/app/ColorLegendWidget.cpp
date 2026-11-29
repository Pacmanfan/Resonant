#include "ColorLegendWidget.h"

#include <QPainter>

#include <algorithm>
#include <cmath>

namespace vis = resonant::visualization;

namespace {

QColor toQColor(const vis::Rgb& c)
{
    return QColor::fromRgbF(static_cast<float>(std::clamp(c.r, 0.0, 1.0)), static_cast<float>(std::clamp(c.g, 0.0, 1.0)),
                            static_cast<float>(std::clamp(c.b, 0.0, 1.0)));
}

constexpr int kMargin = 8;
constexpr int kTitleHeight = 20;
constexpr int kBarWidth = 22;

}  // namespace

ColorLegendWidget::ColorLegendWidget(QWidget* parent) : QWidget(parent)
{
    setObjectName("colorLegend");
    setAttribute(Qt::WA_OpaquePaintEvent, false);
}

void ColorLegendWidget::setLegend(const vis::Legend& legend)
{
    legend_ = legend;
    update();
}

void ColorLegendWidget::clear()
{
    legend_ = {};
    update();
}

QString ColorLegendWidget::titleText() const
{
    const QString title = QString::fromStdString(legend_.title);
    if (legend_.unit.empty() || legend_.unit == "1")
        return title;
    return title + QStringLiteral(" [") + QString::fromStdString(legend_.unit) + QStringLiteral("]");
}

QRect ColorLegendWidget::barRect() const
{
    const int notes = static_cast<int>(legend_.notes.size());
    const int bottom = height() - kMargin - notes * 14;
    return {kMargin, kMargin + kTitleHeight, kBarWidth, std::max(20, bottom - kMargin - kTitleHeight)};
}

void ColorLegendWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), palette().window());
    if (!hasLegend())
        return;
    painter.setPen(palette().windowText().color());
    painter.drawText(QRect(kMargin, kMargin, width() - 2 * kMargin, kTitleHeight), Qt::AlignLeft | Qt::AlignVCenter, titleText());
    const QRect bar = barRect();
    if (!legend_.categories.empty()) {
        // One swatch and name per category.
        const int n = static_cast<int>(legend_.categories.size());
        const int h = std::max(12, std::min(20, bar.height() / std::max(1, n)));
        for (int i = 0; i < n; ++i) {
            const QRect swatch(bar.left(), bar.top() + i * h, kBarWidth, h - 2);
            painter.fillRect(swatch, toQColor(legend_.colors[static_cast<std::size_t>(i)]));
            painter.drawText(QRect(swatch.right() + 6, swatch.top(), width() - swatch.right() - 6, h), Qt::AlignLeft | Qt::AlignVCenter,
                             QString::fromStdString(legend_.categories[static_cast<std::size_t>(i)]));
        }
    } else {
        // The bar, bottom (minimum) to top (maximum): one band per colour.
        const int n = static_cast<int>(legend_.colors.size());
        for (int i = 0; i < n; ++i) {
            const int y0 = bar.bottom() - static_cast<int>(std::round(static_cast<double>(i + 1) * bar.height() / n)) + 1;
            const int y1 = bar.bottom() - static_cast<int>(std::round(static_cast<double>(i) * bar.height() / n));
            painter.fillRect(QRect(bar.left(), y0, bar.width(), y1 - y0 + 1), toQColor(legend_.colors[static_cast<std::size_t>(i)]));
        }
        painter.drawRect(bar.adjusted(0, 0, -1, -1));
        for (const vis::LegendTick& t : legend_.ticks) {
            const int y = bar.bottom() - static_cast<int>(std::round(t.position * (bar.height() - 1)));
            painter.drawLine(bar.right() + 1, y, bar.right() + 5, y);
            painter.drawText(QRect(bar.right() + 8, y - 8, width() - bar.right() - 8, 16), Qt::AlignLeft | Qt::AlignVCenter,
                             QString::fromStdString(t.label));
        }
    }
    int y = bar.bottom() + kMargin;
    QFont small = painter.font();
    small.setPointSizeF(std::max(6.0, small.pointSizeF() - 1.0));
    painter.setFont(small);
    for (const std::string& note : legend_.notes) {
        painter.drawText(QRect(kMargin, y, width() - 2 * kMargin, 14), Qt::AlignLeft | Qt::AlignVCenter, QString::fromStdString(note));
        y += 14;
    }
}
