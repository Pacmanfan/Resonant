#include "LayerAnimator.h"

#include "VisualizationWorkspace.h"

#include <algorithm>

LayerAnimator::LayerAnimator(VisualizationWorkspace& workspace, QObject* parent) : QObject(parent), workspace_(workspace)
{
    timer_.setInterval(16);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &LayerAnimator::tick);
    bool ok = false;
    const double faster = qEnvironmentVariable("RESONANT_WAVE_PLAYBACK_SCALE").toDouble(&ok);
    if (ok && faster > 0.0)
        timeScale_ = faster;
}

void LayerAnimator::play(std::vector<resonant::demo::LayerTween> tweens)
{
    stop();
    problem_.clear();
    tweens_ = std::move(tweens);
    seconds_ = 0.0;
    for (const auto& t : tweens_)
        seconds_ = std::max(seconds_, t.seconds);
    elapsed_ = 0.0;
    if (!(seconds_ > 0.0)) {
        apply(0.0);  // every tween's end at once
        tweens_.clear();
        emit finished();
        return;
    }
    apply(0.0);
    clock_.start();
    clockAtLastTick_ = 0.0;
    timer_.start();
}

void LayerAnimator::stop()
{
    timer_.stop();
    seconds_ = 0.0;
    tweens_.clear();
}

void LayerAnimator::setFrameLocked(bool locked)
{
    frameLocked_ = locked;
    if (!locked && active()) {
        clock_.start();
        clockAtLastTick_ = 0.0;
    }
}

void LayerAnimator::tick()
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

void LayerAnimator::advance(double playbackSeconds)
{
    if (!active())
        return;
    elapsed_ = std::min(seconds_, elapsed_ + std::max(0.0, playbackSeconds) * timeScale_);
    // Frames of 1/fps add up to the length only to the last bit: within that, it has ended.
    if (elapsed_ >= seconds_ * (1.0 - 1e-12) - 1e-12)
        elapsed_ = seconds_;
    apply(elapsed_);
    if (elapsed_ >= seconds_) {
        timer_.stop();
        seconds_ = 0.0;
        tweens_.clear();
        emit finished();
    }
}

void LayerAnimator::apply(double t)
{
    for (const auto& tween : tweens_) {
        // A tween shorter than the longest one has ended when its own time is up.
        if (resonant::Status s = workspace_.updateLayer(tween.at(std::min(t, tween.seconds > 0.0 ? tween.seconds : t))); !s && problem_.isEmpty())
            problem_ = QString::fromStdString(s.message());
    }
}
