// Demonstration versions and packages in the application (REQ-CHAT-20261128-046, RES-DEMO-030,
// ADR-000310): Demo Studio exports the selected demonstration as a package; a package with an id of
// the application's own is refused; a demonstration someone shared is imported, shown as imported
// with its own version, and runs to completion from its package's folder; a profile written in an
// older format is shown as migrated, with what its author should check; a demonstration that uses a
// component of its author's own runs, once imported, with the component its package brought, and that
// component is the demonstration's alone (REQ-CHAT-20261204-005).
#include "CameraDirector.h"
#include "DemoController.h"
#include "DemoStudioPanel.h"
#include "MainWindow.h"
#include "PythonSession.h"
#include "demo/DemoComponents.h"
#include "demo/Package.h"

#include <QDir>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <fstream>
#include <functional>

using namespace resonant::demo;
using json = nlohmann::json;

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

json readJson(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return json::parse(f.readAll().toStdString(), nullptr, false);
}

void writeText(const QString& file, const std::string& text)
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    std::ofstream(file.toStdString(), std::ios::binary | std::ios::trunc) << text;
}

class DemoPackagesTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(out_.path() + QStringLiteral("/runs"));
        // Imports go to a folder of the test's own, never the user's.
        demos().setUserDemonstrationsDirectory(out_.path() + QStringLiteral("/demonstrations"));
    }
    void TearDown() override
    {
        if (demos().isRunning())
            demos().stop();
        waitUntil([&] { return !demos().isRunning(); }, 30000);
        window_->pythonSession().stop();
        window_->close();
        window_.reset();
    }
    DemoController& demos() { return window_->demos(); }
    DemoStudioPanel& panel() { return window_->demoStudioPanel(); }
    // The user's own files lie outside Resonant's resources (the source tree of a development build), or they
    // are resources: the test runner's TMPDIR may be inside the checkout (scripts/run_tests.py scratch_root keeps
    // socket paths short), and then the system's /tmp is used (REQ-AUTO-20261202-002).
    static QString outsideResources()
    {
        const QString temp = QFileInfo(QDir::tempPath()).canonicalFilePath();
        const QString source = QFileInfo(QStringLiteral(RESONANT_SOURCE_DIR)).canonicalFilePath();
        return temp == source || temp.startsWith(source + QLatin1Char('/')) ? QStringLiteral("/tmp") : temp;
    }
    QTemporaryDir out_{outsideResources() + QStringLiteral("/resonant-demo-packages-XXXXXX")};
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(DemoPackagesTest, DemoStudioExportsAndImportsADemonstrationThatThenRunsFromItsPackage)
{
    // Exported from Demo Studio.
    ASSERT_TRUE(panel().selectProfile(QStringLiteral("demo-d-mechanical-resonance")));
    const QString folder = out_.path() + QStringLiteral("/demo-d-package");
    ASSERT_TRUE(panel().exportPackage(folder)) << panel().statusText().toStdString();
    EXPECT_TRUE(panel().statusText().startsWith(QStringLiteral("Package written"))) << panel().statusText().toStdString();
    const json manifest = readJson(folder + QStringLiteral("/package.json"));
    EXPECT_EQ(manifest["demonstration"]["id"], "demo-d-mechanical-resonance");
    EXPECT_TRUE(QFile::exists(folder + QStringLiteral("/examples/mechanics/a-vibrating-beam.resonant")));
    EXPECT_TRUE(QFile::exists(folder + QStringLiteral("/README.md")));
    // The application keeps its own demonstration D: importing it again is refused, with the reason.
    EXPECT_FALSE(panel().importPackage(folder));
    EXPECT_TRUE(panel().statusText().contains(QStringLiteral("has its own demonstration"))) << panel().statusText().toStdString();

    // A demonstration someone shared: demonstration D under an id and a version of its own.
    LoadedDemo shared = *demos().library().find("demo-d-mechanical-resonance");
    shared.profile.id = "demo-d-shared";
    shared.profile.name = "D. Mechanical resonance, as shared";
    shared.profile.profileVersion = "1.1";
    PackageOptions options;
    options.applicationVersion = "test";
    const QString sharedFolder = out_.path() + QStringLiteral("/shared");
    ASSERT_TRUE(writePackage(planPackage(shared, demos().resourceRoot().toStdString(), demos().library().bookmarks, options).take(),
                             sharedFolder.toStdString())
                    .ok());
    ASSERT_TRUE(panel().importPackage(sharedFolder)) << panel().statusText().toStdString();
    EXPECT_EQ(panel().selectedProfile(), QStringLiteral("demo-d-shared"));
    EXPECT_TRUE(panel().profileIds().contains(QStringLiteral("demo-d-mechanical-resonance")));
    EXPECT_TRUE(panel().profileText().contains(QStringLiteral("Version 1.1"))) << panel().profileText().toStdString();
    EXPECT_TRUE(panel().profileText().contains(QStringLiteral("imported from a demonstration package")));
    const LoadedDemo* imported = demos().library().find("demo-d-shared");
    ASSERT_NE(imported, nullptr);
    EXPECT_EQ(imported->origin, "imported");
    EXPECT_TRUE(QString::fromStdString(imported->root.string()).startsWith(demos().userDemonstrationsDirectory()));

    // It runs to completion from its package's folder, its numerical check included.
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().startProfile(QStringLiteral("demo-d-shared")));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; })) << "the run did not finish";
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    for (const StepRun& s : demos().lastRun().steps)
        EXPECT_EQ(s.outcome, StepOutcome::Done) << s.id << ": " << s.message;
    const DemoRun& run = demos().lastRun();
    EXPECT_EQ(run.profileId, "demo-d-shared");
    EXPECT_EQ(run.definition["origin"], "imported");
    EXPECT_EQ(run.definition["profileVersion"], "1.1");
    EXPECT_EQ(run.definition["profileFormat"]["current"], 2);
    ASSERT_FALSE(run.verification.empty());
    for (const json& v : run.verification)
        EXPECT_TRUE(v.value("passed", false)) << v.dump();
    // The project it opened is the package's copy, not the application's.
    EXPECT_TRUE(demos().resolve(QString::fromStdString(imported->profile.project)).startsWith(demos().userDemonstrationsDirectory()));
    // Run again, it is still the imported demonstration, from its own folder.
    ASSERT_TRUE(demos().restart());
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 2; })) << "the second run did not finish";
    EXPECT_EQ(finished.back().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    EXPECT_EQ(demos().lastRun().definition["origin"], "imported");
}

