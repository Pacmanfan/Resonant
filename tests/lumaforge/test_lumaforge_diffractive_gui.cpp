// LumaForge's diffractive surface workspace and Optical Playground (REQ-CHAT-20261206-023,
// RES-LUMA-026, RES-LUMA-027, RES-LUMA-035, RES-OFAB-004; the vortex and the beam shaper
// REQ-CHAT-20261206-024, RES-LUMA-034): the home screen's six creation
// choices; a diffractive surface designed through the guided steps, calculated by the engine's
// wave optics, assessed against a process and written as fabrication geometry, saved and
// reopened; the Playground recomputing as its controls change, in wave and geometric optics.
#include "BackgroundTask.h"
#include "DemoViewWidget.h"
#include "DiffractiveWorkspace.h"
#include "DocumentationWindow.h"
#include "ExperimentWorkspace.h"
#include "HomeScreen.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "PlaygroundWindow.h"
#include "ui_DiffractiveWorkspace.h"
#include "ui_DocumentationWindow.h"
#include "ui_HomeScreen.h"
#include "ui_PlaygroundWindow.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <gtest/gtest.h>

#include <cmath>

using namespace lumaforge;
using nlohmann::json;

namespace {

void screenshot(QWidget* widget, const char* name)
{
    const QByteArray dir = qgetenv("LUMAFORGE_SCREENSHOT_DIR");
    if (!dir.isEmpty() && widget) {
        QTest::qWait(50);
        widget->grab().save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    }
}

}  // namespace

TEST(LumaForgeDiffractiveGui, TheHomeScreenOffersTheSixCreationChoices)
{
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1360, 900);
    window.show();
    QApplication::processEvents();
    HomeScreen* home = window.home();
    ASSERT_NE(home, nullptr);
    for (QToolButton* b : {home->ui().newDesignButton, home->ui().diffractiveButton, home->ui().hologramButton, home->ui().hybridButton,
                           home->ui().experimentButton, home->ui().playgroundButton})
        EXPECT_TRUE(b->isVisible()) << b->objectName().toStdString();
    // The choices of later phases are shown, disabled, with the phase that delivers them.
    EXPECT_FALSE(home->ui().hologramButton->isEnabled());
    EXPECT_TRUE(home->ui().hologramButton->text().contains(QStringLiteral("phase 4")));
    EXPECT_FALSE(home->ui().hybridButton->isEnabled());
    EXPECT_TRUE(home->ui().hybridButton->text().contains(QStringLiteral("phase 5")));
    // The experiment workspace studies an open design.
    EXPECT_FALSE(home->ui().experimentButton->isEnabled());
    screenshot(&window, "home-creation-choices");

    QTest::mouseClick(home->ui().diffractiveButton, Qt::LeftButton);
    QApplication::processEvents();
    ASSERT_TRUE(window.controller().hasProject());
    EXPECT_EQ(window.controller().projectKind(), QStringLiteral("diffractive"));
    EXPECT_EQ(window.page(), LumaMainWindow::Page::Diffractive);
    DiffractiveWorkspace* w = window.diffractiveWorkspace();
    ASSERT_NE(w, nullptr);
    EXPECT_EQ(w->currentStep(), DiffractiveWorkspace::Goal);
    // The goals of later phases are listed and cannot be chosen.
    int later = 0;
    for (int i = 0; i < w->ui().goalList->count(); ++i)
        if (!(w->ui().goalList->item(i)->flags() & Qt::ItemIsEnabled)) {
            ++later;
            EXPECT_TRUE(w->ui().goalList->item(i)->text().contains(QStringLiteral("phase"))) << w->ui().goalList->item(i)->text().toStdString();
        }
    EXPECT_GE(later, 4);
    EXPECT_FALSE(w->setGoal(QStringLiteral("hologram")));
    // The geometric simulation, the 3D setup and the studies are a refractive design's.
    EXPECT_FALSE(window.findChild<QAction*>(QStringLiteral("actionSimulate"))->isEnabled());
    EXPECT_FALSE(window.findChild<QAction*>(QStringLiteral("actionExperiments"))->isEnabled());
    screenshot(&window, "diffractive-goal");

    // A refractive design enables the experiment choice; the menu creates a diffractive surface too.
    window.showPage(LumaMainWindow::Page::Home);
    ASSERT_TRUE(window.newDesign());
    EXPECT_EQ(window.page(), LumaMainWindow::Page::Workspace);
    window.showPage(LumaMainWindow::Page::Home);
    EXPECT_TRUE(home->ui().experimentButton->isEnabled());
    QTest::mouseClick(home->ui().experimentButton, Qt::LeftButton);
    QApplication::processEvents();
    ASSERT_NE(window.experimentWorkspace(), nullptr);
    EXPECT_TRUE(window.experimentWorkspace()->isVisible());
    window.experimentWorkspace()->close();
    window.askToSave = [] { return QMessageBox::Discard; };
    window.findChild<QAction*>(QStringLiteral("actionNewDiffractive"))->trigger();
    QApplication::processEvents();
    EXPECT_EQ(window.controller().projectKind(), QStringLiteral("diffractive"));
    EXPECT_EQ(window.page(), LumaMainWindow::Page::Diffractive);

    // The offline guide carries the designer's and the Playground's pages.
    window.showGuide(QStringLiteral("DIFFRACTIVE_DESIGNER.md"));
    DocumentationWindow* guide = window.guideWindow();
    ASSERT_NE(guide, nullptr);
    EXPECT_EQ(guide->shownDocument(), QStringLiteral("DIFFRACTIVE_DESIGNER.md"));
    EXPECT_TRUE(guide->ui().browser->toPlainText().contains(QStringLiteral("Feasibility")));
    EXPECT_TRUE(guide->showDocument(QStringLiteral("PLAYGROUND.md")));
    EXPECT_TRUE(guide->ui().browser->toPlainText().contains(QStringLiteral("Geometric optics")));
    guide->close();
}

