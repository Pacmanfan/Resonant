#include "DemoRecorder.h"
#include "ui_DemoStudioWindow.h"

#include "DemoStudioWindow.h"
#include "DemoViewWidget.h"
#include "LumaTheme.h"
#include "LumaVersion.h"

#include "compute/ThreadPool.h"
#include "demo/Demo.h"
#include "demo/Narration.h"
#include "demo/Recording.h"
#include "foundation/Time.h"
#include "foundation/Version.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStandardPaths>
#include <QThread>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <thread>

namespace lumaforge {

namespace {

using json = nlohmann::json;
namespace demo = resonant::demo;

constexpr int kBarHeight = 108;          // the narration bar, in points
constexpr double kLead = 0.35;           // a step's picture is there this long before its voice starts
constexpr double kPause = 0.65;          // and stays this long after it ends
constexpr double kPressSeconds = 0.25;   // "Run the demonstration" is shown pressed this long
constexpr double kResultSeconds = 2.0;   // the result of the run is shown at least this long
constexpr double kFadeSeconds = 0.5;     // the title card gives way to the window
constexpr double kRunFramesPerSecond = 12.0;  // how often the window is captured while it calculates
constexpr int kRunBudgetSeconds = 900;   // a calculation longer than this is not recorded

QString qs(const std::string& text)
{
    return QString::fromStdString(text);
}

// The title card: the demonstration's letter, title and objective over the window.
class TitleCard : public QWidget {
public:
    TitleCard(const DemoInfo& demo, QWidget* parent)
        : QWidget(parent), letter_(qs(demo.letter)), title_(qs(demo.title)), objective_(qs(demo.objective))
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    void setOpacity(double opacity)
    {
        opacity_ = std::clamp(opacity, 0.0, 1.0);
        setVisible(opacity_ > 0.0);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const LumaPalette p = lumaPalette(QStringLiteral("dark"));
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(opacity_);
        painter.fillRect(rect(), p.ground);
        const int left = 96;
        const int width_ = width() - 2 * left;
        QFont f = font();
        f.setPointSizeF(13.0);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 1.5);
        painter.setFont(f);
        painter.setPen(p.muted);
        painter.drawText(QRect(left, 64, width_, 28), Qt::AlignLeft | Qt::AlignVCenter, DemoRecorder::tr("LUMAFORGE  ·  DEMO STUDIO"));

