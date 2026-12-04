#include "TransitionOverlay.h"

#include <QEvent>
#include <QPainter>

#include <algorithm>

TransitionOverlay::TransitionOverlay(QWidget* host) : QWidget(host), host_(host)
{
    setObjectName(QStringLiteral("transitionOverlay"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    host_->installEventFilter(this);
    timer_.setInterval(16);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &TransitionOverlay::tick);
    bool ok = false;
    const double faster = qEnvironmentVariable("RESONANT_WAVE_PLAYBACK_SCALE").toDouble(&ok);
    if (ok && faster > 0.0)
        timeScale_ = faster;
    hide();
}

void TransitionOverlay::start(const QImage& before, const QString& kind, double seconds, resonant::demo::Easing easing, const QColor& colour,
                              const QStringList& labels)
{
    stop();
    if (!(seconds > 0.0))
        return;
    before_ = before;
    kind_ = kind;
    labels_ = labels;
    colour_ = colour;
    easing_ = easing;
    seconds_ = seconds;
    elapsed_ = 0.0;
    setGeometry(host_->rect());
    show();
    raise();
    update();
    clock_.start();
    clockAtLastTick_ = 0.0;
    timer_.start();
}

void TransitionOverlay::stop()
{
    timer_.stop();
    seconds_ = 0.0;
    elapsed_ = 0.0;
    before_ = QImage();
    hide();
}

double TransitionOverlay::wipeEdge() const
{
    if (!active() || kind_ != QLatin1String("wipe"))
        return 0.0;
    return std::clamp(resonant::demo::ease(easing_, std::clamp(elapsed_ / seconds_, 0.0, 1.0)), 0.0, 1.0);
}

double TransitionOverlay::cover() const
{
    if (!active())
        return 0.0;
    const double s = std::clamp(elapsed_ / seconds_, 0.0, 1.0);
    // Into the colour over the first half of a fade and out of it over the second; a dissolve uncovers.
    const double c = kind_ == QLatin1String("fade") ? (s < 0.5 ? resonant::demo::ease(easing_, 2.0 * s) : 1.0 - resonant::demo::ease(easing_, 2.0 * s - 1.0))
                                                    : 1.0 - resonant::demo::ease(easing_, s);
    return std::clamp(c, 0.0, 1.0);
}

void TransitionOverlay::setFrameLocked(bool locked)
{
    frameLocked_ = locked;
    if (!locked && active()) {
        clock_.start();
        clockAtLastTick_ = 0.0;
    }
}

void TransitionOverlay::tick()
{
    if (!active()) {
        timer_.stop();
        return;
    }
    // Measured from the previous tick's reading of one running clock: the ticks add up to the wall-clock time.
    const double now = static_cast<double>(clock_.nsecsElapsed()) * 1e-9;
    const double step = now - clockAtLastTick_;
    clockAtLastTick_ = now;
    if (frameLocked_)
        return;  // the recording's frames move it
    advance(step);
}

void TransitionOverlay::advance(double playbackSeconds)
{
    if (!active())
        return;
    elapsed_ = std::min(seconds_, elapsed_ + std::max(0.0, playbackSeconds) * timeScale_);
    // Frames of 1/fps add up to the transition's length only to the last bit: within that, it has ended.
    if (elapsed_ >= seconds_ * (1.0 - 1e-12) - 1e-12) {
        stop();
        emit finished();
        return;
    }
    update();
}

namespace {
void drawTag(QPainter& painter, const QPointF& at, const QString& text, double opacity, bool alignRight)
{
    if (text.isEmpty() || opacity <= 0.0)
        return;
    painter.save();
    painter.setOpacity(opacity);
    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(18);
    painter.setFont(font);
    QRectF box(0, 0, painter.fontMetrics().horizontalAdvance(text) + 20, 32);
    if (alignRight)
        box.moveTopRight(at);
    else
        box.moveTopLeft(at);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x13, 0x40, 0x6b, 230));
    painter.drawRoundedRect(box, 5, 5);
    painter.setPen(Qt::white);
    painter.drawText(box, Qt::AlignCenter, text);
    painter.restore();
}
}  // namespace

void TransitionOverlay::paintEvent(QPaintEvent*)
{
    if (!active())
        return;
    QPainter painter(this);
    const double s = std::clamp(elapsed_ / seconds_, 0.0, 1.0);
    const QString was = labels_.size() == 2 ? labels_[0] : QString(), now = labels_.size() == 2 ? labels_[1] : QString();
    if (kind_ == QLatin1String("wipe")) {
        // The new picture from the left, the old one still on the right of the moving edge.
        const int edge = static_cast<int>(wipeEdge() * width());
        if (!before_.isNull() && edge < width()) {
            const QRect right(edge, 0, width() - edge, height());
            const double sx = static_cast<double>(before_.width()) / std::max(1, width()), sy = static_cast<double>(before_.height()) / std::max(1, height());
            painter.drawImage(QRectF(right), before_, QRectF(right.left() * sx, 0.0, right.width() * sx, right.height() * sy));
        }
        painter.setPen(QPen(QColor(255, 255, 255), 3));
        painter.drawLine(edge, 0, edge, height());
        drawTag(painter, QPointF(12, 12), now, edge > 160 ? 1.0 : 0.0, false);
        drawTag(painter, QPointF(width() - 12, 12), was, width() - edge > 160 ? 1.0 : 0.0, true);
        return;
    }
    if (kind_ == QLatin1String("fade")) {
        // The first half covers the picture as it was; the second uncovers the step's own.
        if (s < 0.5 && !before_.isNull())
            painter.drawImage(rect(), before_);
        QColor c = colour_;
        c.setAlphaF(static_cast<float>(cover()));
        painter.fillRect(rect(), c);
        return;
    }
    if (!before_.isNull()) {
        painter.setOpacity(cover());
        painter.drawImage(rect(), before_);
        painter.setOpacity(1.0);
    }
    // A comparison's names cross-fade with their pictures.
    drawTag(painter, QPointF(width() / 2.0 + 6, 12), now, 1.0 - cover(), false);
    drawTag(painter, QPointF(width() / 2.0 - 6, 12), was, cover(), true);
}

bool TransitionOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == host_ && event->type() == QEvent::Resize && isVisible())
        setGeometry(host_->rect());
    return QWidget::eventFilter(watched, event);
}
