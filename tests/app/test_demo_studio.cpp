// Demo Studio in the real main window (REQ-CHAT-20261126-010, RES-DEMO-*):
// every bundled demonstration runs from a clean application state to
// completion with real results; a run is reproducible; presenter mode hides
// and restores the layout without touching the project; narration pauses wait
// for the presenter; Stop cancels the running simulation; a failing step
// fails the run (never shows an old result); a time limit fails a step;
// captures write the image and its annotated copy. Explicit run states, step
// operations of their own, failure context and recovery, and a profile's initial view,
// numerical checks and time budget (REQ-CHAT-20261128-034/035, RES-DEMO-022/023).
// Each bundled demonstration is a case of its own, made from the catalog
// (REQ-CHAT-20261204-002, RES-DEMO-009).
#include "AcousticController.h"
#include "DemoController.h"
#include "DemoStudioPanel.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "PresenterOverlay.h"
#include "PythonSession.h"
#include "demo/Demo.h"
#include "project/ProjectSerializer.h"

#include <QDockWidget>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMenuBar>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <gtest/gtest.h>

#include <cctype>
#include <cstdlib>
#include <functional>
#include <set>
#include <string>
#include <vector>

using namespace resonant::demo;

namespace {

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

// The bundled demonstrations' ids, from the catalog the application loads (demos/profiles under its
// resource root). Read once, when GoogleTest makes the cases: before the QApplication exists, so
// only the core's loader is used. A demonstration added to the catalog gets its case by itself.
const std::vector<std::string>& bundledDemonstrations()
{
    static const std::vector<std::string> ids = [] {
        const char* root = std::getenv("RESONANT_RESOURCE_ROOT");  // read first, as ResourcePaths does
        std::vector<std::string> out;
        for (const LoadedDemo& d : loadDemoLibrary(root && *root ? root : RESONANT_SOURCE_DIR).demos)
            out.push_back(d.profile.id);
        return out;
    }();
    return ids;
}

// A demonstration's case name: GoogleTest allows letters, digits and '_' only.
std::string caseName(const std::string& id)
{
    std::string out = id;
    for (char& c : out)
        if (!std::isalnum(static_cast<unsigned char>(c)))
            c = '_';
    return out;
}

// Parameterized by a bundled demonstration's id; the other cases ignore the parameter.
class DemoStudioTest : public ::testing::TestWithParam<std::string> {
protected:
    void SetUp() override { fresh(); }
    void TearDown() override { close(); }
    void fresh()
    {
        close();
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(out_.path());
    }
    void close()
    {
        if (!window_)
            return;
        if (demos().isRunning())
            demos().stop();
        waitUntil([&] { return !demos().isRunning(); }, 30000);
        window_->pythonSession().stop();
        window_->close();
        window_.reset();
    }
    DemoController& demos() { return window_->demos(); }
    // Runs a profile unattended; returns the final status.
    QString runProfile(const QString& id)
    {
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        if (!demos().startProfile(id, false))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }, 600000))
            return QStringLiteral("timed out");
        return finished.front().at(0).toString();
    }
    nlohmann::json stepResult(const std::string& step) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == step)
                return s.result;
        return {};
    }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

DemoSequence sequenceOf(const nlohmann::json& steps)
{
    auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "test"}, {"steps", steps}});
    EXPECT_TRUE(s.ok()) << s.message();
    return s.take();
}

}  // namespace

TEST_F(DemoStudioTest, ARunIsReproducibleAndRecordedInItsManifest)
{
    ASSERT_EQ(runProfile(QStringLiteral("demo-b-acoustic-focusing")), QStringLiteral("completed"));
    const nlohmann::json uniform = stepResult("uniform"), focused = stepResult("focused");
    ASSERT_FALSE(uniform.empty());
    EXPECT_NE(uniform["summary"], focused["summary"]) << "focusing must change the calculated field";
    fresh();
    ASSERT_EQ(runProfile(QStringLiteral("demo-b-acoustic-focusing")), QStringLiteral("completed"));
    // The displayed-result label counts runs of this window and the solver time is measured;
    // everything calculated is identical.
    auto calculated = [](nlohmann::json s) {
        nlohmann::json out = nlohmann::json::array();
        for (const auto& line : s["summary"])
            if (line.get<std::string>().rfind("Displayed result", 0) != 0 && line.get<std::string>().rfind("Solver time", 0) != 0)
                out.push_back(line);
        return out;
    };
    EXPECT_EQ(calculated(stepResult("uniform")), calculated(uniform));
    EXPECT_EQ(calculated(stepResult("focused")), calculated(focused));
    QFile manifest(demos().manifestPath());
    ASSERT_TRUE(manifest.open(QIODevice::ReadOnly));
    const auto j = nlohmann::json::parse(manifest.readAll().toStdString());
    EXPECT_EQ(j["profile"], "demo-b-acoustic-focusing");
    EXPECT_EQ(j["status"], "completed");
    EXPECT_EQ(j["project"]["file"], "examples/acoustics/b-linear-array.resonant");
    EXPECT_TRUE(j["simulation"].contains("acoustics") || j["simulation"].is_object());
    EXPECT_FALSE(j["notes"].empty());
}