        // The letter in its frame, the title beside it.
        const QRect chip(left, 196, 96, 96);
        painter.setPen(QPen(p.accent, 2.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(chip, 14, 14);
        f = font();
        f.setPointSizeF(44.0);
        f.setWeight(QFont::DemiBold);
        painter.setFont(f);
        painter.setPen(p.accent);
        painter.drawText(chip, Qt::AlignCenter, letter_);
        f.setPointSizeF(40.0);
        painter.setFont(f);
        painter.setPen(p.text);
        painter.drawText(QRect(chip.right() + 32, chip.top(), width_ - chip.width() - 32, chip.height()), Qt::AlignLeft | Qt::AlignVCenter, title_);

        f = font();
        f.setPointSizeF(18.0);
        painter.setFont(f);
        painter.setPen(p.secondary);
        painter.drawText(QRect(left, chip.bottom() + 40, std::min(width_, 980), 170), static_cast<int>(Qt::AlignLeft) | static_cast<int>(Qt::AlignTop) | static_cast<int>(Qt::TextWordWrap), objective_);

        painter.setPen(QPen(p.border, 1.0));
        painter.drawLine(left, height() - 92, width() - left, height() - 92);
        f.setPointSizeF(12.5);
        painter.setFont(f);
        painter.setPen(p.muted);
        painter.drawText(QRect(left, height() - 80, width_, 28), Qt::AlignLeft | Qt::AlignVCenter,
                         DemoRecorder::tr("Computational optical design, diffractive engineering and microfabrication"));
    }

private:
    QString letter_, title_, objective_;
    double opacity_ = 1.0;
};

// The frame around the part of the window a step describes.
class StepFrame : public QWidget {
public:
    explicit StepFrame(QWidget* parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        hide();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(lumaPalette(QStringLiteral("dark")).accent, 2.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), 8, 8);
    }
};

// The narration, shown under the window as it is spoken.
class NarrationBar : public QWidget {
public:
    explicit NarrationBar(QWidget* parent) : QWidget(parent) { setFixedHeight(kBarHeight); }
    void setText(const QString& text)
    {
        text_ = text;
        update();
    }
    // The size the text is drawn at so that it fits the bar (0: it does not, even at the smallest).
    double fittingPointSize(const QString& text) const
    {
        for (double size : {15.5, 14.5, 13.5, 12.5}) {
            QFont f = font();
            f.setPointSizeF(size);
            const QRectF bounds = QFontMetricsF(f).boundingRect(textRect(), kFlags, text);
            if (bounds.height() <= textRect().height() + 0.5)
                return size;
        }
        return 0.0;
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const LumaPalette p = lumaPalette(QStringLiteral("dark"));
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(rect(), p.surface);
        painter.setPen(QPen(p.border, 1.0));
        painter.drawLine(0, 0, width(), 0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(p.accent);
        painter.drawRoundedRect(QRectF(28, 22, 4, height() - 44), 2, 2);
        if (text_.isEmpty())
            return;
        QFont f = font();
        const double size = fittingPointSize(text_);
        f.setPointSizeF(size > 0.0 ? size : 12.5);
        painter.setFont(f);
        painter.setPen(p.text);
        painter.drawText(textRect(), kFlags, text_);
    }

private:
    static constexpr int kFlags = static_cast<int>(Qt::AlignLeft) | static_cast<int>(Qt::AlignVCenter) | static_cast<int>(Qt::TextWordWrap);
    QRectF textRect() const { return QRectF(52, 10, width() - 52 - 44, height() - 20); }
    QString text_;
};

// What a narration line is spoken with.
struct Spoken {
    QString file;    // relative to the run folder; empty: the line is shown only
    double seconds = 0.0;
    QString engine;  // who speaks it
    QString reason;  // why nobody does
    bool kept = false;  // the clip is one the voice engine spoke before (the same line, the same engine)
};

struct Tool {
    bool ok = false;
    QString output, error;
};

Tool runTool(const std::vector<std::string>& command, const QString& directory, int seconds)
{
    Tool result;
    if (command.empty()) {
        result.error = QStringLiteral("no program");
        return result;
    }
    QStringList arguments;
    for (std::size_t k = 1; k < command.size(); ++k)
        arguments << qs(command[k]);
    QProcess process;
    if (!directory.isEmpty())
        process.setWorkingDirectory(directory);
    process.start(qs(command.front()), arguments);
    if (!process.waitForStarted(15000)) {
        result.error = QStringLiteral("%1 could not be started: %2").arg(qs(command.front()), process.errorString());
        return result;
    }
    process.closeWriteChannel();
    // The window stays alive while a tool works.
    QElapsedTimer timer;
    timer.start();
    while (process.state() != QProcess::NotRunning) {
        if (process.waitForFinished(100))
            break;
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        if (timer.elapsed() > static_cast<qint64>(seconds) * 1000) {
            process.kill();
            process.waitForFinished(5000);
            result.error = QStringLiteral("%1 did not finish within %2 s").arg(qs(command.front())).arg(seconds);
            return result;
        }
    }
    result.output = QString::fromUtf8(process.readAllStandardOutput());
    const QString errors = QString::fromUtf8(process.readAllStandardError()).trimmed();
    result.ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    if (!result.ok)
        result.error = QStringLiteral("%1 ended with code %2%3").arg(qs(command.front())).arg(process.exitCode()).arg(
            errors.isEmpty() ? QString() : QStringLiteral(": ") + errors.right(400));
    return result;
}

// A clip that exists and has a length.
bool clipWritten(const QString& file, double& seconds)
{
    if (!QFileInfo(file).isFile())
        return false;
    const auto length = demo::wavSeconds(file.toStdString());
    if (!length || !(length.value() > 0.0))
        return false;
    seconds = length.value();
    return true;
}

// Every line spoken by the first voice that can: the configured voice command (all lines in one
// start when it takes a batch), else espeak-ng, else nobody (RES-DEMO-014).
std::vector<Spoken> speak(const std::vector<std::string>& lines, const DemoPresentation& presentation, const QDir& run, bool wanted,
                          const demo::VoiceTools& tools, json& notes)
{
    std::vector<Spoken> spoken(lines.size());
    if (!wanted) {
        for (Spoken& s : spoken)
            s.reason = QStringLiteral("no voice was asked for");
        return spoken;
    }
    std::vector<QString> files;
    for (std::size_t k = 0; k < lines.size(); ++k)
        files.push_back(QStringLiteral("narration/%1-%2.wav").arg(k + 1, 3, 10, QLatin1Char('0')).arg(qs(presentation.steps[k].id)));

    if (!tools.voiceCommand.empty()) {
        // A line the engine has spoken before is taken from where its clips are kept (the same
        // text, the same engine: the same clip), as Resonant's recordings do, in the same place
        // (RESONANT_NARRATION_CACHE). So a recording made again says what the one before said, and
        // a clip that was found wrong is spoken again by removing it there. The others are spoken
        // now, in one start of the engine when its command takes a list.
        const std::string engineName = tools.voiceEngine.empty() ? std::string(demo::kUnnamedEngine) : tools.voiceEngine;
        const QString engine = qs(engineName);
        const QByteArray configured = qgetenv("RESONANT_NARRATION_CACHE");
        const QDir kept(QDir(configured.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/narration")
                                                  : QString::fromLocal8Bit(configured))
                            .absoluteFilePath(engine));
        kept.mkpath(QStringLiteral("."));
        std::vector<QString> clips(lines.size());
        std::vector<std::pair<std::string, std::string>> toSpeak;  // the clip to write, the line
        for (std::size_t k = 0; k < lines.size(); ++k) {
            clips[k] = kept.absoluteFilePath(qs(demo::voiceCacheName(engineName, lines[k])));
            double seconds = 0.0;
            if (clipWritten(clips[k], seconds)) {
                spoken[k].kept = true;
                continue;
            }
            QFile::remove(clips[k]);
            const auto same = [&](const auto& line) { return line.first == clips[k].toStdString(); };
            if (std::none_of(toSpeak.begin(), toSpeak.end(), same))
                toSpeak.emplace_back(clips[k].toStdString(), lines[k]);
        }
        if (toSpeak.empty()) {
            // Every line is kept: the engine is not started.
        } else if (demo::voiceCommandIsBatch(tools.voiceCommand)) {
            // The list is this run's own: runs at the same time share the kept clips, not the list.
            const QString list = run.absoluteFilePath(QStringLiteral("narration/batch.tsv"));
            QFile out(list);
            if (out.open(QIODevice::WriteOnly)) {
                out.write(QByteArray::fromStdString(demo::voiceBatchList(toSpeak)));
                out.close();
            }
            const auto command = demo::voiceBatchArguments(tools.voiceCommand, list.toStdString());
            if (!command) {
                notes.push_back("the voice command was not used: " + command.message());
            } else if (const Tool t = runTool(command.value(), run.absolutePath(), 300 + 120 * static_cast<int>(toSpeak.size())); !t.ok) {
                notes.push_back("the voice command failed: " + t.error.toStdString());
            }
            QFile::remove(list);
        } else {
            for (const auto& [clip, line] : toSpeak) {
                const auto command = demo::voiceCommandArguments(tools.voiceCommand, line, clip);
                if (!command) {
                    notes.push_back("the voice command was not used: " + command.message());
                    break;
                }
                if (const Tool t = runTool(command.value(), run.absolutePath(), 600); !t.ok) {
                    notes.push_back("the voice command failed: " + t.error.toStdString());
                    QFile::remove(qs(clip));
                }
            }
        }
        for (std::size_t k = 0; k < lines.size(); ++k) {
            const QString file = run.absoluteFilePath(files[k]);
            QFile::remove(file);
            if (QFile::copy(clips[k], file) && clipWritten(file, spoken[k].seconds)) {
                spoken[k].file = files[k];
                spoken[k].engine = engine;
            } else {
                spoken[k].kept = false;
            }
        }
    }
    for (std::size_t k = 0; k < lines.size(); ++k) {
        Spoken& s = spoken[k];
        if (!s.file.isEmpty())
            continue;
        if (tools.synthesizer.empty()) {
            s.reason = tools.voiceCommand.empty() ? QStringLiteral("no voice is installed (a voice command, or espeak-ng)")
                                                  : QStringLiteral("the voice command wrote no clip and espeak-ng is not installed");
            continue;
        }
        std::vector<std::string> command = {tools.synthesizer};
        for (const std::string& a : demo::synthesizerArguments(lines[k], run.absoluteFilePath(files[k]).toStdString()))
            command.push_back(a);
        const Tool t = runTool(command, run.absolutePath(), 120);
        if (t.ok && clipWritten(run.absoluteFilePath(files[k]), s.seconds)) {
            s.file = files[k];
            s.engine = QString::fromLatin1(demo::kEspeakEngine);
        } else {
            s.reason = t.ok ? QStringLiteral("espeak-ng wrote no clip") : t.error;
        }
    }
    return spoken;
}

// The video's own streams against what was asked for (RES-DEMO-020): a size, a rate or a length is
// claimed only when the file has it.
json checkVideo(const QString& file, const demo::VoiceTools& tools, const demo::RecordingProfile& profile, const demo::VideoPlan& plan)
{
    json v = {{"ok", false}};
    const QString beside = QFileInfo(qs(tools.encoder)).absoluteDir().absoluteFilePath(QStringLiteral("ffprobe"));
    const std::string probe = QFileInfo(beside).isExecutable() ? beside.toStdString() : demo::findProgram("ffprobe");
    if (probe.empty()) {
        v["reason"] = "ffprobe was not found: the video's streams were not checked";
        return v;
    }
    const Tool t = runTool({probe, "-v", "error", "-show_entries",
                            "stream=codec_type,codec_name,width,height,r_frame_rate,pix_fmt,nb_frames,duration:format=duration", "-of", "json",
                            file.toStdString()},
                           QString(), 60);
    if (!t.ok) {
        v["reason"] = "ffprobe could not read the video: " + t.error.toStdString();
        return v;
    }
    const json info = json::parse(t.output.toStdString(), nullptr, false);
    json video, audio;
    if (info.is_object() && info.contains("streams"))
        for (const json& stream : info["streams"])
            (stream.value("codec_type", std::string()) == "video" ? video : audio) = stream;
    const auto rate = [](const std::string& r) {
        const std::size_t slash = r.find('/');
        const double num = std::atof(r.substr(0, slash).c_str());
        const double den = slash == std::string::npos ? 1.0 : std::atof(r.substr(slash + 1).c_str());
        return den > 0.0 ? num / den : 0.0;
    };
    const auto number = [](const json& stream, const char* key) {
        return stream.is_object() ? std::atof(stream.value(key, std::string("0")).c_str()) : 0.0;
    };
    const double fps = video.is_object() ? rate(video.value("r_frame_rate", std::string("0"))) : 0.0;
    double seconds = 0.0;
    if (info.is_object() && info.contains("format") && info["format"].contains("duration"))
        seconds = std::atof(info["format"].value("duration", std::string("0")).c_str());
    const int w = video.is_object() ? video.value("width", 0) : 0, h = video.is_object() ? video.value("height", 0) : 0;
    json problems = json::array();
    if (!video.is_object() || video.value("codec_name", std::string()) != "h264")
        problems.push_back("the picture is not H.264");
    if (w != profile.width || h != profile.height)
        problems.push_back("the picture is " + std::to_string(w) + " x " + std::to_string(h) + ", not the size asked for");
    if (std::abs(fps - profile.fps) > 0.01)
        problems.push_back("the rate is " + std::to_string(fps) + " frames per second, not " + std::to_string(profile.fps));
    if (std::abs(seconds - plan.seconds) > 1.0 / profile.fps + 0.1)
        problems.push_back("it lasts " + std::to_string(seconds) + " s, not " + std::to_string(plan.seconds) + " s");
    if (plan.audio != audio.is_object())
        problems.push_back(audio.is_object() ? "it has a sound track that was not asked for" : "its sound track is missing");
    const long long frames = static_cast<long long>(number(video, "nb_frames"));
    if (frames > 0 && std::llabs(frames - plan.frames) > 1)
        problems.push_back("it holds " + std::to_string(frames) + " frames, not the " + std::to_string(plan.frames) + " planned (frames missing or repeated)");
    const double pictureSeconds = number(video, "duration"), soundSeconds = number(audio, "duration");
    if (audio.is_object() && pictureSeconds > 0.0 && soundSeconds > 0.0 && std::abs(soundSeconds - pictureSeconds) > 1.0 / profile.fps + 0.1)
        problems.push_back("its sound lasts " + std::to_string(soundSeconds) + " s and its picture " + std::to_string(pictureSeconds) +
                           " s: they are not synchronized");
    return {{"ok", problems.empty()},
            {"by", "ffprobe"},
            {"codec", video.is_object() ? video.value("codec_name", std::string()) : std::string()},
            {"size", json::array({w, h})},
            {"fps", fps},
            {"seconds", seconds},
            {"audio", audio.is_object() ? audio.value("codec_name", std::string()) : std::string("none")},
            {"frames", frames},
            {"pictureSeconds", pictureSeconds},
            {"soundSeconds", soundSeconds},
            {"problems", problems}};
}

// The picture being taken: the stage, the frames captured so far and the video's clock. A frame
// is at frame / fps; a picture that does not change is captured once and held.
struct Take {
    QWidget* stage = nullptr;
    QDir run;
    QSize size;
    double fps = 30.0;
    long long frame = 0;  // the video frame the next capture is
    std::vector<demo::FrameStamp> frames;
    qint64 bytes = 0;
    QString error;
    QImage last;

