// The Physical Computing Studio in the real main window (REQ-CHAT-20261128-149, RES-PHC-039):
// the catalog's example validated, kept in the project and found again; an operation run and
// drawn from its own numbers; a wave field; a refused request shows nothing.
#include "DocumentController.h"
#include "MainWindow.h"
#include "PhysicalComputingController.h"
#include "PhysicalComputingPanel.h"
#include "PlotWidget.h"

#include "coupling/ComputingRequests.h"

#include <QMessageBox>
#include <QTest>

#include <gtest/gtest.h>

using namespace resonant;
using nlohmann::json;

namespace {

class PhysicalComputingPanelTest : public ::testing::Test {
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
    PhysicalComputingPanel& panel() { return window_->physicalComputingPanel(); }
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(PhysicalComputingPanelTest, TheExampleIsValidatedRunAndDrawnFromItsOwnNumbers)
{
    panel().loadExample();
    ASSERT_TRUE(panel().validateDesign()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().issueCount(), 0);
    EXPECT_EQ(panel().kindChoices().size(), static_cast<int>(coupling::computingRequestCatalog()["requests"].size()));
    panel().selectKind("operation");
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    // The filter's transfer view is the result's own samples.
    ASSERT_TRUE(panel().viewChoices().contains("transfer"));
    panel().selectView("transfer");
    const json& out = panel().result()["result"]["physical"]["outputs"][0];
    // Curve 0 is the empty one that carries the title and axes; the view's curves follow it.
    ASSERT_GT(panel().plot().curveCount(), 1);
    ASSERT_EQ(panel().plot().yValues(1).size(), static_cast<int>(out["transfer"].size()));
    const json& s = out["transfer"][10];
    EXPECT_DOUBLE_EQ(panel().plot().yValues(1)[10], std::abs(std::complex<double>(s[1].get<double>(), s[2].get<double>())));
    EXPECT_FALSE(panel().noteText().isEmpty());
    EXPECT_TRUE(panel().provenance().contains("designKey"));
    // A topology and a transition run from the same design.
    panel().selectKind("transition");
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().viewChoices().contains("transition"));
}

TEST_F(PhysicalComputingPanelTest, ADesignIsKeptInTheProjectAndARefusedRequestShowsNothing)
{
    panel().loadExample();
    ASSERT_TRUE(panel().saveDesign()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().storedCount(), 1);
    EXPECT_EQ(window_->physicalComputing().designs().size(), 1u);
    panel().setDesignText("{}");
    panel().selectStored("example-two-resonator-filter");
    EXPECT_TRUE(panel().designText().contains("example-two-resonator-filter"));
    // A nonlinear operation on a linear configuration is refused; nothing is drawn.
    panel().setRequestText(QString::fromStdString(json{{"kind", "characterize"}, {"configuration", "coupled"}}.dump()));
    EXPECT_FALSE(panel().runRequest());
    EXPECT_TRUE(panel().viewChoices().isEmpty());
    EXPECT_EQ(panel().plot().curveCount(), 0);
    EXPECT_FALSE(panel().statusText().isEmpty());
}