TEST_F(DemoStudioTest, PresenterModeHidesAndRestoresTheLayoutAndKeepsTheProject)
{
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/acoustics/b-linear-array.resonant")).ok());
    const nlohmann::json project = resonant::serializeProject(window_->controller().project());
    QDockWidget* scene = window_->findChild<QDockWidget*>(QStringLiteral("sceneDock"));
    ASSERT_TRUE(scene->isVisible());
    window_->setPresenterMode(true);
    QTest::qWait(20);
    EXPECT_FALSE(scene->isVisible());
    EXPECT_FALSE(window_->menuBar()->isVisible());
    EXPECT_TRUE(window_->findChild<QDockWidget*>(QStringLiteral("presenterDock"))->isVisible());
    window_->setPresenterMode(false);
    QTest::qWait(20);
    EXPECT_TRUE(scene->isVisible());
    EXPECT_TRUE(window_->menuBar()->isVisible());
    EXPECT_FALSE(window_->findChild<QDockWidget*>(QStringLiteral("presenterDock"))->isVisible());
    EXPECT_EQ(resonant::serializeProject(window_->controller().project())["scene"], project["scene"]);
}

TEST_F(DemoStudioTest, NarrationPausesWaitForThePresenterAndRestartRunsAgain)
{
    window_->setPresenterMode(true);
    const DemoSequence s = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"description", "Open"}, {"params", {{"path", "examples/acoustics/b-linear-array.resonant"}}}},
                                       {{"id", "say"}, {"action", "pause"}, {"description", "Explain the array"}, {"notes", "16 elements"}},
                                       {{"id", "select"}, {"action", "select"}, {"params", {{"object", "ex-b-array"}}}}});
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s, nullptr, true));
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 1; }));
    EXPECT_TRUE(demos().isWaitingForPresenter());
    QTest::qWait(200);  // it keeps waiting: there is no time-out on a narration pause
    EXPECT_TRUE(demos().isWaitingForPresenter());
    EXPECT_EQ(finished.count(), 0);
    EXPECT_TRUE(window_->presenterOverlay().stepText().contains(QStringLiteral("Step")));
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed"));
    EXPECT_EQ(window_->controller().primarySelection(), resonant::Id("ex-b-array"));
    ASSERT_TRUE(demos().restart());
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 2; }));
    demos().stop();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 2; }));
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("cancelled"));
    window_->setPresenterMode(false);
}

TEST_F(DemoStudioTest, StopCancelsTheRunningSimulation)
{
    QSignalSpy started(&demos(), &DemoController::stepStarted);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().startProfile(QStringLiteral("demo-f-inverse-design")));
    // Stop while the optimization runs.
    ASSERT_TRUE(waitUntil([&] { return !started.isEmpty() && demos().currentStep() >= 0 && demos().sequence().steps[static_cast<size_t>(demos().currentStep())].id == "run"; }));
    QTest::qWait(100);
    demos().stop();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("cancelled"));
    const auto& steps = demos().lastRun().steps;
    auto promote = std::find_if(steps.begin(), steps.end(), [](const StepRun& r) { return r.id == "promote"; });
    ASSERT_NE(promote, steps.end());
    EXPECT_EQ(promote->outcome, StepOutcome::Skipped);
    EXPECT_TRUE(waitUntil([&] { return !window_->controller().jobs().hasUnfinishedJobs(); }, 20000)) << "the cancelled optimization job ends";
}

