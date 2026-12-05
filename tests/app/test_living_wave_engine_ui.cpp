// The Living Wave Engine in the real main window (RES-LWE-005..012): the
// experiment's configurations are calculated as background jobs and their
// recorded time steps shown in the viewport; playback is ordered, restartable
// and independent of its speed; a demonstration segment moves the camera
// deterministically; a changed parameter makes the results stale while the
// last valid ones stay; the modes and quantities change the display only; the
// demonstration runs from the interface and records its report and captures.
// The playback line states the true rate and a recording runs on the video's
// clock; calculations run in the background and a demonstration awaits only
// what it needs; a repeated calculation of the same configuration is taken
// from the session's cache and says so (RES-LWE-007, -011, -014).
//
// The suite runs the experiment at an eighth of its frequency and plays the
// demonstration's segments five hundred times faster (the documented hooks
// RESONANT_WAVE_EXPERIMENT_SCALE and RESONANT_WAVE_PLAYBACK_SCALE): the same
// code paths with a few thousandths of the solver's work. One window and one
// calculation serve the cases that only look at results; every case brings
// the window into the state it needs, so the cases can run in any order or
// alone. The full-resolution run is recorded as evidence, not repeated here.
#include "DemoController.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "ViewportWidget.h"
#include "WaveAnimationController.h"
#include "WaveAnimationPanel.h"
#include "render/CameraPath.h"

#include <QAction>
#include <QDir>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QMenu>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <functional>

using namespace resonant;

namespace {

class WaveHooks : public ::testing::Environment {
public:
    void SetUp() override
    {
        qputenv("RESONANT_WAVE_EXPERIMENT_SCALE", "0.125");
        qputenv("RESONANT_WAVE_PLAYBACK_SCALE", "500");
    }
};
const ::testing::Environment* const kHooks = ::testing::AddGlobalTestEnvironment(new WaveHooks);

bool waitUntil(const std::function<bool()>& condition, int ms = 300000)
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

// How many pixels of a region are bright and nearly grey (the overlay's text).
int inkPixels(const QImage& image, const QRect& region)
{
    int count = 0;
    for (int y = region.top(); y <= region.bottom() && y < image.height(); ++y)
        for (int x = region.left(); x <= region.right() && x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            if (c.red() > 200 && c.green() > 205 && c.blue() > 210)
                ++count;
        }
    return count;
}

double difference(const QImage& a, const QImage& b)
{
    if (a.size() != b.size())
        return 1e9;
    double sum = 0.0;
    for (int y = 0; y < a.height(); y += 3)
        for (int x = 0; x < a.width(); x += 3) {
            const QColor p = a.pixelColor(x, y), q = b.pixelColor(x, y);
            sum += std::abs(p.red() - q.red()) + std::abs(p.green() - q.green()) + std::abs(p.blue() - q.blue());
        }
    return sum;
}

class LivingWaveEngineUi : public ::testing::Test {
protected:
    static void SetUpTestSuite()
    {
        out_ = std::make_unique<QTemporaryDir>();
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1280, 800);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        window_->demos().setOutputDirectory(out_->path());
    }
    static void TearDownTestSuite()
    {
        if (!window_)
            return;
        quiet();
        window_->close();
        window_.reset();
        out_.reset();
    }
    void SetUp() override
    {
        ASSERT_TRUE(window_);
        quiet();
        // The presentation as a new window has it.
        WaveAnimationController& w = wave();
        w.setActive(false);
        w.setFrameLocked(false);
        w.setSegmentTimeScale(500.0);
        w.setFrequencyScale(0.125);
        w.setChoreography(true);
        w.setMode(WaveAnimationController::Mode::Cinematic);
        w.setQuantity(WaveAnimationController::Quantity::InstantaneousPressure);
        w.setLayout(WaveAnimationController::Layout::Single);
        w.setFieldVisible(true);
        w.setCutAway(false);
        w.setCrossSection(false);
        w.setMaterialOpacity(0.35);
        w.setInspectionVisible(false);
        w.setSpeed(1.0);
        w.setCacheEnabled(true);
    }
    // Nothing running: no demonstration, no calculation.
    static void quiet()
    {
        if (window_->demos().isRunning())
            window_->demos().stop();
        waitUntil([&] { return !window_->demos().isRunning(); }, 60000);
        wave().cancel();
        waitUntil([&] { return !wave().isPreparing(); }, 60000);
    }
    static WaveAnimationController& wave() { return window_->waveAnimation(); }
    static ViewportWidget& viewport() { return window_->viewport(); }
    static QString outputPath() { return out_->path(); }
    void open()
    {
        const QString path = QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/living_wave_engine/lwe-1.resonant"));
        ASSERT_TRUE(window_->openProjectFile(path).ok());
        ASSERT_TRUE(wave().hasExperiment()) << wave().experimentProblem().toStdString();
    }
    // The unmodified reference study with current results: calculated once, kept for the cases that follow.
    void calculate()
    {
        const bool study = wave().hasExperiment() && wave().experiment()->id == "LWE-1" && !window_->controller().isModified();
        if (study && wave().isCurrent())
            return;
        open();
        QSignalSpy finished(&wave(), &WaveAnimationController::preparationFinished);
        ASSERT_TRUE(wave().prepare()) << wave().statusText().toStdString();
        ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; })) << wave().statusText().toStdString();
        ASSERT_TRUE(finished.front().at(0).toBool()) << wave().statusText().toStdString();
        ASSERT_TRUE(wave().isCurrent());
    }
    static std::unique_ptr<QTemporaryDir> out_;
    static std::unique_ptr<MainWindow> window_;
};
std::unique_ptr<QTemporaryDir> LivingWaveEngineUi::out_;
std::unique_ptr<MainWindow> LivingWaveEngineUi::window_;

}  // namespace

