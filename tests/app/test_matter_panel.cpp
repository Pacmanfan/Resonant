// The Matter panel in the real main window (RES-FAM-019): the energy converter's regions and
// stack drawn as an idealized model with its interfaces, the harvester analysed and plotted,
// the film found infeasible and explored (findings apart from hypotheses), mechanisms between
// domains, an alternative duplicated and undone, the architectures compared, and a stack
// refused by the coupled engine; a barrier stack added to it.
#include "DocumentController.h"
#include "MainWindow.h"
#include "MatterController.h"
#include "MatterPanel.h"
#include "StackView.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"
#include "render/ScalarMeshLayer.h"
#include "services/Services.h"

#include <QAction>
#include <QDockWidget>
#include <QFile>
#include <QImage>
#include <QPushButton>
#include <QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <random>

namespace fs = std::filesystem;

namespace {

class MatterPanelTest : public ::testing::Test {
protected:
    void open(const std::string& file)
    {
        std::random_device rd;
        dir_ = fs::temp_directory_path() / ("resonant-matterui-" + std::to_string(rd()));
        fs::create_directories(dir_);
        fs::copy_file(fs::path(RESONANT_SOURCE_DIR) / "examples" / "matter" / file, dir_ / file);
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        ASSERT_TRUE(window_->openProjectFile(QString::fromStdString((dir_ / file).string())).ok());
        QTest::qWait(20);
    }
    void TearDown() override
    {
        if (window_)
            window_->close();
        window_.reset();
        std::error_code ec;
        fs::remove_all(dir_, ec);
    }
    MatterPanel& panel() { return window_->matterPanel(); }
    fs::path dir_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(MatterPanelTest, TheEnergyConverterFromRegionsToAlternatives)
{
    open("b-energy-converter.resonant");
    ASSERT_EQ(panel().architectureCount(), 2);
    panel().selectArchitecture("arch-bonded");
    EXPECT_EQ(panel().regionRows(), 6);
    EXPECT_EQ(panel().stackView()->layerCount(), 6);
    EXPECT_EQ(panel().stackView()->interfaceCount(), 5);
    EXPECT_EQ(panel().interfaceRows(), 5);
    EXPECT_TRUE(panel().stackView()->caption().startsWith("Idealized model")) << panel().stackView()->caption().toStdString();
    // The harvester, plotted over frequency.
    panel().selectAnalysis("harvester");
    panel().setOptions("{\"tipMass\": 0.002}");
    panel().runButton()->click();
    EXPECT_TRUE(panel().resultText().contains("power =")) << panel().resultText().toStdString();
    EXPECT_TRUE(panel().resultText().contains("Assumptions"));
    EXPECT_EQ(panel().plottedPoints(), 201);
    // An analysis that refuses says why.
    panel().selectAnalysis("electromagnetic");
    panel().setOptions("");
    panel().runButton()->click();
    EXPECT_TRUE(panel().resultText().contains("Layered plane-wave solver") || panel().resultText().contains("absorptance")) << panel().resultText().toStdString();
    // The film: infeasible, and explored.
    panel().selectArchitecture("arch-film");
    panel().manufactureButton()->click();
    EXPECT_TRUE(panel().manufactureStatus().startsWith("Infeasible")) << panel().manufactureStatus().toStdString();
    EXPECT_GT(panel().manufactureRows(), 0);
    panel().exploreButton()->click();
    EXPECT_TRUE(panel().exploreText().contains("Findings")) << panel().exploreText().toStdString();
    EXPECT_TRUE(panel().exploreText().contains("Hypotheses"));
    EXPECT_TRUE(panel().exploreText().contains("delamination"));
    panel().setMechanismDomains("thermal", "electrical");
    panel().mechanismsButton()->click();
    EXPECT_TRUE(panel().exploreText().contains("Thermoelectric")) << panel().exploreText().toStdString();
    // An alternative, compared, then undone.
    panel().selectArchitecture("arch-bonded");
    panel().duplicateButton()->click();
    QTest::qWait(20);
    EXPECT_EQ(panel().architectureCount(), 3);
    panel().compareButton()->click();
    EXPECT_GT(panel().compareRows(), 5);
    EXPECT_EQ(panel().compareColumns(), 4);
    window_->controller().undo();
    QTest::qWait(20);
    EXPECT_EQ(panel().architectureCount(), 2);
    // The segmented electrode is refused by the coupled engine, with the reason.
    panel().selectArchitecture("arch-bonded");
    panel().systemButton()->click();
    EXPECT_TRUE(panel().statusText().contains("segmented")) << panel().statusText().toStdString();
}

TEST_F(MatterPanelTest, ABarrierStackGoesToTheCoupledEngine)
{
    open("c-thermal-barrier.resonant");
    ASSERT_EQ(panel().architectureCount(), 1);
    panel().selectAnalysis("thermal");
    panel().setOptions("{\"temperatures\": [1400, 900]}");
    panel().runButton()->click();
    EXPECT_TRUE(panel().resultText().contains("resistance =")) << panel().resultText().toStdString();
    EXPECT_EQ(panel().plottedPoints(), 5);  // four boundaries and the jump at the contact resistance
    panel().systemButton()->click();
    EXPECT_TRUE(panel().statusText().contains("Added the physical system")) << panel().statusText().toStdString();
}

TEST_F(MatterPanelTest, TheLayeredStackAsAThreeDimensionalBody)
{
    // The nickel-alumina step as a 3D body of 20-node elements (REQ-CHAT-20261128-004):
    // its modes plotted, and the energy converter's cohesive zones refused with the reason.
    open("d-graded-metal-ceramic.resonant");
    panel().selectArchitecture("arch-step");
    panel().selectAnalysis("layered-solid");
    panel().setOptions("{\"mesh\": {\"elementsU\": 6, \"elementsV\": 2}, \"modes\": 3}");
    panel().runButton()->click();
    EXPECT_TRUE(panel().resultText().contains("f1 =")) << panel().resultText().toStdString();
    EXPECT_TRUE(panel().resultText().contains("20-node")) << panel().resultText().toStdString();
    EXPECT_EQ(panel().plottedPoints(), 3);
}

TEST_F(MatterPanelTest, TheThreeDimensionalSolidRefusesACohesiveZone)
{
    open("b-energy-converter.resonant");
    panel().selectArchitecture("arch-bonded");
    panel().selectAnalysis("layered-solid");
    panel().setOptions("{}");
    panel().runButton()->click();
    EXPECT_TRUE(panel().resultText().contains("cohesive-zone")) << panel().resultText().toStdString();
}

TEST_F(MatterPanelTest, TheThreeDimensionalHarvesterIsOfferedAndSaysWhatItNeeds)
{
    // REQ-CHAT-20261128-007: the 3D piezoelectric harvester runs from the panel; a stack
    // without a piezoelectric layer is refused with the reason, nothing is assumed.
    open("d-graded-metal-ceramic.resonant");
    panel().selectArchitecture("arch-step");
    panel().selectAnalysis("piezoelectric-solid");
    panel().setOptions("{\"mesh\": {\"elementsU\": 4, \"elementsV\": 1}}");
    panel().runButton()->click();
    EXPECT_TRUE(panel().resultText().contains("no piezoelectric layer")) << panel().resultText().toStdString();
}

TEST_F(MatterPanelTest, TheThreeDimensionalViewShowsAFieldWithItsUnitRangeAndSampling)
{
    // REQ-CHAT-20261128-008: the nickel-alumina step's conduction drawn on the body, with the
    // legend's unit, range and sampling; each layer of the view switched on its own.
    open("d-graded-metal-ceramic.resonant");
    panel().selectArchitecture("arch-step");
    window_->action("actionFrameAll")->trigger();
    QCoreApplication::processEvents();
    const QImage before = window_->viewport().grabFramebuffer();
    panel().selectViewField("temperature");
    panel().setViewOptions("{\"mesh\": {\"elementsU\": 3, \"elementsV\": 2}, \"thermal\": {\"innerTemperature\": 400, \"outerTemperature\": 300}}");
    panel().viewShowButton()->click();
    QCoreApplication::processEvents();
    // The field is drawn: the picture changes, and many pixels take the palette's colours.
    const QImage shown = window_->viewport().grabFramebuffer();
    EXPECT_NE(before, shown);
    int coloured = 0;
    const auto& palette = resonant::render::sequentialPalette();
    for (int y = 0; y < shown.height(); y += 2)
        for (int x = 0; x < shown.width(); x += 2) {
            const QColor c = shown.pixelColor(x, y);
            for (const auto& p : palette) {
                // Lit colours are the palette times 0.45 .. 1: compare hue, not brightness.
                const double r = p[0], g = p[1], b = p[2], k = std::max({c.redF(), c.greenF(), c.blueF()}) / std::max({r, g, b});
                if (k > 0.3 && std::abs(c.redF() - k * r) < 0.06 && std::abs(c.greenF() - k * g) < 0.06 && std::abs(c.blueF() - k * b) < 0.06) {
                    ++coloured;
                    break;
                }
            }
        }
    EXPECT_GT(coloured, 200) << "the field's colours are on the screen";
    if (const char* out = std::getenv("RESONANT_TEST_SCREENSHOTS"); out && *out) {
        before.save(QString::fromUtf8(out) + QStringLiteral("/matter-view-before.png"));
        shown.save(QString::fromUtf8(out) + QStringLiteral("/matter-view-temperature.png"));
    }
    const QString legend = panel().viewLegend();
    EXPECT_TRUE(legend.contains("[K]")) << legend.toStdString();
    EXPECT_TRUE(legend.contains("per node")) << legend.toStdString();
    EXPECT_TRUE(legend.contains("300 to 400")) << legend.toStdString();
    ASSERT_NE(window_->viewport().scalarMesh(), nullptr);
    EXPECT_FALSE(window_->viewport().scalarMesh()->empty());
    EXPECT_FLOAT_EQ(window_->viewport().scalarMesh()->minimum, 300.0f);
    EXPECT_FLOAT_EQ(window_->viewport().scalarMesh()->scale, 400.0f);
    // The field off: the surface is gone, the geometry stays.
    panel().setViewLayers(true, true, true, true, false);
    panel().viewShowButton()->click();
    EXPECT_EQ(window_->viewport().scalarMesh(), nullptr);
    // The magnetic field is listed and refused with the reason.
    panel().setViewLayers(true, true, true, true, true);
    panel().selectViewField("magnetic.field");
    panel().viewShowButton()->click();
    EXPECT_TRUE(panel().viewLegend().contains("unavailable")) << panel().viewLegend().toStdString();
}

TEST_F(MatterPanelTest, TheStackExportsAsStepAndStlSolids)
{
    open("d-graded-metal-ceramic.resonant");
    panel().selectArchitecture("arch-step");
    const QString step = QString::fromStdString((dir_ / "step.stp").string());
    ASSERT_EQ(panel().exportCadTo(step, "step"), QString());
    QFile file(step);
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const QByteArray text = file.readAll();
    EXPECT_TRUE(text.startsWith("ISO-10303-21;"));
    EXPECT_TRUE(text.contains("FACETED_BREP('nickel'"));
    EXPECT_TRUE(text.contains("FACETED_BREP('alumina'"));
    EXPECT_TRUE(panel().statusText().contains("not carried")) << panel().statusText().toStdString();
    const QString stl = QString::fromStdString((dir_ / "step.stl").string());
    ASSERT_EQ(panel().exportCadTo(stl, "stl"), QString());
    QFile stlFile(stl);
    ASSERT_TRUE(stlFile.open(QIODevice::ReadOnly));
    EXPECT_TRUE(stlFile.readAll().startsWith("solid "));
}


TEST_F(MatterPanelTest, TheLatticeCoreGoesToTheVisualizationWorkspaceWithEachLevelLabelled)
{
    // REQ-CHAT-20261128-110: a feature's voxel model, its local conduction fields and its effective tensor
    // registered in the visualization workspace, each resolved or homogenized, with the levels listed.
    open("f-multimaterial-structure.resonant");
    nlohmann::json doc = window_->matter().architecture("arch-multi");
    doc.erase("revision");
    doc.erase("issues");
    doc["features"] = nlohmann::json::array({{{"id", "core-lattice"},
                                              {"kind", "lattice"},
                                              {"region", "core"},
                                              {"materialId", "mat-fam-al6061"},
                                              {"shape", "strut-network"},
                                              {"family", "cubic"},
                                              {"dimensions",
                                               {{"cellSize", {{"value", 4e-3}, {"unit", "m"}, {"provenance", "assumed"}}},
                                                {"strutDiameter", {{"value", 8e-4}, {"unit", "m"}, {"provenance", "assumed"}}}}},
                                              {"distribution", "periodic"}}});
    ASSERT_TRUE(window_->matter().setArchitecture(doc, QStringLiteral("a lattice core")));
    panel().selectArchitecture("arch-multi");
    panel().setMicrostructureOptions(R"({"feature": "core-lattice", "voxels": 12, "solve": "thermal", "voidConductivity": 0.026, "localBox": 4})");
    panel().visualizeButton()->click();
    QCoreApplication::processEvents();
    const auto& registry = window_->visualization().registry();
    for (const char* id : {"matter/arch-multi/core-lattice/cell/phase", "matter/arch-multi/core-lattice/representative/phase",
                           "matter/arch-multi/core-lattice/cell/heat-flux", "matter/arch-multi/core-lattice/local/heat-flux",
                           "matter/arch-multi/core-lattice/component/thermal_conductivity"})
        EXPECT_NE(registry.field(id), nullptr) << id;
    const auto component = registry.field("matter/arch-multi/core-lattice/component/thermal_conductivity");
    ASSERT_NE(component, nullptr);
    EXPECT_EQ(component->metadata.representation, "homogenized");
    EXPECT_EQ(component->layout.rank, 2);
    const auto phase = registry.field("matter/arch-multi/core-lattice/cell/phase");
    ASSERT_NE(phase, nullptr);
    EXPECT_EQ(phase->metadata.representation, "resolved");
    EXPECT_EQ(phase->tupleCount(), 12u * 12u * 12u);
    const QString text = panel().visualizationText();
    EXPECT_TRUE(text.contains("component (homogenized)")) << text.toStdString();
    EXPECT_TRUE(text.contains("cell (resolved)")) << text.toStdString();
    EXPECT_TRUE(text.contains("Manufacturing, thin: not-assessed")) << text.toStdString();
    // Options that are not JSON, or name nothing, register nothing and say why.
    panel().setMicrostructureOptions("{not json");
    panel().visualizeButton()->click();
    EXPECT_TRUE(panel().visualizationText().startsWith("Not registered")) << panel().visualizationText().toStdString();
    panel().setMicrostructureOptions("{\"voxels\": 12}");
    panel().visualizeButton()->click();
    QCoreApplication::processEvents();
    EXPECT_TRUE(panel().visualizationText().startsWith("Not registered")) << panel().visualizationText().toStdString();
}

TEST_F(MatterPanelTest, AStacksFieldGoesToTheVisualizationWorkspace)
{
    // REQ-CHAT-20261128-050: a stack and one of its fields as "Inside" options register the field on the stack's
    // body; the report has no levels and no manufacturing maps (null), which once ended the application.
    open("d-graded-metal-ceramic.resonant");
    panel().selectArchitecture("arch-step");
    const auto stacks = window_->matter().architecture("arch-step")["stacks"];
    ASSERT_FALSE(stacks.empty());
    const std::string stack = stacks[0]["id"].get<std::string>();
    panel().setMicrostructureOptions(QString::fromStdString(nlohmann::json{{"stack", stack}, {"field", "property.density"}}.dump()));
    panel().visualizeButton()->click();
    QCoreApplication::processEvents();
    const auto field = window_->visualization().registry().field("matter/arch-step/" + stack + "/view");
    ASSERT_NE(field, nullptr) << panel().visualizationText().toStdString();
    EXPECT_GT(field->tupleCount(), 0u);
    EXPECT_EQ(panel().lastRegistered().size(), 1);
    EXPECT_TRUE(panel().visualizationText().contains(QString::fromStdString("matter/arch-step/" + stack + "/view"))) << panel().visualizationText().toStdString();
}

TEST_F(MatterPanelTest, TheWorkspaceGuidesTheFourteenStepsAndKeepsTheHistory)
{
    // REQ-CHAT-20261128-111: the guided workflow read from the project, each step opening where it is done;
    // a derived revision in the history, its source unchanged.
    open("f-multimaterial-structure.resonant");
    panel().selectArchitecture("arch-multi");
    panel().showWorkspace();
    EXPECT_EQ(panel().workspaceSteps(), 14);
    EXPECT_EQ(panel().workspaceItems(), 15);
    EXPECT_EQ(panel().workspaceStatus(6).toStdString(), "done");   // the process
    EXPECT_EQ(panel().workspaceStatus(11).toStdString(), "open");  // no measurement yet
    EXPECT_TRUE(panel().workspaceNext().startsWith("Next: step")) << panel().workspaceNext().toStdString();
    // Step 7 is done in this panel's Manufacture tab; step 11 in the Laboratory dock.
    panel().selectWorkspaceStep(7);
    panel().workspaceGoButton()->click();
    EXPECT_EQ(panel().currentTabTitle().toStdString(), "Manufacture");
    auto* laboratory = window_->findChild<QDockWidget*>("laboratoryDock");
    ASSERT_NE(laboratory, nullptr);
    laboratory->hide();
    panel().selectWorkspaceStep(11);
    panel().workspaceGoButton()->click();
    QCoreApplication::processEvents();
    EXPECT_TRUE(laboratory->isVisible());

    // Step 14: a revision derived from the architecture appears in the history and the guide.
    auto& matter = window_->controller().services().matter;
    const auto context = DocumentController::guiContext();
    nlohmann::json changed = matter.architecture(context, "arch-multi").value();
    changed.erase("revision");
    changed.erase("issues");
    changed["regions"][0]["properties"]["mechanical.youngsModulus"] = {
        {"value", 6.6e10}, {"unit", "Pa"}, {"provenance", "calibrated"}, {"source", "calibration cal-1"}, {"uncertainty", 1.2e9}};
    const nlohmann::json request{{"newId", "arch-multi-cal"}, {"reason", "calibrated"}, {"basis", "calibration cal-1"}, {"evidence", {"dataset ds-1"}}};
    ASSERT_TRUE(matter.deriveRevision(context, "arch-multi", changed, request));
    panel().refresh();
    panel().selectArchitecture("arch-multi");
    panel().showHistory();
    EXPECT_TRUE(panel().historyDerived().contains("arch-multi-cal")) << panel().historyDerived().toStdString();
    panel().selectArchitecture("arch-multi-cal");
    panel().showHistory();
    EXPECT_GE(panel().historyRows(), 1);
    panel().showWorkspace();
    EXPECT_EQ(panel().workspaceStatus(14).toStdString(), "done");
}
