// Demo Studio's engine (RES-DEMO-001..010, ADR-000215). It runs a
// demonstration sequence step by step with the application's own commands
// (open a project, show a panel, select an object, set the camera, run a
// simulation through its panel, apply a workflow action, run Python, open a
// help topic, capture a screenshot, pause for narration) and waits for the
// application's events, never for a fixed time: a run step waits for the jobs
// it started to finish, a Python step for the worker's reply, a narration
// pause for the presenter. A failed simulation fails its step (the previous
// result is never shown as if it were new). Every run is recorded in a
// manifest (resonant.demo-run).
//
// Demonstration infrastructure only: no physics here, and no result that the
// application did not calculate in the step.
#pragma once

#include "demo/Demo.h"
#include "demo/DemoComponents.h"
#include "demo/DemoValidation.h"
#include "demo/VisualizationChoreography.h"
#include "demo/Narration.h"
#include "demo/Package.h"
#include "demo/Recording.h"
#include "demo/RunState.h"
#include "foundation/Id.h"

#include <QImage>
#include <QObject>
#include <QSet>
#include <QString>
#include <QSize>
#include <QTimer>

#include <chrono>
#include <map>
#include <memory>
#include <optional>

namespace resonant::fdtd {
struct FocusResult;
}

class AccountingPanel;
class CameraDirector;
class LayerAnimator;
class SimulationAnimator;
class MainWindow;
class TransitionOverlay;
class NarrationVoice;
class QProcess;

class DemoController : public QObject {
    Q_OBJECT
public:
    explicit DemoController(MainWindow& window, QObject* parent = nullptr);
    ~DemoController() override;

    QString resourceRoot() const { return root_; }
    void setResourceRoot(const QString& root);
    const resonant::demo::DemoLibrary& library() const { return library_; }
    void reloadLibrary();
    // --- Demonstration packages (RES-DEMO-030, REQ-CHAT-20261128-046) --------------------------
    // The user's demonstrations folder: each imported package in a folder of its own, loaded with the
    // application's demonstrations (default: "demonstrations" in the user's data folder). Setting it
    // reloads the library.
    QString userDemonstrationsDirectory() const { return userDemonstrations_; }
    static QString defaultUserDemonstrationsDirectory();
    void setUserDemonstrationsDirectory(const QString& folder);
    // What a package of the demonstration would hold, before anything is written (the files that need
    // the user's authorization are among them).
    resonant::Result<resonant::demo::PackagePlan> planPackage(const QString& id, bool includePrivate = false,
                                                             const QString& authorization = QString()) const;
    // Exports the demonstration as a package into `folder` (new or empty): its definition, the
    // projects it opens, its datasets, camera bookmarks, narration, sounds, notes, README.md and the
    // asset manifest. The user's own files and datasets marked not redistributable are left out
    // unless `includePrivate`, with `authorization` saying who authorized it. Returns the manifest.
    resonant::Result<nlohmann::json> exportPackage(const QString& id, const QString& folder, bool includePrivate = false,
                                                   const QString& authorization = QString());
    // Checks a package and imports it into the user's demonstrations folder (only the files its
    // manifest lists); the library is reloaded. Returns the demonstration's id.
    resonant::Result<QString> importPackage(const QString& folder, bool replace = false);
    // Screenshots and the run manifest go here (default: the user's data directory).
    QString outputDirectory() const { return outputDirectory_; }
    void setOutputDirectory(const QString& directory) { outputDirectory_ = directory; }

    // attended: narration pauses wait for next(); unattended runs pass them.
    bool startProfile(const QString& id, bool attended = false);
    bool start(const resonant::demo::DemoSequence& sequence, const resonant::demo::DemoProfile* profile = nullptr, bool attended = false);
    void next();
    void pause();   // stops after the running step
    void resume();
    void stop();    // cancels: the running step's jobs are cancelled, the run is recorded as cancelled
    bool restart();

