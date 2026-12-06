// The Electric Bell demonstration in the real main window (REQ-CHAT-20261128-070, -048,
// RES-BELLDEMO-001..010): the struck hand bell's demonstration runs from the interface to
// completion, every number its narration states agrees with the run, a narration that states
// another number fails its step, and the presentation draws the calculated state (the clapper
// and the bell from the strike's record and the ringing, the sound from the ringing's field,
// the beam from the chain driven by the bell), and the bell's computed sound is written.
//
// The struck bell takes tens of seconds; the session keeps one result per configuration, so
// the cases after the first that needs it show the same calculation.
//
// The demonstration's segments are played five hundred times faster (the documented hook
// RESONANT_WAVE_PLAYBACK_SCALE): the same code paths, no simulated time or result changes.
#include "BellPresentationController.h"
#include "DemoController.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "ViewportWidget.h"
#include "render/ScalarMeshLayer.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QMessageBox>
#include <QPainter>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <cstdio>
#include <fstream>
#include <functional>
#include <mutex>
#include <optional>

using namespace resonant;
using namespace resonant::demo;

namespace {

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

class ElectricBellDemo : public ::testing::Test {
protected:
    void SetUp() override
    {
        qputenv("RESONANT_WAVE_PLAYBACK_SCALE", "500");
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1280, 800);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        window_->demos().setOutputDirectory(out_.path());
    }
    void TearDown() override
    {
        if (!window_)
            return;  // a case that closed and destroyed the window itself
        if (window_->demos().isRunning())
            window_->demos().stop();
        waitUntil([&] { return !window_->demos().isRunning(); }, 30000);
        window_->close();
        window_.reset();
    }
    QString run(const QString& id)
    {
        QSignalSpy finished(&window_->demos(), &DemoController::runFinished);
        if (!window_->demos().startProfile(id, false))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }))
            return QStringLiteral("timed out");
        return finished.front().at(0).toString();
    }
    QString runSequence(const nlohmann::json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "bell-test"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        QSignalSpy finished(&window_->demos(), &DemoController::runFinished);
        if (!window_->demos().start(s.take(), nullptr, false))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }))
            return QStringLiteral("timed out");
        return finished.front().at(0).toString();
    }
    BellPresentationController& bell() { return window_->bellPresentation(); }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

const nlohmann::json kOpen = {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/conversion/electric-bell.resonant"}}}};

}  // namespace

TEST_F(ElectricBellDemo, TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees)
{
    ASSERT_TRUE(window_->demos().library().find("demo-i-electric-bell")) << "the profile is not in the library";
    ASSERT_EQ(run(QStringLiteral("demo-i-electric-bell")), QStringLiteral("completed")) << window_->demos().lastRun().message;
    int checked = 0;
    for (const StepRun& s : window_->demos().lastRun().steps) {
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
        if (!s.result.contains("says"))
            continue;
        for (const auto& item : s.result["says"]) {
            EXPECT_TRUE(item["agrees"].get<bool>()) << s.id << ": " << item.dump();
            ++checked;
        }
    }
    EXPECT_GE(checked, 15) << "the narration's numbers are checked";
    // The report is in the run folder, and the calculation was current and balanced.
    const QString report = QDir(window_->demos().runDirectory()).absoluteFilePath(QStringLiteral("electric-bell-report.json"));
    ASSERT_TRUE(QFile::exists(report));
    QFile f(report);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const nlohmann::json j = nlohmann::json::parse(f.readAll().toStdString());
    EXPECT_TRUE(j.contains("ringing"));
    EXPECT_TRUE(j.contains("display"));
    EXPECT_TRUE(j["readings"]["drive"]["verified"].get<bool>());
    EXPECT_TRUE(bell().isCurrent());
}

