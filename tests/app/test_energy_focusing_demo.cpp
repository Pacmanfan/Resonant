// Demonstration J, the Energy-Focusing Metamaterial, in the real main window (REQ-CHAT-20261128-049, RES-META-033,
// RES-META-034): it runs from a clean state to completion on EFM-1, every step done and every numerical criterion met;
// its captions state their provenance and, like its narration, carry no number; the focusing experiments' datasets and
// the wave experiment's three-dimensional statistics are in the visualization workspace, where wavefronts, streamlines,
// tracers, density maps, volumes and isosurfaces show them; the comparison and the three-dimensional report are in the
// run folder with their SHA-256; a step on a structure the project lacks, a comparison without its runs and a technique
// that does not fit its data fail.
//
// The three-dimensional runs use the documented hooks of the wave experiment (RESONANT_WAVE_EXPERIMENT_SCALE,
// RESONANT_WAVE_PLAYBACK_SCALE): an eighth of the frequency, segments played five hundred times faster. The rods are
// not resolved at that scale, so nothing here depends on the three-dimensional focusing; the full-resolution run is
// recorded as evidence. The two-dimensional experiments run at full resolution.
#include "DemoController.h"
#include "MainWindow.h"
#include "VisualizationWorkspace.h"

#include "demo/Demo.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <functional>

using namespace resonant;
using namespace resonant::demo;

namespace {

class FocusingHooks : public ::testing::Environment {
public:
    void SetUp() override
    {
        qputenv("RESONANT_WAVE_EXPERIMENT_SCALE", "0.125");
        qputenv("RESONANT_WAVE_PLAYBACK_SCALE", "500");
    }
};
const ::testing::Environment* const kHooks = ::testing::AddGlobalTestEnvironment(new FocusingHooks);

bool waitUntil(const std::function<bool()>& condition, int ms = 900000)
{
    QElapsedTimer t;
    t.start();
    while (!condition()) {
        if (t.elapsed() > ms)
            return false;
        QTest::qWait(10);
    }
    return true;
}

bool hasDigit(const std::string& text)
{
    return std::any_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c); });
}

class EnergyFocusingDemo : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1280, 800);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        window_->demos().setOutputDirectory(out_.path());
    }
    void TearDown() override
    {
        if (window_->demos().isRunning())
            window_->demos().stop();
        waitUntil([&] { return !window_->demos().isRunning(); }, 30000);
        window_->close();
        window_.reset();
    }
    QString finish(bool started)
    {
        if (!started)
            return QStringLiteral("not started");
        if (!waitUntil([&] { return spy_->count() == 1; }))
            return QStringLiteral("timed out");
        return spy_->front().at(0).toString();
    }
    QString runSequence(const nlohmann::json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "focusing-test"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        spy_ = std::make_unique<QSignalSpy>(&window_->demos(), &DemoController::runFinished);
        return finish(window_->demos().start(s.take(), nullptr, false));
    }
    nlohmann::json stepResult(const std::string& id) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == id)
                return s.result;
        return {};
    }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
    std::unique_ptr<QSignalSpy> spy_;
};

const nlohmann::json kOpen = {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/metamaterials/f-energy-focusing-lens.resonant"}}}};

}  // namespace

