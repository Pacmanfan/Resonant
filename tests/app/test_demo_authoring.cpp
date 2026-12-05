// The demonstration authoring workspace in the running application (RES-DEMO-028,
// REQ-CHAT-20261128-044): Demo Studio's Author... opens the presentation editor as the authoring
// workspace; steps are added from their action's template, written, duplicated and removed; a camera
// step takes keyframes from the viewport and shows them again; presenter notes, a visualization state,
// the profile's metadata, initial configuration and recording defaults are edited and saved; the
// demonstration is checked before it plays (a demonstration with errors is not played, and Demo
// Studio does not start one), and the run manifest keeps the check. On the wall clock the tests check
// only the order of events, never how long they took.
#include "DemoController.h"
#include "DemoStudioPanel.h"
#include "MainWindow.h"
#include "PresentationEditor.h"
#include "PythonSession.h"
#include "demo/DemoAuthoring.h"

#include <QElapsedTimer>
#include <QFile>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <cmath>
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

void writeJson(const QString& file, const json& j)
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    QFile f(file);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(QByteArray::fromStdString(j.dump(1)));
}

json readJson(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return json::object();
    return json::parse(f.readAll().toStdString(), nullptr, false);
}

class DemoAuthoringTest : public ::testing::Test {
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
    }
    void TearDown() override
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
    DemoSequence sequenceOf(const json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "talk"}, {"name", "A talk"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        return s.take();
    }
    QTemporaryDir out_, root_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