TEST_F(ElectricBellDemo, ANarrationThatStatesAnotherNumberFailsItsStep)
{
    // The strike needs only the bell's modes and the strike (tens of seconds on the converged mesh), so this
    // check does not wait for the sound. 454 N is the reference strike's computed peak force (REQ-CHAT-20261130-020).
    const nlohmann::json prepare = {{"id", "prepare"}, {"action", "bell"}, {"params", {{"op", "prepare"}}}};
    const nlohmann::json await = {{"id", "await"}, {"action", "bell"}, {"params", {{"op", "await"}, {"part", "preview"}}}};
    nlohmann::json right = {{"id", "show"}, {"action", "bell"},
                            {"params", {{"op", "show"}, {"scene", "strike"}, {"clock", "strike"}, {"time", -0.002},
                                        {"says", {{{"key", "strike.force.peak"}, {"value", 454}, {"unit", "N"}, {"digits", 3}}}}}}};
    ASSERT_EQ(runSequence({kOpen, prepare, await, right}), QStringLiteral("completed")) << window_->demos().lastRun().message;
    nlohmann::json wrong = right;
    wrong["params"]["says"][0]["value"] = 500;
    EXPECT_EQ(runSequence({kOpen, prepare, await, wrong}), QStringLiteral("failed"));
    EXPECT_NE(window_->demos().lastRun().message.find("strike.force.peak"), std::string::npos) << window_->demos().lastRun().message;
    nlohmann::json unknown = right;
    unknown["params"]["says"][0]["key"] = "strike.imaginary";
    EXPECT_EQ(runSequence({kOpen, prepare, await, unknown}), QStringLiteral("failed"));
    // A scene that needs the sound is refused before it is calculated (not shown with nothing in it).
    if (!bell().hasResult()) {
        const nlohmann::json early = {{"id", "early"}, {"action", "bell"}, {"params", {{"op", "show"}, {"scene", "radiation"}}}};
        EXPECT_EQ(runSequence({kOpen, prepare, await, early}), QStringLiteral("failed"));
    }
}

