// The demonstration standard in the real main window (REQ-CHAT-20261128-183, RES-DEMO-013..016,
// ADR-000246): a live walk-through with the narration on screen and Next / Back / Pause; pacing
// that follows the narration; the voice from a recording, then the synthesizer, then none, stated
// in the manifest; one run that writes a video with the narration in the picture and in the
// sound track; a missing encoder reported; and a tour of several demonstrations.
// The external tools (espeak-ng, ffmpeg) are used when installed; a test that needs one says
// when it is skipped, and the behaviour without them is tested with the tools switched off.
#include "AcousticController.h"
#include "BellPresentationController.h"
#include "AnnotationOverlay.h"
#include "DemoController.h"
#include "DemoStudioPanel.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "NarrationOverlay.h"
#include "PythonSession.h"
#include "ViewportWidget.h"
#include "demo/Narration.h"
#include "demo/Recording.h"
#include "foundation/Version.h"
#include "simulation/Job.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QDockWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <set>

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

// A PCM WAV file of `seconds` of a quiet tone (a stand-in for a recorded voice-over).
void writeWav(const QString& file, double seconds)
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    const std::uint32_t rate = 8000, samples = static_cast<std::uint32_t>(std::lround(seconds * rate)), bytes = samples * 2;
    std::ofstream out(file.toStdString(), std::ios::binary);
    const auto u32 = [&](std::uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
    const auto u16 = [&](std::uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };
    out.write("RIFF", 4);
    u32(36 + bytes);
    out.write("WAVEfmt ", 8);
    u32(16);
    u16(1);
    u16(1);
    u32(rate);
    u32(rate * 2);
    u16(2);
    u16(16);
    out.write("data", 4);
    u32(bytes);
    for (std::uint32_t k = 0; k < samples; ++k)
        u16(static_cast<std::uint16_t>(static_cast<std::int16_t>(2000.0 * std::sin(2.0 * 3.14159265358979 * 440.0 * k / rate))));
}

void writeJson(const QString& file, const json& j)
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    std::ofstream(file.toStdString()) << j.dump(1);
}

json readJson(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return json::parse(f.readAll().toStdString(), nullptr, false);
}

class DemoWalkthroughTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(out_.path());
        // Nothing is played through the machine's loudspeakers by a test, and no test speaks with a
        // voice engine this machine may have configured: the tests bring their own stand-in.
        tools_ = demos().voiceTools();
        tools_.voiceCommand.clear();
        tools_.voiceEngine.clear();
        VoiceTools quiet = tools_;
        quiet.player.clear();
        demos().setVoiceTools(quiet);
        demos().setNarrationCache(cache_.path());
    }
    void TearDown() override
    {
        if (!window_)
            return;
        if (demos().isRunning() || demos().tourActive())
            demos().stop();
        waitUntil([&] { return !demos().isRunning() && !demos().tourActive(); }, 30000);
        window_->pythonSession().stop();
        window_->close();
        window_.reset();
    }
    // A fresh application window with this fixture's settings: a run that starts where another started.
    void freshWindow()
    {
        TearDown();
        SetUp();
    }
    DemoController& demos() { return window_->demos(); }
    NarrationOverlay& overlay() { return window_->narrationOverlay(); }
    DemoSequence sequenceOf(const json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "walk"}, {"name", "A walk-through"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        return s.take();
    }
    json manifest() { return readJson(demos().manifestPath()); }
    QString runFolder() { return QFileInfo(demos().manifestPath()).absolutePath(); }
    // A resource root of this test's own: small demonstrations that only arrange the window.
    QString smallLibrary(bool withTour)
    {
        const QString root = root_.path();
        for (const char* id : {"small-one", "small-two"}) {
            const std::string s = id;
            writeJson(root + QStringLiteral("/demos/profiles/%1.json").arg(id),
                      {{"format", kProfileFormat}, {"version", 1}, {"id", s}, {"name", s == "small-one" ? "The first small one" : "The second small one"},
                       {"sequence", "demos/sequences/" + s + ".json"}, {"story", {{"problem", "p"}, {"calculate", "c"}, {"assumptions", "a"}}}});
            writeJson(root + QStringLiteral("/demos/sequences/%1.json").arg(id),
                      {{"format", kSequenceFormat}, {"version", 1}, {"id", s}, {"name", s},
                       {"steps", {{{"id", "arrange"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "The scene tree, on the left."}},
                                  {{"id", "tidy"}, {"action", "workspace"}, {"params", {{"panel", "properties"}}}}}}});
        }
        if (withTour)
            writeJson(root + QStringLiteral("/demos/tours/small-tour.json"),
                      {{"format", kTourFormat}, {"version", 1}, {"id", "small-tour"}, {"name", "A small tour"},
                       {"demos", {{{"demo", "small-one"}, {"narration", "First, a small one."}},
                                  {{"demo", "not-written-yet"}, {"optional", true}},
                                  "small-two"}}});
        return root;
    }
    QTemporaryDir out_, root_, cache_;
    std::unique_ptr<MainWindow> window_;
    VoiceTools tools_;  // what this machine has
};

const char* kArray = "examples/acoustics/c-focused-planar-array.resonant";

}  // namespace

// The narration lies over the central view, and no panel a step shows covers it or is covered by it.
// Laid out over the whole window, the end of every line was under the panel in each recorded
// demonstration that showed one (REQ-CHAT-20261205-002).
TEST_F(DemoWalkthroughTest, NoPanelCoversTheNarrationNorDoesTheNarrationCoverAPanel)
{
    window_->resize(1920, 1080);
    const std::string longText = "The flexural wave through the programmed plate: the wavefronts bend towards the stiffer edge cells and "
                                 "gather on the axis, where the plate focuses the wave it was given a moment ago without changing a constant.";
    const DemoSequence s = sequenceOf(
        {{{"id", "wide"}, {"action", "workspace"}, {"params", {{"panel", "fpcm"}, {"docks", {"fpcm"}}}}, {"narration", longText},
          {"caption", {{"text", "Simulated: computed by the application's models in this run from illustrative values; nothing is measured."}, {"provenance", "computed"}}}},
         {{"id", "both"}, {"action", "workspace"}, {"params", {{"panel", "scene"}, {"docks", {"scene", "fpcm"}}}}, {"narration", longText}}});
    demos().setPacing(DemoController::Pacing::WaitForNext);
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s, nullptr, true));
    const auto check = [&](const char* when) {
        QApplication::processEvents();
        ASSERT_TRUE(overlay().isVisible()) << when;
        const QRect box = overlay().geometry();
        const QRect view = window_->centralWidget()->geometry();
        EXPECT_TRUE(view.contains(box)) << when << ": the narration runs out of the view";
        int docks = 0;
        for (const QDockWidget* dock : window_->findChildren<QDockWidget*>()) {
            if (!dock->isVisible() || dock->isFloating() || dock->visibleRegion().isEmpty())
                continue;
            ++docks;
            EXPECT_FALSE(dock->geometry().intersects(box)) << when << ": " << dock->objectName().toStdString() << " and the narration overlap";
        }
        EXPECT_GE(docks, 1) << when;
        // Nothing lies over it: the widget at each end of the box is the overlay or one of its own.
        for (const QPoint at : {QPoint(box.left() + 4, box.center().y()), QPoint(box.right() - 4, box.center().y()), box.center()}) {
            const QWidget* w = window_->childAt(at);
            EXPECT_TRUE(w == &overlay() || overlay().isAncestorOf(w)) << when << ": covered at " << at.x() << "," << at.y();
        }
        // Its own lines do not run into one another: the source, the caption and the text each have their place.
        std::vector<QRect> parts;
        for (const char* name : {"titleLabel", "voiceLabel", "provenanceLabel", "captionLabel", "textLabel"})
            if (const auto* label = overlay().findChild<QLabel*>(QString::fromLatin1(name)); label && label->isVisible() && !label->text().isEmpty()) {
                const QRect r(label->mapTo(&overlay(), QPoint(0, 0)), label->size());
                EXPECT_TRUE(overlay().rect().contains(r)) << when << ": " << name << " runs out of the narration";
                EXPECT_GE(r.width(), std::min(label->sizeHint().width(), label->wordWrap() ? 0 : label->sizeHint().width())) << when << ": " << name << " is cut";
                for (const QRect& other : parts)
                    EXPECT_FALSE(r.intersects(other)) << when << ": " << name << " runs into another line of the narration";
                parts.push_back(r);
            }
        EXPECT_GE(parts.size(), 4u) << when;
        // Long text still reads: the box is wide and holds all of its lines.
        EXPECT_GE(box.width(), view.width() * 3 / 4) << when;
        EXPECT_GE(box.height(), overlay().heightForWidth(box.width())) << when;
    };
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 1; }));
    check("a wide panel beside the view");
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 2; }));
    check("panels on both sides");
    // A panel shown and raised while the narration is on screen moves the narration with the view.
    if (auto* dock = window_->findChild<QDockWidget*>(QStringLiteral("propertiesDock"))) {
        dock->show();
        dock->raise();
        check("a panel shown during the narration");
    }
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
}

