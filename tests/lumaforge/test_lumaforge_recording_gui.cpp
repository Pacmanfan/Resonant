// LumaForge records a Demo Studio demonstration as a narrated video (REQ-CHAT-20261207-003,
// RES-LUMA-040, ADR-000339): the window on its stage captured step by step, each line spoken by
// the configured voice, the video encoded and checked, the run folder with its manifest, subtitles
// and still picture; a recorded run that does not match what was spoken fails; what cannot be
// recorded is refused with the reason. The videos need ffmpeg and ffprobe: without them the
// recording tests are skipped (the refusal is still checked by the recorder's own message).
#include "DemoRecorder.h"
#include "DemoViewWidget.h"

#include "demo/Narration.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <optional>

using namespace lumaforge;
using nlohmann::json;

namespace {

QString demosFolder()
{
    return QDir(QStringLiteral(LUMAFORGE_SOURCE_DIR)).filePath(QStringLiteral("examples/lumaforge-demos"));
}

bool canRecord()
{
    return !resonant::demo::findVoiceTools().encoder.empty() && !resonant::demo::findProgram("ffprobe").empty();
}

// An environment variable for the length of a test.
class Environment {
public:
    Environment(const char* name, const std::string& value) : name_(name)
    {
        if (const char* before = std::getenv(name))
            before_ = before;
        if (value.empty())
            unsetenv(name);
        else
            setenv(name, value.c_str(), 1);
    }
    ~Environment()
    {
        if (before_)
            setenv(name_, before_->c_str(), 1);
        else
            unsetenv(name_);
    }

private:
    const char* name_;
    std::optional<std::string> before_;
};

json readJson(const QString& file)
{
    std::ifstream in(file.toStdString());
    return in ? json::parse(in, nullptr, false) : json();
}

// Whether the picture holds a strongly red and a strongly blue pixel (a computed rainbow does).
bool hasRainbow(const QImage& image)
{
    bool red = false, blue = false;
    for (int y = 0; y < image.height(); y += 2)
        for (int x = 0; x < image.width(); x += 2) {
            const QColor c = image.pixelColor(x, y);
            red = red || (c.red() > 220 && c.green() < 70 && c.blue() < 70);
            blue = blue || (c.blue() > 220 && c.red() < 110 && c.green() < 110);
        }
    return red && blue;
}

}  // namespace

