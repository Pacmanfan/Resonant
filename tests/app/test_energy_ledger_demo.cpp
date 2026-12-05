// Demo M, The Energy Ledger, in the real main window (Prompt 29 step 20, REQ-CHAT-20261128-052; RES-ACC-017): it runs
// from a clean state to completion on the microwave-heated food layer, every step done; the captions say where their
// numbers come from and state none; the heating's ledger closes, the incident wave its only input; the energy in
// space is shown with every local check within its tolerance, the tracers play slowed down, every junction of the
// steady state is within its tolerance. A step whose result is not the one it names fails.
#include "DemoController.h"
#include "AccountingPanel.h"
#include "EnergyFlowPresenter.h"
#include "MainWindow.h"
#include "DocumentController.h"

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

bool waitUntil(const std::function<bool()>& condition, int ms = 600000)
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

class EnergyLedgerDemo : public ::testing::Test {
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
    QString run(const QString& id)
    {
        spy_ = std::make_unique<QSignalSpy>(&window_->demos(), &DemoController::runFinished);
        return finish(window_->demos().startProfile(id, false));
    }
    QString runSequence(const nlohmann::json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "accounting-test"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        spy_ = std::make_unique<QSignalSpy>(&window_->demos(), &DemoController::runFinished);
        return finish(window_->demos().start(s.take(), nullptr, false));
    }
    nlohmann::json result(const std::string& step) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == step)
                return s.result;
        return nlohmann::json::object();
    }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
    std::unique_ptr<QSignalSpy> spy_;
};

const nlohmann::json kOpen = {{"id", "open"},
                              {"action", "open-project"},
                              {"params", {{"path", "examples/accounting/e-microwave-absorption.resonant"}, {"copyToRunDirectory", true}}}};

}  // namespace

TEST_F(EnergyLedgerDemo, DemoMRunsTheNineStepsFromACleanState)
{
    ASSERT_NE(window_->demos().library().find("demo-m-energy-ledger"), nullptr) << "the profile is not in the library";
    ASSERT_EQ(run(QStringLiteral("demo-m-energy-ledger")), QStringLiteral("completed")) << window_->demos().lastRun().message;
    const DemoRun& r = window_->demos().lastRun();
    for (const StepRun& s : r.steps) {
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
        if (!s.caption.empty()) {
            EXPECT_FALSE(s.provenance.empty()) << s.id;
            EXPECT_TRUE(std::none_of(s.caption.begin(), s.caption.end(), [](unsigned char c) { return std::isdigit(c); })) << s.id << ": " << s.caption;
            if (s.provenance == "computed")
                EXPECT_NE(s.caption.find("nothing measured"), std::string::npos) << s.id << ": " << s.caption;
        }
    }
    // 2: the heating's ledger closes; the incident wave its only input.
    const nlohmann::json inputs = result("inputs");
    EXPECT_EQ(inputs["energy"]["status"], "verified");
    EXPECT_EQ(inputs["inputs"], nlohmann::json::array({"incident plane wave"}));
    EXPECT_GT(inputs["breakdown"]["stored"].get<double>(), 0.0);
    // 3-6: the energy in space, every local check within its tolerance.
    for (const char* step : {"stored-field", "transfer", "conversion", "dissipation"}) {
        const nlohmann::json scene = result(step);
        EXPECT_TRUE(scene.value("closed", false)) << step;
        ASSERT_GE(scene["checks"].size(), 4u) << step;
        for (const auto& c : scene["checks"])
            EXPECT_EQ(c["status"], "within") << step << ": " << c.dump();
    }
    EXPECT_NEAR(result("transfer")["features"]["velocityAfterToLight"].get<double>(), 1.0, 1e-6);
    EXPECT_GT(result("flow")["slowdown"].get<double>(), 1e9);
    EXPECT_FALSE(window_->energyFlow().playing());  // stopped by its step
    // 9: every junction of the steady state within its tolerance; the two profile checks passed.
    const nlohmann::json junctions = result("junctions");
    ASSERT_EQ(junctions["junctions"].size(), 3u);
    for (const auto& j : junctions["junctions"])
        EXPECT_EQ(j["status"], "within") << j.dump();
    ASSERT_EQ(r.verification.size(), 2u);
    for (const auto& v : r.verification)
        EXPECT_TRUE(v.value("passed", false)) << v.dump();
}

TEST_F(EnergyLedgerDemo, AStepWhoseResultIsNotTheOneItNamesFails)
{
    const auto runStep = [](const nlohmann::json& params) { return nlohmann::json{{"id", "step"}, {"action", "run"}, {"params", params}}; };
    // Tracers before any scene was shown.
    EXPECT_EQ(runSequence({kOpen, runStep({{"what", "accounting.flow"}, {"loopSeconds", 6.0}})}), QStringLiteral("failed"));
    // Another input than the ledger has.
    EXPECT_EQ(runSequence({kOpen, runStep({{"what", "accounting.run"}, {"study", "st-heating"}, {"inputs", {"sunlight"}}})}), QStringLiteral("failed"));
    // A study the project does not have.
    EXPECT_EQ(runSequence({kOpen, runStep({{"what", "accounting.run"}, {"study", "no-such-study"}})}), QStringLiteral("failed"));
    // An expectation the energy in space does not meet (more energy behind the food than in front of it).
    EXPECT_EQ(runSequence({kOpen, runStep({{"what", "accounting.scene"},
                                           {"study", "st-steady"},
                                           {"expect", {{{"pointer", "/features/densityAfterToBefore"}, {"min", 1.0}}}}})}),
              QStringLiteral("failed"));
    // An unknown map; an unknown operation; a tab the panel lacks.
    EXPECT_EQ(runSequence({kOpen, runStep({{"what", "accounting.scene"}, {"study", "st-steady"}, {"map", "nonsense"}})}), QStringLiteral("failed"));
    EXPECT_EQ(runSequence({kOpen, runStep({{"what", "accounting.transmute"}})}), QStringLiteral("failed"));
    const nlohmann::json tab = {{"id", "tab"}, {"action", "show"}, {"params", {{"panel", "accounting"}, {"tab", "astrology"}}}};
    EXPECT_EQ(runSequence({kOpen, tab}), QStringLiteral("failed"));
}
