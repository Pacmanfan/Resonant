// Plays a demonstration's camera shots in the viewport (RES-DEMO-024, ADR-000305). A shot
// (demo/CameraChoreography) gives the camera at every time of its duration; the director moves
// the viewport's camera along it on the wall clock (its own timer, every frame measured from one
// running clock) or, while a recording follows the frame clock (RES-DEMO-019), only when the
// recording's frame scheduler advances it by one frame's time. The same shot therefore gives the
// same camera at the same time of a recording, however slowly its frames are rendered.
#pragma once

#include "demo/CameraChoreography.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <optional>

class ViewportWidget;
namespace resonant::render {
class Camera;
}

class CameraDirector : public QObject {
    Q_OBJECT
public:
    explicit CameraDirector(ViewportWidget& viewport, QObject* parent = nullptr);

    // Starts a shot at its beginning (a shot of no duration is applied at once and finishes).
    void play(resonant::demo::CameraShot shot);
    void stop();  // ends the shot where it is; finished() is not emitted
    bool active() const { return shot_.has_value(); }
    double elapsed() const { return elapsed_; }  // seconds of the shot played
    const resonant::demo::CameraShot* shot() const { return shot_ ? &*shot_ : nullptr; }
    // Frame by frame (the recording's frame clock): the timer does not move the shot, advance() does.
    void setFrameLocked(bool locked);
    bool frameLocked() const { return frameLocked_; }
    void advance(double playbackSeconds);
    // Plays shots this many times faster (tests, rehearsals; RESONANT_WAVE_PLAYBACK_SCALE, the
    // documented playback hook of the demonstrations). Changes no camera and no shot's duration.
    double timeScale() const { return timeScale_; }
    void setTimeScale(double scale) { timeScale_ = scale > 0.0 ? scale : 1.0; }

    // The viewport's camera as a choreography state, and a state applied to it. A state that is not
    // finite (a NaN or an infinity in any of its numbers) is refused: the camera stays as it was and
    // apply() returns false (REQ-CHAT-20261204-001).
    static resonant::demo::CameraState stateOf(const resonant::render::Camera& camera);
    static bool apply(const resonant::demo::CameraState& state, resonant::render::Camera& camera);
    // How many of the current or last shot's cameras were refused because they were not finite (none
    // when the shot passed checkShot: it samples the shot at least 60 times a second).
    int refusedCameras() const { return refused_; }

signals:
    void finished();

private:
    void tick();
    void show(double t);

    ViewportWidget& viewport_;
    std::optional<resonant::demo::CameraShot> shot_;
    double elapsed_ = 0.0;
    double clockAtLastTick_ = 0.0;  // seconds of clockTimer_ read at the last tick
    QElapsedTimer clockTimer_;
    QTimer timer_;
    bool frameLocked_ = false;
    double timeScale_ = 1.0;
    int refused_ = 0;
};
