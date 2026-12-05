#include "demo/Recording.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <mutex>
#include <set>

namespace resonant::demo {

namespace {
std::string number(double v, int digits = 6)
{
    char text[64];
    std::snprintf(text, sizeof text, "%.*f", digits, v);
    return text;
}
std::string quoted(const std::string& file)
{
    // The concat format's quoting: a quote inside a name is closed, escaped and reopened.
    std::string out = "'";
    for (char c : file)
        out += c == '\'' ? std::string("'\\''") : std::string(1, c);
    return out + "'";
}
constexpr double kTail = 0.5;  // the last picture stays this long after the last frame or word
}  // namespace

Result<VideoPlan> planVideo(const VideoRequest& request)
{
    using R = Result<VideoPlan>;
    if (request.frames.empty())
        return R::failure("no frames were captured: there is nothing to make a video from");
    if (!(request.fps > 0.0) || request.fps > 120.0)
        return R::failure("a video needs a frame rate between 0 and 120 frames per second");
    for (size_t k = 1; k < request.frames.size(); ++k)
        if (request.frames[k].seconds < request.frames[k - 1].seconds)
            return R::failure("the frame index is not in time order");
    for (const AudioClip& c : request.clips)
        if (c.start < 0.0 || !(c.seconds > 0.0) || c.file.empty() || c.volume < 0.0 || c.fadeIn < 0.0 || c.fadeOut < 0.0)
            return R::failure("the narration clip of step '" + c.step + "' has no file, start or duration");
    if (Status s = request.encoder.validate(); !s)
        return R::failure(s.message());

    VideoPlan plan;
    double end = request.frames.back().seconds;
    for (const AudioClip& c : request.clips)
        end = std::max(end, c.start + c.seconds);
    plan.seconds = end + kTail;
    plan.frames = static_cast<int>(std::ceil(plan.seconds * request.fps - 1e-9));
    plan.seconds = plan.frames / request.fps;

    // Each video frame shows the newest captured frame at its instant; a captured frame is
    // listed once, for as many video frames as it stays (a whole number of them: no drift).
    plan.frameList = "ffconcat version 1.0\n";
    size_t at = 0;
    int held = 0;
    const auto entry = [&] {
        if (held > 0)
            plan.frameList += "file " + quoted(request.frames[at].file) + "\nduration " + number(held / request.fps) + "\n";
    };
    for (int k = 0; k < plan.frames; ++k) {
        const double t = k / request.fps;
        size_t now = at;
        while (now + 1 < request.frames.size() && request.frames[now + 1].seconds <= t + 1e-9)
            ++now;
        if (now != at) {
            entry();
            at = now;
            held = 0;
        }
        ++held;
    }
    entry();
    plan.frameList += "file " + quoted(request.frames[at].file) + "\n";  // the format shows the last entry's duration only when it is repeated

    std::vector<std::string>& a = plan.arguments;
    a = {"-y", "-hide_banner", "-loglevel", "error", "-nostdin"};
    if (request.progress)
        a.insert(a.end(), {"-progress", "pipe:1", "-nostats"});  // key=value lines on the standard output
    a.insert(a.end(), {"-f", "concat", "-safe", "0", "-i", request.frameList});
    for (const AudioClip& c : request.clips) {
        a.push_back("-i");
        a.push_back(c.file);
    }
    const bool silent = request.clips.empty() && request.silentTrack;
    if (silent)
        a.insert(a.end(), {"-f", "lavfi", "-i", "anullsrc=r=44100:cl=stereo"});
    plan.audio = !request.clips.empty() || silent;
    // Even dimensions and the pixel format every player reads.
    std::string filter = "[0:v]fps=" + number(request.fps, 3) + ",scale=trunc(iw/2)*2:trunc(ih/2)*2,format=yuv420p[v]";
    if (!request.clips.empty()) {
        std::string mix;
        for (size_t k = 0; k < request.clips.size(); ++k) {
            const long long ms = std::llround(request.clips[k].start * 1000.0);
            const std::string label = "[a" + std::to_string(k + 1) + "]";
            // Its fades and level are the clip's own; then it is moved to its place.
            const AudioClip& c = request.clips[k];
            std::string shape;
            if (c.fadeIn > 0.0)
                shape += "afade=t=in:st=0:d=" + number(std::min(c.fadeIn, c.seconds), 3) + ",";
            if (c.fadeOut > 0.0) {
                const double d = std::min(c.fadeOut, c.seconds);
                shape += "afade=t=out:st=" + number(c.seconds - d, 3) + ":d=" + number(d, 3) + ",";
            }
            if (c.volume != 1.0)
                shape += "volume=" + number(c.volume, 3) + ",";
            filter += ";[" + std::to_string(k + 1) + ":a]aresample=44100,aformat=sample_fmts=fltp:channel_layouts=stereo," + shape + "adelay=" +
                      std::to_string(ms) + ":all=1" + label;
            mix += label;
        }
        filter += ";" + mix + (request.clips.size() > 1 ? "amix=inputs=" + std::to_string(request.clips.size()) + ":normalize=0:duration=longest," : "anull,") +
                  "apad[a]";
    }
    a.insert(a.end(), {"-filter_complex", filter, "-map", "[v]"});
    if (!request.clips.empty())
        a.insert(a.end(), {"-map", "[a]"});
    else if (silent)
        a.insert(a.end(), {"-map", "1:a"});
    const EncoderSettings& e = request.encoder;
    a.insert(a.end(), {"-c:v", "libx264", "-preset", e.preset});
    if (e.bitrateKbps > 0)  // a target bitrate, with the peaks it may reach
        a.insert(a.end(), {"-b:v", std::to_string(e.bitrateKbps) + "k", "-maxrate", std::to_string(e.bitrateKbps * 3 / 2) + "k", "-bufsize",
                           std::to_string(e.bitrateKbps * 2) + "k"});
    else
        a.insert(a.end(), {"-crf", std::to_string(e.crf)});
    a.insert(a.end(), {"-r", number(request.fps, 3)});
    if (plan.audio)
        a.insert(a.end(), {"-c:a", "aac", "-b:a", std::to_string(e.audioKbps) + "k", "-ar", "44100", "-ac", "2"});
    a.insert(a.end(), {"-t", number(plan.seconds, 3), "-movflags", "+faststart", request.output});
    return plan;
}

namespace {
std::string srtTime(double seconds)
{
    const long long ms = std::llround(std::max(0.0, seconds) * 1000.0);
    char text[32];
    std::snprintf(text, sizeof text, "%02lld:%02lld:%02lld,%03lld", ms / 3600000, ms / 60000 % 60, ms / 1000 % 60, ms % 1000);
    return text;
}
// Lines of at most about 42 characters, broken at spaces: what a subtitle line holds.
std::string wrapped(const std::string& text)
{
    std::string out, line, word;
    const auto flush = [&] {
        if (line.empty())
            line = word;
        else if (line.size() + 1 + word.size() <= 42)
            line += " " + word;
        else {
            out += line + "\n";
            line = word;
        }
        word.clear();
    };
    for (char c : text) {
        if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
            if (!word.empty())
                flush();
        } else
            word += c;
    }
    if (!word.empty())
        flush();
    return out + line;
}
}  // namespace

