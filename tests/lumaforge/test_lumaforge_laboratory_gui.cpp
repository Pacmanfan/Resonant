// LumaForge's Laboratory window (REQ-CHAT-20261206-028; RES-LUMA-032, RES-LUMA-033, RES-OFAB-009,
// RES-OFAB-010): opened from the diffractive designer's step 9, an experiment created from the
// design with its prediction, measurement files imported and analysed against the prediction with
// the measured, predicted and difference pictures, the making recorded as a revision, the report
// exported, two experiments compared, and the eight calibration steps up to the calibration's
// second revision. Driven through the window's controls and methods.
//
// The measurement files are SYNTHETIC (written by the test from the prediction, imported with
// provenance "synthetic"); nothing here was made or measured on a bench.
#include "DemoViewWidget.h"
#include "DiffractiveWorkspace.h"
#include "FabricationWorkspace.h"
#include "HomeScreen.h"
#include "LumaLaboratory.h"
#include "LaboratoryWindow.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "ui_DiffractiveWorkspace.h"
#include "ui_FabricationWorkspace.h"
#include "ui_HomeScreen.h"
#include "ui_LaboratoryWindow.h"

#include "optics/OpticalMeasurement.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBrowser>
#include <QToolButton>

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

using namespace lumaforge;
using nlohmann::json;
namespace optics = resonant::optics;

namespace {

void screenshot(QWidget* widget, const char* name)
{
    const QByteArray dir = qgetenv("LUMAFORGE_SCREENSHOT_DIR");
    if (!dir.isEmpty() && widget) {
        QTest::qWait(50);
        widget->grab().save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    }
}

// The run's own fabrication library folder, never the user's.
struct LibraryFolder {
    QTemporaryDir dir;
    LibraryFolder() { qputenv("LUMAFORGE_FABRICATION_DIR", dir.filePath(QStringLiteral("library")).toLocal8Bit()); }
    ~LibraryFolder() { qunsetenv("LUMAFORGE_FABRICATION_DIR"); }
};

bool writeFile(const QString& path, const std::string& bytes)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes.data(), qint64(bytes.size())) == qint64(bytes.size());
}

// A 16-bit PGM (first row the top).
std::string pgm16(const optics::Raster& r)
{
    double peak = 1e-300;
    for (double v : r.v)
        peak = std::max(peak, v);
    std::string s = "P5\n" + std::to_string(r.nx) + " " + std::to_string(r.ny) + "\n65535\n";
    for (int j = r.ny - 1; j >= 0; --j)
        for (int i = 0; i < r.nx; ++i) {
            const auto v = static_cast<unsigned>(std::lround(std::clamp(r.at(i, j) / peak * 60000.0, 0.0, 65535.0)));
            s.push_back(char(v >> 8));
            s.push_back(char(v & 0xff));
        }
    return s;
}

// A synthetic camera frame of the experiment's predicted orders on a screen `distance` away.
optics::Raster cameraOfOrders(const json& experiment, double distance, double pixel, int nx, int ny)
{
    optics::Raster r(nx, ny, 0.002);
    for (const json& o : experiment["prediction"]["simulation"]["orders"]) {
        if (!o.value("propagating", false) || o.value("efficiency", 0.0) < 1e-4)
            continue;
        const double sx = std::sin(o.value("angleX", 0.0)), sy = std::sin(o.value("angleY", 0.0));
        const double sz = std::sqrt(1.0 - sx * sx - sy * sy);
        const double x = 0.5 * nx + distance * sx / sz / pixel, y = 0.5 * ny + distance * sy / sz / pixel;
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
                r.at(i, j) += o.value("efficiency", 0.0) * std::exp(-(std::pow(i + 0.5 - x, 2) + std::pow(j + 0.5 - y, 2)) / (2.0 * 2.5 * 2.5));
    }
    return r;
}

}  // namespace

