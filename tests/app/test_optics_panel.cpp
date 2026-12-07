// The Optical Engineering workspace in the real main window (REQ-CHAT-20261206-007, RES-COPT-033): a Sculpting
// Light configuration kept in an empty project, edited (its members, its target, its design parameters) and
// restored, each change one undoable step through OpticsService; a design run as a job with its progress,
// convergence and metrics; a forward validation of the designed element; the six views in the viewport and
// beside it; a multi-condition design's conditions; Demo Studio's optics steps.
#include "DocumentController.h"
#include "MainWindow.h"
#include "OpticsController.h"
#include "FieldImageWidget.h"
#include "OpticsPanel.h"
#include "PlotWidget.h"

#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QTabWidget>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QTreeWidget>

#include <gtest/gtest.h>

using nlohmann::json;

namespace {

class OpticsPanelTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1500, 950);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/optics/sculpting-light.resonant")).ok());
        auto* dock = window_->findChild<QDockWidget*>(QStringLiteral("opticsDock"));
        ASSERT_NE(dock, nullptr);
        dock->show();
        dock->raise();
        QApplication::processEvents();
    }
    void TearDown() override
    {
        window_->close();
        window_.reset();
    }
    OpticsPanel& panel() { return window_->opticsPanel(); }
    template <class W>
    W* widget(const char* name)
    {
        return panel().findChild<W*>(QString::fromLatin1(name));
    }
    json document()
    {
        auto s = window_->optics().scene(panel().currentScene());
        return s ? s.value()["document"] : json();
    }
    // Waits for the panel's run to end; returns whether it succeeded.
    bool waitForRun(int seconds = 240)
    {
        QSignalSpy spy(&panel(), &OpticsPanel::runFinished);
        if (!panel().jobRunning())
            return false;
        if (!spy.wait(seconds * 1000))
            return false;
        return spy.front().at(0).toBool();
    }
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(OpticsPanelTest, AConfigurationIsKeptEditedAndRestoredInUndoableSteps)
{
    EXPECT_EQ(panel().tabChoices(), (QStringList{"Configuration", "Scene", "Target", "Design", "Solver", "View"}));
    const QStringList examples = panel().exampleChoices();
    ASSERT_EQ(examples.size(), 8);
    EXPECT_EQ(examples.front(), "a-refractive-typography");
    // The example project keeps the eight configurations, each from its example.
    const QStringList bundled = panel().sceneChoices();
    ASSERT_EQ(bundled.size(), 8) << "the example project keeps the eight configurations";
    EXPECT_EQ(bundled.front(), "Sculpting Light A");
    EXPECT_EQ(window_->optics().scene("Sculpting Light B").value()["origin"], "example:b-grayscale-caustics");

    // Keep A: the document as the engine reads it, one undoable step; the panel then works on it.
    ASSERT_TRUE(panel().selectExample("a-refractive-typography"));
    widget<QLineEdit>("sceneNameEdit")->setText("A");
    panel().button("keepButton")->click();
    ASSERT_EQ(panel().sceneChoices().size(), 9) << panel().statusText().toStdString();
    ASSERT_TRUE(panel().sceneChoices().contains("A"));
    EXPECT_EQ(panel().currentScene(), "A");
    EXPECT_EQ(document()["format"], "resonant.caustic-design");
    EXPECT_GE(panel().tree("membersTree")->topLevelItemCount(), 5);
    EXPECT_GT(panel().tree("materialsTree")->topLevelItemCount(), 3) << "the reference optical materials";

    // The design editor: the target 100 mm further, read back from the kept document.
    auto* distance = widget<QDoubleSpinBox>("targetDistanceSpin");
    ASSERT_TRUE(distance->isEnabled());
    const double before = distance->value();
    distance->setValue(before + 100.0);
    panel().button("applyParametersButton")->click();
    EXPECT_NEAR(window_->optics().parameters("A").value()["targetDistance"].get<double>() * 1e3, before + 100.0, 1e-6)
        << panel().statusText().toStdString();
    EXPECT_NEAR(widget<QDoubleSpinBox>("targetDistanceSpin")->value(), before + 100.0, 1e-6);

    // The target editor: another text, then a geometric pattern.
    auto* kind = widget<QComboBox>("targetKindCombo");
    kind->setCurrentIndex(kind->findData("text"));
    widget<QLineEdit>("targetTextEdit")->setText("LIGHT");
    panel().button("applyTargetButton")->click();
    EXPECT_EQ(document()["distribution"]["text"], "LIGHT") << panel().statusText().toStdString();
    kind->setCurrentIndex(kind->findData("shapes"));
    auto* shape = widget<QComboBox>("shapeCombo");
    shape->setCurrentIndex(shape->findData("ring"));
    panel().button("applyTargetButton")->click();
    EXPECT_EQ(document()["distribution"]["kind"], "shapes") << panel().statusText().toStdString();
    EXPECT_EQ(document()["distribution"]["shapes"][0]["type"], "ring");

    // A member as the engine's JSON: a refusal keeps the document.
    QTreeWidget* members = panel().tree("membersTree");
    for (int i = 0; i < members->topLevelItemCount(); ++i)
        if (members->topLevelItem(i)->text(0) == "settings")
            members->setCurrentItem(members->topLevelItem(i));
    ASSERT_NE(members->currentItem(), nullptr);
    widget<QPlainTextEdit>("memberEdit")->setPlainText(R"({"fidelity": "extreme"})");
    panel().button("applyMemberButton")->click();
    EXPECT_TRUE(panel().statusText().contains("was not changed")) << panel().statusText().toStdString();
    EXPECT_EQ(document()["settings"]["fidelity"], "standard");

    // Undo walks the edits back one at a time.
    window_->controller().undo();
    EXPECT_EQ(document()["distribution"]["kind"], "text");
    EXPECT_EQ(document()["distribution"]["text"], "LIGHT");

    // Restore: the configuration as it was given.
    panel().button("restoreButton")->click();
    EXPECT_EQ(document()["distribution"]["text"], "RESONANT") << panel().statusText().toStdString();
    EXPECT_NEAR(window_->optics().parameters("A").value()["targetDistance"].get<double>() * 1e3, before, 1e-6);
}

