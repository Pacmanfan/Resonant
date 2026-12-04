// The Programmable Structures panel in the real main window (REQ-CHAT-20261128-140, RES-PGM-039):
// the example's structure with its components, connections and configurations; a configuration
// restored and compared by its physical differences; a transition simulated, played back on its
// own samples and performed; the wave responses of the configurations drawn from their numbers;
// the energy and manufacturing tabs; and the changes undone. The state, the configurations and the
// transition history kept with the project file (REQ-CHAT-20261128-142, RES-PGM-045).
#include "DocumentController.h"
#include "MainWindow.h"
#include "PlotWidget.h"
#include "ProgrammableController.h"
#include "ProgrammablePanel.h"

#include <QDir>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

using namespace resonant;
using nlohmann::json;

namespace {

class ProgrammablePanelTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/programmable/waveguide-router.resonant")).ok());
    }
    void TearDown() override
    {
        window_->close();
        window_.reset();
    }
    ProgrammablePanel& panel() { return window_->programmablePanel(); }
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(ProgrammablePanelTest, TheStructureItsConfigurationsAndTheirPhysicalDifferences)
{
    ASSERT_EQ(panel().structureChoices(), QStringList{"router"});
    EXPECT_GT(panel().componentRows(), 10);
    EXPECT_EQ(panel().connectionRows(), static_cast<int>(window_->programmable().structures()[0]["connections"].size()));
    EXPECT_EQ(panel().configurationChoices(), (QStringList{"direct", "attenuate", "redirect"}));
    panel().selectConfiguration("redirect");
    panel().restoreButton()->click();
    EXPECT_TRUE(panel().statusText().contains("Restored redirect")) << panel().statusText().toStdString();
    auto all = window_->programmable().structures();
    EXPECT_EQ(all[0]["currentConfiguration"], "redirect");
    panel().selectConfiguration("direct");
    panel().selectComparison("redirect");
    panel().compareButton()->click();
    EXPECT_TRUE(panel().compareText().contains("through-gate/openArea")) << panel().compareText().toStdString();
    EXPECT_TRUE(panel().compareText().contains("by through-drive"));
    // The restore is one undoable step.
    window_->controller().undo();
    EXPECT_EQ(window_->programmable().structures()[0]["currentConfiguration"], "direct");
}

TEST_F(ProgrammablePanelTest, ATransitionIsSimulatedPlayedBackAndPerformedOnlyWhenFeasible)
{
    panel().selectTransition("direct", "redirect");
    panel().simulateButton()->click();
    ASSERT_TRUE(panel().transitionText().startsWith("Feasible")) << panel().transitionText().toStdString();
    EXPECT_TRUE(panel().transitionText().contains("dynamic (rigid bodies)"));
    ASSERT_TRUE(panel().playbackSlider()->isEnabled());
    panel().playbackSlider()->setValue(panel().playbackSlider()->maximum());
    EXPECT_TRUE(panel().playbackText().contains("simulated t =")) << panel().playbackText().toStdString();
    EXPECT_TRUE(panel().playbackText().contains("through-gate-slide 0.04"));
    // The scene shows the sample under the slider.
    const size_t objects = window_->controller().project().scene.objectCount();
    panel().sceneButton()->click();
    EXPECT_EQ(window_->controller().project().scene.objectCount(), objects);
    panel().performButton()->click();
    EXPECT_TRUE(panel().statusText().contains("Moved to redirect")) << panel().statusText().toStdString();
    EXPECT_EQ(window_->programmable().structures()[0]["currentConfiguration"], "redirect");
    // From a state the structure is not in, nothing moves.
    panel().selectTransition("direct", "attenuate");
    panel().performButton()->click();
    EXPECT_TRUE(panel().statusText().startsWith("Not performed")) << panel().statusText().toStdString();
}

TEST_F(ProgrammablePanelTest, TheWaveResponsesAreDrawnFromTheirNumbers)
{
    panel().waveButton()->click();
    ASSERT_TRUE(panel().waveText().contains("redirect")) << panel().waveText().toStdString();
    EXPECT_TRUE(panel().waveText().contains("most to side"));
    // One empty curve carries the title, then one curve per configuration.
    EXPECT_EQ(panel().plot().curveCount(), 1 + 3);
    panel().energyButton()->click();
    EXPECT_TRUE(panel().energyText().contains("First law")) << panel().energyText().toStdString();
    panel().manufacturingButton()->click();
    EXPECT_TRUE(panel().manufacturingText().contains("Geometrically valid: yes")) << panel().manufacturingText().toStdString();
    panel().selectConfiguration("attenuate");
    panel().exportButton()->click();
    EXPECT_TRUE(panel().manufacturingText().contains("solids")) << panel().manufacturingText().toStdString();
    EXPECT_NE(panel().lastExport().value("cad", std::string()).find("ISO-10303-21"), std::string::npos);
}