TEST(CameraPath, PosesBlendTheShortWayAndPathsRestAtTheirKeys)
{
    using namespace resonant::render;
    EXPECT_DOUBLE_EQ(smootherStep(0.0), 0.0);
    EXPECT_DOUBLE_EQ(smootherStep(1.0), 1.0);
    EXPECT_DOUBLE_EQ(smootherStep(0.5), 0.5);
    EXPECT_LT(smootherStep(0.1), 0.01);  // slow away from a key: the camera comes to rest
    EXPECT_GT(smootherStep(0.9), 0.99);
    for (double s = 0.0; s < 1.0; s += 0.05)
        EXPECT_LE(smootherStep(s), smootherStep(s + 0.05));

    const CameraPose a{Vec3(0.0, 0.0, 0.0), 1.0, 3.0, 0.1};
    const CameraPose b{Vec3(2.0, 0.0, 0.0), 4.0, -3.0, 0.5};
    const CameraPose half = blend(a, b, 0.5);
    EXPECT_DOUBLE_EQ(half.target.x(), 1.0);
    EXPECT_DOUBLE_EQ(half.distance, 2.0);                       // geometric: a uniform zoom
    EXPECT_NEAR(half.yaw, 3.0 + 0.5 * (2.0 * 3.14159265358979323846 - 6.0), 1e-12);  // through pi, not back through zero
    EXPECT_DOUBLE_EQ(half.pitch, 0.3);
    EXPECT_DOUBLE_EQ(blend(a, b, -1.0).distance, 1.0);
    EXPECT_DOUBLE_EQ(blend(a, b, 2.0).distance, 4.0);

    CameraPath path;
    EXPECT_TRUE(path.empty());
    path.add(4.0, b);
    path.add(0.0, a);
    path.add(2.0, a);  // a hold: the same pose again
    ASSERT_EQ(path.keys().size(), 3u);
    EXPECT_DOUBLE_EQ(path.start(), 0.0);
    EXPECT_DOUBLE_EQ(path.end(), 4.0);
    EXPECT_DOUBLE_EQ(path.at(-1.0).distance, 1.0);
    EXPECT_DOUBLE_EQ(path.at(1.0).distance, 1.0);  // held
    EXPECT_DOUBLE_EQ(path.at(3.0).distance, 2.0);
    EXPECT_DOUBLE_EQ(path.at(9.0).distance, 4.0);
    // The same parameter gives the same camera, every time.
    EXPECT_DOUBLE_EQ(path.at(2.7).yaw, path.at(2.7).yaw);
    Camera camera;
    path.at(4.0).applyTo(camera);
    EXPECT_DOUBLE_EQ(CameraPose::of(camera).distance, 4.0);
    EXPECT_DOUBLE_EQ(camera.target.x(), 2.0);
}

TEST_F(LivingWaveEngineUi, TheExperimentIsLaunchedFromTheInterfaceAndAProjectWithoutOneSaysSo)
{
    // The launch entry sits next to Demo Studio in its menu, by name and with its subtitle.
    auto* action = window_->findChild<QAction*>(QStringLiteral("actionLivingWaveEngine"));
    ASSERT_TRUE(action);
    EXPECT_TRUE(action->text().contains(QStringLiteral("LIVING WAVE ENGINE")));
    EXPECT_EQ(action->toolTip(), QStringLiteral("Watch energy move through an engineered material."));
    bool inMenu = false;
    for (QObject* owner : action->associatedObjects())
        inMenu = inMenu || qobject_cast<QMenu*>(owner) != nullptr;
    EXPECT_TRUE(inMenu);
    auto* dock = window_->findChild<QDockWidget*>(QStringLiteral("waveAnimationDock"));
    ASSERT_TRUE(dock);
    EXPECT_EQ(dock->widget(), &window_->waveAnimationPanel());

    // A new project has no experiment: nothing can be calculated or shown, and the panel says why.
    window_->controller().newProject();
    EXPECT_FALSE(wave().hasExperiment());
    EXPECT_FALSE(wave().prepare());
    EXPECT_TRUE(wave().statusText().contains(QStringLiteral("no wave experiment")));
    EXPECT_FALSE(wave().hasResults());
    open();
    EXPECT_EQ(wave().entries().size(), 2u);
    EXPECT_FALSE(wave().isCurrent());
    EXPECT_TRUE(wave().planText().contains(QStringLiteral("cells")));
    EXPECT_TRUE(window_->waveAnimationPanel().metricsText().contains(QStringLiteral("not calculated")));
}

