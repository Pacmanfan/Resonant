// LumaForge's step 6 in its windows (REQ-CHAT-20261206-017, RES-LUMA-015): the workflow choice,
// generating the geometry as a background job, the summary that keeps geometric and optical
// surface quality apart, the Geometry preview, the advanced options and the export. Driven
// through the widgets.
#include "DesignWorkflow.h"
#include "DesignWorkspace.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "OpticalSceneView.h"
#include "StagePages.h"

#include "ui_DesignWorkspace.h"
#include "ui_FabricateStagePage.h"

#include <QApplication>
#include <QCheckBox>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTabBar>
#include <QTest>
#include <QToolButton>

#include <gtest/gtest.h>

#include <filesystem>

namespace fs = std::filesystem;

using namespace lumaforge;
using nlohmann::json;

namespace {

void screenshot(QWidget* widget, const char* name)
{
    const QByteArray dir = qgetenv("LUMAFORGE_SCREENSHOT_DIR");
    if (!dir.isEmpty() && widget)
        widget->grab().save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
}

struct FabWindow {
    LumaMainWindow window;
    fs::path folder;
    FabWindow()
    {
        folder = fs::temp_directory_path() /
                 ("lumaforge-fabrication-gui-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) + "-" +
                  ::testing::UnitTest::GetInstance()->current_test_info()->name());
        fs::remove_all(folder);
        window.setInteractive(false);
        window.askToSave = [] { return QMessageBox::Discard; };
        window.resize(1360, 900);
        window.show();
        QApplication::processEvents();
    }
    ~FabWindow()
    {
        std::error_code ec;
        fs::remove_all(folder, ec);
    }
    DesignWorkspace& ws() { return *window.workspace(); }
    LumaProjectController& controller() { return window.controller(); }
    FabricateStagePage* page() { return static_cast<FabricateStagePage*>(ws().page(6)); }
    Ui::FabricateStagePage& ui() { return page()->ui(); }
    // A design with steps 1 to 4 confirmed.
    void configure()
    {
        ASSERT_TRUE(window.newDesign());
        controller().call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "LUMA"}}}});
        for (int s = 1; s <= 4; ++s)
            ASSERT_FALSE(controller().call("workflow.confirm", {{"stage", s}}).is_null());
        page()->setFolderChooser([this] { return QString::fromStdString(folder.string()); });
    }
    void chooseWorkflow(const QString& id)
    {
        for (int i = 0; i < ui().workflowList->count(); ++i)
            if (ui().workflowList->item(i)->data(Qt::UserRole).toString() == id)
                ui().workflowList->setCurrentRow(i);
        QApplication::processEvents();
    }
    void generate()
    {
        ASSERT_TRUE(ui().generateButton->isEnabled());
        QTest::mouseClick(ui().generateButton, Qt::LeftButton);
        ASSERT_TRUE(controller().waitForGeometry(120000));
        QApplication::processEvents();
    }
    void tick(const QString& format)
    {
        for (int i = 0; i < ui().formatList->count(); ++i)
            if (ui().formatList->item(i)->data(Qt::UserRole).toString() == format)
                ui().formatList->item(i)->setCheckState(Qt::Checked);
    }
};

class LumaForgeFabricationGui : public ::testing::Test {
protected:
    void SetUp() override { QSettings().clear(); }
    void TearDown() override { QSettings().clear(); }
};

}  // namespace