TEST(LumaForgeDiffractiveGui, TheGuidedStepsDesignSimulateAssessAndExportASurface)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1360, 980);
    window.show();
    ASSERT_TRUE(window.newDesign(QStringLiteral("diffractive")));
    DiffractiveWorkspace* w = window.diffractiveWorkspace();
    ASSERT_NE(w, nullptr);

    // 1. A beam splitter.
    ASSERT_TRUE(w->setGoal(QStringLiteral("split"))) << w->lastError().toStdString();
    EXPECT_EQ(w->design().goal, "split");
    // 3. Three beams, 4° apart: the page shows the goal's controls and folds the advanced ones.
    w->showStep(DiffractiveWorkspace::Conditions);
    QApplication::processEvents();
    EXPECT_TRUE(w->ui().beamsSpin->isVisible());
    EXPECT_FALSE(w->ui().focalSpin->isVisible());
    EXPECT_FALSE(w->ui().conditionsAdvanced->isVisible());
    w->ui().beamsSpin->setValue(3);
    w->ui().separationSpin->setValue(4.0);
    EXPECT_EQ(w->design().beams, 3);
    EXPECT_NEAR(w->design().separation, 4.0 * M_PI / 180.0, 1e-9);
    // The edit is the project's: the service reads it back.
    const json stored = window.controller().call("diffractive.get");
    ASSERT_FALSE(stored.is_null());
    EXPECT_EQ(stored["design"]["target"]["beams"], 3);
    EXPECT_TRUE(window.controller().modified());
    // 4. The recommendation and why.
    w->showStep(DiffractiveWorkspace::Structure);
    EXPECT_FALSE(w->ui().structureTitle->text().isEmpty());
    EXPECT_FALSE(w->ui().structureReason->text().isEmpty());
    screenshot(&window, "diffractive-structure");

    // 5. Entering the step calculates: a preview, then the full grid.
    w->showStep(DiffractiveWorkspace::Simulate);
    EXPECT_TRUE(w->calculating());
    ASSERT_TRUE(w->waitForCalculation(180000));
    ASSERT_NE(w->simulation(), nullptr) << w->lastError().toStdString();
    const DiffractiveSimulation& s = *w->simulation();
    EXPECT_FALSE(s.preview);
    EXPECT_EQ(s.goal, "split");
    EXPECT_NEAR(s.uniformity, 1.0, 0.02);
    EXPECT_TRUE(w->ui().ordersTable->isVisible());
    EXPECT_GE(w->ui().ordersTable->rowCount(), 3);
    ASSERT_EQ(w->viewWidgets().size(), s.views.size());
    for (DemoViewWidget* v : w->viewWidgets())
        EXPECT_TRUE(v->hasView());
    EXPECT_TRUE(w->ui().calculateButton->isEnabled());
    screenshot(&window, "diffractive-simulate");

    // 6. and 7. A process, and the relief as it would make it.
    w->showStep(DiffractiveWorkspace::Process);
    EXPECT_FALSE(w->ui().assessButton->isEnabled());
    ASSERT_TRUE(w->selectProcess(QStringLiteral("photolithography")));
    EXPECT_EQ(w->design().process, "photolithography");
    EXPECT_FALSE(w->ui().processDetails->text().isEmpty());
    screenshot(&window, "diffractive-process");
    w->showStep(DiffractiveWorkspace::Feasibility);
    ASSERT_TRUE(w->assess()) << w->lastError().toStdString();
    ASSERT_TRUE(w->waitForAssessment(180000));
    ASSERT_NE(w->assessment(), nullptr) << w->lastError().toStdString();
    const FabricationAssessment& a = *w->assessment();
    EXPECT_FALSE(a.assessment.classification.empty());
    EXPECT_GT(a.ideal, 0.0);
    EXPECT_GE(a.made, 0.0);
    EXPECT_EQ(w->ui().checksTable->rowCount(), static_cast<int>(a.assessment.checks.size()));
    EXPECT_FALSE(w->ui().classificationLabel->text().isEmpty());
    screenshot(&window, "diffractive-feasibility");

    // 8. The geometry: a height map with its sidecar and one mask per level.
    w->showStep(DiffractiveWorkspace::Geometry);
    EXPECT_FALSE(w->ui().inspectionLabel->text().isEmpty());
    w->ui().csvCheck->setChecked(true);
    const QStringList files = w->exportGeometry(dir.filePath(QStringLiteral("geometry")));
    ASSERT_FALSE(files.isEmpty()) << w->lastError().toStdString();
    bool png = false, masks = false;
    for (const QString& f : files) {
        EXPECT_TRUE(QFileInfo::exists(f)) << f.toStdString();
        png = png || f.endsWith(QStringLiteral(".png.json"));
        masks = masks || f.contains(QStringLiteral("level"));
    }
    EXPECT_TRUE(png);
    EXPECT_TRUE(masks);
    screenshot(&window, "diffractive-geometry");

    // Saved and reopened, the design and its kind return to the same page.
    const QString path = dir.filePath(QStringLiteral("splitter.lumaforge"));
    window.chooseSavePath = [path](bool) { return path; };
    ASSERT_TRUE(window.saveAs(false));
    ASSERT_TRUE(window.closeDesign());
    EXPECT_EQ(window.page(), LumaMainWindow::Page::Home);
    ASSERT_TRUE(window.openProject(path));
    EXPECT_EQ(window.page(), LumaMainWindow::Page::Diffractive);
    EXPECT_EQ(w->design().goal, "split");
    EXPECT_EQ(w->design().beams, 3);
    EXPECT_EQ(w->design().process, "photolithography");
}

