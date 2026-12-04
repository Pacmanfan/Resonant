// Visualization choreography in the running application (RES-DEMO-026, REQ-CHAT-20261128-038): a
// demonstration changes what the visualization workspace shows while it runs - a layer's opacity
// moved frame by frame, a layer faded out, a spotlight on one field and switched off again, a
// comparison of two saved states wiped across the window with their names, the views checked to show
// one time from one source with readouts, an ensemble of layers added together or not at all. The
// field is calculated by the run; on the frame clock times are counted in frames.
#include "DemoController.h"
#include "LayerAnimator.h"
#include "MainWindow.h"
#include "PythonSession.h"
#include "TransitionOverlay.h"
#include "VisualizationWorkspace.h"

#include <QElapsedTimer>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <map>

using namespace resonant;
using namespace resonant::demo;
namespace vis = resonant::visualization;
using json = nlohmann::json;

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

double smooth(double s)
{
    s = std::clamp(s, 0.0, 1.0);
    return s * s * s * (s * (6.0 * s - 15.0) + 10.0);
}

json step(const std::string& id, const std::string& action, json params)
{
    return {{"id", id}, {"action", action}, {"params", std::move(params)}};
}

class VisualizationChoreographyTest : public ::testing::Test {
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
        // At their written tempo (other tests of this process may speed demonstrations up).
        demos().layerAnimator().setTimeScale(1.0);
        demos().transitionOverlay().setTimeScale(1.0);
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
    VisualizationWorkspace& workspace() { return window_->visualization(); }
    QString run(const json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "choreography"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        if (!demos().start(s.value()))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }, 600000))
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

const json kPressure = {{"id", "pressure"}, {"name", "pressure"}, {"technique", "color-map"}, {"dataset", "acoustics/pressure"},
                        {"quantity", {{"derivation", "magnitude"}}}};
const json kLevels = {{"id", "levels"}, {"name", "levels"}, {"technique", "contours"}, {"dataset", "acoustics/pressure"},
                      {"quantity", {{"derivation", "magnitude"}}}};

}  // namespace

TEST_F(VisualizationChoreographyTest, ADemonstrationChoreographsTheLayersFrameByFrame)
{
    const double fps = 10.0;
    demos().setFrameRate(fps);
    demos().setClock(RecordingClock::Frames);
    // What each frame of the steps shows: the pressure layer's opacity, the wipe's edge.
    std::map<std::string, std::vector<double>> seen;
    std::map<std::string, json> after;  // the stack when each step had ended
    const auto stepId = [this] { return demos().currentStep() >= 0 && demos().currentStep() < demos().stepCount() ? demos().sequence().steps[static_cast<size_t>(demos().currentStep())].id : std::string(); };
    QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [&](int, double) {
        if (!demos().isRunning())
            return;
        const std::string id = stepId();
        if (id == "fade")
            seen[id].push_back(workspace().stack().find("pressure")->opacity);
        if (id == "compare")
            seen[id].push_back(demos().transitionOverlay().wipeEdge());
    });
    QObject::connect(&demos(), &DemoController::stepFinished, window_.get(), [&](int index, bool, const QString&) {
        after[demos().sequence().steps[static_cast<size_t>(index)].id] = workspace().stack().toJson();
    });
    const json steps = json::array({
        step("open", "open-project", {{"path", "examples/acoustics/b-linear-array.resonant"}}),
        step("camera", "camera", {{"preset", "front"}}),
        step("field", "run", {{"what", "acoustics.field"}, {"region", "ex-b-region"}}),
        step("import", "layers", {{"op", "import"}}),
        step("both", "layers", {{"op", "ensemble"}, {"replace", true}, {"layers", {kPressure, kLevels}}}),
        step("fade", "layers", {{"op", "animate"}, {"layer", "pressure"}, {"set", {{"opacity", 0.2}}}, {"seconds", 1.0}}),
        step("lift", "layers", {{"op", "animate"}, {"layer", "pressure"}, {"set", {{"opacity", 1.0}}}, {"seconds", 0.0}}),
        step("spot", "layers", {{"op", "spotlight"}, {"layers", {"pressure"}}, {"dim", 0.0}, {"seconds", 0.5}}),
        step("unspot", "layers", {{"op", "spotlight"}, {"off", true}, {"seconds", 0.5}}),
        step("save-a", "layers", {{"op", "save-state"}, {"name", "viridis"}}),
        step("grey", "layers", {{"op", "update"}, {"layer", "pressure"}, {"set", {{"scale", {{"colorMap", "gray"}}}}}}),
        step("save-b", "layers", {{"op", "save-state"}, {"name", "gray"}}),
        step("compare", "layers", {{"op", "compare"}, {"from", "viridis"}, {"to", "gray"}, {"mode", "wipe"}, {"seconds", 1.0}, {"labels", {"Viridis", "Gray"}}}),
        step("sync", "layers", {{"op", "sync"}, {"time", 0.0}, {"readouts", {{0.0, 0.0, 0.0}}}}),
    });
    const QString status = run(steps);
    ASSERT_EQ(status, QStringLiteral("completed")) << demos().lastRun().message;
    // The ensemble: both layers, added together.
    EXPECT_EQ(stepRun("both")->result["layers"].size(), 2u);
    EXPECT_EQ(stepRun("both")->result["techniques"], json({"color-map", "contours"}));
    // The fade: frame n of its second shows the opacity (n + 1) / fps of the way, eased.
    const std::vector<double>& fade = seen["fade"];
    ASSERT_GE(fade.size(), 10u);
    for (size_t n = 0; n < 10; ++n)
        EXPECT_NEAR(fade[n], 1.0 + (0.2 - 1.0) * smooth((n + 1.0) / fps), 1e-9) << "frame " << n;
    EXPECT_EQ(stepRun("fade")->result["transitions"][0]["interpolated"], json({"opacity"}));
    // The spotlight hid the contours; switched off, it brought them back as they were.
    const auto layerIn = [](const json& stack, const std::string& id) {
        for (const json& l : stack["layers"])
            if (l["id"] == id)
                return l;
        return json();
    };
    EXPECT_FALSE(layerIn(after["spot"], "levels")["visible"].get<bool>());
    EXPECT_TRUE(layerIn(after["spot"], "pressure")["visible"].get<bool>());
    EXPECT_TRUE(layerIn(after["unspot"], "levels")["visible"].get<bool>());
    EXPECT_EQ(layerIn(after["unspot"], "levels"), layerIn(after["lift"], "levels"));
    // The comparison: the edge across the window, eased, then the second state's colour map.
    const std::vector<double>& wipe = seen["compare"];
    ASSERT_GE(wipe.size(), 9u);
    for (size_t n = 0; n < 9; ++n)
        EXPECT_NEAR(wipe[n], smooth((n + 1.0) / fps), 1e-9) << "frame " << n;
    EXPECT_EQ(workspace().stack().find("pressure")->scale.colorMap, "gray");
    // The views at one time, from one source, with a readout.
    const json sync = stepRun("sync")->result;
    EXPECT_TRUE(sync["sync"]["ok"].get<bool>()) << sync.dump();
    EXPECT_EQ(sync["sync"]["views"].size(), 2u);
    ASSERT_EQ(sync["readouts"].size(), 1u);
    EXPECT_FALSE(sync["readouts"][0]["readings"].empty());
    EXPECT_FALSE(demos().layerAnimator().frameLocked());
}

