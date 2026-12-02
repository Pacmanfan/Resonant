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
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <functional>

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
