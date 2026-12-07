// LumaForge's Advanced Workspace (REQ-CHAT-20261206-029; prompt §25.2, RES-LUMA-026, RES-LUMA-038):
// opened from Design > Advanced Workspace and from the diffractive designer, on the open design;
// every parameter shown and applied through the service (a refused value refused with its reason);
// the element plane with its relief in 3D, the frequencies, a propagation with the numerical
// controls chosen and the engine's checks, the focal region, the material, the fabrication limits,
// the inverse design again with fewer iterations, and the Laboratory's measured figures. Driven
// through the window's controls and methods; each picture is what the model's operation returned.
#include "AdvancedWorkspace.h"
#include "DemoViewWidget.h"
#include "DiffractiveWorkspace.h"
#include "FabricationWorkspace.h"
#include "LaboratoryWindow.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "OpticalSceneView.h"
#include "ui_AdvancedWorkspace.h"
#include "ui_DiffractiveWorkspace.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTest>
#include <QTextBrowser>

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

int rowOf(QTableWidget* table, const QString& first)
{
    for (int row = 0; row < table->rowCount(); ++row)
        if (table->item(row, 0) && table->item(row, 0)->text() == first)
            return row;
    return -1;
}

bool allShown(const std::vector<DemoViewWidget*>& views)
{
    for (DemoViewWidget* v : views)
        if (!v->hasView())
            return false;
    return !views.empty();
}

}  // namespace

