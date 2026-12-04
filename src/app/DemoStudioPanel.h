// Demo Studio (RES-DEMO-*): the demonstrations, each with its story (the
// problem, what is configured and calculated, what the result means, how to
// inspect it, why it matters, its assumptions), status, duration and steps;
// Run (optionally in presenter mode), Next, Pause, Stop, Restart; the steps'
// outcomes; the run manifest. Interface: forms/DemoStudioPanel.ui.
#pragma once

#include <QWidget>

#include <functional>
#include <memory>

class DemoController;
class PresentationEditor;
namespace Ui {
class DemoStudioPanel;
}

class DemoStudioPanel : public QWidget {
    Q_OBJECT
public:
    explicit DemoStudioPanel(QWidget* parent = nullptr);
    ~DemoStudioPanel() override;

    void setController(DemoController* controller);
    // Asked before a demonstration replaces the open project (unsaved changes).
    void setConfirmation(std::function<bool()> confirm) { confirm_ = std::move(confirm); }
    void setPresenterSwitch(std::function<void(bool)> presenter) { presenter_ = std::move(presenter); }

    void refresh();
    QStringList profileIds() const;
    bool selectProfile(const QString& id);
    QString selectedProfile() const;
    QString profileText() const;
    int stepRows() const;
    QString stepText(int row) const;
    QString statusText() const;
    bool run(bool attended, bool presenter);
    // The demonstration standard (RES-DEMO-013..016): the pace of narrated steps (0 step by step,
    // 1 follow the narration, 2 presenter pauses only), voice, recording, and tours.
    void setPace(int pace);
    int pace() const;
    void setVoice(bool on);
    void setRecording(bool on);
    QStringList tourIds() const;
    bool selectTour(const QString& id);
    bool runTour(bool attended, bool presenter);
    // Recording quality (RES-DEMO-020): the recording profile of a recorded run ("" : the window as it
    // is), the presentation package, and the recording's diagnostics as the panel shows them.
    bool selectRecordingProfile(const QString& id);
    QString recordingProfile() const;
    void setPackage(bool on);
    QString recordingStatusText() const;
    // The run's explicit state as the panel shows it (RES-DEMO-023), e.g. "State: running (unattended)".
    QString stateText() const;
    // Camera bookmarks (RES-DEMO-024): the ones offered, moving the viewport to one (eased over two
    // seconds), and saving the viewport's camera as the user's own under a name.
    QStringList bookmarkIds() const;
    bool goToBookmark(const QString& id);
    bool saveBookmark(const QString& name);
    // Demonstration packages (RES-DEMO-030): the selected demonstration exported into `folder` (the
    // user's own files and data that may not be passed on only with `includePrivate` and the
    // authorization), and a package imported into the user's demonstrations. The status line says
    // what was written or imported, what was left out, or why it failed.
    bool exportPackage(const QString& folder, bool includePrivate = false, const QString& authorization = QString());
    bool importPackage(const QString& folder, bool replace = false);
    // The authoring workspace (RES-DEMO-028; the presentation editor of RES-DEMO-025) of the selected
    // demonstration, opened (created once).
    PresentationEditor* openTimeline();
    // The selected demonstration checked before a run (RES-DEMO-028), with the recording options chosen
    // here: the summary is shown in the status line and returned. A run with errors is not started.
    QString check();
    PresentationEditor* presentationEditor() const { return editor_; }

private:
    void showProfile();
    void updateButtons();
    void markStep(int index, const QString& state);
    void applyOptions();
    void updateRecordingStatus();
    void summarizeRecording();
    void setRecordingLine(const QString& text);
    void applyExportDefaults();  // the selected profile's export configuration (RES-DEMO-022)
    void refreshBookmarks();
    void refreshRecordingProfiles();

    std::unique_ptr<Ui::DemoStudioPanel> ui_;
    DemoController* controller_ = nullptr;
    std::function<bool()> confirm_;
    std::function<void(bool)> presenter_;
    bool profileApplied_ = false;  // the controller has a profile from this panel
    PresentationEditor* editor_ = nullptr;
    QString recordingText_;        // the recording's line, whole
};