TEST(LumaForgeDiffractiveGui, TheLaboratoryRecordsMeasuresAnalysesComparesAndCalibrates)
{
    LibraryFolder library;
    ASSERT_TRUE(library.dir.isValid());
    QTemporaryDir out;
    ASSERT_TRUE(out.isValid());
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1360, 900);
    window.show();
    // The home screen offers the Laboratory with or without a project.
    EXPECT_TRUE(window.home()->ui().experimentButton->isEnabled());
    ASSERT_TRUE(window.newDesign(QStringLiteral("diffractive")));
    DiffractiveWorkspace* d = window.diffractiveWorkspace();
    ASSERT_NE(d, nullptr);
    ASSERT_TRUE(d->setGoal(QStringLiteral("grating"))) << d->lastError().toStdString();
    // The process, the device and the material, chosen in Fabrication Engineering.
    window.showFabrication();
    FabricationWorkspace* f = window.fabricationWorkspace();
    ASSERT_NE(f, nullptr);
    ASSERT_TRUE(f->choose(QStringLiteral("uv-laser"), QStringLiteral("uv-laser-generic"), QStringLiteral("pmma"))) << f->lastError().toStdString();

    // Step 9 opens the Laboratory; the designer stays on its step.
    const int stepBefore = d->currentStep();
    ASSERT_EQ(d->ui().stepList->count(), int(DiffractiveWorkspace::StepCount) + 1);
    EXPECT_TRUE(d->ui().stepList->item(DiffractiveWorkspace::StepCount)->flags() & Qt::ItemIsEnabled);
    d->ui().stepList->setCurrentRow(DiffractiveWorkspace::StepCount);
    QApplication::processEvents();
    EXPECT_EQ(d->currentStep(), stepBefore);
    LaboratoryWindow* lab = window.laboratoryWindow();
    ASSERT_NE(lab, nullptr);
    EXPECT_TRUE(lab->isVisible());
    lab->resize(1360, 960);
    Ui::LaboratoryWindow& ui = lab->ui();
    EXPECT_EQ(ui.experimentList->count(), 0);
    EXPECT_FALSE(ui.introLabel->text().isEmpty());
    EXPECT_TRUE(ui.detailsView->toPlainText().contains(QStringLiteral("No experiment yet")));
    EXPECT_FALSE(ui.recordBody->isVisible());  // progressive disclosure: the record's fields are folded

    // An experiment from the design, with its prediction.
    ASSERT_TRUE(lab->createExperiment(QStringLiteral("Grating, coupon 1")));
    ASSERT_TRUE(lab->waitForResult(240000)) << lab->lastError().toStdString();
    ASSERT_EQ(ui.experimentList->count(), 1);
    const QString first = lab->currentExperiment();
    EXPECT_TRUE(first.startsWith(QStringLiteral("exp-")));
    EXPECT_TRUE(ui.detailsView->toPlainText().contains(QStringLiteral("Grating, coupon 1")));
    json e = lab->experiment();
    ASSERT_TRUE(e.is_object());
    EXPECT_EQ(e["device"]["id"], "uv-laser-generic");
    EXPECT_FALSE(e["prediction"]["views"].empty());
    screenshot(lab, "laboratory-experiment");

    // A synthetic camera frame of the orders, imported and analysed against the prediction.
    ui.tabs->setCurrentWidget(ui.measurementsTab);
    const QString frame = out.filePath(QStringLiteral("orders.pgm"));
    ASSERT_TRUE(writeFile(frame, pgm16(cameraOfOrders(e, 0.02, 5e-6, 1400, 80))));
    ui.provenanceCombo->setCurrentIndex(ui.provenanceCombo->findData(QStringLiteral("synthetic")));
    ui.pixelPitchSpin->setValue(5.0);
    ASSERT_TRUE(lab->importMeasurement(frame)) << lab->lastError().toStdString();
    ASSERT_EQ(ui.measurementsTable->rowCount(), 1);
    EXPECT_EQ(ui.measurementsTable->item(0, 3)->text(), QStringLiteral("synthetic"));
    ASSERT_TRUE(lab->setAnalysis(QStringLiteral("orders"), QStringLiteral("m1")));
    EXPECT_TRUE(ui.distanceSpin->isVisible());
    EXPECT_FALSE(ui.valueSpin->isVisible());
    ui.distanceSpin->setValue(20.0);
    ASSERT_TRUE(lab->analyze());
    ASSERT_TRUE(lab->waitForResult(240000)) << lab->lastError().toStdString();
    const QString orders = ui.analysisView->toPlainText();
    EXPECT_TRUE(orders.contains(QStringLiteral("periodX"))) << orders.toStdString();
    EXPECT_TRUE(orders.contains(QStringLiteral("synthetic")));
    ASSERT_EQ(lab->viewWidgets().size(), 3u);
    EXPECT_TRUE(lab->viewWidgets()[0]->hasView());
    EXPECT_TRUE(lab->viewWidgets()[1]->hasView());
    screenshot(lab, "laboratory-orders");

    // The predicted far field, displaced, as a synthetic grid: the reconstruction's error map.
    const LumaProject& p = window.controller().project();
    auto predicted = predictedRaster(lab->experiment(), "far-field", [&p](const std::string& path) -> const std::string* {
        const auto it = p.blobs.find(path);
        return it == p.blobs.end() ? nullptr : &it->second;
    });
    ASSERT_TRUE(predicted) << predicted.message();
    const QString grid = out.filePath(QStringLiteral("far-field.csv"));
    ASSERT_TRUE(writeFile(grid, optics::measurementGridCsv(optics::translated(predicted.value(), 2.0, 1.0), {{"provenance", "synthetic"}})));
    ui.pixelPitchSpin->setValue(0.0);
    ASSERT_TRUE(lab->importMeasurement(grid)) << lab->lastError().toStdString();
    ASSERT_TRUE(lab->setAnalysis(QStringLiteral("reconstruction"), QStringLiteral("m2")));
    ui.viewCombo->setCurrentIndex(ui.viewCombo->findData(QStringLiteral("far-field")));
    ASSERT_TRUE(lab->analyze());
    ASSERT_TRUE(lab->waitForResult(240000)) << lab->lastError().toStdString();
    EXPECT_TRUE(lab->viewWidgets()[2]->hasView());
    EXPECT_TRUE(ui.analysisView->toPlainText().contains(QStringLiteral("ncc")));
    screenshot(lab, "laboratory-reconstruction");

    // The making recorded: a new revision, the earlier ones in the history.
    ui.tabs->setCurrentWidget(ui.experimentsTab);
    ui.recordToggle->click();
    EXPECT_TRUE(ui.recordBody->isVisible());
    const int revision = lab->experiment()["revision"];
    ui.fabricationDateEdit->setText(QStringLiteral("2026-12-07"));
    ui.processSettingsEdit->setText(QStringLiteral("power = 0.8; speed = 0.05; passes = 2"));
    ui.summaryEdit->setText(QStringLiteral("made on the UV laser"));
    ASSERT_TRUE(lab->saveRecord()) << lab->lastError().toStdString();
    e = lab->experiment();
    EXPECT_EQ(e["revision"], revision + 1);
    EXPECT_EQ(e["processSettings"]["passes"], 2.0);
    EXPECT_EQ(e["history"].size(), std::size_t(revision));
    EXPECT_FALSE(lab->saveRecord());  // nothing changed
    screenshot(lab, "laboratory-record");
    ASSERT_TRUE(lab->exportReport(out.path())) << lab->lastError().toStdString();
    for (const json& file : lab->lastResult()["files"])
        EXPECT_TRUE(QFileInfo::exists(QString::fromStdString(file.get<std::string>())));

    // A second experiment, compared side by side.
    ASSERT_TRUE(lab->createExperiment(QStringLiteral("Grating, coupon 2")));
    ASSERT_TRUE(lab->waitForResult(240000)) << lab->lastError().toStdString();
    ASSERT_EQ(ui.experimentList->count(), 2);
    const QString second = lab->currentExperiment();
    EXPECT_NE(second, first);
    ASSERT_TRUE(lab->compare(first, second));
    EXPECT_GT(ui.compareTable->rowCount(), 10);
    EXPECT_TRUE(ui.compareSummary->text().contains(QStringLiteral("differ")));
    screenshot(lab, "laboratory-compare");

    // Calibration: the eight steps.
    ui.tabs->setCurrentWidget(ui.calibrationTab);
    EXPECT_EQ(ui.calibrationArtifactCombo->count(), 11);
    EXPECT_TRUE(ui.calibrationIntro->text().contains(QStringLiteral("uv-laser-generic")));
    ASSERT_TRUE(lab->chooseArtifact(QStringLiteral("line-ladder")));
    const json artifacts = window.controller().service().call("calibration.artifacts", json::object())["result"]["artifacts"];
    const std::vector<double> widths = artifacts[0]["steps"];
    ASSERT_EQ(ui.stepsTable->rowCount(), int(widths.size()));
    EXPECT_FALSE(ui.stepsHint->text().isEmpty());
    // Steps 2 and 3: the artifact's job in Fabrication Engineering.
    QTest::mouseClick(ui.prepareJobButton, Qt::LeftButton);
    QApplication::processEvents();
    EXPECT_EQ(f->ui().tabs->currentWidget(), f->ui().jobTab);
    EXPECT_EQ(f->ui().jobSourceCombo->currentData().toString(), QStringLiteral("line-ladder"));
    lab->raise();
    // Steps 4 and 5: as made, and measured (synthetic values: the two narrowest did not stand, the
    // others came out 2 µm wide of nominal).
    ui.runParametersEdit->setText(QStringLiteral("power = 0.8; speed = 0.05; frequency = 40000"));
    ui.runMethodEdit->setText(QStringLiteral("synthetic values for the test"));
    for (int k = 0; k < ui.stepsTable->rowCount(); ++k)
        ASSERT_TRUE(k < 2 ? lab->setStep(k, false, std::numeric_limits<double>::quiet_NaN()) : lab->setStep(k, true, widths[std::size_t(k)] * 1e6 + 2.0));
    // Step 6: the deviations.
    ASSERT_TRUE(lab->recordRun());
    ASSERT_TRUE(lab->waitForResult(240000)) << lab->lastError().toStdString();
    const QString run = lab->currentExperiment();
    EXPECT_TRUE(run.startsWith(QStringLiteral("cal-")));
    EXPECT_TRUE(ui.deviationView->toPlainText().contains(QStringLiteral("minFeature"))) << ui.deviationView->toPlainText().toStdString();
    EXPECT_TRUE(ui.applyButton->isEnabled());
    EXPECT_EQ(ui.calibrationHistoryTable->rowCount(), 0);
    // Steps 7 and 8: the calibration's revisions, the earlier kept.
    ASSERT_TRUE(lab->applyCalibration()) << lab->lastError().toStdString();
    EXPECT_EQ(ui.calibrationHistoryTable->rowCount(), 1);
    EXPECT_TRUE(ui.calibrationStatusLabel->text().contains(QStringLiteral("revision 1")));
    // The ladder offered now is centred on the demonstrated feature; the run keeps its own, loaded
    // with its measurements to correct one and save the run's next revision.
    const json offered = window.controller().service().call("calibration.artifacts", json::object())["result"]["artifacts"];
    EXPECT_NE(offered[0]["steps"].size(), widths.size());
    ASSERT_TRUE(lab->selectExperiment(run));
    EXPECT_FALSE(ui.reviseRunButton->isEnabled());
    ASSERT_TRUE(lab->loadRun()) << lab->lastError().toStdString();
    ASSERT_EQ(ui.stepsTable->rowCount(), int(widths.size()));
    EXPECT_EQ(ui.stepsTable->item(0, 1)->checkState(), Qt::Unchecked);
    EXPECT_NEAR(ui.stepsTable->item(2, 2)->text().toDouble(), widths[2] * 1e6 + 2.0, 1e-6);
    EXPECT_FALSE(ui.recordRunButton->isEnabled());
    ASSERT_TRUE(lab->setStep(2, true, widths[2] * 1e6 + 1.0));
    ASSERT_TRUE(lab->reviseRun()) << lab->lastError().toStdString();
    EXPECT_GE(lab->experiment()["history"].size(), 2u);
    ASSERT_TRUE(lab->selectExperiment(run));
    ASSERT_TRUE(lab->applyCalibration()) << lab->lastError().toStdString();
    EXPECT_EQ(ui.calibrationHistoryTable->rowCount(), 2);
    EXPECT_TRUE(ui.calibrationStatusLabel->text().contains(QStringLiteral("revision 2")));
    ui.calibrationScroll->ensureWidgetVisible(ui.deviationGroup);
    screenshot(lab, "laboratory-calibration");
    // A new run takes the ladder offered now.
    EXPECT_TRUE(ui.newRunButton->isEnabled());
    QTest::mouseClick(ui.newRunButton, Qt::LeftButton);
    EXPECT_EQ(ui.stepsTable->rowCount(), int(offered[0]["steps"].size()));
    EXPECT_TRUE(ui.recordRunButton->isEnabled());
    EXPECT_FALSE(ui.reviseRunButton->isEnabled());

    // Design > Laboratory reaches the same window; the experiments survive the project's save and
    // reopening.
    window.findChild<QAction*>(QStringLiteral("actionLaboratory"))->trigger();
    QApplication::processEvents();
    EXPECT_EQ(window.laboratoryWindow(), lab);
    const QString saved = out.filePath(QStringLiteral("lab.lumaforge"));
    ASSERT_TRUE(window.controller().save(saved));
    ASSERT_TRUE(window.controller().openProject(saved));
    QApplication::processEvents();
    EXPECT_EQ(ui.experimentList->count(), 3);
}
