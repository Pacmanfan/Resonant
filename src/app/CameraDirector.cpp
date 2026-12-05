#include "CameraDirector.h"

#include "ViewportWidget.h"
#include "foundation/Log.h"
#include "render/Camera.h"

#include <QtGlobal>

#include <algorithm>
#include <string>

using resonant::demo::CameraShot;
using resonant::demo::CameraState;

CameraDirector::CameraDirector(ViewportWidget& viewport, QObject* parent) : QObject(parent), viewport_(viewport)
{
    timer_.setInterval(16);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &CameraDirector::tick);
    bool ok = false;
    const double faster = qEnvironmentVariable("RESONANT_WAVE_PLAYBACK_SCALE").toDouble(&ok);
    if (ok && faster > 0.0)
        timeScale_ = faster;
}

CameraState CameraDirector::stateOf(const resonant::render::Camera& camera)
{
    CameraState s;
    s.target = camera.target;
    s.distance = camera.distance;
    s.yaw = camera.yaw;
    s.pitch = camera.pitch;
    s.fov = camera.verticalFov;
    s.nearClip = camera.nearClip;
    return s;
}

bool CameraDirector::apply(const CameraState& state, resonant::render::Camera& camera)
{
    if (!state.finite())
        return false;  // a camera that is not a number is never applied: the viewport keeps its camera
    camera.target = state.target;
    camera.distance = state.distance;
    camera.yaw = state.yaw;
    camera.pitch = state.pitch;
    camera.verticalFov = state.fov;
    camera.nearClip = state.nearClip;
    return true;
}

void CameraDirector::play(CameraShot shot)
{
    stop();
    shot_ = std::move(shot);
    elapsed_ = 0.0;
    refused_ = 0;
    show(0.0);
    if (!(shot_->seconds > 0.0)) {
        shot_.reset();
        emit finished();
        return;
    }
    clockTimer_.start();
    clockAtLastTick_ = 0.0;
    timer_.start();
}

void CameraDirector::stop()
{
    timer_.stop();
    shot_.reset();
}

void CameraDirector::setFrameLocked(bool locked)
{
    frameLocked_ = locked;
    if (!locked && shot_) {
        // Back on the wall clock: measured from now on.
        clockTimer_.start();
        clockAtLastTick_ = 0.0;
    }
}

void CameraDirector::tick()
{
    if (!shot_) {
        timer_.stop();
        return;
    }
    // Each tick is measured from the previous tick's reading of one running clock, so the ticks add up
    // to exactly the wall-clock time since the shot began (no time is lost between reading and restarting).
    const double now = static_cast<double>(clockTimer_.nsecsElapsed()) * 1e-9;
    const double step = now - clockAtLastTick_;
    clockAtLastTick_ = now;
    if (frameLocked_)
        return;  // the recording's frames move it
    advance(step);
}

void CameraDirector::advance(double playbackSeconds)
{
    if (!shot_) {
        timer_.stop();
        return;
    }
    elapsed_ = std::min(shot_->seconds, elapsed_ + std::max(0.0, playbackSeconds) * timeScale_);
    // Frames of 1/fps add up to the shot's length only to the last bit: within that, the shot has ended.
    if (elapsed_ >= shot_->seconds * (1.0 - 1e-12) - 1e-12)
        elapsed_ = shot_->seconds;
    show(elapsed_);
    if (elapsed_ >= shot_->seconds) {
        timer_.stop();
        shot_.reset();
        emit finished();
    }
}

void CameraDirector::show(double t)
{
    if (!shot_)
        return;
    if (!apply(shot_->at(t), viewport_.camera())) {
        // Not a number at this time (checkShot refuses such shots, so this is a shot that was not
        // checked): the viewport keeps the last camera it was given.
        if (refused_++ == 0)
            resonant::logWarning("demo", "camera: the shot's camera is not a number at " + std::to_string(t) + " s; the viewport keeps its camera");
        return;
    }
    viewport_.update();  // only the camera changed: the scene's draw items stay
}
