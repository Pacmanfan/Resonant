// Plays a scientific animation (RES-DEMO-027, REQ-CHAT-20261128-039, ADR-000309) on one simulation
// clock: a transient (simulated time through series computed in time), a frequency-domain animation
// (the phase of a time-harmonic solution, a reconstruction stated as such) or a modal animation (mode
// shapes one after the other at their natural frequencies, their amplitude arbitrary). At every tick
// one reading of the clock (demo/ScientificAnimation) sets every participant - the visualization
// workspace's scene time and the phase of its harmonic layers (fields, volumes, vectors, particles),
// the structure's deformation (a transient's snapshot, a harmonic response's or a mode's phase), the
// acoustic field view's phase, a graph's cursor - and each is read back and checked against the
// clock. Animations with their own timers are stopped while it plays, so nothing runs on another
// clock. On the wall clock, or frame by frame while a recording follows the frame clock. The clock's
// statement and the graph are painted over the viewport (a painted layer without controls; the mouse
// passes through).
#pragma once

#include "demo/ScientificAnimation.h"

#include <nlohmann/json.hpp>

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

#include <optional>
#include <utility>
#include <vector>

class MainWindow;
class QPainter;
class QWidget;

class SimulationAnimator : public QObject {
    Q_OBJECT
public:
    explicit SimulationAnimator(MainWindow& window, QObject* parent = nullptr);
    ~SimulationAnimator() override;

    // Plans a playback from a `playback` step's parameters against what the application shows now -
    // the range, the frequency and the modes from the data, every participant found and checked - and
    // starts it. A failure says why; nothing is changed then.
    resonant::Status play(const nlohmann::json& params);
    void stop();   // stays where it is; finished() is not emitted
    void close();  // hides the clock's statement and graph
    bool active() const { return playing_; }
    double elapsed() const { return elapsed_; }
    void setFrameLocked(bool locked);
    bool frameLocked() const { return frameLocked_; }
    void advance(double playbackSeconds);
    double timeScale() const { return timeScale_; }
    void setTimeScale(double scale) { timeScale_ = scale > 0.0 ? scale : 1.0; }
    // Shows where a `playback` step's animation ends, at once (Back repeats no movement).
    resonant::Status showEnd(const nlohmann::json& params);

    // What the step records: the plan, the participants, the clock's samples (the first, every frame up to
    // a bound, the last), what was stopped, and whether every participant agreed at every sample.
    const nlohmann::json& record() const { return record_; }
    // The first participant that disagreed with the clock (empty: none).
    const QString& problem() const { return problem_; }
    const resonant::demo::AnimationPlan& plan() const { return plan_; }
    const resonant::demo::ClockReading& reading() const { return reading_; }
    const resonant::demo::ClockSample& lastSample() const { return sample_; }
    bool overlayShown() const;
    // The graph's cursor and the value under it now (none without a graph).
    std::optional<std::pair<double, double>> graphCursor() const { return cursor_; }

signals:
    void finished();

private:
    resonant::Status prepare(const nlohmann::json& params);
    void tick();
    void apply(double playback);
    void readBack();
    void setStructureItem(int item);
    void paint(QPainter& painter) const;

    friend class SimulationClockOverlay;

    MainWindow& window_;
    resonant::demo::AnimationPlan plan_;
    resonant::demo::LayerDrives drives_;
    std::optional<resonant::demo::ClockGraph> graph_;
    std::optional<std::pair<double, double>> cursor_;
    // The structure the clock drives (the mechanics view): its result, what it is, its snapshot times.
    int structure_ = -1;
    std::string structureNature_;
    std::vector<double> snapshotTimes_;
    int harmonicItem_ = -1;
    int shownMode_ = -2;
    double structureScale_ = 0.0;  // one magnification for a transient (0: the view's own)
    bool acoustic_ = false;        // the acoustic field view takes the phase
    double length_ = 0.0, elapsed_ = 0.0, clockAtLastTick_ = 0.0, timeScale_ = 1.0;
    bool playing_ = false, frameLocked_ = false, overlayWanted_ = true;
    QElapsedTimer clock_;
    QTimer timer_;
    QString problem_;
    nlohmann::json record_ = nlohmann::json::object();
    resonant::demo::ClockReading reading_;
    resonant::demo::ClockSample sample_;
    int samplesSeen_ = 0;
    QWidget* overlay_ = nullptr;
};
