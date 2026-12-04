// The Laboratory panel in the real main window (RES-LAB-017): a study's files imported with
// their report, a dataset plotted, a comparison overlaid with its residual, a calibration
// job with estimates and identifiability, kept and validated on the study's other run, the
// report and an evidence summary. One file at a time with its whole report, the data's
// uncertainty band, the identifiability in numbers, a validation's numbers, the new material
// revision beside the original and the original record checked (RES-LAB-021).
#include "DocumentController.h"
#include "LaboratoryController.h"
#include "LaboratoryPanel.h"
#include "MainWindow.h"

#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

#include <gtest/gtest.h>

#include <filesystem>
#include <random>

using namespace resonant;
namespace fs = std::filesystem;

namespace {

class LaboratoryPanelTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        std::random_device rd;
        dir_ = fs::temp_directory_path() / ("resonant-labui-" + std::to_string(rd()));
        fs::create_directories(dir_);
        const fs::path source = fs::path(RESONANT_SOURCE_DIR) / "examples" / "laboratory";
        fs::copy_file(source / "a-resonator-frf.resonant", dir_ / "a-resonator-frf.resonant");
        fs::copy_file(source / "h-thermoelectric-bench.resonant", dir_ / "h-thermoelectric-bench.resonant");
        fs::copy_file(source / "c-thermal-slab.resonant", dir_ / "c-thermal-slab.resonant");
        fs::copy(source / "data", dir_ / "data", fs::copy_options::recursive);
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        ASSERT_TRUE(window_->openProjectFile(QString::fromStdString((dir_ / "a-resonator-frf.resonant").string())).ok());
        QTest::qWait(20);
    }
    void TearDown() override
    {
        window_->close();
        window_.reset();
        std::error_code ec;
        fs::remove_all(dir_, ec);
    }
    LaboratoryPanel& panel() { return window_->laboratoryPanel(); }
    fs::path dir_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(LaboratoryPanelTest, ImportCompareCalibrateValidateAndReport)
{
    ASSERT_EQ(panel().studyCount(), 1);
    EXPECT_TRUE(panel().studyText().contains("free length")) << panel().studyText().toStdString();
    panel().importStudyButton()->click();
    QTest::qWait(20);
    EXPECT_TRUE(panel().statusText().contains("accepted")) << panel().statusText().toStdString();
    ASSERT_EQ(panel().datasetCount(), 2);
    panel().selectDataset(0);
    EXPECT_EQ(panel().plottedPoints(), 161);
    EXPECT_EQ(panel().issueRows(), 0);  // a complete file: its import report lists no issue
    // Compare with the nominal model.
    panel().compareButton()->click();
    QTest::qWait(20);
    EXPECT_TRUE(panel().verdictText().contains("inconsistent")) << panel().verdictText().toStdString();
    EXPECT_EQ(panel().comparisonCurves(), 2);
    EXPECT_GT(panel().residualPoints(), 100);
    // Calibrate mass, stiffness and damping.
    for (const char* p : {"mass", "stiffness", "damping"})
        panel().setParameterEnabled(p, true);
    QSignalSpy ready(&window_->laboratory(), &LaboratoryController::calibrationReady);
    panel().calibrateButton()->click();
    ASSERT_TRUE(ready.wait(60000) || ready.count() > 0) << panel().calibrationText().toStdString();
    EXPECT_EQ(panel().estimateRows(), 3);
    EXPECT_TRUE(panel().estimate("stiffness").contains("identified")) << panel().estimate("stiffness").toStdString();
    EXPECT_TRUE(panel().calibrationText().contains("calibrated"));
    ASSERT_TRUE(panel().keepButton()->isEnabled());
    panel().keepButton()->click();
    QTest::qWait(20);
    ASSERT_TRUE(panel().validateButton()->isEnabled());
    panel().validateButton()->click();
    QTest::qWait(20);
    EXPECT_TRUE(panel().statusText().contains("validated within uncertainty")) << panel().statusText().toStdString();
    panel().reportButton()->click();
    QTest::qWait(20);
    EXPECT_TRUE(panel().reportText().contains("Identify the resonator")) << panel().reportText().toStdString();
    panel().explainButton()->click();
    QTest::qWait(20);
    EXPECT_TRUE(panel().reportText().contains("no model or parameter was changed"));
}

