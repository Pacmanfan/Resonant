// LumaForge's windows (REQ-CHAT-20261206-013): the home screen, the guided workflow driven through
// its real widgets, project management, the example gallery, the preferences, the guide and the
// About dialog. Every interaction goes through the forms' widgets, as a user's would.
#include "CapabilityMatrix.h"
#include "DesignWorkspace.h"
#include "DocumentationWindow.h"
#include "ExampleGallery.h"
#include "HomeScreen.h"
#include "LumaAboutDialog.h"
#include "LumaMainWindow.h"
#include "LumaPackage.h"
#include "LumaPreferencesStore.h"
#include "LumaProjectController.h"
#include "StagePages.h"
#include "WorkflowPreviews.h"

#include "ui_CalculateStagePage.h"
#include "ui_DesignStagePage.h"
#include "ui_DesignWorkspace.h"
#include "ui_DocumentationWindow.h"
#include "ui_ExampleGallery.h"
#include "ui_HomeScreen.h"
#include "ui_LightStagePage.h"
#include "ui_LumaAboutDialog.h"
#include "ui_ProjectionStagePage.h"
#include "ui_TargetStagePage.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBrowser>

#include <gtest/gtest.h>

#include <fstream>

using namespace lumaforge;
using nlohmann::json;

namespace {

// A main window with every dialog answered by the test, and fresh settings.
struct Window {
    LumaMainWindow window;
    QTemporaryDir folder;
    Window()
    {
        window.setInteractive(false);
        window.askToSave = [] { return QMessageBox::Discard; };
        window.chooseSavePath = [this](bool asFolder) { return folder.filePath(asFolder ? QStringLiteral("design-folder") : QStringLiteral("design.lumaforge")); };
        window.resize(1360, 860);
        window.show();
        QApplication::processEvents();
    }
    DesignWorkspace& ws() { return *window.workspace(); }
    template <class Page>
    Page* page(int stage) { return static_cast<Page*>(ws().page(stage)); }
};

void selectRow(QListWidget* list, const QString& id)
{
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->data(Qt::UserRole).toString() == id) {
            list->setCurrentRow(i);
            return;
        }
    ADD_FAILURE() << "no row " << id.toStdString();
}

class LumaForgeGui : public ::testing::Test {
protected:
    void SetUp() override { QSettings().clear(); }
    void TearDown() override { QSettings().clear(); }
};

}  // namespace

TEST_F(LumaForgeGui, StartsOnTheHomeScreenWithItsFourActions)
{
    Window w;
    EXPECT_EQ(w.window.page(), LumaMainWindow::Page::Home);
    EXPECT_EQ(w.window.windowTitle(), QStringLiteral("LumaForge"));
    Ui::HomeScreen& home = w.window.home()->ui();
    for (QToolButton* b : {home.newDesignButton, home.openExampleButton, home.openProjectButton, home.learnButton})
        EXPECT_TRUE(b->isVisible()) << b->objectName().toStdString();
    EXPECT_EQ(home.taglineLabel->text(), QStringLiteral("Shape Light. Create Form."));
    EXPECT_TRUE(home.recentEmptyLabel->isVisible());
    EXPECT_FALSE(home.recentList->isVisible());
    EXPECT_FALSE(home.physicsLabel->text().isEmpty());
    QTest::mouseClick(home.openExampleButton, Qt::LeftButton);
    EXPECT_EQ(w.window.page(), LumaMainWindow::Page::Examples);
}