TEST_F(LivingWaveEngineUi, BothConfigurationsAreCalculatedShownPlayedAndCompared)
{
    calculate();
    const auto& entries = wave().entries();
    const int reference = wave().slotOf("reference"), engineered = wave().slotOf("engineered");
    ASSERT_GE(reference, 0);
    ASSERT_GE(engineered, 0);
    const auto referenceResult = entries[static_cast<size_t>(reference)].result;
    const auto engineeredResult = entries[static_cast<size_t>(engineered)].result;
    ASSERT_TRUE(referenceResult && engineeredResult);
    EXPECT_EQ(fdtd::comparability(*referenceResult, *engineeredResult), "");
    EXPECT_TRUE(entries[static_cast<size_t>(engineered)].metrics.valid);
    EXPECT_DOUBLE_EQ(entries[static_cast<size_t>(engineered)].frequencyHz, 5000.0);  // the suite's scale, recorded with the run
    EXPECT_FALSE(entries[static_cast<size_t>(engineered)].events.empty());
    ASSERT_TRUE(wave().eventTime("target-peak").has_value());
    EXPECT_GT(*wave().eventTime("target-peak"), *wave().eventTime("arrival:lwe-probe-entry"));
    EXPECT_FALSE(wave().eventTime("no-such-event").has_value());
    // The project was not touched by the calculation: the reference sphere is still hidden in the scene.
    EXPECT_FALSE(window_->controller().isModified());

    // --- shown: the scene steps aside, the field and the material are drawn, the overlay names what is seen ---
    wave().setFrameLocked(true);  // the clock moves only when the test says so
    render::VolumeLayer& volume = viewport().renderer().volume(0);
    const QImage scene = viewport().grabFramebuffer();
    wave().setActive(true);
    EXPECT_FALSE(viewport().sceneVisible());
    const QImage start = viewport().grabFramebuffer();
    ASSERT_TRUE(volume.hasField());
    EXPECT_EQ(volume.field().samples, engineeredResult->output.snapshots.front().data());  // the solver's own samples, not a copy
    EXPECT_EQ(volume.field().nu, engineeredResult->output.snapshotCells[0]);
    EXPECT_FALSE(viewport().renderer().volume(1).hasField());
    EXPECT_GT(difference(scene, start), 1e5);
    EXPECT_GT(inkPixels(start, QRect(0, 0, start.width() / 2, start.height() / 6)), 150);  // the title
    EXPECT_GT(viewport().lastFrameMilliseconds(), 0.0);
    const int allocations = volume.allocationCount(), uploads = volume.uploadCount();

    // --- played: in time order, one recorded instant per frame, ending on the final state ---
    wave().play();
    EXPECT_TRUE(wave().isPlaying());
    double previousTime = -1.0;
    int previousIndex = -1, frames = 0;
    QImage middle;
    while (wave().isPlaying() && frames < 1000) {
        wave().advance(0.5);
        EXPECT_GT(wave().simulationTime(), previousTime);
        EXPECT_GE(wave().snapshotIndex(engineered), previousIndex);
        // The frame shown is the latest recorded instant not after the clock.
        const auto& times = engineeredResult->output.snapshotTimes;
        const int index = wave().snapshotIndex(engineered);
        EXPECT_LE(times[static_cast<size_t>(index)], wave().simulationTime() + 1e-12);
        if (index + 1 < static_cast<int>(times.size()))
            EXPECT_GT(times[static_cast<size_t>(index + 1)], wave().simulationTime());
        EXPECT_EQ(volume.field().samples, engineeredResult->output.snapshots[static_cast<size_t>(index)].data());
        previousTime = wave().simulationTime();
        previousIndex = index;
        ++frames;
        if (frames == 20)
            middle = viewport().grabFramebuffer();
    }
    EXPECT_NEAR(frames, 40, 1);  // twenty seconds of playback at speed 1, half a second per frame
    EXPECT_DOUBLE_EQ(wave().simulationTime(), wave().duration());
    EXPECT_EQ(wave().snapshotIndex(engineered), wave().snapshotCount() - 1);
    EXPECT_GT(difference(start, middle), 1e5);  // the field moved
    viewport().grabFramebuffer();
    EXPECT_EQ(volume.allocationCount(), allocations);  // new time steps re-use the texture
    EXPECT_GT(volume.uploadCount(), uploads);

    // --- speed is a display choice; restart and stepping go to recorded instants ---
    wave().restart();
    EXPECT_DOUBLE_EQ(wave().simulationTime(), 0.0);
    wave().setSpeed(4.0);
    wave().play();
    wave().advance(0.5);
    EXPECT_NEAR(wave().simulationTime(), 4.0 * 0.5 * wave().nominalRate(), 1e-15);
    wave().pause();
    EXPECT_EQ(entries[static_cast<size_t>(engineered)].result, engineeredResult);
    wave().setSpeed(1.0);
    wave().step(+1);
    const int at = wave().snapshotIndex(engineered);
    EXPECT_DOUBLE_EQ(wave().simulationTime(), engineeredResult->output.snapshotTimes[static_cast<size_t>(at)]);
    wave().step(-1);
    EXPECT_EQ(wave().snapshotIndex(engineered), at - 1);
    wave().step(-100000);
    EXPECT_EQ(wave().snapshotIndex(engineered), 0);

    // --- the inspection point reads the shown time step and the run's statistics ---
    wave().setSimulationTime(*wave().eventTime("target-peak"));
    wave().setInspectionPoint(wave().targetPosition());
    wave().setInspectionVisible(true);
    const auto inspected = wave().inspectedPressure(engineered);
    ASSERT_TRUE(inspected.has_value());
    const auto peak = wave().inspectedPeak(engineered);
    ASSERT_TRUE(peak.has_value());
    EXPECT_LE(std::abs(*inspected), *peak * 1.02);  // the display sample's cell is up to one cell from the point's
    EXPECT_NEAR(*peak, entries[static_cast<size_t>(engineered)].metrics.targetPeak, 0.35 * *peak);  // the centre cell against the region's maximum
    wave().setInspectionPoint(Vec3(10.0, 0.0, 0.0));
    EXPECT_FALSE(wave().inspectedPressure(engineered).has_value());
    wave().setInspectionVisible(false);

    // --- modes and quantities change the picture, never a result ---
    const nlohmann::json before = wave().report()["configurations"];
    const QImage cinematic = viewport().grabFramebuffer();
    wave().setMode(WaveAnimationController::Mode::Engineering);
    const QImage engineering = viewport().grabFramebuffer();
    wave().setMode(WaveAnimationController::Mode::Analytical);
    EXPECT_TRUE(wave().crossSection());
    const QImage analytical = viewport().grabFramebuffer();
    EXPECT_GT(difference(cinematic, engineering), 1e5);
    EXPECT_GT(difference(engineering, analytical), 1e5);
    EXPECT_GT(inkPixels(analytical, QRect(0, analytical.height() / 8, analytical.width() / 2, analytical.height() / 2)), 400);  // the measured table
    wave().setQuantity(WaveAnimationController::Quantity::PeakPressure);
    EXPECT_EQ(volume.field().samples, engineeredResult->output.peakMap.data());
    EXPECT_EQ(volume.field().nu, engineeredResult->plan.nx);  // at the simulation's resolution
    EXPECT_EQ(wave().report()["display"]["quantity"], "peak pressure (largest |p| of the run)");
    wave().setQuantity(WaveAnimationController::Quantity::Exposure);
    EXPECT_EQ(volume.field().samples, engineeredResult->output.exposure.data());
    EXPECT_EQ(wave().report()["display"]["colourScaleUnit"], "Pa^2 s");
    wave().setQuantity(WaveAnimationController::Quantity::InstantaneousPressure);
    EXPECT_EQ(wave().report()["display"]["colourScaleUnit"], "Pa");
    wave().setMode(WaveAnimationController::Mode::Cinematic);
    EXPECT_EQ(wave().report()["configurations"], before);

    // --- the material alone, more or less opaque, and cut open ---
    wave().setFieldVisible(false);
    const QImage material = viewport().grabFramebuffer();
    wave().setMaterialOpacity(0.0);
    const QImage nothing = viewport().grabFramebuffer();
    EXPECT_GT(difference(material, nothing), 1e4);
    wave().setMaterialOpacity(0.8);
    wave().setCutAway(true);
    EXPECT_GT(difference(material, viewport().grabFramebuffer()), 1e4);
    wave().setCutAway(false);
    wave().setFieldVisible(true);
    wave().setMaterialOpacity(0.35);

    // --- both side by side, at the same instant and on one colour scale ---
    wave().setLayout(WaveAnimationController::Layout::SideBySide);
    viewport().grabFramebuffer();
    ASSERT_TRUE(viewport().renderer().volume(1).hasField());
    const int shown = wave().snapshotIndex(engineered);
    EXPECT_EQ(wave().snapshotIndex(reference), shown);
    EXPECT_EQ(viewport().renderer().volume(0).field().samples, referenceResult->output.snapshots[static_cast<size_t>(shown)].data());
    EXPECT_EQ(viewport().renderer().volume(1).field().samples, engineeredResult->output.snapshots[static_cast<size_t>(shown)].data());
    EXPECT_DOUBLE_EQ(viewport().renderer().volume(0).display().scale, viewport().renderer().volume(1).display().scale);
    // The engineered configuration stays at its true place; the reference is set beside it.
    EXPECT_NEAR((viewport().renderer().volume(1).field().origin - engineeredResult->snapshotFrame().origin).norm(), 0.0, 1e-12);
    EXPECT_GT((viewport().renderer().volume(0).field().origin - referenceResult->snapshotFrame().origin).norm(), 0.07);
    const nlohmann::json report = wave().report();
    EXPECT_TRUE(report["comparison"]["comparable"].get<bool>());
    EXPECT_TRUE(report["comparison"].contains("ratios"));
    EXPECT_EQ(report["provenance"], "computed");
    EXPECT_DOUBLE_EQ(report["frequencyScale"].get<double>(), 0.125);
    EXPECT_EQ(report["display"]["temporalInterpolation"], "none: every frame is one recorded snapshot");
    EXPECT_GT(report["configurations"][0]["performance"]["solverSeconds"].get<double>(), 0.0);
    EXPECT_TRUE(window_->waveAnimationPanel().metricsText().contains(QStringLiteral("peak pressure")));

    // --- leaving the presentation gives the viewport back as it was ---
    wave().setActive(false);
    EXPECT_TRUE(viewport().sceneVisible());
    EXPECT_FALSE(volume.hasField());
    EXPECT_LT(difference(scene, viewport().grabFramebuffer()), 1e3);
}