TEST(LumaForgeDiffractiveGui, TheAdvancedWorkspaceAnalysesTheOpenDesign)
{
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1360, 900);
    window.show();
    ASSERT_TRUE(window.newDesign(QStringLiteral("diffractive")));
    DiffractiveWorkspace* d = window.diffractiveWorkspace();
    ASSERT_NE(d, nullptr);
    ASSERT_TRUE(d->setGoal(QStringLiteral("focus"))) << d->lastError().toStdString();

    // Design > Advanced Workspace.
    QAction* action = window.findChild<QAction*>(QStringLiteral("actionAdvancedWorkspace"));
    ASSERT_NE(action, nullptr);
    action->trigger();
    QApplication::processEvents();
    AdvancedWorkspace* a = window.advancedWorkspace();
    ASSERT_NE(a, nullptr);
    EXPECT_TRUE(a->isVisible());
    a->resize(1360, 960);
    ASSERT_TRUE(a->design().is_object());
    EXPECT_EQ(a->design()["goal"], "focus");
    EXPECT_FALSE(a->ui().introLabel->text().isEmpty());
    EXPECT_TRUE(a->ui().designLabel->text().contains(QStringLiteral("focus")));
    EXPECT_EQ(a->ui().tabs->count(), 9);

    // Parameters: every value of the design, a change applied through the service, a refusal kept.
    const int rows = a->ui().parametersTable->rowCount();
    EXPECT_GT(rows, 20);
    ASSERT_GE(rowOf(a->ui().parametersTable, QStringLiteral("target.focalLength")), 0);
    ASSERT_TRUE(a->setParameter(QStringLiteral("target.focalLength"), QStringLiteral("0.04")));
    ASSERT_TRUE(a->applyParameters()) << a->lastError().toStdString();
    EXPECT_DOUBLE_EQ(a->design()["target"]["focalLength"].get<double>(), 0.04);
    EXPECT_DOUBLE_EQ(window.controller().call("diffractive.get")["design"]["target"]["focalLength"].get<double>(), 0.04);
    ASSERT_TRUE(a->setParameter(QStringLiteral("source.wavelength"), QStringLiteral("5e-6")));
    ASSERT_TRUE(a->setParameter(QStringLiteral("source.wavelength"), QStringLiteral("1")));  // 1 m: refused by the model
    EXPECT_FALSE(a->applyParameters());
    EXPECT_TRUE(a->lastError().contains(QStringLiteral("wavelength"))) << a->lastError().toStdString();
    a->ui().revertParametersButton->click();
    EXPECT_DOUBLE_EQ(a->design()["source"]["wavelength"].get<double>(), 633e-9);
    EXPECT_FALSE(a->setParameter(QStringLiteral("no.such.parameter"), QStringLiteral("1")));

    // The element plane, with the relief in 3D.
    a->ui().tabs->setCurrentWidget(a->ui().elementTab);
    if (!a->running()) {
        ASSERT_TRUE(a->computeElement()) << a->lastError().toStdString();
    }
    ASSERT_TRUE(a->waitForResult(240000)) << a->lastError().toStdString();
    EXPECT_GE(a->views(QStringLiteral("element")).size(), 4u);
    EXPECT_TRUE(allShown(a->views(QStringLiteral("element"))));
    EXPECT_EQ(a->lastResult()["layout"], "aperture");
    ASSERT_NE(a->reliefView(), nullptr);
    EXPECT_FALSE(a->reliefView()->drawing().meshes.empty());
    EXPECT_GT(a->reliefExaggeration(), 1.0);  // a relief under a micrometre over a millimetre is drawn taller
    EXPECT_TRUE(a->ui().elementSummary->toPlainText().contains(QStringLiteral("3D")));
    screenshot(a, "advanced-element");

    // The frequencies.
    a->ui().tabs->setCurrentWidget(a->ui().frequencyTab);
    if (!a->running()) {
        ASSERT_TRUE(a->computeSpectrum()) << a->lastError().toStdString();
    }
    ASSERT_TRUE(a->waitForResult(240000)) << a->lastError().toStdString();
    EXPECT_TRUE(allShown(a->views(QStringLiteral("spectrum"))));
    EXPECT_GT(a->ui().peaksTable->rowCount(), 0);

    // Propagation with the controls chosen: to the new focus with the recommended method and padding.
    a->ui().tabs->setCurrentWidget(a->ui().propagationTab);
    a->ui().distanceSpin->setValue(40.0);
    a->ui().methodCombo->setCurrentIndex(a->ui().methodCombo->findData(QStringLiteral("recommended")));
    a->ui().paddingSpin->setValue(0);
    ASSERT_TRUE(a->propagate()) << a->lastError().toStdString();
    ASSERT_TRUE(a->waitForResult(240000)) << a->lastError().toStdString();
    EXPECT_TRUE(allShown(a->views(QStringLiteral("propagation"))));
    EXPECT_GT(a->ui().checksTable->rowCount(), 0);
    EXPECT_TRUE(a->lastResult()["diagnostics"]["reliable"].get<bool>());
    EXPECT_TRUE(a->ui().propagationSummary->toPlainText().contains(QStringLiteral("recommends")));
    screenshot(a, "advanced-propagation");
    // Fraunhofer this close: refused with the engine's reason, then accepted as unreliable.
    a->ui().distanceSpin->setValue(1.0);
    a->ui().methodCombo->setCurrentIndex(a->ui().methodCombo->findData(QStringLiteral("fraunhofer")));
    ASSERT_TRUE(a->propagate());
    EXPECT_FALSE(a->waitForResult(240000));
    EXPECT_FALSE(a->lastError().isEmpty());
    a->ui().unreliableCheck->setChecked(true);
    ASSERT_TRUE(a->propagate());
    ASSERT_TRUE(a->waitForResult(240000)) << a->lastError().toStdString();
    EXPECT_FALSE(a->lastResult()["diagnostics"]["reliable"].get<bool>());
    EXPECT_TRUE(a->ui().propagationSummary->toPlainText().contains(QStringLiteral("unreliable")));
    a->ui().unreliableCheck->setChecked(false);
    // Into a lens's focal plane: the distance controls give way to the lens's.
    a->ui().lensCheck->setChecked(true);
    EXPECT_FALSE(a->ui().methodCombo->isEnabled());
    EXPECT_TRUE(a->ui().focalSpin->isEnabled());
    ASSERT_TRUE(a->propagate());
    ASSERT_TRUE(a->waitForResult(240000)) << a->lastError().toStdString();
    EXPECT_TRUE(a->lastResult()["request"]["lens"].get<bool>());
    a->ui().lensCheck->setChecked(false);

    // The focal region: the brightest point near the new focal length.
    a->ui().tabs->setCurrentWidget(a->ui().focalTab);
    EXPECT_NEAR(a->ui().fromSpin->value(), 20.0, 1e-9);
    EXPECT_NEAR(a->ui().toSpin->value(), 60.0, 1e-9);
    ASSERT_TRUE(a->computeFocalRegion()) << a->lastError().toStdString();
    ASSERT_TRUE(a->waitForResult(240000)) << a->lastError().toStdString();
    EXPECT_NEAR(a->lastResult()["axis"]["peakDistance"].get<double>(), 0.04, 0.002);
    EXPECT_EQ(a->views(QStringLiteral("focal")).size(), 2u);
    EXPECT_TRUE(allShown(a->views(QStringLiteral("focal"))));
    screenshot(a, "advanced-focal");

    // The material: the design's PMMA, then fused silica, from the engine's catalogue.
    a->ui().tabs->setCurrentWidget(a->ui().materialTab);
    QApplication::processEvents();
    EXPECT_EQ(a->ui().materialCombo->currentData().toString(), QStringLiteral("pmma"));
    ASSERT_TRUE(a->showMaterial(QStringLiteral("fused-silica"))) << a->lastError().toStdString();
    EXPECT_EQ(a->lastResult()["material"]["id"], "fused-silica");
    EXPECT_NEAR(a->lastResult()["n"][0].get<double>(), 1.472, 0.01);  // fused silica at 380 nm
    EXPECT_TRUE(allShown(a->views(QStringLiteral("material"))));
    EXPECT_TRUE(a->ui().materialSummary->toPlainText().contains(QStringLiteral("deep")));
    EXPECT_FALSE(a->showMaterial(QStringLiteral("unobtainium")));

    // The fabrication limits: none before a process is chosen; then against the design's process.
    a->ui().tabs->setCurrentWidget(a->ui().fabricationTab);
    ASSERT_TRUE(a->checkFeasibility()) << a->lastError().toStdString();
    EXPECT_FALSE(a->waitForResult(240000));
    EXPECT_TRUE(a->lastError().contains(QStringLiteral("no fabrication process"))) << a->lastError().toStdString();
    d->showStep(DiffractiveWorkspace::Process);
    ASSERT_TRUE(d->selectProcess(QStringLiteral("photolithography")));
    QApplication::processEvents();
    a->refresh();
    EXPECT_EQ(a->design()["process"], "photolithography");
    ASSERT_TRUE(a->checkFeasibility()) << a->lastError().toStdString();
    ASSERT_TRUE(a->waitForResult(240000)) << a->lastError().toStdString();
    EXPECT_GT(a->ui().limitsTable->rowCount(), 3);
    EXPECT_FALSE(a->ui().fabricationSummary->toPlainText().isEmpty());
    QTest::mouseClick(a->ui().openFabricationButton, Qt::LeftButton);
    QApplication::processEvents();
    ASSERT_NE(window.fabricationWorkspace(), nullptr);
    EXPECT_TRUE(window.fabricationWorkspace()->isVisible());
    window.fabricationWorkspace()->close();

    // A focusing element has nothing to optimize.
    EXPECT_FALSE(a->ui().designButton->isEnabled());
    EXPECT_TRUE(a->ui().optimizationHint->text().contains(QStringLiteral("nothing to optimize")));

    // The measurements: none yet; the Laboratory opens from here.
    EXPECT_EQ(a->ui().measuredTable->rowCount(), 0);
    EXPECT_FALSE(a->ui().measurementsStatus->text().isEmpty());
    QTest::mouseClick(a->ui().openLaboratoryButton, Qt::LeftButton);
    QApplication::processEvents();
    ASSERT_NE(window.laboratoryWindow(), nullptr);
    window.laboratoryWindow()->close();
    a->close();
    QApplication::processEvents();
}

