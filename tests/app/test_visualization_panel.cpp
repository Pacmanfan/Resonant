// The visualization dock (REQ-CHAT-20261128-031, RES-VIS-087..089): from the main window a user
// creates layers with useful defaults, edits a layer's colour map and range, switches its
// technique (a technique that does not fit is refused and said), probes, changes the time, compares two
// datasets, saves and restores a presentation state, and sees a demonstration's layers - all
// through the one workspace the Demo Studio uses.
#include "MainWindow.h"
#include "ViewportWidget.h"
#include "VisualizationPanel.h"
#include "VisualizationWorkspace.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QSlider>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolBox>

#include <gtest/gtest.h>

using resonant::Vec3;
namespace vis = resonant::visualization;

namespace {

vis::Metadata metadata(const std::string& id, const std::string& unit, vis::TimeKind time = vis::TimeKind::Static)
{
    vis::Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = id;
    m.quantity = {id, id, unit};
    m.spacing = 0.1;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Synthetic;
    m.time.kind = time;
    m.declareUnknown("uncertainty", "constructed");
    return m;
}

std::shared_ptr<const vis::Geometry> plane()
{
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.nu = g.nv = 21;
    return std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
}

// p(x, y, t) = (1 + t) x at t = 0, 1, 2 s.
std::shared_ptr<const vis::FieldDataset> series(double scale)
{
    auto d = std::make_shared<vis::FieldDataset>();
    d->name = "pressure";
    d->metadata = metadata("pressure", "Pa", vis::TimeKind::Series);
    d->metadata.time.origin = "the start of the run";
    d->geometry = plane();
    for (int k = 0; k < 3; ++k) {
        std::vector<double> v;
        for (std::size_t i = 0; i < d->geometry->pointCount(); ++i)
            v.push_back(scale * (1.0 + k) * d->geometry->position(i).x());
        d->frames.push_back({static_cast<double>(k), {vis::ValueView::own(v)}});
    }
    return d;
}

template <typename T>
T* child(QWidget& w, const char* name)
{
    T* c = w.findChild<T*>(QString::fromLatin1(name));
    EXPECT_NE(c, nullptr) << name;
    return c;
}

}  // namespace

class VisualizationPanelTest : public ::testing::Test {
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
    std::unique_ptr<MainWindow> window_;
};