TEST_F(DemoPackagesTest, AProfileWrittenInAnOlderFormatIsShownAsMigratedWithWhatToCheck)
{
    // A resource root of the test's own, holding a version 1 profile.
    const QString root = out_.path() + QStringLiteral("/resources");
    writeText(root + QStringLiteral("/demos/profiles/demo-old.json"),
              json{{"format", kProfileFormat}, {"version", 1}, {"id", "demo-old"}, {"name", "An old demonstration"},
                   {"sequence", "demos/sequences/demo-old.json"}, {"data", {"data/plain.csv", "examples/rig.s2p (SYNTHETIC)"}},
                   {"story", {{"problem", "p"}, {"calculate", "c"}, {"assumptions", "a"}}}}
                  .dump(1));
    writeText(root + QStringLiteral("/demos/sequences/demo-old.json"),
              json{{"format", kSequenceFormat},
                   {"version", 1},
                   {"id", "demo-old"},
                   {"steps", {{{"id", "intro"}, {"action", "pause"}, {"params", {{"text", "Words only."}}}}}}}
                  .dump(1));
    demos().setResourceRoot(root);
    ASSERT_TRUE(demos().library().errors.empty()) << demos().library().errors.front();
    ASSERT_TRUE(panel().selectProfile(QStringLiteral("demo-old")));
    const QString text = panel().profileText();
    EXPECT_TRUE(text.contains(QStringLiteral("written in profile format 1"))) << text.toStdString();
    EXPECT_TRUE(text.contains(QStringLiteral("To check after the migration")));
    EXPECT_TRUE(text.contains(QStringLiteral("data/plain.csv (unstated)")));
    EXPECT_TRUE(text.contains(QStringLiteral("examples/rig.s2p (synthetic)")));
    // The file itself is not changed by reading it.
    EXPECT_EQ(readJson(root + QStringLiteral("/demos/profiles/demo-old.json"))["version"], 1);
}

