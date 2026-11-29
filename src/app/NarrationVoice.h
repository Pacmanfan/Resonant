// The voice of a narration, in the application (RES-DEMO-014, ADR-000246): it runs the
// synthesizer (espeak-ng) to turn a narration text into a clip, and an audio player to speak a
// clip during a live walk-through. Which source a step uses is decided by demo::planVoice; the
// tools are external programs that are used when installed and never required.
#pragma once

#include "demo/Narration.h"

#include <QList>
#include <QObject>
#include <QPair>
#include <QString>

class QProcess;

class NarrationVoice : public QObject {
    Q_OBJECT
public:
    explicit NarrationVoice(QObject* parent = nullptr);
    ~NarrationVoice() override;

    const resonant::demo::VoiceTools& tools() const { return tools_; }
    void setTools(const resonant::demo::VoiceTools& tools) { tools_ = tools; }

    // Writes `text` as speech into the WAV file `file` and returns its duration. Bounded: a
    // synthesizer that does not answer is stopped and reported.
    resonant::Result<double> synthesize(const QString& text, const QString& file);
    // The configured voice command (any local speech engine): one line into `file`, or several
    // lines ({file, text} each) in one start of the engine. Bounded like the synthesizer. A batch
    // reports failure only when the command itself failed; each file is checked by the caller.
    resonant::Result<double> speakWithCommand(const QString& text, const QString& file);
    resonant::Status speakBatchWithCommand(const QList<QPair<QString, QString>>& filesAndTexts, const QString& batchFile);
    // Speaks a clip; a clip still playing is stopped first. False (with the reason) when there is no player.
    bool play(const QString& file, QString* error = nullptr);
    void stop();
    bool isPlaying() const;

signals:
    void finished();

private:
    resonant::Status run(const std::vector<std::string>& programAndArguments, int timeoutMs, const char* what);
    resonant::demo::VoiceTools tools_;
    QProcess* player_ = nullptr;
};
