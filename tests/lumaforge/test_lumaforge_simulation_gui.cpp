// LumaForge's forward simulation in its windows (REQ-CHAT-20261206-014): step 5 simulates the
// light through the shared engine as a background job, the workspace shows the simulated
// projection, the light's and the optic's advanced settings change the scene, and the optical
// setup window draws the scene and the recorded rays. Driven through the widgets.
#include "DesignWorkspace.h"
#include "IrradianceView.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "OpticalSceneView.h"
#include "SceneWindow.h"
#include "SimulationRecord.h"
#include "StagePages.h"

#include "ui_CalculateStagePage.h"
#include "ui_DesignStagePage.h"
#include "ui_DesignWorkspace.h"
#include "ui_LightStagePage.h"
#include "ui_SceneWindow.h"

#include <QAction>
#include <QApplication>
#include <QDoubleSpinBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTest>

#include <gtest/gtest.h>

using namespace lumaforge;
using nlohmann::json;

namespace {

// With LUMAFORGE_SCREENSHOT_DIR set, the tests save what the windows show (for review).
void screenshot(QWidget* widget, const char* name)
{
    const QByteArray dir = qgetenv("LUMAFORGE_SCREENSHOT_DIR");
    if (!dir.isEmpty() && widget)
        widget->grab().save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
}

struct SimWindow {
    LumaMainWindow window;
    SimWindow()
    {
        window.setInteractive(false);
        window.askToSave = [] { return QMessageBox::Discard; };
        window.resize(1360, 860);
        window.show();
        QApplication::processEvents();
    }
    DesignWorkspace& ws() { return *window.workspace(); }
    LumaProjectController& controller() { return window.controller(); }
    // A design with steps 1 to 4 confirmed, at preview quality, on step 5.
    void readyForStepFive()
    {
        ASSERT_TRUE(window.newDesign());
        controller().call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "LUMA"}}}});
        controller().call("workflow.update", {{"stage", 5}, {"settings", {{"quality", "preview"}}}});
        for (int s = 1; s <= 4; ++s)
            ASSERT_FALSE(controller().call("workflow.confirm", {{"stage", s}}).is_null());
        ASSERT_TRUE(ws().showStage(5));
    }
    CalculateStagePage* calculate() { return static_cast<CalculateStagePage*>(ws().page(5)); }
};

class LumaForgeSimulationGui : public ::testing::Test {
protected:
    void SetUp() override { QSettings().clear(); }
    void TearDown() override { QSettings().clear(); }
};

}  // namespace

TEST_F(LumaForgeSimulationGui, StepFiveSimulatesTheLightAndShowsTheSimulatedProjection)
{
    SimWindow w;
    w.readyForStepFive();
    Ui::CalculateStagePage& ui = w.calculate()->ui();
    IrradianceView* view = w.ws().irradianceView();
    ASSERT_NE(view, nullptr);
    EXPECT_FALSE(view->hasImage());
    EXPECT_TRUE(ui.simulateButton->isEnabled());

    QSignalSpy finished(&w.controller(), &LumaProjectController::simulationFinished);
    QTest::mouseClick(ui.simulateButton, Qt::LeftButton);
    EXPECT_TRUE(w.controller().simulationRunning() || finished.count() == 1);
    ASSERT_TRUE(w.controller().waitForSimulation(120000)) << w.controller().lastError().toStdString();
    ASSERT_EQ(finished.count(), 1);
    EXPECT_TRUE(finished.front().at(0).toBool()) << finished.front().at(1).toString().toStdString();
    QApplication::processEvents();

    // The result is the engine's trace, kept in the project and shown as the projection.
    const json* run = latestSimulation(w.controller().project());
    ASSERT_NE(run, nullptr);
    EXPECT_EQ((*run)["fidelity"], "preview");
    EXPECT_TRUE(w.controller().modified());
    ASSERT_TRUE(view->hasImage());
    EXPECT_TRUE(view->isCurrent());
    auto image = simulationImage(w.controller().project(), *run);
    ASSERT_TRUE(image);
    EXPECT_EQ(view->screenImage().irradiance, image.value().irradiance);
    const QImage pixels = view->pixels();
    ASSERT_FALSE(pixels.isNull());
    EXPECT_EQ(pixels.width(), image.value().nx);
    // The blank plate under sunlight lights a bright patch in the middle and leaves the corners dark.
    EXPECT_GT(qGray(pixels.pixel(pixels.width() / 2, pixels.height() / 2)), 200);
    EXPECT_EQ(qGray(pixels.pixel(0, 0)), 0);
    EXPECT_NE(ui.simulationResultLabel->text().indexOf(QStringLiteral("reaches the projection surface")), -1);
    EXPECT_TRUE(w.ws().ui().simulationCaption->text().contains(QStringLiteral("forward ray trace"), Qt::CaseInsensitive));
    screenshot(&w.window, "simulated-as-seen");

    // The heatmap shows the same grid in colour, with its scale.
    QTest::mouseClick(w.ws().ui().heatmapButton, Qt::LeftButton);
    EXPECT_EQ(view->mode(), IrradianceView::Mode::Heatmap);
    const QImage heat = view->pixels();
    const QColor centre = heat.pixelColor(heat.width() / 2, heat.height() / 2);
    EXPECT_NE(centre.red(), centre.blue());
    screenshot(&w.window, "simulated-heatmap");

    // Changing the setup marks the projection as from an earlier setup.
    w.controller().call("workflow.update", {{"stage", 3}, {"settings", {{"distance", 1.5}}}});
    QApplication::processEvents();
    EXPECT_FALSE(view->isCurrent());
}

