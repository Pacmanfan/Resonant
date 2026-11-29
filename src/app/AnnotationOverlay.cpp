#include "AnnotationOverlay.h"

#include <QEvent>
#include <QPainter>

AnnotationOverlay::AnnotationOverlay(QWidget* host, QWidget* viewport) : QWidget(host), host_(host), viewport_(viewport)
{
    setObjectName(QStringLiteral("annotationOverlay"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    host_->installEventFilter(this);
    hide();
}

void AnnotationOverlay::setCallouts(const QVector<Callout>& callouts)
{
    callouts_ = callouts;
    if (callouts_.isEmpty()) {
        hide();
        return;
    }
    setGeometry(host_->rect());
    show();
    raise();
    update();
}

QPoint AnnotationOverlay::calloutPosition(int index) const
{
    if (index < 0 || index >= callouts_.size())
        return {};
    const Callout& c = callouts_[index];
    QRect anchor = host_->rect();
    if (c.viewport && viewport_ && viewport_->isVisible())
        anchor = QRect(viewport_->mapTo(host_, QPoint(0, 0)), viewport_->size());
    return QPoint(anchor.left() + static_cast<int>(c.x * anchor.width()), anchor.top() + static_cast<int>(c.y * anchor.height()));
}

void AnnotationOverlay::paintEvent(QPaintEvent*)
{
    // The same look as the callouts of an annotated screenshot.
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(15);
    painter.setFont(font);
    for (int k = 0; k < callouts_.size(); ++k) {
        const QPointF at = calloutPosition(k);
        painter.setPen(QPen(QColor(255, 255, 255), 2));
        painter.setBrush(QColor(0xc8, 0x3a, 0x1e));
        painter.drawEllipse(at, 14, 14);
        painter.drawText(QRectF(at.x() - 14, at.y() - 14, 28, 28), Qt::AlignCenter, QString::number(k + 1));
        const QString& label = callouts_[k].text;
        if (label.isEmpty())
            continue;
        QRectF box(at.x() + 18, at.y() - 12, painter.fontMetrics().horizontalAdvance(label) + 12, 24);
        if (box.right() > width() - 4)
            box.moveRight(at.x() - 18);  // on the left of its marker near the right edge
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x13, 0x40, 0x6b, 225));
        painter.drawRoundedRect(box, 4, 4);
        painter.setPen(QColor(255, 255, 255));
        painter.drawText(box, Qt::AlignCenter, label);
    }
}

bool AnnotationOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == host_ && event->type() == QEvent::Resize && isVisible())
        setGeometry(host_->rect());
    return QWidget::eventFilter(watched, event);
}