    bool isRunning() const { return running_; }
    bool isPaused() const { return paused_; }
    // The run's explicit state (RES-DEMO-023): derived from what the engine is doing at defined
    // points; every change is recorded with its time in the manifest's `states`.
    resonant::demo::DemoState state() const { return state_; }
    bool isWaitingForPresenter() const { return wait_ == Wait::Presenter; }
    int currentStep() const { return index_; }
    int stepCount() const { return static_cast<int>(sequence_.steps.size()); }
    const resonant::demo::DemoSequence& sequence() const { return sequence_; }
    const resonant::demo::DemoProfile* profile() const { return profile_ ? &*profile_ : nullptr; }
    const resonant::demo::DemoRun& lastRun() const { return run_; }
    QString manifestPath() const { return manifestPath_; }
    bool exportManifest(const QString& path) const;
    // Frames of the window at a fixed rate during the next runs (0: none), into <run>/frames
    // with frames.json tying each frame to its time and step (REQ-CHAT-20261128-011).
    void setFrameRate(double framesPerSecond) { frameRate_ = framesPerSecond; }
    double frameRate() const { return frameRate_; }
    // The clock the frames of the next runs follow (RES-DEMO-019). Wall (the default): a timer takes
    // them at the rate, each stamped with the time it was taken. Frames: the frame scheduler - frame
    // k is at k / rate on the run's clock, the next one is taken only when the previous one is saved,
    // calculations take no time on that clock, holds and animations are counted in frames and the
    // narration is not played aloud (it is in the video's sound track): the same configuration gives
    // the same frames, on any machine, however slowly it renders them.
    void setClock(resonant::demo::RecordingClock clock) { clock_ = clock; }
    resonant::demo::RecordingClock clock() const { return clock_; }
    // The frames captured so far in this run and the time on the run's clock.
    int framesCaptured() const { return static_cast<int>(frameIndex_.size()); }
    double runSeconds() const;
    // The caption the running step shows (with its provenance), empty between steps.
    QString currentCaption() const { return caption_; }