    double now() const { return static_cast<double>(frame) / fps; }
    long long framesFor(double seconds) const { return std::max(1LL, static_cast<long long>(std::ceil(seconds * fps - 1e-6))); }

    static void settle()
    {
        for (int k = 0; k < 3; ++k) {
            QCoreApplication::sendPostedEvents();
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
    }
    bool capture()
    {
        if (!error.isEmpty())
            return false;
        settle();
        last = stage->grab().toImage();
        if (last.size() != size) {
            error = QStringLiteral("the window was drawn at %1 x %2, not the %3 x %4 of the recording profile")
                        .arg(last.width())
                        .arg(last.height())
                        .arg(size.width())
                        .arg(size.height());
            return false;
        }
        const QString name = QStringLiteral("f-%1.png").arg(frames.size() + 1, 6, 10, QLatin1Char('0'));
        const QString file = run.absoluteFilePath(QStringLiteral("frames/") + name);
        if (!last.save(file, "PNG", 85)) {
            error = QStringLiteral("a frame could not be written: %1").arg(file);
            return false;
        }
        bytes += QFileInfo(file).size();
        frames.push_back({name.toStdString(), now()});
        return true;
    }
    // The picture as it is, for this long.
    bool hold(double seconds)
    {
        if (!capture())
            return false;
        frame += framesFor(seconds);
        return true;
    }
};

bool writeText(const QString& file, const QByteArray& text)
{
    QFile out(file);
    return out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(text) == text.size();
}

}  // namespace

DemoRecorder::DemoRecorder(const QString& demosDirectory, QObject* parent) : QObject(parent), demosDirectory_(demosDirectory)
{
}

void DemoRecorder::changeSettingBeforeTheRecordedRun(const QString& name, const QVariant& value)
{
    lateSettings_[name] = value;
}

DemoRecording DemoRecorder::record(const DemoRecordingOptions& options)
{
    DemoRecording out;
    const auto refuse = [&out](const QString& why) {
        out.ok = false;
        out.message = why;
        return out;
    };

    // What is recorded, and with what.
    auto catalogue = loadDemoCatalogue(demosDirectory_.toStdString());
    if (!catalogue)
        return refuse(qs(catalogue.message()));
    const DemoInfo* found = findDemo(catalogue.value(), options.demo.toStdString());
    if (!found)
        return refuse(tr("there is no demonstration '%1'").arg(options.demo));
    const DemoInfo info = *found;
    if (!info.available)
        return refuse(tr("demonstration %1 cannot be computed in this version").arg(qs(info.letter)));
    auto loaded = loadDemoPresentation(info);
    if (!loaded)
        return refuse(qs(loaded.message()));
    const DemoPresentation presentation = loaded.take();
    const demo::RecordingProfile* profile = demo::findRecordingProfile(options.profile.toStdString());
    if (!profile)
        return refuse(tr("there is no recording profile '%1'").arg(options.profile));
    const demo::VoiceTools tools = demo::findVoiceTools();
    if (tools.encoder.empty())
        return refuse(tr("ffmpeg was not found: a video cannot be made (RESONANT_FFMPEG names it)"));
    if (options.outputDirectory.isEmpty())
        return refuse(tr("no output folder was given"));

    auto* application = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (!application)
        return refuse(tr("a recording needs the window: LumaForge was started without one"));
    // Every recording in the dark theme, whatever the session uses; the session's own comes back.
    struct Theme {
        QApplication& application;
        QString before = currentLumaTheme();
        explicit Theme(QApplication& a) : application(a)
        {
            if (before != QStringLiteral("dark"))
                applyLumaTheme(application, QStringLiteral("dark"));
        }
        ~Theme()
        {
            if (before != QStringLiteral("dark") && !before.isEmpty())
                applyLumaTheme(application, before);
        }
    } theme(*application);

    // The stage: the picture's size in pixels, whatever the scale the window is drawn at.
    const QScreen* screen = QGuiApplication::primaryScreen();
    const double scale = screen ? screen->devicePixelRatio() : 1.0;
    const double stageWidth = profile->width / scale, stageHeight = profile->height / scale;
    if (std::abs(stageWidth - std::round(stageWidth)) > 1e-6 || std::abs(stageHeight - std::round(stageHeight)) > 1e-6)
        return refuse(tr("the recording profile's %1 x %2 pixels are not a whole number of points at the scale %3 (QT_SCALE_FACTOR)")
                          .arg(profile->width)
                          .arg(profile->height)
                          .arg(scale));
    QWidget stage(nullptr, Qt::Window | Qt::FramelessWindowHint);
    stage.setObjectName(QStringLiteral("demoRecordingStage"));
    stage.setWindowTitle(tr("LumaForge: recording %1").arg(qs(demoVideoName(info))));
    stage.setFixedSize(static_cast<int>(std::lround(stageWidth)), static_cast<int>(std::lround(stageHeight)));
    auto* layout = new QVBoxLayout(&stage);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* window = new DemoStudioWindow(demosDirectory_, &stage);
    window->setWindowFlags(Qt::Widget);
    layout->addWidget(window, 1);
    window->setVisible(true);
    auto* bar = new NarrationBar(&stage);
    layout->addWidget(bar);
    auto* card = new TitleCard(info, &stage);
    auto* frame = new StepFrame(&stage);
    if (!window->loadError().isEmpty() || !window->selectDemo(qs(info.id)))
        return refuse(tr("the Demo Studio could not open demonstration %1: %2").arg(qs(info.id), window->loadError()));
    Ui::DemoStudioWindow& ui = window->ui();
    QScrollArea* scroll = ui.detailScroll;

    // The calculation the narration is made from, with the window's settings.
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    std::unique_ptr<DemoRun> before;
    {
        resonant::compute::ThreadPool pool(static_cast<int>(cores > 2 ? cores - 1 : cores));
        auto computed = runDemo(info, window->parameterValues(), &pool);
        if (!computed)
            return refuse(tr("the demonstration could not be computed: %1").arg(qs(computed.message())));
        before = std::make_unique<DemoRun>(computed.take());
    }
    if (!before->passed)
        return refuse(tr("the demonstration did not meet its acceptance criteria: there is nothing to present"));
    const auto narrated = narrateAll(presentation, *before);
    if (!narrated)
        return refuse(tr("the narration cannot be made from the run: %1").arg(qs(narrated.message())));
    const std::vector<std::string>& lines = narrated.value();

    // The run folder.
    const QString id = qs(demoVideoId(info));
    const QString started = qs(resonant::utcNowIso8601());
    const QString stamp = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
    const QDir run(QDir(options.outputDirectory).absoluteFilePath(id + QLatin1Char('-') + stamp));
    for (const char* folder : {"frames", "narration", "package"})
        if (!run.mkpath(QString::fromLatin1(folder)))
            return refuse(tr("the run folder could not be made: %1").arg(run.absolutePath()));
    out.runDirectory = run.absolutePath();

    json notes = json::array();
    json steps = json::array();
    json video = {{"requested", true}, {"status", "not written"}};
    json narrationStatement = json::object();
    json runJson = before->toJson(false);
    const QString videoName = id + QStringLiteral(".mp4");
    const auto finish = [&](bool ok, const QString& message) {
        out.ok = ok;
        out.message = message;
        out.manifest = {
            {"format", "lumaforge.demo-recording"},
            {"version", 1},
            {"application", kLumaForgeName},
            {"applicationVersion", kLumaForgeVersion},
            {"coreVersion", resonant::kApplicationVersion},
            {"profile", id.toStdString()},
            {"name", demoVideoName(info)},
            {"demonstration",
             {{"id", info.id}, {"letter", info.letter}, {"title", info.title}, {"objective", info.objective}, {"definition", "demo.json"},
              {"presentation", kDemoPresentationFile}}},
            {"status", ok ? "completed" : "failed"},
            {"message", message.toStdString()},
            {"startedUtc", started.toStdString()},
            {"finishedUtc", resonant::utcNowIso8601()},
            {"recordingProfile", profile->id},
            {"recording",
             {{"profile", demo::toJson(*profile)},
              {"size", {profile->width, profile->height}},
              {"fps", profile->fps},
              {"scale", scale},
              {"clock", "the run is shown in real time (its frames carry the time they were taken); everything else is counted in frames, and a "
                        "picture that does not change is captured once and held"},
              {"content", "every frame is the Demo Studio window as drawn, with the narration bar under it; the title card and the frame around "
                          "the part a step describes are the recorder's and hold no result"}}},
            {"narration", narrationStatement},
            {"steps", steps},
            {"run", runJson},
            {"video", video},
            {"notes", notes},
            {"commandLine", "lumaforge --record-demo " + info.id + " --recording-profile " + profile->id + " --demo-voice " +
                                (options.voice ? "auto" : "off") + " --demo-output <folder>"},
        };
        writeText(run.absoluteFilePath(QStringLiteral("run-manifest.json")), QByteArray::fromStdString(out.manifest.dump(1) + "\n"));
        return out;
    };

    // The voice, before anything is recorded: a step lasts as long as its line.
    const std::vector<Spoken> spoken = speak(lines, presentation, run, options.voice, tools, notes);
    {
        std::map<std::string, int> byEngine;
        int none = 0;
        for (const Spoken& s : spoken)
            if (s.file.isEmpty())
                ++none;
            else
                ++byEngine[s.engine.toStdString()];
        narrationStatement = demo::voiceStatement(0, byEngine, none, tools, options.voice);
    }

    // On stage.
    stage.show();
    {
        QElapsedTimer shown;
        shown.start();
        while (shown.elapsed() < 400) {
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 20);
            QThread::msleep(10);
        }
    }
    card->setGeometry(window->geometry());
    card->raise();
    card->setOpacity(1.0);
    for (std::size_t k = 0; k < lines.size(); ++k)
        if (bar->fittingPointSize(qs(lines[k])) <= 0.0)
            return finish(false, tr("the narration of step '%1' is too long for the narration bar").arg(qs(presentation.steps[k].id)));