// Author... opens the authoring workspace on a demonstration of the library; steps, camera keys, notes,
// a visualization state and the profile are edited there, each edit checked; it saves its files.
TEST_F(DemoAuthoringTest, TheWorkspaceEditsStepsCameraKeysNotesVisualizationAndTheProfile)
{
    DemoStudioPanel& panel = window_->demoStudioPanel();
    ASSERT_TRUE(panel.selectProfile(QStringLiteral("demo-d-mechanical-resonance")));
    PresentationEditor* editor = panel.openTimeline();
    ASSERT_NE(editor, nullptr);
    EXPECT_TRUE(editor->windowTitle().startsWith(QStringLiteral("Demonstration Authoring")));
    ASSERT_NE(editor->profile(), nullptr);
    const size_t steps = editor->sequence().steps.size();

    // A step from its action's template, after the selected one; its content written; refusals say why.
    ASSERT_TRUE(editor->selectStep(0));
    ASSERT_TRUE(editor->addStep(QStringLiteral("marker"))) << editor->statusText().toStdString();
    EXPECT_EQ(editor->sequence().steps.size(), steps + 1);
    EXPECT_EQ(editor->selectedStep(), 1);
    EXPECT_EQ(editor->sequence().steps[1].action, "marker");
    json marker = stepToJson(editor->sequence().steps[1]);
    marker["id"] = "opening";
    marker["params"]["name"] = "the opening";
    marker["narration"] = "We begin with a beam.";
    ASSERT_TRUE(editor->editStep(marker)) << editor->statusText().toStdString();
    EXPECT_EQ(editor->sequence().steps[1].id, "opening");
    EXPECT_EQ(editor->sequence().steps[1].narration.text, "We begin with a beam.");
    marker["params"].erase("name");
    EXPECT_FALSE(editor->editStep(marker));
    EXPECT_NE(editor->statusText().indexOf(QStringLiteral("needs a name")), -1) << editor->statusText().toStdString();
    ASSERT_TRUE(editor->setNarrationDelay(1.5)) << editor->statusText().toStdString();
    EXPECT_DOUBLE_EQ(editor->sequence().steps[1].narration.delay, 1.5);
    StepNotes parts;
    parts.talkingPoints = {"a cantilever, clamped at one end"};
    parts.warnings = {"the clamp is ideal"};
    ASSERT_TRUE(editor->setNotes(QStringLiteral("Wait for the room."), parts));
    EXPECT_EQ(editor->sequence().steps[1].notes, "Wait for the room.");
    EXPECT_EQ(editor->sequence().steps[1].notesParts.warnings, std::vector<std::string>{"the clamp is ideal"});
    ASSERT_TRUE(editor->duplicateStep());
    EXPECT_EQ(editor->sequence().steps[2].id, "opening-1");
    ASSERT_TRUE(editor->removeStep());
    EXPECT_EQ(editor->sequence().steps.size(), steps + 1);

    // Camera keyframes from the viewport: two views become a keyframe track; a key is shown again.
    ASSERT_TRUE(editor->addStep(QStringLiteral("camera")));
    const int cameraStep = editor->selectedStep();
    CameraState a = demos().viewportCamera();
    a.yaw = -1.0;
    a.pitch = 0.4;
    demos().showCamera(a);
    ASSERT_TRUE(editor->addCameraKeyFromView(1.0)) << editor->statusText().toStdString();
    CameraState b = a;
    b.yaw = 0.5;
    b.distance = a.distance * 0.7;
    demos().showCamera(b);
    ASSERT_TRUE(editor->addCameraKeyFromView()) << editor->statusText().toStdString();
    const DemoStep& track = editor->sequence().steps[static_cast<size_t>(cameraStep)];
    EXPECT_EQ(track.params["op"], "keyframes");
    const auto keys = cameraKeys(track);
    ASSERT_EQ(keys.size(), 2u);
    EXPECT_DOUBLE_EQ(keys[1]["time"].get<double>(), 3.0);  // two seconds after the last key
    EXPECT_NEAR(keys[0]["yaw"].get<double>(), -1.0 * 180.0 / 3.14159265358979323846, 1e-2);
    ASSERT_TRUE(editor->showCameraKey(0));
    EXPECT_NEAR(demos().viewportCamera().yaw, -1.0, 1e-4);
    EXPECT_NEAR(demos().viewportCamera().distance, a.distance, 1e-5 * a.distance);
    ASSERT_TRUE(editor->setCameraKeyFromView(1));  // the viewport shows key 1's camera again: key 2 takes it
    EXPECT_NEAR(cameraKeys(editor->sequence().steps[static_cast<size_t>(cameraStep)])[1]["yaw"].get<double>(),
                keys[0]["yaw"].get<double>(), 1e-2);
    ASSERT_TRUE(editor->removeCameraKey(1));
    EXPECT_FALSE(editor->removeCameraKey(0));  // a track keeps a key
    EXPECT_NE(editor->statusText().indexOf(QStringLiteral("at least one key")), -1);

    // A visualization state: a visualization step's quantity; the workspace's layers when it has some.
    ASSERT_TRUE(editor->addStep(QStringLiteral("visualization")));
    ASSERT_TRUE(editor->setVisualization(QStringLiteral("mechanics"), QStringLiteral("von-mises"), true)) << editor->statusText().toStdString();
    EXPECT_EQ(editor->sequence().steps[static_cast<size_t>(editor->selectedStep())].params["quantity"], "von-mises");
    EXPECT_FALSE(editor->setVisualization(QStringLiteral("mechanics"), QStringLiteral("colour"), false));
    if (demos().workspaceLayers().empty())
        EXPECT_FALSE(editor->useWorkspaceLayers());
    else
        EXPECT_TRUE(editor->useWorkspaceLayers());

    // The profile: metadata, initial configuration and recording defaults; saved and read back.
    ASSERT_TRUE(editor->editProfile({{"name", "D. A beam, authored"}, {"learningObjectives", {"a mode is a shape and a frequency"}}}));
    EXPECT_EQ(editor->profile()->name, "D. A beam, authored");
    EXPECT_FALSE(editor->editProfile({{"capabilities", {"teleportation"}}}));
    EXPECT_NE(editor->statusText().indexOf(QStringLiteral("unknown physics capability")), -1);
    ASSERT_TRUE(editor->setRecordingDefaults(QStringLiteral("presentation"), true));
    EXPECT_EQ(editor->profile()->exportConfig.recordingProfile, "presentation");
    EXPECT_TRUE(editor->profile()->exportConfig.package);
    const QString profileFile = out_.filePath(QStringLiteral("authored-profile.json"));
    const QString sequenceFile = out_.filePath(QStringLiteral("authored-sequence.json"));
    ASSERT_TRUE(editor->saveProfileAs(profileFile));
    ASSERT_TRUE(editor->saveAs(sequenceFile));
    auto profile = profileFromJson(readJson(profileFile));
    ASSERT_TRUE(profile.ok()) << profile.message();
    EXPECT_EQ(profile.value().name, "D. A beam, authored");
    auto sequence = loadSequence(sequenceFile.toStdString());
    ASSERT_TRUE(sequence.ok()) << sequence.message();
    EXPECT_EQ(toJson(sequence.value()), toJson(editor->sequence()));
    // The edited demonstration is still ready to run.
    const ValidationReport report = editor->validate();
    EXPECT_TRUE(report.ok()) << report.summary();

    // A new demonstration starts from one step and its profile.
    ASSERT_TRUE(editor->newDemonstration(QStringLiteral("my-first"), QStringLiteral("My first demonstration")));
    EXPECT_EQ(editor->sequence().steps.size(), 1u);
    EXPECT_EQ(editor->profile()->id, "my-first");
    EXPECT_FALSE(editor->newDemonstration(QStringLiteral("Not An Id"), QStringLiteral("x")));
}