TEST_F(ProgrammablePanelTest, TheDesignAndItsConfigurationsAreEditedThroughTheCoresChecks)
{
    // A joint edit: the guide's friction of the through gate, one undoable step.
    json joint;
    const json stored = window_->programmable().structures();
    for (const json& j : stored[0]["joints"])
        if (j["id"] == "through-gate-slide")
            joint = j;
    ASSERT_FALSE(joint.is_null());
    const int revision = window_->programmable().structures()[0]["revision"].get<int>();
    joint["friction"] = 0.35;
    panel().setEditText(QString::fromStdString(json{{"operation", "replaceJoint"}, {"item", joint}}.dump()));
    panel().editButton()->click();
    EXPECT_TRUE(panel().statusText().startsWith("Edited")) << panel().statusText().toStdString();
    auto after = window_->programmable().structures()[0];
    EXPECT_EQ(after["revision"].get<int>(), revision + 1);
    for (const json& j : after["joints"]) {
        if (j["id"] == "through-gate-slide") {
            EXPECT_DOUBLE_EQ(j["friction"].get<double>(), 0.35);
        }
    }
    window_->controller().undo();
    EXPECT_EQ(window_->programmable().structures()[0]["revision"].get<int>(), revision);
    // A joint whose limits are inverted is refused by the core, and nothing changes.
    joint["lower"] = 0.05;
    panel().setEditText(QString::fromStdString(json{{"operation", "replaceJoint"}, {"item", joint}}.dump()));
    panel().editButton()->click();
    EXPECT_TRUE(panel().statusText().startsWith("Not edited")) << panel().statusText().toStdString();
    EXPECT_EQ(window_->programmable().structures()[0]["revision"].get<int>(), revision);
    // The current state saved as a new configuration, with its intent.
    panel().setSaveId("direct-copy", "the direct path, kept as a second name");
    panel().saveButton()->click();
    EXPECT_TRUE(panel().statusText().startsWith("Saved")) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().configurationChoices().contains("direct-copy"));
    // An id in use is refused.
    panel().saveButton()->click();
    EXPECT_TRUE(panel().statusText().startsWith("Not saved")) << panel().statusText().toStdString();
}

TEST_F(ProgrammablePanelTest, TheStateConfigurationsAndTransitionHistoryAreKeptWithTheProjectFile)
{
    const std::size_t history = window_->programmable().structures()[0]["transitions"].size();
    panel().selectTransition("direct", "redirect");
    panel().performButton()->click();
    ASSERT_TRUE(panel().statusText().contains("Moved to redirect")) << panel().statusText().toStdString();
    panel().setSaveId("redirect-kept", "the redirected state, saved after the transition");
    panel().saveButton()->click();
    ASSERT_TRUE(panel().statusText().startsWith("Saved")) << panel().statusText().toStdString();
    const json before = window_->programmable().structures()[0];
    ASSERT_EQ(before["transitions"].size(), history + 1);  // the performed transition; saving moves nothing

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = QDir(dir.path()).filePath(QStringLiteral("programmable.resonant"));
    ASSERT_TRUE(window_->saveProjectToFile(path).ok());
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/programmable/waveguide-router.resonant")).ok());
    EXPECT_EQ(window_->programmable().structures()[0]["currentConfiguration"], "direct");
    ASSERT_TRUE(window_->openProjectFile(path).ok());
    const json after = window_->programmable().structures()[0];
    EXPECT_EQ(after, before);
    EXPECT_EQ(after["currentConfiguration"], "redirect-kept");
    EXPECT_TRUE(panel().configurationChoices().contains("redirect-kept"));
    bool dynamic = false;
    for (const json& t : after["transitions"])
        dynamic = dynamic || (t["to"] == "redirect" && t["fidelity"] == "dynamic");
    EXPECT_TRUE(dynamic);
}