// Phase 3 (REQ-CHAT-20261206-024): a vortex and a beam shaper through the same guided steps. The
// conditions show each goal's own controls; the vortex's charge is read back from the computed
// light; the beam shaper's phase is computed by the calculation, shown with the requested and the
// calculated light, and kept in the project for the relief and the feasibility.
TEST(LumaForgeDiffractiveGui, AVortexAndABeamShaperAreDesignedThroughTheSteps)
{
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1360, 980);
    window.show();
    ASSERT_TRUE(window.newDesign(QStringLiteral("diffractive")));
    DiffractiveWorkspace* w = window.diffractiveWorkspace();
    ASSERT_NE(w, nullptr);

    ASSERT_TRUE(w->setGoal(QStringLiteral("vortex"))) << w->lastError().toStdString();
    w->showStep(DiffractiveWorkspace::Conditions);
    QApplication::processEvents();
    EXPECT_TRUE(w->ui().chargeSpin->isVisible());
    EXPECT_TRUE(w->ui().focalSpin->isVisible());
    EXPECT_FALSE(w->ui().shapeCombo->isVisible());
    w->ui().beamCombo->setCurrentIndex(w->ui().beamCombo->findData(QStringLiteral("gaussian")));
    w->ui().waistSpin->setValue(0.4);
    w->ui().apertureSpin->setValue(3.2);
    w->ui().chargeSpin->setValue(-3);
    EXPECT_EQ(w->design().charge, -3);
    w->showStep(DiffractiveWorkspace::Structure);
    EXPECT_TRUE(w->ui().structureTitle->text().contains(QStringLiteral("Spiral"))) << w->ui().structureTitle->text().toStdString();
    w->showStep(DiffractiveWorkspace::Simulate);
    ASSERT_TRUE(w->waitForCalculation(180000));
    ASSERT_NE(w->simulation(), nullptr) << w->lastError().toStdString();
    EXPECT_EQ(w->simulation()->metrics.value("measuredCharge", 0), -3);
    EXPECT_TRUE(w->ui().simulateSummary->text().contains(QStringLiteral("Topological charge"))) << w->ui().simulateSummary->text().toStdString();
    EXPECT_FALSE(w->ui().ordersTable->isVisible());
    for (DemoViewWidget* v : w->viewWidgets())
        EXPECT_TRUE(v->hasView());
    screenshot(&window, "diffractive-vortex");

    ASSERT_TRUE(w->setGoal(QStringLiteral("beam-shape"))) << w->lastError().toStdString();
    w->showStep(DiffractiveWorkspace::Conditions);
    QApplication::processEvents();
    EXPECT_FALSE(w->ui().chargeSpin->isVisible());
    EXPECT_TRUE(w->ui().shapeCombo->isVisible());
    EXPECT_TRUE(w->ui().shapeSizeSpin->isVisible());
    w->ui().samplesCombo->setCurrentIndex(w->ui().samplesCombo->findData(64));
    w->ui().focalSpin->setValue(200.0);
    w->ui().shapeCombo->setCurrentIndex(w->ui().shapeCombo->findData(QStringLiteral("top-hat")));
    EXPECT_FALSE(w->ui().shapeWidthSpin->isVisible());
    EXPECT_EQ(w->ui().shapeSizeLabel->text(), QStringLiteral("Disc radius"));
    w->ui().shapeSizeSpin->setValue(0.4);
    EXPECT_EQ(w->design().shape.kind, "top-hat");
    EXPECT_NEAR(w->design().shape.radius, 0.4e-3, 1e-12);
    EXPECT_EQ(w->design().samples, 64);
    EXPECT_FALSE(beamShapeDesigned(w->design()));
    w->showStep(DiffractiveWorkspace::Structure);
    EXPECT_TRUE(w->ui().structureTitle->text().contains(QStringLiteral("when you calculate")));
    w->showStep(DiffractiveWorkspace::Simulate);
    ASSERT_TRUE(w->waitForCalculation(180000));
    ASSERT_NE(w->simulation(), nullptr) << w->lastError().toStdString();
    EXPECT_GT(w->simulation()->figure, 0.6);
    // The designed phase is the project's now.
    EXPECT_TRUE(beamShapeDesigned(w->design()));
    const json stored = window.controller().call("diffractive.get");
    EXPECT_EQ(stored["design"]["designKey"], w->design().designKey);
    bool difference = false;
    for (DemoViewWidget* v : w->viewWidgets()) {
        EXPECT_TRUE(v->hasView());
        difference = difference || v->view().kind == "difference";
    }
    EXPECT_TRUE(difference);
    EXPECT_TRUE(w->ui().structureTitle->text().contains(QStringLiteral("64 × 64"))) << w->ui().structureTitle->text().toStdString();
    screenshot(&window, "diffractive-beam-shaper");
    w->showStep(DiffractiveWorkspace::Process);
    ASSERT_TRUE(w->selectProcess(QStringLiteral("greyscale-lithography")));
    ASSERT_TRUE(w->assess()) << w->lastError().toStdString();
    ASSERT_TRUE(w->waitForAssessment(180000));
    ASSERT_NE(w->assessment(), nullptr) << w->lastError().toStdString();
    EXPECT_NEAR(w->assessment()->ideal, w->simulation()->figure, 0.05);
}

