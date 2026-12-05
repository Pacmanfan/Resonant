// Demo W, the Vibrational Matter Fabricator, in the real main window (REQ-CHAT-20261130-019, RES-VMF-056..059): the
// `fabricator` action of Demo Studio runs the open project's Studio experiments in the background, shows a run with a
// panel of the run's own numbers and plays its span; what it cannot show is refused with the reason; and Demo W runs
// its three acts to completion with every number it shows taken from the runs, its verification passed and a capture
// of every act written.
//
// The demonstration's segments are played five hundred times faster (the documented hook
// RESONANT_WAVE_PLAYBACK_SCALE): the same code paths, no simulated time or result changes. Demo W calculates its five
// experiments when it runs (the bowl's and the assembly's take about a minute each, side by side).
#include "DemoController.h"
#include "FabricatorPresentationController.h"
#include "MainWindow.h"
#include "MatterFabricatorController.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include <QDir>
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
#include <set>

using namespace resonant;
using namespace resonant::demo;
using nlohmann::json;

namespace {

bool waitUntil(const std::function<bool()>& condition, int ms = 600000)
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

const json* quantityIn(const json& summary, const std::string& name)
{
    if (!summary.contains("quantities"))
        return nullptr;
    for (const json& q : summary["quantities"])  // the summary's own entries (a pointer into them stays valid)
        if (q.value("name", std::string()) == name)
            return &q;
    return nullptr;
}

class FabricatorDemo : public ::testing::Test {
protected:
    void SetUp() override
    {
        qputenv("RESONANT_WAVE_PLAYBACK_SCALE", "500");
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1280, 800);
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
    QString run(const QString& id)
    {
        QSignalSpy finished(&window_->demos(), &DemoController::runFinished);
        if (!window_->demos().startProfile(id, false))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }))
            return QStringLiteral("timed out");
        return finished.front().at(0).toString();
    }
    QString runSequence(const json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "fabricator-test"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        QSignalSpy finished(&window_->demos(), &DemoController::runFinished);
        if (!window_->demos().start(s.take(), nullptr, false))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }))
            return QStringLiteral("timed out");
        return finished.front().at(0).toString();
    }
    const StepRun* step(const std::string& id) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == id)
                return &s;
        return nullptr;
    }
    FabricatorPresentationController& fab() { return window_->fabricatorPresentation(); }
    bool layerVisible(const std::string& suffix)
    {
        VisualizationWorkspace* w = window_->matterFabricator().visualization();
        for (const auto& layer : w->stack().layers())
            if (layer.id.size() >= suffix.size() && layer.id.compare(layer.id.size() - suffix.size(), suffix.size(), suffix) == 0)
                return layer.visible;
        ADD_FAILURE() << "no layer " << suffix;
        return false;
    }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

json fabStep(const std::string& id, const json& params, int timeout = 120)
{
    return {{"id", id}, {"action", "fabricator"}, {"params", params}, {"timeoutSeconds", timeout}};
}

// The Studio example: a steel plate at its fifth mode (seconds), a bowl and a sculptor (not prepared here).
const json kOpen = {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/fabricator/studio.resonant"}}}};
const std::string kPlate = "steel-plate-mode-5";

}  // namespace