std::string toSrt(std::vector<Subtitle> cues)
{
    std::stable_sort(cues.begin(), cues.end(), [](const Subtitle& a, const Subtitle& b) { return a.start < b.start; });
    std::string out;
    int number = 0;
    for (size_t k = 0; k < cues.size(); ++k) {
        double end = cues[k].end;
        if (k + 1 < cues.size())
            end = std::min(end, cues[k + 1].start);  // one cue at a time
        const std::string text = wrapped(cues[k].text);
        if (text.empty() || end - cues[k].start < 0.05)
            continue;  // nothing to read, or no time to read it
        out += std::to_string(++number) + "\n" + srtTime(cues[k].start) + " --> " + srtTime(end) + "\n" + text + "\n\n";
    }
    return out;
}

std::string joinList(const std::vector<std::string>& files)
{
    std::string list = "ffconcat version 1.0\n";
    for (const std::string& f : files)
        list += "file " + quoted(f) + "\n";
    return list;
}

std::vector<std::string> joinArguments(const std::string& listFile, const std::string& output, bool audio)
{
    // Re-encoded, so stops whose streams differ slightly still join into one clean file.
    std::vector<std::string> a = {"-y", "-hide_banner", "-loglevel", "error", "-nostdin", "-f", "concat", "-safe", "0", "-i", listFile,
                                  "-c:v", "libx264", "-preset", "medium", "-crf", "20", "-pix_fmt", "yuv420p"};
    if (audio)
        a.insert(a.end(), {"-c:a", "aac", "-b:a", "160k", "-ar", "44100", "-ac", "2"});
    else
        a.push_back("-an");
    a.insert(a.end(), {"-movflags", "+faststart", output});
    return a;
}

// --- the encoder and recording profiles (RES-DEMO-020) -----------------------------------------

namespace {
const std::vector<std::string>& presets()
{
    static const std::vector<std::string> p = {"ultrafast", "superfast", "veryfast", "faster", "fast", "medium", "slow", "slower", "veryslow"};
    return p;
}
}  // namespace

