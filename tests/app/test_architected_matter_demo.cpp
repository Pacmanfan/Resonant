// Demonstration K, Architected Matter (REQ-CHAT-20261128-050, the ten scenes of REQ-CHAT-20261128-112), in the
// real main window: it runs from a clean state to completion on AP-1, every step done and every numerical
// criterion met - the unit cell resolved, resolved cells against the homogenized material, the optimization,
// the witness coupon calibrated and validated on synthetic runs, the conclusion; each matter step is an
// operation of the Matter panel (the 3D material view with its layer boundaries, interfaces and fields, the
// lattice registered in the visualization workspace, the Analyze, Explore, Manufacture and Compare tabs);
// its captions state their provenance; and a step on an architecture, a stack or a tab the project lacks,
// a manufacturability it does not find and a comparison of one architecture fail with the reason.
#include "DemoController.h"
#include "MainWindow.h"
#include "MatterPanel.h"
#include "VisualizationWorkspace.h"

#include "demo/Demo.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>

using namespace resonant;
using namespace resonant::demo;

namespace {

bool waitUntil(const std::function<bool()>& condition, int ms = 900000)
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

class ArchitectedMatterDemo : public ::testing::Test {
protected:
    void SetUp() override
    {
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
    QString finish(bool started)
    {
        if (!started)
            return QStringLiteral("not started");
        if (!waitUntil([&] { return spy_->count() == 1; }))
            return QStringLiteral("timed out");
        return spy_->front().at(0).toString();
    }
    QString runSequence(const nlohmann::json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "matter-test"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        spy_ = std::make_unique<QSignalSpy>(&window_->demos(), &DemoController::runFinished);
        return finish(window_->demos().start(s.take(), nullptr, false));
    }
    nlohmann::json stepResult(const std::string& id) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == id)
                return s.result;
        return {};
    }
    const StepRun* step(const std::string& id) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == id)
                return &s;
        return nullptr;
    }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
    std::unique_ptr<QSignalSpy> spy_;
};

const nlohmann::json kOpen = {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/matter/k-architected-panel.resonant"}}}};

nlohmann::json run(const std::string& id, const nlohmann::json& params)
{
    return {{"id", id}, {"action", "run"}, {"params", params}};
}

}  // namespace