TEST_F(LivingWaveEngineUi, ASegmentMovesTheCameraTheSameWayEveryTimeAndCanBeSwitchedOff)
{
    calculate();
    wave().setFrameLocked(true);
    wave().setSegmentTimeScale(1.0);
    wave().setActive(true);
    const render::CameraPose home{Vec3(0.0, 0.0, 0.0), 0.3, -1.0, 0.4};
    const render::CameraPose goal{Vec3(0.03, 0.0, 0.0), 0.12, -1.9, 0.2};
    const double t0 = 0.2 * wave().duration(), t1 = 0.6 * wave().duration();
    const auto run = [&](std::vector<render::CameraPose>& poses, std::vector<double>& times) {
        home.applyTo(viewport().camera());
        QSignalSpy finished(&wave(), &WaveAnimationController::segmentFinished);
        wave().playSegment({2.0, t0, t1, goal});
        EXPECT_TRUE(wave().segmentActive());
        EXPECT_DOUBLE_EQ(wave().simulationTime(), t0);
        for (int frame = 0; frame < 4; ++frame) {
            EXPECT_EQ(finished.count(), 0);
            wave().advance(0.5);
            poses.push_back(render::CameraPose::of(viewport().camera()));
            times.push_back(wave().simulationTime());
        }
        EXPECT_EQ(finished.count(), 1);
        EXPECT_FALSE(wave().segmentActive());
    };
    std::vector<render::CameraPose> first, second;
    std::vector<double> firstTimes, secondTimes;
    run(first, firstTimes);
    run(second, secondTimes);
    ASSERT_EQ(first.size(), 4u);
    for (size_t f = 0; f < 4; ++f) {
        EXPECT_EQ(first[f].distance, second[f].distance);
        EXPECT_EQ(first[f].yaw, second[f].yaw);
        EXPECT_EQ(first[f].target, second[f].target);
        EXPECT_EQ(firstTimes[f], secondTimes[f]);
        EXPECT_NEAR(firstTimes[f], t0 + (t1 - t0) * 0.25 * static_cast<double>(f + 1), 1e-15);  // simulated time runs uniformly
    }
    EXPECT_DOUBLE_EQ(first[3].distance, goal.distance);
    EXPECT_DOUBLE_EQ(first[3].yaw, goal.yaw);
    EXPECT_NEAR(first[1].distance, std::sqrt(home.distance * goal.distance), 1e-12);  // half way, eased
    EXPECT_LT(home.distance - first[0].distance, 0.25 * (home.distance - goal.distance));  // it starts gently

    // Without choreography the simulated time still runs, the view is the user's.
    wave().setChoreography(false);
    home.applyTo(viewport().camera());
    wave().playSegment({1.0, t0, t1, goal});
    wave().advance(1.0);
    EXPECT_DOUBLE_EQ(wave().simulationTime(), t1);
    EXPECT_DOUBLE_EQ(viewport().camera().distance, home.distance);
    EXPECT_DOUBLE_EQ(viewport().camera().yaw, home.yaw);
}