// An inverse design from the designer's Advanced button: designed again with fewer iterations and
// another seed, validated, applied to the project; its element then analysed.
TEST(LumaForgeDiffractiveGui, TheAdvancedWorkspaceDesignsAnInverseElementAgain)
{
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1360, 900);
    window.show();
    ASSERT_TRUE(window.newDesign(QStringLiteral("diffractive")));
    DiffractiveWorkspace* d = window.diffractiveWorkspace();
    ASSERT_NE(d, nullptr);
    ASSERT_TRUE(d->setGoal(QStringLiteral("beam-shape"))) << d->lastError().toStdString();

    QTest::mouseClick(d->ui().advancedButton, Qt::LeftButton);
    QApplication::processEvents();
    AdvancedWorkspace* a = window.advancedWorkspace();
    ASSERT_NE(a, nullptr);
    EXPECT_TRUE(a->isVisible());
    EXPECT_EQ(a->design()["goal"], "beam-shape");
    // Not designed yet: the element is refused with what to do.
    ASSERT_TRUE(a->computeElement());
    EXPECT_FALSE(a->waitForResult(240000));
    EXPECT_TRUE(a->lastError().contains(QStringLiteral("calculate the design first"))) << a->lastError().toStdString();

    a->ui().tabs->setCurrentWidget(a->ui().optimizationTab);
    EXPECT_TRUE(a->ui().designButton->isEnabled());
    a->ui().cellsCombo->setCurrentIndex(a->ui().cellsCombo->findData(128));
    a->ui().iterationsSpin->setValue(12);
    a->ui().seedSpin->setValue(7);
    ASSERT_TRUE(a->designAgain()) << a->lastError().toStdString();
    ASSERT_TRUE(a->waitForResult(600000)) << a->lastError().toStdString();
    EXPECT_EQ(a->design()["target"]["iterations"], 12);
    EXPECT_EQ(a->design()["target"]["samples"], 128);
    EXPECT_EQ(a->design()["structure"]["primitive"], "phase-map");
    EXPECT_EQ(a->ui().iterationsSpin->value(), 12);
    EXPECT_FALSE(a->views(QStringLiteral("optimization")).empty());
    EXPECT_TRUE(allShown(a->views(QStringLiteral("optimization"))));
    EXPECT_FALSE(a->ui().optimizationSummary->toPlainText().isEmpty());
    const json stored = window.controller().call("diffractive.get")["design"];
    EXPECT_EQ(stored["target"]["iterations"], 12);
    EXPECT_EQ(stored["designKey"], a->design()["designKey"]);
    screenshot(a, "advanced-optimization");

    // Designed, its element is analysed.
    a->ui().tabs->setCurrentWidget(a->ui().elementTab);
    if (!a->running()) {
        ASSERT_TRUE(a->computeElement());
    }
    ASSERT_TRUE(a->waitForResult(240000)) << a->lastError().toStdString();
    EXPECT_TRUE(allShown(a->views(QStringLiteral("element"))));
    EXPECT_FALSE(a->reliefView()->drawing().meshes.empty());
    a->close();
    QApplication::processEvents();
}
