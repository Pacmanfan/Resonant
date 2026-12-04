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

void TransitionOverlay::start(const QImage& before, const QString& kind, double seconds, resonant::demo::Easing easing, const QColor& colour)
{
    stop();
    if (!(seconds > 0.0))
        return;
    before_ = before;
    kind_ = kind;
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

void TransitionOverlay::paintEvent(QPaintEvent*)
{
    if (!active())
        return;
    QPainter painter(this);
    const double s = std::clamp(elapsed_ / seconds_, 0.0, 1.0);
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
    }
}

bool TransitionOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == host_ && event->type() == QEvent::Resize && isVisible())
        setGeometry(host_->rect());
    return QWidget::eventFilter(watched, event);
}
