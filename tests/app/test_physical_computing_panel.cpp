// The Physical Computing Studio in the real main window (REQ-CHAT-20261128-149, RES-PHC-039):
// the catalog's example validated, kept in the project and found again; an operation run and
// drawn from its own numbers; a wave field; a refused request shows nothing; the full-wave field
// of RAPN-1 in the viewport in step with the plot (REQ-CHAT-20261128-152).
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

TEST_F(PhysicalComputingPanelTest, AFullWaveFieldIsShownInTheViewportInStepWithThePlot)
{
    // RAPN-1's own geometry in the full-wave solver (REQ-CHAT-20261128-152): a coarse, short run.
    const QString path = QStringLiteral(RESONANT_SOURCE_DIR "/examples/computing/rapn-1.resonant");
    ASSERT_TRUE(window_->openProjectFile(path).ok());
    int fields = 0;
    bool lastEmpty = true;
    QObject::connect(&window_->physicalComputing(), &PhysicalComputingController::fieldChanged, window_.get(),
                     [&](const resonant::render::ComplexFieldGrid& g, const resonant::render::FieldDisplay&) {
                         ++fields;
                         lastEmpty = g.empty();
                     });
    panel().selectStored("rapn-1");
    panel().setRequestText(QString::fromStdString(
        json{{"kind", "full-wave"}, {"configuration", "A"}, {"cellSize", 3e-3}, {"duration", 0.01}, {"frames", 6}, {"frameStride", 2}}.dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().fieldPlanes(), (QStringList{"mouths", "necks"}));
    EXPECT_EQ(panel().fieldFrameCount(), 6);
    ASSERT_GE(fields, 1);
    EXPECT_FALSE(lastEmpty);
    // The plot's marker is the time of the frame in the viewport.
    ASSERT_TRUE(panel().viewChoices().contains("cavity-h2"));
    panel().selectView("cavity-h2");
    panel().showFieldFrame(3);
    const double t = panel().result()["result"]["frames"]["times"][3].get<double>();
    EXPECT_DOUBLE_EQ(panel().fieldTime(), t);
    ASSERT_EQ(panel().plot().markers().size(), 1);
    EXPECT_DOUBLE_EQ(panel().plot().markers()[0], 1e3 * t);
    // Played, the frames advance; another plane, or none.
    EXPECT_TRUE(panel().selectFieldPlane("necks"));
    EXPECT_FALSE(panel().selectFieldPlane("nowhere"));
    const int before = fields;
    panel().playField(true);
    QTest::qWait(400);
    panel().playField(false);
    EXPECT_GT(fields, before + 1);
    // A run that is not a full-wave one clears the field.
    panel().setRequestText(QString::fromStdString(json{{"kind", "topology"}, {"configuration", "A"}}.dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().fieldFrameCount(), 0);
    EXPECT_TRUE(lastEmpty);
}
