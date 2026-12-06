// The Energy Harvester workspace in the real main window (Prompt 33 stage 6, REQ-CHAT-20261128-119; RES-REH-038): the
// nine sections of the workflow on REH-1 - a parameter change applied and a rerun that shows its effect, a stage
// replaced, a revision kept with its provenance, the scene with each dataset's physical meaning in a chosen style,
// the instant across the domains, the conservation checks, a comparison with a revision, the optimization problem
// added in the Optimization panel - every number from EnergyHarvesterService and every result naming its revision.
#include "DocumentController.h"
#include "EnergyHarvesterController.h"
#include "EnergyHarvesterPanel.h"
#include "MainWindow.h"
#include "OptimizationController.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include "coupling/EnergyHarvesterWorkspace.h"
#include "optimization/Persistence.h"
#include "project/Project.h"

#include <QApplication>
#include <QDir>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

using namespace resonant;

namespace {

class EnergyHarvesterPanelTest : public ::testing::Test {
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
    EnergyHarvesterPanel& panel() { return window_->energyHarvesterPanel(); }
    std::unique_ptr<MainWindow> window_;
};

double loadPower(const nlohmann::json& out)
{
    return out["result"]["powers"]["loadPower"]["value"].get<double>();
}

}  // namespace

TEST_F(EnergyHarvesterPanelTest, TheWorkflowRunsFromTheDeviceToItsComparison)
{
    // The nine sections, in the order of the engineering process.
    const QStringList titles = panel().sectionTitles();
    ASSERT_EQ(titles.size(), 9);
    for (const char* t : {"Device Architecture", "Acoustic Environment", "Structure and Materials", "Transducer and Circuit", "Simulation", "Results",
                          "Optimization", "Validation", "Comparison"})
        EXPECT_TRUE(titles.join('|').contains(t)) << t;
    // A new project has no harvester: the workspace says so and offers REH-1.
    EXPECT_EQ(panel().deviceCount(), 0);
    EXPECT_FALSE(panel().runButton()->isEnabled());
    panel().referenceButton()->click();
    QTest::qWait(20);
    ASSERT_EQ(panel().deviceCount(), 1);
    EXPECT_EQ(panel().currentDevice(), "reh-1");
    // Its stages with their models; its parameters by section, each with its basis.
    EXPECT_EQ(panel().rows("stage"), 9);
    EXPECT_GT(panel().rows("environment"), 0);
    EXPECT_GT(panel().rows("structure"), 0);
    EXPECT_GT(panel().rows("circuit"), 0);
    // The steady state, named by its revision and settings.
    panel().setAnalysis("harmonic");
    panel().setFrequency(212.0);
    panel().runButton()->click();
    QString text = panel().resultsText();
    EXPECT_TRUE(text.contains("Device reh-1, revision 1")) << text.toStdString();
    EXPECT_TRUE(text.contains("frequencyHz")) << text.toStdString();
    EXPECT_TRUE(text.contains("over")) << text.toStdString();
    EXPECT_TRUE(text.contains("verified")) << text.toStdString();
    EXPECT_GT(panel().rows("chain"), 4);
    const double before = loadPower(panel().lastResult());
    EXPECT_GT(before, 0.0);
    // A changed load, applied as one undoable change, and a rerun: a different power.
    ASSERT_TRUE(panel().setParameter("circuit.resistance", 9e3));
    panel().applyButton()->click();
    QTest::qWait(20);
    EXPECT_TRUE(panel().statusText().contains("Applied")) << panel().statusText().toStdString();
    auto w = coupling::harvesterWorkspaceOf(window_->controller().project());
    ASSERT_TRUE(w.ok());
    EXPECT_DOUBLE_EQ(w.value().devices.front().system.circuit.resistance, 9e3);
    panel().runButton()->click();
    EXPECT_GT(std::abs(loadPower(panel().lastResult()) - before), 1e-3 * before);
    // A revision kept with its provenance; it is offered for comparison.
    panel().setRevisionLabel("9 kOhm load");
    panel().keepRevisionButton()->click();
    QTest::qWait(20);
    ASSERT_EQ(panel().rows("revision"), 1) << panel().statusText().toStdString();
    EXPECT_EQ(panel().cell("revision", 0, 1), "9 kOhm load");
    // A stage replaced by its form: the bare face in the wall.
    panel().setStageForm("collection", R"({"kind": "baffle"})");
    ASSERT_TRUE(panel().replaceStage()) << panel().statusText().toStdString();
    QTest::qWait(20);
    w = coupling::harvesterWorkspaceOf(window_->controller().project());
    EXPECT_EQ(w.value().devices.front().collector.kind, "baffle");
    // The comparison: the bare face against the revision with the Helmholtz resonator.
    ASSERT_GE(panel().designRows(), 1);
    panel().checkDesign(0, true);
    panel().setRange(150.0, 300.0, 61);
    panel().compareButton()->click();
    ASSERT_EQ(panel().rows("comparison"), 2) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().cell("comparison", 1, 6).contains(" x ")) << panel().cell("comparison", 1, 6).toStdString();
    // The conservation checks name their tolerances.
    panel().checkButton()->click();
    EXPECT_GT(panel().rows("check"), 3);
    EXPECT_TRUE(panel().validationSummary().contains("revision")) << panel().validationSummary().toStdString();
}