TEST_F(LumaForgeGui, ANewDesignWalksTheGuidedWorkflowThroughItsWidgets)
{
    Window w;
    QTest::mouseClick(w.window.home()->ui().newDesignButton, Qt::LeftButton);
    ASSERT_EQ(w.window.page(), LumaMainWindow::Page::Workspace);
    Ui::DesignWorkspace& ws = w.ws().ui();
    EXPECT_EQ(w.ws().shownStage(), 1);
    EXPECT_FALSE(ws.continueButton->isEnabled()) << "an empty target cannot be confirmed";
    EXPECT_FALSE(ws.stageList->item(1)->flags() & Qt::ItemIsEnabled) << "later steps are locked";

    // 1. Target: the text button, then typing.
    auto* target = w.page<TargetStagePage>(1);
    QTest::mouseClick(target->ui().textKindButton, Qt::LeftButton);
    QTest::keyClicks(target->ui().textEdit, QStringLiteral("LUMA"));
    EXPECT_EQ(w.window.controller().project().target.kind, "text");
    EXPECT_EQ(w.window.controller().project().target.text, "LUMA");
    EXPECT_EQ(target->ui().textEdit->text(), QStringLiteral("LUMA")) << "the refresh must not disturb typing";
    EXPECT_TRUE(ws.targetPreview->description().contains(QStringLiteral("LUMA")));
    EXPECT_TRUE(w.window.isWindowModified());
    ASSERT_TRUE(ws.continueButton->isEnabled());
    QTest::mouseClick(ws.continueButton, Qt::LeftButton);
    EXPECT_EQ(w.ws().shownStage(), 2);
    EXPECT_TRUE(ws.stageList->item(0)->text().startsWith(QStringLiteral("✓"))) << ws.stageList->item(0)->text().toStdString();

    // 2. Light: a laser.
    selectRow(w.page<LightStagePage>(2)->ui().lightList, QStringLiteral("laser"));
    EXPECT_EQ(w.window.controller().project().light.preset, "laser");
    EXPECT_FALSE(w.page<LightStagePage>(2)->ui().lightDetailLabel->text().isEmpty());
    QTest::mouseClick(ws.continueButton, Qt::LeftButton);
    EXPECT_EQ(w.ws().shownStage(), 3);

    // 3. Projection: 50 cm away (the spin boxes show millimetres by default).
    auto* projection = w.page<ProjectionStagePage>(3);
    EXPECT_EQ(projection->ui().distanceSpin->suffix(), QStringLiteral(" mm"));
    projection->ui().distanceSpin->setValue(500.0);
    EXPECT_NEAR(w.window.controller().project().projection.distance, 0.5, 1e-9);
    QTest::mouseClick(ws.continueButton, Qt::LeftButton);
    EXPECT_EQ(w.ws().shownStage(), 4);

    // 4. Design: the recommendation explains itself; the material comes from the engine.
    auto* design = w.page<DesignStagePage>(4);
    EXPECT_TRUE(design->ui().recommendationLabel->text().startsWith(QStringLiteral("We selected"))) << design->ui().recommendationLabel->text().toStdString();
    const int bk7 = design->ui().materialCombo->findData(QStringLiteral("n-bk7"));
    ASSERT_GE(bk7, 0);
    design->ui().materialCombo->setCurrentIndex(bk7);
    EXPECT_EQ(w.window.controller().project().design.material, "n-bk7");
    QTest::mouseClick(ws.continueButton, Qt::LeftButton);
    EXPECT_EQ(w.ws().shownStage(), 5);

    // 5. Calculate: checked before the calculation; step 5 completes only with a design validated
    // by forward simulation (LumaForgeDesignGui calculates one).
    auto* calculate = w.page<CalculateStagePage>(5);
    EXPECT_TRUE(calculate->ui().feasibilityFrame->isVisible());
    EXPECT_TRUE(calculate->ui().feasibilityLabel->text().contains(QStringLiteral("can be calculated")))
        << calculate->ui().feasibilityLabel->text().toStdString();
    EXPECT_TRUE(calculate->ui().calculateButton->isEnabled());
    EXPECT_FALSE(calculate->ui().availabilityLabel->isVisible());
    EXPECT_FALSE(calculate->ui().resultFrame->isVisible());
    EXPECT_FALSE(ws.continueButton->isEnabled());
    EXPECT_TRUE(ws.stageList->item(5)->flags() & Qt::ItemIsEnabled) << "step 6 opens with the configuration (it can make the blank)";
    EXPECT_EQ(ws.progressLabel->text(), QStringLiteral("4 of 6 steps complete"));
    QTest::mouseClick(ws.backButton, Qt::LeftButton);
    EXPECT_EQ(w.ws().shownStage(), 4);
}