TEST_F(LivingWaveEngineUi, AChangedParameterMakesTheResultsStaleAndTheLastValidOnesStay)
{
    calculate();
    const int engineered = wave().slotOf("engineered");
    const auto result = wave().entries()[static_cast<size_t>(engineered)].result;
    const double frequency = wave().sourceFrequency();
    EXPECT_DOUBLE_EQ(frequency, 40000.0);

    ASSERT_TRUE(wave().setSourceFrequency(30000.0).ok());
    ASSERT_TRUE(waitUntil([&] { return wave().entries()[static_cast<size_t>(engineered)].stale; }, 5000));
    EXPECT_FALSE(wave().isCurrent());
    EXPECT_EQ(wave().entries()[static_cast<size_t>(engineered)].result, result);  // kept, and marked
    EXPECT_TRUE(wave().statusText().contains(QStringLiteral("LAST VALID")));
    EXPECT_TRUE(window_->waveAnimationPanel().metricsText().contains(QStringLiteral("LAST VALID RESULT")));
    EXPECT_TRUE(wave().report()["configurations"][static_cast<size_t>(engineered)]["stale"].get<bool>());
    // The demonstration's own check refuses stale results.
    nlohmann::json out;
    bool waits = false;
    EXPECT_FALSE(wave().demoStep({{"op", "expect"}}, outputPath(), out, waits).ok());

    // Undo: the project is as it was calculated, and the results are current again.
    window_->controller().undo();
    ASSERT_TRUE(waitUntil([&] { return wave().isCurrent(); }, 5000));
    EXPECT_TRUE(wave().demoStep({{"op", "expect"}}, outputPath(), out, waits).ok());
    EXPECT_TRUE(out["comparable"].get<bool>());

    // Amplitude and target are parameters too; a refused value changes nothing.
    EXPECT_FALSE(wave().setSourceAmplitude(-1.0).ok());
    EXPECT_TRUE(wave().isCurrent());
    ASSERT_TRUE(wave().setTargetPosition(Vec3(0.04, 0.0, 0.0)).ok());
    ASSERT_TRUE(waitUntil([&] { return !wave().isCurrent(); }, 5000));
    EXPECT_DOUBLE_EQ(wave().targetPosition().x(), 0.04);
    // Showing or hiding the configurations' objects by hand is not a change of the experiment.
    window_->controller().undo();
    ASSERT_TRUE(waitUntil([&] { return wave().isCurrent(); }, 5000));

    // The frequency scale is part of what a result was calculated from.
    wave().setFrequencyScale(0.3);
    EXPECT_FALSE(wave().isCurrent());
    wave().setFrequencyScale(0.125);
    EXPECT_TRUE(wave().isCurrent());

    // Recalculating can be cancelled; the last valid results stay.
    ASSERT_TRUE(wave().setSourceFrequency(36000.0).ok());
    ASSERT_TRUE(waitUntil([&] { return !wave().isCurrent(); }, 5000));
    wave().setCacheEnabled(false);  // a calculation, not the session's earlier result of this configuration
    QSignalSpy finished(&wave(), &WaveAnimationController::preparationFinished);
    ASSERT_TRUE(wave().prepare());
    EXPECT_TRUE(wave().isPreparing());
    wave().cancel();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 60000));
    EXPECT_FALSE(finished.front().at(0).toBool());
    EXPECT_TRUE(wave().statusText().contains(QStringLiteral("cancelled")));
    EXPECT_EQ(wave().entries()[static_cast<size_t>(engineered)].result, result);
    wave().setCacheEnabled(true);
    window_->controller().undo();
    ASSERT_TRUE(waitUntil([&] { return wave().isCurrent(); }, 5000));
}