// A sweep (REQ-CHAT-20261128-009): the thermoelectric bench's load sweep against its model,
// drawn over the swept quantity rather than time.
TEST_F(LaboratoryPanelTest, ASweepIsComparedOverItsSweptQuantity)
{
    ASSERT_TRUE(window_->openProjectFile(QString::fromStdString((dir_ / "h-thermoelectric-bench.resonant").string())).ok());
    QTest::qWait(20);
    ASSERT_EQ(panel().studyCount(), 1);
    panel().importStudyButton()->click();
    QTest::qWait(20);
    ASSERT_EQ(panel().datasetCount(), 3) << panel().statusText().toStdString();
    panel().selectComparisonKind(QStringLiteral("sweep"));
    panel().compareButton()->click();
    QTest::qWait(20);
    EXPECT_EQ(panel().comparisonCurves(), 2) << panel().verdictText().toStdString();
    EXPECT_EQ(panel().comparisonAxis(), QStringLiteral("impedance (ohm)"));
    EXPECT_EQ(panel().residualPoints(), 25);
    // The nominal Seebeck coefficient and resistivity are not the generator's: the verdict says so.
    EXPECT_TRUE(panel().verdictText().contains("inconsistent")) << panel().verdictText().toStdString();
}

// Demonstration L's operations (REQ-CHAT-20261128-051, RES-LAB-021), one at a time on the heated sheet.
TEST_F(LaboratoryPanelTest, OneFileAtATimeFromImportToANewRevisionAndTheOriginalRecord)
{
    ASSERT_TRUE(window_->openProjectFile(QString::fromStdString((dir_ / "c-thermal-slab.resonant").string())).ok());
    QTest::qWait(20);
    ASSERT_EQ(panel().studyCount(), 1);
    EXPECT_TRUE(panel().showTab(QStringLiteral("data")));
    EXPECT_EQ(panel().currentTab(), QStringLiteral("dataTab"));
    EXPECT_FALSE(panel().showTab(QStringLiteral("nonsense")));
    // One file, its whole report; the data with twice their stated uncertainty either side.
    auto imported = panel().importFile(QStringLiteral("data/c-thermal-run1.csv"), QStringLiteral("calibration"));
    ASSERT_TRUE(imported) << imported.message();
    EXPECT_EQ(panel().datasetCount(), 1);
    const QString report = panel().importReportText();
    EXPECT_TRUE(report.contains(QString::fromStdString(imported.value()["sha256"].get<std::string>()))) << report.toStdString();
    EXPECT_TRUE(report.contains(QStringLiteral("not a physical measurement"))) << report.toStdString();
    EXPECT_TRUE(report.contains(QStringLiteral("to SI"))) << report.toStdString();
    EXPECT_TRUE(report.contains(QStringLiteral("0 errors"))) << report.toStdString();
    EXPECT_EQ(panel().plottedPoints(), 31);
    EXPECT_EQ(panel().dataCurves(), 3);  // the history and its band
    EXPECT_TRUE(panel().datasetText().contains(QStringLiteral("synthetic")));
    const QString calibrationData = panel().datasetWithRole(QStringLiteral("calibration"));
    ASSERT_FALSE(calibrationData.isEmpty());
    EXPECT_TRUE(panel().selectDatasetId(calibrationData));
    // The nominal model: inconsistent; the residual with its band.
    auto nominal = panel().compareStudy(QStringLiteral("transient"), calibrationData, false);
    ASSERT_TRUE(nominal) << nominal.message();
    EXPECT_TRUE(panel().verdictText().startsWith(QStringLiteral("inconsistent"))) << panel().verdictText().toStdString();
    EXPECT_EQ(panel().comparisonCurves(), 2);
    EXPECT_EQ(panel().residualCurves(), 3);
    EXPECT_FALSE(panel().compareStudy(QStringLiteral("transient"), calibrationData, true));  // nothing kept yet
    // The conductivity: estimated, identified, kept.
    QSignalSpy ready(&window_->laboratory(), &LaboratoryController::calibrationReady);
    QString why;
    EXPECT_FALSE(panel().calibrateParameters({QStringLiteral("no-such-parameter")}, &why));
    EXPECT_TRUE(why.contains(QStringLiteral("no parameter"))) << why.toStdString();
    ASSERT_TRUE(panel().calibrateParameters({QStringLiteral("mat-ex-lab-polymer.thermal.thermalConductivity")}, &why)) << why.toStdString();
    ASSERT_TRUE(ready.wait(60000) || ready.count() > 0) << panel().calibrationText().toStdString();
    EXPECT_EQ(panel().estimateRows(), 1);
    EXPECT_TRUE(panel().estimate(QStringLiteral("mat-ex-lab-polymer.thermal.thermalConductivity")).endsWith(QStringLiteral("identified")));
    EXPECT_TRUE(panel().calibrationText().contains(QStringLiteral("Singular values"))) << panel().calibrationText().toStdString();
    EXPECT_TRUE(panel().calibrationText().contains(QStringLiteral("relative standard error")));
    ASSERT_TRUE(panel().keepCalibration());
    const QString kept = panel().keptCalibration();
    ASSERT_FALSE(kept.isEmpty());
    // Three parameters: density and specific heat not identifiable, correlated, not kept.
    ready.clear();
    ASSERT_TRUE(panel().calibrateParameters({QStringLiteral("mat-ex-lab-polymer.thermal.thermalConductivity"), QStringLiteral("mat-ex-lab-polymer.thermal.density"),
                                             QStringLiteral("mat-ex-lab-polymer.thermal.specificHeat")}));
    ASSERT_TRUE(ready.wait(60000) || ready.count() > 0);
    EXPECT_EQ(panel().lastCalibration()["status"], "not identifiable");
    EXPECT_TRUE(panel().estimate(QStringLiteral("mat-ex-lab-polymer.thermal.density")).endsWith(QStringLiteral("not identifiable")));
    EXPECT_TRUE(panel().calibrationText().contains(QStringLiteral("density and specificHeat: -1"))) << panel().calibrationText().toStdString();
    EXPECT_EQ(panel().keptCalibration(), kept);
    // Validation on an independent run; its numbers beside the calibration.
    ASSERT_TRUE(panel().importFile(QStringLiteral("data/c-thermal-run2.csv"), QStringLiteral("validation")));
    auto validated = panel().validateKept();
    ASSERT_TRUE(validated) << validated.message();
    EXPECT_EQ(validated.value()["status"], "validated within uncertainty");
    EXPECT_TRUE(panel().calibrationText().contains(QStringLiteral("RMS residual"))) << panel().calibrationText().toStdString();
    // The residuals of the calibrated model on the independent run: consistent.
    auto calibrated = panel().compareStudy(QStringLiteral("transient"), panel().datasetWithRole(QStringLiteral("validation")), true);
    ASSERT_TRUE(calibrated) << calibrated.message();
    EXPECT_TRUE(panel().verdictText().startsWith(QStringLiteral("consistent"))) << panel().verdictText().toStdString();
    // A new material revision beside the original.
    auto applied = panel().applyKept();
    ASSERT_TRUE(applied) << applied.message();
    EXPECT_TRUE(panel().calibrationText().contains(QStringLiteral("New material"))) << panel().calibrationText().toStdString();
    EXPECT_TRUE(panel().calibrationText().contains(QStringLiteral("fitted")));
    EXPECT_TRUE(panel().calibrationText().contains(QStringLiteral("literature")));
    // The original record: checked, preserved; the button does the same.
    auto record = panel().checkOriginalRecord();
    ASSERT_TRUE(record) << record.message();
    EXPECT_TRUE(record.value()["preserved"].get<bool>()) << record.value().dump(1);
    panel().checkRecordButton()->click();
    QTest::qWait(20);
    EXPECT_TRUE(panel().reportText().startsWith(QStringLiteral("The original record is preserved."))) << panel().reportText().toStdString();
    ASSERT_TRUE(panel().generateReport());
    EXPECT_TRUE(panel().reportText().contains(QStringLiteral("applied as a new material revision"))) << panel().reportText().toStdString();
}

