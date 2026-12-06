// LumaForge's steps 1 to 4 in its windows (REQ-CHAT-20261206-015, RES-LUMA-004, RES-LUMA-005,
// RES-LUMA-009, RES-LUMA-010): a complete guided configuration without opening an advanced
// control; an imported picture shown processed, with the adjustments recorded as steps; the
// achievable-target assessment and its adjustments; a custom definition and a grey pattern.
// Driven through the widgets.
#include "DesignWorkflow.h"
#include "DesignWorkspace.h"
#include "CollapsibleSection.h"
#include "LumaMainWindow.h"
#include "LumaProjectController.h"
#include "StagePages.h"
#include "WorkflowPreviews.h"

#include "optics/ImageFile.h"

#include "ui_DesignStagePage.h"
#include "ui_DesignWorkspace.h"
#include "ui_LightStagePage.h"
#include "ui_ProjectionStagePage.h"
#include "ui_TargetStagePage.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTest>
#include <QToolButton>

#include <gtest/gtest.h>

#include <filesystem>

namespace fs = std::filesystem;

using namespace lumaforge;
using nlohmann::json;

namespace {

void screenshot(QWidget* widget, const char* name)
{
    const QByteArray dir = qgetenv("LUMAFORGE_SCREENSHOT_DIR");
    if (!dir.isEmpty() && widget) {
        QApplication::processEvents();  // the layouts settle
        widget->grab().save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    }
}

struct TargetWindow {
    LumaMainWindow window;
    fs::path folder;
    TargetWindow()
    {
        folder = fs::temp_directory_path() /
                 ("lumaforge-target-gui-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) + "-" +
                  ::testing::UnitTest::GetInstance()->current_test_info()->name());
        fs::create_directories(folder);
        window.setInteractive(false);
        window.askToSave = [] { return QMessageBox::Discard; };
        window.resize(1360, 960);
        window.show();
        QApplication::processEvents();
    }
    ~TargetWindow()
    {
        std::error_code ec;
        fs::remove_all(folder, ec);
    }
    DesignWorkspace& ws() { return *window.workspace(); }
    LumaProjectController& controller() { return window.controller(); }
    const LumaProject& project() { return controller().project(); }
    TargetStagePage* target() { return static_cast<TargetStagePage*>(ws().page(1)); }
    LightStagePage* light() { return static_cast<LightStagePage*>(ws().page(2)); }
    ProjectionStagePage* projection() { return static_cast<ProjectionStagePage*>(ws().page(3)); }
};

void selectRow(QListWidget* list, const QString& id)
{
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->data(Qt::UserRole).toString() == id) {
            list->setCurrentRow(i);
            return;
        }
    ADD_FAILURE() << "no row " << id.toStdString();
}

bool hasStep(const json& processing, const std::string& op)
{
    for (const json& s : processing)
        if (s.value("op", std::string()) == op)
            return true;
    return false;
}

class LumaForgeTargetGui : public ::testing::Test {
protected:
    void SetUp() override { QSettings().clear(); }
    void TearDown() override { QSettings().clear(); }
};

}  // namespace

