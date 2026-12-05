// Scientific presentation sequences in the running application (RES-DEMO-025,
// REQ-CHAT-20261128-037): a step held for its fixed duration with its annotations fading in and out
// on the recording's frame clock, and the numbers they show taken from the run; paces that wait for
// the presenter, a condition and the calculations; scene transitions that blend only the picture;
// world annotations that follow the camera; the presentation editor's timeline, edits, playing,
// looping and scrubbing. On the frame clock times are counted in frames; on the wall clock the tests
// check only the order of events, never how long they took.
#include "AcousticController.h"
#include "AcousticsPanel.h"
#include "AnnotationOverlay.h"
#include "CameraDirector.h"
#include "DemoController.h"
#include "DemoStudioPanel.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "PresentationEditor.h"
#include "PythonSession.h"
#include "TimelineView.h"
#include "TransitionOverlay.h"
#include "ViewportWidget.h"
#include "render/Camera.h"

#include <QElapsedTimer>
#include <QFile>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <functional>

using namespace resonant;
using namespace resonant::demo;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
const char* kBeam = "examples/mechanics/a-vibrating-beam.resonant";
const char* kArray = "examples/acoustics/c-focused-planar-array.resonant";

bool waitUntil(const std::function<bool()>& condition, int ms = 120000)
{
    QElapsedTimer t;
    t.start();
    while (!condition()) {
        if (t.elapsed() > ms)
            return false;
        QTest::qWait(10);
    }
    return true;
}

double smooth(double s)
{
    s = std::clamp(s, 0.0, 1.0);
    return s * s * s * (s * (6.0 * s - 15.0) + 10.0);
}

class PresentationTimelineTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1000, 700);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(out_.path());
        demos().setUserBookmarkFile(out_.filePath(QStringLiteral("camera-bookmarks.json")));
        // Played at their written tempo (other tests of this process may speed demonstrations up).
        demos().cameraDirector().setTimeScale(1.0);
        demos().transitionOverlay().setTimeScale(1.0);
    }
    void TearDown() override
    {
        if (!window_)
            return;
        demos().setLooping(false);
        if (demos().isRunning())
            demos().stop();
        waitUntil([&] { return !demos().isRunning(); }, 30000);
        window_->pythonSession().stop();
        window_->close();
        window_.reset();
    }
    DemoController& demos() { return window_->demos(); }
    DemoSequence sequenceOf(const json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "talk"}, {"name", "A talk"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        return s.take();
    }
    // An unattended run to its end; its status.
    QString run(const json& steps)
    {
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        if (!demos().start(sequenceOf(steps)))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() >= 1; }, 240000))
            return QStringLiteral("timed out");
        return finished.front().at(0).toString();
    }
    const StepRun* stepRun(const std::string& id) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == id)
                return &s;
        return nullptr;
    }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

