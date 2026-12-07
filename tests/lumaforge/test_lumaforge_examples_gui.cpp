// The installed example library in LumaForge's windows (REQ-CHAT-20261206-018, RES-LUMA-016):
// the gallery shows each finished example with its thumbnail and calculated result, a finished
// example opens as an untitled copy on its result (step 5 and the Comparison tab, current), and
// the copy can be changed (the target, the distance, the material), calculated again and saved
// as a new project while the original stays unchanged. Driven through the widgets.
#include "ComparisonView.h"
#include "DesignWorkflow.h"
#include "DesignWorkspace.h"
#include "ExampleGallery.h"
#include "IrradianceView.h"
#include "LumaDesign.h"
#include "LumaMainWindow.h"
#include "LumaPackage.h"
#include "LumaProjectController.h"
#include "SimulationRecord.h"
#include "StagePages.h"

#include "ui_CalculateStagePage.h"
#include "ui_DesignStagePage.h"
#include "ui_DesignWorkspace.h"
#include "ui_ExampleGallery.h"
#include "ui_ProjectionStagePage.h"
#include "ui_TargetStagePage.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using namespace lumaforge;
using nlohmann::json;

namespace {

void screenshot(QWidget* widget, const char* name)
{
    const QByteArray dir = qgetenv("LUMAFORGE_SCREENSHOT_DIR");
    if (!dir.isEmpty() && widget)
        QTest::qWait(50);  // the scroll area's deferred layout passes
    if (!dir.isEmpty() && widget)
        widget->grab().save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
}

std::string readFile(const fs::path& p)
{
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

const fs::path kLibrary = fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge";

// A main window using the installed library, with every dialog answered by the test.
struct LibraryWindow {
    LumaMainWindow window;
    QTemporaryDir folder;
    LibraryWindow()
    {
        window.setInteractive(false);
        window.askToSave = [] { return QMessageBox::Discard; };
        window.chooseSavePath = [this](bool asFolder) {
            return folder.filePath(asFolder ? QStringLiteral("my-word") : QStringLiteral("my-word.lumaforge"));
        };
        window.resize(1360, 860);
        window.show();
        LumaPreferences p = window.preferences();
        p.examplesFolder = kLibrary.string();
        window.applyPreferences(p);
        QApplication::processEvents();
    }
    DesignWorkspace& ws() { return *window.workspace(); }
    LumaProjectController& controller() { return window.controller(); }
    template <class Page>
    Page* page(int stage) { return static_cast<Page*>(ws().page(stage)); }
    bool open(const QString& id)
    {
        window.showPage(LumaMainWindow::Page::Examples);
        QPushButton* button = window.gallery()->openButton(id);
        if (!button || !button->isEnabled())
            return false;
        QTest::mouseClick(button, Qt::LeftButton);
        QApplication::processEvents();
        return window.page() == LumaMainWindow::Page::Workspace;
    }
};

class LumaForgeExamplesGui : public ::testing::Test {
protected:
    void SetUp() override { QSettings().clear(); }
    void TearDown() override { QSettings().clear(); }
};

}  // namespace

TEST_F(LumaForgeExamplesGui, TheGalleryShowsTheFinishedExamplesAndEachOpensOnItsResult)
{
    LibraryWindow w;
    w.window.showPage(LumaMainWindow::Page::Examples);
    ExampleGallery* gallery = w.window.gallery();
    EXPECT_TRUE(gallery->ui().messageLabel->text().contains(QStringLiteral("7 example(s) ready to open, 2 in preparation")))
        << gallery->ui().messageLabel->text().toStdString();
    auto* result = gallery->findChild<QLabel*>(QStringLiteral("result-light-writes-a-word"));
    ASSERT_NE(result, nullptr);
    EXPECT_TRUE(result->text().contains(QStringLiteral("similarity 0.94"))) << result->text().toStdString();
    EXPECT_TRUE(result->text().contains(QStringLiteral("(good)")));
    EXPECT_FALSE(gallery->openButton(QStringLiteral("one-object-two-images"))->isEnabled());
    screenshot(&w.window, "examples-gallery");

    for (const QString id : {QStringLiteral("light-writes-a-word"), QStringLiteral("a-picture-made-of-light"), QStringLiteral("the-solar-signature"),
                             QStringLiteral("laser-light-sculptor"), QStringLiteral("the-reflective-signature"),
                             QStringLiteral("many-places-at-once")}) {
        SCOPED_TRACE(id.toStdString());
        ASSERT_TRUE(w.open(id));
        const LumaProject& p = w.controller().project();
        EXPECT_EQ(p.info.origin, "example:" + id.toStdString());
        EXPECT_TRUE(w.controller().path().isEmpty()) << "an untitled copy";
        EXPECT_TRUE(w.ws().ui().stateLabel->text().contains(QStringLiteral("copy of an example")));
        // On its result: step 5, the target beside the simulated image, current.
        EXPECT_EQ(w.ws().shownStage(), 5);
        EXPECT_EQ(w.ws().ui().previewTabs->currentWidget(), w.ws().ui().comparisonTab);
        ComparisonView* view = w.ws().ui().comparisonView;
        ASSERT_TRUE(view->hasImages());
        EXPECT_TRUE(view->isCurrent());
        Ui::CalculateStagePage& calc = w.page<CalculateStagePage>(5)->ui();
        EXPECT_TRUE(calc.resultFrame->isVisible());
        QApplication::processEvents();
        EXPECT_FALSE(calc.resultFrame->visibleRegion().isEmpty()) << "scrolled to the result card";
        EXPECT_FALSE(calc.staleLabel->isVisible());
        EXPECT_FALSE(calc.verdictLabel->text().isEmpty());
        // Its forward simulation is current too: the Simulation tab shows it as such.
        const json* run = latestSimulation(p);
        ASSERT_NE(run, nullptr);
        EXPECT_TRUE(simulationCurrent(p, *run));
        EXPECT_TRUE(w.ws().ui().irradianceView->hasImage());
        EXPECT_TRUE(w.ws().ui().irradianceView->isCurrent());
        EXPECT_TRUE(evaluateWorkflow(p).stages[4].complete);
        if (id == QStringLiteral("light-writes-a-word"))
            screenshot(&w.window, "example-opened");
        if (id == QStringLiteral("many-places-at-once")) {
            EXPECT_TRUE(calc.metricsLabel->text().contains(QStringLiteral("Light shared between the spots"))) << calc.metricsLabel->text().toStdString();
            screenshot(&w.window, "example-spots");
        }
    }
}

TEST_F(LumaForgeExamplesGui, AnExampleIsChangedRecalculatedAndSavedAsANewProject)
{
    LibraryWindow w;
    const std::string original = readFile(kLibrary / "light-writes-a-word" / "lumaforge.json");
    ASSERT_FALSE(original.empty());
    ASSERT_TRUE(w.open(QStringLiteral("light-writes-a-word")));
    const std::string exampleDesign = latestDesign(w.controller().project())->value("id", std::string());

    // Change the word, the distance and the material in their steps.
    ASSERT_TRUE(w.ws().showStage(1));
    auto* target = w.page<TargetStagePage>(1);
    target->ui().textEdit->selectAll();
    QTest::keyClicks(target->ui().textEdit, QStringLiteral("SUN"));
    QApplication::processEvents();
    EXPECT_EQ(w.controller().project().target.text, "SUN");
    ASSERT_TRUE(w.ws().showStage(3));
    w.page<ProjectionStagePage>(3)->ui().distanceSpin->setValue(600.0);
    ASSERT_TRUE(w.ws().showStage(4));
    auto* design = w.page<DesignStagePage>(4);
    design->ui().materialCombo->setCurrentIndex(design->ui().materialCombo->findData(QStringLiteral("polycarbonate")));
    QApplication::processEvents();
    const LumaProject& p = w.controller().project();
    EXPECT_NEAR(p.projection.distance, 0.6, 1e-9);
    EXPECT_EQ(p.design.material, "polycarbonate");

    // The example's result is now out of date; calculate again at preview quality.
    ASSERT_TRUE(w.ws().showStage(5));
    Ui::CalculateStagePage& calc = w.page<CalculateStagePage>(5)->ui();
    EXPECT_TRUE(calc.staleLabel->isVisible());
    EXPECT_FALSE(w.ws().ui().comparisonView->isCurrent());
    calc.qualityCombo->setCurrentIndex(calc.qualityCombo->findData(QStringLiteral("preview")));
    QApplication::processEvents();
    EXPECT_EQ(p.design.quality, "preview");
    ASSERT_TRUE(calc.calculateButton->isEnabled()) << calc.feasibilityLabel->text().toStdString();
    QSignalSpy finished(&w.controller(), &LumaProjectController::designFinished);
    QTest::mouseClick(calc.calculateButton, Qt::LeftButton);
    QElapsedTimer timer;
    timer.start();
    while (w.controller().designRunning() && timer.elapsed() < 180000)
        QApplication::processEvents(QEventLoop::AllEvents, 20);
    ASSERT_FALSE(w.controller().designRunning());
    QApplication::processEvents();
    ASSERT_EQ(finished.count(), 1);
    EXPECT_TRUE(finished.front().at(0).toBool()) << finished.front().at(1).toString().toStdString();
    const json* d = latestDesign(p);
    ASSERT_NE(d, nullptr);
    EXPECT_NE(d->value("id", std::string()), exampleDesign);
    EXPECT_TRUE(designCurrent(p, *d));
    EXPECT_TRUE(w.ws().ui().comparisonView->isCurrent());
    EXPECT_FALSE(calc.staleLabel->isVisible());
    EXPECT_GT(d->value("analysis", json::object()).value("metrics", json::object()).value("ncc", 0.0), 0.6);
    screenshot(&w.window, "example-changed");

    // Saved as a new project; the example itself is unchanged.
    ASSERT_TRUE(w.window.saveAs(true));
    const QString saved = w.folder.filePath(QStringLiteral("my-word"));
    EXPECT_EQ(w.controller().path(), saved);
    auto reloaded = loadLumaProject(saved.toStdString());
    ASSERT_TRUE(reloaded) << reloaded.message();
    EXPECT_EQ(reloaded.value().project.target.text, "SUN");
    EXPECT_EQ(reloaded.value().project.info.origin, "example:light-writes-a-word");
    const json* savedDesign = latestDesign(reloaded.value().project);
    ASSERT_NE(savedDesign, nullptr);
    EXPECT_TRUE(designCurrent(reloaded.value().project, *savedDesign));
    EXPECT_EQ(readFile(kLibrary / "light-writes-a-word" / "lumaforge.json"), original) << "the original example is protected";
}