TEST_F(LumaForgeSimulationGui, ASimulationCanBeCancelled)
{
    SimWindow w;
    w.readyForStepFive();
    w.controller().call("workflow.update", {{"stage", 5}, {"settings", {{"quality", "validation"}}}});
    QSignalSpy finished(&w.controller(), &LumaProjectController::simulationFinished);
    ASSERT_TRUE(w.controller().startSimulation());
    EXPECT_TRUE(w.calculate()->ui().cancelSimulationButton->isEnabled());
    QTest::mouseClick(w.calculate()->ui().cancelSimulationButton, Qt::LeftButton);
    ASSERT_TRUE(w.controller().waitForSimulation(120000));
    ASSERT_EQ(finished.count(), 1);
    if (!finished.front().at(0).toBool()) {
        EXPECT_TRUE(finished.front().at(1).toString().contains(QStringLiteral("ancel")));
        EXPECT_EQ(latestSimulation(w.controller().project()), nullptr);
    }
    EXPECT_FALSE(w.controller().simulationRunning());
    EXPECT_TRUE(w.calculate()->ui().simulateButton->isEnabled());
}

TEST_F(LumaForgeSimulationGui, AdvancedSettingsChangeTheLightAndTheOptic)
{
    SimWindow w;
    ASSERT_TRUE(w.window.newDesign());
    auto* light = static_cast<LightStagePage*>(w.ws().page(2));
    w.ws().setAdvancedMode(true);
    w.controller().call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "pattern"}, {"pattern", "ring"}}}});
    ASSERT_FALSE(w.controller().call("workflow.confirm", {{"stage", 1}}).is_null());
    ASSERT_TRUE(w.ws().showStage(2));

    // The sunlight preset's parameters, in the units shown.
    QDoubleSpinBox* irradiance = light->parameterSpin(QStringLiteral("irradiance"));
    ASSERT_NE(irradiance, nullptr);
    EXPECT_DOUBLE_EQ(irradiance->value(), 1000.0);
    irradiance->setValue(750.0);
    EXPECT_DOUBLE_EQ(w.controller().project().light.parameters.value("irradiance", 0.0), 750.0);
    QDoubleSpinBox* angle = light->parameterSpin(QStringLiteral("angularRadius"));
    ASSERT_NE(angle, nullptr);
    EXPECT_NEAR(angle->value(), 4.65, 1e-9);  // mrad

    // Another preset brings its own parameters, starting from their defaults.
    w.controller().call("workflow.update", {{"stage", 2}, {"settings", {{"preset", "laser"}}}});
    QApplication::processEvents();
    EXPECT_TRUE(w.controller().project().light.parameters.empty());
    EXPECT_EQ(light->parameterSpin(QStringLiteral("irradiance")), nullptr);
    QDoubleSpinBox* wavelength = light->parameterSpin(QStringLiteral("wavelength"));
    ASSERT_NE(wavelength, nullptr);
    wavelength->setValue(650.0);
    EXPECT_NEAR(w.controller().project().light.parameters.value("wavelength", 0.0), 650e-9, 1e-15);

    // A custom source is the engine's own description, checked before it is kept.
    w.controller().call("workflow.update", {{"stage", 2}, {"settings", {{"preset", "custom"}}}});
    QApplication::processEvents();
    light->ui().customSourceEdit->setPlainText(QStringLiteral("{\"kind\": \"candle\"}"));
    QTest::mouseClick(light->ui().applyCustomSourceButton, Qt::LeftButton);
    EXPECT_FALSE(light->ui().customSourceError->text().isEmpty());
    EXPECT_TRUE(w.controller().project().light.parameters.empty());
    light->ui().customSourceEdit->setPlainText(QStringLiteral("{\"kind\": \"point\", \"position\": [0, 0, -0.4], \"halfAngle\": 0.3, \"power\": 2}"));
    QTest::mouseClick(light->ui().applyCustomSourceButton, Qt::LeftButton);
    EXPECT_EQ(w.controller().project().light.parameters["source"]["kind"], "point");

    // The optic's size and thickness.
    screenshot(&w.window, "light-advanced");
    auto* design = static_cast<DesignStagePage*>(w.ws().page(4));
    design->ui().opticWidthSpin->setValue(80.0);  // mm
    design->ui().thicknessSpin->setValue(6.0);
    EXPECT_NEAR(opticGeometry(w.controller().project()).width, 0.080, 1e-12);
    EXPECT_NEAR(opticGeometry(w.controller().project()).thickness, 0.006, 1e-12);
}

