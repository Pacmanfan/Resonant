// Records a Demo Studio demonstration as a narrated video (REQ-CHAT-20261207-003, RES-LUMA-040,
// ADR-000339): `lumaforge --record-demo`.
//
// The video is the Demo Studio window itself. The recorder puts the real window on a stage of
// the recording profile's size, with a narration bar under it, and drives it as a user would:
// it chooses the demonstration, presses "Run the demonstration" and scrolls to each part the
// demonstration's presentation (DemoPresentation.h) names. A title card and a frame around the
// part being described are all it adds.
//
// Every number spoken comes from the run. The voice has to exist before the recording starts, so
// the demonstration is calculated once beforehand with the window's settings and the narration
// is filled from that calculation; the run that is recorded is then compared with it, and a line
// that would read differently fails the recording.
//
// Planning is the core's (demo/Recording.h: the frame list, the encoder's arguments, the
// subtitles, the profiles; demo/Narration.h: the voice). This class runs the tools: the
// configured voice command or espeak-ng, ffmpeg, and ffprobe for the check of the video.
//
// The run is shown in real time (its frames carry the time they were taken); everything else is
// counted in frames, and a picture that does not change is captured once and held.
#pragma once

#include "DemoPresentation.h"

#include <QObject>
#include <QString>
#include <QVariant>

#include <nlohmann/json.hpp>

#include <map>

namespace lumaforge {

struct DemoRecordingOptions {
    QString demo;                                   // an id or a letter
    QString outputDirectory;                        // the run folder <video id>-<UTC time> is made in it
    QString profile = QStringLiteral("standard");  // a recording profile of the core (size, rate, encoder)
    bool voice = true;                              // false: the narration is shown only
};

struct DemoRecording {
    bool ok = false;
    QString message;       // why it failed
    QString runDirectory;  // empty when the recording failed before it had one
    QString video;         // the checked MP4
    QString check;         // "h264 1920 x 1080, 30 fps, 95.40 s, sound aac"
    nlohmann::json manifest;  // what run-manifest.json holds
};

class DemoRecorder : public QObject {
    Q_OBJECT
public:
    explicit DemoRecorder(const QString& demosDirectory, QObject* parent = nullptr);

    // Records the demonstration. Blocks until the video is written and checked, or it failed;
    // the window's events are processed meanwhile. The run folder and its manifest are written
    // in both cases once the recording has started.
    DemoRecording record(const DemoRecordingOptions& options);

    // A setting changed after the narration was made and before the recorded run. It exists for
    // the test of the comparison above: such a recording must fail.
    void changeSettingBeforeTheRecordedRun(const QString& name, const QVariant& value);

private:
    QString demosDirectory_;
    std::map<QString, QVariant> lateSettings_;
};

}  // namespace lumaforge