TEST_F(LumaForgeGui, AdvancedSectionsStayClosedUntilAdvancedMode)
{
    Window w;
    ASSERT_TRUE(w.window.newDesign());
    auto* target = w.page<TargetStagePage>(1);
    EXPECT_FALSE(target->ui().advancedBody->isVisible());
    QTest::mouseClick(target->ui().advancedToggle, Qt::LeftButton);
    EXPECT_TRUE(target->ui().advancedBody->isVisible());
    QTest::mouseClick(target->ui().advancedToggle, Qt::LeftButton);
    EXPECT_FALSE(target->ui().advancedBody->isVisible());
    w.window.findChild<QAction*>(QStringLiteral("actionAdvancedMode"))->trigger();
    EXPECT_TRUE(w.window.preferences().advancedMode);
    EXPECT_TRUE(target->ui().advancedBody->isVisible());
    EXPECT_TRUE(loadLumaPreferences().advancedMode) << "Advanced Mode is remembered";
}

TEST_F(LumaForgeGui, SavesOpensAndRemembersProjects)
{
    Window w;
    ASSERT_TRUE(w.window.newDesign());
    auto* target = w.page<TargetStagePage>(1);
    QTest::mouseClick(target->ui().textKindButton, Qt::LeftButton);
    QTest::keyClicks(target->ui().textEdit, QStringLiteral("SAVE"));
    QTest::mouseClick(w.ws().ui().saveButton, Qt::LeftButton);
    const QString file = w.folder.filePath(QStringLiteral("design.lumaforge"));
    ASSERT_TRUE(QFileInfo::exists(file)) << w.window.lastError().toStdString();
    EXPECT_FALSE(w.window.isWindowModified());
    EXPECT_TRUE(w.ws().ui().stateLabel->text().contains(QStringLiteral("design.lumaforge")));
    EXPECT_EQ(recentProjects().value(0), QFileInfo(file).absoluteFilePath());
    const std::string id = w.window.controller().project().info.id;

    ASSERT_TRUE(w.window.closeDesign());
    EXPECT_EQ(w.window.page(), LumaMainWindow::Page::Home);
    QListWidget* recent = w.window.home()->ui().recentList;
    ASSERT_EQ(recent->count(), 1);
    emit recent->itemActivated(recent->item(0));
    ASSERT_EQ(w.window.page(), LumaMainWindow::Page::Workspace);
    EXPECT_EQ(w.window.controller().project().info.id, id);
    EXPECT_EQ(w.window.controller().project().target.text, "SAVE");
    EXPECT_EQ(target->ui().textEdit->text(), QStringLiteral("SAVE"));
    EXPECT_FALSE(w.window.isWindowModified());

    // Save as a folder: the same project, readable as a folder.
    ASSERT_TRUE(w.window.saveAs(true));
    auto folder = loadLumaProject(w.folder.filePath(QStringLiteral("design-folder")).toStdString());
    ASSERT_TRUE(folder) << folder.message();
    EXPECT_EQ(folder.value().project.info.id, id);

    // A recent project that has gone is shown as missing and cannot be opened.
    ASSERT_TRUE(QFile::remove(file));
    ASSERT_TRUE(w.window.closeDesign());
    bool sawMissing = false;
    for (int i = 0; i < recent->count(); ++i)
        if (recent->item(i)->text().contains(QStringLiteral("(missing)")))
            sawMissing = !(recent->item(i)->flags() & Qt::ItemIsEnabled);
    EXPECT_TRUE(sawMissing);
}