Status EncoderSettings::validate() const
{
    if (crf < 0 || crf > 51)
        return Status::failure("the quality factor (crf) is between 0 (lossless) and 51");
    if (bitrateKbps < 0 || bitrateKbps > 400000)
        return Status::failure("a video bitrate is between 1 and 400 000 kbit/s (0: the quality factor decides)");
    if (std::find(presets().begin(), presets().end(), preset) == presets().end())
        return Status::failure("the encoder preset '" + preset + "' is not one of ultrafast, superfast, veryfast, faster, fast, medium, slow, slower, veryslow");
    if (audioKbps < 32 || audioKbps > 512)
        return Status::failure("the sound's bitrate is between 32 and 512 kbit/s");
    return Status::success();
}

void readEncoderProgress(const std::string& chunk, std::string& pending, EncoderProgress& progress)
{
    pending += chunk;
    size_t start = 0;
    for (size_t end = pending.find('\n'); end != std::string::npos; end = pending.find('\n', start)) {
        const std::string line = pending.substr(start, end - start);
        start = end + 1;
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        char* rest = nullptr;
        if (key == "frame")
            progress.frames = std::strtoll(value.c_str(), &rest, 10);
        else if (key == "out_time_us" || key == "out_time_ms")  // both are microseconds in ffmpeg
            progress.seconds = std::max(0.0, std::strtod(value.c_str(), &rest) * 1e-6);
        else if (key == "total_size")
            progress.bytes = std::max(0LL, std::strtoll(value.c_str(), &rest, 10));
        else if (key == "progress")
            progress.done = value.rfind("end", 0) == 0;
    }
    pending.erase(0, start);
}

Status RecordingProfile::validate() const
{
    if (id.empty())
        return Status::failure("a recording profile needs an id");
    if (width < 320 || height < 240 || width > 7680 || height > 4320 || width % 2 != 0 || height % 2 != 0)
        return Status::failure("a recording's picture is between 320 x 240 and 7680 x 4320 pixels, with even sides");
    if (!(fps >= 1.0 && fps <= 60.0))
        return Status::failure("a recording's rate is between 1 and 60 frames per second");
    if (Status s = encoder.validate(); !s)
        return s;
    if (antialiasing != 0 && antialiasing != 2 && antialiasing != 4 && antialiasing != 8 && antialiasing != 16)
        return Status::failure("antialiasing is 0, 2, 4, 8 or 16 samples per pixel");
    if (volumeSamplesFor(renderQuality) == 0)
        return Status::failure("the rendering quality is 'standard' or 'high'");
    if (!recordingClockFromString(clock))
        return Status::failure("the clock is 'wall' or 'frames'");
    if (composition != "workspace" && composition != "presentation")
        return Status::failure("the composition is 'workspace' or 'presentation'");
    return Status::success();
}

const std::vector<RecordingProfile>& recordingProfiles()
{
    // Validated on the machine they were written on, as the documentation's table says: a profile is
    // a set of settings, not a promise that every machine renders it.
    static const std::vector<RecordingProfile> profiles = [] {
        std::vector<RecordingProfile> p;
        const auto add = [&p](std::string id, std::string name, std::string purpose, int w, int h, double fps, EncoderSettings e, int aa,
                              std::string quality, std::string clock, std::string composition) {
            p.push_back({std::move(id), std::move(name), std::move(purpose), w, h, fps, std::move(e), aa, std::move(quality), std::move(clock),
                         std::move(composition)});
        };
        // The clean layout in every profile: the main window with all its panels is taller than 1080
        // pixels, so the whole workspace cannot be a 720p or 1080p picture (--demo-composition workspace
        // still records it, at the size the window can have).
        add("preview", "Preview", "a quick look at a take: small, fast to encode, on the wall clock", 1280, 720, 15.0, {28, 0, "veryfast", 96}, 0,
            "standard", "wall", "presentation");
        add("standard", "Standard", "1080p, every frame rendered, a balanced quality factor", 1920, 1080, 30.0, {20, 0, "medium", 160}, 4,
            "standard", "frames", "presentation");
        add("high-quality", "High quality", "1080p with a lower quality factor, more antialiasing and the finer volume rendering", 1920, 1080, 30.0,
            {16, 0, "slow", 192}, 8, "high", "frames", "presentation");
        add("presentation", "Presentation", "1080p for an audience and for sharing: a fixed bitrate (a predictable size for players and slides)",
            1920, 1080, 30.0, {18, 8000, "slow", 192}, 4, "high", "frames", "presentation");
        add("high-resolution", "High resolution", "4K (3840 x 2160) in the presentation layout; rendering and encoding take much longer", 3840,
            2160, 30.0, {18, 0, "slow", 192}, 4, "high", "frames", "presentation");
        return p;
    }();
    return profiles;
}

namespace {
// The added profiles: a deque, so a pointer to one stays valid when others are added; replaced ones stay
// in it, hidden by the newer one of the same id.
std::mutex& addedMutex()
{
    static std::mutex m;
    return m;
}
std::deque<RecordingProfile>& added()
{
    static std::deque<RecordingProfile> profiles;
    return profiles;
}
}  // namespace