// A live walk-through: each narrated step shows its narration over the window and waits for Next.
TEST_F(DemoWalkthroughTest, TheNarrationIsShownOnScreenAndEveryNarratedStepWaitsForNext)
{
    const DemoSequence s = sequenceOf(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kArray}}}, {"narration", "A planar array, focused at a point."}},
         {{"id", "camera"}, {"action", "camera"}, {"params", {{"preset", "frame-all"}}}},
         {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}},
          {"narration", "The pressure field is calculated now."}, {"caption", {{"text", "Field calculated in this run"}, {"provenance", "computed"}}}},
         {{"id", "say"}, {"action", "pause"}, {"params", {{"text", "The bright spot is the focus."}}}}});
    EXPECT_FALSE(overlay().isVisible());
    demos().setPacing(DemoController::Pacing::WaitForNext);
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s, nullptr, true));

    // Step 1: its action is done (the project is open), its narration is on screen, and it waits.
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 1; }));
    EXPECT_TRUE(demos().isWaitingForPresenter());
    EXPECT_EQ(demos().currentStep(), 0);
    EXPECT_EQ(window_->controller().scene().objectCount() > 0, true);
    ASSERT_TRUE(overlay().isVisible());
    EXPECT_EQ(overlay().text(), QStringLiteral("A planar array, focused at a point."));
    EXPECT_EQ(demos().currentNarration(), overlay().text());
    EXPECT_EQ(overlay().provenance(), QStringLiteral("explanatory"));
    EXPECT_TRUE(overlay().title().contains(QStringLiteral("A walk-through")));
    EXPECT_TRUE(overlay().title().contains(QStringLiteral("step 1 of 4")));
    EXPECT_EQ(overlay().voice(), QStringLiteral("text only"));
    EXPECT_TRUE(overlay().controlsVisible());
    EXPECT_TRUE(overlay().waiting());
    EXPECT_FALSE(overlay().backEnabled());  // nothing before the first step
    // An overlay over the window, not the status bar: inside the window, above the status bar, wide.
    EXPECT_EQ(overlay().parentWidget(), window_.get());
    EXPECT_TRUE(window_->rect().contains(overlay().geometry()));
    EXPECT_LE(overlay().geometry().bottom(), window_->statusBar()->geometry().top());
    // Over the view, between the panels; a view too narrow to read it in (this fixture's is about 320 px
    // wide) leaves it over the whole window, on top of the panels.
    const QRect view = window_->centralWidget()->geometry(), box = overlay().geometry();
    if (view.width() >= 360) {
        EXPECT_TRUE(view.contains(box)) << "view " << view.x() << "," << view.y() << " " << view.width() << "x" << view.height() << "; narration "
                                        << box.x() << "," << box.y() << " " << box.width() << "x" << box.height();
        EXPECT_GE(box.width(), view.width() * 3 / 4);
    } else {
        EXPECT_GE(box.width(), window_->width() / 2);
        const QWidget* top = window_->childAt(box.center());
        EXPECT_TRUE(top == &overlay() || overlay().isAncestorOf(top));
    }
    QTest::qWait(150);
    EXPECT_TRUE(demos().isWaitingForPresenter());  // it keeps waiting: the presenter sets the pace
    EXPECT_EQ(finished.count(), 0);

    // Next: the step without narration passes by itself, the narrated calculation runs and then waits.
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 2; }));
    EXPECT_EQ(demos().currentStep(), 2);
    EXPECT_EQ(overlay().text(), QStringLiteral("The pressure field is calculated now."));
    EXPECT_EQ(overlay().provenance(), QStringLiteral("computed"));
    EXPECT_EQ(overlay().caption(), QStringLiteral("Field calculated in this run"));
    EXPECT_TRUE(overlay().backEnabled());
    // The provenance caption stays visible: in the overlay, and in the status bar once the calculation is done.
    EXPECT_TRUE(window_->statusBar()->currentMessage().contains(QStringLiteral("[computed] Field calculated in this run")));
    // Next from the overlay's own button; the older pause step is narrated by its text.
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 3; }));
    EXPECT_EQ(overlay().text(), QStringLiteral("The bright spot is the focus."));
    emit overlay().nextRequested();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_FALSE(overlay().isVisible());  // the narration ends with the run

    // The manifest says what was said, where the statement comes from and that there was no voice.
    const json j = manifest();
    ASSERT_EQ(j["steps"].size(), 4u);
    EXPECT_EQ(j["steps"][0]["narration"]["text"], "A planar array, focused at a point.");
    EXPECT_EQ(j["steps"][0]["narration"]["provenance"], "explanatory");
    EXPECT_EQ(j["steps"][2]["narration"]["provenance"], "computed");
    EXPECT_EQ(j["steps"][0]["narration"]["source"], "none");
    EXPECT_NE(j["steps"][0]["narration"]["reason"].get<std::string>().find("no voice was asked for"), std::string::npos);
    EXPECT_FALSE(j["steps"][1].contains("narration"));
    EXPECT_EQ(j["narration"]["voice"], "none");
    EXPECT_NE(j["narration"]["pacing"].get<std::string>().find("waits for the presenter's Next"), std::string::npos);
    for (const auto& step : j["steps"])
        EXPECT_EQ(step["outcome"], "done") << step["id"];

    // Narration is never required: without pacing the same sequence runs through, as before.
    demos().setPacing(DemoController::Pacing::None);
    QSignalSpy again(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return again.count() == 1; }));
    EXPECT_EQ(again.front().at(0).toString(), QStringLiteral("completed"));
    EXPECT_EQ(waiting.count(), 3);
}

// Back shows an earlier narrated step again; a calculation is not repeated and nothing is undone.
TEST_F(DemoWalkthroughTest, BackShowsAnEarlierStepAgainWithoutRepeatingACalculation)
{
    const DemoSequence s = sequenceOf(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kArray}}}, {"narration", "A planar array, focused at a point."}},
         {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}},
          {"narration", "The pressure field is calculated now."}, {"caption", {{"text", "Field calculated in this run"}, {"provenance", "computed"}}}},
         {{"id", "decibels"}, {"action", "visualization"}, {"params", {{"domain", "acoustics"}, {"quantity", "decibels"}}},
          {"narration", "In decibels the side lobes show."}, {"caption", {{"text", "The calculated field in decibels"}, {"provenance", "computed"}}}}});
    demos().setPacing(DemoController::Pacing::WaitForNext);
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s, nullptr, true));
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 1; }));
    EXPECT_FALSE(demos().canGoBack());
    demos().back();  // nothing to go back to: nothing happens
    EXPECT_EQ(demos().currentStep(), 0);
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 2; }));
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 3; }));
    EXPECT_EQ(demos().currentStep(), 2);
    const size_t jobs = window_->controller().jobs().jobs().size();
    const size_t objects = window_->controller().scene().objectCount();
    ASSERT_GE(jobs, 1u);

    // Back, from the overlay: the calculation step is shown again, with its narration and provenance.
    ASSERT_TRUE(demos().canGoBack());
    emit overlay().backRequested();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 4; }));
    EXPECT_EQ(demos().currentStep(), 1);
    EXPECT_EQ(overlay().text(), QStringLiteral("The pressure field is calculated now."));
    EXPECT_EQ(overlay().provenance(), QStringLiteral("computed"));
    // Nothing was calculated again and nothing was un-computed: the same jobs, the same project.
    EXPECT_EQ(window_->controller().jobs().jobs().size(), jobs);
    EXPECT_EQ(window_->controller().scene().objectCount(), objects);
    // Back again reaches the first step; Next walks forward over what has run, without running it again.
    demos().back();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 5; }));
    EXPECT_EQ(demos().currentStep(), 0);
    EXPECT_EQ(overlay().text(), QStringLiteral("A planar array, focused at a point."));
    EXPECT_FALSE(demos().canGoBack());
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 6; }));
    EXPECT_EQ(demos().currentStep(), 1);
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 7; }));
    EXPECT_EQ(demos().currentStep(), 2);
    EXPECT_EQ(window_->controller().jobs().jobs().size(), jobs);
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;

    // The manifest: each step once, done; and the two Backs, with what Back means.
    const json j = manifest();
    ASSERT_EQ(j["steps"].size(), 3u);
    for (const auto& step : j["steps"])
        EXPECT_EQ(step["outcome"], "done") << step["id"];
    ASSERT_EQ(j["navigation"].size(), 2u);
    EXPECT_EQ(j["navigation"][0]["action"], "back");
    EXPECT_EQ(j["navigation"][0]["from"], "decibels");
    EXPECT_EQ(j["navigation"][0]["to"], "field");
    EXPECT_EQ(j["navigation"][1]["to"], "open");
    EXPECT_NE(j["navigation"][0]["note"].get<std::string>().find("nothing is un-computed"), std::string::npos);
}

// Following the narration: each narrated step holds for its narration's duration; Next cuts a
// narration short, Pause holds the run, Stop ends it with the finished step still done.
TEST_F(DemoWalkthroughTest, FollowingTheNarrationHoldsEachStepForItsDuration)
{
    const DemoSequence s = sequenceOf({{{"id", "one"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "The scene tree."}},
                                       {{"id", "quick"}, {"action", "workspace"}, {"params", {{"panel", "properties"}}}},
                                       {{"id", "two"}, {"action", "pause"}, {"params", {{"text", "And the properties."}}}}});
    demos().setPacing(DemoController::Pacing::FollowNarration);
    const double hold = readingSeconds("The scene tree.");  // no voice: a reading time
    EXPECT_GE(hold, 2.0);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    QElapsedTimer clock;
    clock.start();
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return demos().isHolding(); }, 5000));
    EXPECT_EQ(demos().currentStep(), 0);
    EXPECT_EQ(overlay().text(), QStringLiteral("The scene tree."));
    EXPECT_FALSE(overlay().controlsVisible());  // an unattended run shows the narration without controls
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 30000));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed"));
    // Two narrated steps, each held for its narration: no sooner than both durations.
    EXPECT_GE(clock.elapsed(), static_cast<qint64>(2 * hold * 1000));
    EXPECT_EQ(waiting.count(), 0);  // a pause follows the narration too: nobody is waited for
    json j = manifest();
    EXPECT_GE(j["steps"][0]["seconds"].get<double>(), hold);
    EXPECT_LT(j["steps"][1]["seconds"].get<double>(), 1.0);  // the step that says nothing is not held
    EXPECT_GE(j["steps"][2]["seconds"].get<double>(), hold);
    EXPECT_EQ(j["steps"][0]["narration"]["timing"], "reading time of the text");
    // The second narration began after the first had been given its time.
    EXPECT_GE(j["steps"][2]["narration"]["startSeconds"].get<double>(), j["steps"][0]["narration"]["startSeconds"].get<double>() + hold);
    EXPECT_NE(j["narration"]["pacing"].get<std::string>().find("holds for the duration of its narration"), std::string::npos);

    // Next cuts the narration short; Pause holds the run where it is; Next goes on from a pause.
    QSignalSpy second(&demos(), &DemoController::runFinished);
    clock.restart();
    ASSERT_TRUE(demos().start(s, nullptr, true));
    ASSERT_TRUE(waitUntil([&] { return demos().isHolding() && demos().currentStep() == 0; }, 5000));
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return demos().isHolding() && demos().currentStep() == 2; }, 5000));
    EXPECT_LT(clock.elapsed(), static_cast<qint64>(hold * 1000));
    demos().pause();
    QTest::qWait(static_cast<int>(hold * 1000) + 900);
    EXPECT_TRUE(demos().isRunning());  // the narration ended, the run stays paused
    EXPECT_TRUE(demos().isPaused());
    EXPECT_EQ(second.count(), 0);
    demos().resume();
    ASSERT_TRUE(waitUntil([&] { return second.count() == 1; }, 10000));
    EXPECT_EQ(second.front().at(0).toString(), QStringLiteral("completed"));

    // Stop during a narration: the run is cancelled, the step whose action was done stays done.
    QSignalSpy third(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return demos().isHolding(); }, 5000));
    demos().stop();
    ASSERT_TRUE(waitUntil([&] { return third.count() == 1; }, 10000));
    EXPECT_EQ(third.front().at(0).toString(), QStringLiteral("cancelled"));
    j = manifest();
    EXPECT_EQ(j["steps"][0]["outcome"], "done");
    EXPECT_EQ(j["steps"][1]["outcome"], "skipped");
    EXPECT_FALSE(overlay().isVisible());
}