TEST_F(DemoStudioTest, AFailingSimulationFailsItsStepAndATimeLimitIsEnforced)
{
    // The full-wave solver refuses a region with no emitter in its plane: the step fails with
    // the solver's reason, and the steps after it are skipped (nothing old is shown as new).
    const DemoSequence s = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/foundation/primitives.resonant"}}}},
                                       {{"id", "plane"}, {"action", "project-action"}, {"params", {{"id", "scene.add"}, {"params", {{"type", "region"}, {"id", "r"}, {"name", "Plane"}}}}}},
                                       {{"id", "field"}, {"action", "run"}, {"params", {{"what", "full-wave"}, {"region", "r"}}}},
                                       {{"id", "never"}, {"action", "select"}, {"params", {{"object", "r"}}}}});
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("failed"));
    EXPECT_EQ(demos().lastRun().steps[2].outcome, StepOutcome::Failed);
    EXPECT_NE(demos().lastRun().steps[2].message.find("refused"), std::string::npos) << demos().lastRun().steps[2].message;
    EXPECT_EQ(demos().lastRun().steps[3].outcome, StepOutcome::Skipped);
    // A time limit shorter than the optimization: the step fails and the run is cancelled.
    const DemoSequence slow = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/optimization/a-acoustic-focal-array.resonant"}, {"copyToRunDirectory", true}}}},
                                          {{"id", "run"}, {"action", "run"}, {"params", {{"what", "optimization"}}}, {"timeoutSeconds", 0.2}}});
    ASSERT_TRUE(demos().start(slow));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 2; }));
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("failed"));
    EXPECT_NE(demos().lastRun().steps[1].message.find("timed out"), std::string::npos) << demos().lastRun().steps[1].message;
    EXPECT_TRUE(waitUntil([&] { return !window_->controller().jobs().hasUnfinishedJobs(); }, 30000));
}

TEST_F(DemoStudioTest, ACaptureWritesTheImageAndItsAnnotatedCopy)
{
    const DemoSequence s = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/acoustics/c-focused-planar-array.resonant"}}}},
                                       {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}}},
                                       {{"id", "shot"}, {"action", "capture"},
                                        {"params", {{"name", "test-shot.png"}, {"target", "window"}, {"annotations", {{{"x", 0.5}, {"y", 0.5}, {"text", "Viewport"}}}}}}}});
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    const QString dir = QFileInfo(demos().manifestPath()).absolutePath();
    const QImage shot(dir + QStringLiteral("/test-shot.png")), annotated(dir + QStringLiteral("/test-shot-annotated.png"));
    ASSERT_FALSE(shot.isNull());
    ASSERT_FALSE(annotated.isNull());
    EXPECT_EQ(shot.size(), window_->size());
    EXPECT_NE(shot.convertToFormat(QImage::Format_ARGB32), annotated.convertToFormat(QImage::Format_ARGB32));
    EXPECT_EQ(demos().lastRun().screenshots, (std::vector<std::string>{"test-shot.png", "test-shot-annotated.png"}));
}

// The recording infrastructure (REQ-CHAT-20261128-011): each step's caption with its provenance,
// numbers exported by a read-only call into the run folder, and frames at a fixed rate tied to
// their steps - all application output, recorded in the manifest.
TEST_F(DemoStudioTest, CaptionsExportsAndFramesAreRecordedWithTheRun)
{
    DemoSequence s = sequenceOf(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/acoustics/c-focused-planar-array.resonant"}}},
          {"caption", {{"text", "A planar array focused at a point"}, {"provenance", "explanatory"}}}},
         {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}},
          {"caption", {{"text", "The pressure field, computed now"}, {"provenance", "computed"}}}},
         {{"id", "numbers"}, {"action", "export"}, {"params", {{"method", "SceneService/GetSceneSnapshot"}, {"file", "scene.json"}}},
          {"caption", {{"text", "The scene, exported"}, {"provenance", "computed"}}}}});
    demos().setFrameRate(20.0);
    const QSize atStart = window_->size();
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    demos().setFrameRate(0.0);
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    const QString dir = QFileInfo(demos().manifestPath()).absolutePath();
    QFile manifest(demos().manifestPath());
    ASSERT_TRUE(manifest.open(QIODevice::ReadOnly));
    const auto j = nlohmann::json::parse(manifest.readAll().toStdString());
    // Captions, with their provenance, step by step.
    EXPECT_EQ(j["steps"][1]["caption"]["provenance"], "computed");
    EXPECT_EQ(j["steps"][0]["caption"]["text"], "A planar array focused at a point");
    EXPECT_NE(j["applicationOutput"].get<std::string>().find("post-production"), std::string::npos);
    // The export: written, and its digest in the manifest.
    ASSERT_EQ(j["exports"].size(), 1u);
    EXPECT_EQ(j["exports"][0]["file"], "scene.json");
    EXPECT_EQ(j["exports"][0]["method"], "/resonant.v1.SceneService/GetSceneSnapshot");
    const QString exported = dir + QStringLiteral("/scene.json");
    ASSERT_TRUE(QFileInfo::exists(exported));
    EXPECT_EQ(j["exports"][0]["sha256"], sha256OfFile(exported.toStdString()));
    EXPECT_NE(QFile(exported).size(), 0);
    // Frames: at the nominal rate, each tied to its step.
    ASSERT_TRUE(j["frames"].is_object());
    EXPECT_DOUBLE_EQ(j["frames"]["fps"].get<double>(), 20.0);
    const int count = j["frames"]["count"].get<int>();
    EXPECT_GE(count, 2);
    QFile index(dir + QStringLiteral("/frames/frames.json"));
    ASSERT_TRUE(index.open(QIODevice::ReadOnly));
    const auto frames = nlohmann::json::parse(index.readAll().toStdString());
    ASSERT_EQ(static_cast<int>(frames["frames"].size()), count);
    // One frame size for the whole run: the window's at the start.
    for (const auto& f : frames["frames"]) {
        const QImage frame(dir + QStringLiteral("/frames/") + QString::fromStdString(f["frame"].get<std::string>()));
        ASSERT_FALSE(frame.isNull());
        EXPECT_EQ(frame.size(), atStart) << f["frame"];
    }
    std::set<std::string> steps;
    for (const auto& f : frames["frames"])
        steps.insert(f["step"].get<std::string>());
    EXPECT_TRUE(steps.count("start") && steps.count("end"));  // the first state and the final one, at least
    // A recorded run says so: its mode and its state while the steps ran (RES-DEMO-023).
    EXPECT_EQ(j["mode"], "recording");
    std::vector<std::string> states;
    for (const auto& st : j["states"])
        states.push_back(st["state"].get<std::string>());
    EXPECT_EQ(states, (std::vector<std::string>{"initializing", "ready", "recording", "completed"}));
    // An export only reads: a method that changes the project is refused.
    const DemoSequence change = sequenceOf({{{"id", "x"}, {"action", "export"}, {"params", {{"method", "ProjectService/CreateProject"}, {"file", "x.json"}}}}});
    QSignalSpy second(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(change));
    ASSERT_TRUE(waitUntil([&] { return second.count() == 1; }));
    EXPECT_EQ(second.front().at(0).toString(), QStringLiteral("failed"));
    EXPECT_NE(demos().lastRun().message.find("only reads"), std::string::npos) << demos().lastRun().message;
}