void addRecordingProfiles(const std::vector<RecordingProfile>& profiles)
{
    std::lock_guard<std::mutex> lock(addedMutex());
    for (const RecordingProfile& p : profiles) {
        const bool builtIn = std::any_of(recordingProfiles().begin(), recordingProfiles().end(), [&](const RecordingProfile& b) { return b.id == p.id; });
        if (!builtIn)
            added().push_back(p);
    }
}

std::vector<RecordingProfile> allRecordingProfiles()
{
    std::vector<RecordingProfile> all = recordingProfiles();
    std::lock_guard<std::mutex> lock(addedMutex());
    for (auto it = added().begin(); it != added().end(); ++it) {
        const bool newer = std::any_of(std::next(it), added().end(), [&](const RecordingProfile& later) { return later.id == it->id; });
        if (!newer)
            all.push_back(*it);
    }
    return all;
}

const RecordingProfile* findRecordingProfile(std::string_view id)
{
    for (const RecordingProfile& p : recordingProfiles())
        if (p.id == id)
            return &p;
    std::lock_guard<std::mutex> lock(addedMutex());
    for (auto it = added().rbegin(); it != added().rend(); ++it)
        if (it->id == id)
            return &*it;
    return nullptr;
}

nlohmann::json toJson(const RecordingProfile& p)
{
    nlohmann::json encoder = {{"codec", "H.264 (libx264), AAC sound, MP4"}, {"preset", p.encoder.preset}, {"audioKbps", p.encoder.audioKbps}};
    if (p.encoder.bitrateKbps > 0)
        encoder["bitrateKbps"] = p.encoder.bitrateKbps;
    else
        encoder["crf"] = p.encoder.crf;
    return {{"id", p.id},
            {"name", p.name},
            {"purpose", p.purpose},
            {"size", nlohmann::json::array({p.width, p.height})},
            {"fps", p.fps},
            {"encoder", encoder},
            {"antialiasing", p.antialiasing},
            {"renderQuality", p.renderQuality},
            {"clock", p.clock},
            {"composition", p.composition}};
}

int volumeSamplesFor(std::string_view renderQuality)
{
    if (renderQuality == "standard")
        return 260;  // what the wave experiment draws with on screen
    if (renderQuality == "high")
        return 520;
    return 0;
}

// --- deterministic recording (RES-DEMO-019) ------------------------------------------------

std::string_view toString(RecordingClock clock)
{
    return clock == RecordingClock::Frames ? "frames" : "wall";
}

std::optional<RecordingClock> recordingClockFromString(std::string_view text)
{
    if (text == "frames")
        return RecordingClock::Frames;
    if (text == "wall")
        return RecordingClock::Wall;
    return std::nullopt;
}

FrameClock::FrameClock(double fps) : fps_(fps > 0.0 ? fps : 30.0) {}

long long FrameClock::framesFor(double seconds) const
{
    if (!(seconds > 0.0))
        return 0;
    return static_cast<long long>(std::ceil(seconds * fps_ - 1e-3));
}

bool isMachineMeasurement(std::string_view key)
{
    // How long something took on this machine, or how fast it ran: they differ between runs.
    // Keys of the manifests, and the labels a panel's summary gives them ("Solver time=0.031 s").
    static const std::set<std::string, std::less<>> keys = {"elapsedSeconds", "solverSeconds", "wallSeconds",   "computeSeconds",
                                                            "renderSeconds",  "encodeSeconds", "cellUpdatesPerSecond", "performance",
                                                            "startedUtc",     "finishedUtc",   "computedOn",    "Solver time",
                                                            "Elapsed time",   "Run time"};
    return keys.count(key) > 0;
}