// A fixed pace holds the step for its duration, counted in frames; an annotation shown for a time fades in
// and out at the frames' times; the numerical callout shows the number the run computed, with its unit.
TEST_F(PresentationTimelineTest, AFixedDurationAndTimedAnnotationsAreCountedInFrames)
{
    const double fps = 10.0;
    demos().setFrameRate(fps);
    demos().setClock(RecordingClock::Frames);
    std::vector<std::pair<double, double>> seen;  // the label's time and opacity at each frame of the step
    QString callout;
    QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [&](int, double) {
        if (!demos().isRunning() || demos().currentStep() != 2)
            return;
        AnnotationOverlay& overlay = window_->annotationOverlay();
        seen.emplace_back(overlay.time(), overlay.opacity(1));
        callout = overlay.textOf(0);
    });
    const QString status = run(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
         {{"id", "modal"}, {"action", "run"}, {"params", {{"what", "mechanics.modal"}, {"structure", "ex-me-beam"}}},
          {"caption", {{"text", "Modes calculated in this run"}, {"provenance", "computed"}}}},
         {{"id", "mode"}, {"action", "show"}, {"params", {{"panel", "mechanics"}, {"domain", "mechanics"}, {"result", 0}, {"item", 0}}},
          {"pace", {{"mode", "fixed"}, {"seconds", 1.5}}},
          {"annotations",
           {{{"kind", "value"}, {"text", "f1"}, {"value", {{"step", "modal"}, {"pointer", "/frequenciesHz/0"}}}, {"unit", "Hz"}, {"x", 0.75}, {"y", 0.1}},
            {{"kind", "label"}, {"text", "the tip"}, {"x", 0.5}, {"y", 0.5}, {"at", 0.5}, {"seconds", 0.6}, {"fadeIn", 0.2}, {"fadeOut", 0.2}}}}},
         {{"id", "after"}, {"action", "marker"}, {"params", {{"name", "after the mode"}}}}});
    ASSERT_EQ(status, QStringLiteral("completed")) << demos().lastRun().message;
    // Held for its 1.5 s: fifteen frames (and at most the one its end is shown in).
    EXPECT_GE(seen.size(), 15u);
    EXPECT_LE(seen.size(), 16u);
    bool full = false;
    for (size_t n = 0; n < seen.size(); ++n) {
        const double t = seen[n].first;
        // Frame n of the step shows it (n + 1) / fps seconds in, as the camera and the animations do.
        EXPECT_NEAR(t, (static_cast<double>(n) + 1.0) / fps, 1e-9) << "frame " << n;
        double expected = 0.0;
        if (t >= 0.5 - 1e-12 && t <= 1.1 + 1e-12)
            expected = std::clamp(std::min((t - 0.5) / 0.2, (1.1 - t) / 0.2), 0.0, 1.0);
        EXPECT_NEAR(seen[n].second, expected, 1e-9) << "the label's opacity at " << t << " s";
        full = full || seen[n].second > 0.999;
    }
    EXPECT_TRUE(full) << "the label is shown fully between its fades";
    // The callout showed the first natural frequency as the modal step recorded it, with its unit.
    const json& modes = stepRun("modal")->result["frequenciesHz"];
    ASSERT_TRUE(modes.is_array() && !modes.empty()) << stepRun("modal")->result.dump();
    EXPECT_EQ(callout, QStringLiteral("f1 = ") + QString::number(modes[0].get<double>(), 'g', 3) + QStringLiteral(" Hz"));
    const StepRun* mode = stepRun("mode");
    ASSERT_NE(mode, nullptr);
    EXPECT_NE(std::find(mode->operations.begin(), mode->operations.end(), "wait"), mode->operations.end());
    EXPECT_EQ(window_->annotationOverlay().calloutCount(), 0) << "the annotations go with their step";
}

// Presenter-controlled advancement, wait-for-condition and wait-for-calculation: the run goes on only when
// the presenter presses Next, when the condition holds, and when every calculation has finished.
TEST_F(PresentationTimelineTest, PacesWaitForThePresenterAConditionAndTheCalculations)
{
    QList<int> asked;
    QObject::connect(&demos(), &DemoController::waitingForPresenter, window_.get(), [&](int index, const QString&) {
        asked.append(index);
        QTimer::singleShot(0, window_.get(), [this] { demos().next(); });
    });
    QList<int> finished;
    bool idleWhenDone = false;
    QObject::connect(&demos(), &DemoController::stepFinished, window_.get(), [&](int index, bool, const QString&) {
        finished.append(index);
        if (index == 3)
            idleWhenDone = !window_->controller().jobs().hasUnfinishedJobs();
    });
    size_t fieldsBefore = 0;
    QObject::connect(&demos(), &DemoController::stepStarted, window_.get(), [&](int index) {
        if (index != 3)
            return;
        // A calculation the step did not start, running while the step is shown.
        fieldsBefore = window_->acoustics().results().size();
        window_->acousticsPanel().selectRegion(Id("ex-c-region"));
        ASSERT_TRUE(window_->acousticsPanel().runSimulation());
    });
    QSignalSpy done(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kArray}}}},
                                          {{"id", "ask"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"pace", "presenter"}},
                                          {{"id", "until"}, {"action", "workspace"}, {"params", {{"panel", "properties"}}},
                                           {"pace", {{"mode", "condition"}, {"until", {{"object", "Probe P"}}}}}},
                                          {{"id", "calc"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"pace", "calculation"}},
                                          {{"id", "end"}, {"action", "marker"}, {"params", {{"name", "the end"}}}}}),
                             nullptr, true));
    // The presenter was asked at "ask" and went on.
    ASSERT_TRUE(waitUntil([&] { return demos().currentStep() == 2; }, 60000));
    EXPECT_EQ(asked, (QList<int>{1}));
    // "until" waits for its condition: nothing can make it hold but the project.
    QTest::qWait(300);
    EXPECT_FALSE(finished.contains(2)) << "the condition does not hold yet";
    EXPECT_TRUE(demos().isRunning());
    const auto box = window_->controller().createPrimitive(QStringLiteral("box"));
    ASSERT_TRUE(box.ok()) << box.message();
    ASSERT_TRUE(window_->controller().renameObject(box.value(), QStringLiteral("Probe P")).ok());
    // Then "calc" waits for the field calculation started while it was shown.
    ASSERT_TRUE(waitUntil([&] { return done.count() == 1; }, 180000));
    EXPECT_EQ(done.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_TRUE(idleWhenDone) << "the step went on before the calculation finished";
    EXPECT_GT(window_->acoustics().results().size(), fieldsBefore);
    EXPECT_EQ(finished, (QList<int>{0, 1, 2, 3, 4}));
    // A condition that never holds fails its step at its time limit, with what it waited for.
    const QString limited = run({{{"id", "never"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"timeoutSeconds", 0.3},
                                  {"pace", {{"mode", "condition"}, {"until", {{"object", "Nowhere"}}}}}}});
    EXPECT_EQ(limited, QStringLiteral("failed"));
    ASSERT_NE(stepRun("never"), nullptr);
    EXPECT_NE(stepRun("never")->message.find("Nowhere"), std::string::npos) << stepRun("never")->message;
}