TEST_F(LumaForgeFabricationGui, StepSixMakesTheBlankWithAWarningAndExportsIt)
{
    FabWindow w;
    w.configure();
    Ui::DesignWorkspace& ws = w.ws().ui();
    // Step 6 opens once the configuration is complete, before a design is calculated.
    EXPECT_TRUE(ws.stageList->item(5)->flags() & Qt::ItemIsEnabled);
    ASSERT_TRUE(w.ws().showStage(6));
    EXPECT_TRUE(w.ui().designStateLabel->text().contains(QStringLiteral("unshaped blank"))) << w.ui().designStateLabel->text().toStdString();
    EXPECT_FALSE(w.ui().generateButton->isEnabled()) << "no workflow chosen yet";
    EXPECT_TRUE(w.ui().availabilityLabel->isVisible());
    EXPECT_FALSE(w.ui().resultFrame->isVisible());
    EXPECT_FALSE(w.ui().advancedBody->isVisible()) << "advanced options stay closed";

    w.chooseWorkflow(QStringLiteral("negative-mold"));
    EXPECT_EQ(w.controller().project().fabrication.workflow, "negative-mold");
    EXPECT_TRUE(w.ui().workflowDetailLabel->text().contains(QStringLiteral("cover plate")));
    w.generate();
    ASSERT_NE(w.controller().geometry(), nullptr);
    EXPECT_TRUE(w.controller().geometryCurrent());
    EXPECT_TRUE(w.ui().resultFrame->isVisible());
    const QString solids = w.ui().solidsLabel->text();
    EXPECT_TRUE(solids.contains(QStringLiteral("The unshaped blank"))) << solids.toStdString();
    EXPECT_TRUE(solids.contains(QStringLiteral("The mold"))) << solids.toStdString();
    EXPECT_EQ(solids.count(QStringLiteral("closed and valid")), 2) << solids.toStdString();
    EXPECT_TRUE(w.ui().stepsLabel->text().startsWith(QStringLiteral("1. "))) << w.ui().stepsLabel->text().toStdString();
    EXPECT_TRUE(w.ui().geometryQualityLabel->text().contains(QStringLiteral("closed, manifold"))) << w.ui().geometryQualityLabel->text().toStdString();
    EXPECT_TRUE(w.ui().surfaceQualityLabel->text().contains(QStringLiteral("A valid mesh is not an optically adequate surface")));
    EXPECT_TRUE(w.ui().changesLabel->text().contains(QStringLiteral("No change was made to the optical surface")));
    // The Geometry preview shows the generated solids.
    EXPECT_TRUE(ws.previewTabs->isTabVisible(ws.previewTabs->indexOf(ws.geometryTab)));
    EXPECT_EQ(ws.previewTabs->currentWidget(), ws.geometryTab);
    // The four preview tabs fit the panel side by side, none cut off (the release usability audit, REQ-CHAT-20261206-020).
    EXPECT_LE(ws.previewTabs->tabBar()->sizeHint().width(), ws.previewTabs->width());
    EXPECT_EQ(ws.geometryView->drawing().meshes.size(), 2u);
    EXPECT_TRUE(ws.geometryCaption->text().contains(QStringLiteral("unshaped blank")));
    screenshot(&w.window, "lumaforge-fabricate-blank");

    // Export: binary STL (ticked by default) and 3MF, with the report.
    EXPECT_EQ(w.page()->chosenFormats(), QStringList{QStringLiteral("stl-binary")});
    w.tick(QStringLiteral("3mf"));
    ASSERT_TRUE(w.ui().exportButton->isEnabled());
    QTest::mouseClick(w.ui().exportButton, Qt::LeftButton);
    EXPECT_TRUE(w.ui().exportStateLabel->text().startsWith(QStringLiteral("Wrote 5 file(s)"))) << w.ui().exportStateLabel->text().toStdString();
    int files = 0;
    for (const auto& entry : fs::directory_iterator(w.folder))
        files += entry.is_regular_file();
    EXPECT_EQ(files, 5);
    ASSERT_EQ(w.controller().project().exports.size(), 1u);
    EXPECT_TRUE(w.controller().modified());
    // An export of the blank does not complete step 6.
    EXPECT_FALSE(evaluateWorkflow(w.controller().project()).stages[5].complete);

    // A changed setting makes the geometry stale: it is not exported until generated again.
    QTest::mouseClick(w.ui().advancedToggle, Qt::LeftButton);
    EXPECT_TRUE(w.ui().advancedBody->isVisible());
    w.ui().subdivisionsSpin->setValue(3);
    EXPECT_EQ(w.controller().project().fabrication.advanced.value("subdivisions", 0), 3);
    EXPECT_FALSE(w.controller().geometryCurrent());
    EXPECT_FALSE(w.ui().exportButton->isEnabled());
    EXPECT_TRUE(w.ui().solidsLabel->text().contains(QStringLiteral("generate it again")));
    w.generate();
    EXPECT_TRUE(w.controller().geometryCurrent());
    EXPECT_EQ(w.controller().geometry()->options.subdivisions, 3);
    EXPECT_TRUE(w.ui().exportButton->isEnabled());
}

