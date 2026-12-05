// Demonstration N, the Resonant Pendulum, in the real main window (REQ-CHAT-20261128-053,
// RES-ADS-035, RES-ADS-036, ADR-000300): the apparatus is calculated in the background when its
// project opens; the viewport draws the pendulums at the calculated angles with the rod's twist
// and the bobs' trajectories; a segment plays a run's time (and the resonance sweep) with a camera
// move, on the wall clock or frame by frame; the demonstration runs unattended with its
// verification criteria met and writes its report; a project without the apparatus shows nothing.
// Segments play faster here (setSegmentTimeScale): the same code paths, no simulated time or
// result changes.
#include "DemoController.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "PendulumPresentationController.h"
#include "ViewportWidget.h"
#include "demo/Demo.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <memory>

using namespace resonant;
using namespace resonant::demo;

namespace {

bool waitUntil(const std::function<bool()>& condition, int ms = 120000)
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

class ResonantPendulumDemo : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1280, 800);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        window_->demos().setOutputDirectory(out_.path());
        pendulum().setSegmentTimeScale(40.0);
    }
    void TearDown() override
    {
        if (window_->demos().isRunning())
            window_->demos().stop();
        waitUntil([&] { return !window_->demos().isRunning(); }, 30000);
        window_->close();
        window_.reset();
    }
    void openExample()
    {
        ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/mechanics/i-resonant-pendulum.resonant")).ok());
        ASSERT_TRUE(pendulum().hasApparatus()) << pendulum().problem().toStdString();
        ASSERT_TRUE(waitUntil([&] { return pendulum().hasResult(); })) << pendulum().statusText().toStdString();
    }
    PendulumPresentationController& pendulum() { return window_->pendulumPresentation(); }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(ResonantPendulumDemo, ThePendulumsAreDrawnAtTheCalculatedAnglesWithTheRodAndTheirPaths)
{
    openExample();
    PendulumPresentationController& p = pendulum();
    const coupling::ResonantPendulumResult& r = *p.result();
    p.setActive(true);
    p.setScene(PendulumPresentationController::Scene::Motion);
    ASSERT_TRUE(p.setRun("free"));
    EXPECT_FALSE(p.setRun("no-such-run"));
    p.setTime(3.7);
    const coupling::PendulumState expected = coupling::pendulumStateAt(*r.run("free"), 3.7);
    const double L = r.apparatus.length;
    for (int k = 0; k < 2; ++k) {
        const Vec3 bob = p.bobCentre(k);
        const Vec3 pivot = p.pivot(k);
        EXPECT_NEAR(bob.y() - pivot.y(), L * std::sin(expected.angle[k]), 1e-12);
        EXPECT_NEAR(bob.z() - pivot.z(), -L * std::cos(expected.angle[k]), 1e-12);
        EXPECT_NEAR(p.shownState().angle[k], expected.angle[k], 1e-15);
    }
    // The pendulums swing on the X axis's two sides of the middle, a spacing apart.
    EXPECT_NEAR(p.pivot(1).x() - p.pivot(0).x(), r.apparatus.spacing, 1e-12);
    // The viewport: the scene hidden, the apparatus drawn with markers on the bobs' recent trajectories.
    ViewportWidget& v = window_->viewport();
    EXPECT_FALSE(v.sceneVisible());
    EXPECT_GT(v.presentationItemCount(), 10u);
    QTest::qWait(50);
    // The apparatus alone at rest (base, two posts, the rod, a clamp, an arm and a bob each): both hanging.
    p.setScene(PendulumPresentationController::Scene::Geometry);
    EXPECT_EQ(v.presentationItemCount(), 10u);
    EXPECT_EQ(p.shownState().angle[0], 0.0);
    // The damped run adds a damper at each pivot.
    ASSERT_TRUE(p.setRun("damped"));
    EXPECT_EQ(v.presentationItemCount(), 12u);
    p.setActive(false);
    EXPECT_TRUE(v.sceneVisible());
    EXPECT_EQ(v.presentationItemCount(), 0u);
}