TEST_F(LumaForgeTargetGui, AGuidedConfigurationCompletesWithoutAnAdvancedControl)
{
    TargetWindow w;
    ASSERT_TRUE(w.window.newDesign());
    Ui::DesignWorkspace& ws = w.ws().ui();
    auto closed = [&] {
        for (int s = 1; s <= 6; ++s)
            if (CollapsibleSection* a = w.ws().page(s)->advancedSection())
                EXPECT_FALSE(a->isExpanded()) << "step " << s << "'s advanced section";
        EXPECT_FALSE(w.target()->adjustSection()->isExpanded());
    };

    // 1. A word: the preview shows it as the engine drew it, and the assessment answers.
    Ui::TargetStagePage& t = w.target()->ui();
    QTest::mouseClick(t.textKindButton, Qt::LeftButton);
    QTest::keyClicks(t.textEdit, QStringLiteral("SUN"));
    EXPECT_TRUE(ws.targetPreview->description().startsWith(QStringLiteral("The processed target"))) << ws.targetPreview->description().toStdString();
    EXPECT_TRUE(ws.targetPreview->description().contains(QStringLiteral("SUN")));
    EXPECT_TRUE(t.assessmentFrame->isVisible());
    ASSERT_NE(w.target()->assessment(), nullptr);
    EXPECT_FALSE(t.verdictLabel->text().isEmpty());
    // The simple control: swap light and dark records one step.
    t.invertCheck->click();
    EXPECT_TRUE(hasStep(w.project().target.processing, "invert"));
    t.invertCheck->click();
    EXPECT_TRUE(w.project().target.processing.empty());
    screenshot(&w.window, "target-step-1");
    QTest::mouseClick(ws.continueButton, Qt::LeftButton);
    ASSERT_EQ(w.ws().shownStage(), 2);

    // 2. A laser: its colour, power and beam size are in the step itself.
    Ui::LightStagePage& l = w.light()->ui();
    selectRow(l.lightList, QStringLiteral("laser"));
    EXPECT_TRUE(l.simpleBody->isVisible());
    for (const char* id : {"power", "wavelength", "beamDiameter"}) {
        QDoubleSpinBox* spin = w.light()->parameterSpin(QString::fromLatin1(id));
        ASSERT_NE(spin, nullptr) << id;
        EXPECT_EQ(spin->parentWidget(), l.simpleBody) << id;
        EXPECT_TRUE(spin->isVisible()) << id;
    }
    ASSERT_NE(w.light()->parameterSpin(QStringLiteral("m2")), nullptr);
    EXPECT_EQ(w.light()->parameterSpin(QStringLiteral("m2"))->parentWidget(), l.advancedBody) << "beam quality is advanced";
    w.light()->parameterSpin(QStringLiteral("wavelength"))->setValue(650.0);
    EXPECT_NEAR(w.project().light.parameters.value("wavelength", 0.0), 650e-9, 1e-15);
    screenshot(&w.window, "target-step-2");
    QTest::mouseClick(ws.continueButton, Qt::LeftButton);
    ASSERT_EQ(w.ws().shownStage(), 3);

    // 3. The distance and the image size, with their defaults or changed.
    Ui::ProjectionStagePage& pr = w.projection()->ui();
    EXPECT_TRUE(pr.distanceSpin->isVisible());
    EXPECT_TRUE(pr.sizeSpin->isVisible());
    pr.sizeSpin->setValue(pr.sizeSpin->value() * 1.5);
    EXPECT_DOUBLE_EQ(w.project().target.width, w.project().projection.size) << "the target follows the image size";
    QTest::mouseClick(ws.continueButton, Qt::LeftButton);
    ASSERT_EQ(w.ws().shownStage(), 4);

    // 4. The recommended design, with the material's data shown.
    auto* design = static_cast<DesignStagePage*>(w.ws().page(4));
    EXPECT_FALSE(design->ui().materialDetailLabel->text().isEmpty());
    QTest::mouseClick(ws.continueButton, Qt::LeftButton);
    EXPECT_EQ(w.ws().shownStage(), 5);

    const WorkflowStatus status = evaluateWorkflow(w.project());
    for (int s = 0; s < 4; ++s)
        EXPECT_TRUE(status.stages[std::size_t(s)].complete) << "step " << s + 1;
    closed();
}

