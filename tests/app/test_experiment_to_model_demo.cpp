// Demo L, From Experiment to Model, in the real main window (Prompt 29 step 19, REQ-CHAT-20261128-051; RES-LAB-021):
// it runs from a clean state to completion on the laboratory example, every step done; each of the ten steps is
// the Laboratory panel's own operation; the captions say where their numbers come from, call the data synthetic and
// state no number; the data files are in the run manifest with their SHA-256, the study's report in the run folder;
// the calibration recovers the generator's conductivity, the three-parameter fit is not identifiable and not kept, a
// new material revision stands beside the unchanged original and the original record is preserved. A step whose
// operation fails, or whose result is not the one it names, fails.
#include "DemoController.h"
#include "LaboratoryPanel.h"
#include "MainWindow.h"
#include "DocumentController.h"

#include "demo/Demo.h"
#include "materials/Material.h"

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

class ExperimentToModelDemo : public ::testing::Test {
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
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "laboratory-test"}, {"steps", steps}});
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
                              {"params", {{"path", "examples/laboratory/c-thermal-slab.resonant"}, {"copyToRunDirectory", true}}}};
const nlohmann::json kImport = {{"id", "import"},
                                {"action", "run"},
                                {"params",
                                 {{"what", "laboratory.import"},
                                  {"study", "st-thermal"},
                                  {"file", "examples/laboratory/data/c-thermal-run1.csv"},
                                  {"role", "calibration"}}}};

}  // namespace

TEST_F(ExperimentToModelDemo, DemoLRunsTheTenStepsFromACleanState)
{
    ASSERT_NE(window_->demos().library().find("demo-l-experiment-to-model"), nullptr) << "the profile is not in the library";
    ASSERT_EQ(run(QStringLiteral("demo-l-experiment-to-model")), QStringLiteral("completed")) << window_->demos().lastRun().message;
    const DemoRun& r = window_->demos().lastRun();
    int synthetic = 0;
    for (const StepRun& s : r.steps) {
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
        // A caption says where its numbers come from and states none itself; the data are called synthetic.
        if (!s.caption.empty()) {
            EXPECT_FALSE(s.provenance.empty()) << s.id;
            EXPECT_TRUE(std::none_of(s.caption.begin(), s.caption.end(), [](unsigned char c) { return std::isdigit(c); })) << s.id << ": " << s.caption;
            if (s.provenance == "synthetic") {
                ++synthetic;
                EXPECT_NE(s.caption.find("ynthetic"), std::string::npos) << s.id;
                EXPECT_NE(s.caption.find("not a measurement"), std::string::npos) << s.id << ": " << s.caption;
            }
        }
    }
    EXPECT_GE(synthetic, 10);
    // 1, 2: the file imported and accepted, its digest in the manifest.
    const nlohmann::json import = result("import");
    EXPECT_EQ(import["report"]["provenance"], "synthetic");
    EXPECT_EQ(import["report"]["sha256"].get<std::string>().size(), 64u);
    int dataFiles = 0;
    const nlohmann::json datasets = r.reproduction.value("datasets", nlohmann::json::array());
    for (const auto& d : datasets)
        if (d.value("file", std::string()).find("examples/laboratory/data/c-thermal-run") == 0) {
            ++dataFiles;
            EXPECT_EQ(d.value("sha256", std::string()).size(), 64u);
        }
    EXPECT_EQ(dataFiles, 2) << datasets.dump();
    // 4: the nominal model inconsistent; 8: the calibrated model consistent with the independent run.
    EXPECT_EQ(result("compare")["verdict"].get<std::string>().rfind("inconsistent", 0), 0u);
    EXPECT_EQ(result("residuals")["verdict"].get<std::string>().rfind("consistent", 0), 0u);
    EXPECT_EQ(result("residuals")["model"].get<std::string>().rfind("calibrated", 0), 0u);
    // 5: the generator's conductivity recovered and kept; 6: two parameters not identifiable, that fit not kept.
    const nlohmann::json cal = result("calibrate");
    EXPECT_NEAR(cal["parameters"][0]["estimate"].get<double>(), 0.50, 0.015);
    EXPECT_EQ(cal["parameters"][0]["identifiability"], "identified");
    ASSERT_TRUE(cal.contains("kept"));
    const nlohmann::json three = result("identifiability");
    EXPECT_EQ(three["status"], "not identifiable");
    EXPECT_FALSE(three.contains("kept"));
    // 7: validated within uncertainty on data the calibration never saw.
    EXPECT_EQ(result("validate")["status"], "validated within uncertainty");
    // 9: a new material with the fitted conductivity, the original unchanged.
    const std::string created = result("apply")["applied"]["materials"][0];
    const Project& project = window_->controller().project();
    const Material* revision = project.materials.find(Id(created));
    ASSERT_NE(revision, nullptr);
    EXPECT_EQ(revision->property(PhysicsDomain::Thermal, "thermalConductivity")->provenance, Provenance::Fitted);
    EXPECT_DOUBLE_EQ(project.materials.find(Id("mat-ex-lab-polymer"))->property(PhysicsDomain::Thermal, "thermalConductivity")->value, 0.40);
    // 10: the original record preserved; the study's report in the run folder with its digest.
    EXPECT_TRUE(result("preserve")["preserved"].get<bool>());
    int reports = 0;
    for (const RunExport& e : r.exports)
        if (e.file == "c-thermal-study-report.md") {
            ++reports;
            EXPECT_EQ(e.sha256.size(), 64u);
            QFile f(QDir(window_->demos().runDirectory()).absoluteFilePath(QString::fromStdString(e.file)));
            ASSERT_TRUE(f.open(QIODevice::ReadOnly));
            const QString text = QString::fromUtf8(f.readAll());
            EXPECT_TRUE(text.contains(QString::fromStdString(created))) << text.toStdString();
            EXPECT_TRUE(text.contains(QStringLiteral("synthetic")));
        }
    EXPECT_EQ(reports, 1);
    // The profile's numerical checks held.
    ASSERT_EQ(r.verification.size(), 2u);
    for (const auto& v : r.verification)
        EXPECT_TRUE(v.value("passed", false)) << v.dump();
}

