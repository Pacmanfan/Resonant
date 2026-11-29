// The Electric Bell panel in the real main window (Prompt 30, Part X; REQ-CHAT-20261128-069;
// RES-BELL-031): the guided setup of the reference system, a change and a rerun that shows its
// effect, the energy pathways, the validation report and the scene by domain - every number
// from ElectricBellService.
#include "DocumentController.h"
#include "ElectricBellController.h"
#include "ElectricBellPanel.h"
#include "MainWindow.h"

#include "coupling/ElectricBellWorkspace.h"
#include "project/Project.h"

#include <QPushButton>
#include <QTest>

#include <gtest/gtest.h>

#include <filesystem>

using namespace resonant;

namespace {

class ElectricBellPanelTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
    }
    void TearDown() override
    {
        window_->close();
        window_.reset();
    }
    ElectricBellPanel& panel() { return window_->electricBellPanel(); }
    std::unique_ptr<MainWindow> window_;
};

double powerIn(const nlohmann::json& result)
{
    return result["result"]["electrical"]["averagePower"]["value"].get<double>();
}

}  // namespace

TEST_F(ElectricBellPanelTest, TheGuidedSetupRunsTheReferenceAndARerunShowsAChange)
{
    // A new project has no bell: the panel says so and offers the reference.
    EXPECT_EQ(panel().systemCount(), 0);
    EXPECT_FALSE(panel().runButton()->isEnabled());
    panel().referenceButton()->click();
    QTest::qWait(20);
    ASSERT_EQ(panel().systemCount(), 1);
    EXPECT_EQ(panel().currentSystem(), "electric-bell-reference");
    ASSERT_TRUE(panel().runButton()->isEnabled());
    // The reference in its steady state, with the model named and the efficiency with its denominator.
    panel().runButton()->click();
    const QString text = panel().resultsText();
    EXPECT_TRUE(text.contains("Voltage amplitude")) << text.toStdString();
    EXPECT_TRUE(text.contains("Conversion efficiency")) << text.toStdString();
    EXPECT_TRUE(text.contains("over")) << text.toStdString();
    EXPECT_TRUE(text.contains("verified")) << text.toStdString();
    const double before = powerIn(panel().lastResult());
    EXPECT_GT(before, 0.0);
    // Every pathway is listed, those outside the boundary as such.
    ASSERT_GE(panel().pathwayRows(), 14);
    int outside = 0;
    for (int r = 0; r < panel().pathwayRows(); ++r)
        outside += panel().pathwayCell(r, 2) == "outside";
    EXPECT_GE(outside, 4);
    // Change the load, apply (an undoable change of the project) and run again: a different power.
    panel().setLoadResistance(9e3);
    panel().applyButton()->click();
    QTest::qWait(20);
    EXPECT_TRUE(panel().statusText().contains("Applied")) << panel().statusText().toStdString();
    auto w = coupling::bellWorkspaceOf(window_->controller().project());
    ASSERT_TRUE(w.ok());
    ASSERT_EQ(w.value().systems.size(), 1u);
    EXPECT_EQ(w.value().systems[0].circuit.resistance, 9e3);
    panel().runButton()->click();
    const double after = powerIn(panel().lastResult());
    EXPECT_GT(after, 0.0);
    EXPECT_GT(std::abs(after - before), 1e-3 * before);
    // Undo restores the stored design.
    window_->controller().undo();
    QTest::qWait(20);
    EXPECT_EQ(coupling::bellWorkspaceOf(window_->controller().project()).value().systems[0].circuit.resistance, 36e3);
}

TEST_F(ElectricBellPanelTest, ValidationAndTheSceneByDomain)
{
    panel().referenceButton()->click();
    QTest::qWait(20);
    panel().validateButton()->click();
    EXPECT_GE(panel().validationRows(), 10);
    EXPECT_TRUE(panel().validationSummary().contains("checks passed")) << panel().validationSummary().toStdString();
    panel().sceneButton()->click();
    const int all = panel().sceneRows();
    EXPECT_GE(all, 20);
    panel().showDomain("Acoustic", false);
    panel().showDomain("Mechanical", false);
    panel().showDomain("Piezoelectric", false);
    panel().showDomain("Energy", false);
    const int electrical = panel().sceneRows();
    EXPECT_GT(electrical, 0);
    EXPECT_LT(electrical, all);
}