    // --- The demonstration standard (RES-DEMO-013..016, ADR-000246) ---------------------------
    // What sets the pace of a narrated step. None: as before. WaitForNext: in an attended run
    // every narrated step waits for next(). FollowNarration: every narrated step holds for the
    // duration of its narration (the clip, or a reading time), attended or not.
    enum class Pacing { None, WaitForNext, FollowNarration };
    void setPacing(Pacing pacing) { pacing_ = pacing; }
    Pacing pacing() const { return pacing_; }
    // Voice for the next runs: each narration's clip comes from the step's recording, else the
    // synthesizer, else there is none (stated in the manifest). A live run speaks the clips.
    void setVoice(bool on) { voice_ = on; }
    bool voice() const { return voice_; }
    resonant::demo::VoiceTools voiceTools() const;
    void setVoiceTools(const resonant::demo::VoiceTools& tools);
    // Where the lines a configured voice engine has spoken are kept (by engine and text), so a
    // line is synthesized once: the user's cache folder, or RESONANT_NARRATION_CACHE.
    QString narrationCache() const { return narrationCache_; }
    void setNarrationCache(const QString& folder) { narrationCache_ = folder; }
    // A video of the next runs, assembled from the frames and the narration clips by ffmpeg
    // before the run is reported finished (frames at 30 per second when no rate is set).
    void setVideo(bool on) { video_ = on; }
    bool video() const { return video_; }
    QString videoPath() const { return videoPath_; }
    // What a recording shows (RES-DEMO-018). Workspace: the whole window as the user has it.
    // Presentation: the clean layout - the viewport, the narration, callouts and only the panels
    // a step shows; menus, toolbars, other panels and the presenter bar are hidden for the run
    // and restored after it.
    enum class Composition { Workspace, Presentation };
    void setComposition(Composition composition) { composition_ = composition; }
    Composition composition() const { return composition_; }
    QString runDirectory() const { return runDirectory_; }
    // Recording quality (RES-DEMO-020). The encoder: H.264's quality factor or a bitrate, the effort,
    // the sound's bitrate. A recording profile sets at once the rate, the clock, the composition, the
    // encoder, the volume's rendering quality and the picture's size (the window is made that size for
    // a recording and given back afterwards); later setters change single settings. Null: the
    // defaults again. The viewport's antialiasing is fixed when the window opens (--recording-profile
    // or --demo-antialiasing set it); a run states the one it had.
    void setEncoding(const resonant::demo::EncoderSettings& encoding) { encoding_ = encoding; }
    const resonant::demo::EncoderSettings& encoding() const { return encoding_; }
    void setRecordingProfile(const resonant::demo::RecordingProfile* profile);
    const resonant::demo::RecordingProfile* recordingProfile() const { return recordingProfile_ ? &*recordingProfile_ : nullptr; }
    void setRecordingSize(QSize size) { recordingSize_ = size; }  // invalid: the window as it is
    // The volume rendering's samples along a ray: "standard" (as on screen) or "high".
    void setRenderQuality(const std::string& quality);
    const std::string& renderQuality() const { return renderQuality_; }
    QSize recordingSize() const { return recordingSize_; }
    // A presentation package of the next completed runs, in <run folder>/package: the video, the
    // subtitles, a thumbnail, the run and presentation manifests, the results, the screenshots and
    // exports, the presenter notes and how to make the recording again - copies, so it needs neither
    // the run folder nor this session.
    void setPackage(bool on) { package_ = on; }
    bool package() const { return package_; }
    QString packagePath() const { return packagePath_; }
    // What a recording is doing (recordingProgress()), for Demo Studio and the command line.
    struct RecordingStatus {
        bool recording = false, encoding = false;
        int frame = 0;                    // frames taken
        int targetFrames = 0;             // about how many the run takes (from its narration and animations)
        double recordingSeconds = 0.0;    // since the run began, on the wall clock
        double pictureSeconds = 0.0;      // the time of the last frame, on the run's clock
        double simulationSeconds = -1.0;  // the simulated time shown (the wave experiment); -1: none
        double renderMilliseconds = 0.0;  // drawing and saving the last frame
        double encodedFraction = 0.0;     // of the video, while it is encoded
        qint64 outputBytes = 0;           // the frames so far, then the video
        QStringList errors;
    };
    const RecordingStatus& recordingStatus() const { return status_; }
    // The command line that makes a run like the last one again (its reproduction instructions).
    QString commandLine() const;
    // The narration on screen (empty: none) and its provenance.
    QString currentNarration() const { return narration_; }
    // Back: shows the previous narrated step again. Its view actions run again; a calculation
    // is not repeated and nothing is un-computed. Possible while a step waits or the run is paused.
    bool canGoBack() const;
    void back();
    bool isHolding() const { return wait_ == Wait::Narration; }
    bool isAssembling() const { return wait_ == Wait::Video || tourJoin_ != nullptr; }
    // A tour: its demonstrations one after the other, each an ordinary run (with its manifest
    // and, when recording, its video) in the tour's folder; tourFinished ends it.
    bool startTour(const QString& id, bool attended = false);
    bool tourActive() const { return tourActive_; }
    QString tourManifestPath() const { return tourManifestPath_; }
    const nlohmann::json& lastTour() const { return tourRecord_; }

    // Where a project path of a step resolves (relative to the resource root).
    QString resolve(const QString& path) const;

    // --- Camera choreography (RES-DEMO-024, ADR-000305) ----------------------------------------
    // The bookmarks a camera step can name: the bundled ones (demos/cameras/bookmarks.json), the
    // user's, then the running sequence's own (a later one replaces an earlier one of the same id).
    std::vector<resonant::demo::CameraBookmark> cameraBookmarks() const;
    // The user's bookmarks (default: camera-bookmarks.json in the user's data folder).
    QString userBookmarkFile() const { return userBookmarkFile_; }
    void setUserBookmarkFile(const QString& file);
    // Saves the viewport's camera as a bookmark of the user's (replacing one of the same id).
    bool saveCameraBookmark(const QString& id, const QString& name, QString* error = nullptr);
    // Moves the viewport to a bookmark over `seconds` (0: at once, a cut), outside a run, eased and
    // held by the camera's safety like a step. False with the reason when it cannot.
    bool goToBookmark(const QString& id, double seconds, QString* error = nullptr);
    // What a camera shot is planned against now: the visible objects with their surfaces, the
    // selection and the field the viewport shows.
    std::shared_ptr<const resonant::demo::CameraScene> cameraScene() const;
    CameraDirector& cameraDirector() { return *camera_; }