TEST_F(LivingWaveEngineUi, TheDemonstrationRunsFromTheInterfaceAndRecordsItsReportAndCaptures)
{
    DemoController& demos = window_->demos();
    ASSERT_TRUE(demos.library().find("demo-v-living-wave-engine")) << "the profile is not in the library";
    QSignalSpy finished(&demos, &DemoController::runFinished);
    ASSERT_TRUE(window_->startLivingWaveEngine());
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 900000));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos.lastRun().message;
    const demo::DemoRun& run = demos.lastRun();
    for (const demo::StepRun& s : run.steps)
        EXPECT_EQ(s.outcome, demo::StepOutcome::Done) << s.id << ": " << s.message;
    EXPECT_EQ(run.projectSha256.size(), 64u);
    EXPECT_TRUE(run.simulation.contains("fdtd"));
    // The calculations ran in the background: the step that started them did not wait, the steps that
    // needed them recorded where each result came from, and every segment states its true rate.
    const auto stepNamed = [&](const std::string& id) -> const demo::StepRun* {
        for (const demo::StepRun& s : run.steps)
            if (s.id == id)
                return &s;
        return nullptr;
    };
    const demo::StepRun* started = stepNamed("calculate");
    ASSERT_NE(started, nullptr);
    EXPECT_FALSE(started->result.value("waits", true));
    for (const char* id : {"ready", "all-ready"}) {
        const demo::StepRun* ready = stepNamed(id);
        ASSERT_NE(ready, nullptr) << id;
        const std::string origin = ready->result["configurations"]["engineered"].value("origin", std::string());
        EXPECT_TRUE(origin == "computed in this run" || origin == "loaded from a cached computation of the same configuration") << id << ": " << origin;
    }
    int segments = 0;
    for (const demo::StepRun& s : run.steps)
        if (s.result.contains("simulatedFromS")) {
            ++segments;
            EXPECT_GE(s.result["simulatedToS"].get<double>(), s.result["simulatedFromS"].get<double>()) << s.id << " plays backwards";
            EXPECT_TRUE(s.result.contains("playback")) << s.id;
        }
    EXPECT_GE(segments, 10);

    // The report: exported by the run, with its checksum, and holding the comparison of the two runs.
    ASSERT_EQ(run.exports.size(), 1u);
    EXPECT_EQ(run.exports.front().file, "lwe-1-report.json");
    EXPECT_EQ(run.exports.front().sha256.size(), 64u);
    const QString runFolder = QFileInfo(demos.manifestPath()).absolutePath();
    QFile file(QDir(runFolder).absoluteFilePath(QStringLiteral("lwe-1-report.json")));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const nlohmann::json report = nlohmann::json::parse(file.readAll().toStdString());
    EXPECT_EQ(report["experiment"]["id"], "LWE-1");
    ASSERT_EQ(report["configurations"].size(), 2u);
    EXPECT_TRUE(report["comparison"]["comparable"].get<bool>());
    for (const auto& c : report["configurations"]) {
        EXPECT_TRUE(c["metrics"]["valid"].get<bool>());
        EXPECT_LT(c["metrics"]["energyGrowth"].get<double>(), 1e-6);
        EXPECT_TRUE(c["metrics"]["energyGrowthEvaluated"].get<bool>());
        EXPECT_EQ(c["numerics"]["cells"], report["configurations"][0]["numerics"]["cells"]);
        EXPECT_FALSE(c["assumptions"].empty());
    }
    // The four views.
    for (const char* name : {"lwe-1-focus.png", "lwe-1-comparison.png", "lwe-1-engineering.png", "lwe-1-analytical.png"}) {
        const QImage image(QDir(runFolder).absoluteFilePath(QString::fromLatin1(name)));
        EXPECT_FALSE(image.isNull()) << name;
        EXPECT_GT(inkPixels(image, QRect(0, 0, image.width(), image.height())), 300) << name;  // the overlay is part of the capture
    }
    // The run ends on the presentation, for the viewer to take over; restarting works from there.
    EXPECT_TRUE(wave().isActive());
    EXPECT_TRUE(wave().isCurrent());
    EXPECT_FALSE(wave().frameLocked());
    // Restarting starts it from the top again (stopped here: the stop is a case of its own).
    QSignalSpy again(&demos, &DemoController::runFinished);
    ASSERT_TRUE(demos.restart());
    EXPECT_TRUE(demos.isRunning());
    demos.stop();
    ASSERT_TRUE(waitUntil([&] { return again.count() == 1; }, 120000));
    EXPECT_EQ(again.front().at(0).toString(), QStringLiteral("cancelled"));
}

TEST_F(LivingWaveEngineUi, StoppingTheDemonstrationCancelsItsCalculation)
{
    wave().clearResultCache();  // so the demonstration calculates instead of taking the session's results
    DemoController& demos = window_->demos();
    QSignalSpy finished(&demos, &DemoController::runFinished);
    ASSERT_TRUE(window_->startLivingWaveEngine());
    ASSERT_TRUE(waitUntil([&] { return wave().isPreparing(); }, 60000));
    demos.stop();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 120000));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("cancelled"));
    // The calculation it started in the background ends with it (the job notices the cancellation at its next step).
    ASSERT_TRUE(waitUntil([&] { return !wave().isPreparing(); }, 60000));
    EXPECT_FALSE(wave().isCurrent());
}

