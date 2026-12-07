// LumaForge's inverse design in its windows (REQ-CHAT-20261206-016): step 5 checks whether the
// design can be calculated and offers the changes that make it possible, calculates it as a
// background job with its progress, stage and each round's preliminary result, shows the
// validated result with its measures, tolerance and advice, and the workspace's Comparison tab
// sets the target against the forward-simulated prediction. Driven through the widgets.
#include "ComparisonView.h"
#include "DesignWorkflow.h"
#include "DesignWorkspace.h"
#include "LumaDesign.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "StagePages.h"

#include "ui_CalculateStagePage.h"
#include "ui_DesignWorkspace.h"

#include <QApplication>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTabWidget>
#include <QTest>

#include <gtest/gtest.h>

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

struct DesignWindow {
    LumaMainWindow window;
    DesignWindow()
    {
        window.setInteractive(false);
        window.askToSave = [] { return QMessageBox::Discard; };
        window.resize(1360, 860);
        window.show();
        QApplication::processEvents();
    }
    DesignWorkspace& ws() { return *window.workspace(); }
    LumaProjectController& controller() { return window.controller(); }
    // The word LUMA in sunlight, 0.5 m away, steps 1 to 4 confirmed, preview quality, on step 5.
    void readyForStepFive()
    {
        ASSERT_TRUE(window.newDesign());
        controller().call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "LUMA"}}}});
        controller().call("workflow.update", {{"stage", 3}, {"settings", {{"distance", 0.5}}}});
        controller().call("workflow.update", {{"stage", 5}, {"settings", {{"quality", "preview"}}}});
        for (int s = 1; s <= 4; ++s)
            ASSERT_FALSE(controller().call("workflow.confirm", {{"stage", s}}).is_null());
        ASSERT_TRUE(ws().showStage(5));
        QApplication::processEvents();
    }
    CalculateStagePage* calculate() { return static_cast<CalculateStagePage*>(ws().page(5)); }
    Ui::CalculateStagePage& ui() { return calculate()->ui(); }
};

class LumaForgeDesignGui : public ::testing::Test {
protected:
    void SetUp() override { QSettings().clear(); }
    void TearDown() override { QSettings().clear(); }
};

}  // namespace