TEST_F(LumaForgeGui, UnsavedChangesAreNeverLostSilently)
{
    Window w;
    ASSERT_TRUE(w.window.newDesign());
    w.window.controller().call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "KEEP"}}}});
    ASSERT_TRUE(w.window.controller().modified());
    int asked = 0;
    w.window.askToSave = [&asked] {
        ++asked;
        return QMessageBox::Cancel;
    };
    EXPECT_FALSE(w.window.newDesign());
    EXPECT_FALSE(w.window.closeDesign());
    EXPECT_EQ(asked, 2);
    EXPECT_EQ(w.window.controller().project().target.text, "KEEP");
    w.window.askToSave = [] { return QMessageBox::Save; };
    EXPECT_TRUE(w.window.newDesign()) << "Save then new";
    EXPECT_TRUE(QFileInfo::exists(w.folder.filePath(QStringLiteral("design.lumaforge"))));
    EXPECT_TRUE(w.window.controller().project().target.text.empty());
}

TEST_F(LumaForgeGui, TheExampleGalleryShowsCardsAndOpensCopies)
{
    QTemporaryDir library;
    LumaProject example = LumaProject::create("Example");
    example.target.kind = "pattern";
    example.target.pattern = "ring";
    example.confirmed = {1, 2, 3};
    ASSERT_TRUE(saveLumaFolder(example, (library.path() + QStringLiteral("/ring")).toStdString()));
    std::ofstream(library.filePath(QStringLiteral("catalog.json")).toStdString())
        << json{{"format", "lumaforge-example-catalog"},
                {"examples",
                 {{{"id", "ring"}, {"name", "Ring of Light"}, {"category", "Patterns"}, {"description", "A ring."}, {"difficulty", "Beginner"}, {"folder", "ring"}},
                  {{"id", "later"}, {"name", "Later"}, {"category", "Advanced"}, {"description", "Soon."}, {"status", "in-preparation"}}}}}
               .dump();
    Window w;
    LumaPreferences p = w.window.preferences();
    p.examplesFolder = library.path().toStdString();
    w.window.applyPreferences(p);
    w.window.showPage(LumaMainWindow::Page::Examples);
    ExampleGallery* gallery = w.window.gallery();
    ASSERT_NE(gallery->openButton(QStringLiteral("ring")), nullptr);
    ASSERT_NE(gallery->openButton(QStringLiteral("later")), nullptr);
    EXPECT_TRUE(gallery->openButton(QStringLiteral("ring"))->isEnabled());
    EXPECT_FALSE(gallery->openButton(QStringLiteral("later"))->isEnabled());
    EXPECT_TRUE(gallery->ui().messageLabel->text().contains(QStringLiteral("1 in preparation")));
    gallery->ui().categoryCombo->setCurrentText(QStringLiteral("Patterns"));
    EXPECT_EQ(gallery->openButton(QStringLiteral("later")), nullptr) << "filtered out";
    QTest::mouseClick(gallery->openButton(QStringLiteral("ring")), Qt::LeftButton);
    ASSERT_EQ(w.window.page(), LumaMainWindow::Page::Workspace);
    EXPECT_EQ(w.window.controller().project().info.name, "Ring of Light");
    EXPECT_NE(w.window.controller().project().info.id, example.info.id);
    EXPECT_TRUE(w.ws().ui().stateLabel->text().contains(QStringLiteral("copy of an example")));
    EXPECT_EQ(w.ws().shownStage(), 4) << "it opens at its first incomplete step";
}

TEST_F(LumaForgeGui, PreferencesApplyToNewDesignsAndTheUnits)
{
    Window w;
    LumaPreferences p;
    p.defaultLight = "flashlight";
    p.defaultDistance = 0.4;
    p.units = "cm";
    saveLumaPreferences(p);
    w.window.applyPreferences(loadLumaPreferences());
    ASSERT_TRUE(w.window.newDesign());
    EXPECT_EQ(w.window.controller().project().light.preset, "flashlight");
    auto* projection = w.page<ProjectionStagePage>(3);
    EXPECT_EQ(projection->ui().distanceSpin->suffix(), QStringLiteral(" cm"));
    EXPECT_NEAR(projection->ui().distanceSpin->value(), 40.0, 1e-9);
    EXPECT_TRUE(w.ws().ui().explainLabel->text().contains(QStringLiteral("contrast"))) << "the flashlight's note";
}