// A scene transition blends the picture only: the old picture dissolves (or the window fades through a colour)
// frame by frame, and the step's own state is exactly what shows at the end.
TEST_F(PresentationTimelineTest, SceneTransitionsBlendOnlyThePictureFrameByFrame)
{
    const double fps = 10.0;
    demos().setFrameRate(fps);
    demos().setClock(RecordingClock::Frames);
    std::vector<double> dissolve, fade;
    QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [&](int, double) {
        if (!demos().isRunning())
            return;
        if (demos().currentStep() == 2)
            dissolve.push_back(demos().transitionOverlay().cover());
        if (demos().currentStep() == 3)
            fade.push_back(demos().transitionOverlay().cover());
    });
    const QString status = run({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                                {{"id", "front"}, {"action", "camera"}, {"params", {{"bookmark", "front"}, {"transition", "cut"}}}},
                                {{"id", "top"}, {"action", "camera"}, {"params", {{"preset", "top"}}}, {"transition", {{"kind", "dissolve"}, {"seconds", 1.0}}}},
                                {{"id", "dark"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}},
                                 {"transition", {{"kind", "fade"}, {"seconds", 1.0}, {"easing", "linear"}, {"color", "#000000"}}}}});
    ASSERT_EQ(status, QStringLiteral("completed")) << demos().lastRun().message;
    ASSERT_GE(dissolve.size(), 10u);
    for (size_t n = 0; n < 9; ++n)
        EXPECT_NEAR(dissolve[n], 1.0 - smooth((n + 1.0) / fps), 1e-9) << "dissolve frame " << n;
    EXPECT_DOUBLE_EQ(dissolve[9], 0.0) << "over after its second";
    ASSERT_GE(fade.size(), 10u);
    for (size_t n = 0; n < 9; ++n) {
        const double s = (n + 1.0) / fps;
        EXPECT_NEAR(fade[n], s < 0.5 ? 2.0 * s : 1.0 - (2.0 * s - 1.0), 1e-9) << "fade frame " << n;
    }
    // Only the picture was blended: the camera is exactly the preset's, nothing interpolated.
    const render::Camera& camera = window_->viewport().camera();
    EXPECT_DOUBLE_EQ(camera.yaw, -kPi / 2.0);
    EXPECT_DOUBLE_EQ(camera.pitch, 89.0 * kPi / 180.0);
    EXPECT_FALSE(demos().transitionOverlay().active());
}

