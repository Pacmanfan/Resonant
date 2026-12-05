// Demonstration assets captured from a run (REQ-CHAT-20261128-055, RES-DEMO-010, ADR-000320): a
// completed run of Demonstration D writes its preview (the window after the named step), the
// thumbnail made from it, the run's scientific result summary and the asset record with each
// file's provenance and SHA-256; the summary's first natural frequency agrees with the
// Euler-Bernoulli cantilever computed here; a stopped run, or a step the demonstration does not
// have, writes nothing; Demo Studio shows the kept thumbnail with where it comes from.
#include "DemoAssetCapture.h"
#include "DemoController.h"
#include "DemoStudioPanel.h"
#include "MainWindow.h"
#include "PythonSession.h"
#include "demo/Assets.h"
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

const char* kDemo = "demo-d-mechanical-resonance";

class DemoAssetsTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1400, 900);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(runs_.path());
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
    QTemporaryDir runs_, assets_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(DemoAssetsTest, ACompletedRunWritesThePreviewThumbnailAndSummaryWithTheirProvenance)
{
    DemoAssetCapture capture(*window_, demos(), assets_.path(), QString::fromLatin1(kDemo), QStringLiteral("mode1"));
    ASSERT_FALSE(capture.done()) << capture.message().toStdString();
    QSignalSpy finished(&capture, &DemoAssetCapture::finished);
    ASSERT_TRUE(demos().startProfile(QString::fromLatin1(kDemo), false));
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }, 600000));
    ASSERT_TRUE(capture.written()) << capture.message().toStdString();

    const QDir folder(QDir(assets_.path()).absoluteFilePath(QString::fromLatin1(kDemo)));
    auto record = loadAssetRecord(folder.absoluteFilePath(QStringLiteral("assets.json")).toStdString());
    ASSERT_TRUE(record.ok()) << record.message();
    const AssetRecord& r = record.value();
    EXPECT_EQ(r.demonstration, kDemo);
    EXPECT_EQ(r.previewStep, "mode1");
    EXPECT_TRUE(checkAssetFolder(r, folder.absolutePath().toStdString()).empty());
    EXPECT_EQ(r.run.value("status", std::string()), "completed");
    EXPECT_EQ(r.run.value("startedUtc", std::string()), demos().lastRun().startedUtc);
    EXPECT_EQ(r.command, std::string("resonant --run-demo ") + kDemo + " --demo-assets demos/assets --demo-preview-step mode1");

    // The pictures: the window as it was, scaled; the thumbnail made from the preview.
    const QImage preview(folder.absoluteFilePath(QStringLiteral("preview.png")));
    const QImage thumbnail(folder.absoluteFilePath(QStringLiteral("thumbnail.png")));
    ASSERT_FALSE(preview.isNull());
    ASSERT_FALSE(thumbnail.isNull());
    const int windowWidth = r.run["window"][0].get<int>(), windowHeight = r.run["window"][1].get<int>();
    EXPECT_EQ(windowWidth, window_->grab().width());
    EXPECT_EQ(preview.width(), std::min(kPreviewWidth, windowWidth));
    EXPECT_NEAR(preview.height(), static_cast<double>(windowHeight) * preview.width() / windowWidth, 1.0);
    EXPECT_EQ(thumbnail.width(), kThumbnailWidth);
    EXPECT_EQ(r.find("preview")->width, preview.width());
    EXPECT_EQ(r.find("thumbnail")->height, thumbnail.height());
    EXPECT_EQ(r.find("thumbnail")->derivedFrom, "preview.png");

    // The summary holds the modal frequencies; the first is the Euler-Bernoulli cantilever's,
    // f1 = (1.8751^2 / (2 pi L^2)) sqrt(E I / (rho A)), for the project's aluminium beam
    // (L = 0.5 m, 30 x 5 mm, E = 69 GPa, rho = 2700 kg/m3).
    QFile file(folder.absoluteFilePath(QStringLiteral("results.json")));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const nlohmann::json results = nlohmann::json::parse(file.readAll().toStdString());
    EXPECT_EQ(results.value("format", std::string()), kResultSummaryFormat);
    const double L = 0.5, b = 0.030, h = 0.005, E = 69e9, rho = 2700.0;
    const double f1 = 1.8751 * 1.8751 / (2.0 * M_PI * L * L) * std::sqrt(E * (b * h * h * h / 12.0) / (rho * b * h));
    double recorded = 0.0;
    for (const nlohmann::json& s : results["steps"])
        if (s.value("id", std::string()) == "modal")
            recorded = s["numbers"]["frequenciesHz"][0].get<double>();
    EXPECT_NEAR(recorded, f1, 0.03 * f1);
    ASSERT_FALSE(results["verification"].empty());
    EXPECT_TRUE(results["verification"][0].value("passed", false));
    EXPECT_NEAR(results["verification"][0]["value"].get<double>(), f1, 0.03 * f1);
}

TEST_F(DemoAssetsTest, AStoppedRunOrAStepTheDemonstrationDoesNotHaveWritesNothing)
{
    DemoAssetCapture wrong(*window_, demos(), assets_.path(), QString::fromLatin1(kDemo), QStringLiteral("no-such-step"));
    EXPECT_TRUE(wrong.done());
    EXPECT_FALSE(wrong.written());
    EXPECT_TRUE(wrong.message().contains(QStringLiteral("no-such-step")));

    DemoAssetCapture capture(*window_, demos(), assets_.path(), QString::fromLatin1(kDemo), QStringLiteral("harmonic"));
    QSignalSpy finished(&capture, &DemoAssetCapture::finished);
    QSignalSpy stepDone(&demos(), &DemoController::stepFinished);
    ASSERT_TRUE(demos().startProfile(QString::fromLatin1(kDemo), false));
    ASSERT_TRUE(waitUntil([&] { return stepDone.count() >= 1; }));
    demos().stop();
    ASSERT_TRUE(waitUntil([&] { return finished.count() == 1; }));
    EXPECT_FALSE(capture.written());
    EXPECT_FALSE(QDir(capture.folder()).exists() && !QDir(capture.folder()).isEmpty());
}

TEST_F(DemoAssetsTest, DemoStudioShowsTheKeptThumbnailWithWhereItComesFrom)
{
    DemoStudioPanel& panel = window_->demoStudioPanel();
    panel.selectProfile(QString::fromLatin1(kDemo));
    const QString text = panel.profileText();
    EXPECT_TRUE(text.contains(QStringLiteral("Preview: the application after step"))) << text.left(400).toStdString();
    EXPECT_TRUE(text.contains(QStringLiteral("demos/assets/%1").arg(QString::fromLatin1(kDemo))));
}