TEST_F(EnergyFocusingDemo, DemoJRunsFromACleanStateAndShowsEveryStepItsRequestLists)
{
    ASSERT_NE(window_->demos().library().find("demo-j-energy-focusing-metamaterial"), nullptr) << "the profile is not in the library";
    spy_ = std::make_unique<QSignalSpy>(&window_->demos(), &DemoController::runFinished);
    ASSERT_EQ(finish(window_->demos().startProfile(QStringLiteral("demo-j-energy-focusing-metamaterial"), false)), QStringLiteral("completed"))
        << window_->demos().lastRun().message;
    const DemoRun& r = window_->demos().lastRun();
    for (const StepRun& s : r.steps) {
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
        // A caption says where its numbers come from, and neither it nor the narration states one.
        if (!s.caption.empty()) {
            EXPECT_FALSE(s.provenance.empty()) << s.id;
            EXPECT_FALSE(hasDigit(s.caption)) << s.id << ": " << s.caption;
        }
        EXPECT_FALSE(hasDigit(s.narration.value("text", std::string()))) << s.id;
    }
    // Every numerical criterion of the profile was checked and met.
    ASSERT_TRUE(r.verification.is_array());
    EXPECT_GE(r.verification.size(), 6u);
    for (const auto& v : r.verification)
        EXPECT_TRUE(v.value("passed", false)) << v.dump();

    // The material architecture: the cell's band structure below its first gap, the design index shown.
    EXPECT_GT(stepResult("cell")["metrics"].value("gap.directional.lower", 0.0), 5000.0);
    EXPECT_EQ(stepResult("architecture").value("curveShown", std::string()), "designIndex");
    // Focusing and the reference geometry in the plane; the power around the lens balanced.
    const nlohmann::json lens = stepResult("lens-field"), uniform = stepResult("uniform-field");
    EXPECT_GT(lens.value("gain", 0.0), 2.5);
    EXPECT_LT(uniform.value("gain", 0.0), 1.6);
    EXPECT_LT(lens.value("balanceResidual", 1.0), 1e-3);
    EXPECT_GT(lens.value("drawnInFromTheSidesShare", 0.0), 0.0);
    // The parameter change: the sweep's points, the best inside the band; the higher frequency focuses more.
    EXPECT_EQ(stepResult("sweep")["points"].size(), 4u);
    EXPECT_GT(stepResult("lens-high").value("gain", 0.0), lens.value("gain", 0.0));

    // The visualization workspace holds what the scenes showed: the plane's fields, the reference's, and the
    // three-dimensional statistics of both configurations.
    const auto ids = window_->visualization().registry().ids();
    const auto has = [&](const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    for (const char* id : {"metamaterial/lens/pressure", "metamaterial/lens/energy", "metamaterial/lens/intensity", "metamaterial/lens/flow", "metamaterial/lens/material",
                           "metamaterial/lens/propagation", "metamaterial/lens/gain", "metamaterial/lens/tracers", "metamaterial/uniform/energy",
                           "metamaterial/lens-high/energy", "wave/engineered/exposure", "wave/engineered/peak", "wave/reference/peak",
                           "wave/engineered/snapshots"})
        EXPECT_TRUE(has(id)) << id;

    // The comparison and the three-dimensional report in the run folder, with their digest in the manifest.
    int files = 0;
    for (const RunExport& e : r.exports) {
        const QString path = QDir(window_->demos().runDirectory()).absoluteFilePath(QString::fromStdString(e.file));
        ASSERT_TRUE(QFile::exists(path)) << e.file;
        EXPECT_EQ(e.sha256.size(), 64u) << e.file;
        if (e.file == "efm-1-comparison.json" || e.file == "efm-1-wave-experiment.json")
            ++files;
        if (e.file == "efm-1-comparison.json") {
            QFile f(path);
            ASSERT_TRUE(f.open(QIODevice::ReadOnly));
            const auto j = nlohmann::json::parse(f.readAll().toStdString());
            EXPECT_GT(j["comparison"].value("gainRatio", 0.0), 1.5);
            EXPECT_TRUE(j["runs"].contains("lens") && j["runs"].contains("uniform"));
            EXPECT_TRUE(j["comparison"]["threeDimensional"].is_object());
        }
    }
    EXPECT_EQ(files, 2);
}

TEST_F(EnergyFocusingDemo, AMissingStructureAComparisonWithoutItsRunsAndATechniqueThatDoesNotFitFail)
{
    const nlohmann::json missing = {{"id", "missing"}, {"action", "run"}, {"params", {{"what", "metamaterial.focus"}, {"structure", "no-such-lens"}}}};
    EXPECT_EQ(runSequence({kOpen, missing}), QStringLiteral("failed"));
    const nlohmann::json analyze = {{"id", "analyze"}, {"action", "run"}, {"params", {{"what", "structure.analyze"}, {"structure", "no-such-lens"}}}};
    EXPECT_EQ(runSequence({kOpen, analyze}), QStringLiteral("failed"));
    const nlohmann::json compare = {{"id", "compare"}, {"action", "run"}, {"params", {{"what", "metamaterial.compare"}, {"engineered", "lens"}, {"reference", "uniform"}}}};
    EXPECT_EQ(runSequence({kOpen, compare}), QStringLiteral("failed"));
    // A plane's field cannot be drawn as a volume.
    const nlohmann::json focus = {{"id", "focus"}, {"action", "run"}, {"params", {{"what", "metamaterial.focus"}, {"structure", "efm-uniform"}, {"as", "u"}}}};
    const nlohmann::json volume = {{"id", "volume"}, {"action", "layers"},
                                   {"params", {{"op", "add"}, {"layer", {{"id", "v"}, {"technique", "volume"}, {"dataset", "u/energy"}}}}}};
    const nlohmann::json planeVolume = {{"id", "volume"}, {"action", "layers"},
                                        {"params", {{"op", "add"}, {"layer", {{"id", "v"}, {"technique", "volume"}, {"dataset", "metamaterial/u/energy"}}}}}};
    EXPECT_EQ(runSequence({kOpen, focus, volume}), QStringLiteral("failed"));
    EXPECT_EQ(runSequence({kOpen, focus, planeVolume}), QStringLiteral("failed"));
    EXPECT_NE(window_->demos().lastRun().steps.back().message.find("three-dimensional"), std::string::npos)
        << window_->demos().lastRun().steps.back().message;
    // The same field as a density map is accepted.
    const nlohmann::json density = {{"id", "density"}, {"action", "layers"},
                                    {"params", {{"op", "add"}, {"layer", {{"id", "d"}, {"technique", "color-map"}, {"dataset", "metamaterial/u/energy"}}}}}};
    EXPECT_EQ(runSequence({kOpen, focus, density}), QStringLiteral("completed")) << window_->demos().lastRun().message;
}
