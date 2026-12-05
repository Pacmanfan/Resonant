// Demo O, the Resonant Energy Harvester, in the real main window (Prompt 33 stage 8, REQ-CHAT-20261128-121; RES-REH-045):
// it runs from a clean state to completion on the example project, every step done; its captions state their
// provenance and carry no number; the study's report and exports are in the run folder with their SHA-256 in the
// manifest, naming the device revision and the study run; and a step whose result is not verified, or that names a
// device the project lacks, fails.
#include "DemoController.h"
#include "EnergyHarvesterPanel.h"
#include "MainWindow.h"

#include "demo/Demo.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <cctype>
#include <cmath>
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

class EnergyHarvesterDemoTest : public ::testing::Test {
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
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "harvester-test"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        spy_ = std::make_unique<QSignalSpy>(&window_->demos(), &DemoController::runFinished);
        return finish(window_->demos().start(s.take(), nullptr, false));
    }
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
    std::unique_ptr<QSignalSpy> spy_;
};

const nlohmann::json kOpen = {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/conversion/energy-harvester.resonant"}}}};

}  // namespace

TEST_F(EnergyHarvesterDemoTest, DemoORunsFromACleanStateAndWritesItsReport)
{
    ASSERT_NE(window_->demos().library().find("demo-o-energy-harvester"), nullptr) << "the profile is not in the library";
    ASSERT_EQ(run(QStringLiteral("demo-o-energy-harvester")), QStringLiteral("completed")) << window_->demos().lastRun().message;
    const DemoRun& r = window_->demos().lastRun();
    for (const StepRun& s : r.steps) {
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
        // A caption says where its numbers come from, and states none itself.
        if (!s.caption.empty()) {
            EXPECT_FALSE(s.provenance.empty()) << s.id;
            EXPECT_TRUE(std::none_of(s.caption.begin(), s.caption.end(), [](unsigned char c) { return std::isdigit(c); })) << s.id << ": " << s.caption;
        }
    }
    // The study's report and exports in the run folder, with their digest in the manifest, naming the revision and the run.
    int reports = 0;
    for (const RunExport& e : r.exports) {
        EXPECT_EQ(e.sha256.size(), 64u) << e.file;
        const QString path = QDir(window_->demos().runDirectory()).absoluteFilePath(QString::fromStdString(e.file));
        ASSERT_TRUE(QFile::exists(path)) << e.file;
        if (e.file.size() > 10 && e.file.substr(e.file.size() - 10) == "-report.md") {
            ++reports;
            QFile f(path);
            ASSERT_TRUE(f.open(QIODevice::ReadOnly));
            const QString text = QString::fromUtf8(f.readAll());
            EXPECT_TRUE(text.contains(QStringLiteral("REH-1: Resonant Acoustic Energy Harvester")));
            EXPECT_TRUE(text.contains(QStringLiteral("revision")));
            EXPECT_TRUE(text.contains(QStringLiteral("unvalidated")));
        }
    }
    EXPECT_EQ(reports, 1);
    // The optimization's best candidate became the device, and the baseline was kept as a revision.
    EXPECT_GE(window_->energyHarvesterPanel().rows(QStringLiteral("revision")), 1);

    // Not only written: the study's numbers (REQ-CHAT-20261128-122, 19.7). The incident wave of 100 dB re 20 uPa
    // is p_rms = 20e-6 x 10^(100/20) = 2 Pa, and as a plane wave in air at 20 C (1.204 kg/m3, 343.2 m/s) carries
    // I = p_rms^2 / (rho c) = 9.680e-3 W/m2; the ledger closes; the optimum the engine kept is no better than
    // the independent sweep of the load at its power resonance, and is reported with its agreement.
    nlohmann::json study;
    for (const RunExport& e : r.exports)
        if (e.file.rfind("reh-study-", 0) == 0 && e.file.size() > 5 && e.file.substr(e.file.size() - 5) == ".json" &&
            e.file.find("-report") == std::string::npos) {
            QFile f(QDir(window_->demos().runDirectory()).absoluteFilePath(QString::fromStdString(e.file)));
            ASSERT_TRUE(f.open(QIODevice::ReadOnly)) << e.file;
            study = nlohmann::json::parse(f.readAll().toStdString(), nullptr, false);
        }
    ASSERT_TRUE(study.is_object()) << "the study's JSON is not among the exports";
    const nlohmann::json& parts = study["parts"];
    const double pRms = 20e-6 * std::pow(10.0, 100.0 / 20.0);
    EXPECT_NEAR(parts["environment"]["incident"]["pressureRms"]["value"].get<double>(), pRms, 1e-9 * pRms);
    const double intensity = pRms * pRms / (1.204 * 343.2);
    EXPECT_NEAR(parts["environment"]["incident"]["intensity"]["value"].get<double>(), intensity, 1e-6 * intensity);
    const nlohmann::json& diagnostics = parts["ledger"]["diagnostics"];
    EXPECT_LT(std::abs(diagnostics["absoluteResidual"].get<double>()), 1e-12);
    for (const auto& check : diagnostics["checks"])
        EXPECT_EQ(check.value("status", std::string()), "pass") << check.dump();
    const nlohmann::json& verification = parts["optimization"]["verification"];
    EXPECT_LE(verification["enginePower"].get<double>(), verification["optimalPower"].get<double>() * (1.0 + 1e-9));
    EXPECT_GT(verification["enginePower"].get<double>(), 0.5 * verification["optimalPower"].get<double>());
    EXPECT_TRUE(verification.contains("agreement"));
}

TEST_F(EnergyHarvesterDemoTest, AStepOnAMissingDeviceOrAnUnknownOperationFails)
{
    const nlohmann::json missing = {{"id", "missing"}, {"action", "run"}, {"params", {{"what", "harvester.analysis"}, {"device", "no-such-harvester"}}}};
    EXPECT_EQ(runSequence({kOpen, missing}), QStringLiteral("failed"));
    const nlohmann::json unknown = {{"id", "unknown"}, {"action", "run"}, {"params", {{"what", "harvester.levitate"}, {"device", "reh-1"}}}};
    EXPECT_EQ(runSequence({kOpen, unknown}), QStringLiteral("failed"));
    const nlohmann::json section = {{"id", "section"}, {"action", "show"}, {"params", {{"panel", "energy-harvester"}, {"section", "Astrology"}}}};
    EXPECT_EQ(runSequence({kOpen, section}), QStringLiteral("failed"));
}
