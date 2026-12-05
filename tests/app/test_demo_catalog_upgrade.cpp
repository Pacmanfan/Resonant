// Demonstrations A-H upgraded (REQ-CHAT-20261128-047, RES-DEMO-009) as they run: Demo G validates
// its calibration on the repeat run's dataset, not the calibration's, and its checks pass; Demo B
// keeps each field under its own name and compares them; the numbers the acoustic and antenna
// steps record are those of the results shown. (Every bundled demonstration runs to completion,
// its checks included, in DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults.)
#include "DemoController.h"
#include "MainWindow.h"
#include "PythonSession.h"
#include "VisualizationWorkspace.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <functional>

using namespace resonant::demo;
using json = nlohmann::json;

namespace {

bool waitUntil(const std::function<bool()>& condition, int ms = 300000)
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

class DemoCatalogUpgradeTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(out_.path());
        demos().setUserDemonstrationsDirectory(out_.path() + QStringLiteral("/demonstrations"));
    }
    void TearDown() override
    {
        if (demos().isRunning())
            demos().stop();
        waitUntil([&] { return !demos().isRunning(); }, 30000);
        window_->pythonSession().stop();
        window_->close();
        window_.reset();
    }
    DemoController& demos() { return window_->demos(); }
    QString run(const QString& id)
    {
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        if (!demos().startProfile(id))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }))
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

}  // namespace

TEST_F(DemoCatalogUpgradeTest, DemonstrationGValidatesItsCalibrationOnTheRepeatRunNotOnItsOwnData)
{
    ASSERT_EQ(run(QStringLiteral("demo-g-experimental-correlation")), QStringLiteral("completed")) << demos().lastRun().message;
    const json calibrationData = result("lab-import")["report"]["datasets"], validationData = result("lab-validate")["datasets"];
    ASSERT_EQ(calibrationData.size(), 1u);
    ASSERT_FALSE(validationData.empty());
    for (const json& d : validationData)
        EXPECT_NE(d, calibrationData[0]) << "the validation used the calibration's dataset";
    EXPECT_EQ(result("lab-calibrate")["status"], "calibrated");
    EXPECT_EQ(result("lab-validate")["status"], "validated within uncertainty");
    // The first run comes from the network analyser's Touchstone file and is compared before the calibration
    // (REQ-CHAT-20261204-007): the data sheet's values are inconsistent with it, the generating parameters are not.
    EXPECT_EQ(result("lab-import")["report"]["format"], "touchstone");
    EXPECT_EQ(result("lab-compare-data-sheet")["verdict"].get<std::string>().rfind("inconsistent", 0), 0u) << result("lab-compare-data-sheet").dump();
    EXPECT_EQ(result("lab-compare")["verdict"], "consistent within the combined uncertainty") << result("lab-compare").dump();
    EXPECT_EQ(result("lab-compare")["parameters"]["sheet.permittivity"], 4.2);
    EXPECT_EQ(result("lab-compare")["points"], 201);
    // Its numerical checks ran and passed: the comparison at, and the calibrated values against, those the synthetic
    // data were made with, and the validation.
    const json& checks = demos().lastRun().verification;
    ASSERT_EQ(checks.size(), 4u);
    for (const json& c : checks)
        EXPECT_TRUE(c.value("passed", false)) << c.dump();
}

TEST_F(DemoCatalogUpgradeTest, DemonstrationBKeepsBothFieldsAndComparesThem)
{
    ASSERT_EQ(run(QStringLiteral("demo-b-acoustic-focusing")), QStringLiteral("completed")) << demos().lastRun().message;
    for (const StepRun& s : demos().lastRun().steps)
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
    EXPECT_EQ(result("in-phase-import")["named"], json::array({"acoustics/in-phase/pressure"}));
    EXPECT_EQ(result("focused-import")["named"], json::array({"acoustics/focused/pressure"}));
    EXPECT_EQ(result("compare")["mode"], "wipe");
    // Two fields, two maxima: the focus is stronger than the beam, and it lies at the target.
    const double inPhase = result("uniform")["farPeakPa"], focused = result("focused")["farPeakPa"];
    EXPECT_GT(focused, inPhase);
    EXPECT_NEAR(result("focused")["pointsPa"]["demo-b-focus"].get<double>(), 299.114, 3.0);  // the coherent sum at the target
    EXPECT_LT(result("focused")["farPeakPointM"][2].get<double>(), 0.05);  // the focal shift: the maximum lies before the target
    // Beside the elements (inside their near field) the pressure is higher still: the far peak excludes it.
    EXPECT_GE(result("focused")["maxPressurePa"].get<double>(), focused);
    EXPECT_NEAR(result("focused")["nearFieldM"].get<double>(), 343.2 / 40000.0, 1e-4);
    EXPECT_GT(result("focused")["gridSpacingM"].get<double>(), 0.0);
    // The layer shows the focused field from its own dataset; the in-phase one is still registered.
    VisualizationWorkspace& w = window_->visualization();
    EXPECT_NE(w.registry().field("acoustics/in-phase/pressure"), nullptr);
    EXPECT_NE(w.registry().field("acoustics/focused/pressure"), nullptr);
    for (const auto& [id, why] : w.problems())
        ADD_FAILURE() << "layer " << id << " not drawn: " << why;
}

TEST_F(DemoCatalogUpgradeTest, TheAntennaStepRecordsTheNumbersOfItsReport)
{
    ASSERT_EQ(run(QStringLiteral("demo-e-rf-antennas")), QStringLiteral("completed")) << demos().lastRun().message;
    const json a = result("analyse");
    ASSERT_TRUE(a.contains("directivity")) << a.dump();
    EXPECT_NEAR(a["directivity"].get<double>(), 1.643, 0.02);
    EXPECT_NEAR(a["inputOhm"][0].get<double>(), 73.1, 1.5);
    EXPECT_NEAR(a["frequencyHz"].get<double>(), 1e9, 1.0);
}
