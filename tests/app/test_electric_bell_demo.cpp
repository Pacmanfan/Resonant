// The Electric Bell demonstration in the real main window (REQ-CHAT-20261128-070,
// RES-BELLDEMO-001..005): it runs from the interface to completion, every number its
// narration states agrees with the run, a narration that states another number fails its
// step, and the presentation draws the calculated state (the field from the source's model,
// the beam with the stated exaggeration).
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
    EXPECT_GE(checked, 20) << "the narration's numbers are checked";
    // The report is in the run folder, and the calculation was current and balanced.
    const QString report = QDir(window_->demos().runDirectory()).absoluteFilePath(QStringLiteral("electric-bell-report.json"));
    ASSERT_TRUE(QFile::exists(report));
    QFile f(report);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const nlohmann::json j = nlohmann::json::parse(f.readAll().toStdString());
    EXPECT_EQ(j["format"], "resonant.electric-bell-demonstration");
    EXPECT_TRUE(j.contains("display"));
    EXPECT_TRUE(j["drive"]["verified"].get<bool>());
    EXPECT_TRUE(bell().isCurrent());
}

TEST_F(ElectricBellDemo, ANarrationThatStatesAnotherNumberFailsItsStep)
{
    const nlohmann::json prepare = {{"id", "prepare"}, {"action", "bell"}, {"params", {{"op", "prepare"}}}};
    const nlohmann::json await = {{"id", "await"}, {"action", "bell"}, {"params", {{"op", "await"}}}};
    nlohmann::json right = {{"id", "show"}, {"action", "bell"},
                            {"params", {{"op", "show"}, {"scene", "electrical"},
                                        {"says", {{{"key", "power.load"}, {"value", 2.90}, {"unit", "uW"}, {"digits", 3}}}}}}};
    ASSERT_EQ(runSequence({kOpen, prepare, await, right}), QStringLiteral("completed")) << window_->demos().lastRun().message;
    nlohmann::json wrong = right;
    wrong["params"]["says"][0]["value"] = 3.20;
    EXPECT_EQ(runSequence({kOpen, prepare, await, wrong}), QStringLiteral("failed"));
    EXPECT_NE(window_->demos().lastRun().message.find("power.load"), std::string::npos) << window_->demos().lastRun().message;
    nlohmann::json unknown = right;
    unknown["params"]["says"][0]["key"] = "power.imaginary";
    EXPECT_EQ(runSequence({kOpen, prepare, await, unknown}), QStringLiteral("failed"));
}

TEST_F(ElectricBellDemo, ThePresentationDrawsTheCalculatedState)
{
    ASSERT_TRUE(window_->openProjectFile(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/electric-bell.resonant"))));
    ASSERT_TRUE(bell().hasSystem()) << bell().systemProblem().toStdString();
    QSignalSpy done(&bell(), &BellPresentationController::preparationFinished);
    ASSERT_TRUE(bell().prepare());
    ASSERT_TRUE(waitUntil([&] { return done.count() == 1; }));
    ASSERT_TRUE(bell().hasResult());
    const coupling::BellDemonstration& d = *bell().result();
    bell().setActive(true);
    // The field before the sound has arrived anywhere is zero; after, it is the source's model.
    bell().setScene(BellPresentationController::Scene::Excitation);
    bell().setFieldOpacity(1.0);
    bell().setTime(BellPresentationController::Clock::Field, 0.0);
    double largest = 0.0;
    for (const float p : bell().fieldSamples())
        largest = std::max(largest, double(std::abs(p)));
    EXPECT_EQ(largest, 0.0);
    bell().setTime(BellPresentationController::Clock::Field, 4.0 / d.system.source.frequency);
    ASSERT_EQ(bell().fieldSamples().size(), bell().fieldFrame().pointCount());
    largest = 0.0;
    for (const float p : bell().fieldSamples())
        largest = std::max(largest, double(std::abs(p)));
    EXPECT_GT(largest, std::abs(d.acoustic.load.centrePressure));
    // The beam: the steady state's coordinates at the clock's phase, drawn with the stated exaggeration.
    bell().setScene(BellPresentationController::Scene::Mechanics);
    const double t = 0.3 / d.system.source.frequency;
    bell().setTime(BellPresentationController::Clock::Cycle, t);
    const auto q = bell().shownCoordinates();
    const auto expected = coupling::bellCoordinatesAt(d.drive, 2.0 * 3.14159265358979323846 * d.system.source.frequency * t);
    ASSERT_EQ(q.size(), expected.size());
    EXPECT_NEAR(q[0], expected[0], 1e-15);
    const render::ScalarMesh* mesh = window_->viewport().scalarMesh();
    ASSERT_NE(mesh, nullptr);
    float top = -1e9f, bottom = 1e9f;
    for (const auto& p : mesh->positions) {
        top = std::max(top, p.z());
        bottom = std::min(bottom, p.z());
    }
    // The tip's exposed face is drawn at the exaggerated deflection (the root stays at the face's plane).
    const double drawn = bell().exaggeration() * q[0];
    EXPECT_NEAR(q[0] >= 0 ? double(top) : double(bottom) + d.section.thickness(), drawn, 0.02 * std::abs(drawn) + 1e-6);
    EXPECT_FLOAT_EQ(mesh->scale, static_cast<float>(std::abs(d.drive.tipDisplacement)));
    // The record's quantities by key are the calculation's.
    EXPECT_DOUBLE_EQ(*bell().quantity("power.load"), d.drive.loadPower);
    EXPECT_FALSE(bell().quantity("no.such.key").has_value());
    bell().setActive(false);
}

TEST_F(ElectricBellDemo, EachSceneShowsItsKeyNumberLargeEnoughToRead)
{
    // RES-BELLDEMO-007: a scene's key number is drawn as a large callout in the lower left (in the
    // accent colour), and the overview, which has none, leaves that place empty.
    ASSERT_TRUE(window_->openProjectFile(QDir(QStringLiteral(RESONANT_SOURCE_DIR)).absoluteFilePath(QStringLiteral("examples/conversion/electric-bell.resonant"))));
    QSignalSpy done(&bell(), &BellPresentationController::preparationFinished);
    ASSERT_TRUE(bell().prepare());
    ASSERT_TRUE(bell().hasResult() || waitUntil([&] { return done.count() >= 1; }));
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
    for (const auto scene : {BellPresentationController::Scene::Excitation, BellPresentationController::Scene::Mechanics,
                             BellPresentationController::Scene::Transducer, BellPresentationController::Scene::Electrical,
                             BellPresentationController::Scene::Energy, BellPresentationController::Scene::Exploration}) {
        bell().setScene(scene);
        EXPECT_GT(accentInCallout(), 50) << BellPresentationController::sceneName(scene);
    }
    bell().setActive(false);
}