// (a) a recorded voice-over of the step, before (b) the synthesizer.
TEST_F(DemoWalkthroughTest, ARecordedVoiceOverIsUsedBeforeTheSynthesizer)
{
    const QString root = root_.path();
    writeWav(root + QStringLiteral("/demos/audio/walk/say.wav"), 0.4);
    demos().setResourceRoot(root);
    const DemoSequence s = sequenceOf(
        {{{"id", "say"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}},
          {"narration", {{"text", "A line a person recorded."}, {"audio", "demos/audio/walk/say.wav"}}}},
         {{"id", "plain"}, {"action", "workspace"}, {"params", {{"panel", "properties"}}}, {"narration", "A line without a recording."}}});
    demos().setVoice(true);
    demos().setPacing(DemoController::Pacing::FollowNarration);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    QStringList voices;
    QObject::connect(&demos(), &DemoController::narrationChanged, window_.get(), [&] { voices.append(overlay().voice()); });
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 60000));
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    const json j = manifest();
    // The recording: used as supplied, copied into the run folder, its own duration.
    const json recorded = j["steps"][0]["narration"];
    EXPECT_EQ(recorded["source"], "recorded");
    EXPECT_NEAR(recorded["seconds"].get<double>(), 0.4, 1e-3);
    EXPECT_EQ(recorded["timing"], "duration of the clip");
    const QString copy = runFolder() + QLatin1Char('/') + QString::fromStdString(recorded["file"].get<std::string>());
    ASSERT_TRUE(QFile::exists(copy)) << copy.toStdString();
    EXPECT_EQ(sha256OfFile(copy.toStdString()), sha256OfFile((root + QStringLiteral("/demos/audio/walk/say.wav")).toStdString()));
    ASSERT_EQ(voices.size(), 2);
    EXPECT_TRUE(voices[0].startsWith(QStringLiteral("voice: recorded"))) << voices[0].toStdString();
    // The step without a recording: the synthesizer when this machine has one, else none - and it says which.
    const json plain = j["steps"][1]["narration"];
    if (!tools_.synthesizer.empty()) {
        EXPECT_EQ(plain["source"], "synthesized");
        EXPECT_GT(plain["seconds"].get<double>(), 0.5);
        EXPECT_TRUE(QFile::exists(runFolder() + QLatin1Char('/') + QString::fromStdString(plain["file"].get<std::string>())));
        EXPECT_EQ(j["narration"]["voice"], "recorded and synthesized");
        EXPECT_NE(j["narration"]["statement"].get<std::string>().find("not a measurement"), std::string::npos);
        EXPECT_EQ(plain["engine"], "espeak-ng");
        EXPECT_TRUE(voices[1].startsWith(QStringLiteral("voice: synthesized (espeak-ng)"))) << voices[1].toStdString();
    } else {
        std::printf("[   NOTE   ] espeak-ng is not installed: the synthesized voice was not exercised\n");
        EXPECT_EQ(plain["source"], "none");
        EXPECT_EQ(j["narration"]["voice"], "recorded");
    }
    EXPECT_NE(j["narration"]["statement"].get<std::string>().find("supplied material"), std::string::npos);
    EXPECT_NE(j["applicationOutput"].get<std::string>().find("a recorded voice-over is supplied material"), std::string::npos);
    // A live run would speak them; this test has no player, and the overlay says so rather than staying silent about it.
    EXPECT_TRUE(voices[0].contains(QStringLiteral("not spoken"))) << voices[0].toStdString();
}

// (c) no recording and no synthesizer: the narration is shown only, and the manifest says so.
TEST_F(DemoWalkthroughTest, WithoutASynthesizerTheNarrationIsShownOnlyAndTheManifestSaysSo)
{
    demos().setVoiceTools({});  // a machine with none of the tools
    const DemoSequence s = sequenceOf({{{"id", "say"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "Shown, not spoken."}}});
    demos().setVoice(true);
    demos().setPacing(DemoController::Pacing::WaitForNext);
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s, nullptr, true));
    ASSERT_TRUE(waitUntil([&] { return waiting.count() == 1; }));
    EXPECT_TRUE(overlay().isVisible());
    EXPECT_EQ(overlay().text(), QStringLiteral("Shown, not spoken."));
    EXPECT_EQ(overlay().voice(), QStringLiteral("text only"));
    demos().next();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    const json j = manifest();
    EXPECT_EQ(j["status"], "completed");  // no voice is required for a demonstration to run
    EXPECT_EQ(j["steps"][0]["narration"]["source"], "none");
    const std::string reason = j["steps"][0]["narration"]["reason"];
    EXPECT_NE(reason.find("no voice command is configured and no speech synthesizer (espeak-ng) was found"), std::string::npos) << reason;
    EXPECT_NE(reason.find("shown on screen only"), std::string::npos) << reason;
    EXPECT_EQ(j["narration"]["voice"], "none");
    EXPECT_EQ(j["narration"]["synthesizer"], "not found");
    EXPECT_EQ(j["narration"]["withoutVoice"], 1);
}

// A configured voice command (any local speech engine) speaks before espeak-ng, each line once:
// a line it has spoken is kept by engine and text and not spoken again. A stand-in command is
// used here; no test depends on a real voice.
TEST_F(DemoWalkthroughTest, AConfiguredVoiceCommandSpeaksEachLineOnceAndIsNamedInTheManifest)
{
    const QString sh = QString::fromStdString(findProgram("sh"));
    ASSERT_FALSE(sh.isEmpty());
    // The stand-in "engine": writes a fixed clip for every line and notes each line it was asked for.
    const QString clip = root_.path() + QStringLiteral("/stand-in.wav"), log = root_.path() + QStringLiteral("/spoken.log");
    writeWav(clip, 0.3);
    const QString script = root_.path() + QStringLiteral("/engine.sh");
    {
        std::ofstream out(script.toStdString());
        out << "#!/bin/sh\n"
               "# $1 = clip, $2 = log, then either: line <text> <out>  or: batch <list>\n"
               "clip=$1; log=$2; shift 2\n"
               "if [ \"$1\" = line ]; then echo \"$2\" >> \"$log\"; case \"$2\" in *refuse*) exit 3;; esac; cp \"$clip\" \"$3\"; exit 0; fi\n"
               "tab=$(printf '\\t')\n"
               "echo \"$2\" >> \"$log.lists\"\n"
               "while IFS=\"$tab\" read -r out text; do echo \"$text\" >> \"$log\"; cp \"$clip\" \"$out\"; done < \"$2\"\n";
    }
    const auto spoken = [&] {
        QFile f(log);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts) : QStringList();
    };
    const auto command = [&](const QString& tail) { return QStringLiteral("%1 '%2' '%3' '%4' %5").arg(sh, script, clip, log, tail).toStdString(); };
    VoiceTools tools = demos().voiceTools();
    tools.voiceEngine = "stand-in-voice";
    tools.voiceCommand = command(QStringLiteral("line {text} {out}"));
    demos().setVoiceTools(tools);
    demos().setVoice(true);
    const DemoSequence s = sequenceOf({{{"id", "one"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "It's the first line."}},
                                       {{"id", "two"}, {"action", "workspace"}, {"params", {{"panel", "properties"}}}, {"narration", "The second line."}},
                                       {{"id", "again"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "It's the first line."}}});
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 60000));
    json j = manifest();
    // Each different line was spoken once, by the configured engine, and the manifest names it.
    EXPECT_EQ(spoken(), (QStringList{QStringLiteral("It's the first line."), QStringLiteral("The second line.")}));
    for (int k = 0; k < 3; ++k) {
        const json n = j["steps"][k]["narration"];
        EXPECT_EQ(n["source"], "synthesized") << k;
        EXPECT_EQ(n["engine"], "stand-in-voice") << k;
        EXPECT_NEAR(n["seconds"].get<double>(), 0.3, 1e-3);
        EXPECT_TRUE(QFile::exists(runFolder() + QLatin1Char('/') + QString::fromStdString(n["file"].get<std::string>())));
        EXPECT_FALSE(n.contains("cached"));
    }
    EXPECT_EQ(j["narration"]["engines"]["stand-in-voice"], 3);
    EXPECT_EQ(j["narration"]["voiceCommand"], "configured (stand-in-voice)");
    EXPECT_NE(j["narration"]["statement"].get<std::string>().find("configured voice engine 'stand-in-voice'"), std::string::npos);
    // Nothing of the command line, the cache or any other path is in the manifest.
    const std::string text = j.dump();
    EXPECT_EQ(text.find(root_.path().toStdString()), std::string::npos);
    EXPECT_EQ(text.find(cache_.path().toStdString()), std::string::npos);
    EXPECT_EQ(text.find("engine.sh"), std::string::npos);

    // A second run speaks nothing again: every line comes from the cache, and says so.
    QSignalSpy second(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return second.count() == 1; }, 60000));
    EXPECT_EQ(spoken().size(), 2);
    j = manifest();
    EXPECT_EQ(j["steps"][0]["narration"]["cached"], true);
    EXPECT_EQ(j["steps"][0]["narration"]["engine"], "stand-in-voice");

    // An engine that is slow to start takes all new lines in one start ({batch}).
    tools.voiceCommand = command(QStringLiteral("batch {batch}"));
    demos().setVoiceTools(tools);
    const DemoSequence more = sequenceOf({{{"id", "one"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "A third line."}},
                                          {{"id", "two"}, {"action", "workspace"}, {"params", {{"panel", "properties"}}}, {"narration", "The second line."}},
                                          {{"id", "three"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "A fourth line."}}});
    QSignalSpy third(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(more));
    ASSERT_TRUE(waitUntil([&] { return third.count() == 1; }, 60000));
    EXPECT_EQ(spoken().mid(2), (QStringList{QStringLiteral("A third line."), QStringLiteral("A fourth line.")}));  // only the new ones
    // The list of lines was the run's own, in its folder, not in the cache that runs at the same time
    // share; it is removed once spoken.
    {
        QFile lists(log + QStringLiteral(".lists"));
        ASSERT_TRUE(lists.open(QIODevice::ReadOnly));
        const QStringList used = QString::fromUtf8(lists.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        ASSERT_EQ(used.size(), 1);
        EXPECT_TRUE(used[0].startsWith(runFolder() + QLatin1Char('/'))) << used[0].toStdString();
        EXPECT_FALSE(used[0].startsWith(cache_.path()));
        EXPECT_FALSE(QFile::exists(used[0]));
    }
    j = manifest();
    for (int k = 0; k < 3; ++k)
        EXPECT_EQ(j["steps"][k]["narration"]["engine"], "stand-in-voice") << k;
    EXPECT_EQ(j["steps"][1]["narration"]["cached"], true);

    // A line the engine does not speak: reported with the step, and the next source takes over
    // (espeak-ng when this machine has it, else the text alone) - never silence without a reason.
    tools.voiceCommand = command(QStringLiteral("line {text} {out}"));
    demos().setVoiceTools(tools);
    const DemoSequence refused = sequenceOf({{{"id", "no"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "Please refuse this line."}}});
    QSignalSpy fourth(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(refused));
    ASSERT_TRUE(waitUntil([&] { return fourth.count() == 1; }, 60000));
    EXPECT_EQ(fourth.front().at(0).toString(), QStringLiteral("completed"));
    const json n = manifest()["steps"][0]["narration"];
    const std::string reason = n["reason"];
    EXPECT_NE(reason.find("the configured voice engine 'stand-in-voice' did not speak this line"), std::string::npos) << reason;
    EXPECT_NE(reason.find("exit 3"), std::string::npos) << reason;
    if (!tools_.synthesizer.empty()) {
        EXPECT_EQ(n["source"], "synthesized");
        EXPECT_EQ(n["engine"], "espeak-ng");
        EXPECT_NE(reason.find("espeak-ng was used instead"), std::string::npos) << reason;
    } else {
        EXPECT_EQ(n["source"], "none");
        EXPECT_NE(reason.find("shown on screen only"), std::string::npos) << reason;
    }
}