TEST_F(ArchitectedMatterDemo, DemoKRunsFromACleanStateAndShowsEveryScene)
{
    ASSERT_NE(window_->demos().library().find("demo-k-architected-matter"), nullptr) << "the profile is not in the library";
    spy_ = std::make_unique<QSignalSpy>(&window_->demos(), &DemoController::runFinished);
    ASSERT_EQ(finish(window_->demos().startProfile(QStringLiteral("demo-k-architected-matter"), false)), QStringLiteral("completed"))
        << window_->demos().lastRun().message;
    const DemoRun& r = window_->demos().lastRun();
    for (const StepRun& s : r.steps) {
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
        if (!s.caption.empty()) {
            EXPECT_FALSE(s.provenance.empty()) << s.id;
        }
    }
    // Every numerical criterion was checked and met.
    ASSERT_TRUE(r.verification.is_array());
    EXPECT_GE(r.verification.size(), 12u);
    for (const auto& v : r.verification)
        EXPECT_TRUE(v.value("passed", false)) << v.dump();

    // Scenes 1-3: the body the solver builds, its layer boundaries and its three declared interfaces.
    EXPECT_GT(stepResult("material-view").value("elements", 0), 0);
    EXPECT_EQ(stepResult("interfaces-view")["interfaces"].size(), 3u);
    // The lattice inside the core in the visualization workspace, resolved and repeated.
    const auto ids = window_->visualization().registry().ids();
    const auto has = [&](const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    for (const char* id : {"matter/ap-graded/core-lattice/cell/phase", "matter/ap-graded/core-lattice/representative/phase",
                           "matter/ap-graded/core-lattice/component/thermal_conductivity", "matter/ap-fine/core-lattice/cell/thin-features"})
        EXPECT_TRUE(has(id)) << id;
    // Scene 2: the graded core's density and stiffness as fields of the body.
    EXPECT_EQ(stepResult("graded")["field"].value("key", std::string()), "property.density");
    // ... and the body's density and stiffness as datasets, drawn on a range that spans the core alone.
    for (const char* id : {"graded-data", "graded-modulus"}) {
        const nlohmann::json datasets = stepResult(id)["datasets"];
        EXPECT_NE(std::find(datasets.begin(), datasets.end(), "matter/ap-graded/st-panel/view"), datasets.end()) << id << ": " << datasets.dump();
    }
    // Scene 3: one cell, resolved, with its parameters.
    EXPECT_GE(stepResult("cell-report")["nominalFeature"].value("voxelsAcross", 0.0), 4.0);
    // Scene 5: the model's assumptions, the scale separation, and resolved blocks of cells against the
    // homogenized value, written out in the Explore tab.
    EXPECT_FALSE(stepResult("model")["assumptions"].empty());
    EXPECT_EQ(stepResult("separation")["criteria"][1].value("status", std::string()), "marginal");
    EXPECT_EQ(stepResult("finite")["finite"].size(), 2u);
    EXPECT_NE(window_->matterPanel().exploreText().indexOf(QStringLiteral("Homogenized (periodic cell)")), -1)
        << window_->matterPanel().exploreText().toStdString();
    // Scenes 4 and 6: the static and the thermal fields, the joints below the initiation of failure.
    EXPECT_EQ(stepResult("stress")["field"].value("key", std::string()), "stress.vonMises");
    EXPECT_EQ(stepResult("thermal")["field"].value("key", std::string()), "temperature");
    EXPECT_LT(stepResult("structure-run")["metrics"].value("maxFailureIndex", 2.0), 1.0);
    EXPECT_NEAR(stepResult("thermal-run")["metrics"].value("maxInterfaceJump", 0.0), 1e-4 * stepResult("thermal-run")["metrics"].value("heatFluxIn", 0.0), 1e-6);
    // Scene 7: AP-1 can be printed, the finer lattice cannot, and its thinnest strut is why.
    EXPECT_EQ(stepResult("make").value("status", std::string()), "feasible");
    EXPECT_EQ(stepResult("make-fine").value("status", std::string()), "infeasible");
    bool tooThin = false;
    const nlohmann::json fine = stepResult("make-fine");  // held: a reference into a temporary would dangle
    for (const auto& f : fine["findings"])
        tooThin = tooThin || (f.value("question", std::string()) == "feature-size" && f.value("status", std::string()) == "violated");
    EXPECT_TRUE(tooThin) << fine.dump().substr(0, 3000);
    // Scene 8: a set of candidates trading mass for stiffness, and the three architectures side by side at the
    // same mass, no single score.
    EXPECT_FALSE(stepResult("optimize")["candidates"].empty()) << stepResult("optimize").dump().substr(0, 600);
    const nlohmann::json m = stepResult("compare")["metrics"];
    EXPECT_EQ(m["manufacturing.status"].value("ap-fine", std::string()), "infeasible");
    EXPECT_DOUBLE_EQ(m["mass.perArea"].value("ap-graded", 0.0), m["mass.perArea"].value("ap-uniform", 1.0));
    EXPECT_LT(m["layered-solid.maxDisplacement"].value("ap-uniform", 1.0), m["layered-solid.maxDisplacement"].value("ap-graded", 0.0));
    // Scene 9: the coupon's synthetic runs calibrate the lower joint, an independent run validates it, and the
    // calibration becomes a revision of AP-1.
    EXPECT_NE(stepResult("lab-apply")["applied"].dump().find("matter-architecture"), std::string::npos) << stepResult("lab-apply").dump().substr(0, 600);
    // Scene 10: where the work stands; the coupon's validation counts as done.
    for (const auto& item : stepResult("conclusion-status")["items"])
        if (item.value("id", std::string()) == "validation")
            EXPECT_EQ(item.value("status", std::string()), "done");
    EXPECT_EQ(window_->matterPanel().currentTabTitle(), QStringLiteral("Workspace"));

    // The screenshots in the run folder.
    const QDir run(window_->demos().runDirectory());
    for (const char* shot : {"demo-k-1-material.png", "demo-k-2-graded.png", "demo-k-3-cell.png", "demo-k-4-stress.png", "demo-k-4-thermal.png",
                             "demo-k-5-resolved-homogenized.png", "demo-k-6-interfaces.png", "demo-k-7-too-thin.png", "demo-k-8-tradeoff.png",
                             "demo-k-8-compare.png", "demo-k-9-correlation.png", "demo-k-10-conclusion.png"})
        EXPECT_TRUE(QFile::exists(run.absoluteFilePath(QStringLiteral("screenshots/%1").arg(QString::fromLatin1(shot)))) ||
                    QFile::exists(run.absoluteFilePath(QString::fromLatin1(shot))))
            << shot;
}

TEST_F(ArchitectedMatterDemo, MatterStepsFailWithTheReason)
{
    // An architecture the project lacks.
    EXPECT_EQ(runSequence({kOpen, run("x", {{"what", "matter.analyze"}, {"architecture", "ap-none"}, {"analysis", "layered-solid"}})}), QStringLiteral("failed"));
    EXPECT_NE(step("x")->message.find("no architecture 'ap-none'"), std::string::npos) << step("x")->message;
    // A stack it lacks.
    EXPECT_EQ(runSequence({kOpen, run("x", {{"what", "matter.view"}, {"architecture", "ap-graded"}, {"stack", "st-none"}, {"field", ""}})}), QStringLiteral("failed"));
    EXPECT_NE(step("x")->message.find("no stack 'st-none'"), std::string::npos) << step("x")->message;
    // A manufacturability the report does not find.
    EXPECT_EQ(runSequence({kOpen, run("x", {{"what", "matter.manufacturability"}, {"architecture", "ap-fine"}, {"status", "feasible"}})}), QStringLiteral("failed"));
    EXPECT_NE(step("x")->message.find("'infeasible'"), std::string::npos) << step("x")->message;
    // A comparison needs two architectures.
    EXPECT_EQ(runSequence({kOpen, run("x", {{"what", "matter.compare"}, {"architectures", {"ap-graded"}}})}), QStringLiteral("failed"));
    // A tab the panel lacks, and an evaluation the service refuses.
    EXPECT_EQ(runSequence({kOpen, run("x", {{"what", "matter.evaluate"}, {"architecture", "ap-graded"}, {"operation", "scale-separation"}, {"tab", "Nowhere"}})}),
              QStringLiteral("failed"));
    EXPECT_NE(step("x")->message.find("no tab 'Nowhere'"), std::string::npos) << step("x")->message;
    EXPECT_EQ(runSequence({kOpen, run("x", {{"what", "matter.evaluate"}, {"architecture", "ap-graded"}, {"operation", "scale-separation"}})}), QStringLiteral("failed"));
    EXPECT_NE(step("x")->message.find("refused"), std::string::npos) << step("x")->message;
    // A view of a field the stack has.
    EXPECT_EQ(runSequence({kOpen, run("v", {{"what", "matter.view"}, {"architecture", "ap-graded"}, {"stack", "st-panel"}, {"field", "property.density"}})}),
              QStringLiteral("completed"))
        << window_->demos().lastRun().message;
    EXPECT_EQ(stepResult("v")["field"].value("key", std::string()), "property.density");
    EXPECT_EQ(window_->matterPanel().currentTabTitle(), QStringLiteral("3D View"));
}