TEST_F(VisualizationPanelTest, LayersAreCreatedEditedSwitchedProbedTimedComparedAndRestored)
{
    QDockWidget* dock = window_->findChild<QDockWidget*>(QStringLiteral("visualizationDock"));
    ASSERT_NE(dock, nullptr);
    dock->show();
    VisualizationPanel& panel = window_->visualizationPanel();
    VisualizationWorkspace& w = window_->visualization();
    EXPECT_EQ(panel.sections(), (QStringList{"Layers", "Layer", "Probe", "Time", "Slice", "Camera", "Compare", "Presets", "Diagnostics"}));
    w.registerField("run-a", series(1.0));
    w.registerField("run-b", series(0.5));

    // Create: the dataset chosen, the technique automatic (a colour map of a planar scalar).
    auto* dataset = child<QComboBox>(panel, "visualizationNewDataset");
    dataset->setCurrentText(QStringLiteral("run-a"));
    QTest::mouseClick(child<QPushButton>(panel, "visualizationAddLayer"), Qt::LeftButton);
    ASSERT_EQ(w.stack().layers().size(), 1u);
    EXPECT_EQ(w.stack().layers()[0].technique, vis::Technique::ColorMap);
    EXPECT_EQ(panel.selectedLayer(), w.stack().layers()[0].id);
    QTest::qWait(50);
    EXPECT_EQ(w.drawnLayers().size(), 1u);

    // Edit: another colour map, a fixed range.
    panel.showSection(QStringLiteral("Layer"));
    child<QComboBox>(panel, "visualizationColorMap")->setCurrentIndex(child<QComboBox>(panel, "visualizationColorMap")->findData(QStringLiteral("gray")));
    EXPECT_EQ(w.stack().layers()[0].scale.colorMap, "gray");
    child<QCheckBox>(panel, "visualizationAutomaticRange")->setChecked(false);
    child<QDoubleSpinBox>(panel, "visualizationMaximum")->setValue(5.0);
    EXPECT_FALSE(w.stack().layers()[0].scale.automaticRange);
    EXPECT_DOUBLE_EQ(w.stack().layers()[0].scale.maximum, 5.0);

    // Switch: contour lines fit; a volume of a plane does not, and is said, not applied.
    auto* technique = child<QComboBox>(panel, "visualizationTechnique");
    technique->setCurrentIndex(technique->findData(QStringLiteral("contours")));
    EXPECT_EQ(w.stack().layers()[0].technique, vis::Technique::Contours);
    technique->setCurrentIndex(technique->findData(QStringLiteral("volume")));
    EXPECT_EQ(w.stack().layers()[0].technique, vis::Technique::Contours);
    EXPECT_TRUE(child<QLabel>(panel, "visualizationLayerProblem")->text().contains(QStringLiteral("three-dimensional")));

    // Probe: the value at (0.5, 0, 0) at t = 0 is 0.5 Pa.
    panel.probeAt(Vec3(0.5, 0.0, 0.0));
    auto* readings = child<QTableWidget>(panel, "visualizationReadings");
    ASSERT_EQ(readings->rowCount(), 1);
    EXPECT_EQ(readings->item(0, 2)->text(), QStringLiteral("Pa"));
    EXPECT_EQ(readings->item(0, 1)->text(), QStringLiteral("0.5"));

    // Time: a step goes to the next recorded instant, and the probe reads that frame.
    QTest::mouseClick(child<QPushButton>(panel, "visualizationStep"), Qt::LeftButton);
    EXPECT_DOUBLE_EQ(w.time(), 1.0);
    panel.probeAt(Vec3(0.5, 0.0, 0.0));
    EXPECT_EQ(readings->item(0, 1)->text(), QStringLiteral("1"));
    EXPECT_TRUE(child<QLabel>(panel, "visualizationTimeLabel")->text().contains(QStringLiteral("3 recorded instants")));

    // Compare: A - B as a new dataset and a diverging layer.
    child<QComboBox>(panel, "visualizationCompareA")->setCurrentText(QStringLiteral("run-a"));
    child<QComboBox>(panel, "visualizationCompareB")->setCurrentText(QStringLiteral("run-b"));
    QTest::mouseClick(child<QPushButton>(panel, "visualizationCompare"), Qt::LeftButton);
    ASSERT_EQ(w.stack().layers().size(), 2u);
    EXPECT_EQ(w.stack().layers()[1].dataset, "run-a - run-b");
    EXPECT_EQ(w.stack().layers()[1].scale.colorMap, "blue-white-red");
    const auto diff = w.registry().field("run-a - run-b");
    ASSERT_NE(diff, nullptr);
    EXPECT_NEAR(diff->real(1, diff->geometry->grid.index(15, 10, 0)), 0.5 * 2.0 * 0.5, 1e-12);  // (1 - 0.5) (1 + 1) x at x = 0.5

    // Save, change, restore: the state comes back.
    auto* states = child<QComboBox>(panel, "visualizationStates");
    states->setCurrentText(QStringLiteral("two layers"));
    QTest::mouseClick(child<QPushButton>(panel, "visualizationSaveState"), Qt::LeftButton);
    panel.selectLayer(w.stack().layers()[0].id);
    QTest::mouseClick(child<QPushButton>(panel, "visualizationRemoveLayer"), Qt::LeftButton);
    ASSERT_EQ(w.stack().layers().size(), 1u);
    states->setCurrentText(QStringLiteral("two layers"));
    QTest::mouseClick(child<QPushButton>(panel, "visualizationRestoreState"), Qt::LeftButton);
    ASSERT_EQ(w.stack().layers().size(), 2u);
    EXPECT_EQ(w.stack().layers()[0].technique, vis::Technique::Contours);
    EXPECT_DOUBLE_EQ(w.time(), 1.0);
    EXPECT_EQ(child<QListWidget>(panel, "visualizationLayers")->count(), 2);

    // A state to a file and back (a reproducible view across sessions).
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("state.json"));
    ASSERT_TRUE(w.exportState("two layers", file));
    auto imported = w.importState(file);
    ASSERT_TRUE(imported) << imported.message();
    EXPECT_EQ(imported.value(), "two layers");
    EXPECT_FALSE(w.importState(dir.filePath(QStringLiteral("nothing.json"))));

    // Hiding a layer from its check box.
    auto* list = child<QListWidget>(panel, "visualizationLayers");
    list->item(1)->setCheckState(Qt::Unchecked);
    EXPECT_FALSE(w.stack().layers()[1].visible);
    // Diagnostics say what is drawn.
    panel.refresh();
    EXPECT_TRUE(child<QLabel>(panel, "visualizationDiagnostics")->text().contains(QStringLiteral("2 layers")));
}

