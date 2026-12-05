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
//
// Demo J through Demo Studio as a recording on the frame clock (REQ-CHAT-20261128-092): its steps, camera choreography,
// visualization transitions, synchronized numerical results, comparison, screenshots, video and reproduction manifest,
// all read from the run's own records (the frame clock), never from the wall clock.
#include "DemoController.h"
#include "MainWindow.h"
#include "VisualizationWorkspace.h"

#include "demo/Demo.h"
#include "demo/Narration.h"
#include "demo/Recording.h"
#include "render/CameraPath.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <set>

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
    // REQ-CHAT-20261128-091: the focus in numbers (Scene 5) - the target's peak above its mean; the lens against its reference
    // geometry cell by cell (Scene 6); a geometry parameter changed (Scene 8): thinner axis rods, a weaker gradient, less gain.
    EXPECT_GT(lens.value("targetMeanEnergyDensity", 0.0), 0.0);
    EXPECT_GE(lens.value("peakEnergyDensity", 0.0), lens.value("targetMeanEnergyDensity", 0.0));
    const nlohmann::json difference = stepResult("difference");
    EXPECT_EQ(difference.value("dataset", std::string()), "metamaterial/lens-minus-uniform/energy-difference");
    EXPECT_GT(difference.value("targetMeanDifference", 0.0), 0.0);
    EXPECT_GT(difference.value("targetMeanRatio", 0.0), 1.5);
    const nlohmann::json shallow = stepResult("geometry");
    EXPECT_DOUBLE_EQ(shallow["values"].value("rmax", 0.0), 0.0025);
    EXPECT_LT(shallow.value("gain", 0.0), 0.8 * lens.value("gain", 0.0));

    // The visualization workspace holds what the scenes showed: the plane's fields, the reference's, and the
    // three-dimensional statistics of both configurations.
    const auto ids = window_->visualization().registry().ids();
    const auto has = [&](const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    for (const char* id : {"metamaterial/lens/pressure", "metamaterial/lens/energy", "metamaterial/lens/intensity", "metamaterial/lens/flow", "metamaterial/lens/material",
                           "metamaterial/lens/propagation", "metamaterial/lens/gain", "metamaterial/lens/tracers", "metamaterial/uniform/energy",
                           "metamaterial/lens-high/energy", "metamaterial/lens-shallow/energy", "metamaterial/lens-minus-uniform/energy-difference", "wave/engineered/exposure", "wave/engineered/peak", "wave/reference/peak",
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

namespace {

nlohmann::json readJson(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return nlohmann::json::parse(f.readAll().toStdString(), nullptr, false);
}

constexpr double kDegree = 3.14159265358979323846 / 180.0;

// A pose as the run records it (degrees) and as the camera holds it (radians).
render::CameraPose poseOf(const nlohmann::json& j)
{
    render::CameraPose p;
    p.yaw = j.at("yaw").get<double>() * kDegree;
    p.pitch = j.at("pitch").get<double>() * kDegree;
    p.distance = j.at("distance").get<double>();
    p.target = Vec3(j.at("target")[0].get<double>(), j.at("target")[1].get<double>(), j.at("target")[2].get<double>());
    return p;
}

// Whether two poses agree (angles to 1e-6 degree, distance and target to 1e-9 relative).
::testing::AssertionResult samePose(const render::CameraPose& a, const render::CameraPose& b)
{
    const double turn = std::remainder(a.yaw - b.yaw, 2.0 * 3.14159265358979323846);
    if (std::abs(turn) > 1e-6 * kDegree || std::abs(a.pitch - b.pitch) > 1e-6 * kDegree ||
        std::abs(a.distance - b.distance) > 1e-9 * std::max(1.0, b.distance) || !a.target.isApprox(b.target, 1e-9))
        return ::testing::AssertionFailure() << "yaw " << a.yaw / kDegree << " / " << b.yaw / kDegree << ", pitch " << a.pitch / kDegree << " / "
                                             << b.pitch / kDegree << ", distance " << a.distance << " / " << b.distance << ", target "
                                             << a.target.transpose() << " / " << b.target.transpose();
    return ::testing::AssertionSuccess();
}

// The value a verification entry read, looked up again in the step's own result.
std::optional<double> valueAt(const nlohmann::json& result, const std::string& pointer)
{
    const nlohmann::json::json_pointer at(pointer);
    if (!result.contains(at) || !result.at(at).is_number())
        return std::nullopt;
    return result.at(at).get<double>();
}

}  // namespace

// REQ-CHAT-20261128-092 (Prompt 31, section 13.5): Demo J run through Demo Studio as a recording on the frame
// clock, so every check below follows from the run's own clock and records, never from the wall clock:
// - every presentation step done, each in the picture at least once, in the sequence's order;
// - the camera choreography: each camera step's pose exactly; each animated segment's camera on its eased path,
//   frame by frame, at the same fraction of the segment as the simulated time it shows, ending at its pose;
// - the visualization transitions: the picture changes where a step changes what is shown;
// - the numerical results synchronized: every verification's value is the step result it read, the comparison's
//   ratios are those of the focusing runs, the file holds the step's numbers, and the simulated time shown
//   advances with the frames at the segment's stated tempo;
// - comparison mode: both slabs in two and three dimensions, side by side, compared and written;
// - the screenshots: every capture written, the size it says, listed in the manifest, each scene its own picture;
// - the video, assembled from the frames and checked (when this machine has ffmpeg);
// - the reproduction manifest: the sequence, profile and project by their SHA-256, the clock, the camera
//   keyframes, the visualization settings, the solvers, the timing and every export by its digest.
TEST_F(EnergyFocusingDemo, DemoJThroughDemoStudioRecordsItsStepsCameraResultsComparisonScreenshotsVideoAndManifest)
{
    // The segments are played 25 times faster instead of the suite's 500, so each one spans several frames and the
    // camera's path and the simulated time can be followed frame by frame. The window reads it when it opens.
    struct Tempo {
        QByteArray before = qgetenv("RESONANT_WAVE_PLAYBACK_SCALE");
        Tempo() { qputenv("RESONANT_WAVE_PLAYBACK_SCALE", "25"); }
        ~Tempo() { qputenv("RESONANT_WAVE_PLAYBACK_SCALE", before); }
    };
    {
        const Tempo tempo;
        TearDown();
        window_ = std::make_unique<MainWindow>();
    }
    window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
    window_->resize(960, 600);  // small frames: quick to draw and save
    window_->show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
    DemoController& demos = window_->demos();
    demos.setOutputDirectory(out_.path());
    // Nothing is spoken or played through the machine's loudspeakers; the video has the frames only.
    resonant::demo::VoiceTools tools = demos.voiceTools();
    tools.voiceCommand.clear();
    tools.voiceEngine.clear();
    tools.player.clear();
    demos.setVoiceTools(tools);
    demos.setVoice(false);
    const double fps = 10.0;
    demos.setFrameRate(fps);
    demos.setClock(RecordingClock::Frames);
    demos.setPacing(DemoController::Pacing::None);
    const bool encoder = !tools.encoder.empty();
    demos.setVideo(encoder);
    spy_ = std::make_unique<QSignalSpy>(&demos, &DemoController::runFinished);
    ASSERT_EQ(finish(demos.startProfile(QStringLiteral("demo-j-energy-focusing-metamaterial"), false)), QStringLiteral("completed"))
        << demos.lastRun().message;
    const QString folder = QFileInfo(demos.manifestPath()).absolutePath();
    const nlohmann::json manifest = readJson(demos.manifestPath());
    const nlohmann::json index = readJson(folder + QStringLiteral("/frames/frames.json"));
    ASSERT_TRUE(manifest.is_object() && index.is_object());
    const nlohmann::json& frames = index["frames"];
    const DemoRun& run = demos.lastRun();
    const auto sequenceFile = QStringLiteral(RESONANT_SOURCE_DIR "/demos/sequences/demo-j-energy-focusing-metamaterial.json");
    const nlohmann::json sequence = readJson(sequenceFile);
    const nlohmann::json& steps = sequence["steps"];
    std::map<std::string, std::vector<std::size_t>> ofStep;
    for (std::size_t k = 0; k < frames.size(); ++k)
        ofStep[frames[k]["step"].get<std::string>()].push_back(k);
    std::map<std::string, std::size_t> position;  // a step's place in the sequence
    for (std::size_t i = 0; i < steps.size(); ++i)
        position[steps[i]["id"].get<std::string>()] = i;

    // --- Every presentation step: done, in the picture, in order; frame k at k / fps on the run's clock.
    ASSERT_EQ(run.steps.size(), steps.size());
    for (std::size_t i = 0; i < steps.size(); ++i) {
        EXPECT_EQ(run.steps[i].id, steps[i]["id"].get<std::string>()) << i;
        EXPECT_EQ(run.steps[i].outcome, StepOutcome::Done) << run.steps[i].id << ": " << run.steps[i].message;
        EXPECT_FALSE(manifest["steps"][i]["operations"].empty()) << run.steps[i].id;
        EXPECT_GE(ofStep[run.steps[i].id].size(), 1u) << run.steps[i].id << " is in no frame";
        if (i > 0 && !ofStep[run.steps[i].id].empty() && !ofStep[run.steps[i - 1].id].empty()) {
            EXPECT_GT(ofStep[run.steps[i].id].front(), ofStep[run.steps[i - 1].id].front()) << run.steps[i].id;
        }
    }
    for (std::size_t k = 0; k < frames.size(); ++k) {
        ASSERT_EQ(frames[k]["seconds"].get<double>(), static_cast<double>(k) / fps) << k;
        ASSERT_TRUE(frames[k].contains("camera") && frames[k].contains("sha256")) << k;
    }
    EXPECT_EQ(index["fps"].get<double>(), fps);

    // --- Camera choreography.
    const auto lastFrame = [&](const std::string& id) -> const nlohmann::json& { return frames[ofStep.at(id).back()]; };
    int cameraSteps = 0, segments = 0, eased = 0;
    for (const auto& st : steps) {
        const std::string id = st["id"].get<std::string>();
        const nlohmann::json& p = st["params"];
        if (st["action"] == "camera") {
            // A camera step sets its pose exactly: in the picture, and in the run's keyframes (the latest keyframe
            // at or before the step: the profile's initial view may already have set the first step's pose).
            ++cameraSteps;
            EXPECT_TRUE(samePose(poseOf(lastFrame(id)["camera"]), poseOf(p))) << id;
            const nlohmann::json* inEffect = nullptr;
            for (const auto& k : manifest["reproduction"]["camera"])
                if (position.at(k["step"].get<std::string>()) <= position.at(id))
                    inEffect = &k;
            ASSERT_NE(inEffect, nullptr) << id;
            EXPECT_TRUE(samePose(poseOf((*inEffect)["camera"]), poseOf(p))) << id << ": " << manifest["reproduction"]["camera"].dump();
        }
        if (st["action"] != "animate" || !p.contains("camera"))
            continue;
        const render::CameraPose target = poseOf(p["camera"]);
        EXPECT_TRUE(samePose(poseOf(lastFrame(id)["camera"]), target)) << id << " does not end at its pose";
        if (p["op"] != "play")
            continue;
        // An animated segment: frame by frame the camera is on the eased path from where the segment began to
        // its pose, at the fraction of the segment the frame's simulated time shows - the picture, the camera and
        // the simulated time move together, at the tempo the step states.
        ++segments;
        const nlohmann::json result = stepResult(id);
        const double from = result.at("simulatedFromS").get<double>(), to = result.at("simulatedToS").get<double>();
        const double perFrame = result.at("tempo").get<double>() / (fps * result.at("playbackSeconds").get<double>());
        const std::vector<std::size_t>& own = ofStep.at(id);
        ASSERT_GT(own.front(), 0u);
        const render::CameraPose start = poseOf(frames[own.front() - 1]["camera"]);
        ASSERT_GE(own.size(), 3u) << id << ": a segment of several frames";
        for (std::size_t n = 0; n < own.size(); ++n) {
            const nlohmann::json& f = frames[own[n]];
            const double s = std::min(1.0, static_cast<double>(n + 1) * perFrame);
            if (to > from) {
                ASSERT_TRUE(f.contains("simulationSeconds")) << id << " frame " << own[n];
                EXPECT_NEAR(f["simulationSeconds"].get<double>(), from + (to - from) * s, 1e-9 * std::max(1e-3, to)) << id << " frame " << n;
            }
            EXPECT_TRUE(samePose(poseOf(f["camera"]), render::blend(start, target, render::smootherStep(s)))) << id << " frame " << n << ", s = " << s;
            eased += s > 0.0 && s < 1.0;
        }
    }
    EXPECT_EQ(cameraSteps, 5);
    EXPECT_EQ(segments, 5);
    EXPECT_GE(eased, 10);  // the camera seen between its poses, not only at them
    std::printf("[   NOTE   ] %zu frames at %g per second; %d of them inside an animated segment's eased camera path\n", frames.size(), fps, eased);

    // --- Visualization transitions: where a step changes what is shown, the picture changes.
    const auto picture = [&](const std::string& id) { return lastFrame(id)["sha256"].get<std::string>(); };
    for (const auto& [before, after] : std::vector<std::pair<std::string, std::string>>{{"incoming", "cut"},
                                                                                        {"through", "close-up"},
                                                                                        {"wavefront-surfaces", "surfaces-view"},
                                                                                        {"wavefronts", "wavefront-lines"},
                                                                                        {"flow", "tracers"},
                                                                                        {"lens-energy", "uniform-energy"},
                                                                                        {"uniform-energy", "difference-map"},
                                                                                        {"high-energy", "geometry-energy"},
                                                                                        {"compare-3d-hold", "exposure-3d"},
                                                                                        {"focusing", "plane"}})
        EXPECT_NE(picture(before), picture(after)) << before << " -> " << after;
    bool presented = false, sideBySide = false;
    for (const auto& v : manifest["reproduction"]["visualization"]) {
        presented = presented || (v["step"] == "present" && v["settings"]["mode"] == "cinematic");
        sideBySide = sideBySide || (v["step"] == "compare-3d" && v["settings"]["layout"] == "side-by-side");
    }
    EXPECT_TRUE(presented && sideBySide) << manifest["reproduction"]["visualization"].dump();
    EXPECT_EQ(stepResult("wavefront-surfaces").value("layer", std::string()), "wavefront-surfaces");
    EXPECT_EQ(stepResult("flow").value("layer", std::string()), "flow");

    // --- Synchronized numerical results.
    ASSERT_EQ(run.verification.size(), 12u);  // six steps of the sequence, six criteria of the profile
    int profileCriteria = 0;
    for (const auto& v : run.verification) {
        EXPECT_TRUE(v.value("passed", false)) << v.dump();
        profileCriteria += v.value("profile", false);
        const nlohmann::json& c = v["criterion"];
        const auto again = valueAt(stepResult(c["step"].get<std::string>()), c["pointer"].get<std::string>());
        ASSERT_TRUE(again && v.contains("value")) << v.dump();
        EXPECT_EQ(v["value"].get<double>(), *again) << v.dump();
    }
    EXPECT_EQ(profileCriteria, 6);
    const nlohmann::json lens = stepResult("lens-field"), uniform = stepResult("uniform-field"), compare = stepResult("compare");
    EXPECT_EQ(compare["engineeredGain"].get<double>(), lens["gain"].get<double>());
    EXPECT_EQ(compare["referenceGain"].get<double>(), uniform["gain"].get<double>());
    EXPECT_DOUBLE_EQ(compare["gainRatio"].get<double>(), lens["gain"].get<double>() / uniform["gain"].get<double>());
    EXPECT_EQ(compare["balanceResidual"].get<double>(), std::max(lens["balanceResidual"].get<double>(), uniform["balanceResidual"].get<double>()));

    // --- Comparison mode: the graded lens against the uniform slab, in the plane and in three dimensions.
    EXPECT_EQ(compare["engineered"], "lens");
    EXPECT_EQ(compare["reference"], "uniform");
    ASSERT_TRUE(compare["threeDimensional"].is_object()) << compare.dump();
    EXPECT_GT(compare["gainRatio"].get<double>(), 1.5);
    const nlohmann::json written = readJson(folder + QStringLiteral("/efm-1-comparison.json"));
    ASSERT_TRUE(written.is_object());
    for (const char* key : {"gainRatio", "concentrationRatio", "engineeredGain", "referenceGain", "balanceResidual", "threeDimensional"})
        EXPECT_EQ(written["comparison"][key], compare[key]) << key;
    EXPECT_EQ(written["runs"]["lens"]["gain"], lens["gain"]);
    EXPECT_EQ(written["runs"]["uniform"]["gain"], uniform["gain"]);
    EXPECT_EQ(stepResult("compare-3d").value("layout", std::string()), "side-by-side");
    EXPECT_EQ(stepResult("exposure-3d").value("layout", std::string()), "side-by-side");
    EXPECT_NE(picture("compare-3d"), picture("focusing"));  // both runs side by side, not the single view

    // --- Screenshots: every capture written at the size it states, listed, and each scene its own picture.
    std::set<std::string> captures, pictures;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        if (steps[i]["action"] != "capture")
            continue;
        const nlohmann::json& r = run.steps[i].result;
        const QString file = QDir(folder).absoluteFilePath(QString::fromStdString(r.value("file", std::string())));
        const QImage image(file);
        ASSERT_FALSE(image.isNull()) << r.dump();
        EXPECT_EQ(image.width(), r["width"].get<int>());
        EXPECT_EQ(image.height(), r["height"].get<int>());
        captures.insert(r["file"].get<std::string>());
        pictures.insert(resonant::demo::sha256OfFile(file.toStdString()));
    }
    EXPECT_EQ(captures.size(), 17u);
    EXPECT_EQ(pictures.size(), captures.size());
    const std::set<std::string> listed(run.screenshots.begin(), run.screenshots.end());
    EXPECT_EQ(listed, captures);

    // --- The video: assembled from the frames and checked, or said why not.
    const nlohmann::json& video = manifest["video"];
    if (encoder) {
        ASSERT_EQ(video.value("status", std::string()), "written") << video.dump();
        const QString file = demos.videoPath();
        ASSERT_TRUE(QFileInfo::exists(file)) << video.dump();
        EXPECT_EQ(video["sha256"].get<std::string>(), resonant::demo::sha256OfFile(file.toStdString()));
        EXPECT_EQ(video["bytes"].get<qint64>(), QFileInfo(file).size());
        if (video["validated"].value("ok", false)) {
            EXPECT_NEAR(video["validated"]["seconds"].get<double>(), static_cast<double>(frames.size()) / fps, 0.5) << video.dump();
        } else {
            EXPECT_NE(video["validated"].dump().find("ffprobe"), std::string::npos) << video.dump();  // checked when ffprobe is there
        }
    } else {
        std::printf("[   NOTE   ] no ffmpeg on this machine: the video is not assembled, as the manifest says\n");
        EXPECT_EQ(video.value("status", std::string()), "not-assembled") << video.dump();
    }

    // --- The reproduction manifest: what the run depends on, by digest, and what it made.
    EXPECT_EQ(manifest["status"], "completed");
    EXPECT_EQ(manifest["profile"], "demo-j-energy-focusing-metamaterial");
    const nlohmann::json& r = manifest["reproduction"];
    EXPECT_EQ(r["clock"]["name"], "frames");
    // The sequence and the profile by the digest of their canonical form, read again from the files in the source tree.
    auto sequenceRead = sequenceFromJson(sequence);
    auto profileRead = profileFromJson(readJson(QStringLiteral(RESONANT_SOURCE_DIR "/demos/profiles/demo-j-energy-focusing-metamaterial.json")));
    ASSERT_TRUE(sequenceRead && profileRead);
    EXPECT_EQ(r["configuration"]["sequence"]["sha256"].get<std::string>(), resonant::demo::sha256OfText(toJson(sequenceRead.value()).dump()));
    EXPECT_EQ(r["configuration"]["profile"]["sha256"].get<std::string>(), resonant::demo::sha256OfText(toJson(profileRead.value()).dump()));
    const std::string project = resonant::demo::sha256OfFile(RESONANT_SOURCE_DIR "/examples/metamaterials/f-energy-focusing-lens.resonant");
    EXPECT_EQ(manifest["project"]["sha256"].get<std::string>(), project);
    bool projectRead = false;
    for (const auto& d : r["datasets"])
        projectRead = projectRead || (d["role"] == "project" && d["sha256"] == project);
    EXPECT_TRUE(projectRead) << r["datasets"].dump();
    std::set<std::string> domains;
    for (const auto& s : r["solvers"])
        domains.insert(s.value("domain", std::string()));
    EXPECT_FALSE(domains.empty()) << r["solvers"].dump();
    EXPECT_EQ(r["timing"]["frames"].get<std::size_t>(), frames.size());
    EXPECT_DOUBLE_EQ(r["timing"]["seconds"].get<double>(), static_cast<double>(frames.size() - 1) / fps);
    EXPECT_FALSE(r["commandLine"].get<std::string>().empty());
    EXPECT_FALSE(r["nondeterminism"].empty());
    ASSERT_EQ(run.exports.size(), 2u);
    for (const RunExport& e : run.exports)
        EXPECT_EQ(e.sha256, resonant::demo::sha256OfFile(QDir(folder).absoluteFilePath(QString::fromStdString(e.file)).toStdString())) << e.file;
}
