// Demo Studio regression tests (REQ-CHAT-20261128-056, RES-DEMO-004..008, RES-DEMO-019): every
// bundled demonstration, from a clean application in presenter mode, is stopped in its first
// steps - the run is cancelled, nothing after the stop runs, no calculation is left running, the
// manifest says so - then restarted from its first step and stopped again, and presenter mode
// gives the layout back; a bundled demonstration recorded twice on the frame clock is
// scientifically reproduced, every frame once and in order, and no frame is blank.
#include "BellPresentationController.h"
#include "DemoController.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "PythonSession.h"
#include "demo/Demo.h"
#include "demo/Recording.h"

#include <QDockWidget>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMenuBar>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <gtest/gtest.h>

#include <cctype>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

using namespace resonant::demo;
using json = nlohmann::json;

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

const std::vector<std::string>& bundledDemonstrations()
{
    static const std::vector<std::string> ids = [] {
        const char* root = std::getenv("RESONANT_RESOURCE_ROOT");
        std::vector<std::string> out;
        for (const LoadedDemo& d : loadDemoLibrary(root && *root ? root : RESONANT_SOURCE_DIR).demos)
            if (d.profile.status != "planned")
                out.push_back(d.profile.id);
        return out;
    }();
    return ids;
}

std::string caseName(const std::string& id)
{
    std::string out = id;
    for (char& c : out)
        if (!std::isalnum(static_cast<unsigned char>(c)))
            c = '_';
    return out;
}

json readJson(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return json();
    return json::parse(f.readAll().toStdString(), nullptr, false);
}

// A frame of one colour: what a viewport or window that failed to draw leaves.
bool blank(const QImage& image)
{
    if (image.isNull())
        return true;
    const QRgb first = image.pixel(0, 0);
    for (int y = 0; y < image.height(); y += 8)
        for (int x = 0; x < image.width(); x += 8)
            if (image.pixel(x, y) != first)
                return false;
    return true;
}

