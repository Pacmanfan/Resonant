// LumaForge's advanced functionality in its windows (REQ-CHAT-20261206-019): step 4's second
// light condition and material of your own, the Comparison tab's choice of light condition, and
// the experiment workspace's sweep, robustness, colour and kept studies. Driven through the
// widgets; every study traces the designed optic with the engine at preview fidelity.
#include "DesignWorkspace.h"
#include "ExperimentWorkspace.h"
#include "LumaConditions.h"
#include "LumaDesign.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "LumaScene.h"
#include "StagePages.h"
#include "ui_CalculateStagePage.h"
#include "ui_DesignStagePage.h"
#include "ui_DesignWorkspace.h"
#include "ui_ExperimentWorkspace.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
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

struct AdvancedWindow {
    LumaMainWindow window;
    AdvancedWindow()
    {
        window.setInteractive(false);
        window.askToSave = [] { return QMessageBox::Discard; };
        window.resize(1360, 860);
        window.show();
        QApplication::processEvents();
    }
    DesignWorkspace& ws() { return *window.workspace(); }
    LumaProjectController& controller() { return window.controller(); }
    void ready(const json& target)
    {
        ASSERT_TRUE(window.newDesign());
        controller().call("workflow.update", {{"stage", 1}, {"settings", target}});
        controller().call("workflow.update", {{"stage", 3}, {"settings", {{"distance", 0.5}}}});
        controller().call("workflow.update", {{"stage", 5}, {"settings", {{"quality", "preview"}}}});
        for (int s = 1; s <= 4; ++s)
            ASSERT_FALSE(controller().call("workflow.confirm", {{"stage", s}}).is_null());
        QApplication::processEvents();
    }
    DesignStagePage* design() { return static_cast<DesignStagePage*>(ws().page(4)); }
};

class LumaForgeAdvancedGui : public ::testing::Test {
protected:
    void SetUp() override { QSettings().clear(); }
    void TearDown() override { QSettings().clear(); }
};

}  // namespace

TEST_F(LumaForgeAdvancedGui, ASecondSunAngleShowsItsOwnPictureAndTheComparisonChoosesTheLight)
{
    AdvancedWindow w;
    w.ready({{"kind", "pattern"}, {"pattern", "ring"}, {"width", 0.2}, {"height", 0.2}});
    w.controller().call("workflow.update", {{"stage", 2}, {"settings", {{"parameters", {{"tilt", 0.21}}}}}});
    ASSERT_TRUE(w.ws().showStage(4));
    w.design()->setAdvancedOpen(true);
    Ui::DesignStagePage& ui = w.design()->ui();
    QApplication::processEvents();
    EXPECT_TRUE(ui.conditionCheck->isEnabled());
    EXPECT_FALSE(ui.conditionTextEdit->isVisible());
    // The material of your own is hidden until it is chosen.
    EXPECT_FALSE(ui.customIndexSpin->isVisible());

    ui.conditionCheck->setChecked(true);
    QApplication::processEvents();
    EXPECT_TRUE(ui.conditionTextEdit->isVisible());
    EXPECT_FALSE(hasConditions(w.controller().project()));  // no word yet
    ui.conditionAngleSpin->setValue(-12.0);
    ui.conditionTextEdit->setText(QStringLiteral("I"));
    emit ui.conditionTextEdit->editingFinished();
    QApplication::processEvents();
    ASSERT_TRUE(hasConditions(w.controller().project()));
    const auto extra = extraConditions(w.controller().project());
    EXPECT_EQ(extra.front().target.text, "I");
    EXPECT_NEAR(extra.front().light.value("tilt", 0.0), -12.0 * M_PI / 180.0, 1e-9);
    EXPECT_TRUE(ui.conditionCheck->isChecked());
    screenshot(&w.window, "advanced-second-light");
    // Step 5 shows the method the design will use.
    ASSERT_TRUE(w.ws().showStage(5));
    QApplication::processEvents();
    auto* calc = static_cast<CalculateStagePage*>(w.ws().page(5));
    EXPECT_EQ(calc->ui().methodCombo->currentData().toString(), QStringLiteral("multi-condition"));

    // Calculated: the Comparison tab offers each light's picture.
    ASSERT_TRUE(w.controller().startDesign());
    ASSERT_TRUE(w.controller().waitForDesign(300000));
    const json* design = latestDesign(w.controller().project());
    ASSERT_NE(design, nullptr);
    EXPECT_EQ(design->value("method", std::string()), "multi-condition");
    ASSERT_EQ((*design)["conditions"].size(), 2u);
    QApplication::processEvents();
    Ui::DesignWorkspace& wsui = w.ws().ui();
    wsui.previewTabs->setCurrentWidget(wsui.comparisonTab);
    QApplication::processEvents();
    ASSERT_TRUE(wsui.conditionCombo->isVisible());
    ASSERT_EQ(wsui.conditionCombo->count(), 2);
    EXPECT_EQ(wsui.conditionCombo->itemText(0), QStringLiteral("Your light"));
    EXPECT_TRUE(wsui.comparisonCaption->text().contains(QStringLiteral("Your light")));
    wsui.conditionCombo->setCurrentIndex(1);
    QApplication::processEvents();
    EXPECT_TRUE(wsui.comparisonCaption->text().contains(QStringLiteral("The sun at -12.0°")));
    EXPECT_TRUE(wsui.comparisonView->hasImages());
    screenshot(&w.window, "advanced-second-light-comparison");

    // Unticked: one light again.
    ASSERT_TRUE(w.ws().showStage(4));
    ui.conditionCheck->setChecked(false);
    QApplication::processEvents();
    EXPECT_FALSE(hasConditions(w.controller().project()));
}