TEST_F(LivingWaveEngineUi, ThePlaybackLineStatesTheTrueRateAndARecordingFollowsTheVideoClock)
{
    calculate();
    wave().setFrameLocked(true);
    wave().setSegmentTimeScale(1.0);
    wave().setActive(true);
    const double d = wave().duration();
    ASSERT_GT(d, 0.0);
    // Nothing plays: the field is held.
    EXPECT_DOUBLE_EQ(wave().playbackRate(), 0.0);
    EXPECT_EQ(wave().playbackText(), QStringLiteral("held at this instant"));

    // A segment: its simulated span over its playback duration.
    wave().playSegment({10.0, 0.0, 0.5 * d, std::nullopt});
    EXPECT_NEAR(wave().playbackRate(), 0.05 * d, 1e-18);
    const QString line = wave().playbackText();
    EXPECT_TRUE(line.startsWith(QStringLiteral("1 s shows "))) << line.toStdString();
    EXPECT_TRUE(line.contains(QStringLiteral("slow motion"))) << line.toStdString();
    // The demonstration's tempo is part of the rate stated (the 4x cut said "x1"; this says what it plays).
    wave().setSegmentTimeScale(4.0);
    EXPECT_NEAR(wave().playbackRate(), 4.0 * 0.05 * d, 1e-18);
    EXPECT_NE(wave().playbackText(), line);
    EXPECT_NEAR(wave().report()["display"]["playbackRateSimulatedSecondsPerSecond"].get<double>(), 0.2 * d, 1e-18);
    EXPECT_DOUBLE_EQ(wave().report()["display"]["demonstrationTempo"].get<double>(), 4.0);
    wave().setSegmentTimeScale(1.0);

    // A recording: each frame moves the presentation by the wall-clock time since the previous one,
    // the time the video holds that frame, so the video plays it at the stated rate. The frames are
    // taken until the segment reports its own end, however long each one takes (REQ-CHAT-20261202-005:
    // the test watched for the end after a fixed wait, and missed it when a loaded machine stretched that
    // wait past the segment). Two clocks bracket the segment's: `outer` starts before it, `inner` after
    // it, so each frame's playback time lies between their readings around that frame, at any load.
    QSignalSpy finished(&wave(), &WaveAnimationController::segmentFinished);
    QElapsedTimer outer;
    outer.start();
    wave().playSegment({1.0, 0.0, 0.5 * d, std::nullopt});
    QElapsedTimer inner;
    inner.start();
    const double tolerance = 1e-9;  // rounding only: the three clocks read one monotonic clock in nanoseconds
    double previous = 0.0;
    int frames = 0;
    while (finished.isEmpty()) {
        ASSERT_LT(frames, 1000) << "the segment never ended";
        // Longer than free play's 0.1 s step: a recording's frame is not capped.
        QTest::qWait(150);
        const double lower = inner.nsecsElapsed() * 1e-9;  // at most the segment's time at this frame
        wave().advanceToFrame();
        const double upper = outer.nsecsElapsed() * 1e-9;  // at least the segment's time at this frame
        ++frames;
        const double shown = wave().simulationTime() / (0.5 * d);  // playback seconds elapsed, as a fraction of the 1 s segment
        EXPECT_GE(shown, std::min(lower, 1.0) - tolerance) << "frame " << frames;
        EXPECT_LE(shown, std::min(upper, 1.0) + tolerance) << "frame " << frames;
        EXPECT_GE(shown, previous) << "frame " << frames;
        previous = shown;
        // The segment ends after its own duration of wall-clock time: not before it, and at the first frame after it.
        EXPECT_EQ(wave().segmentActive(), finished.isEmpty()) << "frame " << frames;
        if (finished.isEmpty()) {
            EXPECT_LT(lower, 1.0 + tolerance) << "frame " << frames;
        } else {
            EXPECT_GE(upper, 1.0 - tolerance) << "frame " << frames;
            EXPECT_DOUBLE_EQ(shown, 1.0) << "frame " << frames;
        }
    }
    EXPECT_EQ(finished.count(), 1);
    EXPECT_FALSE(wave().segmentActive());
    EXPECT_DOUBLE_EQ(wave().simulationTime(), 0.5 * d);
    // Frames after the end move nothing and end nothing again.
    wave().advanceToFrame();
    EXPECT_EQ(finished.count(), 1);
    EXPECT_DOUBLE_EQ(wave().simulationTime(), 0.5 * d);
    EXPECT_TRUE(wave().report()["display"]["playbackClock"].get<std::string>().find("recording") != std::string::npos);

    // Only the camera moves: simulated time stands still, and the line says so.
    const render::CameraPose goal{Vec3(0.01, 0.0, 0.0), 0.2, -1.2, 0.3};
    wave().playSegment({2.0, 0.3 * d, 0.3 * d, goal});
    EXPECT_DOUBLE_EQ(wave().playbackRate(), 0.0);
    EXPECT_TRUE(wave().playbackText().contains(QStringLiteral("stands still")));
    wave().advance(2.0);

    // Free play: the nominal rate times the speed.
    wave().setSpeed(2.0);
    wave().restart();
    wave().play();
    EXPECT_NEAR(wave().playbackRate(), 2.0 * wave().nominalRate(), 1e-18);
    wave().pause();

    // A demonstration's segment never runs backwards unless it says so.
    nlohmann::json out;
    bool waits = false;
    EXPECT_FALSE(wave().demoStep({{"op", "play"}, {"seconds", 1.0}, {"fromFraction", 0.5}, {"toFraction", 0.2}}, outputPath(), out, waits).ok());
    EXPECT_TRUE(wave().demoStep({{"op", "play"}, {"seconds", 1.0}, {"fromFraction", 0.5}, {"toFraction", 0.2}, {"backwards", true}}, outputPath(), out, waits).ok());
    EXPECT_LT(wave().playbackRate(), 0.0);
    EXPECT_TRUE(QString::fromStdString(out["playback"].get<std::string>()).contains(QStringLiteral("backwards")));
    wave().advance(1.0);
}

TEST_F(LivingWaveEngineUi, ADemonstrationCalculatesInTheBackgroundAndAwaitsOnlyWhatItNeeds)
{
    wave().clearResultCache();
    open();  // no results: the project was just opened
    ASSERT_FALSE(wave().hasResults());
    const int reference = wave().slotOf("reference"), engineered = wave().slotOf("engineered");
    nlohmann::json out;
    bool waits = false;

    // The camera can move over the scene before anything is calculated.
    wave().setFrameLocked(true);
    const render::CameraPose goal{Vec3(0.0, 0.0, 0.0), 0.36, -1.1, 0.35};
    ASSERT_TRUE(wave().demoStep({{"op", "move"}, {"seconds", 1.0}, {"camera", {{"yaw", -62.0}, {"pitch", 20.0}, {"distance", 0.36}}}}, outputPath(), out, waits).ok());
    EXPECT_TRUE(waits);
    wave().advance(1.0);
    EXPECT_FALSE(wave().segmentActive());
    EXPECT_NEAR(viewport().camera().distance, 0.36, 1e-12);
    EXPECT_FALSE(wave().demoStep({{"op", "move"}, {"seconds", 1.0}}, outputPath(), out, waits).ok());  // a move names its pose

    // Nothing to wait for before a calculation has started.
    EXPECT_FALSE(wave().demoStep({{"op", "await"}}, outputPath(), out, waits).ok());

    // Started in the background: the step does not wait, the engineered configuration runs first.
    ASSERT_TRUE(wave().demoStep({{"op", "prepare"}, {"wait", false}}, outputPath(), out, waits).ok()) << wave().statusText().toStdString();
    EXPECT_FALSE(waits);
    EXPECT_TRUE(wave().isPreparing());
    ASSERT_EQ(out["calculating"].size(), 2u);
    EXPECT_EQ(out["calculating"][0], "engineered");
    EXPECT_FALSE(out["plan"].get<std::string>().empty());

    // Awaiting one configuration ends when it has its result, whatever the others do.
    EXPECT_FALSE(wave().demoStep({{"op", "await"}, {"configurations", {"no-such"}}}, outputPath(), out, waits).ok());
    QSignalSpy awaited(&wave(), &WaveAnimationController::awaitFinished);
    ASSERT_TRUE(wave().demoStep({{"op", "await"}, {"configurations", {"engineered"}}}, outputPath(), out, waits).ok());
    ASSERT_TRUE(waits);  // the first job cannot have finished yet
    ASSERT_TRUE(waitUntil([&] { return awaited.count() == 1; }));
    EXPECT_TRUE(awaited.front().at(0).toBool());
    EXPECT_TRUE(wave().isReady(engineered));
    // The rest: all configurations (the default).
    ASSERT_TRUE(wave().demoStep({{"op", "await"}}, outputPath(), out, waits).ok());
    if (waits)
        ASSERT_TRUE(waitUntil([&] { return awaited.count() == 2; }));
    EXPECT_TRUE(wave().isCurrent());
    ASSERT_TRUE(wave().demoStep({{"op", "await"}}, outputPath(), out, waits).ok());
    EXPECT_FALSE(waits);
    EXPECT_EQ(out["configurations"]["engineered"]["origin"], "computed in this run");
    EXPECT_EQ(out["configurations"]["reference"]["origin"], "computed in this run");
    EXPECT_TRUE(wave().originText(engineered).startsWith(QStringLiteral("computed in this run")));

    // One material scale for both, although the engineered one (the larger contrast) finished first.
    const auto& results = wave().entries();
    EXPECT_DOUBLE_EQ(results[static_cast<size_t>(reference)].levelContrast, results[static_cast<size_t>(engineered)].levelContrast);
    EXPECT_GT(results[static_cast<size_t>(engineered)].levelContrast, 0.0);
    std::uint8_t referenceLevel = 0, engineeredLevel = 0;
    for (const std::uint8_t v : *results[static_cast<size_t>(reference)].levels)
        referenceLevel = std::max(referenceLevel, v);
    for (const std::uint8_t v : *results[static_cast<size_t>(engineered)].levels)
        engineeredLevel = std::max(engineeredLevel, v);
    EXPECT_EQ(engineeredLevel, 255);
    EXPECT_LT(referenceLevel, 255);  // the uniform sphere has the smaller contrast, on the same scale
}