TEST_F(LumaForgeDesignGui, CalculatingShowsProgressThenTheValidatedResultAndTheComparison)
{
    DesignWindow w;
    w.readyForStepFive();
    Ui::CalculateStagePage& ui = w.ui();
    EXPECT_TRUE(ui.feasibilityFrame->isVisible());
    EXPECT_TRUE(ui.feasibilityLabel->text().contains(QStringLiteral("can be calculated"))) << ui.feasibilityLabel->text().toStdString();
    EXPECT_TRUE(ui.calculateButton->isEnabled());
    EXPECT_FALSE(ui.resultFrame->isVisible());
    EXPECT_FALSE(ui.refineButton->isVisible());
    EXPECT_FALSE(w.ws().ui().comparisonView->hasImages());
    screenshot(&w.window, "design-ready");

    QSignalSpy started(&w.controller(), &LumaProjectController::designStarted);
    QSignalSpy rounds(&w.controller(), &LumaProjectController::designRoundReady);
    QSignalSpy finished(&w.controller(), &LumaProjectController::designFinished);
    QTest::mouseClick(ui.calculateButton, Qt::LeftButton);
    ASSERT_EQ(started.count(), 1);
    EXPECT_TRUE(w.controller().designRunning());
    EXPECT_TRUE(ui.cancelDesignButton->isVisible());
    EXPECT_TRUE(ui.designProgress->isVisible());
    EXPECT_FALSE(ui.calculateButton->isEnabled());

    // While it runs: the stage in words, and each round's preliminary surface and projection.
    bool sawPreview = false;
    QElapsedTimer timer;
    timer.start();
    while (w.controller().designRunning() && timer.elapsed() < 120000) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        if (!sawPreview && w.controller().designPreview()) {
            sawPreview = true;
            QApplication::processEvents();
            EXPECT_TRUE(w.ws().ui().comparisonView->hasImages());
            EXPECT_TRUE(w.ws().ui().comparisonView->note().startsWith(QStringLiteral("Preliminary")));
            EXPECT_EQ(w.ws().ui().previewTabs->currentWidget(), w.ws().ui().comparisonTab);
            EXPECT_TRUE(ui.designStageLabel->text().contains(QStringLiteral("traced"))) << ui.designStageLabel->text().toStdString();
            screenshot(&w.window, "design-preliminary");
        }
    }
    ASSERT_FALSE(w.controller().designRunning());
    QApplication::processEvents();
    ASSERT_EQ(finished.count(), 1);
    EXPECT_TRUE(finished.front().at(0).toBool()) << finished.front().at(1).toString().toStdString();
    EXPECT_GE(rounds.count(), 1);
    EXPECT_TRUE(sawPreview);
    EXPECT_EQ(w.controller().designPreview(), nullptr);

    // The validated result, in the project.
    const LumaProject& p = w.controller().project();
    const json* d = latestDesign(p);
    ASSERT_NE(d, nullptr);
    EXPECT_TRUE(designCurrent(p, *d));
    EXPECT_TRUE(evaluateWorkflow(p).stages[4].complete);
    EXPECT_TRUE(w.controller().modified());
    EXPECT_FALSE(ui.cancelDesignButton->isVisible());
    EXPECT_TRUE(ui.resultFrame->isVisible());
    EXPECT_FALSE(ui.staleLabel->isVisible());
    EXPECT_FALSE(ui.verdictLabel->text().isEmpty());
    EXPECT_TRUE(ui.metricsLabel->text().contains(QStringLiteral("<table"))) << ui.metricsLabel->text().toStdString();
    EXPECT_TRUE(ui.metricsLabel->text().contains(QStringLiteral("%")));
    EXPECT_FALSE(ui.objectLabel->text().isEmpty());
    EXPECT_TRUE(ui.toleranceLabel->isVisible());
    EXPECT_TRUE(ui.toleranceLabel->text().contains(QStringLiteral("mm")));
    EXPECT_TRUE(ui.refineButton->isVisible());
    EXPECT_TRUE(ui.refineButton->isEnabled());

    // The comparison: the recorded grids, current, not preliminary.
    ComparisonView* view = w.ws().ui().comparisonView;
    EXPECT_EQ(w.ws().ui().previewTabs->currentWidget(), w.ws().ui().comparisonTab);
    ASSERT_TRUE(view->hasImages());
    EXPECT_TRUE(view->isCurrent());
    EXPECT_TRUE(view->note().isEmpty());
    auto images = designImages(p, *d);
    ASSERT_TRUE(images);
    EXPECT_EQ(view->predictedPixels().width(), images.value().nx);
    EXPECT_EQ(view->reliefPixels().width(), images.value().surfaceNx);
    EXPECT_EQ(view->predictedPixels(), ComparisonView::renderPredicted(images.value()));
    // The middle of the image's letters is lit in the prediction as in the target, a corner dark.
    const QImage target = view->targetPixels(), predicted = view->predictedPixels();
    long lit = 0, agree = 0;
    for (int y = 0; y < target.height(); ++y)
        for (int x = 0; x < target.width(); ++x)
            if (qGray(target.pixel(x, y)) > 200) {
                ++lit;
                agree += qGray(predicted.pixel(x, y)) > 100 ? 1 : 0;
            }
    ASSERT_GT(lit, 0);
    EXPECT_GT(double(agree) / double(lit), 0.7);
    screenshot(&w.window, "design-result");
    screenshot(ui.resultFrame, "design-result-card");
    screenshot(view, "design-comparison");

    // A changed configuration marks the result and the comparison out of date.
    w.controller().call("workflow.update", {{"stage", 3}, {"settings", {{"distance", 0.6}}}});
    QApplication::processEvents();
    EXPECT_TRUE(ui.staleLabel->isVisible());
    EXPECT_FALSE(view->isCurrent());
    EXPECT_FALSE(evaluateWorkflow(w.controller().project()).stages[4].complete);
    screenshot(&w.window, "design-stale");
}

TEST_F(LumaForgeDesignGui, AnImpossibleSetupIsExplainedAndItsFixMakesItPossible)
{
    DesignWindow w;
    w.readyForStepFive();
    w.controller().call("workflow.update", {{"stage", 2}, {"settings", {{"preset", "ambient"}}}});
    QApplication::processEvents();
    Ui::CalculateStagePage& ui = w.ui();
    EXPECT_TRUE(ui.feasibilityLabel->text().contains(QStringLiteral("cannot be calculated"))) << ui.feasibilityLabel->text().toStdString();
    EXPECT_TRUE(ui.issuesLabel->isVisible());
    EXPECT_FALSE(ui.calculateButton->isEnabled());
    ASSERT_TRUE(ui.fixButton1->isVisible());
    EXPECT_EQ(ui.fixButton1->text(), QStringLiteral("Use sunlight"));
    EXPECT_FALSE(w.controller().startDesign());
    EXPECT_FALSE(w.controller().designRunning());
    screenshot(&w.window, "design-impossible");

    QTest::mouseClick(ui.fixButton1, Qt::LeftButton);
    QApplication::processEvents();
    EXPECT_EQ(w.controller().project().light.preset, "sunlight");
    EXPECT_TRUE(ui.feasibilityLabel->text().contains(QStringLiteral("can be calculated")));
    EXPECT_TRUE(ui.calculateButton->isEnabled());
    // What remains are warnings (this image's steep edges), not the light.
    EXPECT_FALSE(ui.issuesLabel->text().contains(QStringLiteral("every direction")));
    EXPECT_NE(ui.fixButton1->text(), QStringLiteral("Use sunlight"));
}