// --- Explicit run states, step operations and failure recovery (REQ-CHAT-20261128-035, RES-DEMO-023) ---

namespace {
std::vector<std::string> statesOf(const DemoRun& run)
{
    std::vector<std::string> out;
    for (const auto& st : run.states) {
        EXPECT_NE(st.value("allowed", true), false) << st.dump();  // the engine never takes a transition the table refuses
        out.push_back(st["state"].get<std::string>());
    }
    return out;
}
nlohmann::json manifestOf(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? nlohmann::json::parse(f.readAll().toStdString()) : nlohmann::json();
}
}  // namespace

TEST_F(DemoStudioTest, ARunGoesThroughExplicitStatesTheSameWayEveryTime)
{
    EXPECT_EQ(demos().state(), DemoState::NotStarted);
    EXPECT_EQ(window_->demoStudioPanel().stateText(), QStringLiteral("State: not started"));
    const DemoSequence quick = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/acoustics/b-linear-array.resonant"}}}},
                                           {{"id", "select"}, {"action", "select"}, {"params", {{"object", "ex-b-array"}}}}});
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    // Unattended, twice: the same states in the same order (deterministic transitions).
    std::vector<std::vector<std::string>> runs;
    for (int k = 0; k < 2; ++k) {
        ASSERT_TRUE(demos().start(quick, nullptr, false));
        ASSERT_TRUE(waitUntil([&] { return finished.count() == k + 1; }));
        runs.push_back(statesOf(demos().lastRun()));
        EXPECT_EQ(demos().lastRun().mode, "unattended");
    }
    EXPECT_EQ(runs[0], (std::vector<std::string>{"initializing", "ready", "running", "completed"}));
    EXPECT_EQ(runs[1], runs[0]);
    EXPECT_EQ(demos().state(), DemoState::Completed);
    EXPECT_EQ(window_->demoStudioPanel().stateText(), QStringLiteral("State: completed"));
    EXPECT_EQ(manifestOf(demos().manifestPath())["states"].size(), 4u);
    // Attended: waiting for the presenter, paused and resumed there, then the end.
    const DemoSequence talk = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/acoustics/b-linear-array.resonant"}}}},
                                          {{"id", "say"}, {"action", "pause"}, {"description", "Explain the array"}},
                                          {{"id", "select"}, {"action", "select"}, {"params", {{"object", "ex-b-array"}}}}});
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    ASSERT_TRUE(demos().start(talk, nullptr, true));
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 1; }));
    EXPECT_EQ(demos().state(), DemoState::WaitingForPresenter);
    EXPECT_EQ(demos().lastRun().mode, "interactive");
    EXPECT_TRUE(window_->demoStudioPanel().stateText().startsWith(QStringLiteral("State: waiting for presenter (interactive)")))
        << window_->demoStudioPanel().stateText().toStdString();
    demos().pause();
    EXPECT_EQ(demos().state(), DemoState::Paused);
    demos().resume();
    EXPECT_EQ(demos().state(), DemoState::WaitingForPresenter);
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 3; }));
    EXPECT_EQ(statesOf(demos().lastRun()), (std::vector<std::string>{"initializing", "ready", "running", "waiting-for-presenter", "paused",
                                                                      "waiting-for-presenter", "running", "completed"}));
    // Stopped while it waits: cancelled.
    ASSERT_TRUE(demos().start(talk, nullptr, true));
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 2; }));
    demos().stop();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 4; }));
    EXPECT_EQ(demos().state(), DemoState::Cancelled);
    EXPECT_EQ(statesOf(demos().lastRun()).back(), "cancelled");
}