TEST_F(LumaForgeSimulationGui, TheSetupWindowDrawsTheSceneAndTheRecordedRays)
{
    SimWindow w;
    w.readyForStepFive();
    ASSERT_TRUE(w.controller().startSimulation());
    ASSERT_TRUE(w.controller().waitForSimulation(120000));
    QApplication::processEvents();

    QTest::mouseClick(w.calculate()->ui().show3dButton, Qt::LeftButton);
    SceneWindow* scene = w.window.sceneWindow();
    ASSERT_NE(scene, nullptr);
    EXPECT_TRUE(scene->isVisible());
    QApplication::processEvents();
    const SceneDrawing& d = scene->view()->drawing();
    EXPECT_EQ(d.surfaces, 7);  // the plate's six faces and the screen
    EXPECT_GT(d.raySegments, 10);
    EXPECT_TRUE(d.bounds.isValid());
    EXPECT_GE(scene->ui().detailsTree->topLevelItemCount(), 3);
    EXPECT_TRUE(scene->ui().raysLabel->text().contains(QStringLiteral("path segments")));

    // Either the 3D view draws, or it says why it cannot.
    if (scene->view()->graphicsReady()) {
        const QImage frame = scene->view()->grabFramebuffer();
        screenshot(scene, "setup-window");
        if (!qgetenv("LUMAFORGE_SCREENSHOT_DIR").isEmpty())
            frame.save(QString::fromLocal8Bit(qgetenv("LUMAFORGE_SCREENSHOT_DIR")) + QStringLiteral("/setup-3d.png"));
        ASSERT_FALSE(frame.isNull());
        const QRgb background = frame.pixel(0, 0);
        int different = 0;
        for (int y = 0; y < frame.height(); y += 4)
            for (int x = 0; x < frame.width(); x += 4)
                different += frame.pixel(x, y) != background ? 1 : 0;
        EXPECT_GT(different, 20);
    } else {
        EXPECT_TRUE(scene->ui().errorLabel->isVisible());
    }

    // Hiding the rays leaves the geometry.
    scene->ui().showRaysCheck->setChecked(false);
    EXPECT_EQ(scene->view()->drawing().raySegments, 0);
    EXPECT_EQ(scene->view()->drawing().surfaces, 7);
}