    Take take;
    take.stage = &stage;
    take.run = run;
    take.size = QSize(profile->width, profile->height);
    take.fps = profile->fps;

    // Where things are: a part of the window on the stage, and the scroll position that shows it.
    const auto onStage = [&stage](QWidget* w) { return QRect(w->mapTo(&stage, QPoint(0, 0)), w->size()); };
    const auto together = [&](const std::vector<QWidget*>& parts, QWidget* relativeTo) {
        QRect all;
        for (QWidget* w : parts)
            if (w && w->isVisibleTo(&stage))
                all |= QRect(w->mapTo(relativeTo, QPoint(0, 0)), w->size());
        return all;
    };
    const auto scrollTo = [&](const std::vector<QWidget*>& parts) {
        Take::settle();
        const QRect target = together(parts, scroll->widget());
        if (target.isNull())
            return true;
        QScrollBar* sb = scroll->verticalScrollBar();
        const int visible = scroll->viewport()->height();
        const int room = visible - target.height();
        const int to = std::clamp(target.top() - (room > 32 ? room / 2 : 16), sb->minimum(), sb->maximum());
        const int from = sb->value();
        if (to == from)
            return true;
        const int count = static_cast<int>(take.framesFor(0.4 + 0.3 * std::min(1.0, std::abs(to - from) / 700.0)));
        for (int k = 1; k <= count; ++k) {
            const double t = static_cast<double>(k) / count;
            sb->setValue(from + static_cast<int>(std::lround((to - from) * t * t * (3.0 - 2.0 * t))));
            if (!take.capture())
                return false;
            ++take.frame;
        }
        return true;
    };
    const auto mark = [&](const std::vector<QWidget*>& parts) {
        Take::settle();
        const QRect target = together(parts, &stage).adjusted(-7, -7, 7, 7) & onStage(scroll->viewport());
        if (target.isEmpty()) {
            frame->hide();
            return;
        }
        frame->setGeometry(target);
        frame->show();
        frame->raise();
    };