TEST_F(DemoStudioTest, MarkersWaitsAndVerificationsAreStepsOfTheirOwn)
{
    // Each kind of step runs on its own: a marker alone is a whole demonstration.
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(sequenceOf({{{"id", "mark"}, {"action", "marker"}, {"params", {{"name", "the start"}}}}})));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    ASSERT_EQ(finished.back().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    ASSERT_EQ(demos().lastRun().markers.size(), 1u);
    EXPECT_EQ(demos().lastRun().markers[0]["name"], "the start");
    EXPECT_EQ(demos().lastRun().steps[0].operations, (std::vector<std::string>{"marker"}));
    // A calculation, a marker, a wait until nothing runs, an export of the computed results and a
    // check of a number in it.
    const nlohmann::json steps = {
        {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/acoustics/b-linear-array.resonant"}}}},
        {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-b-region"}}}},
        {{"id", "mark"}, {"action", "marker"}, {"params", {{"name", "field computed"}, {"description", "the uniform field is on show"}}}},
        {{"id", "idle"}, {"action", "wait"}, {"params", {{"until", "idle"}}}},
        {{"id", "results"}, {"action", "export"}, {"params", {{"method", "ResultsService/ListResults"}, {"file", "results.json"}}}},
        {{"id", "check"}, {"action", "verify"},
         {"params", {{"file", "results.json"}, {"pointer", "/results/0/frequency_hz"}, {"min", 39999.0}, {"max", 40001.0}, {"unit", "Hz"},
                     {"description", "the field was computed at the array's 40 kHz"}}}}};
    ASSERT_TRUE(demos().start(sequenceOf(steps)));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 2; }));
    ASSERT_EQ(finished.back().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    const DemoRun& run = demos().lastRun();
    EXPECT_EQ(run.steps[1].operations, (std::vector<std::string>{"scientific", "wait"}));
    EXPECT_EQ(run.steps[3].operations, (std::vector<std::string>{"wait"}));
    EXPECT_GE(run.steps[3].result.value("waitedFor", -1), 0) << run.steps[3].result.dump();
    EXPECT_FALSE(window_->controller().jobs().hasUnfinishedJobs());
    EXPECT_EQ(run.steps[5].operations, (std::vector<std::string>{"verification"}));
    ASSERT_EQ(run.markers.size(), 1u);
    EXPECT_EQ(run.markers[0]["step"], "mark");
    ASSERT_EQ(run.verification.size(), 1u);
    EXPECT_TRUE(run.verification[0].value("passed", false)) << run.verification[0].dump();
    EXPECT_DOUBLE_EQ(run.verification[0].value("value", 0.0), 40000.0);
    // The same check with a range the number is outside: the run fails at that step and says why.
    nlohmann::json wrong = steps;
    wrong[5]["params"]["max"] = 39000.0;
    wrong[5]["params"]["min"] = 38000.0;
    ASSERT_TRUE(demos().start(sequenceOf(wrong)));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 3; }));
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("failed"));
    EXPECT_NE(demos().lastRun().message.find("verification failed"), std::string::npos) << demos().lastRun().message;
    EXPECT_EQ(demos().lastRun().failure.value("step", std::string()), "check");
}

