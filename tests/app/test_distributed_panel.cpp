// The Distributed Systems panel in the real main window (REQ-CHAT-20261128-178, RES-DPS-032..036): the
// example network on the map with its physical couplings and information channels drawn apart and
// filtered; nodes added, coupled, connected, moved by dragging and undone; refused edits; a node
// inspected in the network's context; the network operated (initialize, step, start, pause, a fault, a
// change of the medium, a reconfiguration, resume to the end, reset) with its two clocks; strategies
// compared; the analysis; and the datasets shown in the visualization workspace and plotted.
#include "DistributedController.h"
#include "DistributedPanel.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "NetworkView.h"
#include "PlotWidget.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include "distributed/DistributedSystem.h"

#include <QApplication>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QDir>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

#include <gtest/gtest.h>

using namespace resonant;
using nlohmann::json;
namespace vis = resonant::visualization;

namespace {

class DistributedPanelTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1500, 950);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/distributed/cooperative-focusing.resonant")).ok());
        // The map counts what it paints: its dock (tabified with others) must be the raised one.
        auto* dock = window_->findChild<QDockWidget*>(QStringLiteral("distributedDock"));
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
    DistributedPanel& panel() { return window_->distributedPanel(); }
    json system() { return window_->distributed().systems()[0]; }
    bool topLevel(QTreeWidget* tree, const QString& section)
    {
        for (int i = 0; i < tree->topLevelItemCount(); ++i)
            if (tree->topLevelItem(i)->text(0) == section)
                return true;
        return false;
    }
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(DistributedPanelTest, TheMapDrawsCouplingsAndChannelsApartAndFiltersThem)
{
    ASSERT_EQ(panel().systemChoices(), QStringList{"cooperative-focusing"});
    EXPECT_EQ(panel().nodeRows(), 7);
    NetworkView& map = panel().networkView();
    map.repaint();
    EXPECT_EQ(map.drawnNodes(), 7);
    EXPECT_EQ(map.drawnCouplings(), 15);  // free field between the six acoustic nodes
    EXPECT_EQ(map.drawnChannels(), 42);   // every node to the six others
    panel().setFilter(true, false);
    map.repaint();
    EXPECT_EQ(map.drawnCouplings(), 15);
    EXPECT_EQ(map.drawnChannels(), 0);
    panel().setFilter(false, true);
    map.repaint();
    EXPECT_EQ(map.drawnCouplings(), 0);
    EXPECT_EQ(map.drawnChannels(), 42);
    panel().setFilter(true, true, "signal-processor");
    map.repaint();
    EXPECT_EQ(map.drawnNodes(), 1);
    EXPECT_EQ(map.drawnCouplings(), 0);
    panel().selectNode("E1");
    panel().setFilter(true, true, QString(), true, 0);
    map.repaint();
    EXPECT_EQ(map.drawnNodes(), 1);
    panel().setFilter(true, true);
}

TEST_F(DistributedPanelTest, NodesAreAddedCoupledConnectedMovedAndUndone)
{
    panel().setNodeForm("E5", "actuator-station", 1.2, 0.0, 0.0, 2e-3);
    panel().button("addNodeButton")->click();
    ASSERT_EQ(panel().nodeRows(), 8) << panel().statusText().toStdString();
    panel().setConnection("E5", "T", "acoustic.freefield.point");
    panel().button("connectButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("Coupled E5 and T")) << panel().statusText().toStdString();
    EXPECT_EQ(system()["couplings"].size(), 16u);
    panel().button("channelButton")->click();
    EXPECT_EQ(system()["channels"].size(), 8u);
    // Refused: a node with itself, and a coupling with a free gain.
    panel().setConnection("E5", "E5", "acoustic.freefield.point");
    panel().button("connectButton")->click();
    EXPECT_TRUE(panel().statusText().contains("two different nodes"));
    panel().setEditText(R"({"operation": "addCoupling", "item": {"id": "g", "mechanism": "acoustic-propagation", "model": "acoustic.freefield.point",
        "from": {"node": "E5", "interface": "mouth"}, "to": {"node": "E1", "interface": "mouth"}, "parameters": {"gain": {"value": 3, "unit": "1"}}}})");
    panel().button("applyEditButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("Refused")) << panel().statusText().toStdString();
    // A drag on the map moves the node: one undoable step.
    NetworkView& map = panel().networkView();
    map.repaint();
    const QPoint from = map.screenOf("R").toPoint();
    QTest::mousePress(&map, Qt::LeftButton, Qt::NoModifier, from);
    QTest::mouseMove(&map, from + QPoint(40, -30));
    QTest::mouseRelease(&map, Qt::LeftButton, Qt::NoModifier, from + QPoint(40, -30));
    EXPECT_TRUE(panel().statusText().startsWith("Moved R on the map")) << panel().statusText().toStdString();
    double x = 0.0;
    const json moved = system();
    for (const auto& n : moved["nodes"])
        if (n["identity"]["id"] == "R")
            x = n["position"][0].get<double>();
    EXPECT_GT(x, 0.9);
    window_->controller().undo();
    const json back = system();
    for (const auto& n : back["nodes"]) {
        if (n["identity"]["id"] == "R") {
            EXPECT_NEAR(n["position"][0].get<double>(), 0.9, 1e-12);
        }
    }
    window_->controller().undo();
    window_->controller().undo();
    window_->controller().undo();
    EXPECT_EQ(panel().nodeRows(), 7);
}