TEST(LumaForgeDemoStudioGui, ADemonstrationIsRecordedAsANarratedVideoOfTheWindow)
{
    if (!canRecord())
        GTEST_SKIP() << "ffmpeg and ffprobe are needed to make and to check a video";
    // A voice of the test's own through the voice command: a tone, written by ffmpeg.
    const std::string ffmpeg = resonant::demo::findVoiceTools().encoder;
    const Environment command("RESONANT_NARRATION_COMMAND",
                              ffmpeg + " -loglevel error -y -f lavfi -i sine=frequency=220:duration=1.5 -metadata comment={text} {out}");
    const Environment engine("RESONANT_NARRATION_ENGINE", "test-tone");
    QTemporaryDir folder, kept;
    ASSERT_TRUE(folder.isValid());
    ASSERT_TRUE(kept.isValid());
    // The clips the engine speaks are kept here. One line has been spoken before: a shorter tone
    // under the name of the title's line, which the engine must not be asked for again.
    const Environment cache("RESONANT_NARRATION_CACHE", kept.path().toStdString());
    const auto catalogue = loadDemoCatalogue(demosFolder().toStdString());
    ASSERT_TRUE(catalogue) << catalogue.message();
    const DemoInfo* rainbow = findDemo(catalogue.value(), "A");
    ASSERT_NE(rainbow, nullptr);
    const auto presentation = loadDemoPresentation(*rainbow);
    ASSERT_TRUE(presentation) << presentation.message();
    const std::string titleLine = presentation.value().steps.front().narration;  // it has no placeholder
    ASSERT_EQ(titleLine.find('{'), std::string::npos);
    ASSERT_TRUE(QDir(kept.path()).mkpath(QStringLiteral("test-tone")));
    const QString keptTitle = QDir(kept.path()).absoluteFilePath(
        QStringLiteral("test-tone/") + QString::fromStdString(resonant::demo::voiceCacheName("test-tone", titleLine)));
    ASSERT_EQ(QProcess::execute(QString::fromStdString(ffmpeg), {QStringLiteral("-loglevel"), QStringLiteral("error"), QStringLiteral("-y"),
                                                                  QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                                                                  QStringLiteral("sine=frequency=330:duration=0.7"), keptTitle}),
              0);

    DemoRecorder recorder(demosFolder());
    DemoRecordingOptions options;
    options.demo = QStringLiteral("A");
    options.outputDirectory = folder.path();
    options.profile = QStringLiteral("preview");
    const DemoRecording recording = recorder.record(options);
    ASSERT_TRUE(recording.ok) << recording.message.toStdString();

    // The run folder and the video in it, checked against the profile.
    const QDir run(recording.runDirectory);
    EXPECT_TRUE(run.dirName().startsWith(QStringLiteral("lumaforge-a-rainbow-signature-"))) << run.dirName().toStdString();
    EXPECT_EQ(recording.video, run.absoluteFilePath(QStringLiteral("lumaforge-a-rainbow-signature.mp4")));
    EXPECT_GT(QFileInfo(recording.video).size(), 20000);
    EXPECT_TRUE(recording.check.startsWith(QStringLiteral("h264 1280 x 720, 15 fps, "))) << recording.check.toStdString();
    EXPECT_TRUE(recording.check.endsWith(QStringLiteral("sound aac"))) << recording.check.toStdString();

    // The manifest: what the recording script and the gallery read, and what was said.
    const json m = readJson(run.absoluteFilePath(QStringLiteral("run-manifest.json")));
    ASSERT_TRUE(m.is_object());
    EXPECT_EQ(m, recording.manifest);
    EXPECT_EQ(m.value("status", std::string()), "completed");
    EXPECT_EQ(m.value("profile", std::string()), "lumaforge-a-rainbow-signature");
    EXPECT_EQ(m.value("name", std::string()), "LumaForge A. Rainbow Signature");
    EXPECT_EQ(m.value("recordingProfile", std::string()), "preview");
    EXPECT_FALSE(m.value("finishedUtc", std::string()).empty());
    EXPECT_FALSE(m.value("applicationVersion", std::string()).empty());
    const json& video = m["video"];
    EXPECT_EQ(video.value("file", std::string()), "lumaforge-a-rainbow-signature.mp4");
    EXPECT_EQ(video.value("sha256", std::string()).size(), 64u);
    ASSERT_TRUE(video.contains("validated"));
    EXPECT_TRUE(video["validated"].value("ok", false)) << video["validated"].dump();
    EXPECT_EQ(video["validated"].value("codec", std::string()), "h264");
    EXPECT_EQ(video["validated"]["size"], json::array({1280, 720}));
    EXPECT_NEAR(video["validated"].value("seconds", 0.0), video.value("seconds", -1.0), 0.2);
    EXPECT_TRUE(m["run"].value("passed", false));

    // Every step with its line as spoken: filled from the run, by the test's voice.
    const json& steps = m["steps"];
    ASSERT_GE(steps.size(), 8u);
    EXPECT_EQ(steps.front().value("show", std::string()), "title");
    double before = -1.0;
    bool ran = false, checks = false;
    for (const json& s : steps) {
        const std::string text = s.value("text", std::string());
        EXPECT_EQ(text.find('{'), std::string::npos) << text;
        EXPECT_GT(s.value("start", -1.0), before) << s.dump();
        before = s.value("start", -1.0);
        EXPECT_EQ(s["narration"].value("engine", std::string()), "test-tone") << s.dump();
        // The title's line was kept from before (the shorter tone); every other line was spoken now.
        const bool title = s.value("show", std::string()) == "title";
        EXPECT_EQ(s["narration"].value("kept", !title), title) << s.dump();
        EXPECT_NEAR(s["narration"].value("seconds", 0.0), title ? 0.7 : 1.5, 0.05) << s.dump();
        EXPECT_TRUE(run.exists(QString::fromStdString(s["narration"].value("file", std::string())))) << s.dump();
        ran = ran || s.value("show", std::string()) == "run";
        if (s.value("show", std::string()) == "criteria") {
            checks = true;
            // The count the run found is in the line, as the run's manifest has it.
            const int orders = m["run"]["values"].value("ordersChecked", 0);
            EXPECT_GT(orders, 0);
            EXPECT_NE(text.find(std::to_string(orders) + " orders"), std::string::npos) << text;
        }
    }
    EXPECT_TRUE(ran);
    EXPECT_TRUE(checks);
    EXPECT_EQ(m["narration"].value("voice", std::string()), "synthesized");
    EXPECT_EQ(m["narration"]["engines"].value("test-tone", 0), static_cast<int>(steps.size()));
    // Every line now has its clip where the engine's clips are kept, for the next recording.
    EXPECT_EQ(QDir(QDir(kept.path()).absoluteFilePath(QStringLiteral("test-tone"))).entryList(QDir::Files).size(),
              static_cast<qsizetype>(steps.size()));

    // The subtitles (one cue a step), the still picture, the demonstration's own run.
    QFile srt(run.absoluteFilePath(QStringLiteral("narration.srt")));
    ASSERT_TRUE(srt.open(QIODevice::ReadOnly));
    EXPECT_EQ(srt.readAll().count("-->"), static_cast<qsizetype>(steps.size()));
    const QImage still(run.absoluteFilePath(QStringLiteral("package/thumbnail.png")));
    EXPECT_EQ(still.size(), QSize(640, 360));
    EXPECT_TRUE(run.exists(QStringLiteral("demo-run/manifest.json")));

    // The pictures are the window's: the title card first, then the computed colours in their view.
    QImage title, colour;
    for (const json& s : steps) {
        const QImage picture(run.absoluteFilePath(QString::fromStdString(s.value("picture", std::string()))));
        ASSERT_EQ(picture.size(), QSize(1280, 720)) << s.dump();
        if (s.value("show", std::string()) == "title")
            title = picture;
        if (s.value("view", std::string()) == "colour")
            colour = picture;
    }
    ASSERT_FALSE(title.isNull());
    ASSERT_FALSE(colour.isNull());
    EXPECT_FALSE(hasRainbow(title));
    EXPECT_TRUE(hasRainbow(colour));
}

