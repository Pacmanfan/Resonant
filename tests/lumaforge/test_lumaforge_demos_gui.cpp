// LumaForge's Demo Studio window (REQ-CHAT-20261206-022, RES-LUMA-034, RES-LUMA-038): the
// gallery of the nine demonstrations, a demonstration computed from the window with its views,
// criteria and measurements, a later one readable but not runnable, a parameter changing the
// result, the export, and the window opened from the home screen and the Help menu.
#include "DemoStudioWindow.h"
#include "DemoViewWidget.h"
#include "HomeScreen.h"
#include "LumaMainWindow.h"
#include "LumaPaths.h"
#include "ui_DemoStudioWindow.h"
#include "ui_HomeScreen.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <gtest/gtest.h>

#include <fstream>

using namespace lumaforge;

namespace {

void screenshot(QWidget* widget, const char* name)
{
    const QByteArray dir = qgetenv("LUMAFORGE_SCREENSHOT_DIR");
    if (!dir.isEmpty() && widget) {
        QTest::qWait(50);
        widget->grab().save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    }
}

QString demosFolder()
{
    return QDir(QStringLiteral(LUMAFORGE_SOURCE_DIR)).filePath(QStringLiteral("examples/lumaforge-demos"));
}

}  // namespace

TEST(LumaForgeDemoStudioGui, TheGalleryListsTheNineAndADemonstrationRunsFromTheWindow)
{
    DemoStudioWindow studio(demosFolder());
    studio.resize(1280, 900);
    studio.show();
    QApplication::processEvents();
    ASSERT_TRUE(studio.loadError().isEmpty()) << studio.loadError().toStdString();
    ASSERT_EQ(studio.ui().demoList->count(), 9);
    EXPECT_EQ(studio.currentDemo(), QStringLiteral("rainbow-signature"));
    EXPECT_TRUE(studio.ui().runButton->isEnabled());
    // The basic settings show; the advanced ones are folded away until asked for.
    EXPECT_NE(studio.findChild<QWidget*>(QStringLiteral("parameter_period")), nullptr);
    EXPECT_FALSE(studio.ui().advancedBody->isVisible());
    EXPECT_FALSE(studio.ui().criteriaTable->isVisible());

    ASSERT_TRUE(studio.runCurrent()) << studio.lastError().toStdString();
    EXPECT_FALSE(studio.ui().runButton->isEnabled());
    ASSERT_TRUE(studio.waitForRun(120000));
    ASSERT_NE(studio.lastRun(), nullptr) << studio.lastError().toStdString();
    EXPECT_TRUE(studio.lastRun()->passed);
    EXPECT_TRUE(studio.ui().runButton->isEnabled());
    ASSERT_EQ(studio.viewWidgets().size(), studio.lastRun()->views.size());
    for (DemoViewWidget* v : studio.viewWidgets()) {
        EXPECT_TRUE(v->hasView());
        EXPECT_FALSE(v->toolTip().isEmpty()) << "each view states its method and scale";
        if (v->view().kind == "map" || v->view().kind == "colour") {
            EXPECT_FALSE(v->pixels().isNull()) << v->view().id;
        }
    }
    ASSERT_TRUE(studio.ui().criteriaTable->isVisible());
    ASSERT_EQ(studio.ui().criteriaTable->rowCount(), 2);
    for (int r = 0; r < 2; ++r)
        EXPECT_EQ(studio.ui().criteriaTable->item(r, 3)->text(), QStringLiteral("Met"));
    EXPECT_GT(studio.ui().measurementsTable->rowCount(), 2);
    EXPECT_TRUE(studio.ui().verdictLabel->text().contains(QStringLiteral("Passed")));
    screenshot(&studio, "demo-studio-rainbow");

    QTemporaryDir out;
    ASSERT_TRUE(studio.exportRun(out.filePath(QStringLiteral("run"))));
    EXPECT_TRUE(QFileInfo::exists(out.filePath(QStringLiteral("run/manifest.json"))));
    EXPECT_TRUE(QFileInfo::exists(out.filePath(QStringLiteral("run/orders.png"))));
}