// Audio synchronization, notes in parts and subtitles (REQ-CHAT-20261128-043, RES-DEMO-017): a
// narration is placed in its step (delay, pause after), levelled and faded in the recording; a
// step's other sound is supplied material placed at the step; the narration is exported as
// SubRip subtitles on the video's clock; and none of it is needed for a demonstration to run.
TEST_F(DemoWalkthroughTest, NarrationIsPlacedLevelledAndExportedAsSubtitles)
{
    const QString root = root_.path();
    writeWav(root + QStringLiteral("/demos/audio/walk/bell.wav"), 0.5);
    writeWav(root + QStringLiteral("/voice.wav"), 0.4);
    demos().setResourceRoot(root);
    // A stand-in voice, so the clip's length is known and no engine is needed.
    VoiceTools tools = demos().voiceTools();
    tools.voiceEngine = "stand-in-voice";
    tools.voiceCommand = QStringLiteral("sh -c 'cp \"$0\" \"$1\"' '%1' {out} {text}").arg(root + QStringLiteral("/voice.wav")).toStdString();
    demos().setVoiceTools(tools);
    const DemoSequence s = sequenceOf(
        {{{"id", "say"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}},
          {"narration", {{"text", "After a moment, quietly."}, {"delay", 0.5}, {"pauseAfter", 0.4}, {"volume", 0.5}, {"fadeIn", 0.1}, {"fadeOut", 0.2}}},
          {"sounds", {{{"file", "demos/audio/walk/bell.wav"}, {"label", "a test tone (supplied)"}, {"offset", 0.25}, {"volume", 0.8}}}},
          {"notes", {{"text", "Slow down here."}, {"warnings", {"Words only."}}, {"keyResults", {"Nothing is computed in this step."}}, {"narrationSeconds", 0.2}}}},
         {{"id", "then"}, {"action", "workspace"}, {"params", {{"panel", "properties"}}}, {"narration", "And then the next thing."}}});
    demos().setVoice(true);
    demos().setVideo(true);
    demos().setFrameRate(10.0);
    demos().setPacing(DemoController::Pacing::FollowNarration);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 60000));
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    const json j = manifest();
    const json say = j["steps"][0], then = j["steps"][1];
    // Placed: the narration begins its delay after the step, and the step lasts through the clip and its pause.
    const json n = say["narration"];
    ASSERT_EQ(n["source"], "synthesized") << n.dump();
    EXPECT_NEAR(n["seconds"].get<double>(), 0.4, 1e-3);
    EXPECT_DOUBLE_EQ(n["delay"].get<double>(), 0.5);
    EXPECT_DOUBLE_EQ(n["pauseAfter"].get<double>(), 0.4);
    EXPECT_DOUBLE_EQ(n["volume"].get<double>(), 0.5);
    EXPECT_GE(say["seconds"].get<double>(), 0.5 + 0.4 + 0.4);
    EXPECT_GE(then["narration"]["startSeconds"].get<double>(), n["startSeconds"].get<double>() + 0.4 + 0.4);
    EXPECT_FALSE(then["narration"].contains("volume"));  // the defaults are not written
    // The author's suggested duration beside the real one, and a flag when the narration is longer.
    EXPECT_DOUBLE_EQ(n["suggestedSeconds"].get<double>(), 0.2);
    EXPECT_EQ(n["longerThanSuggested"], true);
    // The other sound: supplied, labelled, copied into the run folder, placed at the step.
    ASSERT_EQ(say["sounds"].size(), 1u);
    const json sound = say["sounds"][0];
    EXPECT_EQ(sound["source"], "supplied");
    EXPECT_EQ(sound["label"], "a test tone (supplied)");
    EXPECT_NEAR(sound["seconds"].get<double>(), 0.5, 1e-3);
    EXPECT_NEAR(sound["startSeconds"].get<double>(), n["startSeconds"].get<double>() - 0.5 + 0.25, 1e-6);
    EXPECT_TRUE(QFile::exists(runFolder() + QLatin1Char('/') + QString::fromStdString(sound["file"].get<std::string>())));
    // The notes in parts reach the presenter's record whole.
    ASSERT_EQ(j["notes"].size(), 1u);
    const std::string notes = j["notes"][0];
    EXPECT_NE(notes.find("say: Slow down here."), std::string::npos) << notes;
    EXPECT_NE(notes.find("Warning: Words only."), std::string::npos) << notes;
    EXPECT_NE(notes.find("Key result: Nothing is computed in this step."), std::string::npos) << notes;

    // Subtitles: the narration text, on the run's clock, in SubRip.
    ASSERT_EQ(j["captions"]["status"], "written") << j["captions"].dump();
    EXPECT_EQ(j["captions"]["file"], "narration.srt");
    EXPECT_EQ(j["captions"]["cues"], 2);
    // Never named after the video: a player would load "<id>.srt" or "<id>.subtitles.srt" beside
    // "<id>.mp4" by itself and draw the narration a second time (REQ-CHAT-20261129-003).
    EXPECT_FALSE(QFile::exists(runFolder() + QStringLiteral("/walk.srt")));
    EXPECT_FALSE(QFile::exists(runFolder() + QStringLiteral("/walk.subtitles.srt")));
    QFile srt(runFolder() + QStringLiteral("/narration.srt"));
    ASSERT_TRUE(srt.open(QIODevice::ReadOnly));
    const QStringList lines = QString::fromUtf8(srt.readAll()).split(QLatin1Char('\n'));
    ASSERT_GE(lines.size(), 7);
    EXPECT_EQ(lines[0], QStringLiteral("1"));
    EXPECT_TRUE(lines[1].contains(QStringLiteral(" --> ")));
    EXPECT_EQ(lines[2], QStringLiteral("After a moment, quietly."));
    EXPECT_EQ(lines[4], QStringLiteral("2"));
    EXPECT_EQ(lines[6], QStringLiteral("And then the next thing."));
    const auto seconds = [](const QString& stamp) {  // HH:MM:SS,mmm
        return stamp.mid(0, 2).toInt() * 3600 + stamp.mid(3, 2).toInt() * 60 + stamp.mid(6, 2).toInt() + stamp.mid(9, 3).toInt() / 1000.0;
    };
    EXPECT_NEAR(seconds(lines[1].section(QStringLiteral(" --> "), 0, 0)), n["startSeconds"].get<double>(), 2e-3);
    EXPECT_NEAR(seconds(lines[1].section(QStringLiteral(" --> "), 1, 1)), n["startSeconds"].get<double>() + 0.4, 2e-3);

    if (!tools_.encoder.empty()) {
        // The recording's sound: the narration faded and levelled, the sound at its level, each at its time.
        ASSERT_EQ(j["video"]["status"], "written") << j["video"].dump();
        EXPECT_EQ(j["video"]["narrationClips"], 3);
        const std::string arguments = j["video"]["arguments"].dump();
        EXPECT_NE(arguments.find("afade=t=in:st=0:d=0.100,afade=t=out:st=0.200:d=0.200,volume=0.500,adelay="), std::string::npos) << arguments;
        EXPECT_NE(arguments.find("volume=0.800,adelay=" + std::to_string(std::llround(sound["startSeconds"].get<double>() * 1000.0))), std::string::npos) << arguments;
    } else
        std::printf("[   NOTE   ] ffmpeg is not installed: the sound track was not assembled\n");

    // Narration is never required: a sequence that says nothing runs, and gets no subtitle file.
    const DemoSequence silent = sequenceOf({{{"id", "quiet"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}}});
    QSignalSpy second(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(silent));
    ASSERT_TRUE(waitUntil([&] { return second.count() == 1; }, 60000));
    EXPECT_EQ(second.front().at(0).toString(), QStringLiteral("completed"));
    const json quiet = manifest();
    EXPECT_FALSE(quiet.contains("captions"));
    EXPECT_NE(quiet["narration"]["statement"].get<std::string>().find("no narration"), std::string::npos);
    EXPECT_TRUE(QDir(runFolder()).entryList({QStringLiteral("*.srt")}).isEmpty());
}

// The recording engine captures the application's own output (REQ-CHAT-20261128-040,
// RES-DEMO-018): the whole workspace, or a clean presentation composition; the 3D viewport, the
// panels a step shows, the narration and a step's callouts are in the frames, and the index
// says which views each frame holds.
TEST_F(DemoWalkthroughTest, ARecordingShowsTheWholeWorkspaceOrACleanPresentationWithCallouts)
{
    const DemoSequence s = sequenceOf(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kArray}}}},
         {{"id", "layout"}, {"action", "workspace"}, {"params", {{"panel", "acoustics"}, {"docks", {"analysis"}}}}},
         {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}},
          {"narration", "The pressure field is calculated now."}, {"caption", {{"text", "Field calculated in this run"}, {"provenance", "computed"}}},
          {"annotations", {{{"x", 0.5}, {"y", 0.3}, {"text", "the field plane"}, {"anchor", "viewport"}}, {{"x", 0.08}, {"y", 0.08}, {"text", "top left"}}}}},
         {{"id", "after"}, {"action", "camera"}, {"params", {{"preset", "frame-all"}}}}});
    QDockWidget* scene = window_->findChild<QDockWidget*>(QStringLiteral("sceneDock"));
    ASSERT_TRUE(scene && scene->isVisible());
    ASSERT_TRUE(window_->menuBar()->isVisible());
    AnnotationOverlay& callouts = window_->annotationOverlay();
    EXPECT_FALSE(callouts.isVisible());
    demos().setFrameRate(10.0);

    const auto run = [&](DemoController::Composition composition, bool* cleanDuringRun, QPoint* marker) {
        demos().setComposition(composition);
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        const auto watch = QObject::connect(&demos(), &DemoController::stepFinished, window_.get(), [&, cleanDuringRun, marker](int index) {
            if (index != 2)
                return;
            // While the narrated calculation is shown: the layout of the composition, and the callouts.
            *cleanDuringRun = !window_->menuBar()->isVisible() && !scene->isVisible() &&
                              !window_->findChild<QDockWidget*>(QStringLiteral("presenterDock"))->isVisible();
            EXPECT_TRUE(callouts.isVisible());
            EXPECT_EQ(callouts.calloutCount(), 2);
            *marker = callouts.calloutPosition(0);
            // A viewport callout lies inside the viewport, a window callout where the window says.
            const QRect viewport(window_->viewport().mapTo(window_.get(), QPoint(0, 0)), window_->viewport().size());
            EXPECT_TRUE(viewport.contains(*marker));
            EXPECT_NEAR(callouts.calloutPosition(1).x(), 0.08 * window_->width(), 2.0);
        });
        EXPECT_TRUE(demos().start(s));
        EXPECT_TRUE(waitUntil([&] { return finished.count() == 1; }, 120000));
        QObject::disconnect(watch);
        EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
        return readJson(runFolder() + QStringLiteral("/frames/frames.json"));
    };

    // The whole workspace: menus and panels as they are.
    bool clean = true;
    QPoint marker;
    json frames = run(DemoController::Composition::Workspace, &clean, &marker);
    EXPECT_FALSE(clean);
    json j = manifest();
    EXPECT_NE(j["frames"]["composition"].get<std::string>().find("workspace"), std::string::npos);
    EXPECT_NE(j["frames"]["content"].get<std::string>().find("application's own window"), std::string::npos);
    // The index: which views each frame holds - the viewport and the panels the step showed.
    json during;
    QString file;
    for (const auto& f : frames["frames"])
        if (f["step"] == "field" && f.value("annotations", 0) == 2) {
            during = f;
            file = runFolder() + QStringLiteral("/frames/") + QString::fromStdString(f["frame"].get<std::string>());
        }
    ASSERT_TRUE(during.is_object()) << "a frame of the annotated step";
    const auto has = [](const json& views, const char* name) { return std::find(views.begin(), views.end(), name) != views.end(); };
    EXPECT_TRUE(has(during["views"], "viewport"));
    EXPECT_TRUE(has(during["views"], "acousticsDock"));
    EXPECT_TRUE(has(during["views"], "analysisDock"));
    EXPECT_FALSE(has(during["views"], "sceneDock"));  // the step's layout left it out
    EXPECT_EQ(during["narration"], true);
    // The callouts are in the picture: their markers' red is in the frame of their step, and gone
    // from the frame of the next step.
    const auto markerPixels = [](const QString& name) {
        const QImage image(name);
        int count = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) {
                const QColor c = image.pixelColor(x, y);
                if (c.red() > 180 && c.green() > 40 && c.green() < 80 && c.blue() < 60)
                    ++count;
            }
        return count;
    };
    QString afterwards;
    for (const auto& f : frames["frames"])
        if (f["step"] == "after" || f["step"] == "end")
            afterwards = runFolder() + QStringLiteral("/frames/") + QString::fromStdString(f["frame"].get<std::string>());
    ASSERT_FALSE(afterwards.isEmpty());
    EXPECT_GE(markerPixels(file) - markerPixels(afterwards), 400) << "two markers of a few hundred pixels each";
    EXPECT_TRUE(window_->rect().contains(marker));
    // Callouts belong to their step: gone when the next one begins and after the run.
    EXPECT_FALSE(callouts.isVisible());
    for (const auto& f : frames["frames"])
        if (f["step"] == "after") {
            EXPECT_FALSE(f.contains("annotations"));
        }

    // The presentation composition: the clean layout for the run, without the presenter's bar; the
    // panels the step shows are still there; the user's layout comes back afterwards.
    ASSERT_TRUE(window_->openProjectFile(QStringLiteral(RESONANT_SOURCE_DIR "/") + QString::fromLatin1(kArray)).ok());
    scene->show();
    QTest::qWait(50);
    ASSERT_TRUE(scene->isVisible());
    clean = false;
    frames = run(DemoController::Composition::Presentation, &clean, &marker);
    EXPECT_TRUE(clean);
    EXPECT_FALSE(window_->presenterMode());
    EXPECT_TRUE(window_->menuBar()->isVisible());
    EXPECT_TRUE(scene->isVisible());
    j = manifest();
    EXPECT_NE(j["frames"]["composition"].get<std::string>().find("presentation"), std::string::npos);
    bool panel = false;
    for (const auto& f : frames["frames"]) {
        EXPECT_FALSE(has(f["views"], "presenterDock")) << f["frame"];
        if (f["step"] == "field") {
            EXPECT_FALSE(has(f["views"], "sceneDock"));
            panel = panel || has(f["views"], "analysisDock");
        }
    }
    EXPECT_TRUE(panel) << "a panel the step shows is part of the clean composition";
    demos().setComposition(DemoController::Composition::Workspace);
    // A presenter already in presenter mode keeps the bar and the mode: the composition is not forced on them.
    window_->setPresenterMode(true);
    demos().setComposition(DemoController::Composition::Presentation);
    QSignalSpy third(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(sequenceOf({{{"id", "only"}, {"action", "camera"}, {"params", {{"preset", "frame-all"}}}}})));
    ASSERT_TRUE(waitUntil([&] { return third.count() == 1; }, 30000));
    EXPECT_TRUE(window_->presenterMode());
    window_->setPresenterMode(false);
}

