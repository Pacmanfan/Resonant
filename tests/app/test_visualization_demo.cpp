// The Demo Studio driving the visualization engine (REQ-CHAT-20261128-030, RES-VIS-084..086): a
// demonstration imports the application's result into the workspace, adds a layer, changes its
// technique and colour map, probes the field, saves a presentation state, changes the view,
// restores the state and transitions to it - and its screenshots are deterministic: the same
// state gives the same pixels, a different colour map different ones.
#include "DemoController.h"
#include "MainWindow.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include "demo/Demo.h"

#include <QElapsedTimer>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <functional>

using namespace resonant::demo;
using nlohmann::json;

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

class VisualizationDemo : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        window_->demos().setOutputDirectory(out_.path());
    }
    void TearDown() override
    {
        if (window_->demos().isRunning())
            window_->demos().stop();
        waitUntil([&] { return !window_->demos().isRunning(); }, 30000);
        window_->close();
        window_.reset();
    }
    QString run(const json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "visualization-test"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        QSignalSpy finished(&window_->demos(), &DemoController::runFinished);
        if (!window_->demos().start(s.value()))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }, 600000))
            return QStringLiteral("timed out");
        return finished.front().at(0).toString();
    }
    json result(const std::string& step) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == step)
                return s.result;
        return {};
    }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

json step(const std::string& id, const std::string& action, json params)
{
    return {{"id", id}, {"action", action}, {"params", std::move(params)}};
}

}  // namespace

TEST_F(VisualizationDemo, ADemonstrationDrivesLayersProbesStatesAndDeterministicScreenshots)
{
    const json layer = {{"id", "pressure"}, {"name", "pressure"}, {"technique", "color-map"}, {"dataset", "acoustics/pressure"},
                        {"quantity", {{"derivation", "magnitude"}}}};
    const json steps = json::array({
        step("open", "open-project", {{"path", "examples/acoustics/b-linear-array.resonant"}}),
        step("camera", "camera", {{"preset", "front"}}),  // the field plane is the x-z plane: seen face on
        step("field", "run", {{"what", "acoustics.field"}, {"region", "ex-b-region"}}),
        step("import", "layers", {{"op", "import"}}),
        step("add", "layers", {{"op", "add"}, {"layer", layer}}),
        step("shot-a", "layers", {{"op", "screenshot"}}),
        step("shot-a2", "layers", {{"op", "screenshot"}}),
        step("probe", "layers", {{"op", "probe"}, {"at", {0.0, 0.0, 0.0}}}),
        step("save", "layers", {{"op", "save-state"}, {"name", "viridis"}}),
        step("grey", "layers", {{"op", "update"}, {"layer", "pressure"}, {"set", {{"scale", {{"colorMap", "gray"}}}}}}),
        step("shot-b", "layers", {{"op", "screenshot"}}),
        step("contours", "layers", {{"op", "technique"}, {"layer", "pressure"}, {"technique", "contours"}}),
        step("camera-2", "camera", {{"preset", "top"}}),
        step("restore", "layers", {{"op", "transition"}, {"name", "viridis"}, {"seconds", 2.0}}),
        step("shot-c", "layers", {{"op", "screenshot"}}),
    });
    ASSERT_EQ(run(steps), QStringLiteral("completed")) << window_->demos().lastRun().message;
    for (const StepRun& s : window_->demos().lastRun().steps)
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
    // The layer is drawn (a refusal would leave every screenshot the same).
    for (const auto& [id, why] : window_->visualization().problems())
        ADD_FAILURE() << "layer " << id << " not drawn: " << why;
    EXPECT_EQ(window_->visualization().drawnLayers().size(), 1u);
    EXPECT_NE(result("import")["datasets"].dump().find("acoustics/pressure"), std::string::npos);
    // Deterministic: the same state, the same pixels; another map, other pixels; the restored state, the first pixels again.
    const std::string a = result("shot-a")["digest"], a2 = result("shot-a2")["digest"], b = result("shot-b")["digest"], c = result("shot-c")["digest"];
    EXPECT_EQ(a.size(), 64u);
    EXPECT_EQ(a, a2);
    EXPECT_NE(a, b);
    EXPECT_EQ(a, c);
    // The probe read the field through the data model, with its unit.
    const json readings = result("probe")["readings"];
    ASSERT_FALSE(readings.empty());
    EXPECT_EQ(readings[0]["unit"], "Pa");
    // The workspace holds what the demonstration left: the restored colour map and the state.
    VisualizationWorkspace& w = window_->visualization();
    ASSERT_EQ(w.stack().layers().size(), 1u);
    EXPECT_EQ(w.stack().layers()[0].scale.colorMap, "viridis");
    EXPECT_EQ(w.states(), std::vector<std::string>{"viridis"});
    EXPECT_FALSE(w.transitioning());
    // An operation the action does not have is refused with the list of those it has.
    json out;
    EXPECT_FALSE(w.demoAction({{"op", "explode"}}, out, *window_));
}