TEST(LumaForgeDemoStudioGui, AParameterChangesTheResultAndALaterDemonstrationIsOnlyRead)
{
    DemoStudioWindow studio(demosFolder());
    studio.resize(1280, 900);
    studio.show();
    ASSERT_TRUE(studio.selectDemo(QStringLiteral("B")));
    EXPECT_EQ(studio.currentDemo(), QStringLiteral("light-splitter"));
    ASSERT_TRUE(studio.setParameter(QStringLiteral("pattern"), QStringLiteral("four")));
    EXPECT_FALSE(studio.setParameter(QStringLiteral("period"), 5000.0));  // outside its range
    EXPECT_EQ(studio.parameterValues().value("pattern", std::string()), "four");
    ASSERT_TRUE(studio.runCurrent());
    ASSERT_TRUE(studio.waitForRun(120000));
    ASSERT_NE(studio.lastRun(), nullptr) << studio.lastError().toStdString();
    EXPECT_TRUE(studio.lastRun()->passed);
    EXPECT_EQ(studio.lastRun()->values.value("beams", 0.0), 4.0);
    screenshot(&studio, "demo-studio-splitter");
    studio.restoreDefaults();
    EXPECT_EQ(studio.parameterValues().value("pattern", std::string()), "two");

    // Demonstration G (REQ-CHAT-20261206-026) offers its conditions as choices.
    ASSERT_TRUE(studio.selectDemo(QStringLiteral("G")));
    EXPECT_TRUE(studio.ui().runButton->isEnabled());
    EXPECT_TRUE(studio.ui().parametersGroup->isVisible());
    EXPECT_FALSE(studio.ui().explanationLabel->text().isEmpty());
    EXPECT_NE(studio.findChild<QComboBox*>(QStringLiteral("parameter_condition")), nullptr);
    EXPECT_FALSE(studio.setParameter(QStringLiteral("condition"), QStringLiteral("polarization")));

    // Demonstration D takes a message as text and a picture as a file (REQ-CHAT-20261206-025).
    ASSERT_TRUE(studio.selectDemo(QStringLiteral("hidden-message")));
    EXPECT_TRUE(studio.ui().runButton->isEnabled());
    auto* text = studio.findChild<QLineEdit*>(QStringLiteral("parameter_text"));
    ASSERT_NE(text, nullptr);
    EXPECT_EQ(text->text(), QStringLiteral("LUMA"));
    EXPECT_NE(studio.findChild<QPushButton*>(QStringLiteral("choose_image")), nullptr);
    EXPECT_FALSE(studio.setParameter(QStringLiteral("text"), QStringLiteral("A MESSAGE FAR TOO LONG")));
    ASSERT_TRUE(studio.setParameter(QStringLiteral("text"), QStringLiteral("HI")));
    EXPECT_EQ(studio.parameterValues().value("text", std::string()), "HI");
    EXPECT_EQ(studio.parameterValues().value("image", std::string("x")), "");
    ASSERT_TRUE(studio.runCurrent()) << studio.lastError().toStdString();
    ASSERT_TRUE(studio.waitForRun(240000));
    ASSERT_NE(studio.lastRun(), nullptr) << studio.lastError().toStdString();
    EXPECT_TRUE(studio.lastRun()->passed);
    EXPECT_EQ(studio.lastRun()->parameters.value("text", std::string()), "HI");
    screenshot(&studio, "demo-studio-hidden-message");

    // Demonstration C from the window: the focus found in the propagated light.
    ASSERT_TRUE(studio.selectDemo(QStringLiteral("flat-lens")));
    EXPECT_TRUE(studio.ui().runButton->isEnabled());
    ASSERT_TRUE(studio.runCurrent()) << studio.lastError().toStdString();
    ASSERT_TRUE(studio.waitForRun(180000));
    ASSERT_NE(studio.lastRun(), nullptr) << studio.lastError().toStdString();
    EXPECT_TRUE(studio.lastRun()->passed);
    EXPECT_EQ(studio.ui().criteriaTable->rowCount(), 2);
    screenshot(&studio, "demo-studio-flat-lens");
}

TEST(LumaForgeDemoStudioGui, TheHomeScreenAndTheHelpMenuOpenTheDemoStudio)
{
    LumaMainWindow window;
    window.setInteractive(false);
    window.resize(1280, 860);
    window.show();
    QApplication::processEvents();
    ASSERT_NE(window.home(), nullptr);
    EXPECT_TRUE(window.home()->ui().demoStudioButton->isVisible());
    screenshot(&window, "home-demo-studio");
    QTest::mouseClick(window.home()->ui().demoStudioButton, Qt::LeftButton);
    QApplication::processEvents();
    ASSERT_NE(window.demoStudio(), nullptr);
    EXPECT_TRUE(window.demoStudio()->isVisible());
    EXPECT_EQ(window.demoStudio()->ui().demoList->count(), 9);
    window.demoStudio()->close();
    QApplication::processEvents();
    auto* action = window.findChild<QAction*>(QStringLiteral("actionDemoStudio"));
    ASSERT_NE(action, nullptr);
    action->trigger();
    QApplication::processEvents();
    ASSERT_NE(window.demoStudio(), nullptr);
    EXPECT_TRUE(window.demoStudio()->isVisible());
}
