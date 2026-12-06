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
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QImage>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTest>
#include <QTreeWidget>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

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

// RES-FPCM-031 (REQ-AUTO-20261206-001): Demonstration S showed only the grey plate. Its datasets were drawn
// in their own frames - the plate's wave at z = 0, inside the 1 mm plate; the cells at the region's
// thickness, on the plate's face and under the patches. In the viewport they lie on the region's scene
// object, just above its top, and they are seen.
TEST_F(FpcmPanelTest, TheDatasetsLieOnTheirRegionInTheSceneAndAreSeen)
{
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/fpcm/epewl-1.resonant")).ok());
    QApplication::processEvents();
    // Demonstration S's first step: every patch short-circuited, the plate's wave at 20 kHz.
    const json request = json::parse(R"({"operation": "scene", "region": "epewl-lens",
        "configuration": {"region": "epewl-lens", "frequency": 20000.0, "uniform": {"shunt": "short"}},
        "plate": {"length": 0.455, "width": 0.21, "regionX": 0.07, "regionY": 0.045, "youngsModulus": 7.0e10, "poissonRatio": 0.33,
                  "density": 2700.0, "thickness": 0.001, "lossFactor": 0.002, "elementsPerCell": 4, "border": 0.045, "borderLoss": 2.0},
        "source": {"kind": "line", "position": 0.0575, "amplitude": 1.0}, "frequency": 20000.0})");
    QString why;
    ASSERT_TRUE(panel().runRequest(request, &why)) << why.toStdString();
    ASSERT_TRUE(panel().showDataset(QStringLiteral("wave/energy-density"), &why)) << why.toStdString();

    // The patches (the region's object): 0.14 x 0.12 x 0.0005 m about (0.14, 0.105, 0.00075), top at 0.001 m;
    // the datasets lie a hundredth of their footprint's diagonal (1.84 mm) above it.
    const double top = 0.001, lift = 0.01 * std::hypot(0.14, 0.12);
    struct Box {
        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
    };
    const auto boundsOf = [&](const std::string& id) {
        Box b;
        const auto d = window_->visualization().registry().field(id);
        EXPECT_TRUE(d && d->geometry) << id;
        if (!d || !d->geometry)
            return b;
        for (std::size_t i = 0; i < d->geometry->pointCount(); ++i) {
            const resonant::Vec3 p = d->geometry->position(i);
            b.x0 = std::min(b.x0, p.x()), b.x1 = std::max(b.x1, p.x()), b.y0 = std::min(b.y0, p.y()), b.y1 = std::max(b.y1, p.y());
            b.z0 = std::min(b.z0, p.z()), b.z1 = std::max(b.z1, p.z());
        }
        EXPECT_NE(d->metadata.frame.find("epewl-patches"), std::string::npos) << id << ": " << d->metadata.frame;
        return b;
    };
    // The wave: over the plate (its origin at the plate's corner, the scene's origin), just above the patches' top.
    const Box wave = boundsOf("fpcm/wave/energy-density");
    EXPECT_LE(wave.x0, 0.07);
    EXPECT_GE(wave.x1, 0.21);
    EXPECT_LE(wave.y0, 0.045);
    EXPECT_GE(wave.y1, 0.165);
    EXPECT_NEAR(wave.x0, 0.0, 0.05);
    EXPECT_NEAR(wave.y0, 0.0, 0.05);
    EXPECT_GT(wave.z0, top + lift - 1e-6);
    EXPECT_LT(wave.z1, top + lift + 1e-6);
    // The cells: on the patches' footprint, above their top.
    std::string cells;
    for (const std::string& id : window_->visualization().registry().ids())
        if (id.rfind("fpcm/properties/", 0) == 0 && cells.empty())
            cells = id;
    ASSERT_FALSE(cells.empty());
    const Box c = boundsOf(cells);
    EXPECT_NEAR(c.x0, 0.07, 1e-6);
    EXPECT_NEAR(c.x1, 0.21, 1e-6);
    EXPECT_NEAR(c.y0, 0.045, 1e-6);
    EXPECT_NEAR(c.y1, 0.165, 1e-6);
    EXPECT_GT(c.z0, top + lift - 1e-6);
    EXPECT_LT(c.z1, top + lift + 1e-6);

    // And it is seen, over the patches too, also at a slant (the layer is drawn a little behind its depth):
    // the pixels around the patches' centre carry the colour map, not the patches' grey.
    const auto saturated = [](const QColor& p) { return std::max({p.red(), p.green(), p.blue()}) - std::min({p.red(), p.green(), p.blue()}) > 40; };
    for (const double pitchDegrees : {90.0, 25.0, 15.0}) {
        resonant::render::Camera& camera = window_->viewport().camera();
        camera.target = resonant::Vec3(0.2275, 0.105, 0.001);
        camera.distance = 0.6;
        camera.yaw = -1.0471975511965976;
        camera.pitch = pitchDegrees * 3.14159265358979 / 180.0 - (pitchDegrees == 90.0 ? 1e-3 : 0.0);
        window_->viewport().update();
        QApplication::processEvents();
        const QImage image = window_->viewport().grabFramebuffer().convertToFormat(QImage::Format_RGB32);
        const Eigen::Vector4d centre(0.14, 0.105, top, 1.0);
        const Eigen::Vector4d clip = camera.projectionMatrix(double(image.width()) / image.height()) * camera.viewMatrix() * centre;
        const int px = int((clip.x() / clip.w() * 0.5 + 0.5) * image.width()), py = int((0.5 - clip.y() / clip.w() * 0.5) * image.height());
        ASSERT_TRUE(image.rect().contains(px, py)) << pitchDegrees;
        int coloured = 0, all = 0;
        for (int dy = -6; dy <= 6; dy += 3)
            for (int dx = -6; dx <= 6; dx += 3)
                if (image.rect().contains(px + dx, py + dy))
                    coloured += saturated(image.pixelColor(px + dx, py + dy)), ++all;
        EXPECT_GT(coloured, all * 3 / 4) << "pitch " << pitchDegrees << " degrees: " << coloured << " of " << all
                                         << " pixels over the patches carry the colour map";
    }

    // The cells and the wave lie on one surface over the patches: a colour map shown hides the studio's
    // layers it covers (in stripes, the cells were hardly seen through the wave), and they stay in the stack.
    const auto visibleLayers = [&] {
        std::vector<std::string> out;
        for (const auto& layer : window_->visualization().stack().layers())
            if (layer.visible)
                out.push_back(layer.dataset);
        return out;
    };
    ASSERT_TRUE(panel().showDataset(QString::fromStdString(cells.substr(std::string("fpcm/").size())), &why)) << why.toStdString();
    EXPECT_EQ(visibleLayers(), std::vector<std::string>{cells});
    ASSERT_TRUE(panel().showDataset(QStringLiteral("wave/energy-density"), &why)) << why.toStdString();
    EXPECT_EQ(visibleLayers(), std::vector<std::string>{"fpcm/wave/energy-density"});
    EXPECT_EQ(window_->visualization().stack().layers().size(), 3u);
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