namespace {

// The differences found: all counted, the first ones kept.
// The class of a difference, from where it was found (RecordingComparison).
enum class DifferenceClass { Scientific, Presentation, Rendering };

DifferenceClass classify(const std::string& line)
{
    const auto starts = [&](const char* prefix) { return line.rfind(prefix, 0) == 0; };
    if (starts("a recording has no reproduction record"))
        return DifferenceClass::Scientific;  // what it was made from is unknown: never an acceptable variation
    if (line.find(": the pictures differ") != std::string::npos || line.find("without the SHA-256 of their pixels") != std::string::npos)
        return DifferenceClass::Rendering;
    for (const char* p : {"reproduction.configuration", "reproduction.application", "reproduction.solvers", "reproduction.datasets",
                          "reproduction.seeds", "profile", "sequence", "status", "steps"})
        if (starts(p))
            return DifferenceClass::Scientific;
    if (starts("frame ") && line.find(" simulationSeconds") != std::string::npos)
        return DifferenceClass::Scientific;
    return DifferenceClass::Presentation;
}

struct Differences {
    std::vector<std::string> lines;
    long long total = 0;
    long long scientific = 0, presentation = 0, rendering = 0;
    void add(std::string line)
    {
        ++total;
        switch (classify(line)) {
        case DifferenceClass::Scientific: ++scientific; break;
        case DifferenceClass::Presentation: ++presentation; break;
        case DifferenceClass::Rendering: ++rendering; break;
        }
        if (lines.size() < RecordingComparison::kMaxDifferences)
            lines.push_back(std::move(line));
    }
};

std::string shown(const nlohmann::json& v)
{
    std::string t = v.dump();
    return t.size() > 80 ? t.substr(0, 77) + "..." : t;
}

// What two values differ in, below `where`. Numbers agree to a relative 1e-12: the same arithmetic
// gives the same bits; this forgives only a printed rounding.
void differ(const nlohmann::json& a, const nlohmann::json& b, const std::string& where, Differences& out)
{
    if (a.is_number() && b.is_number()) {
        const double x = a.get<double>(), y = b.get<double>();
        if (std::abs(x - y) > 1e-12 * std::max({1.0, std::abs(x), std::abs(y)}))
            out.add(where + ": " + shown(a) + " vs " + shown(b));
        return;
    }
    if (a.type() != b.type()) {
        out.add(where + ": " + shown(a) + " vs " + shown(b));
        return;
    }
    if (a.is_object()) {
        std::set<std::string> keys;
        for (const auto& [k, v] : a.items())
            keys.insert(k);
        for (const auto& [k, v] : b.items())
            keys.insert(k);
        for (const std::string& k : keys) {
            if (isMachineMeasurement(k))
                continue;
            const std::string at = where + "." + k;
            if (!a.contains(k) || !b.contains(k))
                out.add(at + (a.contains(k) ? ": only in the first" : ": only in the second"));
            else
                differ(a[k], b[k], at, out);
        }
        return;
    }
    if (a.is_array()) {
        if (a.size() != b.size()) {
            out.add(where + ": " + std::to_string(a.size()) + " vs " + std::to_string(b.size()) + " entries");
            return;
        }
        for (size_t k = 0; k < a.size(); ++k)
            differ(a[k], b[k], where + "[" + std::to_string(k) + "]", out);
        return;
    }
    // A summary line "label=value" whose label is a measurement of the machine (a panel's "Solver time").
    if (a.is_string() && b.is_string()) {
        const std::string& x = a.get_ref<const std::string&>();
        const std::string& y = b.get_ref<const std::string&>();
        const size_t eq = x.find('=');
        if (eq != std::string::npos && y.compare(0, eq + 1, x, 0, eq + 1) == 0 && isMachineMeasurement(std::string_view(x).substr(0, eq)))
            return;
    }
    if (a != b)
        out.add(where + ": " + shown(a) + " vs " + shown(b));
}

nlohmann::json member(const nlohmann::json& j, const char* key)
{
    return j.is_object() && j.contains(key) ? j[key] : nlohmann::json();
}

}  // namespace

nlohmann::json FrameIndexCheck::toJson() const
{
    return {{"ok", ok()},     {"frames", frames},         {"missing", missing}, {"repeated", repeated},
            {"outOfOrder", outOfOrder}, {"offClock", offClock}, {"problems", problems}};
}

FrameIndexCheck checkFrameIndex(const nlohmann::json& index, bool frameClock)
{
    FrameIndexCheck c;
    const nlohmann::json list = member(index, "frames");
    const double fps = member(index, "fps").is_number() ? member(index, "fps").get<double>() : 0.0;
    if (!list.is_array()) {
        c.problems.push_back("the frame index has no list of frames");
        return c;
    }
    c.frames = static_cast<long long>(list.size());
    std::map<long long, int> seen;
    double previous = -1.0;
    for (size_t k = 0; k < list.size(); ++k) {
        const std::string name = list[k].is_object() ? list[k].value("frame", std::string()) : std::string();
        long long number = -1;
        if (name.size() == 16 && name.rfind("frame-", 0) == 0 && name.compare(12, 4, ".png") == 0 &&
            std::all_of(name.begin() + 6, name.begin() + 12, [](char ch) { return ch >= '0' && ch <= '9'; }))
            number = std::stoll(name.substr(6, 6));
        if (number < 0) {
            c.problems.push_back("frame " + std::to_string(k) + " is not named frame-NNNNNN.png ('" + name + "')");
            continue;
        }
        if (++seen[number] == 2)
            c.repeated.push_back(number);
        const double t = list[k].is_object() && list[k].contains("seconds") && list[k]["seconds"].is_number() ? list[k]["seconds"].get<double>() : -1.0;
        if (k > 0 && !(t > previous))
            ++c.outOfOrder;
        if (frameClock && fps > 0.0 && std::abs(t - static_cast<double>(number) / fps) > 1e-6)
            ++c.offClock;
        previous = t;
    }
    const long long last = seen.empty() ? -1 : seen.rbegin()->first;
    for (long long n = 0; n <= last; ++n)
        if (!seen.count(n))
            c.missing.push_back(n);
    const auto listed = [](const std::vector<long long>& v) {
        std::string out;
        for (size_t k = 0; k < v.size() && k < 10; ++k)
            out += (k ? ", " : "") + std::to_string(v[k]);
        return v.size() > 10 ? out + ", ..." : out;
    };
    if (!c.missing.empty())
        c.problems.push_back(std::to_string(c.missing.size()) + " frame(s) missing: " + listed(c.missing));
    if (!c.repeated.empty())
        c.problems.push_back(std::to_string(c.repeated.size()) + " frame(s) listed more than once: " + listed(c.repeated));
    if (c.outOfOrder > 0)
        c.problems.push_back(std::to_string(c.outOfOrder) + " frame(s) not after the frame before them");
    if (c.offClock > 0)
        c.problems.push_back(std::to_string(c.offClock) + " frame(s) not at their frame number over the rate");
    return c;
}

