#include "TargetPreviewWidget.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

TargetPreviewWidget::TargetPreviewWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(240, 170);
    setAutoFillBackground(false);
}

void TargetPreviewWidget::setPositions(const std::vector<resonant::Vec3>& positions, double tolerance)
{
    positions_ = positions;
    tolerance_ = tolerance;
    message_.clear();
    update();
}

void TargetPreviewWidget::setMessage(const QString& message)
{
    positions_.clear();
    message_ = message;
    update();
}

void TargetPreviewWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().base());
    p.setPen(palette().text().color());
    if (positions_.empty()) {
        p.drawText(rect().adjusted(8, 8, -8, -8), Qt::AlignCenter | Qt::TextWordWrap, message_.isEmpty() ? tr("No target positions") : message_);
        return;
    }
    // One scale for both views: the largest extent of the arrangement (with its tolerance) fills a view.
    resonant::Vec3 lo = positions_.front(), hi = positions_.front();
    for (const auto& x : positions_) {
        lo = lo.cwiseMin(x);
        hi = hi.cwiseMax(x);
    }
    const resonant::Vec3 centre = 0.5 * (lo + hi);
    const double extent = std::max((hi - lo).maxCoeff() + 4.0 * tolerance_, 1e-6);
    const int gap = 10, label = 18;
    // The views between the titles' row and the caption's row.
    const double viewHeight = std::max(height() - 2.0 * label, 10.0);
    const QRectF views[2] = {QRectF(gap, label, (width() - 3 * gap) / 2.0, viewHeight),
                             QRectF(2 * gap + (width() - 3 * gap) / 2.0, label, (width() - 3 * gap) / 2.0, viewHeight)};
    const QString titles[2] = {tr("Top (x, y)"), tr("Front (x, z)")};
    const int vertical[2] = {1, 2};
    const double scale = std::min(views[0].width(), views[0].height()) / extent;
    for (int v = 0; v < 2; ++v) {
        const QRectF& r = views[v];
        p.setPen(palette().mid().color());
        p.drawRect(r);
        p.setPen(palette().text().color());
        p.drawText(QRectF(r.left(), 0, r.width(), label), Qt::AlignLeft | Qt::AlignVCenter, titles[v]);
        const auto map = [&](const resonant::Vec3& x) {
            return QPointF(r.center().x() + (x.x() - centre.x()) * scale, r.center().y() - (x[vertical[v]] - centre[vertical[v]]) * scale);
        };
        // Farther positions first (by the hidden axis), so nearer ones are drawn over them.
        std::vector<resonant::Vec3> order = positions_;
        const int hidden = v == 0 ? 2 : 1;
        std::sort(order.begin(), order.end(), [&](const auto& a, const auto& b) { return v == 0 ? a[hidden] < b[hidden] : a[hidden] > b[hidden]; });
        for (const auto& x : order) {
            const QPointF c = map(x);
            const double radius = std::max(tolerance_ * scale, 2.0);
            p.setPen(QPen(QColor(70, 130, 180), 1.0));
            p.setBrush(QColor(70, 130, 180, 60));
            p.drawEllipse(c, radius, radius);
            p.setBrush(QColor(20, 60, 110));
            p.drawEllipse(c, 2.0, 2.0);
        }
    }
    p.setPen(palette().text().color());
    p.drawText(QRectF(gap, height() - label, width() - 2 * gap, label), Qt::AlignRight | Qt::AlignVCenter,
               tr("%1 positions; a view spans %2 mm").arg(positions_.size()).arg(extent * 1e3, 0, 'g', 3));
}
