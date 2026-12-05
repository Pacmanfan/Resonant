// The Matter Fabricator Studio in the real main window (REQ-CHAT-20261130-018, Prompt 40 stage 8; RES-VMF-053..055):
// a target designed in the object-design view and kept in the project (undoable); a Chladni plate run in the
// background and drawn in the viewport by the layer stack (colour map, the one-g contour, the outline, the grains),
// in the presentation styles, its playback through the time the grains moved, its summary naming the model; and an
// assembly of the designed target, its particles moved by the computed field and its pressure shown on the plane.
#include "DocumentController.h"
#include "MainWindow.h"
#include "MatterFabricatorController.h"
#include "MatterFabricatorPanel.h"
#include "TargetPreviewWidget.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include "coupling/MatterFabricator.h"

#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

#include <gtest/gtest.h>

#include <algorithm>

using namespace resonant;
using coupling::MatterExperimentKind;

namespace {

class MatterFabricatorPanelTest : public ::testing::Test {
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
    MatterFabricatorPanel& panel() { return window_->matterFabricatorPanel(); }
    MatterFabricatorController& studio() { return window_->matterFabricator(); }
    // Presses Run and waits for the background run to finish; true when it completed.
    bool runAndWait(int timeoutMs)
    {
        QSignalSpy finished(&studio(), &MatterFabricatorController::runFinished);
        QTest::mouseClick(panel().runButton(), Qt::LeftButton);
        if (!finished.wait(timeoutMs))
            return false;
        return finished.front().at(0).toBool();
    }
    // Draws one frame, so the layer stack reports what it drew.
    void drawFrame()
    {
        window_->viewport().repaint();
        QCoreApplication::processEvents();
    }
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(MatterFabricatorPanelTest, ATargetIsDesignedAndKeptInTheProject)
{
    // A 2 x 2 x 2 grid of spacing 6 mm: eight positions, drawn in the preview with their tolerances.
    panel().setTargetDesignKind(QStringLiteral("grid"));
    panel().setDesignName(QStringLiteral("small cube"));
    panel().setDesignGrid(2, 2, 2);
    panel().setDesignSize(6.0);
    EXPECT_EQ(panel().positionRows(), 8);
    EXPECT_EQ(panel().preview()->positions().size(), 8u);
    auto design = panel().targetDesign();
    ASSERT_TRUE(design) << design.message();
    EXPECT_EQ(design.value().spacing, 6e-3);
    QTest::mouseClick(panel().designSaveButton(), Qt::LeftButton);
    auto w = studio().workspace();
    ASSERT_NE(w.target("small-cube"), nullptr) << panel().designStatusText().toStdString();
    EXPECT_EQ(w.target("small-cube")->target().value().positions.size(), 8u);
    // A free arrangement: positions typed in the table.
    panel().setTargetDesignKind(QStringLiteral("object"));
    panel().setDesignName(QStringLiteral("pair"));
    const int before = panel().positionRows();
    panel().addPosition(-3.0, 0.0, 1.0);
    panel().addPosition(3.0, 0.0, -1.0);
    EXPECT_EQ(panel().positionRows(), before + 2);
    // Undo takes the design out of the project again.
    window_->controller().undo();
    EXPECT_EQ(studio().workspace().target("small-cube"), nullptr);
    window_->controller().redo();
    EXPECT_NE(studio().workspace().target("small-cube"), nullptr);
}

TEST_F(MatterFabricatorPanelTest, AChladniPlateRunsAndPlaysInTheViewport)
{
    panel().setKind(MatterExperimentKind::Chladni);
    EXPECT_EQ(panel().kind(), MatterExperimentKind::Chladni);
    // The plate's modes, from the plate model.
    QTest::mouseClick(panel().modesButton(), Qt::LeftButton);
    EXPECT_TRUE(panel().modesText().contains(QStringLiteral("5: "))) << panel().modesText().toStdString();
    panel().setChladniMode(5);
    panel().setGrainCount(300);
    panel().setDuration(4.0);
    ASSERT_TRUE(runAndWait(120000)) << panel().statusText().toStdString();
    auto run = studio().lastRun();
    ASSERT_TRUE(run);
    // Drawn by the layer stack: every layer the Studio added is drawn.
    drawFrame();
    for (const auto& [id, why] : window_->visualization().problems())
        ADD_FAILURE() << "layer " << id << " not drawn: " << why;
    const auto drawn = window_->visualization().drawnLayers();
    EXPECT_EQ(drawn.size(), studio().layerIds().size());
    EXPECT_EQ(studio().layerIds().size(), 4u);
    // The summary names the model and its quantities; the colour map's choices are the run's scalar grids.
    EXPECT_TRUE(panel().summaryText().contains(QStringLiteral("Chladni plate")));
    EXPECT_TRUE(panel().summaryText().contains(QStringLiteral("drive frequency")));
    EXPECT_TRUE(panel().summaryText().contains(QStringLiteral("Not calculated")));
    EXPECT_TRUE(panel().shownQuantities().contains(QStringLiteral("fabricator/chladni/acceleration")));
    EXPECT_TRUE(panel().selectQuantity(QStringLiteral("fabricator/chladni/deflection")));
    // The presentation styles: the layer stack's presets for the same datasets, every layer they add drawn; and back.
    for (const char* style : {"engineering", "cinematic", "analytical"}) {
        ASSERT_TRUE(panel().setStyle(QString::fromLatin1(style))) << style << ": " << panel().statusText().toStdString();
        drawFrame();
        for (const auto& [id, why] : window_->visualization().problems())
            ADD_FAILURE() << style << ": layer " << id << " not drawn: " << why;
        EXPECT_FALSE(studio().layerIds().empty()) << style;
        EXPECT_EQ(window_->visualization().drawnLayers().size(), studio().layerIds().size()) << style;
    }
    ASSERT_TRUE(panel().setStyle(QStringLiteral("studio")));
    EXPECT_EQ(studio().layerIds().size(), 4u);
    // Playback: the slider seeks; playing advances the time to the end of the span.
    panel().seekFraction(0.5);
    EXPECT_NEAR(studio().time(), 2.0, 1e-9);
    EXPECT_NEAR(window_->visualization().time(), 2.0, 1e-9);
    panel().setPlaybackLength(2.0);
    studio().setLoop(false);
    studio().seek(run->startTime);
    studio().play();
    EXPECT_TRUE(studio().playing());
    studio().advance(1.0);  // half the playback: half the simulated span
    EXPECT_NEAR(studio().time(), 2.0, 1e-9);
    studio().advance(5.0);
    EXPECT_NEAR(studio().time(), 4.0, 1e-9);
    EXPECT_FALSE(studio().playing());  // stopped at the end
    // Saved in the project under its name.
    panel().setExperimentName(QStringLiteral("small plate"));
    QTest::mouseClick(panel().saveButton(), Qt::LeftButton);
    EXPECT_NE(studio().workspace().experiment("small-plate"), nullptr) << panel().statusText().toStdString();
    EXPECT_EQ(panel().savedCount(), 1);
}

TEST_F(MatterFabricatorPanelTest, TheAssemblyBuildsTheDesignedTargetInTheComputedField)
{
    panel().setTargetDesignKind(QStringLiteral("line"));
    panel().setDesignName(QStringLiteral("three in a line"));
    panel().setDesignCount(3);
    panel().setDesignSize(12.0);
    QTest::mouseClick(panel().designSaveButton(), Qt::LeftButton);
    ASSERT_NE(studio().workspace().target("three-in-a-line"), nullptr) << panel().designStatusText().toStdString();
    panel().setKind(MatterExperimentKind::Assembly);
    panel().setAssemblyTarget(QStringLiteral("three-in-a-line"));
    panel().setMoveTime(150.0);
    EXPECT_EQ(panel().experiment().effectiveParameters()["target"], "three-in-a-line");
    ASSERT_TRUE(runAndWait(300000)) << panel().statusText().toStdString();
    auto run = studio().lastRun();
    ASSERT_TRUE(run && run->assembly);
    EXPECT_EQ(run->assembly->metrics.placed, 3) << panel().summaryText().toStdString();
    drawFrame();
    for (const auto& [id, why] : window_->visualization().problems())
        ADD_FAILURE() << "layer " << id << " not drawn: " << why;
    const auto ids = studio().layerIds();
    EXPECT_EQ(window_->visualization().drawnLayers().size(), ids.size());
    // The pressure on the plane, the force glyphs and the particles are among the layers drawn.
    for (const char* layer : {"fabricator/assembly/pressure", "fabricator/assembly/force", "fabricator/assembly/particles"})
        EXPECT_NE(std::find(ids.begin(), ids.end(), layer), ids.end()) << layer;
    EXPECT_TRUE(panel().summaryText().contains(QStringLiteral("placed within the tolerance")));
    EXPECT_TRUE(panel().summaryText().contains(QStringLiteral("Three-dimensional assembly")));
}