TEST_F(ElectricBellDemo, TheStrikeIsDrawnFromTheCalculation)
{
    ASSERT_TRUE(window_->openProjectFile(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/electric-bell.resonant"))));
    ASSERT_TRUE(bell().hasSystem()) << bell().systemProblem().toStdString();
    ASSERT_TRUE(bell().prepare());
    ASSERT_TRUE(waitUntil([&] { return bell().hasPreview(); }));
    const coupling::StruckBellPreview& p = *bell().preview();
    bell().setActive(true);
    bell().setScene(BellPresentationController::Scene::Strike);
    // On its way: the clapper where the strike's record puts it.
    bell().setTime(BellPresentationController::Clock::Strike, -0.003);
    ASSERT_TRUE(bell().shownClapper().has_value());
    EXPECT_LT((*bell().shownClapper() - p.clapperAt(-0.003)).norm(), 1e-12);
    EXPECT_EQ(bell().shownBellDisplacement().cwiseAbs().maxCoeff(), 0.0);  // the bell is still at rest
    // After the contact: the bell's own vibration, drawn with the stated factor.
    const double t = p.strike().contactDuration + 1e-3;
    bell().setTime(BellPresentationController::Clock::Strike, t);
    const Eigen::VectorXd u = p.motion.displacementAt(t);
    ASSERT_GT(u.cwiseAbs().maxCoeff(), 0.0);
    EXPECT_LT((bell().shownBellDisplacement() - u).norm(), 1e-15);
    const render::ScalarMesh* mesh = window_->viewport().scalarMesh();
    ASSERT_NE(mesh, nullptr);
    const int k = p.surface.triangles.front()[0];  // the first vertex drawn
    const Vec3 expected = p.placement.world(p.modes().mesh.structure.nodes[size_t(k)] + bell().bellExaggeration() * Vec3(u.segment<3>(3 * k)));
    EXPECT_LT((mesh->positions.front().cast<double>() - expected).norm(), 1e-6);
    EXPECT_LT((*bell().shownClapper() - p.clapperAt(t, bell().bellExaggeration())).norm(), 1e-12);
    // The record's strike quantities by key are the strike's.
    EXPECT_DOUBLE_EQ(*bell().quantity("strike.force.peak"), p.strike().peakForce);
    EXPECT_DOUBLE_EQ(*bell().quantity("strike.energy.bell"), p.strike().bellEnergy);
    EXPECT_FALSE(bell().quantity("no.such.key").has_value());
    bell().setActive(false);
}

TEST_F(ElectricBellDemo, ThePresentationDrawsTheCalculatedState)
{
    ASSERT_TRUE(window_->openProjectFile(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/electric-bell.resonant"))));
    ASSERT_TRUE(bell().prepare());
    ASSERT_TRUE(waitUntil([&] { return bell().hasResult(); })) << bell().statusText().toStdString();
    const coupling::StruckBellDemonstration& d = *bell().struck();
    bell().setActive(true);
    // The sound: nothing before the clapper leaves the lip; then the ringing's own field.
    bell().setScene(BellPresentationController::Scene::Radiation);
    bell().setFieldOpacity(1.0);
    bell().setTime(BellPresentationController::Clock::Ring, 0.5 * d.ringing.strike.contactDuration);
    ASSERT_EQ(bell().fieldSamples().size(), bell().fieldFrame().pointCount());
    for (const float x : bell().fieldSamples())
        ASSERT_EQ(x, 0.0f);
    bell().setTime(BellPresentationController::Clock::Ring, 0.004);
    EXPECT_EQ(bell().fieldSamples(), d.ringing.fieldAt(0.004));
    // The beam: the chain driven by the bell, drawn at the crest of the cycle that ends at the clock.
    bell().setScene(BellPresentationController::Scene::Mechanics);
    bell().setFieldOpacity(0.0);
    const double t = 0.2, period = 1.0 / d.driven.source.frequency;
    bell().setTime(BellPresentationController::Clock::Run, t);
    double crest = 0.0;
    for (const auto& x : d.detail.samples)
        if (x.time <= t && x.time >= t - period)
            crest = std::max(crest, std::abs(x.tipDisplacement));
    ASSERT_EQ(bell().shownCoordinates().size(), 1u);
    EXPECT_DOUBLE_EQ(bell().shownCoordinates()[0], crest);
    // The record's quantities by key are the calculation's.
    EXPECT_DOUBLE_EQ(*bell().quantity("energy.load"), d.ringing.loadEnergy);
    EXPECT_DOUBLE_EQ(*bell().quantity("partial.1.frequency"), d.ringing.partials.front().frequency);
    EXPECT_DOUBLE_EQ(*bell().quantity("uncertainty.face"), d.ringing.faceUncertainty);
    EXPECT_FALSE(bell().quantity("partial.99.frequency").has_value());
    bell().setActive(false);
}

TEST_F(ElectricBellDemo, EachSceneShowsItsKeyNumberLargeEnoughToRead)
{
    // RES-BELLDEMO-007: a scene's key number is drawn as a large callout in the lower left (in the
    // accent colour), and the overview, which has none, leaves that place empty.
    ASSERT_TRUE(window_->openProjectFile(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/electric-bell.resonant"))));
    ASSERT_TRUE(bell().prepare());
    ASSERT_TRUE(waitUntil([&] { return bell().hasResult(); })) << bell().statusText().toStdString();
    bell().setActive(true);
    // The place read below is 26k + 300k wide: the view must be at least that. Between the fixture's
    // docks it was 320 px, so the reading ran out of the image, and labels (since REQ-CHAT-20261205-002
    // kept inside the view) were moved into it. A recording's window is 1920 x 1080.
    window_->resize(1920, 1080);
    QTest::qWait(100);
    ASSERT_GE(window_->viewport().width(), 600) << "the view between the docks is too narrow for the reading";
    const auto accentInCallout = [&]() {
        QTest::qWait(50);
        const QImage image = window_->viewport().grabFramebuffer();
        const double k = std::clamp(image.height() / 900.0 / window_->viewport().devicePixelRatioF(), 0.6, 2.2);
        const QRect region(int(26 * k), image.height() - int(350 * k), int(300 * k), int(70 * k));
        int count = 0;
        for (int y = region.top(); y <= region.bottom(); ++y)
            for (int x = region.left(); x <= region.right(); ++x) {
                const QColor c = image.pixelColor(x, y);
                if (c.red() > 200 && c.green() > 150 && c.green() < 230 && c.blue() < 120)
                    ++count;
            }
        return count;
    };
    bell().setScene(BellPresentationController::Scene::Overview);
    EXPECT_EQ(accentInCallout(), 0);
    using S = BellPresentationController::Scene;
    for (const auto scene : {S::Strike, S::Ringing, S::Radiation, S::Resonator, S::Mechanics, S::Transducer, S::Electrical, S::Energy, S::Exploration}) {
        bell().setScene(scene);
        EXPECT_GT(accentInCallout(), 50) << BellPresentationController::sceneName(scene);
    }
    bell().setActive(false);
}

TEST_F(ElectricBellDemo, NoTextRunsUnderTheInstrumentsOrOffTheView)
{
    // RES-BELLDEMO-007 (REQ-CHAT-20261205-002): in every scene the header (title, chain, the model's
    // fidelity, the status) keeps left of the instruments' table at the top right, wrapping in that
    // width, and stays in the picture; every label lies inside the view. At 1920 x 1080 the model's
    // line ran under the table, the chain's last stage behind it, and the strike's label off the left.
    ASSERT_TRUE(window_->openProjectFile(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/electric-bell.resonant"))));
    ASSERT_TRUE(bell().prepare());
    ASSERT_TRUE(waitUntil([&] { return bell().hasResult(); })) << bell().statusText().toStdString();
    bell().setActive(true);
    using S = BellPresentationController::Scene;
    const std::vector<S> scenes = {S::Overview, S::Strike, S::Ringing, S::Radiation, S::Resonator, S::Mechanics,
                                   S::Transducer, S::Electrical, S::Energy, S::Exploration, S::Conclusion};
    int tables = 0;
    // The view of a 1080p recording, a taller one (the help's screenshot, where the model's line ran
    // under the table) and the narrow view between the docks of a workspace recording.
    for (const QSize size : {QSize(1920, 1000), QSize(1920, 1560), QSize(847, 1281)}) {
        for (const S scene : scenes) {
            bell().setScene(scene);
            QImage image(size, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            QPainter painter(&image);
            bell().paintOverlay(painter, size);
            painter.end();
            const auto& drawn = bell().drawnLayout();
            const std::string where = std::string(BellPresentationController::sceneName(scene)) + " at " + std::to_string(size.width()) + " x " +
                                      std::to_string(size.height());
            ASSERT_EQ(drawn.size, size) << where;
            ASSERT_FALSE(drawn.header.isEmpty()) << where;
            EXPECT_TRUE(QRectF(QPointF(0, 0), QSizeF(size)).contains(drawn.header)) << where;
            if (drawn.instruments.isEmpty())
                continue;
            ++tables;
            EXPECT_FALSE(drawn.header.intersects(drawn.instruments))
                << where << ": the header reaches x = " << drawn.header.right() << ", the table starts at x = " << drawn.instruments.left();
        }
    }
    EXPECT_GE(tables, 3 * 7) << "most scenes show the instruments";
    // The labels, drawn in the view itself (they are placed at what they point to).
    window_->resize(1920, 1080);
    QTest::qWait(100);
    int labels = 0;
    for (const S scene : scenes) {
        bell().setScene(scene);
        QTest::qWait(50);
        const QImage image = window_->viewport().grabFramebuffer();
        const auto& drawn = bell().drawnLayout();
        const QRectF view(QPointF(0, 0), QSizeF(window_->viewport().width(), window_->viewport().height()));
        for (const QRectF& label : drawn.labels) {
            ++labels;
            EXPECT_TRUE(view.contains(label)) << BellPresentationController::sceneName(scene) << ": a label at x = " << label.left()
                                              << ", y = " << label.top() << " in a view " << view.width() << " x " << view.height();
        }
        EXPECT_FALSE(image.isNull());
    }
    EXPECT_GT(labels, 0);
    bell().setActive(false);
}

TEST_F(ElectricBellDemo, TheBellsComputedSoundIsWrittenAndNamedComputed)
{
    const nlohmann::json prepare = {{"id", "prepare"}, {"action", "bell"}, {"params", {{"op", "prepare"}}}};
    const nlohmann::json await = {{"id", "await"}, {"action", "bell"}, {"params", {{"op", "await"}}}, {"timeoutSeconds", 600}};
    const nlohmann::json sound = {{"id", "sound"}, {"action", "bell"}, {"params", {{"op", "sound"}, {"file", "hand-bell-listener.wav"}}}};
    ASSERT_EQ(runSequence({kOpen, prepare, await, sound}), QStringLiteral("completed")) << window_->demos().lastRun().message;
    const StepRun written = window_->demos().lastRun().steps.back();  // a copy: later runs replace the record
    EXPECT_EQ(written.result.value("provenance", std::string()), "computed");
    EXPECT_EQ(written.result.value("method", std::string()), "hand-bell.computed-sound");
    EXPECT_NEAR(written.result.value("seconds", 0.0), bell().struck()->ringing.time.back(), 1e-12);
    const QString path = QDir(window_->demos().runDirectory()).absoluteFilePath(QStringLiteral("hand-bell-listener.wav"));
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const QByteArray header = f.read(12);
    EXPECT_TRUE(header.startsWith("RIFF") && header.mid(8, 4) == "WAVE");
    bool exported = false;
    for (const RunExport& e : window_->demos().lastRun().exports)
        exported = exported || (e.file == "hand-bell-listener.wav" && e.method == "hand-bell.computed-sound" && !e.sha256.empty());
    EXPECT_TRUE(exported);
    // Only a bare .wav name in the run folder is written.
    const nlohmann::json outside = {{"id", "outside"}, {"action", "bell"}, {"params", {{"op", "sound"}, {"file", "../bell.wav"}}}};
    EXPECT_EQ(runSequence({kOpen, prepare, await, outside}), QStringLiteral("failed"));
    // A later step plays it as a computed sound (RES-DEMO-017): named computed in the manifest, with its length.
    const nlohmann::json ring = {{"id", "ring"}, {"action", "presenter"}, {"params", {{"on", false}}},
                                 {"sounds", {{{"output", "hand-bell-listener.wav"}, {"label", "the struck bell's ringing, computed in this run"}, {"offset", 0.2}}}}};
    ASSERT_EQ(runSequence({kOpen, prepare, await, sound, ring}), QStringLiteral("completed")) << window_->demos().lastRun().message;
    const StepRun& rang = window_->demos().lastRun().steps.back();
    ASSERT_EQ(rang.sounds.size(), 1u);
    EXPECT_EQ(rang.sounds[0].value("source", std::string()), "computed");
    EXPECT_EQ(rang.sounds[0].value("file", std::string()), "hand-bell-listener.wav");
    EXPECT_NEAR(rang.sounds[0].value("seconds", 0.0), bell().struck()->ringing.time.back(), 0.01);
    EXPECT_TRUE(rang.sounds[0].contains("startSeconds"));
    EXPECT_EQ(rang.sounds[0].value("by", std::string()), "sound");  // the step that wrote it
    EXPECT_EQ(rang.sounds[0].value("sha256", std::string()), written.result.value("sha256", std::string()));
    // A computed sound the run did not write fails its step, never silently left out.
    nlohmann::json never = ring;
    never["sounds"][0]["output"] = "never-written.wav";
    EXPECT_EQ(runSequence({kOpen, never}), QStringLiteral("failed"));
    EXPECT_NE(window_->demos().lastRun().message.find("computed sound"), std::string::npos) << window_->demos().lastRun().message;
}

// --- cancelling the struck bell's calculation (REQ-CHAT-20261204-009, RES-BELLDEMO-010) -------------------
//
// Each case opens the example with its own description, so the session holds no result for it and the
// calculation starts. The stop is measured on the job's own clock (JobManager's running time when it was
// cancelled and when it ended), never by waiting a fixed time; the job waited on is found by its name.

namespace {

// The example with its system's description changed: the same physics, a configuration this session has not calculated.
QString freshBellProject(const QString& folder, const std::string& tag)
{
    std::ifstream in(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/electric-bell.resonant")).toStdString());
    nlohmann::json project = nlohmann::json::parse(in);
    nlohmann::json& system = project["extensions"]["electricBell"]["systems"][0];
    system["description"] = system.value("description", std::string()) + " (" + tag + ")";
    const QString path = folder + QStringLiteral("/bell-") + QString::fromStdString(tag) + QStringLiteral(".resonant");
    std::ofstream(path.toStdString()) << project.dump(1);
    return path;
}

std::optional<JobInfo> bellJob(DocumentController& document, const std::string& part)
{
    std::optional<JobInfo> found;
    for (const JobInfo& info : document.jobs().jobs())
        if (info.name.find("The Electric Bell: " + part) == 0)
            found = info;  // the latest of that name
    return found;
}

const std::string kPreviewJob = "the bell's modes", kRingingJob = "the struck bell's sound";

}  // namespace

// Cancelled while the bell's modes are solved (the eigensolve: its sparse factorization or its Lanczos run), the
// preview job ends within a fraction of a second; the ringing job, queued behind it, at once.
TEST_F(ElectricBellDemo, CancellingTheBellsModesEndsTheJobsWithinAFractionOfASecond)
{
    ASSERT_TRUE(window_->openProjectFile(freshBellProject(out_.path(), "cancel-modes")));
    DocumentController& document = window_->controller();
    ASSERT_TRUE(bell().isPreparing());
    // Inside the eigensolve by the job's own state: its progress names it, and it has run two seconds.
    std::optional<JobInfo> running;
    ASSERT_TRUE(waitUntil([&] {
        running = bellJob(document, kPreviewJob);
        return running && running->state == JobState::Running && running->message.find("the eigensolve") != std::string::npos &&
               running->elapsedSeconds >= 2.0;
    }, 120000)) << (running ? running->message : std::string("no preview job"));
    const double atCancel = document.jobs().info(running->id)->elapsedSeconds;
    bell().cancel();
    const std::optional<JobInfo> ended = document.jobs().wait(running->id, std::chrono::milliseconds(60000));
    ASSERT_TRUE(ended.has_value());
    EXPECT_EQ(ended->state, JobState::Cancelled) << ended->message;
    EXPECT_LT(ended->elapsedSeconds - atCancel, 1.0) << "the job ended " << ended->elapsedSeconds - atCancel << " s after it was cancelled";
    std::printf("[ measured ] the preview job ended %.3f s after its cancellation (at %.1f s, in: %s)\n", ended->elapsedSeconds - atCancel, atCancel,
                running->message.c_str());
    const std::optional<JobInfo> ringing = bellJob(document, kRingingJob);
    ASSERT_TRUE(ringing.has_value());
    const std::optional<JobInfo> ringingEnded = document.jobs().wait(ringing->id, std::chrono::milliseconds(60000));
    ASSERT_TRUE(ringingEnded.has_value());
    EXPECT_EQ(ringingEnded->state, JobState::Cancelled);
    EXPECT_FALSE(document.jobs().hasUnfinishedJobs());
    ASSERT_TRUE(waitUntil([&] { return !bell().isPreparing(); }, 10000));
    EXPECT_FALSE(bell().hasResult());
}

// Cancelled while a partial's sound is time-stepped by the full-wave solver (the ringing job starts from the
// preview, so its first part is that run), the ringing job ends within a fraction of a second.
TEST_F(ElectricBellDemo, CancellingTheFullWaveRunEndsTheJobWithinAFractionOfASecond)
{
    ASSERT_TRUE(window_->openProjectFile(freshBellProject(out_.path(), "cancel-full-wave")));
    DocumentController& document = window_->controller();
    std::optional<JobInfo> running;
    ASSERT_TRUE(waitUntil([&] {
        running = bellJob(document, kRingingJob);
        return running && running->state == JobState::Running && running->message.find("full-wave): time stepping") != std::string::npos;
    }, 600000)) << (running ? running->message : std::string("no ringing job"));
    EXPECT_TRUE(bell().hasPreview());
    const double atCancel = document.jobs().info(running->id)->elapsedSeconds;
    bell().cancel();
    const std::optional<JobInfo> ended = document.jobs().wait(running->id, std::chrono::milliseconds(60000));
    ASSERT_TRUE(ended.has_value());
    EXPECT_EQ(ended->state, JobState::Cancelled) << ended->message;
    EXPECT_LT(ended->elapsedSeconds - atCancel, 1.0) << "the job ended " << ended->elapsedSeconds - atCancel << " s after it was cancelled";
    std::printf("[ measured ] the ringing job ended %.3f s after its cancellation (at %.1f s, in: %s)\n", ended->elapsedSeconds - atCancel, atCancel,
                running->message.c_str());
    EXPECT_FALSE(document.jobs().hasUnfinishedJobs());
}

// Closing the window while the bell's modes are solved does not wait for the calculation: the job is cancelled
// and ends within a fraction of a second, and the window is gone without blocking in the job's join.
TEST_F(ElectricBellDemo, ClosingTheWindowDuringTheCalculationDoesNotWaitForIt)
{
    ASSERT_TRUE(window_->openProjectFile(freshBellProject(out_.path(), "close-window")));
    DocumentController& document = window_->controller();
    std::optional<JobInfo> running;
    ASSERT_TRUE(waitUntil([&] {
        running = bellJob(document, kPreviewJob);
        return running && running->state == JobState::Running && running->message.find("the eigensolve") != std::string::npos &&
               running->elapsedSeconds >= 2.0;
    }, 120000)) << (running ? running->message : std::string("no preview job"));
    // The job's last word, heard on its worker thread while the window is destroyed.
    struct Heard {
        std::mutex mutex;
        std::optional<JobInfo> end;
    };
    auto heard = std::make_shared<Heard>();
    const Id previewId = running->id;
    document.jobs().addListener([heard, previewId](const JobInfo& info) {
        if (info.id == previewId && isFinished(info.state)) {
            std::lock_guard lock(heard->mutex);
            heard->end = info;
        }
    });
    const double atClose = document.jobs().info(previewId)->elapsedSeconds;
    QElapsedTimer closing;
    closing.start();
    window_->close();
    window_.reset();
    const qint64 closedIn = closing.elapsed();
    std::lock_guard lock(heard->mutex);
    ASSERT_TRUE(heard->end.has_value());
    EXPECT_EQ(heard->end->state, JobState::Cancelled) << heard->end->message;
    EXPECT_LT(heard->end->elapsedSeconds - atClose, 1.0) << "the job ended " << heard->end->elapsedSeconds - atClose << " s after the window closed";
    // The window itself (its scene, panels and viewport included) is gone in a few seconds at most, not after the
    // half minute the eigensolve still had to run.
    EXPECT_LT(closedIn, 5000) << closedIn << " ms";
    std::printf("[ measured ] the window closed in %lld ms; the preview job ended %.3f s after the close\n", static_cast<long long>(closedIn),
                heard->end->elapsedSeconds - atClose);
}