// One run: a video of the application's own window with the narration in the picture and spoken.
TEST_F(DemoWalkthroughTest, OneRunWritesAVideoWithTheNarrationSpokenAndOnScreen)
{
    if (tools_.encoder.empty())
        GTEST_SKIP() << "ffmpeg is not installed: the video could not be assembled (AMissingEncoderIsReported covers that case)";
    const DemoSequence s = sequenceOf(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kArray}}}, {"narration", "A planar array, focused at a point."}},
         {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}},
          {"narration", "The pressure field is calculated now."}, {"caption", {{"text", "Field calculated in this run"}, {"provenance", "computed"}}}}});
    demos().setVideo(true);
    demos().setVoice(true);
    demos().setPacing(DemoController::Pacing::FollowNarration);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    QRect shown;
    bool assembling = false;
    QObject::connect(&demos(), &DemoController::stateChanged, window_.get(), [&] {
        assembling = assembling || demos().isAssembling();
        if (demos().currentStep() == 1 && overlay().isVisible())
            shown = overlay().geometry();  // where the overlay lay while the calculation was narrated
    });
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 180000));
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_TRUE(assembling);  // the video is assembled before the run is reported finished
    EXPECT_FALSE(demos().isAssembling());
    const json j = manifest();
    const json video = j["video"];
    ASSERT_EQ(video["status"], "written") << video.dump();
    const QString file = demos().videoPath();
    ASSERT_TRUE(QFile::exists(file));
    EXPECT_EQ(QFileInfo(file).fileName(), QStringLiteral("walk.mp4"));
    EXPECT_EQ(QFileInfo(file).absolutePath(), runFolder());
    EXPECT_EQ(video["bytes"].get<qint64>(), QFileInfo(file).size());
    EXPECT_EQ(video["sha256"], sha256OfFile(file.toStdString()));
    EXPECT_DOUBLE_EQ(video["fps"].get<double>(), 30.0);  // a video asked for without a frame rate gets one
    EXPECT_NE(video["narration"].get<std::string>().find("in the picture"), std::string::npos);
    EXPECT_DOUBLE_EQ(demos().frameRate(), 0.0);  // and the rate is the run's, not left behind

    // Pacing: the second narration began only after the first had been spoken.
    const json first = j["steps"][0]["narration"], second = j["steps"][1]["narration"];
    const bool voiced = !tools_.synthesizer.empty();
    EXPECT_EQ(first["source"], voiced ? "synthesized" : "none");
    EXPECT_GE(second["startSeconds"].get<double>(), first["startSeconds"].get<double>() + first["seconds"].get<double>());
    // And the video lasts until the last word has been said.
    EXPECT_GE(video["seconds"].get<double>(), second["startSeconds"].get<double>() + second["seconds"].get<double>());
    EXPECT_EQ(video["audio"], true);
    if (voiced) {
        // Each clip sits in the sound track at the time its step began.
        EXPECT_EQ(video["narrationClips"], 2);
        const std::string arguments = video["arguments"].dump();
        const long long ms = std::llround(second["startSeconds"].get<double>() * 1000.0);
        EXPECT_NE(arguments.find("adelay=" + std::to_string(ms) + ":all=1"), std::string::npos) << arguments;
        EXPECT_NE(arguments.find(second["file"].get<std::string>()), std::string::npos);
    } else
        std::printf("[   NOTE   ] espeak-ng is not installed: the video has the narration on screen and a silent sound track\n");
    // No private path in what the manifest records of the command.
    EXPECT_EQ(video["arguments"].dump().find(out_.path().toStdString()), std::string::npos);

    // The picture: frames of the window itself, and the narration overlay is in them.
    const json frames = readJson(runFolder() + QStringLiteral("/frames/frames.json"));
    ASSERT_TRUE(frames["frames"].is_array());
    QString before, during;
    for (const auto& f : frames["frames"]) {
        const QString name = runFolder() + QStringLiteral("/frames/") + QString::fromStdString(f["frame"].get<std::string>());
        if (f["step"] == "start" && before.isEmpty())
            before = name;
        if (f["step"] == "field")
            during = name;  // the last frame of the narrated calculation
    }
    ASSERT_FALSE(before.isEmpty());
    ASSERT_FALSE(during.isEmpty());
    const QImage plain(before), narrated(during);
    ASSERT_FALSE(narrated.isNull());
    EXPECT_EQ(narrated.size(), plain.size());
    // The overlay's panel is dark blue and most of the window wide: rows of it are in the narrated
    // frame, and none in the frame taken before anything was said.
    const auto panelRows = [](const QImage& image) {
        int rows = 0;
        for (int y = 0; y < image.height(); ++y) {
            int blue = 0;
            for (int x = 0; x < image.width(); x += 4) {
                const QColor c = image.pixelColor(x, y);
                if (c.red() < 60 && c.blue() > c.red() + 12 && c.blue() < 100)
                    ++blue;
            }
            if (blue * 4 > image.width() / 2)
                ++rows;
        }
        return rows;
    };
    EXPECT_GE(panelRows(narrated), 30) << "the narration overlay is in the frame";
    EXPECT_EQ(panelRows(plain), 0) << "and it was not there before the narration";
    EXPECT_TRUE(shown.isValid());

    // The file itself: H.264 picture, a sound track, as long as the manifest says.
    const QString probe = QString::fromStdString(findProgram("ffprobe"));
    if (!probe.isEmpty()) {
        QProcess p;
        p.start(probe, {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-show_entries"), QStringLiteral("stream=codec_name,codec_type:format=duration"),
                        QStringLiteral("-of"), QStringLiteral("json"), file});
        ASSERT_TRUE(p.waitForFinished(30000));
        const json info = json::parse(p.readAllStandardOutput().toStdString(), nullptr, false);
        ASSERT_TRUE(info.is_object());
        std::set<std::string> codecs;
        for (const auto& stream : info["streams"])
            codecs.insert(stream["codec_name"].get<std::string>());
        EXPECT_TRUE(codecs.count("h264"));
        EXPECT_TRUE(codecs.count("aac"));
        EXPECT_NEAR(std::stod(info["format"]["duration"].get<std::string>()), video["seconds"].get<double>(), 0.15);
    }
    // Inspected (REQ-CHAT-20261128-056): the application's own check holds every planned frame once and the sound
    // in step with the picture; the frame index has every frame once, in order; no frame is of one colour (what a
    // window that failed to draw leaves).
    const json checked = video["validated"];
    if (checked.value("by", std::string()) == "ffprobe") {
        EXPECT_TRUE(checked.value("ok", false)) << checked.dump();
        EXPECT_NEAR(checked["frames"].get<double>(), video["frames"].get<double>(), 1.0) << checked.dump();
        EXPECT_GT(checked["soundSeconds"].get<double>(), 0.0);
        EXPECT_NEAR(checked["soundSeconds"].get<double>(), checked["pictureSeconds"].get<double>(), 1.0 / 30.0 + 0.1);
    }
    EXPECT_TRUE(j["frames"]["check"].value("ok", false)) << j["frames"].dump();
    int blankFrames = 0;
    for (const auto& f : frames["frames"]) {
        const QImage image(runFolder() + QStringLiteral("/frames/") + QString::fromStdString(f["frame"].get<std::string>()));
        bool uniform = !image.isNull();
        for (int y = 0; uniform && y < image.height(); y += 8)
            for (int x = 0; uniform && x < image.width(); x += 8)
                uniform = image.pixel(x, y) == image.pixel(0, 0);
        blankFrames += uniform || image.isNull() ? 1 : 0;
    }
    EXPECT_EQ(blankFrames, 0);
}