TEST_F(OpticsPanelTest, ADesignRunsAsAJobAndEveryViewShowsItsResult)
{
    QString why;
    ASSERT_TRUE(panel().runDemoStep("optics.scene", {{"example", "a-refractive-typography"}, {"name", "A"}, {"parameters", {{"fidelity", "preview"}}}}, &why))
        << why.toStdString();
    // The element as given, traced first (the View tab not yet shown), as a demonstration does.
    ASSERT_TRUE(panel().runDemoStep("optics.forward", {{"of", "scene"}, {"fidelity", "preview"}, {"tab", "Solver"}}, &why)) << why.toStdString();
    ASSERT_TRUE(waitForRun()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().lastResult().value("operation", std::string()), "forward");
    EXPECT_TRUE(panel().lastDesignId().isEmpty()) << "a forward simulation is not a design";
    ASSERT_TRUE(panel().runDemoStep("optics.view", {{"view", "irradiance"}}, &why)) << why.toStdString();
    ASSERT_TRUE(panel().runDemoStep("optics.design", {{"tab", "Solver"}}, &why)) << why.toStdString();
    EXPECT_TRUE(panel().button("cancelButton")->isEnabled());
    ASSERT_TRUE(waitForRun()) << panel().statusText().toStdString();
    EXPECT_FALSE(panel().lastResultId().isEmpty());
    EXPECT_EQ(panel().lastResult().value("operation", std::string()), "design");
    EXPECT_GE(panel().convergence().curveCount(), 1) << "the convergence of the design";
    EXPECT_GT(panel().tree("metricsTree")->topLevelItemCount(), 5);
    const json metrics = panel().stepOutcome("optics.design")["metrics"];
    ASSERT_TRUE(metrics.contains("improvement.ncc"));
    EXPECT_GT(metrics["improvement.ncc"][1].get<double>(), metrics["improvement.ncc"][0].get<double>()) << "the design improves on the flat plate";
    EXPECT_FALSE(window_->optics().layers().empty()) << "a design is shown in the viewport at once";

    for (const char* view : {"engineering", "rays", "surface", "irradiance", "presentation"}) {
        SCOPED_TRACE(view);
        ASSERT_TRUE(panel().runDemoStep("optics.view", {{"view", view}}, &why)) << why.toStdString();
        EXPECT_EQ(panel().lastView().value("view", std::string()), view);
        EXPECT_FALSE(window_->optics().layers().empty());
        EXPECT_GT(panel().tree("viewSummaryTree")->topLevelItemCount(), 0);
        if (std::string(view) == "irradiance") {
            // The irradiance heat map beside the viewport is drawn: its plot holds the colours of the map.
            auto* heatmap = widget<FieldImageWidget>("heatmapWidget");
            ASSERT_NE(heatmap, nullptr);
            EXPECT_TRUE(heatmap->isVisible());
            QApplication::processEvents();
            const QImage shot = heatmap->grab().toImage();
            // Inside the plot, away from its labels: the map's colours (viridis is dark where the screen is dark), not the
            // window's light background.
            int dark = 0, sampled = 0;
            for (int y = shot.height() / 4; y < 3 * shot.height() / 4; y += 3)
                for (int x = shot.width() / 4; x < 3 * shot.width() / 4; x += 3) {
                    ++sampled;
                    dark += shot.pixelColor(x, y).lightness() < 110 ? 1 : 0;
                }
            EXPECT_GT(dark, sampled / 4) << "the heat map draws the irradiance (" << shot.width() << " x " << shot.height() << ")";
            // Beside it, the target the design was made for (REQ-CHAT-20261206-009).
            auto* intended = widget<FieldImageWidget>("intendedWidget");
            ASSERT_NE(intended, nullptr);
            EXPECT_TRUE(intended->isVisible()) << "a design's irradiance is shown beside its intended target";
            EXPECT_EQ(widget<QLabel>("heatmapTitle")->text(), "Calculated irradiance");
            EXPECT_TRUE(panel().lastView().contains("intendedHeatmap"));
        }
    }
    EXPECT_FALSE(panel().picture().isNull()) << "the cinematic presentation's picture";
    EXPECT_EQ(panel().stepOutcome("optics.view")["picture"]["width"], panel().picture().width());
    EXPECT_FALSE(panel().runDemoStep("optics.view", {{"view", "volume"}}, &why)) << "a caustic design has no volume";
    EXPECT_TRUE(why.contains("volume")) << why.toStdString();
    // Before the design: the flat plate's irradiance.
    ASSERT_TRUE(panel().runDemoStep("optics.view", {{"view", "irradiance"}, {"case", "initial"}}, &why)) << why.toStdString();
    EXPECT_EQ(panel().lastView()["shows"]["case"], "initial");

    // The designed element traced again on its own, then analysed.
    ASSERT_TRUE(panel().runDemoStep("optics.forward", json::object(), &why)) << why.toStdString();
    ASSERT_TRUE(waitForRun()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().lastResult().value("operation", std::string()), "forward");
    ASSERT_TRUE(panel().runDemoStep("optics.analysis", json::object(), &why)) << why.toStdString();
    ASSERT_TRUE(waitForRun()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().lastResult().value("operation", std::string()), "analysis");
    ASSERT_TRUE(panel().runDemoStep("optics.view", {{"view", "irradiance"}, {"case", "final"}}, &why)) << why.toStdString();
    // A forward simulation's irradiance has no intended target beside it.
    ASSERT_TRUE(panel().runDemoStep("optics.forward", {{"of", "scene"}}, &why)) << why.toStdString();
    ASSERT_TRUE(waitForRun()) << panel().statusText().toStdString();
    ASSERT_TRUE(panel().runDemoStep("optics.view", {{"view", "irradiance"}}, &why)) << why.toStdString();
    EXPECT_FALSE(widget<FieldImageWidget>("intendedWidget")->isVisible()) << "nothing was asked of a forward simulation";

    // optics.view "scene": a scene's latest design in this session shown again, after another scene's runs (the
    // flagship's montage, REQ-CHAT-20261206-009); a scene not designed in this session is refused with the reason.
    const QString designA = panel().lastDesignId();
    EXPECT_FALSE(panel().runDemoStep("optics.view", {{"view", "irradiance"}, {"scene", "Sculpting Light B"}}, &why));
    EXPECT_TRUE(why.contains("no design in this session")) << why.toStdString();
    ASSERT_TRUE(panel().runDemoStep("optics.scene", {{"example", "h-beam-shaping"}, {"name", "H"}, {"selected", "uniform-rectangle"}}, &why))
        << why.toStdString();
    // Another scene: A's result is no longer in the viewport or beside it, and the Target tab shows the target H's
    // design uses (its selected one, not the first of its named targets).
    EXPECT_TRUE(window_->optics().layers().empty()) << "a scene is not shown with another scene's result";
    EXPECT_FALSE(widget<FieldImageWidget>("intendedWidget")->isVisible());
    EXPECT_EQ(widget<QComboBox>("targetChoiceCombo")->currentData().toString(), "targets/uniform-rectangle");
    ASSERT_TRUE(panel().runDemoStep("optics.design", {{"fidelity", "preview"}}, &why)) << why.toStdString();
    ASSERT_TRUE(waitForRun()) << panel().statusText().toStdString();
    EXPECT_NE(panel().lastDesignId(), designA);
    ASSERT_TRUE(panel().runDemoStep("optics.view", {{"view", "presentation"}, {"scene", "A"}}, &why)) << why.toStdString();
    EXPECT_EQ(panel().currentScene(), "A");
    EXPECT_EQ(panel().lastDesignId(), designA);
    EXPECT_EQ(panel().lastResultId(), designA);
    EXPECT_FALSE(panel().picture().isNull());
}

