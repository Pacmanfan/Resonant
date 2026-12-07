// The Fabrication Engineering window (REQ-CHAT-20261206-027, RES-LUMA-031): opened from the
// diffractive designer's step 6, it judges the open design on a process, a device and a material,
// shows the fabrication-aware variants and the replication route, prepares and exports a job
// (never runs it), and records a calibration and a device's next version in the project.
// (LumaForgeDiffractiveGui: the window of the diffractive designer's step 6.)
#include "DemoViewWidget.h"
#include "DiffractiveWorkspace.h"
#include "FabricationWorkspace.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "fabrication/DeviceProfile.h"
#include "ui_DiffractiveWorkspace.h"
#include "ui_FabricationWorkspace.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

using namespace lumaforge;
using nlohmann::json;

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
    QString path() const { return dir.filePath(QStringLiteral("library")); }
};

}  // namespace

TEST(LumaForgeDiffractiveGui, FabricationEngineeringJudgesReplicatesPreparesAndCalibrates)
{
    LibraryFolder library;
    ASSERT_TRUE(library.dir.isValid());
    QTemporaryDir out;
    ASSERT_TRUE(out.isValid());
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1360, 900);
    window.show();
    ASSERT_TRUE(window.newDesign(QStringLiteral("diffractive")));
    DiffractiveWorkspace* d = window.diffractiveWorkspace();
    ASSERT_NE(d, nullptr);
    ASSERT_TRUE(d->setGoal(QStringLiteral("split"))) << d->lastError().toStdString();
    d->showStep(DiffractiveWorkspace::Process);
    ASSERT_TRUE(d->selectProcess(QStringLiteral("photolithography")));
    EXPECT_TRUE(window.findChild<QAction*>(QStringLiteral("actionFabrication")) != nullptr);

    // Step 6 opens the window on the design's process.
    QTest::mouseClick(d->ui().fabricationButton, Qt::LeftButton);
    QApplication::processEvents();
    FabricationWorkspace* f = window.fabricationWorkspace();
    ASSERT_NE(f, nullptr);
    EXPECT_TRUE(f->isVisible());
    f->resize(1360, 960);
    EXPECT_EQ(f->process(), QStringLiteral("photolithography"));
    EXPECT_TRUE(f->device().isEmpty());
    EXPECT_EQ(f->ui().processCombo->count(), 10);
    EXPECT_EQ(f->ui().chainCombo->count(), 4);
    // Only the devices that run the process, after "no device".
    for (int i = 1; i < f->ui().deviceCombo->count(); ++i)
        EXPECT_FALSE(f->ui().deviceCombo->itemData(i).toString().startsWith(QStringLiteral("fiber"))) << i;
    EXPECT_FALSE(f->ui().resolvedLabel->text().isEmpty());
    EXPECT_EQ(f->ui().limitsTable->rowCount(), 11);
    EXPECT_FALSE(f->ui().saveDeviceButton->isEnabled());
    EXPECT_FALSE(f->ui().introLabel->text().isEmpty());

    // Feasibility on the family's values, simulated as made.
    f->ui().tabs->setCurrentWidget(f->ui().feasibilityTab);
    ASSERT_TRUE(f->assess()) << f->lastError().toStdString();
    EXPECT_TRUE(f->running());
    ASSERT_TRUE(f->waitForResult(240000)) << f->lastError().toStdString();
    const json& feasibility = f->result("feasibility");
    ASSERT_TRUE(feasibility.is_object());
    EXPECT_FALSE(feasibility["assessment"]["classification"].get<std::string>().empty());
    EXPECT_GT(f->ui().checksTable->rowCount(), 3);
    EXPECT_FALSE(f->ui().classificationLabel->text().isEmpty());
    EXPECT_FALSE(f->ui().resolutionsLabel->text().isEmpty());
    ASSERT_EQ(f->viewWidgets().size(), 6u);  // designed, made, master, copy, job, and the overlay (phase 8)
    EXPECT_TRUE(f->viewWidgets()[0]->hasView());
    EXPECT_TRUE(f->viewWidgets()[1]->hasView());
    // The variants, each as designed and as made, the original first.
    ASSERT_TRUE(f->optimize());
    ASSERT_TRUE(f->waitForResult(240000)) << f->lastError().toStdString();
    EXPECT_GE(f->ui().variantsTable->rowCount(), 3);
    EXPECT_TRUE(f->ui().variantsTable->item(0, 0)->text().contains(QStringLiteral("As designed")));
    EXPECT_FALSE(f->ui().recommendedLabel->text().isEmpty());
    screenshot(f, "fabrication-feasibility");

    // The replication route: the lithographic master copied through PDMS into polyurethane.
    ASSERT_TRUE(f->choose(QStringLiteral("photolithography"), {}, {}, QStringLiteral("pdms-polyurethane"))) << f->lastError().toStdString();
    f->ui().tabs->setCurrentWidget(f->ui().replicationTab);
    ASSERT_TRUE(f->replicate());
    ASSERT_TRUE(f->waitForResult(240000)) << f->lastError().toStdString();
    EXPECT_GE(f->ui().stagesTable->rowCount(), 3);
    EXPECT_FALSE(f->ui().replicationLabel->text().isEmpty());
    EXPECT_FALSE(f->ui().replicationText->toPlainText().isEmpty());
    EXPECT_TRUE(f->viewWidgets()[2]->hasView());
    EXPECT_TRUE(f->viewWidgets()[3]->hasView());
    screenshot(f, "fabrication-replication");

    // The 20 W fiber laser on stainless steel: its own values, unknown where it states none.
    ASSERT_TRUE(f->choose(QStringLiteral("fiber-laser"), QStringLiteral("fiber-laser-20w-1064"), QStringLiteral("stainless-steel"),
                          QStringLiteral("pdms-polyurethane")))
        << f->lastError().toStdString();
    EXPECT_EQ(f->resolved()["device"]["id"], "fiber-laser-20w-1064");
    EXPECT_EQ(f->resolved()["profile"]["minFeature"]["nominal"]["basis"], "unknown");
    const json stored = window.controller().call("fabrication.selection");
    ASSERT_TRUE(stored.is_object());
    EXPECT_EQ(stored["selection"]["device"], "fiber-laser-20w-1064");
    EXPECT_EQ(stored["selection"]["material"], "stainless-steel");
    f->ui().tabs->setCurrentWidget(f->ui().deviceTab);
    EXPECT_EQ(f->ui().parametersTable->rowCount(), static_cast<int>(resonant::fabrication::laserParameterIds().size()));
    EXPECT_TRUE(f->ui().saveDeviceButton->isEnabled());
    EXPECT_EQ(f->ui().limitsTable->item(0, 1)->text(), QStringLiteral("unknown"));
    screenshot(f, "fabrication-device");

    // A job: layers, hatch and preflight; exported for review, never run.
    f->ui().tabs->setCurrentWidget(f->ui().jobTab);
    f->ui().formatCombo->setCurrentIndex(f->ui().formatCombo->findData(QStringLiteral("svg-hatch")));
    f->ui().hatchSpin->setValue(2.0);
    ASSERT_TRUE(f->prepareJob());
    ASSERT_TRUE(f->waitForResult(240000)) << f->lastError().toStdString();
    EXPECT_GT(f->ui().layersTable->rowCount(), 0);
    EXPECT_GT(f->ui().preflightTable->rowCount(), 3);
    EXPECT_FALSE(f->ui().readyLabel->text().isEmpty());
    EXPECT_FALSE(f->result("job")["preflight"]["ready"].get<bool>());  // the spot, the speed and the field are unknown
    EXPECT_TRUE(f->viewWidgets()[4]->hasView());
    ASSERT_TRUE(f->exportJob(out.filePath(QStringLiteral("job")))) << f->lastError().toStdString();
    const json exported = f->result("export");
    EXPECT_EQ(exported["executed"], false);
    ASSERT_FALSE(exported["files"].empty());
    for (const json& file : exported["files"])
        EXPECT_TRUE(QFileInfo::exists(QString::fromStdString(file.get<std::string>()))) << file;
    screenshot(f, "fabrication-job");

    // The device's spot stated from its documentation: its next version, kept in the project.
    f->ui().tabs->setCurrentWidget(f->ui().deviceTab);
    ASSERT_TRUE(f->setParameter(QStringLiteral("spotSize"), QStringLiteral("30")));
    EXPECT_FALSE(f->setParameter(QStringLiteral("warpFactor"), QStringLiteral("9")));
    f->ui().changeEdit->setText(QStringLiteral("spot from the manual"));
    ASSERT_TRUE(f->saveDevice()) << f->lastError().toStdString();
    EXPECT_EQ(f->device(), QStringLiteral("fiber-laser-20w-1064"));
    EXPECT_EQ(f->resolved()["device"]["version"], "2");
    EXPECT_EQ(f->resolved()["profile"]["minFeature"]["nominal"]["basis"], "nominal");
    EXPECT_NEAR(f->resolved()["profile"]["minFeature"]["nominal"]["value"].get<double>(), 30e-6, 1e-12);
    EXPECT_TRUE(f->ui().statusLabel->text().contains(QStringLiteral("version 2")));
    EXPECT_FALSE(f->saveDevice()) << "nothing changed";
    ASSERT_TRUE(f->saveDevice(true)) << f->lastError().toStdString();
    EXPECT_TRUE(QFileInfo::exists(library.path() + QStringLiteral("/devices/fiber-laser-20w-1064.json")));

    // Calibration: the artifacts, measurements recorded as revision 1, then applied.
    f->ui().tabs->setCurrentWidget(f->ui().calibrationTab);
    EXPECT_EQ(f->ui().artifactsTable->rowCount(), 11);  // the eleven artifacts (phase 7)
    EXPECT_TRUE(f->ui().recordButton->isEnabled());
    EXPECT_FALSE(f->recordCalibration());
    EXPECT_FALSE(f->addMeasurement(QStringLiteral("colour"), 1.0));
    ASSERT_TRUE(f->addMeasurement(QStringLiteral("minFeature"), 35.0, QStringLiteral("line-ladder")));
    ASSERT_TRUE(f->addMeasurement(QStringLiteral("depthPerPass"), 1.5, QStringLiteral("depth-ladder")));
    EXPECT_EQ(f->ui().measurementsTable->rowCount(), 2);
    screenshot(f, "fabrication-calibration");
    ASSERT_TRUE(f->recordCalibration()) << f->lastError().toStdString();
    EXPECT_EQ(f->ui().measurementsTable->rowCount(), 0);
    EXPECT_EQ(f->resolved()["profile"]["calibrationStatus"], "characterized");
    EXPECT_NEAR(f->resolved()["profile"]["minFeature"]["demonstrated"]["value"].get<double>(), 35e-6, 1e-12);
    EXPECT_NEAR(f->resolved()["depthPerPass"].get<double>(), 1.5e-6, 1e-12);
    EXPECT_TRUE(f->ui().calibrationStatusLabel->text().contains(QStringLiteral("Revision 1")));
    // On another material the calibration is not applied.
    ASSERT_TRUE(f->choose(QStringLiteral("fiber-laser"), QStringLiteral("fiber-laser-20w-1064"), QStringLiteral("aluminium")));
    EXPECT_EQ(f->resolved()["profile"]["calibrationStatus"], "uncharacterized");
    EXPECT_TRUE(window.controller().modified());

    // The Design menu reopens the same window.
    f->close();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QApplication::processEvents();
    EXPECT_EQ(window.fabricationWorkspace(), nullptr);
    window.findChild<QAction*>(QStringLiteral("actionFabrication"))->trigger();
    QApplication::processEvents();
    ASSERT_NE(window.fabricationWorkspace(), nullptr);
    EXPECT_EQ(window.fabricationWorkspace()->material(), QStringLiteral("aluminium"));
    window.fabricationWorkspace()->close();
    window.askToSave = [] { return QMessageBox::Discard; };
}