TEST_F(LumaForgeDesignGui, ADesignCanBeCancelledAndLeavesTheProjectAsItWas)
{
    DesignWindow w;
    w.readyForStepFive();
    w.controller().call("workflow.update", {{"stage", 5}, {"settings", {{"quality", "validation"}}}});
    QApplication::processEvents();
    QSignalSpy finished(&w.controller(), &LumaProjectController::designFinished);
    QTest::mouseClick(w.ui().calculateButton, Qt::LeftButton);
    ASSERT_TRUE(w.controller().designRunning());
    QTest::mouseClick(w.ui().cancelDesignButton, Qt::LeftButton);
    ASSERT_TRUE(w.controller().waitForDesign(120000));
    ASSERT_EQ(finished.count(), 1);
    EXPECT_FALSE(finished.front().at(0).toBool());
    EXPECT_EQ(latestDesign(w.controller().project()), nullptr);
    EXPECT_FALSE(evaluateWorkflow(w.controller().project()).stages[4].complete);
    EXPECT_FALSE(w.ui().resultFrame->isVisible());
    EXPECT_FALSE(w.ui().cancelDesignButton->isVisible());
    EXPECT_TRUE(w.ui().calculateButton->isEnabled());
}

TEST_F(LumaForgeDesignGui, TheAdvancedObjectivesFollowTheGoalUntilChangedAndCanBeReset)
{
    DesignWindow w;
    w.readyForStepFive();
    w.calculate()->setAdvancedOpen(true);
    QApplication::processEvents();
    Ui::CalculateStagePage& ui = w.ui();
    EXPECT_TRUE(ui.advancedBody->isVisible());
    EXPECT_EQ(ui.methodCombo->count(), 2);
    EXPECT_EQ(ui.methodCombo->currentData().toString(), QStringLiteral("transport"));  // one light
    EXPECT_FALSE(ui.methodCombo->isEnabled()) << "the method follows the design, it is shown, not chosen";
    EXPECT_FALSE(ui.resetWeightsButton->isEnabled());
    EXPECT_EQ(ui.correctionsSpin->value(), 1);  // preview's rounds

    // The goal of step 4 sets the objectives.
    w.controller().call("workflow.update", {{"stage", 4}, {"settings", {{"goal", "simplest"}}}});
    QApplication::processEvents();
    EXPECT_NEAR(ui.smoothingSpin->value(), goalSettings(w.controller().project()).smoothing, 1e-9);
    EXPECT_GT(ui.maxSlopeSpin->value(), 0.0);
    EXPECT_FALSE(ui.resetWeightsButton->isEnabled());

    // An own value replaces the goal's and is kept in the project.
    ui.weightSsimSpin->setValue(2.0);
    QApplication::processEvents();
    EXPECT_DOUBLE_EQ(w.controller().project().design.advanced.value("weightSsim", 0.0), 2.0);
    EXPECT_TRUE(ui.resetWeightsButton->isEnabled());
    EXPECT_TRUE(ui.weightsNoteLabel->text().contains(QStringLiteral("Your own")));
    ui.correctionsSpin->setValue(3);
    QApplication::processEvents();
    auto task = designTask(w.controller().project());
    ASSERT_TRUE(task);
    EXPECT_DOUBLE_EQ(task.value().spec.settings.weightSsim, 2.0);
    EXPECT_EQ(task.value().spec.settings.corrections, 3);
    screenshot(&w.window, "design-advanced");

    QTest::mouseClick(ui.resetWeightsButton, Qt::LeftButton);
    QApplication::processEvents();
    EXPECT_FALSE(w.controller().project().design.advanced.contains("weightSsim"));
    EXPECT_FALSE(w.controller().project().design.advanced.contains("corrections"));
    EXPECT_NEAR(ui.weightSsimSpin->value(), goalSettings(w.controller().project()).weightSsim, 1e-9);
    EXPECT_FALSE(ui.resetWeightsButton->isEnabled());
}