    // --- Presentation sequences (RES-DEMO-025, REQ-CHAT-20261128-037) ---------------------------
    // Looping: a run that completes starts again from the beginning until Stop (or looping is off).
    void setLooping(bool on) { looping_ = on; }
    bool isLooping() const { return looping_; }
    // Shows an earlier step again, as Back does for the previous narrated one (its view actions run
    // again; nothing is calculated again). Possible while a step waits or the run is paused.
    bool seekStep(int index);
    // How long the running step has been shown, on the run's clock.
    double stepElapsedSeconds() const;
    // The scene transition of a step (a dissolve or a fade of the picture only).
    TransitionOverlay& transitionOverlay() { return *transition_; }
    // --- Visualization choreography (RES-DEMO-026, REQ-CHAT-20261128-038) ------------------------
    // The layer transitions of `layers` animate and spotlight steps (created with the first one).
    LayerAnimator& layerAnimator();
    // --- Scientific animation (RES-DEMO-027, REQ-CHAT-20261128-039) --------------------------------
    // The player of `playback` steps: transient, frequency-domain and modal animation on one simulation
    // clock that every view follows (created with the first one).
    SimulationAnimator& simulationAnimator();
    // --- Demonstration authoring and validation (RES-DEMO-028, REQ-CHAT-20261128-044) ---------------
    // What this installation and this machine provide to a demonstration (engines, Python, workflows,
    // projects, bookmarks, the recording and the output folder of the next run), and a demonstration
    // checked against it. startProfile() refuses a demonstration with errors, naming them in the log;
    // start() records the report in the run manifest (`validation`) and leaves refusing to its caller.
    // `demoRoot`: an imported demonstration's folder, where its files are read (RES-DEMO-030); empty: the resources.
    resonant::demo::ValidationEnvironment validationEnvironment(const QString& demoRoot = QString()) const;
    resonant::demo::ValidationReport validate(const resonant::demo::DemoSequence& sequence, const resonant::demo::DemoProfile* profile) const;
    const resonant::demo::ValidationReport& lastValidation() const { return validation_; }
    // The viewport's camera now, and the viewport moved to a camera at once (camera keys being authored).
    resonant::demo::CameraState viewportCamera() const;
    void showCamera(const resonant::demo::CameraState& camera);
    // The visualization workspace's layers now (as resonant.vis-layers writes them): a visualization state.
    nlohmann::json workspaceLayers() const;
    // --- Reusable components (RES-DEMO-029, REQ-CHAT-20261128-045) ----------------------------------
    // The bundled components (demos/components) and the user's (default: components/ in the user's data
    // folder; a user's component replaces a bundled one of its id), loaded with the library. Their recording
    // profiles are offered with the built-in ones. start() runs a sequence that uses components as the steps
    // they become (and refuses one it cannot expand); the run's reproduction record lists every use.
    const resonant::demo::ComponentLibrary& components() const { return components_; }
    // The library a demonstration's uses resolve to: for one imported as a package, its package's own
    // components after the bundled and the user's (REQ-CHAT-20261204-005); for any other, components().
    const resonant::demo::ComponentLibrary& componentsOf(const std::string& demoId) const;
    QString userComponentFolder() const { return userComponentFolder_; }
    void setUserComponentFolder(const QString& folder);
    // Writes a component into the user's folder (replacing one of its id) and reloads the components.
    bool saveComponent(const resonant::demo::DemoComponent& component, QString* error = nullptr);

signals:
    void runStarted();
    void stepStarted(int index);
    void stepFinished(int index, bool ok, const QString& message);
    void waitingForPresenter(int index, const QString& text);
    void runFinished(const QString& status, const QString& message);
    void stateChanged();
    void libraryReloaded();
    void narrationChanged(int index, const QString& text, const QString& provenance);
    void tourFinished(const QString& status, const QString& message);
    // A frame was saved (its index in frames/frames.json and its time on the run's clock).
    void frameCaptured(int index, double seconds);
    // The recording's status changed (a frame, the encoder's progress, an error).
    void recordingProgress();

private:
    enum class Wait { None, Jobs, Python, Presenter, Narration, Video, Animation, Condition };
    struct StepVoice {
        QString text;
        resonant::demo::VoiceSource source = resonant::demo::VoiceSource::None;
        QString file;    // in the run folder (relative)
        double seconds = 0.0;
        QString reason;
        QString engine;  // which engine synthesized it
        bool cached = false;
    };
    struct Pending {
        QString text;
        nlohmann::json result;
    };
    void prepareNarration();
    void showNarration(int index);
    void hideNarration();
    void updateOverlay();
    bool hasNarration(int index) const;
    int previousNarrated(int index) const;
    void replayStep();
    void recordStep(bool ok, const QString& message, nlohmann::json result);
    void completeStep(bool ok, const QString& message, nlohmann::json result);
    void endHold();
    double holdSeconds(int index) const;
    void writeCaptions();
    void concludeRun();
    bool beginVideo();
    void videoFinished(int exitCode, bool crashed, const QString& errors);
    void advanceTour();
    void finishTour(const QString& status, const QString& message);
    void concludeTour(const QString& status, const QString& message);
    void scheduleStep();
    void runStep();
    void finishStep(bool ok, const QString& message, nlohmann::json result = nlohmann::json::object());
    void finishRun(const QString& status, const QString& message);
    void clearWait();
    void startJobWait(size_t jobsBefore, const std::function<nlohmann::json()>& collect, const std::function<QString()>& failureText);
    void checkJobs();

