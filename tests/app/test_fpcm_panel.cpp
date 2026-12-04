// The Field-Programmable Materials panel in the real main window (REQ-CHAT-20261128-160,
// RES-FPCM-027..031): the example's materials and regions; the mechanism designer with what is and is
// not implemented; a cell's response with its envelope class; a configuration of areas, its property
// maps and its saving as a commanded state (undone); electrodes added, refused and segmented; the
// control field solved with its energy check; the datasets in the viewport; the coupled chain and the
// comparison; a sweep as a job; the inverse design and its promotion; transitions; validation; the
// reference application EPEWL-1 as a job (REQ-CHAT-20261128-161).
#include "DocumentController.h"
#include "FpcmController.h"
#include "FpcmPanel.h"
#include "MainWindow.h"
#include "PlotWidget.h"
#include "VisualizationWorkspace.h"

#include <QApplication>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTest>
#include <QTreeWidget>

#include <gtest/gtest.h>

using nlohmann::json;

namespace {

const char* kWave = R"({"plate": {"length": 0.40, "width": 0.26, "regionX": 0.16, "regionY": 0.09, "youngsModulus": 7.0e10, "poissonRatio": 0.33,
  "density": 2700.0, "thickness": 0.001, "lossFactor": 0.002, "elementsPerCell": 2, "border": 0.09, "borderLoss": 2.0},
  "source": {"kind": "line", "position": 0.10, "amplitude": 1.0},
  "targets": [{"id": "upper", "x0": 0.26, "y0": 0.13, "x1": 0.30, "y1": 0.17}, {"id": "lower", "x0": 0.26, "y0": 0.09, "x1": 0.30, "y1": 0.13}],
  "frequency": 5000.0})";

class FpcmPanelTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1500, 950);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/fpcm/programmable-plate.resonant")).ok());
        auto* dock = window_->findChild<QDockWidget*>(QStringLiteral("fpcmDock"));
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
    FpcmPanel& panel() { return window_->fpcmPanel(); }
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(FpcmPanelTest, TheMechanismAndACellsResponse)
{
    EXPECT_EQ(panel().regionChoices(), (QStringList{"strip", "lens"}));
    EXPECT_EQ(panel().materialChoices(), (QStringList{"pzt5a-actuator", "pzt5a-patch"}));
    EXPECT_GT(panel().tree("mechanismsTree")->topLevelItemCount(), 0);
    panel().selectMaterial("pzt5a-actuator");
    EXPECT_GT(panel().tree("materialTree")->topLevelItemCount(), 5);
    panel().setRespond(R"({"voltage": 200})", 0.5);
    panel().button("respondButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("Cell evaluated")) << panel().statusText().toStdString();
}

TEST_F(FpcmPanelTest, AConfigurationItsPropertiesAndACommandedState)
{
    panel().selectRegion("lens");
    panel().setConfiguration(R"({"region": "lens", "frequency": 5000, "base": {"shunt": "short"},
        "areas": [{"x0": 0, "y0": 0, "x1": 0.04, "y1": 0.08, "command": {"shunt": "open"}}]})");
    panel().button("propertiesButton")->click();
    EXPECT_GT(panel().rows("mapsTable"), 0) << panel().statusText().toStdString();
    const int before = panel().states();
    panel().setStateId("left-open");
    panel().button("saveStateButton")->click();
    EXPECT_EQ(panel().states(), before + 1) << panel().statusText().toStdString();
    window_->controller().undo();
    EXPECT_EQ(panel().states(), before);
}