TEST_F(DistributedPanelTest, ANodeIsInspectedInTheNetworksContext)
{
    panel().selectNode("E2");
    EXPECT_TRUE(panel().inspectedText().contains("5 physical neighbours")) << panel().inspectedText().toStdString();
    for (const char* section : {"context", "geometry", "materials", "state", "constitutive", "sensors", "actuators", "controller", "objectives",
                                "communication", "coupling", "energy", "fidelity"})
        EXPECT_TRUE(topLevel(panel().inspectorTree(), section)) << section;
    EXPECT_EQ(panel().lastInspection()["controller"]["policy"]["law"]["id"], "phase-conjugation");
    // The map still shows the whole network while a node is inspected.
    panel().networkView().repaint();
    EXPECT_EQ(panel().networkView().drawnNodes(), 7);
}

TEST_F(DistributedPanelTest, TheNetworkIsOperatedWithItsTwoClocksApart)
{
    panel().setRun(1000.0, 0.05, 2.0, 1.0);
    panel().button("initializeButton")->click();
    ASSERT_TRUE(panel().stateText().contains("initialized")) << panel().statusText().toStdString();
    panel().button("startButton")->click();
    EXPECT_TRUE(panel().running()) << panel().statusText().toStdString();
    QTest::qWait(250);
    panel().button("pauseButton")->click();
    EXPECT_FALSE(panel().running());
    EXPECT_TRUE(panel().stateText().contains("paused")) << panel().stateText().toStdString();
    const long before = panel().lastStatus()["epochs"].get<long>();
    panel().button("stepButton")->click();
    EXPECT_EQ(panel().lastStatus()["epochs"].get<long>(), before + 1);
    // Start applies to an initialized run only: a paused run resumes.
    panel().button("startButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("Refused")) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().clocksText().contains("Simulated time")) << panel().clocksText().toStdString();
    EXPECT_TRUE(panel().clocksText().contains("wall-clock"));
    panel().setFault("actuator-failure", "E1", 0.0, 0.5);
    panel().button("faultButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("Fault actuator-failure of E1")) << panel().statusText().toStdString();
    panel().button("environmentButton")->click();
    EXPECT_TRUE(panel().statusText().contains("the nodes are not told")) << panel().statusText().toStdString();
    panel().setLiveMode("E3", "off");
    panel().button("liveModeButton")->click();
    EXPECT_TRUE(panel().statusText().contains("E3 becomes off")) << panel().statusText().toStdString();
    panel().button("resumeButton")->click();
    QElapsedTimer clock;
    clock.start();
    while (panel().running() && clock.elapsed() < 60000)
        QTest::qWait(50);
    EXPECT_TRUE(panel().stateText().contains("stopped")) << panel().stateText().toStdString();
    EXPECT_EQ(panel().lastStatus()["faultLog"].size(), 2u);
    EXPECT_GT(panel().operationPlot().pointCount(), 10);
    // The datasets of the run: its control series on one time axis, and a plot of one.
    panel().button("sceneButton")->click();
    EXPECT_TRUE(panel().statusText().contains("the run at t = 1.95 s")) << panel().statusText().toStdString();
    panel().selectDataset("control/efficiency");
    panel().button("plotSeriesButton")->click();
    EXPECT_TRUE(panel().statusText().startsWith("Plotted")) << panel().statusText().toStdString();
    panel().button("resetButton")->click();
    EXPECT_TRUE(panel().stateText().contains("epoch 0 of 40")) << panel().stateText().toStdString();
}

TEST_F(DistributedPanelTest, StrategiesAnalysisAndTheVisualizationEngine)
{
    panel().setRun(1000.0, 0.05, 1.5, 1.0);
    panel().setStrategies(R"([{"name": "as described"}, {"name": "E2 off", "edits": [{"operation": "setMode", "node": "E2", "mode": "off"}]}])");
    panel().button("compareButton")->click();
    EXPECT_EQ(panel().strategyRows(), 2) << panel().statusText().toStdString();
    panel().setDrive("focused");
    panel().button("analyzeButton")->click();
    for (const char* view : {"physicalConnectivity", "informationConnectivity", "couplingStrength", "signalPaths", "propagationDelay", "nodeHealth",
                             "synchronization", "energyTransfer", "objectivePerformance", "faultImpact"})
        EXPECT_TRUE(topLevel(panel().analysisTree(), view)) << view;
    EXPECT_NEAR(panel().lastAnalysis()["objectivePerformance"]["solved"]["efficiency"].get<double>(), 1.0, 1e-9);
    panel().button("sceneButton")->click();
    EXPECT_GT(panel().datasetsTree()->topLevelItemCount(), 12);
    EXPECT_GT(panel().pathwayRows(), 0);
    const size_t layers = window_->visualization().stack().layers().size();
    panel().selectDataset("wave/pressure");
    panel().button("viewportButton")->click();
    EXPECT_TRUE(panel().statusText().contains("shown as a layer")) << panel().statusText().toStdString();
    EXPECT_EQ(window_->visualization().stack().layers().size(), layers + 1);
    EXPECT_TRUE(window_->visualization().registry().field("distributed/cooperative-focusing/wave/intensity") != nullptr);
    panel().selectDataset("wave/intensity");
    panel().button("viewportButton")->click();
    EXPECT_EQ(window_->visualization().stack().layers().size(), layers + 2) << panel().statusText().toStdString();
}

// What Demonstration U shows is drawn (REQ-AUTO-20261206-006): the pressure the nodes make on the plane over its
// whole extent (its grid spanned a fortieth of it), and the membranes' stiffness - values at four points, which the
// colour map refused - on a cube around each point. After a rendered frame no layer reports a problem.
TEST_F(DistributedPanelTest, TheScenesFieldAndItsPointValuesAreDrawn)
{
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/distributed/can-1.resonant")).ok());
    panel().setDrive("focused");
    panel().button("sceneButton")->click();
    ASSERT_GT(panel().datasetsTree()->topLevelItemCount(), 12) << panel().statusText().toStdString();
    QString why;
    ASSERT_TRUE(panel().showDataset("wave/pressure", &why)) << why.toStdString();
    // Lines (couplings, channels) are the map's: refused with the reason, not reported shown and drawn as nothing.
    EXPECT_FALSE(panel().showDataset("network/coupling-delay", &why));
    EXPECT_TRUE(why.contains("map")) << why.toStdString();
    ASSERT_TRUE(panel().showDataset("material/layer-stiffness", &why)) << why.toStdString();
    const auto& layers = window_->visualization().stack().layers();
    ASSERT_GE(layers.size(), 2u);
    const vis::Layer& markers = layers.back();
    EXPECT_NE(markers.dataset.find("material/layer-stiffness/markers"), std::string::npos) << markers.dataset;
    EXPECT_NE(markers.name.find("cube"), std::string::npos) << markers.name;
    const auto stiffness = window_->visualization().registry().field(markers.dataset);
    ASSERT_NE(stiffness, nullptr);
    const auto points = window_->visualization().registry().field(markers.dataset.substr(0, markers.dataset.size() - std::string("/markers").size()));
    ASSERT_NE(points, nullptr);
    EXPECT_EQ(stiffness->tupleCount(), 6 * points->tupleCount());  // six faces a point, each its point's value
    EXPECT_EQ(stiffness->real(0, 6), points->real(0, 1));
    // The plane spans its extent: its samples reach from one corner to the other, around the nodes.
    std::shared_ptr<const vis::FieldDataset> pressure;
    for (const auto& l : layers)
        if (l.dataset.find("wave/pressure") != std::string::npos) {
            pressure = window_->visualization().registry().field(l.dataset);
            // Its colour scale is the coherent optimum at the target, the same for every drive, and its name says so.
            EXPECT_FALSE(l.scale.automaticRange);
            EXPECT_EQ(l.scale.minimum, 0.0);
            EXPECT_GT(l.scale.maximum, 0.0);
            EXPECT_NE(l.name.find("colour scale"), std::string::npos) << l.name;
            EXPECT_NE(l.name.find("coherent optimum"), std::string::npos) << l.name;
            EXPECT_LT(l.scale.opacity, 0.5);  // dimmed under the markers, whose colours it shares
        }
    ASSERT_NE(pressure, nullptr);
    const auto& grid = pressure->geometry->grid;
    EXPECT_GT((grid.point(grid.nu - 1, grid.nv - 1, 0) - grid.point(0, 0, 0)).norm(), 1.0);  // metres, not centimetres
    window_->viewport().update();
    QApplication::processEvents();
    (void)window_->viewport().grabFramebuffer();
    QApplication::processEvents();
    const auto problems = window_->visualization().problems();
    for (const auto& layer : layers) {
        if (layer.dataset.find("wave/pressure") == std::string::npos && layer.dataset.find("layer-stiffness") == std::string::npos)
            continue;
        EXPECT_TRUE(layer.visible) << layer.dataset;
        EXPECT_EQ(problems.count(layer.id), 0u) << layer.dataset << ": " << (problems.count(layer.id) ? problems.at(layer.id) : std::string());
    }
}

TEST_F(DistributedPanelTest, TheCan1StudyRunsInTheAnalysisSection)
{
    // CAN-1 (REQ-CHAT-20261128-179, RES-DPS-041) on its reference network: every experiment from the distributed models.
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/distributed/can-1.resonant")).ok());
    QApplication::processEvents();
    panel().selectSystem("can-1");
    panel().button("can1Button")->click();
    EXPECT_TRUE(panel().statusText().startsWith("CAN-1: 6 experiments")) << panel().statusText().toStdString();
    EXPECT_EQ(panel().lastAnalysis().value("format", std::string()), "resonant.distributed-can-1");
    EXPECT_EQ(panel().analysisTree()->topLevelItemCount(), 4);
    EXPECT_TRUE(panel().showSection("analysis"));
    EXPECT_FALSE(panel().showSection("nowhere"));
}

// Save and reload (REQ-CHAT-20261128-180, RES-DPS-042): a node added, coupled and connected in the
// panel is in the project file, and the reopened network is the same document.
TEST_F(DistributedPanelTest, TheEditedNetworkIsKeptWithTheProjectFile)
{
    panel().setNodeForm("E5", "actuator-station", 1.2, 0.0, 0.0, 2e-3);
    panel().button("addNodeButton")->click();
    ASSERT_EQ(panel().nodeRows(), 8) << panel().statusText().toStdString();
    panel().setConnection("E5", "T", "acoustic.freefield.point");
    panel().button("connectButton")->click();
    panel().button("channelButton")->click();
    const json before = system();
    ASSERT_EQ(before["couplings"].size(), 16u);
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = QDir(dir.path()).filePath(QStringLiteral("network.resonant"));
    ASSERT_TRUE(window_->saveProjectToFile(path).ok());
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/distributed/cooperative-focusing.resonant")).ok());
    EXPECT_EQ(panel().nodeRows(), 7);
    ASSERT_TRUE(window_->openProjectFile(path).ok());
    EXPECT_EQ(system(), before);
    EXPECT_EQ(panel().nodeRows(), 8);
}