TEST_F(LumaForgeAdvancedGui, YourOwnMaterialShowsItsIndexAndAbsorption)
{
    AdvancedWindow w;
    w.ready({{"kind", "text"}, {"text", "LUMA"}});
    ASSERT_TRUE(w.ws().showStage(4));
    Ui::DesignStagePage& ui = w.design()->ui();
    const int custom = ui.materialCombo->findData(QStringLiteral("custom"));
    ASSERT_GE(custom, 0);
    ui.materialCombo->setCurrentIndex(custom);
    QApplication::processEvents();
    EXPECT_EQ(w.controller().project().design.material, "custom");
    EXPECT_TRUE(ui.customIndexSpin->isVisible());
    EXPECT_DOUBLE_EQ(ui.customIndexSpin->value(), 1.5);
    ui.customIndexSpin->setValue(1.56);
    ui.customAbsorptionSpin->setValue(3.0);
    QApplication::processEvents();
    const auto m = customMaterial(w.controller().project().design.advanced.value("customMaterial", json::object()));
    ASSERT_TRUE(m);
    EXPECT_NEAR(m.value().index, 1.56, 1e-9);
    EXPECT_NEAR(m.value().absorption, 3.0, 1e-9);
    EXPECT_TRUE(ui.materialDetailLabel->text().contains(QStringLiteral("refractive index")));
}

TEST_F(LumaForgeAdvancedGui, TheExperimentWorkspaceSweepsTestsAndAnalysesTheDesignedOptic)
{
    AdvancedWindow w;
    w.ready({{"kind", "text"}, {"text", "LUMA"}, {"height", 0.1}});
    w.window.showExperiments();
    ExperimentWorkspace* x = w.window.experimentWorkspace();
    ASSERT_NE(x, nullptr);
    Ui::ExperimentWorkspace& ui = x->ui();
    QApplication::processEvents();
    // Without a design the studies cannot run, and say why.
    EXPECT_FALSE(ui.runSweepButton->isEnabled());
    EXPECT_TRUE(ui.designLabel->text().contains(QStringLiteral("Calculate a design first")));

    ASSERT_TRUE(w.controller().startDesign());
    ASSERT_TRUE(w.controller().waitForDesign(300000));
    QApplication::processEvents();
    EXPECT_TRUE(ui.runSweepButton->isEnabled());

    // The sweep: the projection distance, three points.
    ASSERT_GE(ui.parameterCombo->findData(QStringLiteral("distance")), 0);
    ui.parameterCombo->setCurrentIndex(ui.parameterCombo->findData(QStringLiteral("distance")));
    ui.fromSpin->setValue(0.4);
    ui.toSpin->setValue(0.6);
    ui.stepsSpin->setValue(3);
    ui.runSweepButton->click();
    ASSERT_TRUE(w.controller().waitForStudy(300000));
    QApplication::processEvents();
    ASSERT_NE(w.controller().sweepResult(), nullptr);
    EXPECT_EQ(ui.sweepTable->rowCount(), 3);
    EXPECT_EQ(ui.sweepPictures->count(), 4);  // the target and three pictures
    EXPECT_TRUE(ui.sweepTable->item(1, 0)->text().contains(QStringLiteral("0.500")));
    screenshot(x, "experiments-sweep");
    ui.keepButton->click();
    QApplication::processEvents();
    EXPECT_EQ(ui.historyList->count(), 1);

    // The materials: the list appears instead of the range.
    ui.parameterCombo->setCurrentIndex(ui.parameterCombo->findData(QStringLiteral("material")));
    QApplication::processEvents();
    EXPECT_TRUE(ui.materialList->isVisibleTo(x));
    EXPECT_FALSE(ui.fromSpin->isVisibleTo(x));

    // Robustness.
    ui.tabs->setCurrentWidget(ui.robustnessTab);
    ui.runRobustnessButton->click();
    ASSERT_TRUE(w.controller().waitForStudy(300000));
    QApplication::processEvents();
    EXPECT_GE(ui.robustnessTable->rowCount(), 10);
    EXPECT_FALSE(ui.robustnessSummaryLabel->text().isEmpty());
    screenshot(x, "experiments-robustness");

    // Colour.
    ui.tabs->setCurrentWidget(ui.colourTab);
    ui.runColourButton->click();
    ASSERT_TRUE(w.controller().waitForStudy(300000));
    QApplication::processEvents();
    EXPECT_EQ(ui.colourTable->rowCount(), 3);
    EXPECT_FALSE(ui.combinedImage->pixmap().isNull());
    EXPECT_TRUE(ui.colourSummaryLabel->text().contains(QStringLiteral("Abbe")));
    screenshot(x, "experiments-colour");

    // The light models: geometric used, wave optics declared.
    ui.tabs->setCurrentWidget(ui.modelsTab);
    QApplication::processEvents();
    EXPECT_TRUE(ui.modelsLabel->text().contains(QStringLiteral("(used)")));
    EXPECT_TRUE(ui.modelsLabel->text().contains(QStringLiteral("(not available)")));
    EXPECT_TRUE(ui.diffractionLabel->text().contains(QStringLiteral("Estimate")));
}