TEST_F(DemoStudioTest, AFailureKeepsItsContextLeavesTheApplicationSafeAndAllowsARestart)
{
    // Presenter mode switched on by the run, then a calculation the solver refuses.
    const DemoSequence s = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/foundation/primitives.resonant"}}}},
                                       {{"id", "present"}, {"action", "presenter"}, {"params", {{"on", true}}}},
                                       {{"id", "plane"}, {"action", "project-action"}, {"params", {{"id", "scene.add"}, {"params", {{"type", "region"}, {"id", "r"}, {"name", "Plane"}}}}}},
                                       {{"id", "field"}, {"action", "run"}, {"params", {{"what", "full-wave"}, {"region", "r"}}}},
                                       {{"id", "never"}, {"action", "select"}, {"params", {{"object", "r"}}}}});
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    ASSERT_EQ(finished.back().at(0).toString(), QStringLiteral("failed"));
    EXPECT_EQ(demos().state(), DemoState::Failed);
    // The failed step, its context and the run's log are kept in the run folder.
    const DemoRun& run = demos().lastRun();
    EXPECT_EQ(run.failure.value("step", std::string()), "field");
    EXPECT_EQ(run.failure.value("file", std::string()), "failure.json");
    const nlohmann::json failure = manifestOf(QFileInfo(demos().manifestPath()).absolutePath() + QStringLiteral("/failure.json"));
    ASSERT_FALSE(failure.empty());
    EXPECT_EQ(failure["step"], "field");
    EXPECT_EQ(failure["index"], 3);
    EXPECT_EQ(failure["params"]["what"], "full-wave");
    EXPECT_NE(failure["stepMessage"].get<std::string>().find("refused"), std::string::npos) << failure["stepMessage"];
    ASSERT_TRUE(failure["log"].is_array());
    EXPECT_FALSE(failure["log"].empty());
    EXPECT_EQ(failure["project"]["sha256"].get<std::string>().size(), 64u);
    // A safe state: what the run switched on is off again; nothing keeps running.
    EXPECT_FALSE(window_->presenterMode());
    EXPECT_NE(run.failure["restored"].dump().find("presenter mode left"), std::string::npos) << run.failure.dump();
    EXPECT_FALSE(window_->controller().jobs().hasUnfinishedJobs());
    EXPECT_EQ(manifestOf(demos().manifestPath())["failure"]["step"], "field");
    // A controlled restart: the same sequence from the start.
    ASSERT_TRUE(demos().restart());
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 2; }));
    EXPECT_EQ(statesOf(demos().lastRun()).front(), "initializing");
    EXPECT_EQ(demos().lastRun().states[0]["from"], "failed");
    // A calculation or a check may never let a run go on after it failed.
    nlohmann::json goOn = {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/foundation/primitives.resonant"}}}},
                           {{"id", "field"}, {"action", "run"}, {"params", {{"what", "full-wave"}}}, {"onFailure", "continue"}}};
    EXPECT_FALSE(demos().start(sequenceOf(goOn)));
    EXPECT_FALSE(demos().isRunning());
    // A view step may, and the run then says which steps failed.
    goOn[1] = {{"id", "pick"}, {"action", "select"}, {"params", {{"object", "no-such-object"}}}, {"onFailure", "continue"}};
    ASSERT_TRUE(demos().start(sequenceOf(goOn)));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 3; }));
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("completed"));
    EXPECT_EQ(demos().lastRun().steps[1].outcome, StepOutcome::Failed);
    EXPECT_NE(demos().lastRun().message.find("pick"), std::string::npos) << demos().lastRun().message;
}

TEST_F(DemoStudioTest, AProfilesInitialViewNumericalChecksAndTimeBudgetApplyToItsRun)
{
    const DemoSequence s = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/acoustics/b-linear-array.resonant"}}}},
                                       {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-b-region"}}}},
                                       {{"id", "results"}, {"action", "export"}, {"params", {{"method", "ResultsService/ListResults"}, {"file", "results.json"}}}}});
    DemoProfile profile;
    profile.id = "test-profile";
    profile.name = "Test";
    profile.objective = "check the definition reaches the run";
    profile.camera = {{"preset", "top"}};
    profile.visualization = {{"acoustics", "phase"}};
    VerificationCriterion frequency;
    frequency.id = "frequency";
    frequency.file = "results.json";
    frequency.pointer = "/results/0/frequency_hz";
    frequency.unit = "Hz";
    frequency.min = 39999.0;
    frequency.max = 40001.0;
    profile.verification = {frequency};
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s, &profile, false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    ASSERT_EQ(finished.back().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    const DemoRun& run = demos().lastRun();
    EXPECT_EQ(run.definition["objective"], "check the definition reaches the run");
    EXPECT_EQ(run.definition["initialView"]["camera"]["preset"], "top");
    EXPECT_EQ(run.definition["initialView"]["visualization"]["acoustics"], "phase");
    EXPECT_EQ(window_->acoustics().display().quantity, resonant::render::FieldQuantity::Phase);
    ASSERT_EQ(run.verification.size(), 1u);
    EXPECT_TRUE(run.verification[0].value("passed", false)) << run.verification[0].dump();
    EXPECT_TRUE(run.verification[0].value("profile", false));
    // A number outside the profile's range fails the demonstration, after every step was done.
    profile.verification[0].max = 39000.0;
    profile.verification[0].min = 1.0;
    ASSERT_TRUE(demos().start(s, &profile, false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 2; }));
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("failed"));
    EXPECT_NE(demos().lastRun().message.find("verification 'frequency' failed"), std::string::npos) << demos().lastRun().message;
    // An unattended run longer than its time budget fails and says so.
    const DemoSequence slow = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/optimization/a-acoustic-focal-array.resonant"}, {"copyToRunDirectory", true}}}},
                                          {{"id", "run"}, {"action", "run"}, {"params", {{"what", "optimization"}}}, {"timeoutSeconds", 600}}});
    profile.verification.clear();
    profile.budgetSeconds = 0.3;
    ASSERT_TRUE(demos().start(slow, &profile, false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 3; }));
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("failed"));
    EXPECT_NE(demos().lastRun().message.find("time budget"), std::string::npos) << demos().lastRun().message;
    EXPECT_TRUE(waitUntil([&] { return !window_->controller().jobs().hasUnfinishedJobs(); }, 30000));
}

