#include "TimelineView.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

using namespace resonant::demo;

namespace {
constexpr int kLabelWidth = 104;
constexpr int kLaneHeight = 22;
constexpr int kRuler = 20;
constexpr int kInstant = 6;  // the half width of an instant's diamond

QColor laneColour(TimelineLane lane)
{
    switch (lane) {
    case TimelineLane::Steps: return QColor(0x3b, 0x6e, 0xa5);
    case TimelineLane::Camera: return QColor(0x8e, 0x5c, 0xc2);
    case TimelineLane::Simulation: return QColor(0xc8, 0x3a, 0x1e);
    case TimelineLane::Visualization: return QColor(0x2a, 0x9d, 0x8f);
    case TimelineLane::Annotations: return QColor(0xe0, 0x9f, 0x3e);
    case TimelineLane::Graphs: return QColor(0x5a, 0x86, 0x4f);
    case TimelineLane::Callouts: return QColor(0xb5, 0x5d, 0x8a);
    case TimelineLane::Narration: return QColor(0x6c, 0x75, 0x7d);
    case TimelineLane::Markers: return QColor(0x22, 0x22, 0x22);
    }
    return QColor(0x88, 0x88, 0x88);
}
}  // namespace

TimelineView::TimelineView(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("timelineView"));
    setMouseTracking(false);
    setMinimumHeight(kRuler + static_cast<int>(timelineLanes().size()) * kLaneHeight + 4);
}

void TimelineView::setTimeline(const PresentationTimeline& timeline)
{
    timeline_ = timeline;
    updateGeometry();
    resize(sizeHint().width(), height());
    update();
}

void TimelineView::setPlayhead(double seconds)
{
    playhead_ = std::max(0.0, seconds);
    update();
}

void TimelineView::setSelectedStep(int index)
{
    selected_ = index;
    update();
}

void TimelineView::setZoom(double pixelsPerSecond)
{
    zoom_ = std::clamp(pixelsPerSecond, 2.0, 400.0);
    updateGeometry();
    resize(sizeHint().width(), height());
    update();
}

void TimelineView::zoomIn()
{
    setZoom(zoom_ * 1.5);
}

void TimelineView::zoomOut()
{
    setZoom(zoom_ / 1.5);
}

double TimelineView::timeAt(int x) const
{
    return std::max(0.0, (x - kLabelWidth) / zoom_);
}

int TimelineView::xAt(double seconds) const
{
    return kLabelWidth + static_cast<int>(std::lround(seconds * zoom_));
}

int TimelineView::laneTop(int lane) const
{
    return kRuler + lane * kLaneHeight;
}

QSize TimelineView::sizeHint() const
{
    return {xAt(timeline_.seconds) + 40, kRuler + static_cast<int>(timelineLanes().size()) * kLaneHeight + 4};
}

void TimelineView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().base());
    QFont small = font();
    small.setPixelSize(10);
    p.setFont(small);
    // The ruler: a tick every second when zoomed in, every 5 or 10 s further out.
    const double every = zoom_ >= 30.0 ? 1.0 : zoom_ >= 8.0 ? 5.0 : 10.0;
    p.setPen(palette().color(QPalette::Mid));
    for (double t = 0.0; t <= timeline_.seconds + every; t += every) {
        const int x = xAt(t);
        p.drawLine(x, kRuler - 6, x, height());
        p.drawText(x + 2, kRuler - 8, QStringLiteral("%1 s").arg(t, 0, 'g', 4));
    }
    // The lanes.
    const auto& lanes = timelineLanes();
    for (size_t l = 0; l < lanes.size(); ++l) {
        const int top = laneTop(static_cast<int>(l));
        if (l % 2 == 1)
            p.fillRect(QRect(0, top, width(), kLaneHeight), palette().alternateBase());
        p.setPen(palette().color(QPalette::Text));
        p.drawText(QRect(4, top, kLabelWidth - 8, kLaneHeight), Qt::AlignVCenter | Qt::AlignLeft, QString::fromStdString(lanes[l]));
    }
    // The selected step behind its items.
    if (selected_ >= 0)
        for (const TimelineStep& s : timeline_.steps)
            if (s.index == selected_) {
                QColor c = palette().color(QPalette::Highlight);
                c.setAlpha(50);
                p.fillRect(QRect(xAt(s.start), kRuler, std::max(2, xAt(s.start + s.seconds) - xAt(s.start)), height() - kRuler), c);
            }
    // The items.
    for (const TimelineItem& i : timeline_.items) {
        const int top = laneTop(static_cast<int>(i.lane)) + 3;
        const QColor colour = laneColour(i.lane);
        const int x0 = xAt(i.start);
        if (i.seconds <= 0.0) {
            QPainterPath diamond;
            const int cy = top + (kLaneHeight - 6) / 2;
            diamond.moveTo(x0, cy - kInstant);
            diamond.lineTo(x0 + kInstant, cy);
            diamond.lineTo(x0, cy + kInstant);
            diamond.lineTo(x0 - kInstant, cy);
            diamond.closeSubpath();
            p.setPen(Qt::NoPen);
            p.setBrush(colour);
            p.drawPath(diamond);
            continue;
        }
        const QRect box(x0, top, std::max(3, xAt(i.start + i.seconds) - x0), kLaneHeight - 6);
        p.setPen(Qt::NoPen);
        p.setBrush(colour);
        p.drawRoundedRect(box, 3, 3);
        if (i.open) {
            // Open: it lasts until something happens - a ragged right end.
            p.setBrush(palette().base());
            for (int y = box.top(); y < box.bottom(); y += 6) {
                QPolygon notch;
                notch << QPoint(box.right() + 1, y) << QPoint(box.right() - 4, y + 3) << QPoint(box.right() + 1, y + 6);
                p.drawPolygon(notch);
            }
        }
        p.setPen(Qt::white);
        p.drawText(box.adjusted(4, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(QString::fromStdString(i.label), Qt::ElideRight, box.width() - 8));
    }
    // The playhead.
    p.setPen(QPen(QColor(0xd0, 0x20, 0x20), 2));
    p.drawLine(xAt(playhead_), 0, xAt(playhead_), height());
}

void TimelineView::scrubTo(int x)
{
    const double t = std::min(timeAt(x), timeline_.seconds);
    playhead_ = t;
    const int step = timeline_.stepAt(t);
    if (step >= 0 && step != selected_) {
        selected_ = step;
        emit stepSelected(step);
    }
    emit scrubbed(t);
    update();
}

void TimelineView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && event->position().x() >= kLabelWidth)
        scrubTo(static_cast<int>(event->position().x()));
}

void TimelineView::mouseMoveEvent(QMouseEvent* event)
{
    if ((event->buttons() & Qt::LeftButton) && event->position().x() >= kLabelWidth)
        scrubTo(static_cast<int>(event->position().x()));
}

void TimelineView::wheelEvent(QWheelEvent* event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        if (event->angleDelta().y() > 0)
            zoomIn();
        else if (event->angleDelta().y() < 0)
            zoomOut();
        event->accept();
        return;
    }
    QWidget::wheelEvent(event);
}