// A view's caption names its scale only when the view states one: a chart whose axes carry the units
// has none, and "Scale: ." under it said nothing (seen in the first recordings).
TEST(LumaForgeDemoStudioGui, AViewWithoutAScaleIsCaptionedWithoutOne)
{
    DemoView map;
    map.method = "Fourier transform by a thin lens (back focal plane)";
    map.normalization = "relative to the peak";
    EXPECT_EQ(DemoViewWidget::caption(map), QStringLiteral("Fourier transform by a thin lens (back focal plane). Scale: relative to the peak."));
    DemoView bars;
    bars.method = "measured in the propagated field";
    EXPECT_EQ(DemoViewWidget::caption(bars), QStringLiteral("measured in the propagated field."));
    EXPECT_TRUE(DemoViewWidget::caption(DemoView{}).isEmpty());
    // The tooltip follows the same rule.
    DemoViewWidget widget;
    widget.setView(bars);
    EXPECT_FALSE(widget.toolTip().contains(QStringLiteral("Scale")));
    widget.setView(map);
    EXPECT_TRUE(widget.toolTip().endsWith(QStringLiteral("Scale: relative to the peak")));
}

// In the video's window a bar has little room: labels that do not fit under their bars go on two
// alternating lines instead of running into each other.
TEST(LumaForgeDemoStudioGui, BarLabelsThatDoNotFitTakeTwoLines)
{
    const QFontMetrics fm(QApplication::font());
    const std::vector<std::string> wide = {"in the picture", "rest of window", "beyond window", "unaccounted"};
    double room = 0.0;
    for (const std::string& label : wide)
        room = std::max(room, fm.horizontalAdvance(QString::fromStdString(label)) + 8.0);
    EXPECT_EQ(DemoViewWidget::barLabelLines(fm, wide, room), 1);
    EXPECT_EQ(DemoViewWidget::barLabelLines(fm, wide, 0.5 * room), 2);
    EXPECT_EQ(DemoViewWidget::barLabelLines(fm, {"-1", "0", "1"}, 30.0), 1);
    EXPECT_EQ(DemoViewWidget::barLabelLines(fm, {}, 10.0), 1);

    // Drawn, the chart keeps room under its frame for the label lines and the quantity under them:
    // the frame's lower edge (the lowest row that is mostly drawn) lies one text line higher when
    // the labels take two lines.
    DemoView view;
    view.id = "energy";
    view.title = "Where the light went";
    view.kind = "bars";
    view.quantity = "share of the incident light";
    view.values = {0.77, 0.08, 0.15, 0.0};
    view.labels = wide;
    view.maximum = 0.77;
    const auto roomUnderTheFrame = [&](int width, int* textHeight) {
        DemoViewWidget widget;
        widget.setView(view);
        widget.resize(width, 260);
        *textHeight = widget.fontMetrics().height();
        const QImage picture = widget.grab().toImage();
        const QRgb background = picture.pixel(1, 1);
        for (int y = picture.height() - 1; y >= 0; --y) {
            int drawn = 0;
            for (int x = 0; x < picture.width(); ++x)
                drawn += picture.pixel(x, y) != background;
            if (3 * drawn > 2 * picture.width())  // no line of text covers two thirds of the width
                return picture.height() - y;
        }
        return 0;
    };
    int h = 0;
    const int narrow = roomUnderTheFrame(400, &h);
    const int wideRoom = roomUnderTheFrame(900, &h);
    ASSERT_GT(h, 0);
    EXPECT_NEAR(wideRoom, 2 * h + 12, 4) << "one line of labels and the quantity";
    EXPECT_NEAR(narrow - wideRoom, h, 2) << "narrow " << narrow << ", wide " << wideRoom << ", a text line " << h;
}