TEST_F(EnergyHarvesterPanelTest, TheSceneAndTheInstantReadOneStateInTheChosenStyle)
{
    panel().referenceButton()->click();
    QTest::qWait(20);
    panel().setRange(180.0, 260.0, 41);
    panel().setStyle("material-science");
    panel().sceneButton()->click();
    ASSERT_GT(panel().rows("scene"), 20) << panel().statusText().toStdString();
    for (int r = 0; r < panel().rows("scene"); ++r) {
        EXPECT_FALSE(panel().cell("scene", r, 3).isEmpty()) << panel().cell("scene", r, 1).toStdString();
        EXPECT_FALSE(panel().cell("scene", r, 4).isEmpty()) << panel().cell("scene", r, 1).toStdString();
    }
    // The instant: every domain at the selected phase; a quarter period later the values change.
    ASSERT_GT(panel().rows("instant"), 5);
    const QString first = panel().cell("instant", 0, 2);
    panel().setPhase(90);
    EXPECT_NE(panel().cell("instant", 0, 2), first);
    QStringList domains;
    for (int r = 0; r < panel().rows("instant"); ++r)
        domains << panel().cell("instant", r, 0);
    for (const char* d : {"acoustic", "mechanical", "electrical"})
        EXPECT_TRUE(domains.contains(d)) << d;
}