// A missing or failing encoder is a stated result: the run is kept, the frames and clips are
// kept, and nothing pretends there is a video.
TEST_F(DemoWalkthroughTest, AMissingEncoderIsReportedAndTheFramesAreKept)
{
    const DemoSequence s = sequenceOf({{{"id", "say"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "Shown and recorded."}}});
    VoiceTools none = demos().voiceTools();
    none.encoder.clear();
    demos().setVoiceTools(none);
    demos().setVideo(true);
    demos().setFrameRate(10.0);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(s));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 30000));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed"));
    json j = manifest();
    EXPECT_EQ(j["video"]["requested"], true);
    EXPECT_EQ(j["video"]["status"], "not-assembled");
    EXPECT_NE(j["video"]["reason"].get<std::string>().find("ffmpeg was not found"), std::string::npos);
    EXPECT_TRUE(demos().videoPath().isEmpty());
    EXPECT_TRUE(QDir(runFolder()).entryList({QStringLiteral("*.mp4")}).isEmpty());
    // What a video would be made from is there.
    EXPECT_TRUE(QFile::exists(runFolder() + QStringLiteral("/frames/frames.json")));
    EXPECT_GE(j["frames"]["count"].get<int>(), 2);
    EXPECT_DOUBLE_EQ(demos().frameRate(), 10.0);  // a rate that was set stays set

    // An encoder that fails: reported with the status, and no half-written file is left.
    const std::string failing = findProgram("false");
    if (!failing.empty()) {
        none.encoder = failing;
        demos().setVoiceTools(none);
        QSignalSpy second(&demos(), &DemoController::runFinished);
        ASSERT_TRUE(demos().start(s));
        ASSERT_TRUE(waitUntil([&] { return second.count() == 1; }, 30000));
        EXPECT_EQ(second.front().at(0).toString(), QStringLiteral("completed"));
        j = manifest();
        EXPECT_EQ(j["video"]["status"], "failed");
        EXPECT_NE(j["video"]["reason"].get<std::string>().find("ffmpeg failed"), std::string::npos);
        EXPECT_TRUE(QDir(runFolder()).entryList({QStringLiteral("*.mp4")}).isEmpty());
    }
    // A run that does not complete gets no video, and says why.
    none.encoder = tools_.encoder;
    demos().setVoiceTools(none);
    const DemoSequence broken = sequenceOf({{{"id", "say"}, {"action", "workspace"}, {"params", {{"panel", "scene"}}}, {"narration", "Before it fails."}},
                                            {{"id", "fail"}, {"action", "open-project"}, {"params", {{"path", "examples/no-such-project.resonant"}}}}});
    QSignalSpy third(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(broken));
    ASSERT_TRUE(waitUntil([&] { return third.count() == 1; }, 30000));
    EXPECT_EQ(third.front().at(0).toString(), QStringLiteral("failed"));
    j = manifest();
    EXPECT_EQ(j["video"]["status"], "not-assembled");
    EXPECT_NE(j["video"]["reason"].get<std::string>().find("did not complete"), std::string::npos);
}

// A tour: several demonstrations one after the other, each an ordinary run; optional stops that
// do not exist are passed with the reason; recorded, the stops' videos are joined into one.
TEST_F(DemoWalkthroughTest, ATourWalksSeveralDemonstrationsAndRecordsEachStop)
{
    demos().setResourceRoot(smallLibrary(true));
    ASSERT_TRUE(demos().library().errors.empty()) << demos().library().errors.front();
    DemoStudioPanel& panel = window_->demoStudioPanel();
    EXPECT_EQ(panel.tourIds(), QStringList{QStringLiteral("small-tour")});
    EXPECT_FALSE(demos().startTour(QStringLiteral("no-such-tour")));

    // Unattended and recorded.
    const bool encoder = !tools_.encoder.empty();
    demos().setVideo(true);
    demos().setFrameRate(10.0);
    demos().setPacing(DemoController::Pacing::None);  // the pacing of a recording is tested with one demonstration
    QSignalSpy runs(&demos(), &DemoController::runFinished);
    QSignalSpy tours(&demos(), &DemoController::tourFinished);
    ASSERT_TRUE(demos().startTour(QStringLiteral("small-tour")));
    EXPECT_TRUE(demos().tourActive());
    EXPECT_FALSE(demos().startTour(QStringLiteral("small-tour")));  // one at a time
    ASSERT_TRUE(waitUntil([&] { return tours.count() == 1; }, 180000));
    EXPECT_EQ(tours.front().at(0).toString(), QStringLiteral("completed")) << tours.front().at(1).toString().toStdString();
    EXPECT_FALSE(demos().tourActive());
    EXPECT_EQ(runs.count(), 2);  // each stop is an ordinary run
    EXPECT_EQ(demos().outputDirectory(), out_.path());  // the tour's folder was the runs' only while it lasted
    const QString folder = QFileInfo(demos().tourManifestPath()).absolutePath();
    EXPECT_TRUE(folder.startsWith(out_.path()));
    const json tour = readJson(demos().tourManifestPath());
    ASSERT_TRUE(tour.is_object());
    EXPECT_EQ(tour["format"], kTourRunFormat);
    EXPECT_EQ(tour["tour"], "small-tour");
    EXPECT_EQ(tour["status"], "completed");
    ASSERT_EQ(tour["stops"].size(), 3u);
    EXPECT_EQ(tour["stops"][0]["demo"], "small-one");
    EXPECT_EQ(tour["stops"][0]["status"], "completed");
    // The optional stop that does not exist yet: passed, and the manifest says why.
    EXPECT_EQ(tour["stops"][1]["demo"], "not-written-yet");
    EXPECT_EQ(tour["stops"][1]["status"], "skipped");
    EXPECT_NE(tour["stops"][1]["message"].get<std::string>().find("not in this installation"), std::string::npos);
    EXPECT_EQ(tour["stops"][2]["demo"], "small-two");
    EXPECT_EQ(tour["stops"][2]["status"], "completed");
    for (int k : {0, 2}) {
        // Each stop has its own run manifest, which knows its place in the tour and begins with the introduction.
        const json run = readJson(folder + QLatin1Char('/') + QString::fromStdString(tour["stops"][k]["manifest"].get<std::string>()));
        ASSERT_TRUE(run.is_object()) << k;
        EXPECT_EQ(run["tour"]["id"], "small-tour");
        EXPECT_EQ(run["tour"]["stops"], 3);
        EXPECT_EQ(run["steps"][0]["id"], kTourIntroductionStep);
        EXPECT_EQ(run["steps"][0]["narration"]["text"], k == 0 ? "First, a small one." : "The second small one");
        EXPECT_EQ(run["steps"][1]["narration"]["text"], "The scene tree, on the left.");
        EXPECT_EQ(run["status"], "completed");
    }
    if (encoder) {
        // One video per stop, and the tour's: the stops' videos joined, nothing added.
        EXPECT_EQ(tour["video"]["status"], "written") << tour["video"].dump();
        ASSERT_EQ(tour["video"]["joined"].size(), 2u);
        const QString video = folder + QStringLiteral("/small-tour.mp4");
        ASSERT_TRUE(QFile::exists(video));
        EXPECT_EQ(tour["video"]["sha256"], sha256OfFile(video.toStdString()));
        for (const auto& part : tour["video"]["joined"])
            EXPECT_TRUE(QFile::exists(folder + QLatin1Char('/') + QString::fromStdString(part.get<std::string>())));
        const QString probe = QString::fromStdString(findProgram("ffprobe"));
        if (!probe.isEmpty()) {
            const auto seconds = [&](const QString& f) {
                QProcess p;
                p.start(probe, {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-show_entries"), QStringLiteral("format=duration"),
                                QStringLiteral("-of"), QStringLiteral("csv=p=0"), f});
                p.waitForFinished(30000);
                return p.readAllStandardOutput().trimmed().toDouble();
            };
            double parts = 0.0;
            for (const auto& part : tour["video"]["joined"])
                parts += seconds(folder + QLatin1Char('/') + QString::fromStdString(part.get<std::string>()));
            EXPECT_NEAR(seconds(video), parts, 0.5);  // as long as its stops together
        }
    } else {
        std::printf("[   NOTE   ] ffmpeg is not installed: the tour's video was not assembled\n");
        EXPECT_EQ(tour["video"]["status"], "not-assembled");
    }

    // Live, from Demo Studio: each stop is introduced, and the presenter walks through all of them.
    demos().setFrameRate(0.0);
    panel.setRecording(false);
    panel.setVoice(false);
    panel.setPace(0);  // step by step
    ASSERT_TRUE(panel.selectTour(QStringLiteral("small-tour")));
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    QSignalSpy live(&demos(), &DemoController::tourFinished);
    QStringList said;
    QObject::connect(&demos(), &DemoController::narrationChanged, window_.get(), [&](int, const QString& text) { said.append(text); });
    ASSERT_TRUE(panel.runTour(true, false));
    for (int expected = 1; expected <= 4; ++expected) {
        ASSERT_TRUE(waitUntil([&] { return waiting.count() == expected; }, 30000)) << expected;
        EXPECT_TRUE(overlay().isVisible());
        demos().next();
    }
    ASSERT_TRUE(waitUntil([&] { return live.count() == 1; }, 30000));
    EXPECT_EQ(live.front().at(0).toString(), QStringLiteral("completed"));
    EXPECT_EQ(said, (QStringList{QStringLiteral("First, a small one."), QStringLiteral("The scene tree, on the left."), QStringLiteral("The second small one"),
                                 QStringLiteral("The scene tree, on the left.")}));
    EXPECT_TRUE(panel.statusText().contains(QStringLiteral("Tour finished: completed"))) << panel.statusText().toStdString();

    // Stop ends a tour at the stop it is in.
    QSignalSpy stopped(&demos(), &DemoController::tourFinished);
    ASSERT_TRUE(panel.runTour(true, false));
    ASSERT_TRUE(waitUntil([&] { return demos().isWaitingForPresenter(); }, 30000));
    demos().stop();
    ASSERT_TRUE(waitUntil([&] { return stopped.count() == 1; }, 30000));
    EXPECT_EQ(stopped.front().at(0).toString(), QStringLiteral("cancelled"));
    EXPECT_EQ(readJson(demos().tourManifestPath())["stops"].size(), 1u);
}

// The standard applies to the bundled demonstrations: one of them walked step by step from Demo
// Studio, every narration shown in order; and the bundled tour is offered.
TEST_F(DemoWalkthroughTest, ABundledDemonstrationIsWalkedStepByStepFromDemoStudio)
{
    DemoStudioPanel& panel = window_->demoStudioPanel();
    EXPECT_TRUE(panel.tourIds().contains(QStringLiteral("standard-tour")));
    EXPECT_EQ(panel.pace(), 0);  // step by step is how Demo Studio walks a demonstration
    ASSERT_TRUE(panel.selectProfile(QStringLiteral("demo-b-acoustic-focusing")));
    const LoadedDemo* demo = demos().library().find("demo-b-acoustic-focusing");
    ASSERT_NE(demo, nullptr);
    QStringList expected;
    for (const DemoStep& step : demo->sequence.steps)
        if (!narrationText(step).empty())
            expected.append(QString::fromStdString(narrationText(step)));
    ASSERT_GE(expected.size(), 5);
    panel.setVoice(false);
    QStringList said, provenances;
    QObject::connect(&demos(), &DemoController::narrationChanged, window_.get(), [&](int, const QString& text, const QString& provenance) {
        said.append(text);
        provenances.append(provenance);
    });
    QSignalSpy waiting(&demos(), &DemoController::waitingForPresenter);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(panel.run(true, false));
    int answered = 0;
    ASSERT_TRUE(waitUntil(
        [&] {
            if (waiting.count() > answered) {
                // What is on screen is the step's narration, and the audience can read it.
                EXPECT_TRUE(overlay().isVisible());
                EXPECT_EQ(overlay().text(), said.back());
                answered = waiting.count();
                demos().next();
            }
            return finished.count() == 1;
        },
        300000));
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_EQ(said, expected);
    EXPECT_EQ(answered, expected.size());  // every narrated step waited for Next
    EXPECT_TRUE(provenances.contains(QStringLiteral("idealized")));  // the model's idealization is on screen with its result
    for (const StepRun& s : demos().lastRun().steps)
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
}

