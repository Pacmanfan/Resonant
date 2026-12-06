// The Physical Computing Studio in the real main window (REQ-CHAT-20261128-149, RES-PHC-039):
// the catalog's example validated, kept in the project and found again; an operation run and
// drawn from its own numbers; a wave field; a refused request shows nothing; the full-wave field
// of RAPN-1 in the viewport in step with the plot (REQ-CHAT-20261128-152). The Studio's modules
// (REQ-CHAT-20261128-170): the parts of one design, their requests and editors, a programmed design
// followed from its control to its output, a laboratory study planned and a result exported.
#include "DocumentController.h"
#include "MainWindow.h"
#include "PhysicalComputingController.h"
#include "PhysicalComputingPanel.h"
#include "PlotWidget.h"

#include "coupling/ComputingRequests.h"

#include <QDockWidget>
#include <QMessageBox>
#include <QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using nlohmann::json;

namespace {

class PhysicalComputingPanelTest : public ::testing::Test {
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
    PhysicalComputingPanel& panel() { return window_->physicalComputingPanel(); }
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(PhysicalComputingPanelTest, TheExampleIsValidatedRunAndDrawnFromItsOwnNumbers)
{
    panel().loadExample();
    ASSERT_TRUE(panel().validateDesign()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().issueCount(), 0);
    EXPECT_EQ(panel().kindChoices().size(), static_cast<int>(coupling::computingRequestCatalog()["requests"].size()));
    panel().selectKind("operation");
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    // The filter's transfer view is the result's own samples.
    ASSERT_TRUE(panel().viewChoices().contains("transfer"));
    panel().selectView("transfer");
    const json& out = panel().result()["result"]["physical"]["outputs"][0];
    // Curve 0 is the empty one that carries the title and axes; the view's curves follow it.
    ASSERT_GT(panel().plot().curveCount(), 1);
    ASSERT_EQ(panel().plot().yValues(1).size(), static_cast<int>(out["transfer"].size()));
    const json& s = out["transfer"][10];
    EXPECT_DOUBLE_EQ(panel().plot().yValues(1)[10], std::abs(std::complex<double>(s[1].get<double>(), s[2].get<double>())));
    EXPECT_FALSE(panel().noteText().isEmpty());
    EXPECT_TRUE(panel().provenance().contains("designKey"));
    // A topology and a transition run from the same design.
    panel().selectKind("transition");
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().viewChoices().contains("transition"));
}

// The views a run computes are on screen (REQ-AUTO-20261206-005): they are plotted on the Run page. A run started
// while another page was in front - as a demonstration's step starts it - computed its views and showed none of them:
// Demonstrations R and T stayed on the design's JSON while their narration described the band and the error.
TEST_F(PhysicalComputingPanelTest, ARunsViewsAreOnScreen)
{
    panel().loadExample();
    ASSERT_TRUE(panel().validateDesign()) << panel().statusText().toStdString();
    panel().selectKind("operation");
    ASSERT_FALSE(panel().moduleIds().isEmpty());
    ASSERT_TRUE(panel().selectModule(panel().moduleIds().front()));  // another page in front
    EXPECT_FALSE(panel().plot().isVisibleTo(&panel()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().plot().isVisibleTo(&panel()));
    EXPECT_GT(panel().plot().curveCount(), 1);
    // A view chosen (a demonstration's "show" step) is brought to the front with its page.
    ASSERT_TRUE(panel().selectModule(panel().moduleIds().front()));
    panel().selectView("transfer");
    EXPECT_TRUE(panel().plot().isVisibleTo(&panel()));
}

TEST_F(PhysicalComputingPanelTest, ADesignIsKeptInTheProjectAndARefusedRequestShowsNothing)
{
    panel().loadExample();
    ASSERT_TRUE(panel().saveDesign()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().storedCount(), 1);
    EXPECT_EQ(window_->physicalComputing().designs().size(), 1u);
    panel().setDesignText("{}");
    panel().selectStored("example-two-resonator-filter");
    EXPECT_TRUE(panel().designText().contains("example-two-resonator-filter"));
    // A nonlinear operation on a linear configuration is refused; nothing is drawn.
    panel().setRequestText(QString::fromStdString(json{{"kind", "characterize"}, {"configuration", "coupled"}}.dump()));
    EXPECT_FALSE(panel().runRequest());
    EXPECT_TRUE(panel().viewChoices().isEmpty());
    EXPECT_EQ(panel().plot().curveCount(), 0);
    EXPECT_FALSE(panel().statusText().isEmpty());
}

TEST_F(PhysicalComputingPanelTest, AFullWaveFieldIsShownInTheViewportInStepWithThePlot)
{
    // RAPN-1's own geometry in the full-wave solver (REQ-CHAT-20261128-152): a coarse, short run.
    const QString path = QStringLiteral(RESONANT_SOURCE_DIR "/examples/computing/rapn-1.resonant");
    ASSERT_TRUE(window_->openProjectFile(path).ok());
    int fields = 0;
    bool lastEmpty = true;
    QObject::connect(&window_->physicalComputing(), &PhysicalComputingController::fieldChanged, window_.get(),
                     [&](const resonant::render::ComplexFieldGrid& g, const resonant::render::FieldDisplay&) {
                         ++fields;
                         lastEmpty = g.empty();
                     });
    panel().selectStored("rapn-1");
    panel().setRequestText(QString::fromStdString(
        json{{"kind", "full-wave"}, {"configuration", "A"}, {"cellSize", 3e-3}, {"duration", 0.01}, {"frames", 6}, {"frameStride", 2}}.dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().fieldPlanes(), (QStringList{"mouths", "necks"}));
    EXPECT_EQ(panel().fieldFrameCount(), 6);
    ASSERT_GE(fields, 1);
    EXPECT_FALSE(lastEmpty);
    // The plot's marker is the time of the frame in the viewport.
    ASSERT_TRUE(panel().viewChoices().contains("cavity-h2"));
    panel().selectView("cavity-h2");
    panel().showFieldFrame(3);
    const double t = panel().result()["result"]["frames"]["times"][3].get<double>();
    EXPECT_DOUBLE_EQ(panel().fieldTime(), t);
    ASSERT_EQ(panel().plot().markers().size(), 1);
    EXPECT_DOUBLE_EQ(panel().plot().markers()[0], 1e3 * t);
    // Played, the frames advance; another plane, or none.
    EXPECT_TRUE(panel().selectFieldPlane("necks"));
    EXPECT_FALSE(panel().selectFieldPlane("nowhere"));
    const int before = fields;
    panel().playField(true);
    QTest::qWait(400);
    panel().playField(false);
    EXPECT_GT(fields, before + 1);
    // A run that is not a full-wave one clears the field.
    panel().setRequestText(QString::fromStdString(json{{"kind", "topology"}, {"configuration", "A"}}.dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().fieldFrameCount(), 0);
    EXPECT_TRUE(lastEmpty);
}

TEST_F(PhysicalComputingPanelTest, PapnOnesRecordedFullWaveShowsItsPistonsInStepWithTheField)
{
    // PAPN-1's own geometry in the full-wave solver (REQ-CHAT-20261130-008), read from the recorded run
    // that Demonstration T uses without a CUDA device: it must belong to the example's design as it is
    // now, and it shows each piston's displacement with the frame in the viewport marked.
    const QString path = QStringLiteral(RESONANT_SOURCE_DIR "/examples/computing/papn-1.resonant");
    ASSERT_TRUE(window_->openProjectFile(path).ok());
    panel().selectStored("papn-1");
    panel().setRequestText(QString::fromStdString(json{{"kind", "full-wave"},
                                                       {"configuration", "open"},
                                                       {"recorded", "data/papn-1-full-wave-open.json"},
                                                       {"useRecorded", true}}
                                                      .dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    const json& run = panel().result()["result"];
    EXPECT_NE(run["computedIn"].get<std::string>().find("a recorded run"), std::string::npos);
    EXPECT_EQ(panel().fieldPlanes(), (QStringList{"mouths", "necks"}));
    EXPECT_EQ(panel().fieldFrameCount(), 300);
    for (const char* view : {"piston-p1", "piston-p2", "cavity-c2"})
        EXPECT_TRUE(panel().viewChoices().contains(QString::fromLatin1(view))) << view;
    panel().selectView("piston-p1");
    EXPECT_GE(panel().plot().curveCount(), 1);
    panel().showFieldFrame(150);
    const double t = run["frames"]["times"][150].get<double>();
    ASSERT_EQ(panel().plot().markers().size(), 1);
    EXPECT_DOUBLE_EQ(panel().plot().markers()[0], 1e3 * t);
    // Each piston's ledger closes: the work on it is its kinetic and spring energy and what its damper took.
    for (const json& p : run["pistons"])
        EXPECT_LT(std::abs(p["ledger"]["residual"].get<double>()), 1e-9 * std::max(1e-30, std::abs(p["ledger"]["work"].get<double>())))
            << p["coupling"];
}

// The field's colour scale is the field's, not the source's (REQ-AUTO-20261206-005). On the plane through the mouths
// the point source's own cells reach several times the pressure anywhere else; with the largest |p| at the top of the
// scale, Demonstration R's waves were drawn nearly white. The top is the 99.9th percentile of |p| over the frames.
TEST_F(PhysicalComputingPanelTest, TheFieldsColourScaleIsNotSetByTheSourcesCells)
{
    EXPECT_DOUBLE_EQ(PhysicalComputingController::fieldScale({std::vector<float>(2000, 1.0f), {100.0f, -100.0f}}), 1.0);
    EXPECT_DOUBLE_EQ(PhysicalComputingController::fieldScale({std::vector<float>(5000, 0.0f), {0.5f}}), 0.5);  // nearly all zero
    EXPECT_DOUBLE_EQ(PhysicalComputingController::fieldScale({std::vector<float>(10, 0.0f)}), 1.0);

    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/computing/rapn-1.resonant")).ok());
    panel().selectStored("rapn-1");
    panel().setRequestText(QString::fromStdString(
        json{{"kind", "full-wave"}, {"configuration", "A"}, {"recorded", "data/rapn-1-full-wave-A.json"}, {"useRecorded", true}}.dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    ASSERT_TRUE(panel().selectFieldPlane("mouths"));
    std::vector<float> magnitudes;
    double scale = 0.0;
    QObject::connect(&window_->physicalComputing(), &PhysicalComputingController::fieldChanged, window_.get(),
                     [&](const resonant::render::ComplexFieldGrid& g, const resonant::render::FieldDisplay& d) {
                         for (int i = 0; i < g.nu * g.nv; ++i)
                             magnitudes.push_back(std::abs(g.samples[i].real()));
                         scale = d.scale;
                     });
    for (int f = 0; f < panel().fieldFrameCount(); ++f)
        panel().showFieldFrame(f);
    ASSERT_FALSE(magnitudes.empty());
    const float largest = *std::max_element(magnitudes.begin(), magnitudes.end());
    const auto above = std::count_if(magnitudes.begin(), magnitudes.end(), [&](float m) { return m > scale; });
    EXPECT_LT(scale, 0.5 * largest);  // the source's cells saturate
    EXPECT_LE(above, static_cast<std::ptrdiff_t>(magnitudes.size() / 1000 + 1));
    EXPECT_DOUBLE_EQ(window_->physicalComputing().fieldScale(), scale);
}

// In a recording on the frame clock the field plays with the recorded frames, not with the wall clock
// (REQ-AUTO-20261206-007, RES-DEMO-019): a frame takes 70-230 ms to draw and save, and the field's real-time timer
// ran it two to seven times too fast and unevenly in Demonstrations R and T's videos.
TEST_F(PhysicalComputingPanelTest, InARecordingTheFieldPlaysWithTheFrames)
{
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/computing/rapn-1.resonant")).ok());
    panel().selectStored("rapn-1");
    panel().setRequestText(QString::fromStdString(
        json{{"kind", "full-wave"}, {"configuration", "A"}, {"recorded", "data/rapn-1-full-wave-A.json"}, {"useRecorded", true}}.dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    PhysicalComputingController& field = window_->physicalComputing();
    ASSERT_GT(field.frameCount(), 40);
    field.setFrameLocked(true);
    panel().showFieldFrame(0);
    panel().playField(true);
    QTest::qWait(300);  // the wall clock does not move it
    EXPECT_EQ(field.frame(), 0);
    field.advancePlayback(1.0);  // one second of video: 15 field frames
    EXPECT_EQ(field.frame(), 15);
    field.advancePlayback(1.0 / 30.0);  // half a field frame, owed
    EXPECT_EQ(field.frame(), 15);
    field.advancePlayback(1.0 / 30.0);
    EXPECT_EQ(field.frame(), 16);
    panel().playField(false);
    field.advancePlayback(1.0);  // stopped: nothing to advance
    EXPECT_EQ(field.frame(), 16);
    // Unlocked, the timer plays it again.
    field.setFrameLocked(false);
    panel().playField(true);
    QTest::qWait(400);
    panel().playField(false);
    EXPECT_GT(field.frame(), 16);
}

TEST_F(PhysicalComputingPanelTest, EveryShippedRecordedRunBelongsToItsExampleAsItIsNow)
{
    // The recorded full-wave runs the demonstrations fall back on without a CUDA device (RES-PHC-050):
    // each must still be accepted for its example's design and configuration as they are now, so a
    // change to an example or to the full-wave model that invalidates one fails here, not in front of
    // an audience (REQ-CHAT-20261130-008).
    struct Recorded {
        const char *project, *design, *configuration, *file;
    };
    for (const Recorded& r : {Recorded{"rapn-1.resonant", "rapn-1", "A", "data/rapn-1-full-wave-A.json"},
                              Recorded{"rapn-1.resonant", "rapn-1", "C", "data/rapn-1-full-wave-C.json"},
                              Recorded{"papn-1.resonant", "papn-1", "open", "data/papn-1-full-wave-open.json"},
                              Recorded{"papn-1.resonant", "papn-1", "short", "data/papn-1-full-wave-short.json"}}) {
        ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/computing/") + QString::fromLatin1(r.project)).ok())
            << r.project;
        panel().selectStored(QString::fromLatin1(r.design));
        panel().setRequestText(QString::fromStdString(
            json{{"kind", "full-wave"}, {"configuration", r.configuration}, {"recorded", r.file}, {"useRecorded", true}}.dump()));
        ASSERT_TRUE(panel().runRequest()) << r.file << ": " << panel().statusText().toStdString();
        EXPECT_EQ(panel().result()["result"]["recordedFrom"], r.file);
        EXPECT_GT(panel().fieldFrameCount(), 0) << r.file;
    }
}

TEST_F(PhysicalComputingPanelTest, TheModulesShowTheDesignsPartsPrepareTheirRequestsAndOpenTheEditors)
{
    panel().loadExample();
    ASSERT_EQ(panel().moduleIds().size(), 11);
    // A: the task's representations and operations, read from the design.
    ASSERT_TRUE(panel().selectModule("task"));
    bool select = false;
    for (int r = 0; r < panel().moduleRowCount(); ++r)
        select = select || (panel().moduleCell(r, 1) == "select" && panel().moduleCell(r, 2) == "frequency-selective-filter");
    EXPECT_TRUE(select);
    // D: the encodings edited as the design's part; applied, the whole design is validated.
    ASSERT_TRUE(panel().selectModule("encoding"));
    json part = json::parse(panel().sectionText().toStdString());
    ASSERT_EQ(part["encodings"][0]["id"], "amp-ab");
    part["encodings"][0]["parameters"]["carrierFrequency"] = 110.0;
    panel().setSectionText(QString::fromStdString(part.dump()));
    ASSERT_TRUE(panel().applySection()) << panel().statusText().toStdString();
    EXPECT_EQ(json::parse(panel().designText().toStdString())["encodings"][0]["parameters"]["carrierFrequency"], 110.0);
    // Another module's section is refused, and the design is left as it was.
    panel().setSectionText(QString::fromStdString(json{{"devices", json::array()}}.dump()));
    EXPECT_FALSE(panel().applySection());
    EXPECT_FALSE(json::parse(panel().designText().toStdString())["devices"].empty());
    // G: the digital reference, prepared for this design and run; its stage and view.
    ASSERT_TRUE(panel().selectModule("reference"));
    ASSERT_TRUE(panel().moduleKinds().contains("reference"));
    ASSERT_TRUE(panel().prepareRequest("reference"));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().viewChoices().contains("reference"));
    EXPECT_TRUE(panel().stageChoices().contains("reference"));
    ASSERT_TRUE(panel().selectStage("reference"));
    EXPECT_GT(panel().plot().curveCount(), 1);
    EXPECT_EQ(panel().result()["result"]["record"]["computation"], "digital");
    // D: the encoding's waveform; the run history keeps both runs with their provenance.
    ASSERT_TRUE(panel().prepareRequest("encode"));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().viewChoices().contains("waveforms"));
    EXPECT_EQ(panel().historyCount(), 2);
    EXPECT_TRUE(panel().provenance().contains("designKey"));
    // K: the result exported as JSON and CSV.
    const QString exported = panel().exportResult("json");
    ASSERT_FALSE(exported.isEmpty()) << panel().statusText().toStdString();
    EXPECT_EQ(json::parse(exported.toStdString())["format"], "resonant.physical-computing-export");
    EXPECT_TRUE(panel().exportResult("csv").contains("view,curve,x,y"));
    // B: the existing editors of the application are opened, not copied.
    ASSERT_TRUE(panel().selectModule("architecture"));
    EXPECT_TRUE(panel().editorChoices().contains("programmable-structures"));
    auto* programmable = window_->findChild<QDockWidget*>("programmableDock");
    ASSERT_NE(programmable, nullptr);
    programmable->hide();
    ASSERT_TRUE(panel().openEditor("programmable-structures"));
    EXPECT_TRUE(programmable->isVisible());
    EXPECT_FALSE(panel().openEditor("no-such-editor"));
}

TEST_F(PhysicalComputingPanelTest, AProgrammedDesignIsFollowedFromItsControlToItsOutputAndSentToTheLaboratory)
{
    // The example project keeps the field-programmable materials and a design whose resonator stands on shunted strips.
    const QString path = QStringLiteral(RESONANT_SOURCE_DIR "/examples/computing/programmable-resonator.resonant");
    ASSERT_TRUE(window_->openProjectFile(path).ok());
    ASSERT_GE(panel().storedCount(), 1);
    panel().selectStored("programmable-resonator");
    ASSERT_TRUE(panel().validateDesign()) << panel().statusText().toStdString();
    // C: the programmable element and each configuration's material state.
    ASSERT_TRUE(panel().selectModule("material"));
    int states = 0;
    for (int r = 0; r < panel().moduleRowCount(); ++r)
        states += panel().moduleCell(r, 0) == "material state";
    EXPECT_GE(states, 4);
    ASSERT_TRUE(panel().prepareRequest("program"));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    for (const char* stage : {"material", "constitutive"})
        EXPECT_TRUE(panel().stageChoices().contains(stage)) << stage;
    ASSERT_TRUE(panel().selectStage("constitutive"));
    const json& cell = panel().result()["result"]["elements"][0]["chain"][0];
    ASSERT_GT(panel().plot().curveCount(), 1);
    EXPECT_DOUBLE_EQ(panel().plot().yValues(1)[0], 1e-9 * cell["strip"]["modulus"][0].get<double>());
    // E: an operation on the programmed device reports its material state, and is followed stage by stage.
    panel().setRequestText(QString::fromStdString(
        json{{"kind", "operation"}, {"operation", "tuned-filter"}, {"configuration", "t-open"}, {"output", "x"}}.dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().result()["result"]["materialState"]["configuration"], "t-open");
    const QStringList stages = panel().stageChoices();
    ASSERT_TRUE(stages.contains("material") && stages.contains("network") && stages.contains("error")) << stages.join(",").toStdString();
    EXPECT_LT(stages.indexOf("material"), stages.indexOf("network"));
    // I: two configurations compared on the transfer of the same device: the open shunt resonates higher.
    auto peak = [&](const char* configuration) {
        panel().setRequestText(QString::fromStdString(
            json{{"kind", "transfer"}, {"configuration", configuration}, {"from", 500.0}, {"to", 2000.0}, {"points", 601}}.dump()));
        EXPECT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
        const json& t = panel().result()["result"];
        double best = 0.0, at = 0.0;
        for (size_t k = 0; k < t["frequenciesHz"].size(); ++k) {
            const double m = std::hypot(t["real"][k].get<double>(), t["imaginary"][k].get<double>());
            if (m > best) {
                best = m;
                at = t["frequenciesHz"][k].get<double>();
            }
        }
        return at;
    };
    EXPECT_GT(peak("t-open"), peak("t-short"));
    // J: a laboratory study planned for a stored configuration; nothing is measured by planning it.
    ASSERT_TRUE(panel().selectModule("validation"));
    ASSERT_TRUE(panel().selectAction("experiment"));
    json spec = json::parse(panel().actionText().toStdString());
    EXPECT_EQ(spec["designId"], "programmable-resonator");
    spec["configuration"] = "coupled";
    spec["excitation"] = "drive";
    spec["readout"] = "displacements";
    panel().setActionText(QString::fromStdString(spec.dump()));
    ASSERT_TRUE(panel().runAction()) << panel().statusText().toStdString();
    EXPECT_EQ(panel().actionResult()["study"]["models"][0]["kind"], "physical-computing-design");
    EXPECT_TRUE(panel().statusText().contains("nothing is measured"));
}


// Demonstration R narrates the reference study's answer over a comparison (REQ-AUTO-20261206-009): it was narrated over
// an empty plot. RAPN-1's cancellation on its three configurations: each configuration's error against the operation's
// tolerance, every one far above it, as R's narration says. The tolerance is drawn as the dashed line its view
// describes ("against the operation's tolerance (dashed)"): the plot drew every dashed curve as points.
TEST_F(PhysicalComputingPanelTest, AComparisonShowsEachConfigurationsErrorAgainstTheDashedTolerance)
{
    const QString path = QStringLiteral(RESONANT_SOURCE_DIR "/examples/computing/rapn-1.resonant");
    ASSERT_TRUE(window_->openProjectFile(path).ok());
    panel().selectStored("rapn-1");
    panel().setRequestText(QString::fromStdString(
        json{{"kind", "compare"}, {"operation", "cancel"}, {"configurations", {"A", "B", "C"}}, {"inputs", {{"a", {0.5}}, {"b", {0.5}}}}, {"output", "p2"}}.dump()));
    ASSERT_TRUE(panel().runRequest()) << panel().statusText().toStdString();
    ASSERT_TRUE(panel().viewChoices().contains("precision"));
    panel().selectView("precision");
    QCoreApplication::processEvents();
    const PlotWidget& plot = panel().plot();
    int metric = -1, tolerance = -1;
    for (int i = 0; i < plot.curveCount(); ++i) {
        if (plot.curveLabel(i) == QStringLiteral("metric"))
            metric = i;
        if (plot.curveLabel(i) == QStringLiteral("tolerance"))
            tolerance = i;
    }
    ASSERT_GE(metric, 0);
    ASSERT_GE(tolerance, 0);
    EXPECT_EQ(plot.curveStyle(metric), PlotWidget::CurveStyle::Points);
    EXPECT_EQ(plot.curveStyle(tolerance), PlotWidget::CurveStyle::Dashed);
    ASSERT_EQ(plot.yValues(metric).size(), 3);
    ASSERT_EQ(plot.yValues(tolerance).size(), 3);
    for (int k = 0; k < 3; ++k) {
        EXPECT_DOUBLE_EQ(plot.yValues(tolerance)[k], 0.05);  // the operation's absolute-error tolerance
        EXPECT_GT(plot.yValues(metric)[k], 10.0 * 0.05) << "configuration " << k;
    }
    // Drawn as a line: the tolerance's three equal values fill much of one row of the picture with its colour. Drawn
    // as points they fill a few pixels around each.
    PlotWidget* widget = panel().findChild<PlotWidget*>(QStringLiteral("plot"));
    ASSERT_NE(widget, nullptr);
    ASSERT_TRUE(widget->isVisibleTo(&panel()));
    const QImage image = widget->grab().toImage();
    const QColor colour = plot.curveColor(tolerance);
    int best = 0;
    for (int y = 0; y < image.height(); ++y) {
        int row = 0;
        for (int x = 0; x < image.width(); ++x) {
            const QColor p = image.pixelColor(x, y);
            row += std::abs(p.red() - colour.red()) + std::abs(p.green() - colour.green()) + std::abs(p.blue() - colour.blue()) < 90;
        }
        best = std::max(best, row);
    }
    EXPECT_GT(best, image.width() / 4) << "the tolerance's row holds " << best << " of " << image.width() << " pixels";
}

// The legend covers no value (REQ-AUTO-20261206-009): in R's comparison, configuration B's error, at the top of the range,
// lay under the legend in the top right corner. At the size of R's plot (about 490 x 300) the legend goes to a corner
// that holds no value; when every corner holds one, the range is raised at the top below the legend's band. A plot too
// short for that band keeps its range (the panel's smallest plot is 120 px high).
TEST_F(PhysicalComputingPanelTest, ThePlotsLegendCoversNoValue)
{
    const auto plotted = [](int height, QVector<double> x, QVector<double> y) {
        auto plot = std::make_unique<PlotWidget>();
        plot->resize(490, height);
        plot->setCurve({}, {}, QStringLiteral("The precision metric against the tolerance"), QStringLiteral("configuration (#)"), QStringLiteral("metric"));
        plot->addCurve(std::move(x), std::move(y), QStringLiteral("metric"), QColor(31, 119, 180), PlotWidget::CurveStyle::Points);
        plot->addCurve({1.0, 2.0, 3.0}, {0.05, 0.05, 0.05}, QStringLiteral("tolerance"), QColor(214, 39, 40), PlotWidget::CurveStyle::Dashed);
        (void)plot->grab();  // paints it
        return plot;
    };
    EXPECT_EQ(plotted(300, {1.0, 2.0, 3.0}, {0.73, 1.0, 0.73})->legendCoveredSamples(), 0);
    // A value in every corner: the range is raised at the top.
    const auto corners = plotted(300, {1.0, 1.0, 2.0, 3.0, 3.0}, {0.0, 1.0, 1.0, 0.0, 1.0});
    EXPECT_EQ(corners->legendCoveredSamples(), 0);
    // Too short for the band: the range is kept and the legend covers what it must.
    EXPECT_GT(plotted(100, {1.0, 1.0, 2.0, 3.0, 3.0}, {0.0, 1.0, 1.0, 0.0, 1.0})->legendCoveredSamples(), 0);
}