TEST_F(ExperimentToModelDemo, AFailedOperationOrAnotherResultFailsItsStep)
{
    // A file that does not exist.
    const nlohmann::json missing = {{"id", "missing"},
                                    {"action", "run"},
                                    {"params", {{"what", "laboratory.import"}, {"file", "examples/laboratory/data/no-such-run.csv"}, {"role", "calibration"}}}};
    EXPECT_EQ(runSequence({kOpen, missing}), QStringLiteral("failed"));
    // The nominal model is not consistent with the run: a step that says it is fails.
    const nlohmann::json wrong = {{"id", "wrong"},
                                  {"action", "run"},
                                  {"params", {{"what", "laboratory.compare"}, {"kind", "transient"}, {"measured", {{"role", "calibration"}}}, {"verdict", "consistent"}}}};
    EXPECT_EQ(runSequence({kOpen, kImport, wrong}), QStringLiteral("failed"));
    // Nothing kept: no validation, no application, no calibrated comparison.
    for (const char* what : {"laboratory.validate", "laboratory.apply"}) {
        const nlohmann::json step = {{"id", "nothing-kept"}, {"action", "run"}, {"params", {{"what", what}}}};
        EXPECT_EQ(runSequence({kOpen, kImport, step}), QStringLiteral("failed")) << what;
    }
    // A three-parameter calibration said to be identified fails.
    const nlohmann::json overclaimed = {{"id", "overclaimed"},
                                        {"action", "run"},
                                        {"params",
                                         {{"what", "laboratory.calibrate"},
                                          {"parameters",
                                           {"mat-ex-lab-polymer.thermal.thermalConductivity", "mat-ex-lab-polymer.thermal.density", "mat-ex-lab-polymer.thermal.specificHeat"}},
                                          {"status", "calibrated"}}}};
    EXPECT_EQ(runSequence({kOpen, kImport, overclaimed}), QStringLiteral("failed"));
    // An unknown operation, an unknown tab.
    const nlohmann::json unknown = {{"id", "unknown"}, {"action", "run"}, {"params", {{"what", "laboratory.transmute"}}}};
    EXPECT_EQ(runSequence({kOpen, unknown}), QStringLiteral("failed"));
    const nlohmann::json tab = {{"id", "tab"}, {"action", "show"}, {"params", {{"panel", "laboratory"}, {"tab", "astrology"}}}};
    EXPECT_EQ(runSequence({kOpen, tab}), QStringLiteral("failed"));
}