TEST_F(LivingWaveEngineUi, ARepeatedCalculationOfTheSameConfigurationIsLoadedFromTheCacheAndSaysSo)
{
    wave().clearResultCache();
    open();  // without results, so the calculation below runs and is kept
    calculate();
    const int engineered = wave().slotOf("engineered"), reference = wave().slotOf("reference");
    const auto result = wave().entries()[static_cast<size_t>(engineered)].result;
    EXPECT_FALSE(wave().entries()[static_cast<size_t>(engineered)].origin.cached);
    EXPECT_EQ(wave().cachedResultCount(), 2);
    const std::string key = wave().cacheKey(wave().entries()[static_cast<size_t>(engineered)].configuration);
    EXPECT_EQ(key.size(), 64u);
    EXPECT_EQ(wave().entries()[static_cast<size_t>(engineered)].origin.key, key);

    // Opened again: the same configuration is taken from the cache at once, and says so.
    open();
    ASSERT_FALSE(wave().hasResults());
    QSignalSpy finished(&wave(), &WaveAnimationController::preparationFinished);
    ASSERT_TRUE(wave().prepare());
    EXPECT_FALSE(wave().isPreparing());
    EXPECT_EQ(finished.count(), 1);
    EXPECT_TRUE(wave().isCurrent());
    const auto& slot = wave().entries()[static_cast<size_t>(engineered)];
    EXPECT_EQ(slot.result, result);  // the very result, not a recalculation
    EXPECT_TRUE(slot.origin.cached);
    EXPECT_TRUE(wave().originText(engineered).startsWith(
        QStringLiteral("loaded from a cached computation of the same configuration (key %1)").arg(QString::fromStdString(key.substr(0, 12)))))
        << wave().originText(engineered).toStdString();
    const nlohmann::json report = wave().report();
    EXPECT_EQ(report["configurations"][static_cast<size_t>(engineered)]["provenance"]["origin"], "loaded from a cached computation of the same configuration");
    EXPECT_EQ(report["configurations"][static_cast<size_t>(engineered)]["provenance"]["cacheKey"], key);
    EXPECT_FALSE(report["configurations"][static_cast<size_t>(engineered)]["provenance"]["computedAtUtc"].get<std::string>().empty());
    EXPECT_TRUE(window_->waveAnimationPanel().metricsText().contains(QStringLiteral("loaded from a cached computation of the same configuration")));

    // A different configuration has a different key and is calculated.
    ASSERT_TRUE(wave().setSourceFrequency(36000.0).ok());
    EXPECT_NE(wave().cacheKey(slot.configuration), key);
    ASSERT_TRUE(waitUntil([&] { return !wave().isCurrent(); }, 5000));
    QSignalSpy again(&wave(), &WaveAnimationController::preparationFinished);
    ASSERT_TRUE(wave().prepare());
    EXPECT_TRUE(wave().isPreparing());
    ASSERT_TRUE(waitUntil([&] { return again.count() == 1; }));
    EXPECT_FALSE(wave().entries()[static_cast<size_t>(engineered)].origin.cached);
    EXPECT_NE(wave().entries()[static_cast<size_t>(engineered)].result, result);
    EXPECT_LE(wave().cachedResultCount(), WaveAnimationController::kCacheCapacity);

    // Undone: the first results come back from the cache.
    window_->controller().undo();
    ASSERT_TRUE(waitUntil([&] { return !wave().isCurrent(); }, 5000));
    ASSERT_TRUE(wave().prepare());
    EXPECT_FALSE(wave().isPreparing());
    EXPECT_EQ(wave().entries()[static_cast<size_t>(engineered)].result, result);
    EXPECT_TRUE(wave().entries()[static_cast<size_t>(reference)].origin.cached);

    // A demonstration can refuse the cache: then it calculates.
    open();
    nlohmann::json out;
    bool waits = false;
    ASSERT_TRUE(wave().demoStep({{"op", "prepare"}, {"cache", false}, {"wait", false}}, outputPath(), out, waits).ok());
    EXPECT_TRUE(wave().isPreparing());
    EXPECT_EQ(out["calculating"].size(), 2u);
    wave().cancel();
    ASSERT_TRUE(waitUntil([&] { return !wave().isPreparing(); }, 60000));
    wave().setCacheEnabled(true);
    wave().clearResultCache();
    EXPECT_EQ(wave().cachedResultCount(), 0);
}