// On the frame clock drawing and saving a frame takes no time from the run's time budget, as from a
// step's limit (RES-DEMO-019, RES-DEMO-022): a recording that draws its frames more slowly than real
// time completes within a budget shorter than its drawing (demonstrations L and W failed in their
// recordings for it, REQ-CHAT-20261205-002). A calculation is no frame: it still counts.
TEST_F(DemoStudioTest, OnTheFrameClockDrawingFramesTakesNoTimeFromTheBudget)
{
    DemoProfile profile;
    profile.id = "test-budget";
    profile.name = "Test";
    profile.budgetSeconds = 1.5;
    demos().setFrameRate(10.0);
    demos().setClock(RecordingClock::Frames);
    // Each frame takes 150 ms longer to draw: the step's 20 frames take over 3 s, twice the budget.
    const QMetaObject::Connection slow =
        QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [](int, double) { QThread::msleep(150); });
    const DemoSequence held = sequenceOf({{{"id", "hold"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"pace", {{"mode", "fixed"}, {"seconds", 2.0}}}}});
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    QElapsedTimer wall;
    wall.start();
    ASSERT_TRUE(demos().start(held, &profile, false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 120000));
    QObject::disconnect(slow);
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_GT(wall.elapsed(), 3000) << "the frames were drawn in less time than the budget, which tests nothing";
    // A calculation on the frame clock still counts against the budget.
    const DemoSequence slowRun = sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/optimization/a-acoustic-focal-array.resonant"}, {"copyToRunDirectory", true}}}},
                                             {{"id", "run"}, {"action", "run"}, {"params", {{"what", "optimization"}}}, {"timeoutSeconds", 600}}});
    profile.budgetSeconds = 0.3;
    ASSERT_TRUE(demos().start(slowRun, &profile, false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 2; }, 120000));
    demos().setFrameRate(0.0);
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("failed"));
    EXPECT_NE(demos().lastRun().message.find("time budget"), std::string::npos) << demos().lastRun().message;
    EXPECT_TRUE(waitUntil([&] { return !window_->controller().jobs().hasUnfinishedJobs(); }, 30000));
}

// --- Every bundled demonstration, one case each (REQ-CHAT-20261204-002, RES-DEMO-009) ---
//
// Keep this at the end of the file. GoogleTest registers these cases after every TEST_F of the
// suite, and runs a suite's cases in (file, line) order; here the two orders agree, which the
// runner contract needs to name the case a crash or a hang ended in (scripts/run_tests.py).

// The whole catalog, quickly: at least demonstrations A to H, and every demonstration the
// application lists has its own case below - none missing, none left over.
TEST_F(DemoStudioTest, EveryBundledDemonstrationHasItsOwnCase)
{
    const QStringList listed = window_->demoStudioPanel().profileIds();
    ASSERT_GE(listed.size(), 8);  // A to H, and those added since
    std::set<std::string> expected, cases;
    for (const QString& id : listed)
        expected.insert(caseName(id.toStdString()));
    const std::string family = "EveryDemonstrationRunsFromACleanStateWithRealResults/";
    const ::testing::UnitTest& unit = *::testing::UnitTest::GetInstance();
    for (int s = 0; s < unit.total_test_suite_count(); ++s) {
        const ::testing::TestSuite& suite = *unit.GetTestSuite(s);
        if (std::string(suite.name()) != "DemoStudioTest")
            continue;
        for (int t = 0; t < suite.total_test_count(); ++t)
            if (const std::string name = suite.GetTestInfo(t)->name(); name.rfind(family, 0) == 0)
                cases.insert(name.substr(family.size()));
    }
    EXPECT_EQ(cases, expected);
}