// The scene in the viewport (RES-REH-038, REQ-AUTO-20261206-004): Demonstration O's narration named the standing wave,
// the beam's deflection and the ceramic's strain, but the workspace only listed the scene's datasets - none was drawn.
// A dataset shown is registered with the others and drawn the way its style encodes it: colours, or vectors for
// arrows and for the beam's displacement; a curve is plotted in the panel and two values read in its table, not drawn.
TEST_F(EnergyHarvesterPanelTest, TheScenesDatasetsAreDrawnInTheViewport)
{
    ASSERT_TRUE(window_->openProjectFile(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/energy-harvester.resonant"))));
    QTest::qWait(20);
    ASSERT_TRUE(panel().selectDevice(QStringLiteral("reh-1")));
    QString why;
    EXPECT_FALSE(panel().showDataset(QStringLiteral("acoustic.pressure"), &why));
    EXPECT_TRUE(why.contains(QStringLiteral("compute the scene"))) << why.toStdString();
    panel().setStyle("engineering");
    panel().sceneButton()->click();
    ASSERT_GT(panel().rows("scene"), 10) << panel().statusText().toStdString();

    const auto layerOf = [&](const std::string& dataset) -> const resonant::visualization::Layer* {
        for (const auto& layer : window_->visualization().stack().layers())
            if (layer.dataset == dataset)
                return &layer;
        return nullptr;
    };
    ASSERT_TRUE(panel().showDataset(QStringLiteral("acoustic.pressure"), &why)) << why.toStdString();
    const auto pressure = window_->visualization().registry().field("harvester/acoustic.pressure");
    ASSERT_TRUE(pressure && pressure->geometry);
    ASSERT_NE(layerOf("harvester/acoustic.pressure"), nullptr);
    EXPECT_EQ(layerOf("harvester/acoustic.pressure")->technique, resonant::visualization::Technique::ColorMap);
    EXPECT_NE(window_->visualization().registry().field("harvester/mechanical.strain"), nullptr);  // every dataset registered

    ASSERT_TRUE(panel().showDataset(QStringLiteral("acoustic.velocity"), &why)) << why.toStdString();
    ASSERT_NE(layerOf("harvester/acoustic.velocity"), nullptr);
    EXPECT_EQ(layerOf("harvester/acoustic.velocity")->technique, resonant::visualization::Technique::Glyphs);

    EXPECT_FALSE(panel().showDataset(QStringLiteral("acoustic.standing_wave"), &why));
    EXPECT_TRUE(why.contains(QStringLiteral("plotted"))) << why.toStdString();
    EXPECT_FALSE(panel().showDataset(QStringLiteral("mechanical.strain"), &why));  // a series along the beam
    EXPECT_TRUE(why.contains(QStringLiteral("plotted"))) << why.toStdString();
    EXPECT_FALSE(panel().showDataset(QStringLiteral("acoustic.collector"), &why));  // two values, in the table
    EXPECT_TRUE(why.contains(QStringLiteral("table"))) << why.toStdString();
    EXPECT_FALSE(panel().showDataset(QStringLiteral("no.such-dataset"), &why));

    // The cutaway lies in the pressure's plane behind the wall and the beam's displacement is drawn as arrows; neither
    // covers the field, and every layer shown is drawn (a colour map refuses line cells: the cutaway's electrode was one,
    // and nothing of the cutaway was drawn). A layer's refusal is known only once a frame is built.
    ASSERT_TRUE(panel().showDataset(QStringLiteral("device.cutaway"), &why)) << why.toStdString();
    ASSERT_TRUE(panel().showDataset(QStringLiteral("mechanical.beam_displacement"), &why)) << why.toStdString();
    ASSERT_NE(layerOf("harvester/mechanical.beam_displacement"), nullptr);
    EXPECT_EQ(layerOf("harvester/mechanical.beam_displacement")->technique, resonant::visualization::Technique::Glyphs);
    // Tens of micrometres on a 30 mm beam: the arrows are magnified (the longest a quarter of the beam) and say so.
    const double magnified = layerOf("harvester/mechanical.beam_displacement")->glyphScale;
    EXPECT_GT(magnified, 10.0);
    EXPECT_NE(layerOf("harvester/mechanical.beam_displacement")->name.find("magnified"), std::string::npos);
    EXPECT_TRUE(panel().statusText().contains(QStringLiteral("magnified"))) << panel().statusText().toStdString();  // the panel says so
    window_->viewport().update();
    QApplication::processEvents();
    (void)window_->viewport().grabFramebuffer();
    QApplication::processEvents();
    const auto problems = window_->visualization().problems();
    for (const auto& layer : window_->visualization().stack().layers()) {
        EXPECT_TRUE(layer.visible) << layer.dataset;
        EXPECT_EQ(problems.count(layer.id), 0u) << layer.dataset << ": " << (problems.count(layer.id) ? problems.at(layer.id) : std::string());
    }
    ASSERT_EQ(window_->visualization().stack().layers().size(), 4u);

    // A later scene's plane replaces the earlier one on the same place (it would show through it in stripes).
    ASSERT_TRUE(panel().selectDevice(QStringLiteral("reh-1-channel")));
    panel().sceneButton()->click();
    ASSERT_TRUE(panel().showDataset(QStringLiteral("acoustic.pressure"), &why)) << why.toStdString();
    int visiblePressure = 0, visibleCutaway = 0;
    for (const auto& layer : window_->visualization().stack().layers()) {
        visiblePressure += layer.visible && layer.dataset == "harvester/acoustic.pressure";
        visibleCutaway += layer.visible && layer.dataset == "harvester/device.cutaway";
    }
    EXPECT_EQ(visiblePressure, 1);
    EXPECT_EQ(visibleCutaway, 1);  // behind the wall, it does not lie under the field
}

TEST_F(EnergyHarvesterPanelTest, TheOptimizationProblemIsAddedInTheOptimizationPanel)
{
    panel().referenceButton()->click();
    QTest::qWait(20);
    panel().templateButton()->click();
    QTest::qWait(20);
    const auto problems = optimization::workspaceOf(window_->controller().project()).problems;
    ASSERT_EQ(problems.size(), 1u);
    EXPECT_EQ(problems.front().adapterId, "conversion.energy-harvester");
    ASSERT_EQ(panel().rows("run"), 1);
    EXPECT_EQ(panel().cell("run", 0, 1), "not run yet");
}

TEST_F(EnergyHarvesterPanelTest, TheValidationSectionShowsTheStatusAgainstExperiment)
{
    // The example's device has no laboratory record: it is unvalidated against experiment, and the section says so.
    ASSERT_TRUE(window_->openProjectFile(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/energy-harvester.resonant"))));
    QTest::qWait(20);
    ASSERT_GE(panel().deviceCount(), 1);
    ASSERT_TRUE(panel().selectDevice(QStringLiteral("reh-1")));
    EXPECT_EQ(panel().experimentStatus(), "Against experiment: unvalidated against experiment");
    EXPECT_EQ(panel().rows("lab"), 0);
}

// The configuration persists (REQ-CHAT-20261128-122, 19.7): REH-1 with a changed load and a kept revision, saved to a
// file and opened again in a fresh window, is the same device - the load, the revision with its label, and the same
// steady state, number for number.
TEST_F(EnergyHarvesterPanelTest, AnEditedDeviceAndItsRevisionSurviveSavingAndReopening)
{
    panel().referenceButton()->click();
    QTest::qWait(20);
    ASSERT_TRUE(panel().setParameter("circuit.resistance", 9e3));
    panel().applyButton()->click();
    QTest::qWait(20);
    panel().setRevisionLabel("9 kOhm load");
    panel().keepRevisionButton()->click();
    QTest::qWait(20);
    ASSERT_EQ(panel().rows("revision"), 1) << panel().statusText().toStdString();
    panel().setAnalysis("harmonic");
    panel().setFrequency(212.0);
    panel().runButton()->click();
    const double before = loadPower(panel().lastResult());
    ASSERT_GT(before, 0.0);

    QTemporaryDir folder;
    const QString file = folder.filePath(QStringLiteral("reh-1-edited.resonant"));
    ASSERT_TRUE(window_->saveProjectToFile(file).ok());
    window_->close();
    window_ = std::make_unique<MainWindow>();
    window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
    window_->show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
    ASSERT_TRUE(window_->openProjectFile(file).ok());
    QTest::qWait(20);

    auto w = coupling::harvesterWorkspaceOf(window_->controller().project());
    ASSERT_TRUE(w.ok()) << w.message();
    ASSERT_FALSE(w.value().devices.empty());
    EXPECT_DOUBLE_EQ(w.value().devices.front().system.circuit.resistance, 9e3);
    ASSERT_EQ(panel().rows("revision"), 1);
    EXPECT_EQ(panel().cell("revision", 0, 1), "9 kOhm load");
    panel().setAnalysis("harmonic");
    panel().setFrequency(212.0);
    panel().runButton()->click();
    EXPECT_NEAR(loadPower(panel().lastResult()), before, 1e-12 * before);
}