TEST(LumaForgeDemoStudioGui, ARecordedRunThatDoesNotMatchWhatWasSpokenFailsTheRecording)
{
    if (!canRecord())
        GTEST_SKIP() << "ffmpeg and ffprobe are needed to make and to check a video";
    QTemporaryDir folder;
    ASSERT_TRUE(folder.isValid());
    DemoRecorder recorder(demosFolder());
    // The narration is made with the window's settings; the run that is recorded has another period.
    recorder.changeSettingBeforeTheRecordedRun(QStringLiteral("period"), 2.0);
    DemoRecordingOptions options;
    options.demo = QStringLiteral("rainbow-signature");
    options.outputDirectory = folder.path();
    options.profile = QStringLiteral("preview");
    options.voice = false;
    const DemoRecording recording = recorder.record(options);
    EXPECT_FALSE(recording.ok);
    EXPECT_TRUE(recording.message.contains(QStringLiteral("does not match its narration"))) << recording.message.toStdString();
    EXPECT_TRUE(recording.message.contains(QStringLiteral("'settings'"))) << recording.message.toStdString();
    EXPECT_TRUE(recording.video.isEmpty());
    // The failure is on record, and there is no video.
    ASSERT_FALSE(recording.runDirectory.isEmpty());
    const QDir run(recording.runDirectory);
    const json m = readJson(run.absoluteFilePath(QStringLiteral("run-manifest.json")));
    ASSERT_TRUE(m.is_object());
    EXPECT_EQ(m.value("status", std::string()), "failed");
    EXPECT_NE(m.value("message", std::string()).find("does not match its narration"), std::string::npos);
    EXPECT_FALSE(run.exists(QStringLiteral("lumaforge-a-rainbow-signature.mp4")));
    EXPECT_EQ(m["narration"].value("voice", std::string()), "none");
}

TEST(LumaForgeDemoStudioGui, WhatCannotBeRecordedIsRefusedWithTheReason)
{
    QTemporaryDir folder;
    ASSERT_TRUE(folder.isValid());
    const auto refused = [&](const QString& demo, const QString& profile, const QString& output, const QString& demos = demosFolder()) {
        DemoRecorder recorder(demos);
        DemoRecordingOptions options;
        options.demo = demo;
        options.profile = profile;
        options.outputDirectory = output;
        options.voice = false;
        const DemoRecording recording = recorder.record(options);
        EXPECT_FALSE(recording.ok);
        EXPECT_TRUE(recording.runDirectory.isEmpty()) << recording.runDirectory.toStdString();
        return recording.message;
    };
    EXPECT_TRUE(refused(QStringLiteral("Z"), QStringLiteral("preview"), folder.path()).contains(QStringLiteral("no demonstration 'Z'")));
    EXPECT_TRUE(refused(QStringLiteral("A"), QStringLiteral("cinema"), folder.path()).contains(QStringLiteral("no recording profile 'cinema'")));
    EXPECT_TRUE(refused(QStringLiteral("A"), QStringLiteral("preview"), folder.path(), folder.path()).contains(QStringLiteral("catalogue")));
    if (canRecord()) {
        EXPECT_TRUE(refused(QStringLiteral("A"), QStringLiteral("preview"), QString()).contains(QStringLiteral("no output folder")));
    }
    EXPECT_TRUE(QDir(folder.path()).isEmpty());
}