nlohmann::json RecordingComparison::toJson() const
{
    nlohmann::json j = {{"reproduced", reproduced},
                        {"scientificallyReproduced", scientificallyReproduced},
                        {"presentationReproduced", presentationReproduced},
                        {"verdict", verdict()},
                        {"frames", frames},
                        {"identicalPictures", identicalPictures},
                        {"differencesByClass",
                         {{"scientific", scientificDifferences}, {"presentation", presentationDifferences}, {"rendering", renderingDifferences}}},
                        {"differences", differences},
                        {"notes", notes}};
    if (moreDifferences > 0)
        j["moreDifferences"] = moreDifferences;
    return j;
}

std::string RecordingComparison::verdict() const
{
    if (reproduced)
        return "reproduced: the same results, presentation and pictures";
    if (presentationReproduced)
        return "scientifically reproduced, with an acceptable rendering variation: " + std::to_string(renderingDifferences) +
               " frame(s) differ in their pixels only";
    if (scientificallyReproduced)
        return "scientifically reproduced; the presentation differs in " + std::to_string(presentationDifferences) +
               " place(s) (camera, visualization, timing or frames)";
    return "not reproduced: " + std::to_string(scientificDifferences) + " scientific difference(s) (configuration, versions, data or results)";
}

RecordingComparison compareRecordings(const nlohmann::json& manifestA, const nlohmann::json& framesA, const nlohmann::json& manifestB,
                                      const nlohmann::json& framesB)
{
    RecordingComparison c;
    Differences out;
    // First what the recordings were made from and with: a difference there explains the rest.
    const nlohmann::json ra = member(manifestA, "reproduction"), rb = member(manifestB, "reproduction");
    if (ra.is_null() || rb.is_null())
        out.add("a recording has no reproduction record (made before deterministic recording, or not recorded)");
    for (const char* part : {"clock", "configuration", "application", "solvers", "datasets", "seeds", "camera", "visualization"})
        differ(member(ra, part), member(rb, part), std::string("reproduction.") + part, out);
    const auto clockOf = [](const nlohmann::json& r) {
        const nlohmann::json clock = member(r, "clock");
        return clock.is_object() ? clock.value("name", std::string()) : std::string();
    };
    if (clockOf(ra) == "wall" || clockOf(rb) == "wall")
        c.notes.push_back("a recording ran on the wall clock: its frames were taken when the machine was ready, so their number and "
                          "times differ from run to run (the frame clock records the same frames each time)");
    for (const char* key : {"profile", "sequence", "sequenceVersion", "status"})
        differ(member(manifestA, key), member(manifestB, key), key, out);
    // What each step did and calculated, and what it said.
    const nlohmann::json sa = member(manifestA, "steps"), sb = member(manifestB, "steps");
    if (sa.size() != sb.size())
        out.add("steps: " + std::to_string(sa.size()) + " vs " + std::to_string(sb.size()));
    else
        for (size_t k = 0; k < sa.size(); ++k) {
            const std::string at = "steps[" + sa[k].value("id", std::to_string(k)) + "]";
            for (const char* key : {"id", "action", "outcome", "result", "caption", "narration", "sounds"})
                differ(member(sa[k], key), member(sb[k], key), at + "." + key, out);
        }
    for (const char* key : {"fps", "count", "size", "composition"})
        differ(member(member(manifestA, "frames"), key), member(member(manifestB, "frames"), key), std::string("frames.") + key, out);
    for (const char* key : {"status", "seconds", "frames", "fps", "size", "audio", "narrationClips"})
        differ(member(member(manifestA, "video"), key), member(member(manifestB, "video"), key), std::string("video.") + key, out);
    // Frame by frame: the same picture at the same time, of the same step, from the same camera.
    const nlohmann::json fa = member(framesA, "frames"), fb = member(framesB, "frames");
    differ(member(framesA, "fps"), member(framesB, "fps"), "frames.json fps", out);
    if (!fa.is_array() || !fb.is_array())
        out.add("a recording has no frame index");
    else {
        if (fa.size() != fb.size())
            out.add("frames: " + std::to_string(fa.size()) + " vs " + std::to_string(fb.size()));
        const size_t n = std::min(fa.size(), fb.size());
        c.frames = static_cast<long long>(n);
        long long unhashed = 0;
        for (size_t k = 0; k < n; ++k) {
            const nlohmann::json& x = fa[k];
            const nlohmann::json& y = fb[k];
            const std::string at = "frame " + std::to_string(k);
            for (const char* key : {"seconds", "step", "caption", "views", "narration", "annotations", "camera", "simulationSeconds"})
                differ(member(x, key), member(y, key), at + " " + key, out);
            const std::string ha = x.value("sha256", std::string()), hb = y.value("sha256", std::string());
            if (ha.empty() || hb.empty())
                ++unhashed;
            else if (ha == hb)
                ++c.identicalPictures;
            else
                out.add(at + ": the pictures differ");
        }
        if (unhashed > 0)
            out.add(std::to_string(unhashed) + " frame(s) without the SHA-256 of their pixels: their pictures were not compared");
    }
    c.reproduced = out.total == 0;
    c.scientificDifferences = out.scientific;
    c.presentationDifferences = out.presentation;
    c.renderingDifferences = out.rendering;
    c.scientificallyReproduced = out.scientific == 0;
    c.presentationReproduced = out.scientific == 0 && out.presentation == 0;
    c.moreDifferences = out.total - static_cast<long long>(out.lines.size());
    c.differences = std::move(out.lines);
    return c;
}