    std::vector<demo::AudioClip> clips;
    std::vector<demo::Subtitle> cues;
    // The step's line: on the bar now, spoken from `at`. Returns when the line ends.
    const auto say = [&](std::size_t k, double at) {
        const Spoken& s = spoken[k];
        const double seconds = s.file.isEmpty() ? demo::readingSeconds(lines[k]) : s.seconds;
        if (!s.file.isEmpty())
            clips.push_back({presentation.steps[k].id, s.file.toStdString(), at, s.seconds, 1.0, 0.0, 0.0});
        cues.push_back({at, at + seconds, lines[k]});
        json voice = s.file.isEmpty() ? json{{"source", "none"}, {"reason", s.reason.toStdString()}}
                                      : json{{"source", "synthesized"}, {"engine", s.engine.toStdString()}, {"file", s.file.toStdString()},
                                             {"kept", s.kept},
                                             {"seconds", s.seconds}};
        steps.push_back({{"id", presentation.steps[k].id},
                         {"show", presentation.steps[k].show},
                         {"view", presentation.steps[k].view},
                         {"text", lines[k]},
                         {"written", presentation.steps[k].narration},
                         {"start", at},
                         {"seconds", seconds},
                         {"narration", voice}});
        return at + seconds;
    };

    bool thumbnail = false;
    const auto keepThumbnail = [&] {
        if (take.last.isNull())
            return;
        thumbnail = take.last.scaledToWidth(640, Qt::SmoothTransformation).save(run.absoluteFilePath(QStringLiteral("package/thumbnail.png")), "PNG");
    };
    // The frame a step holds, by name (the frames may be removed once the video is checked).
    const auto pictured = [&] {
        if (!steps.empty() && !take.frames.empty())
            steps.back()["picture"] = "frames/" + take.frames.back().file;
    };
    const bool chosenThumbnail =
        std::any_of(presentation.steps.begin(), presentation.steps.end(), [](const PresentationStep& s) { return s.thumbnail; });