TEST(LumaForgeDiffractiveGui, ThePlaygroundRecomputesWhenAControlChanges)
{
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1280, 860);
    window.show();
    QApplication::processEvents();
    QTest::mouseClick(window.home()->ui().playgroundButton, Qt::LeftButton);
    QApplication::processEvents();
    PlaygroundWindow* p = window.playground();
    ASSERT_NE(p, nullptr);
    EXPECT_TRUE(p->isVisible());
    p->resize(1320, 900);
    ASSERT_TRUE(p->waitForResult(180000));
    ASSERT_NE(p->result(), nullptr) << p->lastError().toStdString();
    EXPECT_FALSE(p->result()->preview);
    EXPECT_EQ(p->result()->optics, "wave");
    EXPECT_FALSE(p->viewWidgets().empty());
    EXPECT_FALSE(p->ui().advancedBody->isVisible());
    EXPECT_FALSE(p->ui().hybridRadio->isEnabled());
    screenshot(p, "playground-splitter");

    // A shorter wavelength: the first order moves to sin θ = λ/Λ, recomputed by the engine.
    p->ui().wavelengthSpin->setValue(450.0);
    EXPECT_NEAR(p->settings().wavelength, 450e-9, 1e-12);
    ASSERT_TRUE(p->waitForResult(180000));
    ASSERT_NE(p->result(), nullptr) << p->lastError().toStdString();
    bool found = false;
    for (const json& o : p->result()->values["orders"])
        if (o["mx"] == 1 && o["my"] == 0) {
            found = true;
            EXPECT_NEAR(o["angleX"].get<double>(), std::asin(450e-9 / p->settings().period), 1e-9);
        }
    EXPECT_TRUE(found);
    EXPECT_EQ(p->ui().presetCombo->currentData().toString(), QString());  // your own settings now
    screenshot(p, "playground-blue");

    // Rays instead of waves: directions only.
    p->ui().geometricRadio->setChecked(true);
    ASSERT_TRUE(p->waitForResult(180000));
    ASSERT_NE(p->result(), nullptr) << p->lastError().toStdString();
    EXPECT_EQ(p->result()->optics, "geometric");
    EXPECT_TRUE(p->result()->values.contains("rays"));
    screenshot(p, "playground-geometric");

    // A flat lens: the zone plate's focus, computed.
    ASSERT_TRUE(p->applyPreset(QStringLiteral("flat-lens")));
    ASSERT_TRUE(p->waitForResult(180000));
    ASSERT_NE(p->result(), nullptr) << p->lastError().toStdString();
    EXPECT_EQ(p->result()->optics, "wave");
    EXPECT_TRUE(p->result()->values.contains("focus"));
    EXPECT_TRUE(p->ui().focalSpin->isVisible());
    EXPECT_FALSE(p->ui().periodSpin->isVisible());
    screenshot(p, "playground-flat-lens");
    // The Help menu opens the same window.
    window.findChild<QAction*>(QStringLiteral("actionPlayground"))->trigger();
    EXPECT_EQ(window.playground(), p);
}