// World annotations are where the camera shows their object or coordinate, frame after frame of a camera move.
TEST_F(PresentationTimelineTest, WorldAnnotationsFollowTheCamera)
{
    const double fps = 10.0;
    demos().setFrameRate(fps);
    demos().setClock(RecordingClock::Frames);
    struct Seen {
        QPoint label, marker;     // where the overlay draws them
        QPointF centre, tip;      // where the camera shows the beam's centre and the marked coordinate
    };
    std::vector<Seen> frames;
    Vec3 centre = Vec3::Zero();
    const Vec3 tip(0.25, 0.0, 0.0);
    QObject::connect(&demos(), &DemoController::stepStarted, window_.get(), [&](int index) {
        if (index == 2)
            centre = demos().cameraScene()->find("ex-me-beam")->box.center();
    });
    QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [&](int, double) {
        if (!demos().isRunning() || demos().currentStep() != 2)
            return;
        ViewportWidget& v = window_->viewport();
        const QPointF origin(v.mapTo(window_.get(), QPoint(0, 0)));
        QPointF c, m;
        if (v.project(centre, c) && v.project(tip, m))
            frames.push_back({window_->annotationOverlay().calloutPosition(0), window_->annotationOverlay().calloutPosition(2), origin + c, origin + m});
    });
    const QString status = run({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                                {{"id", "overview"}, {"action", "camera"}, {"params", {{"bookmark", "overview"}, {"transition", "cut"}}}},
                                {{"id", "turn"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 60}, {"seconds", 2}, {"around", "ex-me-beam"}}},
                                 {"annotations",
                                  {{{"kind", "label"}, {"text", "the beam"}, {"anchor", "world"}, {"object", "ex-me-beam"}},
                                   {{"kind", "box"}, {"anchor", "world"}, {"object", "ex-me-beam"}},
                                   {{"kind", "marker"}, {"anchor", "world"}, {"point", {tip.x(), tip.y(), tip.z()}}}}}}});
    ASSERT_EQ(status, QStringLiteral("completed")) << demos().lastRun().message;
    ASSERT_GE(frames.size(), 19u);
    for (size_t n = 0; n < frames.size(); ++n) {
        EXPECT_NEAR(frames[n].label.x(), frames[n].centre.x(), 1.0) << "frame " << n;
        EXPECT_NEAR(frames[n].label.y(), frames[n].centre.y(), 1.0) << "frame " << n;
        EXPECT_NEAR(frames[n].marker.x(), frames[n].tip.x(), 1.0) << "frame " << n;
        EXPECT_NEAR(frames[n].marker.y(), frames[n].tip.y(), 1.0) << "frame " << n;
    }
    // The orbit is about the labelled centre, which stays where it is on the screen; the marked coordinate
    // beside it moves across the screen as the camera goes round.
    const Seen& first = frames.front();
    const Seen& last = frames.back();
    EXPECT_LE(std::abs(first.label.x() - last.label.x()) + std::abs(first.label.y() - last.label.y()), 2);
    EXPECT_GT(std::hypot(first.marker.x() - last.marker.x(), first.marker.y() - last.marker.y()), 10.0);
}