    const DemoRun* recorded = nullptr;
    for (std::size_t k = 0; k < presentation.steps.size(); ++k) {
        const PresentationStep& step = presentation.steps[k];
        bar->setText(qs(lines[k]));
        frame->hide();

        if (step.show == "title") {
            const double end = say(k, take.now() + kLead);
            if (!take.hold(end + kPause - take.now()))
                break;
            pictured();
            const int count = static_cast<int>(take.framesFor(kFadeSeconds));
            for (int f = 1; f <= count; ++f) {
                card->setOpacity(1.0 - static_cast<double>(f) / count);
                if (f < count) {
                    if (!take.capture())
                        break;
                    ++take.frame;
                }
            }
            continue;
        }

        if (step.show == "run") {
            for (const auto& [name, value] : lateSettings_)
                window->setParameter(name, value);
            if (!scrollTo({ui.runButton, ui.verdictLabel}))
                break;
            mark({ui.runButton});
            const double end = say(k, take.now() + kLead);
            if (!take.hold(kLead + 0.6))
                break;
            ui.runButton->setDown(true);
            if (!take.hold(kPressSeconds))
                break;
            ui.runButton->setDown(false);
            // The calculation, in real time: each frame at the time it was taken.
            const long long pressed = take.frame;
            QElapsedTimer wall;
            wall.start();
            ui.runButton->click();
            if (!window->isRunning()) {
                take.error = tr("the demonstration did not start: %1").arg(window->lastError());
                break;
            }
            mark({ui.progressBar, ui.statusLabel});
            qint64 capturedAt = -1000;
            while (window->isRunning()) {
                QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 10);
                const qint64 elapsed = wall.elapsed();
                const long long at = pressed + static_cast<long long>(std::llround(elapsed / 1000.0 * take.fps));
                if (window->isRunning() && elapsed - capturedAt >= static_cast<qint64>(1000.0 / kRunFramesPerSecond) && at >= take.frame) {
                    take.frame = at;
                    if (!take.capture())
                        break;
                    ++take.frame;
                    capturedAt = elapsed;
                }
                if (elapsed > static_cast<qint64>(kRunBudgetSeconds) * 1000) {
                    take.error = tr("the calculation did not finish within %1 s").arg(kRunBudgetSeconds);
                    break;
                }
                QThread::msleep(4);
            }
            if (!take.error.isEmpty())
                break;
            take.frame = std::max(take.frame, pressed + static_cast<long long>(std::llround(wall.elapsed() / 1000.0 * take.fps)));
            recorded = window->lastRun();
            if (!recorded || recorded->id != info.id) {
                take.error = tr("the demonstration could not be computed: %1").arg(window->lastError());
                break;
            }
            runJson = recorded->toJson(false);
            if (!recorded->passed) {
                take.error = tr("the recorded run did not meet its acceptance criteria");
                break;
            }
            // What was spoken must be what this run computed.
            const auto again = narrateAll(presentation, *recorded);
            if (!again) {
                take.error = tr("the narration cannot be made from the recorded run: %1").arg(qs(again.message()));
                break;
            }
            for (std::size_t n = 0; n < lines.size() && take.error.isEmpty(); ++n)
                if (again.value()[n] != lines[n])
                    take.error = tr("the recorded run does not match its narration at step '%1': it was made from \"%2\", and this run gives \"%3\"")
                                     .arg(qs(presentation.steps[n].id), qs(lines[n]), qs(again.value()[n]));
            if (!take.error.isEmpty())
                break;
            if (!scrollTo({ui.runButton, ui.verdictLabel}))
                break;
            mark({ui.verdictLabel});
            if (!take.hold(std::max(kResultSeconds, end + kPause - take.now())))
                break;
            pictured();
            continue;
        }

