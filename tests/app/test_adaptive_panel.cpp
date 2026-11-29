// The Adaptive Systems panel in the real main window (RES-ADS-028, RES-ADS-029): a study
// from the kind's example, run; the views its result supports, drawn from its numbers; one
// time for every time-based view; a study kept in the project and found again after saving
// and reopening; a study that cannot run shows nothing.
#include "AdaptiveController.h"
#include "AdaptivePanel.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "PlotWidget.h"

#include <QDir>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

using namespace resonant;
using nlohmann::json;

namespace {

class AdaptivePanelTest : public ::testing::Test {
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
    AdaptivePanel& panel() { return window_->adaptivePanel(); }
    void runExample(const char* kind)
    {
        panel().selectKind(QString::fromLatin1(kind));
        panel().exampleButton()->click();
        panel().runButton()->click();
        QTest::qWait(10);
    }
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(AdaptivePanelTest, AStudyFromTheExampleIsRunAndDrawnFromItsOwnNumbers)
{
    // Every kind of the catalog is offered.
    const QStringList kinds = panel().kindChoices();
    for (const char* kind : {"nonlinear-transient", "nonlinear-frequency-sweep", "stability", "coupled-resonators", "resonance-tracking", "closed-loop",
                             "adaptive-resonator", "adaptive-harvester"})
        EXPECT_TRUE(kinds.contains(QString::fromLatin1(kind))) << kind;

    runExample("nonlinear-frequency-sweep");
    ASSERT_TRUE(panel().statusText().contains("computed")) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().statusText().contains("no measurement"));
    ASSERT_TRUE(panel().viewChoices().contains("response"));
    panel().selectView("response");
    const json& r = panel().result();
    // An empty first curve carries the title; then the linear prediction, two sweeps and the branch in three runs.
    EXPECT_EQ(panel().plot().curveCount(), 1 + 1 + 2 + 3);
    EXPECT_EQ(panel().plot().title(), QString("Amplitude over frequency"));
    // The sweep up is the result's own curve.
    const std::vector<double> up = r.at("curves").at("up").at("amplitude").get<std::vector<double>>();
    const QVector<double>& drawn = panel().plot().yValues(2);
    ASSERT_EQ(static_cast<size_t>(drawn.size()), up.size());
    for (size_t i = 0; i < up.size(); ++i)
        ASSERT_DOUBLE_EQ(drawn[static_cast<qsizetype>(i)], up[i]);
    // The two saddle-nodes are the markers, and the unstable part is said to be drawn as points.
    EXPECT_EQ(panel().plot().markers().size(), 2);
    EXPECT_TRUE(panel().noteText().contains("drawn as points"));
    // A view without a time axis has no time to read.
    EXPECT_EQ(panel().valueRows(), 0);
    // The summary repeats the result's limitations.
    EXPECT_TRUE(panel().summary().contains("Limitations"));
}

TEST_F(AdaptivePanelTest, TimeBasedViewsShareOneTime)
{
    runExample("adaptive-resonator");
    ASSERT_TRUE(panel().statusText().contains("computed")) << panel().statusText().toStdString();
    for (const char* view : {"frequencies", "tuning", "power", "energy"})
        EXPECT_TRUE(panel().viewChoices().contains(QString::fromLatin1(view))) << view;
    const json& r = panel().result();
    const std::vector<double> t = r.at("series").at("time").get<std::vector<double>>(), net = r.at("series").at("netEnergy").get<std::vector<double>>();
    // One time: every time-based signal is read at it, whichever view is plotted.
    panel().selectView("frequencies");
    panel().setTime(t[30]);
    EXPECT_NEAR(panel().time(), t[30], 1e-12);
    EXPECT_GT(panel().valueRows(), 6);
    EXPECT_EQ(panel().valueOf("energy/net"), QString::number(net[30], 'g', 6));
    EXPECT_FALSE(panel().valueOf("tuning/actuator state").isEmpty());
    // The plotted view carries the cursor after its own markers (the adjustments).
    EXPECT_EQ(static_cast<size_t>(panel().plot().markers().size()), r.at("events").size() + 1);
    EXPECT_DOUBLE_EQ(panel().plot().markers().back(), t[30]);
    panel().selectView("energy");
    EXPECT_DOUBLE_EQ(panel().plot().markers().back(), t[30]);
    EXPECT_EQ(panel().valueOf("energy/net"), QString::number(net[30], 'g', 6));
    // The verdict of the comparison with the fixed plant is in the summary.
    EXPECT_TRUE(panel().summary().contains("Metrics"));
}

TEST_F(AdaptivePanelTest, AStudyIsKeptInTheProjectAndAFailedRunShowsNothing)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    EXPECT_EQ(panel().storedCount(), 0);
    panel().selectKind("stability");
    panel().exampleButton()->click();
    panel().saveButton()->click();
    ASSERT_EQ(panel().storedCount(), 1) << panel().statusText().toStdString();
    EXPECT_TRUE(json::parse(panel().studyText().toStdString()).value("id", std::string()) == "stability");
    // A second study of the same kind gets its own id.
    json second = json::parse(panel().studyText().toStdString());
    second.erase("id");
    second["name"] = "Another";
    panel().setStudyText(QString::fromStdString(second.dump()));
    panel().saveButton()->click();
    EXPECT_EQ(panel().storedCount(), 2);
    // Saving a study is one undoable step of the project.
    window_->controller().undo();
    QTest::qWait(10);
    EXPECT_EQ(panel().storedCount(), 1);
    window_->controller().redo();
    QTest::qWait(10);
    EXPECT_EQ(panel().storedCount(), 2);
    // Saved with the project and found again.
    const QString path = QDir(dir.path()).filePath("adaptive.resonant");
    ASSERT_TRUE(window_->saveProjectToFile(path).ok());
    ASSERT_TRUE(window_->openProjectFile(path).ok());
    QTest::qWait(20);
    EXPECT_EQ(panel().storedCount(), 2);
    panel().selectStored("stability");
    panel().runButton()->click();
    EXPECT_TRUE(panel().viewChoices().contains("equilibria"));
    panel().deleteButton()->click();
    EXPECT_EQ(panel().storedCount(), 1);

    // A study that cannot run: the message, and no view left over from the run before.
    panel().setStudyText("{\"kind\": \"nonlinear-transient\", \"model\": {\"type\": \"duffing\", \"mass\": -1}}");
    panel().runButton()->click();
    EXPECT_TRUE(panel().statusText().startsWith("Not run")) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().viewChoices().isEmpty());
    EXPECT_EQ(panel().plot().curveCount(), 0);
    EXPECT_EQ(panel().valueRows(), 0);
    panel().setStudyText("not json");
    panel().runButton()->click();
    EXPECT_TRUE(panel().statusText().contains("not a JSON object"));
    panel().saveButton()->click();
    EXPECT_TRUE(panel().statusText().contains("not saved"));
}
