// The presentation editor (RES-DEMO-025, REQ-CHAT-20261128-037): a scientific presentation
// authoring environment, not a video editor. It shows a demonstration's sequence as a timeline -
// steps, camera moves, simulation events, visualization changes, annotations, graphs, numerical
// callouts, narration and recording markers - with play, pause, stop, restart, looping, scrubbing,
// step selection and zoom; it edits the selected step's duration, pace, place, scene transition
// and when its annotations show; each edit is checked like a sequence file and can be saved as
// one. Played, the edited sequence runs in the engine like any other (DemoController): the
// calculations are the application's, never part of the timeline. Interface:
// forms/PresentationEditor.ui.
#pragma once

#include "demo/Demo.h"
#include "demo/PresentationTimeline.h"

#include <QDialog>

#include <memory>
#include <optional>

class DemoController;
class TimelineView;
class QTimer;
namespace Ui {
class PresentationEditor;
}

class PresentationEditor : public QDialog {
    Q_OBJECT
public:
    explicit PresentationEditor(DemoController& controller, QWidget* parent = nullptr);
    ~PresentationEditor() override;

    // The sequence to edit: a demonstration of the library (its profile kept for a run) or any sequence.
    bool loadProfile(const QString& id);
    void loadSequence(const resonant::demo::DemoSequence& sequence, const resonant::demo::DemoProfile* profile = nullptr);
    const resonant::demo::DemoSequence& sequence() const { return sequence_; }
    const resonant::demo::PresentationTimeline& timeline() const { return timeline_; }
    TimelineView& view();

    // The selected step and its edits; each is checked, and refused with the reason in the status line.
    bool selectStep(int index);
    int selectedStep() const { return selected_; }
    bool setDuration(double seconds);
    bool setPace(const QString& mode);
    bool setTransition(const QString& kind, double seconds);
    bool positionAnnotation(int annotation, double at, double seconds);
    bool moveSelectedStep(int place);  // 1-based, as shown
    bool saveAs(const QString& file);

    // The timeline's controls.
    bool play();
    void pauseOrResume();
    void stop();
    bool restart();
    void setLoop(bool on);
    // Scrubbing: the step at that time is selected; during a run an earlier step is shown again
    // (as Back: nothing is calculated again).
    void scrub(double seconds);
    QString statusText() const;

private:
    void rebuild();
    void showSelected();
    void followRun();
    bool replace(resonant::Result<resonant::demo::DemoSequence> edited, const QString& done);

    std::unique_ptr<Ui::PresentationEditor> ui_;
    DemoController& controller_;
    resonant::demo::DemoSequence sequence_;
    std::optional<resonant::demo::DemoProfile> profile_;
    resonant::demo::PresentationTimeline timeline_;
    int selected_ = -1;
    bool running_ = false;  // a run of this editor's sequence
    QTimer* follow_ = nullptr;
};