        // A part of the window.
        std::vector<QWidget*> parts;
        if (step.show == "explanation") {
            parts = {ui.titleLabel, ui.objectiveLabel, ui.explanationToggle, ui.explanationLabel};
        } else if (step.show == "settings") {
            parts = {ui.parametersGroup};
        } else if (step.show == "view") {
            const auto& views = recorded ? recorded->views : std::vector<DemoView>();
            const auto at = std::find_if(views.begin(), views.end(), [&](const DemoView& v) { return v.id == step.view; });
            const auto widgets = window->viewWidgets();
            const std::size_t index = static_cast<std::size_t>(at - views.begin());
            if (at == views.end() || index >= widgets.size()) {
                take.error = tr("step '%1': the window shows no view '%2'").arg(qs(step.id), qs(step.view));
                break;
            }
            parts = {widgets[index]->parentWidget()};
        } else if (step.show == "criteria") {
            parts = {ui.criteriaHeading, ui.criteriaTable};
        } else if (step.show == "measurements") {
            parts = {ui.measurementsHeading, ui.measurementsTable};
        } else {  // details
            if (!ui.detailsToggle->isChecked())
                ui.detailsToggle->click();
            parts = {ui.detailsToggle, ui.detailsLabel};
        }
        if (!scrollTo(parts))
            break;
        mark(parts);
        const double end = say(k, take.now() + kLead);
        if (!take.hold(end + kPause - take.now()))
            break;
        pictured();
        if (step.thumbnail || (!chosenThumbnail && !thumbnail && step.show == "view"))
            keepThumbnail();
    }
    frame->hide();
    stage.hide();
    if (!take.error.isEmpty())
        return finish(false, take.error);
    // The last picture stays to the end of its hold (a video ends with its last frame's time).
    if (!take.frames.empty())
        take.frames.push_back({take.frames.back().file, take.now()});
    if (!recorded)
        return finish(false, tr("the presentation did not run the demonstration"));