TEST_F(LumaForgeFabricationGui, ADesignedOpticBecomesAMasterAndCompletesStepSix)
{
    FabWindow w;
    w.configure();
    // A designed plate (a smooth bump on its front face) in place of the blank.
    json assembly = w.controller().call("assembly.get")["assembly"];
    json heights = json::array();
    for (int j = 0; j < 9; ++j)
        for (int i = 0; i < 9; ++i)
            heights.push_back(0.0005 * std::cos(M_PI * (i / 8.0 - 0.5)) * std::cos(M_PI * (j / 8.0 - 0.5)));
    assembly["components"][0]["front"] = {{"shape", "height-field"}, {"nx", 9}, {"ny", 9}, {"heights", heights}};
    ASSERT_FALSE(w.controller().call("assembly.set", {{"assembly", assembly}}).is_null());
    ASSERT_TRUE(w.ws().showStage(6));
    EXPECT_TRUE(w.ui().designStateLabel->text().contains(QStringLiteral("derived from the designed optic")))
        << w.ui().designStateLabel->text().toStdString();

    w.chooseWorkflow(QStringLiteral("positive-master"));
    w.page()->setAdvancedOpen(true);
    EXPECT_FALSE(w.ui().overflowCheck->isEnabled()) << "negative-mold options are off for the master";
    EXPECT_TRUE(w.ui().registrationKeysCheck->isEnabled());
    w.ui().registrationKeysCheck->setChecked(true);
    w.ui().moldBoxCheck->setChecked(true);
    EXPECT_TRUE(w.controller().project().fabrication.advanced.value("registrationKeys", false));
    auto options = fabricationOptions(w.controller().project());
    ASSERT_TRUE(options);
    EXPECT_TRUE(options.value().registrationKeys);
    EXPECT_TRUE(options.value().moldBox);
    w.generate();
    const GeneratedGeometry* g = w.controller().geometry();
    ASSERT_NE(g, nullptr);
    EXPECT_FALSE(g->source.blank);
    EXPECT_EQ(g->result.workflow, "positive-master");
    EXPECT_NE(g->result.find("mold-box"), nullptr);
    EXPECT_TRUE(g->result.geometryValid());
    EXPECT_TRUE(w.ui().solidsLabel->text().contains(QStringLiteral("The mold box")));
    EXPECT_FALSE(w.ui().solidsLabel->text().contains(QStringLiteral("unshaped blank")));
    EXPECT_EQ(w.ws().ui().geometryView->drawing().meshes.size(), g->result.solids.size());
    screenshot(&w.window, "lumaforge-fabricate-master");

    QTest::mouseClick(w.ui().exportButton, Qt::LeftButton);
    EXPECT_TRUE(w.ui().exportStateLabel->text().startsWith(QStringLiteral("Wrote"))) << w.ui().exportStateLabel->text().toStdString();
    // Step 6 is complete with an export of a design; step 5 (calculation) is not yet.
    const WorkflowStatus status = evaluateWorkflow(w.controller().project());
    EXPECT_TRUE(status.stages[5].complete);
    EXPECT_FALSE(status.stages[4].complete);
    EXPECT_EQ(w.ws().ui().progressLabel->text(), QStringLiteral("5 of 6 steps complete"));
}