// --- the presentation package (RES-DEMO-020) -------------------------------------------------

namespace {
std::string text(const nlohmann::json& j, const char* key, const std::string& otherwise = std::string())
{
    return j.is_object() && j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : otherwise;
}
// A value as one line of Markdown: numbers and strings as they are, anything else as compact JSON.
std::string inline_(const nlohmann::json& v)
{
    std::string t = v.is_string() ? v.get<std::string>() : v.dump();
    for (char& c : t)
        if (c == '\n' || c == '|')
            c = ' ';
    return t.size() > 240 ? t.substr(0, 237) + "..." : t;
}
}  // namespace

nlohmann::json presentationManifest(const nlohmann::json& run, const std::string& name, const std::vector<std::string>& limitations,
                                    const std::vector<std::string>& files)
{
    const nlohmann::json r = member(run, "reproduction"), video = member(run, "video");
    const std::string id = text(run, "profile").empty() ? text(run, "sequence") : text(run, "profile");
    nlohmann::json provenance = nlohmann::json::array();
    for (const auto& step : member(run, "steps"))
        if (step.contains("caption"))
            provenance.push_back({{"step", text(step, "id")}, {"caption", text(member(step, "caption"), "text")},
                                  {"provenance", text(member(step, "caption"), "provenance")}});
    nlohmann::json picture = {{"file", text(video, "file")}, {"size", member(video, "size")}, {"fps", member(video, "fps")}, {"seconds", member(video, "seconds")},
                              {"frames", member(video, "frames")}, {"bytes", member(video, "bytes")}, {"sha256", text(video, "sha256")}};
    if (video.contains("validated"))
        picture["validated"] = video["validated"];
    return {{"format", "resonant.presentation-package"},
            {"version", 1},
            {"demonstration", {{"id", id}, {"name", name}, {"sequence", text(run, "sequence")}, {"version", text(run, "sequenceVersion")},
                               {"sha256", text(member(member(r, "configuration"), "sequence"), "sha256")}}},
            {"application", r.contains("application") ? r["application"] : nlohmann::json{{"version", text(run, "applicationVersion")}}},
            {"solvers", member(r, "solvers")},
            {"simulation", member(run, "simulation")},
            {"project", member(run, "project")},
            {"datasets", member(r, "datasets")},
            {"seeds", member(r, "seeds")},
            {"visualization", member(r, "visualization")},
            {"camera", member(r, "camera")},
            {"video", picture},
            {"recording", member(run, "recording")},
            {"clock", member(r, "clock")},
            {"recordedUtc", text(run, "startedUtc")},
            {"finishedUtc", text(run, "finishedUtc")},
            {"status", text(run, "status")},
            {"provenance",
             {{"captions", provenance},
              {"voice", text(member(run, "narration"), "statement", "no narration")},
              {"applicationOutput", text(run, "applicationOutput")}}},
            {"limitations", limitations},
            {"nondeterminism", member(r, "nondeterminism")},
            {"files", files},
            {"independent", "every file of this package is a copy: it does not refer to the run folder or to a running application"}};
}