TEST_F(DemoPackagesTest, AnImportedDemonstrationRunsWithTheComponentItsPackageBrought)
{
    // Demonstration D with a camera turn of its author's own, shared as a package (with the author's authorization).
    demos().setUserComponentFolder(out_.path() + QStringLiteral("/no-components-here"));
    struct Tempo {  // played fast: the camera's tempo, never its path
        CameraDirector& camera;
        ~Tempo() { camera.setTimeScale(1.0); }
    } tempo{demos().cameraDirector()};
    tempo.camera.setTimeScale(8.0);
    LoadedDemo shared = *demos().library().find("demo-d-mechanical-resonance");
    shared.profile.id = "demo-d-own-component";
    shared.profile.name = "D. Mechanical resonance, with a turn of its own";
    const QString authors = out_.path() + QStringLiteral("/authors-components");
    writeText(authors + QStringLiteral("/my-turn.json"),
              json{{"format", "resonant.demo-component"},
                   {"version", 1},
                   {"id", "my-turn"},
                   {"kind", "camera-sequence"},
                   {"name", "My turn"},
                   {"parameters", {{"subject", {{"description", "what to frame"}}}}},
                   {"steps", {{{"id", "frame"}, {"action", "camera"}, {"params", {{"op", "focus"}, {"object", "${subject}"}, {"seconds", 1}}}},
                              {{"id", "turn"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 45}, {"seconds", 1}}}}}}}
                  .dump(1));
    // The turn frames everything shown: D ends on its forced-response project.
    auto extra = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "x"}, {"steps", {
        {{"id", "spin"}, {"action", "use"}, {"params", {{"component", "my-turn"}, {"with", {{"subject", "scene"}}}}}}}}});
    ASSERT_TRUE(extra.ok()) << extra.message();
    shared.sequence.steps.push_back(extra.value().steps.front());
    PackageOptions options;
    options.applicationVersion = "test";
    options.componentFolders = {authors.toStdString()};
    options.includePrivate = true;
    options.authorization = "the component's author, to be passed on with the demonstration";
    const QString folder = out_.path() + QStringLiteral("/own-component");
    ASSERT_TRUE(writePackage(planPackage(shared, demos().resourceRoot().toStdString(), demos().library().bookmarks, options).take(), folder.toStdString()).ok());
    EXPECT_EQ(demos().components().find("my-turn"), nullptr);

    // Imported, its component is loaded with it, after the bundled ones, for it alone.
    ASSERT_TRUE(panel().importPackage(folder)) << panel().statusText().toStdString();
    const DemoComponent* own = demos().componentsOf("demo-d-own-component").find("my-turn");
    ASSERT_NE(own, nullptr);
    EXPECT_EQ(own->origin, "package");
    EXPECT_NE(demos().componentsOf("demo-d-own-component").find("orbit-reveal"), nullptr);  // the bundled ones too
    EXPECT_EQ(demos().components().find("my-turn"), nullptr);
    EXPECT_EQ(demos().componentsOf("demo-d-mechanical-resonance").find("my-turn"), nullptr);
    const LoadedDemo* imported = demos().library().find("demo-d-own-component");
    ASSERT_NE(imported, nullptr);
    const ValidationReport report = demos().validate(imported->sequence, &imported->profile);
    EXPECT_TRUE(report.in("components").empty()) << report.summary();

    // It runs to completion with the use resolved to the package's component, and its run says so.
    QSignalSpy finished(&demos(), &DemoController::runFinished);
    ASSERT_TRUE(demos().startProfile(QStringLiteral("demo-d-own-component")));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; })) << "the run did not finish";
    EXPECT_EQ(finished.front().at(0).toString(), QStringLiteral("completed")) << demos().lastRun().message;
    const std::vector<StepRun>& steps = demos().lastRun().steps;
    ASSERT_GE(steps.size(), 2u);
    EXPECT_EQ(steps[steps.size() - 2].id, "spin.frame");
    EXPECT_EQ(steps.back().id, "spin.turn");
    EXPECT_EQ(steps.back().outcome, StepOutcome::Done) << steps.back().message;
    const json manifest = readJson(demos().manifestPath());
    const json& components = manifest["reproduction"]["components"];
    ASSERT_EQ(components.size(), 1u) << manifest["reproduction"].dump().substr(0, 400);
    EXPECT_EQ(components[0]["component"], "my-turn");
    EXPECT_EQ(components[0]["origin"], "package");
    // The same use in a sequence that came with no package does not start: the component is not the application's.
    DemoSequence elsewhere = extra.take();
    EXPECT_FALSE(demos().start(elsewhere));
}