// Checked before it runs: the workspace does not play a demonstration with errors and says what is missing;
// Demo Studio does not start one and names the problem; a run's manifest keeps the check.
TEST_F(DemoAuthoringTest, ADemonstrationIsCheckedBeforeItRunsAndTheProblemsAreNamed)
{
    DemoStudioPanel& panel = window_->demoStudioPanel();
    ASSERT_TRUE(panel.selectProfile(QStringLiteral("demo-d-mechanical-resonance")));
    EXPECT_TRUE(panel.check().startsWith(QStringLiteral("Ready: "))) << panel.check().toStdString();
    PresentationEditor* editor = panel.openTimeline();
    ASSERT_NE(editor, nullptr);

    // An object the project does not have, and a bookmark nobody has: not played, the problems listed.
    editor->loadSequence(sequenceOf({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                                     {{"id", "pick"}, {"action", "select"}, {"params", {{"object", "the-tower"}}}},
                                     {{"id", "look"}, {"action", "camera"}, {"params", {{"op", "bookmark"}, {"bookmark", "balcony"}, {"seconds", 1}}}}}));
    QSignalSpy started(&demos(), &DemoController::runStarted);
    EXPECT_FALSE(editor->play());
    EXPECT_EQ(started.count(), 0);
    EXPECT_NE(editor->statusText().indexOf(QStringLiteral("Not played")), -1) << editor->statusText().toStdString();
    EXPECT_NE(editor->statusText().indexOf(QStringLiteral("the-tower")), -1) << editor->statusText().toStdString();
    const ValidationReport report = editor->validate();
    EXPECT_EQ(report.errors(), 2) << report.summary();
    EXPECT_EQ(report.in("geometry").size(), 1u);
    EXPECT_EQ(report.in("camera").front()->step, "look");

    // Corrected in the workspace, it plays; the manifest keeps the check (a warning: no problem left).
    ASSERT_TRUE(editor->selectStep(1));
    json pick = stepToJson(editor->sequence().steps[1]);
    pick["params"]["object"] = "ex-me-beam";
    ASSERT_TRUE(editor->editStep(pick));
    ASSERT_TRUE(editor->selectStep(2));
    ASSERT_TRUE(editor->removeStep());
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(editor->play()) << editor->statusText().toStdString();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed"));
    const json manifest = readJson(demos().manifestPath());
    ASSERT_TRUE(manifest.contains("validation")) << manifest.dump().substr(0, 400);
    EXPECT_TRUE(manifest["validation"]["ok"].get<bool>());
    EXPECT_GT(manifest["validation"]["checked"]["geometry"].get<int>(), 0);

    // Demo Studio does not start a demonstration of its library whose dataset is missing, and says which.
    const QString root = root_.path();
    writeJson(root + QStringLiteral("/demos/profiles/broken.json"),
              {{"format", kProfileFormat}, {"version", 1}, {"id", "broken"}, {"name", "Broken"}, {"sequence", "demos/sequences/broken.json"},
               {"data", {"examples/data/never-measured.csv (MEASURED)"}}, {"story", {{"problem", "p"}, {"calculate", "c"}, {"assumptions", "a"}}}});
    writeJson(root + QStringLiteral("/demos/sequences/broken.json"),
              {{"format", kSequenceFormat}, {"version", 1}, {"id", "broken"}, {"name", "Broken"},
               {"steps", {{{"id", "arrange"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}}}}});
    demos().setResourceRoot(root);
    ASSERT_TRUE(demos().library().errors.empty()) << demos().library().errors.front();
    ASSERT_TRUE(panel.selectProfile(QStringLiteral("broken")));
    EXPECT_FALSE(panel.run(false, false));
    EXPECT_FALSE(demos().isRunning());
    EXPECT_EQ(started.count(), 1);  // only the corrected run above
    const QString status = panel.statusText();
    EXPECT_NE(status.indexOf(QStringLiteral("Not started")), -1) << status.toStdString();
    EXPECT_NE(status.indexOf(QStringLiteral("never-measured.csv")), -1) << status.toStdString();
    EXPECT_FALSE(demos().lastValidation().ok());
    EXPECT_EQ(demos().lastValidation().in("datasets").size(), 1u);
}