TEST_F(LumaForgeTargetGui, AnImportedPictureIsShownProcessedAndItsAdjustmentsAreRecorded)
{
    TargetWindow w;
    ASSERT_TRUE(w.window.newDesign());
    // A 80 x 40 picture lit on its left half, written by the engine.
    resonant::optics::Raster picture(80, 40, 0.0);
    for (int j = 0; j < 40; ++j)
        for (int i = 0; i < 40; ++i)
            picture.at(i, j) = 1.0;
    const fs::path file = w.folder / "Half.png";
    ASSERT_TRUE(resonant::optics::writeGrayPng(file.string(), picture, 1.0));
    Ui::TargetStagePage& t = w.target()->ui();
    QTest::mouseClick(t.imageKindButton, Qt::LeftButton);
    w.target()->chooseImage = [&] { return QString::fromStdString(file.string()); };
    QTest::mouseClick(t.importButton, Qt::LeftButton);
    ASSERT_EQ(w.project().target.kind, "image");
    EXPECT_EQ(t.imageNameLabel->text(), QStringLiteral("Half.png"));
    EXPECT_NEAR(w.project().target.height, 0.5 * w.project().target.width, 1e-12) << "the picture's proportions";
    EXPECT_TRUE(w.ws().ui().targetPreview->description().contains(QStringLiteral("Half.png")));
    const ProcessedTarget* before = w.controller().processedTarget();
    ASSERT_NE(before, nullptr);
    EXPECT_EQ(before->sourceWidth, 80);
    const double litBefore = before->distribution.litFraction();
    EXPECT_NEAR(litBefore, 0.5, 0.03);
    EXPECT_TRUE(t.channelCombo->isEnabled()) << "a colour picture has a grey conversion";

    // "Adjust the picture" is closed until asked for.
    EXPECT_FALSE(t.adjustBody->isVisible());
    QTest::mouseClick(t.adjustToggle, Qt::LeftButton);
    EXPECT_TRUE(t.adjustBody->isVisible());
    QTest::mouseClick(t.rotateLeftButton, Qt::LeftButton);
    ASSERT_EQ(w.project().target.processing.size(), 1u);
    EXPECT_EQ(w.project().target.processing[0].value("degrees", 0.0), 90.0);
    EXPECT_TRUE(t.stepsLabel->text().contains(QStringLiteral("Rotate"))) << t.stepsLabel->text().toStdString();
    t.cropLeftSpin->setValue(10);
    EXPECT_TRUE(hasStep(w.project().target.processing, "crop"));
    t.mirrorLeftRightCheck->click();
    EXPECT_TRUE(hasStep(w.project().target.processing, "flip"));
    t.invertCheck->click();
    EXPECT_TRUE(hasStep(w.project().target.processing, "invert"));
    t.thresholdSlider->setValue(30);
    EXPECT_TRUE(hasStep(w.project().target.processing, "threshold"));
    t.resolutionSpin->setValue(64);
    EXPECT_TRUE(hasStep(w.project().target.processing, "resize"));
    EXPECT_TRUE(validateProcessing(w.project().target.processing));
    const ProcessedTarget* after = w.controller().processedTarget();
    ASSERT_NE(after, nullptr);
    EXPECT_EQ(after->steps.size(), w.project().target.processing.size());
    EXPECT_EQ(after->picture.nx, 64) << "the resize step";
    EXPECT_FALSE(t.adjustNoteLabel->isVisible()) << "the window's own steps";
    screenshot(&w.window, "target-adjusted");

    // Steps recorded elsewhere, in another order, are said to be so.
    w.controller().call("workflow.update", {{"stage", 1}, {"settings", {{"processing", {{{"op", "invert"}}, {{"op", "rotate"}, {"degrees", 45}}}}}}});
    EXPECT_TRUE(t.adjustNoteLabel->isVisible());
    QTest::mouseClick(t.resetAdjustmentsButton, Qt::LeftButton);
    EXPECT_TRUE(w.project().target.processing.empty());
    EXPECT_NEAR(w.controller().processedTarget()->distribution.litFraction(), litBefore, 1e-9);
}