TEST_F(OpticsPanelTest, AMultiConditionDesignShowsEachConditionAndACancelledRunSaysSo)
{
    QString why;
    ASSERT_TRUE(panel().runDemoStep("optics.scene", {{"example", "d-angular-multiplexing"}, {"name", "D"}, {"parameters", {{"fidelity", "preview"}}}}, &why))
        << why.toStdString();
    EXPECT_EQ(panel().tree("partsTree")->topLevelItemCount(), 3) << "three conditions";
    ASSERT_TRUE(panel().runDemoStep("optics.design", json::object(), &why)) << why.toStdString();
    ASSERT_TRUE(waitForRun()) << panel().statusText().toStdString();
    for (const char* condition : {"earlier", "middle", "later"}) {
        SCOPED_TRACE(condition);
        ASSERT_TRUE(panel().runDemoStep("optics.view", {{"view", "irradiance"}, {"condition", condition}}, &why)) << why.toStdString();
        EXPECT_EQ(panel().lastView()["shows"]["condition"], condition);
    }
    EXPECT_FALSE(panel().runDemoStep("optics.view", {{"view", "irradiance"}, {"condition", "noon"}}, &why));

    // A run cancelled from the Solver tab ends as cancelled.
    ASSERT_TRUE(panel().runDemoStep("optics.design", {{"fidelity", "high"}}, &why)) << why.toStdString();
    QSignalSpy spy(&panel(), &OpticsPanel::runFinished);
    panel().button("cancelButton")->click();
    ASSERT_TRUE(spy.wait(120000));
    EXPECT_FALSE(spy.front().at(0).toBool());
    EXPECT_TRUE(panel().statusText().contains("cancelled")) << panel().statusText().toStdString();
    EXPECT_FALSE(panel().jobRunning());
}

// The panel shares the right-hand dock column with the other studios (tabified with Field-Programmable
// Materials): every tab scrolls, so it never makes the column, and the main window, taller or wider than they do.
TEST_F(OpticsPanelTest, ThePanelAsksLittleOfTheDockColumnItShares)
{
    EXPECT_LE(panel().minimumSizeHint().height(), 300) << "every tab scrolls";
    EXPECT_LE(panel().minimumSizeHint().width(), 420);
    auto* fpcm = window_->findChild<QDockWidget*>(QStringLiteral("fpcmDock"));
    auto* distributed = window_->findChild<QDockWidget*>(QStringLiteral("distributedDock"));
    auto* optics = window_->findChild<QDockWidget*>(QStringLiteral("opticsDock"));
    ASSERT_TRUE(fpcm && distributed && optics);
    EXPECT_LE(optics->minimumSizeHint().height(), std::max(fpcm->minimumSizeHint().height(), distributed->minimumSizeHint().height()))
        << "no taller than the docks it is tabified with";
    for (const QString& tab : panel().tabChoices()) {
        ASSERT_TRUE(panel().showTab(tab));
        EXPECT_TRUE(panel().isVisible()) << tab.toStdString();
    }
}
