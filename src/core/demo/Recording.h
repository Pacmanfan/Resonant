// The video of a recorded demonstration (RES-DEMO-015, ADR-000246): from the frames the
// application captured and the narration clips, the frame list and the encoder's arguments.
// Frames are placed at the times they were captured and each clip at the time its step began,
// so picture and voice agree without assuming the capture kept its nominal rate. Planning only:
// the application runs the encoder (ffmpeg).
#pragma once

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::demo {

struct FrameStamp {
    std::string file;      // relative to the frame list's folder
    double seconds = 0.0;  // when it was captured, from the start of the run
};

struct AudioClip {
    std::string step;
    std::string file;      // relative to the folder the encoder runs in
    double start = 0.0;    // when it begins, from the start of the run
    double seconds = 0.0;  // its duration
    double volume = 1.0;   // a factor
    double fadeIn = 0.0, fadeOut = 0.0;  // seconds, at its ends
};

// How the picture and the sound are encoded (RES-DEMO-020): H.264 picture and AAC sound in MP4.
struct EncoderSettings {
    int crf = 20;                   // H.264's constant rate factor, 0 (lossless) .. 51: lower is better and larger
    int bitrateKbps = 0;            // a target bitrate of the picture instead (0: the quality factor decides)
    std::string preset = "medium";  // x264's effort, ultrafast .. veryslow: slower is smaller for the same quality
    int audioKbps = 160;
    Status validate() const;
};

struct VideoRequest {
    std::vector<FrameStamp> frames;
    std::vector<AudioClip> clips;
    double fps = 30.0;
    std::string frameList = "frames/video-frames.txt";  // written by the caller from VideoPlan::frameList
    std::string output = "video.mp4";
    bool silentTrack = false;  // an audio track of silence when there is no clip (so videos of a tour can be joined)
    EncoderSettings encoder;
    bool progress = false;     // the encoder reports its progress on its standard output (readEncoderProgress)
};

struct VideoPlan {
    std::string frameList;               // the content of the frame list (ffmpeg's concat format)
    std::vector<std::string> arguments;  // the encoder's arguments
    double seconds = 0.0;                // the video's duration
    int frames = 0;                      // its frame count at the fixed rate
    bool audio = false;
};
Result<VideoPlan> planVideo(const VideoRequest& request);

// Subtitles (RES-DEMO-017): the narration as SubRip (.srt) cues, in time order. A cue ends
// when its narration ends or the next one begins, whichever is first; long lines are wrapped.
struct Subtitle {
    double start = 0.0, end = 0.0;
    std::string text;
};
std::string toSrt(std::vector<Subtitle> cues);

// The arguments that join videos of the same size and rate into one (a tour).
std::vector<std::string> joinArguments(const std::string& listFile, const std::string& output, bool audio);
std::string joinList(const std::vector<std::string>& files);

// The encoder's progress, from ffmpeg's `-progress pipe:1` lines (key=value). A chunk may end in
// the middle of a line: `pending` keeps the rest for the next chunk.
struct EncoderProgress {
    long long frames = 0;   // encoded so far
    double seconds = 0.0;   // of the video written so far
    long long bytes = 0;    // its size so far
    bool done = false;      // the encoder said it ended
};
void readEncoderProgress(const std::string& chunk, std::string& pending, EncoderProgress& progress);

// --- Recording quality (RES-DEMO-020, REQ-CHAT-20261128-042) --------------------------------

// A recording profile: the picture's size and rate, the encoder, the 3D viewport's antialiasing and
// rendering quality, the clock and the composition. The picture is rendered at its size (the window
// is made that size); it is never scaled up from a smaller window.
struct RecordingProfile {
    std::string id, name, purpose;
    int width = 1920, height = 1080;
    double fps = 30.0;
    EncoderSettings encoder;
    int antialiasing = 4;                    // samples per pixel of the 3D viewport (MSAA); 0: none
    std::string renderQuality = "standard";  // standard | high: the volume layer's samples along a ray
    std::string clock = "frames";            // wall | frames
    std::string composition = "workspace";   // workspace | presentation
    Status validate() const;
};
// preview, standard, high-quality, presentation, high-resolution.
const std::vector<RecordingProfile>& recordingProfiles();
// Recording profiles of reusable components (RES-DEMO-029): offered after the built-in ones, which they never
// replace (a component with a built-in profile's id is ignored); a later one replaces an earlier one of its id.
void addRecordingProfiles(const std::vector<RecordingProfile>& profiles);
// The built-in profiles, then the added ones.
std::vector<RecordingProfile> allRecordingProfiles();
// A built-in or added profile (the pointer stays valid while the process runs).
const RecordingProfile* findRecordingProfile(std::string_view id);
nlohmann::json toJson(const RecordingProfile& profile);
// The volume layer's samples along its longest ray for a rendering quality (0: unknown quality).
int volumeSamplesFor(std::string_view renderQuality);

// --- Deterministic recording (RES-DEMO-019, REQ-CHAT-20261128-041) ---------------------------

// The clock a recording runs on.
// Wall: a timer captures the window at the nominal rate and each frame is stamped with the time it
//   was taken (how recordings worked before; a slow machine captures fewer frames).
// Frames: the frame scheduler. Frame k is at k / fps on the run's clock. The next frame is taken
//   only when the previous one has been drawn and saved, a calculation takes no time on that
//   clock, and holds, narration and animations are counted in frames: a machine slower than real
//   time renders the same frames, only later (offline), and none is dropped.
enum class RecordingClock { Wall, Frames };
std::string_view toString(RecordingClock clock);
std::optional<RecordingClock> recordingClockFromString(std::string_view text);

// The frame scheduler's clock: whole frames counted, never floating time accumulated.
class FrameClock {
public:
    explicit FrameClock(double fps = 30.0);
    double fps() const { return fps_; }
    long long frames() const { return frames_; }  // captured so far
    double now() const { return timeOf(frames_); }  // the time of the next frame
    double timeOf(long long frame) const { return static_cast<double>(frame) / fps_; }
    void tick() { ++frames_; }  // a frame was captured
    // The clock has reached `seconds` when the next frame would be at or after it (to a thousandth
    // of a frame, so a hold of exactly n frames is n frames).
    bool reached(double seconds) const { return static_cast<double>(frames_) >= seconds * fps_ - 1e-3; }
    // The frames a span of `seconds` occupies: the first whole number of frames that covers it.
    long long framesFor(double seconds) const;

private:
    double fps_;
    long long frames_ = 0;
};

// Two recordings of the same demonstration compared: their run manifests and frame indexes
// (frames/frames.json). They are reproduced when they hold the same frames at the same times, each
// with the same step, caption, views, camera and picture (the SHA-256 of its pixels), and the same
// configuration, versions, datasets, seeds, computed results and narration. Dates, wall-clock
// durations, run folders and measurements of the machine's speed are not compared.
//
// Each difference is also classed (REQ-CHAT-20261128-056): scientific (what was calculated, from
// what and with what: the configuration, versions, solvers, datasets, seeds, the steps' outcomes,
// results, captions, narration and sounds, the simulated instant a frame shows), presentation (how it
// was shown: the clock, the camera, the visualization settings, the frames' times, steps, views and
// callouts, the frame count and the video's properties) or rendering (only the pixels of a frame).
// A recording whose only differences are rendering ones is scientifically reproduced with an
// acceptable rendering variation (another driver, another anti-aliasing); a scientific difference
// never is.
struct RecordingComparison {
    bool reproduced = false;
    bool scientificallyReproduced = false;  // no scientific difference
    bool presentationReproduced = false;    // no presentation difference either; pictures may still differ
    long long frames = 0;             // frames compared
    long long identicalPictures = 0;  // of those, frames whose pixels are identical
    long long scientificDifferences = 0, presentationDifferences = 0, renderingDifferences = 0;
    std::vector<std::string> differences;  // what differs (at most kMaxDifferences listed)
    long long moreDifferences = 0;         // not listed
    std::vector<std::string> notes;        // what to know about the comparison (a wall-clock recording, ...)
    // What the differences amount to, in one sentence.
    std::string verdict() const;
    nlohmann::json toJson() const;
    static constexpr size_t kMaxDifferences = 40;
};
RecordingComparison compareRecordings(const nlohmann::json& manifestA, const nlohmann::json& framesA, const nlohmann::json& manifestB,
                                      const nlohmann::json& framesB);
// The keys of a step's result that measure the machine (wall time, speed), never compared.
bool isMachineMeasurement(std::string_view key);

// A recording's frame index (frames/frames.json) checked (REQ-CHAT-20261128-056): every frame named
// frame-NNNNNN.png once, numbered from 0 without a gap, its time after the previous frame's; on the
// frame clock frame k at k / fps exactly (to a microsecond). `missing` and `repeated` list frame
// numbers; `problems` says each finding in a sentence. A wall-clock recording's times are only
// checked for their order.
struct FrameIndexCheck {
    long long frames = 0;
    std::vector<long long> missing, repeated;
    long long outOfOrder = 0;  // frames whose time is not after the previous frame's
    long long offClock = 0;    // frame-clock frames not at k / fps
    std::vector<std::string> problems;
    bool ok() const { return problems.empty(); }
    nlohmann::json toJson() const;
};
FrameIndexCheck checkFrameIndex(const nlohmann::json& framesIndex, bool frameClock);

// --- The presentation package (RES-DEMO-020) ---------------------------------------------------

// What a finished recording is, readable without the application (Part XIII of Prompt 29): the
// demonstration, its version, the application and solver versions, the simulation configuration,
// the datasets, the visualization settings, the camera sequence, the picture's size, rate and
// duration, the recording's date, the provenance of what is shown and the scientific limitations.
// `name` and `limitations` are the demonstration profile's; `files` the package's files (relative).
nlohmann::json presentationManifest(const nlohmann::json& runManifest, const std::string& name, const std::vector<std::string>& limitations,
                                    const std::vector<std::string>& files);
// The scientific results of a run, as Markdown: each step's caption with its provenance and what it
// calculated, the exports with their SHA-256, and what the run says about its voice.
std::string resultSummary(const nlohmann::json& runManifest);
// How to make the recording again and check it (Markdown): the command line, the versions and
// SHA-256s it depends on, and the comparison.
std::string reproductionInstructions(const nlohmann::json& runManifest, const std::string& commandLine);

}  // namespace resonant::demo