    resonant::Status doOpenProject(const nlohmann::json& p, nlohmann::json& result);
    resonant::Status doWorkspace(const nlohmann::json& p);
    resonant::Status doSelect(const nlohmann::json& p);
    resonant::Status doCamera(const nlohmann::json& p);
    // A camera step that is a shot (RES-DEMO-024): planned, checked for safety, then played by the
    // camera director (frame by frame on the frame clock). False with `error` when it cannot start.
    bool beginCamera(const nlohmann::json& p, const resonant::demo::DemoStep& step, QString& error);
    resonant::Result<resonant::demo::CameraShot> planShot(const nlohmann::json& p) const;
    void loadUserBookmarks();
    resonant::Status doVisualization(const nlohmann::json& p);
    resonant::Status doShow(const nlohmann::json& p);
    resonant::Result<nlohmann::json> runHarvester(const std::string& what, const nlohmann::json& p);
    resonant::Result<nlohmann::json> runMatter(const std::string& what, const nlohmann::json& p);  // Demo K (REQ-CHAT-20261128-050)
    resonant::Result<nlohmann::json> runLaboratory(const std::string& what, const nlohmann::json& p);  // Demo L (REQ-CHAT-20261128-051)
    resonant::Result<nlohmann::json> runAccounting(const std::string& what, const nlohmann::json& p);  // Demo M (REQ-CHAT-20261128-052)
    nlohmann::json accountingOutcome(AccountingPanel& panel, const nlohmann::json& p, QString& problem);
    // The engineered structures' steps (REQ-CHAT-20261128-049, Demo J): the Functional Structures panel's analysis and
    // sweep, a focusing experiment whose datasets go into the visualization workspace, and the comparison of those runs.
    bool beginStructureStep(const std::string& what, const nlohmann::json& p, QString& error);
    resonant::Result<nlohmann::json> compareFocusing(const nlohmann::json& p);
    resonant::Status doCapture(const nlohmann::json& p, const resonant::demo::DemoStep& step, nlohmann::json& result);
    resonant::Status doProjectAction(const nlohmann::json& p, nlohmann::json& result);
    resonant::Status doPromote(const nlohmann::json& p, nlohmann::json& result);
    resonant::Status doExperimentData(const nlohmann::json& p, nlohmann::json& result);
    resonant::Status doExport(const nlohmann::json& p, const resonant::demo::DemoStep& step, nlohmann::json& result);
    void captureFrame(bool final = false);
    // The callouts, and the narration above them, back on top of a panel a step has just brought forward, so that a
    // window-wide title covers the docks too (REQ-CHAT-20261206-009).
    void keepOverlaysOnTop();
    void finishFrames();
    // The frame scheduler (RES-DEMO-019): whether the frames follow the frame clock in this run, the
    // scheduler's tick, the holds it counts in frames, and what a run depends on.
    bool frameClocked() const { return clock_ == resonant::demo::RecordingClock::Frames && frameRate_ > 0.0; }
    void frameTick();
    void nextAfterFrame();
    void startHold(double seconds);
    void stopHold();
    double clockAt(std::chrono::steady_clock::time_point t) const;
    nlohmann::json cameraPose() const;
    void noteKeyframes(const resonant::demo::DemoStep& step);
    void writeReproduction();
    // Recording quality, diagnostics, the checked video and the package (RES-DEMO-020).
    int estimateFrames() const;
    void noteRecordingError(const QString& text);
    void recordRecording();
    void validateVideo(const QString& file);
    void writePackage();
    bool beginRun(const nlohmann::json& p, QString& error);
    bool beginWorkflow(const nlohmann::json& p, QString& error);
    bool beginPython(const nlohmann::json& p, QString& error);
    resonant::Status checkExpect(const nlohmann::json& expect, nlohmann::json& result);
    // The `animate` action: the project's wave experiment (WaveAnimationController). False with `error` when it could not start.
    bool beginAnimate(const nlohmann::json& p, const resonant::demo::DemoStep& step, QString& error);
    // The `bell` action: the project's Electric Bell (BellPresentationController). False with `error` when it could not start.
    bool beginBell(const nlohmann::json& p, const resonant::demo::DemoStep& step, QString& error);
    // The `pendulum` action: the project's Resonant Pendulum (PendulumPresentationController, REQ-CHAT-20261128-053).
    bool beginPendulum(const nlohmann::json& p, const resonant::demo::DemoStep& step, QString& error);
    // Demo W's `fabricator` action (REQ-CHAT-20261130-019): the Matter Fabricator Studio's runs, prepared in the
    // background and shown and played through the Studio (FabricatorPresentationController).
    bool beginFabricator(const nlohmann::json& p, const resonant::demo::DemoStep& step, QString& error);

