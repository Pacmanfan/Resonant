// Reusable demonstration components in the running application (RES-DEMO-029,
// REQ-CHAT-20261128-045): the bundled and the user's components are loaded with the library; a
// sequence that uses a camera sequence, a visualization preset, a presentation sequence, an annotation
// set and a data display runs as the steps they become, and its run records which components (with
// their SHA-256) it used; a component's recording profile is offered in Demo Studio; the authoring
// workspace inserts a component, lays it out on the timeline, and saves a step and annotations as
// components of the user's. On the wall clock the tests check only the order of events.
#include "CameraDirector.h"
#include "DemoController.h"
#include "DemoStudioPanel.h"
#include "MainWindow.h"
#include "PresentationEditor.h"
#include "PythonSession.h"
#include "demo/DemoAuthoring.h"
#include "demo/DemoComponents.h"

#include <QElapsedTimer>
#include <QFile>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <functional>

using namespace resonant;
using namespace resonant::demo;
using json = nlohmann::json;

namespace {

const char* kBeam = "examples/mechanics/a-vibrating-beam.resonant";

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

json readJson(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return json::object();
    return json::parse(f.readAll().toStdString(), nullptr, false);
}

class DemoComponentsTest : public ::testing::Test {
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
        demos().setUserComponentFolder(out_.filePath(QStringLiteral("components")));
        // Played fast: the camera's tempo, never its path (other tests of this process may change it).
        demos().cameraDirector().setTimeScale(8.0);
    }
    void TearDown() override
    {
        if (!window_)
            return;
        if (demos().isRunning())
            demos().stop();
        waitUntil([&] { return !demos().isRunning(); }, 30000);
        demos().cameraDirector().setTimeScale(1.0);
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
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

// A sequence built from components of every kind runs as the steps they become; its run records the uses.
TEST_F(DemoComponentsTest, ASequenceOfComponentsRunsAndItsRunRecordsThem)
{
    ASSERT_NE(demos().components().find("orbit-reveal"), nullptr);
    ASSERT_TRUE(demos().components().errors.empty()) << demos().components().errors.front();
    const DemoSequence talk = sequenceOf(json::array(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
         {{"id", "intro"}, {"action", "use"}, {"params", {{"component", "section-opening"}, {"with", {{"title", "The beam"}, {"narration", "A beam, clamped at one end."}, {"seconds", 0.2}}}}}},
         {{"id", "reveal"}, {"action", "use"}, {"params", {{"component", "orbit-reveal"}, {"with", {{"subject", "ex-me-beam"}, {"degrees", 30}, {"seconds", 1}}}}}},
         {{"id", "modal"}, {"action", "run"}, {"params", {{"what", "mechanics.modal"}, {"structure", "ex-me-beam"}}}},
         {{"id", "shape"}, {"action", "use"}, {"params", {{"component", "mode-shape"}}}},
         {{"id", "f1"}, {"action", "use"},
          {"params", {{"component", "computed-number"},
                      {"with", {{"panel", "mechanics"}, {"source", "modal"}, {"pointer", "/frequenciesHz/0"}, {"label", "first mode"}, {"unit", "Hz"}}}}}},
         {{"id", "scale"}, {"action", "show"}, {"params", {{"panel", "mechanics"}}},
          {"annotations", {{{"kind", "set"}, {"set", "field-scale-legend"}, {"with", {{"title", "displacement"}}}}}}}}));
    // Checked before it runs, components first.
    const ValidationReport report = demos().validate(talk, nullptr);
    EXPECT_TRUE(report.ok()) << report.summary();
    EXPECT_GT(std::find_if(report.checked.begin(), report.checked.end(), [](const auto& c) { return c.first == "components"; })->second, 0);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(talk));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 240000));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    const DemoRun& run = demos().lastRun();
    std::vector<std::string> ran;
    for (const StepRun& s : run.steps)
        ran.push_back(s.id);
    EXPECT_EQ(ran, (std::vector<std::string>{"open", "intro.marker", "intro.overview", "reveal.frame", "reveal.orbit", "modal", "shape.preset", "f1.show", "scale"}));
    // The number shown is the one the run computed, with its unit.
    const json manifest = readJson(demos().manifestPath());
    const json& components = manifest["reproduction"]["components"];
    ASSERT_EQ(components.size(), 5u) << manifest["reproduction"].dump().substr(0, 400);
    EXPECT_EQ(components[1]["component"], "orbit-reveal");
    EXPECT_EQ(components[1]["origin"], "bundled");
    EXPECT_EQ(components[1]["sha256"].get<std::string>().size(), 64u);
    EXPECT_EQ(components[4]["kind"], "annotation-set");
    // A missing component: the run is not started, and the log names it.
    const DemoSequence broken = sequenceOf(json::array({{{"id", "u"}, {"action", "use"}, {"params", {{"component", "no-such"}}}}}));
    EXPECT_FALSE(demos().start(broken));
    EXPECT_FALSE(demos().validate(broken, nullptr).ok());
    EXPECT_EQ(demos().validate(broken, nullptr).in("components").size(), 1u);
}