TEST_F(FpcmPanelTest, ElectrodesTheFieldAndTheViewport)
{
    panel().selectRegion("strip");
    EXPECT_EQ(panel().rows("electrodesTable"), 5);
    EXPECT_EQ(panel().rows("channelsTable"), 4);
    // An electrode touching another of a different channel would short two terminals: refused.
    panel().findChild<QLineEdit*>("electrodeEdit")->setText(R"({"id": "bad", "face": "top", "x0": 0.0, "y0": 0.0, "x1": 0.02, "y1": 0.01, "channel": "strip-0-0"})");
    panel().button("addElectrodeButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("Refused")) << panel().statusText().toStdString();
    for (const char* ch : {"strip-0-0", "strip-1-0", "strip-2-0", "strip-3-0"})
        panel().setVoltage(ch, 100.0);
    panel().button("fieldButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("Field solved")) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().text("fieldLabel").contains("supplied")) << panel().text("fieldLabel").toStdString();
    panel().setConfiguration(R"({"region": "strip", "fromField": {"voltages": {"strip-0-0": 100}}})");
    panel().button("sceneButton")->click();
    EXPECT_GT(panel().tree("datasetsTree")->topLevelItemCount(), 5) << panel().statusText().toStdString();
    const size_t layers = window_->visualization().stack().layers().size();
    panel().selectDataset("control/electric-field");
    panel().button("viewportButton")->click();
    EXPECT_TRUE(panel().statusText().contains("shown as a layer")) << panel().statusText().toStdString();
    EXPECT_EQ(window_->visualization().stack().layers().size(), layers + 1);
}

TEST_F(FpcmPanelTest, TheChainTheComparisonAndASweepAsAJob)
{
    panel().selectRegion("lens");
    panel().setWave(kWave);
    panel().setConfiguration(R"({"snapshot": "upper-open", "frequency": 5000})");
    panel().setBaseline(R"({"region": "lens", "uniform": {"shunt": "short"}, "frequency": 5000})");
    panel().button("simulateButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("The coupled chain ran")) << panel().statusText().toStdString();
    panel().button("compareButton")->click();
    EXPECT_TRUE(panel().text("simulationLabel").contains("upper")) << panel().text("simulationLabel").toStdString();
    panel().setFrequencies("4500, 5000");
    panel().button("sweepButton")->click();
    QElapsedTimer t;
    t.start();
    while (panel().jobRunning() && t.elapsed() < 120000)
        QTest::qWait(100);
    EXPECT_TRUE(panel().statusText().startsWith("Sweep finished")) << panel().statusText().toStdString();
    EXPECT_EQ(panel().plot("sweepPlot").pointCount(), 2);
}

TEST_F(FpcmPanelTest, TheLensStudyRunsAsAJob)
{
    // EPEWL-1's reference design laid out around the example's 8 x 8 lens (REQ-CHAT-20261128-161): the
    // example has no voltage-driven cell of the design, so the prestress investigation says so.
    panel().selectRegion("lens");
    panel().button("lensButton")->click();
    EXPECT_TRUE(panel().jobRunning()) << panel().statusText().toStdString();
    QElapsedTimer t;
    t.start();
    while (panel().jobRunning() && t.elapsed() < 300000)
        QTest::qWait(100);
    EXPECT_TRUE(panel().statusText().startsWith("Lens study finished")) << panel().statusText().toStdString();
    EXPECT_EQ(panel().lastResult().value("format", std::string()), "resonant.fpcm-lens-study");
    EXPECT_EQ(panel().lastResult()["cases"].size(), 2u);
    EXPECT_TRUE(panel().text("simulationLabel").contains("Moving the axis")) << panel().text("simulationLabel").toStdString();
    EXPECT_NE(panel().lastResult()["prestress"].value("note", std::string()).find("not investigated"), std::string::npos);
    EXPECT_EQ(panel().plot("sweepPlot").curveCount(), 3);  // the baseline and the two configurations
    EXPECT_GT(panel().plot("sweepPlot").pointCount(), 10);
    EXPECT_GE(panel().tree("simulationTree")->topLevelItemCount(), 4);
}

TEST_F(FpcmPanelTest, InverseDesignTransitionsAndValidation)
{
    panel().selectRegion("lens");
    panel().setWave(kWave);
    panel().setDesign("target.lower.energy", "maximize", "random", 6);
    panel().button("designButton")->click();
    EXPECT_TRUE(panel().text("designLabel").contains("after 6 evaluations")) << panel().text("designLabel").toStdString();
    const int before = panel().states();
    panel().setPromoteId("designed");
    panel().button("promoteButton")->click();
    EXPECT_EQ(panel().states(), before + 1) << panel().statusText().toStdString();
    panel().selectMaterial("pzt5a-actuator");
    panel().button("stepButton")->click();
    EXPECT_GT(panel().plot("transitionPlot").pointCount(), 10) << panel().statusText().toStdString();
    panel().button("cycleButton")->click();
    EXPECT_TRUE(panel().text("transitionLabel").contains("per cycle")) << panel().text("transitionLabel").toStdString();
    panel().button("validateButton")->click();
    EXPECT_GT(panel().tree("validationTree")->topLevelItemCount(), 5);
    panel().setRespond(R"({"voltage": 100})", 0.5);
    panel().button("uncertaintyButton")->click();
    EXPECT_TRUE(panel().text("uncertaintyLabel").contains("standard deviation")) << panel().statusText().toStdString();
}