// One case per bundled demonstration, from a clean application state to completion with real
// results: DemoStudioTest/EveryDemonstrationRunsFromACleanStateWithRealResults/demo_b_acoustic_focusing.
// Each case stays well inside the runner's per-case watchdog and a failure names its demonstration.
// The instantiation has no prefix, so the cases keep the suite name DemoStudioTest that the
// app/gui-demos group of scripts/test_manifest.json selects.
TEST_P(DemoStudioTest, EveryDemonstrationRunsFromACleanStateWithRealResults)
{
    const QString id = QString::fromStdString(GetParam());  // SetUp made a clean application for it
    if (id == QLatin1String("demo-h-python-automation") && !window_->startPython())
        GTEST_SKIP() << GetParam() << ": Python is not available";
    // Step progression (REQ-CHAT-20261128-056): each step begins only after the one before it has
    // finished, in order, and a step that calculates has recorded what it calculated when it finishes.
    std::vector<std::pair<char, int>> events;
    std::vector<std::string> unrecorded;
    QObject::connect(&demos(), &DemoController::stepStarted, window_.get(), [&](int index) { events.push_back({'s', index}); });
    QObject::connect(&demos(), &DemoController::stepFinished, window_.get(), [&](int index, bool ok, const QString&) {
        events.push_back({'f', index});
        const auto& steps = demos().sequence().steps;
        if (!ok || index < 0 || index >= static_cast<int>(steps.size()) || stepCalculation(steps[static_cast<size_t>(index)]).empty())
            return;
        const StepRun& record = demos().lastRun().steps.back();
        if (record.id != steps[static_cast<size_t>(index)].id || record.result.empty())
            unrecorded.push_back(steps[static_cast<size_t>(index)].id);
    });
    const QString status = runProfile(id);
    EXPECT_EQ(status, QStringLiteral("completed")) << demos().lastRun().message;
    for (const StepRun& s : demos().lastRun().steps)
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
    EXPECT_TRUE(QFile::exists(demos().manifestPath()));
    EXPECT_EQ(demos().lastRun().projectSha256.size(), 64u);

    const DemoSequence& sequence = demos().sequence();
    ASSERT_EQ(events.size(), 2 * sequence.steps.size());
    for (size_t k = 0; k < sequence.steps.size(); ++k) {
        EXPECT_EQ(events[2 * k], std::make_pair('s', static_cast<int>(k))) << "step " << k << " began out of turn";
        EXPECT_EQ(events[2 * k + 1], std::make_pair('f', static_cast<int>(k))) << sequence.steps[k].id << " did not finish before the next began";
    }
    // Every calculation the demonstration needs ran and recorded its result.
    EXPECT_TRUE(unrecorded.empty()) << "no result recorded by " << unrecorded.front();
    // The manifest as written: the demonstration, every step with its outcome, the checks passed.
    QFile file(demos().manifestPath());
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const nlohmann::json manifest = nlohmann::json::parse(file.readAll().toStdString(), nullptr, false);
    ASSERT_TRUE(manifest.is_object());
    EXPECT_EQ(manifest.value("format", std::string()), kRunFormat);
    EXPECT_EQ(manifest.value("profile", std::string()), GetParam());
    EXPECT_EQ(manifest.value("status", std::string()), "completed");
    ASSERT_EQ(manifest["steps"].size(), sequence.steps.size());
    for (size_t k = 0; k < sequence.steps.size(); ++k)
        EXPECT_EQ(manifest["steps"][k].value("id", std::string()), sequence.steps[k].id);
    for (const auto& v : manifest.value("verification", nlohmann::json::array()))
        EXPECT_TRUE(v.value("passed", false)) << v.dump();
    // Screenshots: each capture step's image is in the run folder, at the size the manifest records.
    const QString folder = QFileInfo(demos().manifestPath()).absolutePath();
    for (const StepRun& s : demos().lastRun().steps)
        if (s.action == "capture" && s.result.contains("file")) {
            const QImage shot(folder + QLatin1Char('/') + QString::fromStdString(s.result["file"].get<std::string>()));
            ASSERT_FALSE(shot.isNull()) << s.id;
            EXPECT_EQ(shot.width(), s.result.value("width", 0)) << s.id;
            EXPECT_EQ(shot.height(), s.result.value("height", 0)) << s.id;
        }
}

INSTANTIATE_TEST_SUITE_P(, DemoStudioTest, ::testing::ValuesIn(bundledDemonstrations()),
                         [](const ::testing::TestParamInfo<std::string>& demo) { return caseName(demo.param); });