    MainWindow& window_;
    CameraDirector* camera_ = nullptr;
    std::vector<resonant::demo::CameraBookmark> userBookmarks_;
    QString userBookmarkFile_;
    std::map<int, resonant::demo::CameraState> shotEnds_;  // where each camera shot of the run ended (Back shows it again)
    QString root_;
    // The user's demonstrations folder, and the folder of the running demonstration when it is an
    // imported one (its paths resolve there first, then in the resources; RES-DEMO-030).
    QString userDemonstrations_;
    QString demoRoot_, nextDemoRoot_;
    QString outputDirectory_;
    resonant::demo::DemoLibrary library_;
    resonant::demo::DemoSequence sequence_;
    std::optional<resonant::demo::DemoProfile> profile_;
    resonant::demo::DemoRun run_;
    QString manifestPath_;
    QString runDirectory_;
    bool running_ = false;
    bool paused_ = false;
    // The explicit state (RES-DEMO-023).
    resonant::demo::DemoState state_ = resonant::demo::DemoState::NotStarted;
    bool started_ = false;       // a run was started (the state is no longer not-started)
    bool initializing_ = false;  // between start() and the first step being scheduled
    bool recordingRun_ = false;  // the run records frames or a video
    std::chrono::steady_clock::time_point stateClock_;
    resonant::demo::DemoState derivedState() const;
    void publishState();
    // The profile's initial view (RES-DEMO-022), applied once per run.
    bool initialViewApplied_ = false;
    resonant::Status applyInitialView();
    // An unattended run's time budget (RES-DEMO-022) and what a failure leaves (RES-DEMO-023).
    QTimer budget_;
    bool budgetExpired_ = false;
    bool presenterByRun_ = false;  // presenter mode was switched on by a `presenter` step of this run
    QStringList continuedAfter_;   // steps that failed and were allowed to let the run go on
    std::map<std::string, nlohmann::json> focusRuns_;  // this run's focusing experiments by name (metamaterial.focus)
    std::map<std::string, std::shared_ptr<const resonant::fdtd::FocusResult>> focusResults_;  // their fields (metamaterial.difference)
    void evaluateVerification(QString& status, QString& message);
    void preserveFailure(const QString& message);
    void restoreSafeState();
    bool beginWaitIdle(const nlohmann::json& p, QString& error);
    resonant::Status doVerify(const nlohmann::json& p, nlohmann::json& result);
    resonant::Status doMarker(const nlohmann::json& p, const resonant::demo::DemoStep& step, nlohmann::json& result);
    resonant::Result<nlohmann::json> verificationSource(const resonant::demo::VerificationCriterion& c) const;
    std::chrono::system_clock::time_point runStartedWall_;  // for the log entries a failure preserves
    bool attended_ = false;
    bool stopRequested_ = false;
    int index_ = -1;
    Wait wait_ = Wait::None;
    std::chrono::steady_clock::time_point stepStart_;
    QTimer timeout_;
    QList<QMetaObject::Connection> connections_;
    QSet<resonant::Id> jobs_;
    QString jobFailure_;
    bool needSignal_ = false;   // the run's controller must also report completion
    bool signalSeen_ = false;
    std::function<nlohmann::json()> collect_;
    std::function<QString()> failureText_;
    int pythonRequest_ = 0;
    size_t consoleMark_ = 0;
    double frameRate_ = 0.0;
    QTimer frameTimer_;
    resonant::demo::RecordingClock clock_ = resonant::demo::RecordingClock::Wall;
    resonant::demo::FrameClock frameClock_;
    QTimer frameTick_;               // the frame scheduler's
    double stepStartSeconds_ = 0.0;  // when the running step began, on the run's clock
    long long stepFirstFrame_ = 0;   // the frame clock when it began: a step is in at least one frame
    bool owesFrame_ = false;         // the step is done and its frame is still to be taken
    double holdUntil_ = -1.0;        // a hold counted in frames ends here (frame clock)
    QSet<QString> resultsBefore_;    // the results that existed when the run began (their solvers are not the run's)
    nlohmann::json keyframes_ = nlohmann::json::array();      // the camera after each step that moved it
    nlohmann::json visualization_ = nlohmann::json::array();  // the visualization settings each step made
    nlohmann::json datasets_ = nlohmann::json::array();       // the files the run read
    resonant::demo::EncoderSettings encoding_;
    std::optional<resonant::demo::RecordingProfile> recordingProfile_;
    QSize recordingSize_;     // the window's size for a recording (a profile's); invalid: as it is
    QSize restoreSize_;       // the size a recording took the window from
    std::string renderQuality_ = "standard";
    bool package_ = false;
    QString packagePath_;
    RecordingStatus status_;
    resonant::demo::EncoderProgress progress_;
    std::string progressPending_;
    double renderMsTotal_ = 0.0, renderMsMax_ = 0.0;
    std::chrono::steady_clock::time_point encodeStart_;
    std::chrono::steady_clock::time_point runStart_;
    nlohmann::json frameIndex_ = nlohmann::json::array();
    QSize frameSize_;  // every frame has the window's size at the start of the run
    QString caption_;

