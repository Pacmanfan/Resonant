// The demonstration authoring workspace (RES-DEMO-028, REQ-CHAT-20261128-044), grown from the
// presentation editor (RES-DEMO-025, REQ-CHAT-20261128-037): a scientific presentation authoring
// environment, not a video editor. It shows a demonstration's sequence as a timeline - steps, camera
// moves, simulation events, visualization changes, annotations, graphs, numerical callouts, narration
// and recording markers - with play, pause, stop, restart, looping, scrubbing, step selection and
// zoom. It edits the whole demonstration: steps added from their action's template, duplicated,
// removed and their content written (parameters, expected state, caption, narration, annotations);
// the timing of each step (duration, pace, place, scene transition, when its narration and
// annotations show); a camera step's keyframes taken from the viewport; a visualization step's state
// or the visualization workspace's layers; the presenter notes; the profile's metadata and initial
// configuration; the recording defaults. Each edit is checked like a file and refused with the
// reason; the demonstration is checked before it plays (DemoValidation) and can be saved as a
// sequence and a profile file. Played, the edited sequence runs in the engine like any other
// (DemoController): the calculations are the application's, never part of the timeline. Interface:
// forms/PresentationEditor.ui.
#pragma once

#include "demo/Demo.h"
#include "demo/DemoValidation.h"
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

    // --- Authoring (RES-DEMO-028) ---------------------------------------------------------------
    // The profile being edited (null for a sequence on its own).
    const resonant::demo::DemoProfile* profile() const { return profile_ ? &*profile_ : nullptr; }
    // A new demonstration: a profile and a sequence of one step (refused with the reason).
    bool newDemonstration(const QString& id, const QString& name);
    // Steps: a new one of `action` after the selected step (or first), the selected one copied after
    // itself, or removed. The new step is selected.
    bool addStep(const QString& action);
    bool duplicateStep();
    bool removeStep();
    // The selected step's whole content, as a sequence file writes it (its id may change: what reads it follows).
    bool editStep(const nlohmann::json& step);
    bool setNotes(const QString& text, const resonant::demo::StepNotes& parts);
    bool setNarrationDelay(double seconds);
    // Camera keyframes of the selected camera step: a key with the viewport's camera (`time` < 0: two seconds
    // after the last key), a key set to the viewport's camera, removed, or shown in the viewport.
    bool addCameraKeyFromView(double time = -1.0);
    bool setCameraKeyFromView(int key);
    bool removeCameraKey(int key);
    bool showCameraKey(int key);
    // Visualization states: the selected visualization step's domain, quantity and animation; the
    // visualization workspace's layers as they are, in the selected layers step (or a new one after it).
    bool setVisualization(const QString& domain, const QString& quantity, bool animate);
    bool useWorkspaceLayers();
    // The profile: metadata and initial configuration (the fields of a profile file), recording defaults.
    bool editProfile(const nlohmann::json& changes);
    bool setRecordingDefaults(const QString& recordingProfile, bool package);
    bool saveProfileAs(const QString& file);
    // The demonstration checked as it is edited (shown under Validation); Play refuses one with errors.
    resonant::demo::ValidationReport validate();
    // Reusable components (RES-DEMO-029): a `use` step of a component after the selected step (its parameters
    // without defaults left to write under Content), and the selected step (or its annotations, as an annotation
    // set) saved as a component of the user's.
    bool useComponent(const QString& id);
    bool saveAsComponent(const QString& id, const QString& kind, const QString& name);

private:
    void rebuild();
    void showSelected();
    void showContent();
    void showProfile();
    void showValidation(const resonant::demo::ValidationReport& report);
    void applyContent();
    void applyNotes();
    void applyProfile();
    const resonant::demo::DemoStep* selectedStepData() const;
    void refreshComponents();
    void followRun();
    bool replace(resonant::Result<resonant::demo::DemoSequence> edited, const QString& done);

    std::unique_ptr<Ui::PresentationEditor> ui_;
    DemoController& controller_;
    resonant::demo::DemoSequence sequence_;
    std::optional<resonant::demo::DemoProfile> profile_;
    resonant::demo::PresentationTimeline timeline_;     // the sequence as written (a use as the steps it becomes)
    resonant::demo::PresentationTimeline runTimeline_;  // the sequence a run plays (its uses expanded)
    std::vector<int> origin_;                           // for each step of a run, the written step it comes from
    int selected_ = -1;
    bool running_ = false;  // a run of this editor's sequence
    QTimer* follow_ = nullptr;
};
