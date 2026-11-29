#include "NarrationVoice.h"

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>

using namespace resonant;
using namespace resonant::demo;

namespace {
QStringList qlist(const std::vector<std::string>& items)
{
    QStringList out;
    for (const std::string& s : items)
        out.append(QString::fromStdString(s));
    return out;
}
}  // namespace

NarrationVoice::NarrationVoice(QObject* parent) : QObject(parent), tools_(findVoiceTools()) {}

NarrationVoice::~NarrationVoice()
{
    stop();
}

Result<double> NarrationVoice::synthesize(const QString& text, const QString& file)
{
    using R = Result<double>;
    if (tools_.synthesizer.empty())
        return R::failure("no speech synthesizer (espeak-ng) was found");
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(QString::fromStdString(tools_.synthesizer), qlist(synthesizerArguments(text.toStdString(), file.toStdString())));
    if (!process.waitForStarted(5000))
        return R::failure("the speech synthesizer could not be started: " + process.errorString().toStdString());
    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(2000);
        return R::failure("the speech synthesizer did not finish within 30 s");
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return R::failure("the speech synthesizer failed: " + QString::fromLocal8Bit(process.readAll()).trimmed().left(200).toStdString());
    auto seconds = wavSeconds(file.toStdString());
    if (!seconds)
        return R::failure("the speech synthesizer wrote no usable clip (" + seconds.message() + ")");
    return seconds;
}

Status NarrationVoice::run(const std::vector<std::string>& command, int timeoutMs, const char* what)
{
    if (command.empty())
        return Status::failure(std::string(what) + " is empty");
    const std::string program = findProgram(command.front());
    if (program.empty())
        return Status::failure(std::string(what) + ": its program was not found");
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(QString::fromStdString(program), qlist({command.begin() + 1, command.end()}));
    if (!process.waitForStarted(10000))
        return Status::failure(std::string(what) + " could not be started: " + process.errorString().toStdString());
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(5000);
        return Status::failure(std::string(what) + " did not finish within " + std::to_string(timeoutMs / 1000) + " s");
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        // The last line it printed, without any path it may contain: reasons go into manifests.
        QString last = QString::fromLocal8Bit(process.readAll()).trimmed().section(QLatin1Char('\n'), -1).left(160);
        if (last.contains(QLatin1Char('/')))
            last = QStringLiteral("see its own output");
        return Status::failure(std::string(what) + " failed (exit " + std::to_string(process.exitCode()) + (last.isEmpty() ? ")" : "): " + last.toStdString()));
    }
    return Status::success();
}

Result<double> NarrationVoice::speakWithCommand(const QString& text, const QString& file)
{
    using R = Result<double>;
    auto command = voiceCommandArguments(tools_.voiceCommand, text.toStdString(), file.toStdString());
    if (!command)
        return R::failure(command.message());
    if (Status s = run(command.value(), 600000, "the voice command"); !s)
        return R::failure(s.message());
    auto seconds = wavSeconds(file.toStdString());
    if (!seconds)
        return R::failure("the voice command wrote no usable clip (" + seconds.message() + ")");
    return seconds;
}

Status NarrationVoice::speakBatchWithCommand(const QList<QPair<QString, QString>>& filesAndTexts, const QString& batchFile)
{
    std::vector<std::pair<std::string, std::string>> lines;
    for (const auto& [file, text] : filesAndTexts)
        lines.emplace_back(file.toStdString(), text.toStdString());
    QFile list(batchFile);
    if (!list.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return Status::failure("the list of lines for the voice command could not be written");
    list.write(QByteArray::fromStdString(voiceBatchList(lines)));
    list.close();
    auto command = voiceBatchArguments(tools_.voiceCommand, batchFile.toStdString());
    if (!command)
        return Status::failure(command.message());
    // An engine may take a while to start, and a while for each line.
    const Status s = run(command.value(), 300000 + 180000 * static_cast<int>(lines.size()), "the voice command");
    QFile::remove(batchFile);
    return s;
}

bool NarrationVoice::play(const QString& file, QString* error)
{
    stop();
    if (tools_.player.empty()) {
        if (error)
            *error = tr("no audio player (aplay, paplay, pw-play or ffplay) was found");
        return false;
    }
    if (!QFileInfo::exists(file)) {
        if (error)
            *error = tr("the clip does not exist");
        return false;
    }
    player_ = new QProcess(this);
    player_->setProcessChannelMode(QProcess::MergedChannels);
    QProcess* started = player_;
    connect(player_, &QProcess::finished, this, [this, started] {
        if (player_ == started) {
            player_ = nullptr;
            emit finished();
        }
        started->deleteLater();
    });
    connect(player_, &QProcess::errorOccurred, this, [this, started](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            if (player_ == started)
                player_ = nullptr;
            started->deleteLater();
        }
    });
    player_->start(QString::fromStdString(tools_.player), qlist(playerArguments(tools_.player, file.toStdString())));
    return true;
}

void NarrationVoice::stop()
{
    if (!player_)
        return;
    QProcess* p = player_;
    player_ = nullptr;  // its finished() is no longer the voice's
    p->disconnect(this);
    p->kill();
    p->waitForFinished(1000);
    p->deleteLater();
}

bool NarrationVoice::isPlaying() const
{
    return player_ != nullptr;
}