    Pacing pacing_ = Pacing::None;
    Composition composition_ = Composition::Workspace;
    bool compositionApplied_ = false;  // this run switched the clean layout on (and switches it off)
    QString showAnnotations(int index);  // empty, or why an annotation cannot be shown
    // The step's own pace after its action (RES-DEMO-025): a condition or the calculations, then the
    // least time it is shown (its fixed pace, its transition, its timed annotations, its narration
    // when the narration sets the pace), then the presenter.
    void advancePace();
    double leastSeconds(int index) const;
    void waitFor(std::function<bool()> holds, const QString& what);
    bool goBackTo(int target, const char* action);
    // The `layers` operations of the visualization choreography: animate, spotlight, sync, compare,
    // ensemble. False with `error` when the step cannot start (it then fails).
    bool beginLayers(const nlohmann::json& p, const resonant::demo::DemoStep& step, QString& error);
    void showLayersAgain(const nlohmann::json& p);  // Back: where the operation ended, at once
    LayerAnimator* layers_ = nullptr;
    // A `playback` step (RES-DEMO-027): planned against what the application shows, then played on one
    // clock; it ends the step when it has played. False with `error` when it cannot start.
    bool beginPlayback(const nlohmann::json& p, const resonant::demo::DemoStep& step, QString& error);
    SimulationAnimator* playback_ = nullptr;
    // What a spotlight dimmed, by layer, to restore when it is switched off.
    std::vector<resonant::visualization::Layer> spotlightSaved_;
    int paceStage_ = 0;
    std::function<bool()> condition_;
    QString conditionText_;
    QTimer conditionPoll_;
    QTimer annotationClock_;  // timed annotations on the wall clock
    bool looping_ = false;
    TransitionOverlay* transition_ = nullptr;
    QImage transitionBefore_;
    void playComputedSounds(const nlohmann::json& sounds);
    bool voice_ = false;
    bool video_ = false;
    bool frameRateFromVideo_ = false;
    int scheduleToken_ = 0;
    NarrationVoice* voicePlayer_ = nullptr;
    NarrationVoice* soundPlayer_ = nullptr;  // a step's computed sounds in a live walk-through
    std::vector<StepVoice> voices_;  // one per step of the running sequence
    std::vector<nlohmann::json> sounds_;  // per step: its other sounds, copied into the run folder
    int voiceToken_ = 0;                  // a delayed narration speaks only if its step is still the one shown
    std::vector<resonant::demo::Subtitle> tourCues_;
    double tourSeconds_ = 0.0;            // the length of the tour's video so far
    QString narration_;
    QString voiceNote_;
    QString narrationCache_;
    QTimer holdTimer_;
    std::optional<Pending> pending_;  // a step whose action is done and whose narration still holds it
    bool replayWait_ = false;         // the wait belongs to a step shown again
    int replayUntil_ = -1;            // steps up to here have run (Back shows them again)
    QProcess* encoder_ = nullptr;
    QString videoPath_;
    nlohmann::json videoPlan_ = nlohmann::json::object();
    // The tour being walked.
    bool tourActive_ = false;
    bool tourAttended_ = false;
    resonant::demo::DemoTour tour_;
    std::vector<resonant::demo::TourStop> tourStops_;
    int tourAt_ = -1;
    QString tourDirectory_, tourSavedOutput_, tourManifestPath_;
    QStringList tourVideos_;
    bool tourVideosHaveAudio_ = true;
    QSize tourFrameSize_;
    nlohmann::json tourRecord_ = nlohmann::json::object();
    nlohmann::json tourInfo_ = nlohmann::json::object();  // the next run's `tour` entry
    QProcess* tourJoin_ = nullptr;
    // The reusable components (RES-DEMO-029) and the running sequence's uses of them.
    resonant::demo::ComponentLibrary components_;
    std::map<std::string, resonant::demo::ComponentLibrary> packageComponents_;  // by imported demonstration id
    QString userComponentFolder_;
    void loadComponentLibrary();
    nlohmann::json componentUses_ = nlohmann::json::array();
    // The demonstration checked before its run (RES-DEMO-028); startProfile hands its report to start().
    resonant::demo::ValidationReport validation_;
    bool validated_ = false;
};