TEST_F(FabricatorDemo, TheActionPreparesShowsAndPlaysTheStudiosRuns)
{
    const json steps = {kOpen,
                        fabStep("prepare", {{"op", "prepare"}, {"experiments", {kPlate}}}),
                        fabStep("show", {{"op", "show"},
                                         {"experiment", kPlate},
                                         {"time", "start"},
                                         {"title", "Act I"},
                                         {"subtitle", "a plate"},
                                         {"quantities", {"mode", {{"name", "grains in the nodal band at the end"}, {"label", "in the band"}, {"percent", true}}}},
                                         {"hide", {"quiet-band"}},
                                         {"camera", {{"yaw", -90}, {"pitch", 80}, {"zoom", 2.0}, {"at", {0.4, 0.6}}}}}),
                        fabStep("play", {{"op", "play"}, {"from", "start"}, {"to", "end"}, {"seconds", 2.0}, {"title", "Act I again"}})};
    ASSERT_EQ(runSequence(steps), QStringLiteral("completed")) << window_->demos().lastRun().message;
    for (const StepRun& s : window_->demos().lastRun().steps)
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
    // The prepare step returned at once: the run is calculated in the background, and show waited for it.
    const StepRun* prepare = step("prepare");
    ASSERT_NE(prepare, nullptr);
    EXPECT_TRUE(prepare->result.value("background", false));
    const auto run = fab().runOf(kPlate);
    ASSERT_NE(run, nullptr) << fab().failureOf(kPlate);
    // What show reports is the run's own summary, number for number.
    const StepRun* shown = step("show");
    ASSERT_NE(shown, nullptr);
    EXPECT_EQ(shown->result["experiment"], kPlate);
    int compared = 0;
    for (const auto& [name, value] : shown->result["quantities"].items()) {
        const json* q = quantityIn(run->summary, name);
        ASSERT_NE(q, nullptr) << name;
        EXPECT_EQ(value, (*q)["value"]) << name;
        ++compared;
    }
    EXPECT_GE(compared, 10);
    EXPECT_EQ(shown->result["quantities"]["mode"], 5);
    // The panel draws the chosen quantities with their labels, the time with its phase, and the heading the play set.
    EXPECT_TRUE(fab().active());
    EXPECT_EQ(fab().shown(), kPlate);
    const QStringList rows = fab().panelRows();
    ASSERT_EQ(rows.size(), 2) << rows.join(QLatin1Char('|')).toStdString();
    EXPECT_TRUE(rows[0].startsWith(QStringLiteral("mode"))) << rows[0].toStdString();
    EXPECT_TRUE(rows[0].trimmed().endsWith(QStringLiteral("5"))) << rows[0].toStdString();
    EXPECT_TRUE(rows[1].startsWith(QStringLiteral("in the band"))) << rows[1].toStdString();
    EXPECT_TRUE(rows[1].trimmed().endsWith(QStringLiteral("%"))) << rows[1].toStdString();
    EXPECT_TRUE(fab().panelHeading().endsWith(QStringLiteral("computed in this run")));
    // The play ended at the run's end; the layer it was told to hide is not drawn, the others are.
    EXPECT_NEAR(fab().time(), run->endTime, 1e-9);
    EXPECT_TRUE(fab().timeRow().startsWith(QStringLiteral("t = "))) << fab().timeRow().toStdString();
    EXPECT_FALSE(layerVisible("quiet-band"));
    EXPECT_TRUE(layerVisible("grains"));
    EXPECT_TRUE(layerVisible("acceleration"));
    // Every colour map keeps the run's range over all frames: the colour bar states what each frame shows.
    for (const auto& layer : run->layers) {
        if (layer.technique == resonant::visualization::Technique::ColorMap)
            EXPECT_FALSE(layer.scale.automaticRange) << layer.id;
    }
    // Close removes the Studio's layers and the panel.
    fab().close();
    EXPECT_FALSE(fab().active());
    EXPECT_TRUE(window_->matterFabricator().layerIds().empty());
}

TEST_F(FabricatorDemo, WhatTheActionCannotDoIsRefusedWithTheReason)
{
    // A play before anything is shown, an unknown experiment, an unknown layer and an unknown operation: each step
    // fails with its reason, and the demonstration says which.
    const auto failureOf = [&](const json& bad) {
        const QString status = runSequence({kOpen, bad});
        EXPECT_NE(status, QStringLiteral("completed"));
        const StepRun* s = step(bad["id"].get<std::string>());
        return s ? s->message : std::string("(the step did not run)");
    };
    fab().close();
    EXPECT_NE(failureOf(fabStep("play", {{"op", "play"}, {"seconds", 1.0}})).find("no run is shown"), std::string::npos);
    EXPECT_NE(failureOf(fabStep("show", {{"op", "show"}, {"experiment", "no-such-experiment"}})).find("no-such-experiment"), std::string::npos);
    const std::string layer = failureOf(fabStep("hide", {{"op", "show"}, {"experiment", kPlate}, {"hide", {"sand"}}}));
    EXPECT_NE(layer.find("no layer 'sand'"), std::string::npos) << layer;
    EXPECT_NE(layer.find("grains"), std::string::npos) << "the run's layers are named: " << layer;
    EXPECT_NE(failureOf(fabStep("dance", {{"op", "dance"}})).find("unknown fabricator operation"), std::string::npos);
    const std::string phase = failureOf(fabStep("phase", {{"op", "show"}, {"experiment", kPlate}, {"time", "reconfigure"}}));
    EXPECT_NE(phase.find("no phase 'reconfigure'"), std::string::npos) << phase;
}