TEST_F(ResonantPendulumDemo, ASegmentPlaysARunsTimeWithACameraMoveOnTheWallClockOrFrameByFrame)
{
    openExample();
    PendulumPresentationController& p = pendulum();
    p.setActive(true);
    p.setScene(PendulumPresentationController::Scene::Transfer);
    QSignalSpy finished(&p, &PendulumPresentationController::segmentFinished);
    PendulumPresentationController::Segment s;
    s.seconds = 4.0;
    s.run = "free";
    s.from = 2.0;
    s.to = 12.0;
    render::CameraPose target;
    target.yaw = -0.5;
    target.pitch = 0.3;
    target.distance = 1.7;
    target.target = Vec3(0.1, 0.2, 0.4);
    s.camera = target;
    p.playSegment(s);
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 30000));
    EXPECT_DOUBLE_EQ(p.time(), 12.0);
    const render::CameraPose now = render::CameraPose::of(window_->viewport().camera());
    EXPECT_NEAR(now.yaw, target.yaw, 1e-9);
    EXPECT_NEAR(now.distance, target.distance, 1e-9);
    // Frame-locked: only advance() moves it, by its share of the segment.
    p.setFrameLocked(true);
    p.setSegmentTimeScale(1.0);
    s.camera.reset();
    p.playSegment(s);
    QTest::qWait(100);
    EXPECT_DOUBLE_EQ(p.time(), 2.0);
    p.advance(1.0);
    EXPECT_NEAR(p.time(), 2.0 + 10.0 * 0.25, 1e-12);
    p.advance(3.0);
    EXPECT_EQ(finished.count(), 2);
    EXPECT_FALSE(p.segmentActive());
    // The resonance sweep moves the drive's frequency, not the run's time.
    s.sweep = true;
    s.from = 0.65;
    s.to = 0.85;
    p.playSegment(s);
    p.advance(2.0);
    EXPECT_NEAR(p.sweepHz(), 0.75, 1e-12);
    p.advance(2.0);
    EXPECT_EQ(finished.count(), 3);
    p.setFrameLocked(false);
}

TEST_F(ResonantPendulumDemo, TheDemonstrationRunsUnattendedWithItsChecksMetAndItsReport)
{
    ASSERT_TRUE(window_->demos().library().find("demo-n-resonant-pendulum")) << "the profile is not in the library";
    QSignalSpy finished(&window_->demos(), &DemoController::runFinished);
    ASSERT_TRUE(window_->demos().startProfile(QStringLiteral("demo-n-resonant-pendulum"), false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 300000));
    const DemoRun& run = window_->demos().lastRun();
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << run.message;
    for (const StepRun& s : run.steps)
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
    // Every verification criterion of the profile was evaluated and met.
    ASSERT_EQ(run.verification.size(), 10u);
    for (const auto& c : run.verification)
        EXPECT_TRUE(c.value("passed", false)) << c.dump();
    // The report in the run folder, with its SHA-256 in the manifest, carries the numbers the run computed.
    ASSERT_EQ(run.exports.size(), 1u);
    EXPECT_EQ(run.exports[0].file, "resonant-pendulum-report.json");
    const QString path = QDir(QFileInfo(window_->demos().manifestPath()).absolutePath()).absoluteFilePath(QStringLiteral("resonant-pendulum-report.json"));
    EXPECT_EQ(run.exports[0].sha256, sha256OfFile(path.toStdString()));
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const auto report = nlohmann::json::parse(f.readAll().toStdString());
    EXPECT_EQ(report["format"], coupling::kResonantPendulumReportFormat);
    EXPECT_DOUBLE_EQ(report["quantities"]["free.transfer.fraction"].get<double>(), *pendulum().quantity("free.transfer.fraction"));
    // The run leaves the viewport to the project again.
    EXPECT_FALSE(pendulum().isActive());
    EXPECT_TRUE(window_->viewport().sceneVisible());
}

TEST_F(ResonantPendulumDemo, AProjectWithoutTheApparatusShowsNothingAndItsStepsFail)
{
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/examples/acoustics/b-linear-array.resonant")).ok());
    PendulumPresentationController& p = pendulum();
    EXPECT_FALSE(p.hasApparatus());
    EXPECT_FALSE(p.hasResult());
    EXPECT_FALSE(p.problem().isEmpty());
    nlohmann::json result;
    bool waits = true;
    EXPECT_FALSE(p.demoStep({{"op", "prepare"}}, out_.path(), result, waits));
    EXPECT_FALSE(waits);
    EXPECT_FALSE(p.demoStep({{"op", "show"}, {"scene", "motion"}}, out_.path(), result, waits));
    EXPECT_FALSE(p.isActive());
    // A scene or an operation that does not exist is refused by name once a result is there.
    openExample();
    EXPECT_FALSE(p.demoStep({{"op", "show"}, {"scene", "no-such-scene"}}, out_.path(), result, waits));
    EXPECT_FALSE(p.demoStep({{"op", "spin"}}, out_.path(), result, waits));
    EXPECT_FALSE(p.demoStep({{"op", "play"}, {"run", "free"}, {"from", 0.0}, {"to", 1e6}}, out_.path(), result, waits));
    p.setActive(false);
}