TEST_F(LumaForgeTargetGui, TheAssessmentExplainsAndItsAdjustmentsApply)
{
    TargetWindow w;
    ASSERT_TRUE(w.window.newDesign());
    w.controller().call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "FINE"}}}});
    w.controller().call("workflow.update", {{"stage", 2}, {"settings", {{"preset", "ambient"}}}});
    Ui::TargetStagePage& t = w.target()->ui();
    ASSERT_NE(w.target()->assessment(), nullptr);
    EXPECT_EQ(w.target()->assessment()->verdict, "unrealistic") << "ambient light blurs a projected word away";
    EXPECT_TRUE(t.verdictLabel->text().startsWith(QStringLiteral("Not"))) << t.verdictLabel->text().toStdString();
    EXPECT_FALSE(t.findingsLabel->text().isEmpty());
    ASSERT_TRUE(t.adjustButton1->isVisible());
    QPushButton* sunlight = nullptr;
    for (QPushButton* b : {t.adjustButton1, t.adjustButton2, t.adjustButton3})
        if (b->isVisible() && b->text().contains(QStringLiteral("sunlight"), Qt::CaseInsensitive))
            sunlight = b;
    ASSERT_NE(sunlight, nullptr) << t.adjustButton1->text().toStdString();
    EXPECT_FALSE(sunlight->toolTip().isEmpty()) << "each adjustment says why";
    screenshot(&w.window, "target-assessment");
    QTest::mouseClick(sunlight, Qt::LeftButton);
    EXPECT_EQ(w.project().light.preset, "sunlight");
    EXPECT_NE(w.target()->assessment()->verdict, "unrealistic");
}

TEST_F(LumaForgeTargetGui, ACustomDefinitionAndAGreyPatternAreTargetsToo)
{
    TargetWindow w;
    ASSERT_TRUE(w.window.newDesign());
    Ui::TargetStagePage& t = w.target()->ui();
    // A pattern of shades is a grey target, and a grey target has no threshold.
    QTest::mouseClick(t.patternKindButton, Qt::LeftButton);
    selectRow(t.patternList, QStringLiteral("gradient"));
    EXPECT_EQ(w.project().target.pattern, "gradient");
    EXPECT_EQ(w.project().target.mode, "grayscale");
    EXPECT_TRUE(t.grayscaleRadio->isChecked());
    EXPECT_FALSE(t.thresholdSlider->isEnabled());
    EXPECT_FALSE(t.channelCombo->isEnabled()) << "a pattern has no colour";

    // The custom definition lives under Advanced.
    QTest::mouseClick(t.advancedToggle, Qt::LeftButton);
    ASSERT_TRUE(t.definitionEdit->isVisible());
    t.definitionEdit->setPlainText(QStringLiteral(R"({"kind": "shapes", "shapes": [{"type": "star"}]})"));
    QTest::mouseClick(t.applyDefinitionButton, Qt::LeftButton);
    EXPECT_TRUE(t.definitionError->text().contains(QStringLiteral("unknown shape"))) << t.definitionError->text().toStdString();
    EXPECT_EQ(w.project().target.kind, "pattern") << "a refused definition changes nothing";
    t.definitionEdit->setPlainText(QStringLiteral(
        R"({"kind": "shapes", "shapes": [{"type": "disc", "center": [-0.05, 0], "radius": 0.03}, {"type": "ring", "center": [0.05, 0], "radius": 0.04, "width": 0.01}]})"));
    QTest::mouseClick(t.applyDefinitionButton, Qt::LeftButton);
    EXPECT_TRUE(t.definitionError->text().isEmpty()) << t.definitionError->text().toStdString();
    EXPECT_EQ(w.project().target.kind, "custom");
    EXPECT_EQ(t.kindStack->currentWidget(), t.customPage);
    EXPECT_TRUE(t.customLabel->text().contains(QStringLiteral("2 shapes"))) << t.customLabel->text().toStdString();
    const ProcessedTarget* p = w.controller().processedTarget();
    ASSERT_NE(p, nullptr);
    EXPECT_TRUE(p->hasDistribution);
    EXPECT_TRUE(w.ws().ui().targetPreview->description().contains(QStringLiteral("2 shapes")));
    screenshot(&w.window, "target-custom");
}