TEST_F(FabricatorDemo, DemoWRunsItsThreeActsWithTheRunsNumbers)
{
    const QString id = QStringLiteral("demo-w-vibrational-matter-fabricator");
    ASSERT_TRUE(window_->demos().library().find(id.toStdString())) << "the profile is not in the library";
    ASSERT_EQ(run(id), QStringLiteral("completed")) << window_->demos().lastRun().message;
    const auto& last = window_->demos().lastRun();
    for (const StepRun& s : last.steps)
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
    // The profile's verification: the pattern, the modes, the linear water, the cube assembled and turned.
    ASSERT_EQ(last.verification.size(), 6u);
    for (const json& v : last.verification)
        EXPECT_TRUE(v.value("passed", false)) << v.dump();
    // Every number a show step put in the panel is the run's: the five experiments, each from its own model.
    int shows = 0;
    std::set<std::string> experiments;
    for (const StepRun& s : last.steps) {
        if (s.action != "fabricator" || !s.result.contains("quantities") || !s.result.contains("experiment"))
            continue;
        const std::string experiment = s.result["experiment"].get<std::string>();
        const auto r = fab().runOf(experiment);
        ASSERT_NE(r, nullptr) << experiment;
        for (const auto& [name, value] : s.result["quantities"].items()) {
            const json* q = quantityIn(r->summary, name);
            ASSERT_NE(q, nullptr) << s.id << ": " << name;
            EXPECT_EQ(value, (*q)["value"]) << s.id << ": " << name;
        }
        experiments.insert(experiment);
        ++shows;
    }
    EXPECT_GE(shows, 8);
    EXPECT_EQ(experiments, (std::set<std::string>{"plate-square", "plate-disc", "bowl-second", "bowl-third", "vma-1"}));
    // Act I: two outlines, two modes, two patterns - most grains in the nodal band on the square plate.
    const auto square = fab().runOf("plate-square"), disc = fab().runOf("plate-disc");
    EXPECT_NE((*quantityIn(square->summary, "drive frequency"))["value"], (*quantityIn(disc->summary, "drive frequency"))["value"]);
    EXPECT_GE((*quantityIn(square->summary, "grains in the nodal band at the end"))["value"].get<double>(), 0.6);
    // Act II: the wall moves with the water at both singing modes, below the linear model's limit; droplets are stated
    // as not calculated, not drawn.
    for (const char* bowl : {"bowl-second", "bowl-third"}) {
        const auto b = fab().runOf(bowl);
        EXPECT_TRUE(std::any_of(b->fields.begin(), b->fields.end(), [](const auto& f) { return f.first == "fabricator/bowl/wall-motion"; })) << bowl;
        EXPECT_LT((*quantityIn(b->summary, "wave steepness k A"))["value"].get<double>(), 0.3) << bowl;
        EXPECT_NE(b->summary["notCalculated"].dump().find("droplets"), std::string::npos) << bowl;
    }
    // Act III: all eight beads placed, turned and placed again; the arrangement is not bonded.
    const auto cube = fab().runOf("vma-1");
    EXPECT_EQ((*quantityIn(cube->summary, "placed within the tolerance"))["value"], 8);
    EXPECT_EQ((*quantityIn(cube->summary, "placed after the reconfiguration"))["value"], 8);
    EXPECT_NE(cube->summary["notCalculated"].dump().find("consolidation"), std::string::npos);
    // The closing message, verbatim (Prompt 40 section 10).
    const std::string message =
        "We have moved from using sound to reveal the hidden geometry of vibration to using sound to manipulate and organize physical matter.";
    const StepRun* closing = step("message");
    ASSERT_NE(closing, nullptr);
    EXPECT_EQ(closing->caption, message);
    EXPECT_EQ(closing->narration.value("text", std::string()), message);
    // A capture of every act (RES-VMF-059).
    const QDir dir(window_->demos().runDirectory());
    for (const char* name : {"act-1-square-plate-pattern.png", "act-1-second-plate.png", "act-2-bowl-second-mode.png", "act-2-bowl-third-mode.png",
                             "act-3-cloud.png", "act-3-lattice.png", "act-3-assembly.png", "act-3-field-off.png", "closing-message.png"})
        EXPECT_TRUE(QFile::exists(dir.absoluteFilePath(QString::fromLatin1(name)))) << name;
}