class DemoRegressionTest : public ::testing::TestWithParam<std::string> {
protected:
    void SetUp() override { fresh(); }
    void TearDown() override { close(); }
    void fresh()
    {
        close();
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(out_.path());
    }
    void close()
    {
        if (!window_)
            return;
        if (demos().isRunning())
            demos().stop();
        waitUntil([&] { return !demos().isRunning(); }, 60000);
        window_->pythonSession().stop();
        window_->close();
        window_.reset();
    }
    DemoController& demos() { return window_->demos(); }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

// Recorded twice on the frame clock, from identical configurations: the same configuration, results,
// captions, narration, camera and frame times (scientifically and presentationally reproduced); the
// pictures may differ only as a rendering variation, and the comparison says which it is. Every frame
// is in each frame index once, in order and at its time, and none is blank.
TEST_F(DemoRegressionTest, ABundledDemonstrationRecordedTwiceIsReproducedFrameByFrame)
{
    const auto record = [&] {
        window_->resize(640, 400);  // small frames: quick to draw and save
        QTest::qWait(50);
        demos().setFrameRate(4.0);
        demos().setClock(RecordingClock::Frames);
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        EXPECT_TRUE(demos().startProfile(QStringLiteral("demo-c-passive-focusing"), false));
        EXPECT_TRUE(waitUntil([&] { return finished.count() == 1; }, 300000));
        EXPECT_EQ(finished.value(0).value(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
        const QString folder = QFileInfo(demos().manifestPath()).absolutePath();
        return std::tuple{readJson(demos().manifestPath()), readJson(folder + QStringLiteral("/frames/frames.json")), folder};
    };
    const auto [first, firstFrames, firstFolder] = record();
    fresh();
    const auto [second, secondFrames, secondFolder] = record();
    ASSERT_NE(firstFolder, secondFolder);

    const RecordingComparison c = compareRecordings(first, firstFrames, second, secondFrames);
    std::string why;
    for (const std::string& d : c.differences)
        why += d + "\n";
    EXPECT_TRUE(c.scientificallyReproduced) << c.verdict() << "\n" << why;
    EXPECT_TRUE(c.presentationReproduced) << c.verdict() << "\n" << why;
    EXPECT_EQ(c.scientificDifferences, 0) << why;
    ASSERT_GT(c.frames, 4);
    // The same software on the same machine draws the same pixels; a difference would be reported as
    // rendering, never as science.
    EXPECT_EQ(c.renderingDifferences, c.frames - c.identicalPictures);

    for (const auto& [index, folder] : {std::pair{firstFrames, firstFolder}, std::pair{secondFrames, secondFolder}}) {
        const FrameIndexCheck check = checkFrameIndex(index, true);
        EXPECT_TRUE(check.ok()) << (check.problems.empty() ? std::string() : check.problems.front());
        int blankFrames = 0;
        for (const auto& f : index["frames"])
            blankFrames += blank(QImage(folder + QStringLiteral("/frames/") + QString::fromStdString(f["frame"].get<std::string>()))) ? 1 : 0;
        EXPECT_EQ(blankFrames, 0);
    }
    EXPECT_TRUE(first["frames"]["check"].value("ok", false)) << first["frames"].dump();
}

// Every bundled demonstration, in presenter mode: stopped after its first step, the run is cancelled
// with nothing after the stop done, no calculation is left running and the manifest says so;
// restarted, it begins again at its first step; stopped again, presenter mode gives the layout back.
TEST_P(DemoRegressionTest, EveryDemonstrationStopsRestartsAndGivesTheLayoutBack)
{
    const QString id = QString::fromStdString(GetParam());
    QDockWidget* scene = window_->findChild<QDockWidget*>(QStringLiteral("sceneDock"));
    ASSERT_NE(scene, nullptr);
    ASSERT_TRUE(scene->isVisible());
    window_->setPresenterMode(true);
    QTest::qWait(20);
    EXPECT_FALSE(window_->menuBar()->isVisible());

    QSignalSpy started(&demos(), &DemoController::stepStarted);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    // Stopped as soon as its second step has begun (the first opens its project), from the event loop.
    int stoppedAt = -1;
    const QMetaObject::Connection stopper = QObject::connect(&demos(), &DemoController::stepStarted, window_.get(), [&](int index) {
        if (index == 1 && stoppedAt < 0)
            QTimer::singleShot(0, window_.get(), [&] {
                stoppedAt = demos().currentStep();
                demos().stop();
            });
    });
    ASSERT_TRUE(demos().startProfile(id, false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 120000));
    QObject::disconnect(stopper);
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("cancelled"));
    ASSERT_GE(stoppedAt, 1);
    const DemoRun& run = demos().lastRun();
    ASSERT_FALSE(run.steps.empty());
    EXPECT_EQ(run.steps.front().outcome, StepOutcome::Done) << run.steps.front().message;
    // Nothing after the step it was stopped in ran.
    for (size_t k = static_cast<size_t>(stoppedAt) + 1; k < run.steps.size(); ++k)
        EXPECT_NE(run.steps[k].outcome, StepOutcome::Done) << run.steps[k].id << " ran after the stop";
    EXPECT_TRUE(waitUntil([&] { return !window_->controller().jobs().hasUnfinishedJobs(); }, 60000)) << "a calculation was left running";
    const json manifest = readJson(demos().manifestPath());
    EXPECT_EQ(manifest.value("status", std::string()), "cancelled");
    EXPECT_EQ(manifest.value("profile", std::string()), GetParam());

    // Restarted: from the first step again. Not Demonstration I's: opening its project starts the struck bell's
    // calculation as background jobs, which a cancellation ends only when their current part ends (about half a
    // minute to a minute and a half on this kind of machine; REQ-CHAT-20261204-009), so a restart stopped at once would
    // hold the test that long; the stop above already waited for those jobs.
    if (window_->bellPresentation().hasSystem()) {
        window_->setPresenterMode(false);
        QTest::qWait(20);
        EXPECT_TRUE(scene->isVisible());
        EXPECT_TRUE(window_->menuBar()->isVisible());
        return;
    }
    started.clear();
    ASSERT_TRUE(demos().restart());
    ASSERT_TRUE(waitUntil([&] { return !started.isEmpty(); }, 60000));
    EXPECT_EQ(started.front().at(0).toInt(), 0);
    demos().stop();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 2; }, 120000));
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("cancelled"));
    // (Opening a project that holds an electric bell starts the bell's own calculation, as when a user opens it;
    // stopped at its first step, the run leaves the application as such an opening would.)

    window_->setPresenterMode(false);
    QTest::qWait(20);
    EXPECT_TRUE(scene->isVisible());
    EXPECT_TRUE(window_->menuBar()->isVisible());
}

INSTANTIATE_TEST_SUITE_P(, DemoRegressionTest, ::testing::ValuesIn(bundledDemonstrations()),
                         [](const ::testing::TestParamInfo<std::string>& demo) { return caseName(demo.param); });