TEST_F(VisualizationChoreographyTest, WhatWouldChangeTheDataOrDisagreeIsRefused)
{
    ASSERT_EQ(run(json::array({step("open", "open-project", {{"path", "examples/acoustics/b-linear-array.resonant"}}),
                                step("field", "run", {{"what", "acoustics.field"}, {"region", "ex-b-region"}}),
                                step("import", "layers", {{"op", "import"}}), step("add", "layers", {{"op", "add"}, {"layer", kPressure}})})),
              QStringLiteral("completed"));
    const size_t layers = workspace().stack().layers().size();
    // An ensemble with a layer that cannot draw its data adds nothing.
    json volume = kLevels;
    volume["id"] = "cloud";
    volume["technique"] = "volume";
    EXPECT_EQ(run(json::array({step("both", "layers", {{"op", "ensemble"}, {"layers", {kLevels, volume}}})})), QStringLiteral("failed"));
    EXPECT_NE(stepRun("both")->message.find("cloud"), std::string::npos) << stepRun("both")->message;
    EXPECT_EQ(workspace().stack().layers().size(), layers);
    // An animation never changes a layer's data.
    json other = {{"op", "animate"}, {"layer", "pressure"}, {"set", {{"dataset", "acoustics/other"}}}, {"seconds", 1.0}};
    auto refused = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "x"}, {"steps", {step("data", "layers", other)}}});
    EXPECT_FALSE(refused.ok());
    // Views that must show a source they do not show: the step fails and says so.
    EXPECT_EQ(run(json::array({step("sync", "layers", {{"op", "sync"}, {"time", 0.0}, {"source", "a measurement"}})})), QStringLiteral("failed"));
    EXPECT_NE(stepRun("sync")->message.find("do not agree"), std::string::npos) << stepRun("sync")->message;
    // A comparison needs both states, a spotlight off needs a spotlight on.
    EXPECT_EQ(run(json::array({step("cmp", "layers", {{"op", "compare"}, {"from", "a"}, {"to", "b"}, {"seconds", 1.0}})})), QStringLiteral("failed"));
    EXPECT_EQ(run(json::array({step("off", "layers", {{"op", "spotlight"}, {"off", true}})})), QStringLiteral("failed"));
    EXPECT_NE(stepRun("off")->message.find("no spotlight"), std::string::npos);
}