std::string resultSummary(const nlohmann::json& run)
{
    const std::string id = text(run, "profile").empty() ? text(run, "sequence") : text(run, "profile");
    std::string md = "# " + id + ": the results of the run\n\n";
    md += "Recorded " + text(run, "startedUtc") + " with Resonant " + text(run, "applicationVersion") + "; the run " + text(run, "status") +
          (text(run, "message").empty() ? std::string(".") : ": " + text(run, "message") + ".") + "\n\n";
    md += "Every number below was calculated by the application in this run, unless its provenance says otherwise "
          "(idealized, synthetic, measured or explanatory).\n\n";
    md += "| Step | Outcome | Caption | Provenance |\n|---|---|---|---|\n";
    for (const auto& step : member(run, "steps"))
        md += "| " + text(step, "id") + " | " + text(step, "outcome") + " | " + inline_(text(member(step, "caption"), "text")) + " | " +
              text(member(step, "caption"), "provenance", "-") + " |\n";
    md += "\n## What each step calculated or checked\n";
    bool any = false;
    for (const auto& step : member(run, "steps")) {
        const nlohmann::json result = member(step, "result");
        if (!result.is_object() || result.empty())
            continue;
        any = true;
        md += "\n### " + text(step, "id") + " (" + text(step, "action") + ")\n\n";
        for (const auto& [key, value] : result.items())
            if (!isMachineMeasurement(key))
                md += "- " + key + ": " + inline_(value) + "\n";
    }
    if (!any)
        md += "\nNo step recorded a result.\n";
    const nlohmann::json exports = member(run, "exports");
    if (exports.is_array() && !exports.empty()) {
        md += "\n## Exported numbers\n\n| File | Method | SHA-256 |\n|---|---|---|\n";
        for (const auto& e : exports)
            md += "| " + text(e, "file") + " | " + text(e, "method") + " | " + text(e, "sha256") + " |\n";
    }
    md += "\n## Narration\n\n" + text(member(run, "narration"), "statement", "The run had no narration.") + "\n";
    return md;
}

std::string reproductionInstructions(const nlohmann::json& run, const std::string& commandLine)
{
    const nlohmann::json r = member(run, "reproduction");
    const nlohmann::json app = member(r, "application"), configuration = member(r, "configuration");
    std::string md = "# Making this recording again\n\n";
    md += "1. Use Resonant " + text(app, "version", text(run, "applicationVersion")) + " (" + text(app, "build", "build not recorded") + ", Qt " +
          text(app, "qt", "?") + ").\n";
    md += "2. Use the same demonstration: sequence `" + text(member(configuration, "sequence"), "id", text(run, "sequence")) + "` version " +
          text(member(configuration, "sequence"), "version", text(run, "sequenceVersion")) + ", SHA-256 " +
          text(member(configuration, "sequence"), "sha256", "not recorded") + ".\n";
    const nlohmann::json project = member(configuration, "project");
    if (project.is_object())
        md += "3. With the project `" + text(project, "file") + "`, SHA-256 " + text(project, "sha256") + ".\n";
    else
        md += "3. The demonstration opens no project of its own.\n";
    md += "4. Start a fresh application and run:\n\n        " + commandLine + "\n\n";
    md += "5. Compare the new run folder with this recording's run folder:\n\n"
          "        resonant --compare-demo-runs <this run folder> <the new run folder>\n\n"
          "   It prints what differs, and exits with 0 when the new run reproduces this one.\n\n";
    md += "## What it depends on\n\n";
    md += "- Clock: " + text(member(r, "clock"), "statement", "not recorded") + "\n";
    for (const auto& s : member(r, "solvers"))
        md += "- Solver: " + text(s, "domain") + " " + text(s, "solver") + " version " + text(s, "version") +
              (s.contains("backend") ? " (" + text(s, "backend") + ")" : std::string()) + "\n";
    for (const auto& d : member(r, "datasets"))
        md += "- Data (" + text(d, "role") + "): " + (d.contains("file") ? text(d, "file") + ", SHA-256 " + text(d, "sha256") : text(d, "name")) + "\n";
    for (const auto& s : member(r, "seeds"))
        md += "- Seed " + text(s, "path") + " = " + inline_(member(s, "value")) + "\n";
    md += "\n## Where a new run can still differ\n\n";
    for (const auto& n : member(r, "nondeterminism"))
        md += "- " + (n.is_string() ? n.get<std::string>() : n.dump()) + "\n";
    return md;
}

}  // namespace resonant::demo