    // The demonstration's own run, beside the video.
    if (const auto written = writeDemoRun(*recorded, run.absoluteFilePath(QStringLiteral("demo-run")).toStdString()); !written)
        notes.push_back("the demonstration's run was not written: " + written.message());

    // The subtitles and the video.
    writeText(run.absoluteFilePath(QStringLiteral("narration.srt")), QByteArray::fromStdString(demo::toSrt(cues)));
    demo::VideoRequest request;
    request.frames = take.frames;
    request.clips = clips;
    request.fps = profile->fps;
    request.frameList = "frames/video-frames.txt";
    const QString partial = id + QStringLiteral(".partial.mp4");
    request.output = partial.toStdString();
    request.encoder = profile->encoder;
    const auto plan = demo::planVideo(request);
    if (!plan)
        return finish(false, tr("the video could not be planned: %1").arg(qs(plan.message())));
    if (!writeText(run.absoluteFilePath(qs(request.frameList)), QByteArray::fromStdString(plan.value().frameList)))
        return finish(false, tr("the frame list could not be written"));
    std::vector<std::string> command = {tools.encoder};
    command.insert(command.end(), plan.value().arguments.begin(), plan.value().arguments.end());
    QElapsedTimer encoding;
    encoding.start();
    const Tool encoded = runTool(command, run.absolutePath(), 3600);
    video = {{"requested", true},
             {"status", "failed"},
             {"file", videoName.toStdString()},
             {"encoder", "ffmpeg (H.264 video, AAC audio, MP4), run by LumaForge"},
             {"encoding", {{"crf", profile->encoder.crf}, {"preset", profile->encoder.preset}, {"audioKbps", profile->encoder.audioKbps}}},
             {"size", {profile->width, profile->height}},
             {"fps", profile->fps},
             {"frames", plan.value().frames},
             {"seconds", plan.value().seconds},
             {"captured", take.frames.size()},
             {"capturedBytes", take.bytes},
             {"audio", plan.value().audio},
             {"narrationClips", clips.size()},
             {"encodeSeconds", encoding.elapsed() / 1000.0},
             {"narration", "in the picture (the bar under the window) and, where a clip exists, in the sound track"},
             {"timing", "each captured frame at its time on the video's clock; each narration clip at the time its line appeared"}};
    if (!encoded.ok)
        return finish(false, tr("the video could not be encoded: %1").arg(encoded.error));
    const QString file = run.absoluteFilePath(videoName);
    QFile::remove(file);
    if (!QFile::rename(run.absoluteFilePath(partial), file))
        return finish(false, tr("the encoded video could not be named %1").arg(videoName));
    video["status"] = "written";
    video["bytes"] = QFileInfo(file).size();
    video["sha256"] = demo::sha256OfFile(file.toStdString());
    const json checked = checkVideo(file, tools, *profile, plan.value());
    video["validated"] = checked;
    if (!checked.value("ok", false)) {
        QString why = qs(checked.value("reason", std::string()));
        if (checked.contains("problems"))
            for (const json& p : checked["problems"])
                why += (why.isEmpty() ? QString() : QStringLiteral("; ")) + qs(p.get<std::string>());
        return finish(false, tr("the video was checked and %1").arg(why));
    }
    if (!thumbnail)
        notes.push_back("no still picture was taken: the presentation shows no view");

    out.video = file;
    out.check = QStringLiteral("%1 %2 x %3, %4 fps, %5 s, sound %6")
                    .arg(qs(checked.value("codec", std::string())))
                    .arg(profile->width)
                    .arg(profile->height)
                    .arg(checked.value("fps", 0.0))
                    .arg(checked.value("seconds", 0.0), 0, 'f', 2)
                    .arg(qs(checked.value("audio", std::string())));
    return finish(true, QString());
}

}  // namespace lumaforge