// The frame clock (RES-DEMO-019, REQ-CHAT-20261128-041): the same configuration, run from a fresh
// application, gives the same frames at the same times with the same pictures and the same results -
// also when every frame takes longer to render than it lasts (an offline render drops nothing).
TEST_F(DemoWalkthroughTest, OnTheFrameClockTheSameConfigurationGivesTheSameFramesHoweverSlowlyTheyAreRendered)
{
    const json steps = {
        {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kArray}}}, {"narration", "A planar array."}},
        {{"id", "stage"}, {"action", "workspace"}, {"params", {{"panel", "viewport"}, {"only", true}, {"docks", json::array()}}}},
        {{"id", "turn"}, {"action", "camera"}, {"params", {{"preset", "frame-all"}, {"yaw", 35}, {"pitch", 25}}}},
        {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}},
         {"narration", "Its field, calculated."}, {"caption", {{"text", "Field calculated in this run"}, {"provenance", "computed"}}}},
        {{"id", "wave"}, {"action", "visualization"}, {"params", {{"domain", "acoustics"}, {"quantity", "instantaneous"}, {"animate", true}}},
         {"narration", "The pressure swings."}},
        {{"id", "still"}, {"action", "visualization"}, {"params", {{"domain", "acoustics"}, {"animate", false}}}}};
    const double fps = 8.0;
    const auto record = [&](bool slowly) {
        window_->resize(800, 500);  // small frames: quick to draw and save
        QTest::qWait(50);
        demos().setFrameRate(fps);
        demos().setClock(RecordingClock::Frames);
        demos().setPacing(DemoController::Pacing::FollowNarration);
        demos().setComposition(DemoController::Composition::Presentation);
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        // Slower than real time: every frame takes longer to render than the eighth of a second it lasts.
        const QMetaObject::Connection slow =
            slowly ? QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [] { QThread::msleep(100); }) : QMetaObject::Connection();
        EXPECT_TRUE(demos().start(sequenceOf(steps)));
        EXPECT_TRUE(waitUntil([&] { return finished.count() == 1; }, 240000));
        QObject::disconnect(slow);
        EXPECT_EQ(finished.value(0).value(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
        return std::pair{manifest(), readJson(runFolder() + QStringLiteral("/frames/frames.json"))};
    };
    const auto [first, firstFrames] = record(false);
    const QString firstFolder = runFolder();
    freshWindow();
    const auto [second, frames] = record(true);
    ASSERT_NE(runFolder(), firstFolder);

    // Reproduced: frame for frame, picture for picture, result for result.
    const RecordingComparison c = compareRecordings(first, firstFrames, second, frames);
    std::string why;
    for (const std::string& d : c.differences)
        why += d + "\n";
    EXPECT_TRUE(c.reproduced) << why;
    ASSERT_GT(c.frames, 25);
    EXPECT_EQ(c.identicalPictures, c.frames);
    // Frame k at k / 8 s, exactly, and every frame says from where and what it showed.
    const json& list = frames["frames"];
    std::map<std::string, std::vector<size_t>> ofStep;
    for (size_t k = 0; k < list.size(); ++k) {
        EXPECT_EQ(list[k]["seconds"].get<double>(), static_cast<double>(k) / fps) << k;
        EXPECT_TRUE(list[k].contains("camera") && list[k].contains("sha256")) << k;
        ofStep[list[k]["step"].get<std::string>()].push_back(k);
    }
    EXPECT_EQ(second["frames"]["clock"], "frames");
    // Rendered more slowly than real time, without dropping a frame: the same frames, only later.
    const json timing = second["reproduction"]["timing"];
    std::printf("[   NOTE   ] %zu frames (%.2f s of picture), rendered in %.1f s and, slowed, in %.1f s\n", list.size(), timing["seconds"].get<double>(),
                first["reproduction"]["timing"]["wallSeconds"].get<double>(), timing["wallSeconds"].get<double>());
    EXPECT_GT(timing["wallSeconds"].get<double>(), timing["seconds"].get<double>());
    EXPECT_EQ(timing["frames"].get<size_t>(), list.size());
    // Every step is in the picture: an instant one in exactly one frame, a narrated one for as long as its
    // narration holds it. The calculation took time on the machine and none on the run's clock.
    EXPECT_EQ(ofStep["stage"].size(), 1u);
    EXPECT_EQ(ofStep["turn"].size(), 1u);
    EXPECT_EQ(ofStep["still"].size(), 1u);
    const json& stepsRun = second["steps"];
    const double fieldStart = stepsRun[3]["narration"]["startSeconds"].get<double>(), waveStart = stepsRun[4]["narration"]["startSeconds"].get<double>();
    EXPECT_DOUBLE_EQ(fieldStart, list[ofStep["field"].front()]["seconds"].get<double>());
    EXPECT_DOUBLE_EQ(waveStart - fieldStart, ofStep["field"].size() / fps);
    EXPECT_GE(waveStart - fieldStart, stepsRun[3]["narration"]["seconds"].get<double>());
    EXPECT_GT(stepsRun[3]["seconds"].get<double>(), 0.0);  // the calculation's own time, on the machine
    // The animation moved with the frames, the same way in both runs: consecutive pictures differ.
    const std::vector<size_t>& wave = ofStep["wave"];
    ASSERT_GE(wave.size(), 4u);
    EXPECT_NE(list[wave[1]]["sha256"], list[wave[2]]["sha256"]);
    EXPECT_NE(list[wave[2]]["sha256"], list[wave[3]]["sha256"]);

    // What the run depends on.
    const json r = second["reproduction"];
    EXPECT_EQ(r["clock"]["name"], "frames");
    EXPECT_EQ(r["configuration"]["sequence"]["sha256"].get<std::string>().size(), 64u);
    EXPECT_EQ(r["configuration"]["composition"], "presentation");
    EXPECT_EQ(r["application"]["version"], resonant::kApplicationVersion);
    bool solver = false, project = false, keyframe = false, animated = false;
    for (const auto& s : r["solvers"])
        solver = solver || (s["domain"] == "acoustics" && !s["solver"].get<std::string>().empty() && !s["version"].get<std::string>().empty() &&
                            s["results"].get<int>() >= 1);
    for (const auto& d : r["datasets"])
        project = project || (d["role"] == "project" && d["sha256"] == sha256OfFile(RESONANT_SOURCE_DIR "/" + std::string(kArray)));
    for (const auto& k : r["camera"])
        keyframe = keyframe || (k["step"] == "turn" && std::abs(k["camera"]["yaw"].get<double>() - 35.0) < 1e-9);
    for (const auto& v : r["visualization"])
        animated = animated || (v["step"] == "wave" && v["settings"]["animate"] == true);
    EXPECT_TRUE(solver) << r["solvers"].dump();
    EXPECT_TRUE(project) << r["datasets"].dump();
    EXPECT_TRUE(keyframe) << r["camera"].dump();
    EXPECT_TRUE(animated) << r["visualization"].dump();
    EXPECT_TRUE(r["seeds"].is_array());
    ASSERT_FALSE(r["nondeterminism"].empty());
    EXPECT_NE(r["nondeterminism"].dump().find("dates"), std::string::npos);
    // The animation follows its own timer again once the run is over.
    EXPECT_FALSE(window_->acoustics().frameLocked());
}