TEST_F(LumaForgeGui, TheGuideAndTheAboutDialogShowWhatLumaForgeIs)
{
    Window w;
    w.window.showGuide(QStringLiteral("GETTING_STARTED.md"));
    DocumentationWindow* guide = w.window.guideWindow();
    ASSERT_NE(guide, nullptr);
    EXPECT_GE(guide->documentCount(), 6);
    EXPECT_EQ(guide->shownDocument(), QStringLiteral("GETTING_STARTED.md"));
    EXPECT_FALSE(guide->ui().browser->toPlainText().isEmpty());
    EXPECT_TRUE(guide->showDocument(QStringLiteral("CAPABILITIES.md")));
    EXPECT_TRUE(guide->ui().browser->toPlainText().contains(QStringLiteral("Diffraction")));
    // The source, projection and material guides, and how LumaForge calculates: the physics it
    // rests on, its approximations and assumptions, what it does not implement, and the
    // references (RES-LUMA-021, REQ-CHAT-20261206-020).
    EXPECT_GE(guide->documentCount(), 15);
    for (const QString page : {QStringLiteral("LIGHTS.md"), QStringLiteral("PROJECTION.md"), QStringLiteral("MATERIALS.md"), QStringLiteral("SCIENCE.md")})
        EXPECT_TRUE(guide->showDocument(page)) << page.toStdString();
    const QString science = guide->ui().browser->toPlainText();
    for (const QString heading : {QStringLiteral("Established physics"), QStringLiteral("Numerical approximations"),
                                  QStringLiteral("Engineering assumptions"), QStringLiteral("Not implemented"), QStringLiteral("References")})
        EXPECT_TRUE(science.contains(heading)) << heading.toStdString();
    guide->close();

    LumaAboutDialog about;
    EXPECT_EQ(about.ui().capabilityTable->rowCount(), int(physicsCapabilities().size()));
    EXPECT_TRUE(about.ui().versionLabel->text().contains(QStringLiteral("0.1.0")));
    // The licence is named where the program shows its notices (RES-REL-002), with whose it is and where its text is.
    const QString details = about.ui().detailsLabel->text();
    EXPECT_TRUE(details.contains(QStringLiteral("GNU Lesser General Public License, version 3"))) << details.toStdString();
    EXPECT_TRUE(details.contains(QStringLiteral("Copyright (C) 2026 the Resonant authors"))) << details.toStdString();
    EXPECT_TRUE(details.contains(QStringLiteral("LICENSE"))) << details.toStdString();
}

TEST_F(LumaForgeGui, TheTargetPreviewShowsTheProcessedTargetAndSaysItIsNotASimulation)
{
    // The preview draws the engine's rasterization of the target (TargetPipeline), never its own.
    LumaProject text;
    text.target.kind = "text";
    text.target.text = "A";
    auto a = processTarget(text, 64);
    ASSERT_TRUE(a) << a.message();
    const QImage drawn = TargetPreview::render(a.value(), QSize(64, 64));
    int lit = 0;
    for (int y = 0; y < drawn.height(); ++y)
        for (int x = 0; x < drawn.width(); ++x)
            lit += qGray(drawn.pixel(x, y)) > 128 ? 1 : 0;
    EXPECT_GT(lit, 40);
    EXPECT_LT(lit, 64 * 64 / 2);
    LumaProject ring;
    ring.target.kind = "pattern";
    ring.target.pattern = "ring";
    auto r = processTarget(ring, 64);
    ASSERT_TRUE(r) << r.message();
    const QImage ri = TargetPreview::render(r.value(), QSize(64, 64));
    EXPECT_LT(qGray(ri.pixel(32, 32)), 64) << "the ring's centre is dark";
    EXPECT_GT(qGray(ri.pixel(32, 32 - 23)), 192) << "the ring itself is lit (radius 40% of the side)";

    Window w;
    ASSERT_TRUE(w.window.newDesign());
    EXPECT_EQ(w.ws().ui().targetPreview->description(), QStringLiteral("No target yet"));
    EXPECT_TRUE(w.ws().ui().schematic->accessibleDescription().contains(QStringLiteral("away")));
}