TEST_F(VisualizationPanelTest, ADemonstrationsLayersAppearInTheDock)
{
    VisualizationWorkspace& w = window_->visualization();
    w.registerField("run-a", series(1.0));
    nlohmann::json out;
    ASSERT_TRUE(w.demoAction({{"op", "add"}, {"layer", {{"id", "shown"}, {"technique", "color-map"}, {"dataset", "run-a"}}}}, out, *window_));
    auto* list = child<QListWidget>(window_->visualizationPanel(), "visualizationLayers");
    ASSERT_EQ(list->count(), 1);
    EXPECT_EQ(list->item(0)->data(Qt::UserRole).toString(), QStringLiteral("shown"));
}

// REQ-CHAT-20261203-003: a streamline layer over a whole field keeps within the view's line and point
// budgets, and what it leaves out is reported - in the dock's diagnostics once the layer is built for a
// frame, and in the Demo Studio's screenshot result.
TEST_F(VisualizationPanelTest, AStreamlineLayerThatLeavesLinesOutSaysSoInTheDiagnosticsAndTheScreenshot)
{
    QDockWidget* dock = window_->findChild<QDockWidget*>(QStringLiteral("visualizationDock"));
    ASSERT_NE(dock, nullptr);
    dock->show();
    VisualizationPanel& panel = window_->visualizationPanel();
    VisualizationWorkspace& w = window_->visualization();
    // A circulating flow on 401 x 401 samples: every 4th sample would seed 101 x 101 closed lines.
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.nu = g.nv = 401;
    auto flow = std::make_shared<vis::FieldDataset>();
    flow->name = "intensity";
    flow->metadata = metadata("intensity", "W/m^2");
    flow->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    flow->layout = vis::ComponentLayout::vector();
    std::vector<double> x, y, z;
    for (std::size_t i = 0; i < flow->geometry->pointCount(); ++i) {
        const Vec3 p = flow->geometry->position(i);
        x.push_back(-p.y());
        y.push_back(p.x());
        z.push_back(0.0);
    }
    flow->frames.push_back({0.0, {vis::ValueView::own(x), vis::ValueView::own(y), vis::ValueView::own(z)}});
    w.registerField("intensity", flow);
    QSignalSpy built(&w, &VisualizationWorkspace::layersBuilt);
    nlohmann::json out;
    ASSERT_TRUE(w.demoAction({{"op", "add"}, {"layer", {{"id", "flow"}, {"technique", "streamlines"}, {"dataset", "intensity"}}}}, out, *window_));
    // The screenshot draws the frame now: the layer is built within the budget and the result says what it left out.
    nlohmann::json shot;
    ASSERT_TRUE(w.demoAction({{"op", "screenshot"}}, shot, *window_));
    ASSERT_TRUE(shot.contains("notices")) << shot.dump();
    const auto notices = shot["notices"].value("flow", std::vector<std::string>{});
    ASSERT_EQ(notices.size(), 2u) << shot.dump();
    EXPECT_NE(notices[0].find("line budget"), std::string::npos) << notices[0];
    EXPECT_NE(notices[1].find("point budget"), std::string::npos) << notices[1];
    EXPECT_EQ(w.drawnLayers(), std::vector<std::string>{"flow"});
    // The dock's diagnostics say it once the frame is done (the workspace's layersBuilt, queued after it).
    ASSERT_TRUE(built.count() > 0 || built.wait(30000));
    const QString diagnostics = child<QLabel>(panel, "visualizationDiagnostics")->text();
    EXPECT_TRUE(diagnostics.contains(QStringLiteral("flow within the budget: streamlines: seeds every"))) << diagnostics.toStdString();
    EXPECT_TRUE(diagnostics.contains(QStringLiteral("point budget"))) << diagnostics.toStdString();
}