// Recording quality and the presentation package (RES-DEMO-020, REQ-CHAT-20261128-042): a profile
// sets the picture and the encoder, the video is checked against what was asked for, the progress is
// reported, the package stands on its own, and a stopped encoding leaves no video behind.
TEST_F(DemoWalkthroughTest, ARecordingProfileMakesTheVideoItIsCheckedAndThePackageStandsAlone)
{
    if (tools_.encoder.empty())
        GTEST_SKIP() << "ffmpeg is not installed: no video can be encoded (AMissingEncoderIsReported covers that case)";
    const json steps = {
        {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kArray}}}, {"narration", "A planar array of emitters."},
         {"notes", {{"text", "Point at the array first."}}}},
        {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}},
         {"narration", "The pressure field is calculated now."}, {"caption", {{"text", "Field calculated in this run"}, {"provenance", "computed"}}}},
        {{"id", "shot"}, {"action", "capture"}, {"params", {{"name", "field.png"}, {"target", "viewport"}}}},
        {{"id", "numbers"}, {"action", "export"}, {"params", {{"method", "SceneService/GetSceneSnapshot"}, {"file", "scene.json"}}}}};
    const RecordingProfile* preview = findRecordingProfile("preview");
    ASSERT_NE(preview, nullptr);
    const QSize before = window_->size();
    demos().setVideo(true);
    demos().setPacing(DemoController::Pacing::FollowNarration);
    demos().setRecordingProfile(preview);
    demos().setClock(RecordingClock::Frames);  // a single setting changed after the profile
    demos().setPackage(true);
    EXPECT_EQ(demos().frameRate(), preview->fps);
    EXPECT_EQ(demos().encoding().crf, preview->encoder.crf);
    // What the recording reports while it runs: frames against the estimate, then the encoding.
    int lastFrame = 0, target = 0;
    bool counting = true, encoded = false;
    QSize during;
    const auto watch = QObject::connect(&demos(), &DemoController::recordingProgress, window_.get(), [&] {
        const DemoController::RecordingStatus& s = demos().recordingStatus();
        if (s.recording) {
            counting = counting && s.frame >= lastFrame;
            lastFrame = s.frame;
            target = s.targetFrames;
            during = window_->size();
        }
        encoded = encoded || (s.encoding && s.encodedFraction >= 0.0);
    });
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(sequenceOf(steps)));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 240000));
    QObject::disconnect(watch);
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_TRUE(counting);
    EXPECT_TRUE(encoded);
    EXPECT_GT(target, 10);
    EXPECT_EQ(during, QSize(preview->width, preview->height)) << "recorded at the profile's size";
    // Given its size back afterwards: the width the recording changed exactly; the height is at least
    // what it was (panels that gained results during the run may need more).
    EXPECT_TRUE(waitUntil([&] { return window_->width() == before.width(); }, 3000)) << window_->width() << " x " << window_->height();
    EXPECT_GE(window_->height(), before.height());
    EXPECT_NE(window_->size(), QSize(preview->width, preview->height));

    const json j = manifest();
    const json video = j["video"];
    ASSERT_EQ(video["status"], "written") << video.dump();
    EXPECT_EQ(video["size"], json::array({preview->width, preview->height}));
    EXPECT_EQ(video["fps"].get<double>(), preview->fps);
    const std::string arguments = video["arguments"].dump();
    EXPECT_NE(arguments.find("\"-crf\",\"28\""), std::string::npos) << arguments;
    EXPECT_NE(arguments.find("\"-preset\",\"veryfast\""), std::string::npos) << arguments;
    EXPECT_NE(arguments.find(".partial.mp4"), std::string::npos) << "written under a temporary name";
    EXPECT_FALSE(QFile::exists(runFolder() + QStringLiteral("/walk.partial.mp4")));
    // Checked, not assumed: the file holds what was asked for.
    const json checked = video["validated"];
    if (findProgram("ffprobe").empty())
        EXPECT_NE(checked["reason"].get<std::string>().find("ffprobe"), std::string::npos);
    else {
        EXPECT_EQ(checked["ok"], true) << checked.dump();
        EXPECT_EQ(checked["codec"], "h264");
        EXPECT_EQ(checked["size"], json::array({preview->width, preview->height}));
        EXPECT_NEAR(checked["fps"].get<double>(), preview->fps, 1e-6);
        EXPECT_NEAR(checked["seconds"].get<double>(), video["seconds"].get<double>(), 0.2);
    }
    // What the recording was made with and how it went.
    const json r = j["recording"];
    EXPECT_EQ(r["profile"]["id"], "preview");
    EXPECT_EQ(r["size"]["requested"], json::array({preview->width, preview->height}));
    EXPECT_EQ(r["size"]["rendered"], json::array({preview->width, preview->height}));
    EXPECT_EQ(r["clock"], "frames");
    EXPECT_EQ(r["encoder"]["crf"], preview->encoder.crf);
    EXPECT_TRUE(r["antialiasing"].contains("viewport"));
    EXPECT_EQ(r["renderQuality"]["name"], preview->renderQuality);
    EXPECT_EQ(r["diagnostics"]["frames"].get<size_t>(), j["frames"]["count"].get<size_t>());
    EXPECT_GT(r["diagnostics"]["renderMillisecondsMean"].get<double>(), 0.0);
    EXPECT_GT(r["diagnostics"]["encodeSeconds"].get<double>(), 0.0);
    EXPECT_TRUE(r["errors"].empty()) << r["errors"].dump();
    EXPECT_EQ(demos().recordingStatus().outputBytes, video["bytes"].get<qint64>());
    EXPECT_NE(j["reproduction"]["commandLine"].get<std::string>().find("--recording-profile preview"), std::string::npos);

    // The package: copies of what an audience and a reviewer need.
    const QString package = demos().packagePath();
    ASSERT_FALSE(package.isEmpty());
    EXPECT_EQ(j["package"]["status"], "written") << j["package"].dump();
    EXPECT_FALSE(QFile::exists(package + QStringLiteral("/walk.srt"))) << "a player would draw the narration a second time";
    for (const char* file : {"walk.mp4", "narration.srt", "thumbnail.png", "run-manifest.json", "presentation.json", "results.md", "REPRODUCE.md",
                             "presenter-notes.md", "screenshots/field.png", "data/scene.json"})
        EXPECT_TRUE(QFile::exists(package + QLatin1Char('/') + QString::fromLatin1(file))) << file;
    EXPECT_EQ(sha256OfFile((package + QStringLiteral("/walk.mp4")).toStdString()), video["sha256"].get<std::string>());
    EXPECT_LE(QImage(package + QStringLiteral("/thumbnail.png")).width(), 640);
    const json presentation = readJson(package + QStringLiteral("/presentation.json"));
    EXPECT_EQ(presentation["format"], "resonant.presentation-package");
    EXPECT_EQ(presentation["demonstration"]["id"], "walk");
    EXPECT_EQ(presentation["video"]["size"], json::array({preview->width, preview->height}));
    EXPECT_EQ(presentation["application"]["version"], resonant::kApplicationVersion);
    EXPECT_EQ(presentation["provenance"]["captions"][0]["provenance"], "computed");
    EXPECT_FALSE(presentation["solvers"].empty());
    const auto text = [&](const char* name) {
        QFile f(package + QLatin1Char('/') + QString::fromLatin1(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll().toStdString() : std::string();
    };
    EXPECT_NE(text("results.md").find("Field calculated in this run | computed"), std::string::npos);
    EXPECT_NE(text("REPRODUCE.md").find("--recording-profile preview"), std::string::npos);
    EXPECT_NE(text("REPRODUCE.md").find("--compare-demo-runs"), std::string::npos);
    EXPECT_NE(text("presenter-notes.md").find("Point at the array first."), std::string::npos);
    EXPECT_EQ(readJson(package + QStringLiteral("/run-manifest.json"))["package"]["status"], "written");
    // Standing alone: nothing in it names the run folder, and its video plays without it.
    for (const char* name : {"presentation.json", "REPRODUCE.md", "results.md", "run-manifest.json"})
        EXPECT_EQ(text(name).find(out_.path().toStdString()), std::string::npos) << name;
    const QString moved = out_.path() + QStringLiteral("/kept-package");
    ASSERT_TRUE(QDir().rename(package, moved));
    ASSERT_TRUE(QDir(runFolder()).removeRecursively());
    EXPECT_GT(QFileInfo(moved + QStringLiteral("/walk.mp4")).size(), 0);
    EXPECT_FALSE(readJson(moved + QStringLiteral("/presentation.json")).is_null());

    // Stopped while the video is encoded: no video, under either name; the frames stay.
    bool stopped = false;
    const auto stopper = QObject::connect(&demos(), &DemoController::recordingProgress, window_.get(), [&] {
        if (demos().recordingStatus().encoding && !stopped) {
            stopped = true;
            QTimer::singleShot(0, &demos(), [&] { demos().stop(); });
        }
    });
    QSignalSpy second(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().start(sequenceOf(json::array({steps[0]}))));
    ASSERT_TRUE(waitUntil([&] { return second.count() == 1; }, 120000));
    QObject::disconnect(stopper);
    ASSERT_TRUE(stopped);
    const json cancelled = manifest();
    EXPECT_EQ(cancelled["video"]["status"], "cancelled") << cancelled["video"].dump();
    EXPECT_FALSE(QFile::exists(runFolder() + QStringLiteral("/walk.mp4")));
    EXPECT_FALSE(QFile::exists(runFolder() + QStringLiteral("/walk.partial.mp4")));
    EXPECT_TRUE(QFile::exists(runFolder() + QStringLiteral("/frames/frames.json")));
    EXPECT_NE(cancelled["package"].value("status", std::string()), "written");
    demos().setRecordingProfile(nullptr);
    EXPECT_EQ(demos().frameRate(), 0.0);  // the defaults again
    EXPECT_EQ(demos().clock(), RecordingClock::Wall);
}

// Demo Studio offers the profiles and the package, and says what the recording did.
TEST_F(DemoWalkthroughTest, DemoStudioRecordsWithAProfileAndSaysHowItWent)
{
    if (tools_.encoder.empty())
        GTEST_SKIP() << "ffmpeg is not installed";
    demos().setResourceRoot(smallLibrary(false));
    DemoStudioPanel& panel = window_->demoStudioPanel();
    panel.refresh();
    ASSERT_TRUE(panel.selectProfile(QStringLiteral("small-one")));
    for (const RecordingProfile& p : recordingProfiles())
        EXPECT_TRUE(panel.selectRecordingProfile(QString::fromStdString(p.id))) << p.id;
    ASSERT_TRUE(panel.selectRecordingProfile(QStringLiteral("preview")));
    panel.setRecording(true);
    panel.setPackage(true);
    panel.setPace(1);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    QString during;
    const auto watch = QObject::connect(&demos(), &DemoController::recordingProgress, window_.get(), [&] {
        if (demos().recordingStatus().recording)
            during = panel.recordingStatusText();
    });
    ASSERT_TRUE(panel.run(false, false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 120000));
    QObject::disconnect(watch);
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_TRUE(during.startsWith(QStringLiteral("Recording: frame"))) << during.toStdString();
    EXPECT_FALSE(demos().packagePath().isEmpty());
    const QString after = panel.recordingStatusText();
    EXPECT_TRUE(after.startsWith(QStringLiteral("Recorded "))) << after.toStdString();
    EXPECT_TRUE(after.contains(QStringLiteral("package: written"))) << after.toStdString();
    EXPECT_EQ(manifest()["recording"]["profile"]["id"], "preview");
    // Without a recording the profile is not applied: the defaults come back.
    panel.setRecording(false);
    QSignalSpy plain(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(panel.run(false, false));
    ASSERT_TRUE(waitUntil([&] { return plain.count() == 1; }, 60000));
    EXPECT_EQ(demos().frameRate(), 0.0);
    EXPECT_TRUE(manifest()["recording"].is_null() || manifest()["recording"].empty());
}

// The Electric Bell's presentation on the frame clock (RES-DEMO-019, REQ-CHAT-20261128-042): its
// segment lasts as many frames as it is written to last, however slowly the frames are drawn, and its
// own timer does not move it meanwhile.
TEST_F(DemoWalkthroughTest, OnTheFrameClockTheBellsPresentationMovesWithTheFrames)
{
    const json steps = {
        {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/conversion/electric-bell.resonant"}}}},
        {{"id", "stage"}, {"action", "workspace"}, {"params", {{"panel", "viewport"}, {"only", true}, {"docks", json::array()}}}},
        {{"id", "prepare"}, {"action", "bell"}, {"params", {{"op", "prepare"}}}, {"timeoutSeconds", 600}},
        {{"id", "await"}, {"action", "bell"}, {"params", {{"op", "await"}, {"part", "preview"}}}, {"timeoutSeconds", 600}},
        {{"id", "overview"}, {"action", "bell"}, {"params", {{"op", "show"}, {"scene", "strike"}, {"clock", "strike"}, {"time", -0.006}}}},
        {{"id", "approach"}, {"action", "bell"}, {"params", {{"op", "play"}, {"clock", "strike"}, {"seconds", 1.0}, {"from", -0.006}, {"to", 0.0}}}}};
    BellPresentationController& bell = window_->bellPresentation();
    // The segments as written: other tests of this process play them faster (RESONANT_WAVE_PLAYBACK_SCALE).
    const double scale = bell.segmentTimeScale();
    bell.setSegmentTimeScale(1.0);
    window_->resize(800, 500);
    demos().setFrameRate(8.0);
    demos().setClock(RecordingClock::Frames);
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    // Slower than real time; and while the segment plays, its own timer must not move it.
    bool lockedWhilePlaying = true;
    const auto slow = QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [&] {
        lockedWhilePlaying = lockedWhilePlaying && (!bell.segmentActive() || bell.frameLocked());
        QThread::msleep(100);
    });
    ASSERT_TRUE(demos().start(sequenceOf(steps)));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 600000));
    QObject::disconnect(slow);
    ASSERT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_TRUE(lockedWhilePlaying);
    EXPECT_FALSE(bell.frameLocked()) << "its timer moves it again after the run";
    // One second of playback at 8 frames per second: 8 frames, the last at the segment's end.
    const json frames = readJson(runFolder() + QStringLiteral("/frames/frames.json"));
    int approach = 0;
    for (const auto& f : frames["frames"])
        approach += f["step"] == "approach" ? 1 : 0;
    EXPECT_EQ(approach, 8);
    EXPECT_NEAR(bell.time(), 0.0, 1e-12);
    bell.setSegmentTimeScale(scale);
}

