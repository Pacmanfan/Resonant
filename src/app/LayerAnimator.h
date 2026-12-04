// Plays the visualization choreography's layer transitions (RES-DEMO-026, ADR-000307): each
// layer's display moved from where it was to where the step sets it (demo/VisualizationChoreography)
// by updating the visualization workspace's layer stack at every tick - on the wall clock (one
// running clock) or, while a recording follows the frame clock, only when the recording's frame
// scheduler advances it. Only display settings change; the datasets are the workspace's, untouched.
#pragma once

#include "demo/VisualizationChoreography.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <vector>

class VisualizationWorkspace;

class LayerAnimator : public QObject {
    Q_OBJECT
public:
    explicit LayerAnimator(VisualizationWorkspace& workspace, QObject* parent = nullptr);

    // Starts the transitions together (a transition of no duration is applied at once).
    void play(std::vector<resonant::demo::LayerTween> tweens);
    void stop();  // the layers stay as they are now; finished() is not emitted
    bool active() const { return seconds_ > 0.0; }
    double elapsed() const { return elapsed_; }
    void setFrameLocked(bool locked);
    bool frameLocked() const { return frameLocked_; }
    void advance(double playbackSeconds);
    double timeScale() const { return timeScale_; }
    void setTimeScale(double scale) { timeScale_ = scale > 0.0 ? scale : 1.0; }
    // A problem the workspace reported while applying a frame of the transition (empty: none).
    const QString& problem() const { return problem_; }

signals:
    void finished();

private:
    void tick();
    void apply(double t);

    VisualizationWorkspace& workspace_;
    std::vector<resonant::demo::LayerTween> tweens_;
    double seconds_ = 0.0, elapsed_ = 0.0, clockAtLastTick_ = 0.0, timeScale_ = 1.0;
    bool frameLocked_ = false;
    QElapsedTimer clock_;
    QTimer timer_;
    QString problem_;
};