// The presentation editor: a demonstration as a timeline, its edits checked, saved as a sequence file, played,
// looped and scrubbed.
TEST_F(PresentationTimelineTest, TheEditorShowsEditsPlaysLoopsAndScrubsAPresentation)
{
    DemoStudioPanel& panel = window_->demoStudioPanel();
    ASSERT_TRUE(panel.selectProfile(QStringLiteral("demo-d-mechanical-resonance")));
    PresentationEditor* editor = panel.openTimeline();
    ASSERT_NE(editor, nullptr);
    const PresentationTimeline& t = editor->timeline();
    ASSERT_EQ(t.steps.size(), 14u);
    EXPECT_GE(t.inLane(TimelineLane::Camera).size(), 2u);      // the opening view and the orbit
    EXPECT_GE(t.inLane(TimelineLane::Simulation).size(), 2u);  // the modal and the harmonic analyses
    EXPECT_GE(t.inLane(TimelineLane::Narration).size(), 4u);
    EXPECT_GT(t.seconds, 6.0);
    // The view draws it: zoom changes its width, a click selects the step at that time.
    TimelineView& view = editor->view();
    const int wide = view.sizeHint().width();
    view.zoomIn();
    EXPECT_GT(view.sizeHint().width(), wide);
    const int orbit = 5;
    ASSERT_EQ(editor->sequence().steps[orbit].id, "orbit-mode1");
    QTest::mouseClick(&view, Qt::LeftButton, {}, QPoint(view.xAt(t.startOf(orbit) + 0.5), view.laneTop(0) + 5));
    EXPECT_EQ(editor->selectedStep(), orbit);
    // Edits: a duration, a transition; refusals say why.
    ASSERT_TRUE(editor->setDuration(8.0)) << editor->statusText().toStdString();
    EXPECT_DOUBLE_EQ(editor->timeline().steps[orbit].seconds, 8.0);
    ASSERT_TRUE(editor->setTransition(QStringLiteral("dissolve"), 1.0));
    EXPECT_EQ(editor->sequence().steps[orbit].transition.kind, "dissolve");
    EXPECT_FALSE(editor->positionAnnotation(0, 1.0, 1.0));
    EXPECT_NE(editor->statusText().indexOf(QStringLiteral("has no annotation")), -1) << editor->statusText().toStdString();
    EXPECT_FALSE(editor->moveSelectedStep(1));
    EXPECT_NE(editor->statusText().indexOf(QStringLiteral("opens its project first")), -1) << editor->statusText().toStdString();
    // Saved as a sequence file, read back the same.
    const QString file = out_.filePath(QStringLiteral("edited.json"));
    ASSERT_TRUE(editor->saveAs(file));
    auto saved = loadSequence(file.toStdString());
    ASSERT_TRUE(saved.ok()) << saved.message();
    EXPECT_EQ(toJson(saved.value()), toJson(editor->sequence()));

    // Looping: the presentation starts again each time it completes.
    editor->loadSequence(sequenceOf({{{"id", "a"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}},
                                     {{"id", "b"}, {"action", "marker"}, {"params", {{"name", "round"}}}}}));
    QSignalSpy rounds(&demos(), &DemoController::runFinished);
    editor->setLoop(true);
    ASSERT_TRUE(editor->play());
    ASSERT_TRUE(waitUntil([&] { return rounds.count() >= 2; }, 60000));
    EXPECT_EQ(rounds.at(0).at(0).toString(), QStringLiteral("completed"));
    EXPECT_EQ(rounds.at(1).at(0).toString(), QStringLiteral("completed"));
    editor->setLoop(false);
    ASSERT_TRUE(waitUntil([&] { return !demos().isRunning(); }, 30000));

    // Scrubbing back while the presenter is awaited shows the earlier step again; nothing is calculated again.
    editor->loadSequence(sequenceOf({{{"id", "first"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"pace", {{"mode", "fixed"}, {"seconds", 0.3}}}},
                                     {{"id", "second"}, {"action", "workspace"}, {"params", {{"panel", "properties"}}}, {"pace", {{"mode", "fixed"}, {"seconds", 0.3}}}},
                                     {{"id", "third"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"pace", "presenter"}}}));
    QSignalSpy asked(&demos(), &DemoController::waitingForPresenter);
    QSignalSpy started(&demos(), &DemoController::stepStarted);
    QSignalSpy ended(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(editor->play());
    ASSERT_TRUE(waitUntil([&] { return asked.count() == 1; }, 60000));
    const int before = started.count();
    editor->scrub(0.1);  // inside the first step
    EXPECT_EQ(editor->selectedStep(), 0);
    ASSERT_TRUE(waitUntil([&] { return started.count() > before; }, 10000));
    EXPECT_EQ(started.at(before).at(0).toInt(), 0) << "the first step is shown again";
    ASSERT_TRUE(waitUntil([&] { return asked.count() >= 2 || ended.count() == 1; }, 60000));
    demos().stop();
    ASSERT_TRUE(waitUntil([&] { return !demos().isRunning(); }, 30000));
    bool sought = false;
    for (const json& n : demos().lastRun().navigation)
        sought = sought || (n.value("action", std::string()) == "seek" && n.value("to", std::string()) == "first");
    EXPECT_TRUE(sought) << demos().lastRun().navigation.dump();
}