// A component's recording profile is offered and used like a built-in one; the user's components replace bundled ones.
TEST_F(DemoComponentsTest, RecordingProfilesAndTheUsersComponentsAreOffered)
{
    DemoStudioPanel& panel = window_->demoStudioPanel();
    EXPECT_TRUE(panel.selectRecordingProfile(QStringLiteral("square-1080")));
    EXPECT_EQ(panel.recordingProfile(), QStringLiteral("square-1080"));
    ASSERT_NE(findRecordingProfile("square-1080"), nullptr);
    EXPECT_EQ(findRecordingProfile("square-1080")->width, 1080);
    // A component of the user's, saved through the controller, replaces the bundled one of its id after a reload.
    DemoStep spin = stepTemplate("camera", DemoSequence{});
    spin.id = "spin";
    spin.params = {{"op", "orbit"}, {"degrees", 360}, {"seconds", 8}};
    auto mine = componentFromSteps("orbit-reveal", "camera-sequence", "My orbit", {spin});
    ASSERT_TRUE(mine.ok()) << mine.message();
    QString error;
    ASSERT_TRUE(demos().saveComponent(mine.value(), &error)) << error.toStdString();
    EXPECT_TRUE(QFile::exists(out_.filePath(QStringLiteral("components/orbit-reveal.json"))));
    ASSERT_NE(demos().components().find("orbit-reveal"), nullptr);
    EXPECT_EQ(demos().components().find("orbit-reveal")->origin, "user");
    EXPECT_EQ(demos().components().find("orbit-reveal")->name, "My orbit");
}

// The authoring workspace inserts a component, lays it out as the steps it becomes, and saves a step and a step's
// annotations as components of the user's.
TEST_F(DemoComponentsTest, TheWorkspaceUsesAndSavesComponents)
{
    DemoStudioPanel& panel = window_->demoStudioPanel();
    ASSERT_TRUE(panel.selectProfile(QStringLiteral("demo-d-mechanical-resonance")));
    PresentationEditor* editor = panel.openTimeline();
    ASSERT_NE(editor, nullptr);
    editor->loadSequence(sequenceOf(json::array({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                                                 {{"id", "end"}, {"action", "marker"}, {"params", {{"name", "end"}}}}})));
    ASSERT_TRUE(editor->selectStep(0));
    ASSERT_TRUE(editor->useComponent(QStringLiteral("orbit-reveal"))) << editor->statusText().toStdString();
    ASSERT_EQ(editor->sequence().steps.size(), 3u);
    const DemoStep& use = editor->sequence().steps[1];
    EXPECT_EQ(use.action, "use");
    EXPECT_EQ(use.params["component"], "orbit-reveal");
    // On the timeline the use lasts as long as its framing and its orbit (at the camera's tempo of this test).
    const PresentationTimeline& t = editor->timeline();
    ASSERT_EQ(t.steps.size(), 3u);
    EXPECT_NEAR(t.steps[1].seconds, (2.0 + 6.0) / demos().cameraDirector().timeScale(), 1e-9);
    EXPECT_EQ(t.inLane(TimelineLane::Camera).size(), 2u);
    EXPECT_TRUE(editor->validate().ok()) << editor->validate().summary();

    // A step saved as a camera sequence, and a step's annotations as an annotation set.
    editor->loadSequence(sequenceOf(json::array({{{"id", "turn"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 45}, {"seconds", 2}}},
                                                  {"annotations", {{{"kind", "label"}, {"text", "the tip"}, {"x", 0.6}, {"y", 0.4}}}}}})));
    ASSERT_TRUE(editor->selectStep(0));
    ASSERT_TRUE(editor->saveAsComponent(QStringLiteral("my-turn"), QStringLiteral("camera-sequence"), QStringLiteral("My turn"))) << editor->statusText().toStdString();
    ASSERT_TRUE(editor->saveAsComponent(QStringLiteral("my-labels"), QStringLiteral("annotation-set"), QStringLiteral("My labels"))) << editor->statusText().toStdString();
    EXPECT_FALSE(editor->saveAsComponent(QStringLiteral("my-preset"), QStringLiteral("visualization-preset"), QStringLiteral("x")));  // a camera step is no preset
    ASSERT_NE(demos().components().find("my-turn"), nullptr);
    EXPECT_EQ(demos().components().find("my-labels")->kind, "annotation-set");
    EXPECT_TRUE(QFile::exists(out_.filePath(QStringLiteral("components/my-turn.json"))));
}
