#include "demo/Recording.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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
    a = {"-y", "-hide_banner", "-loglevel", "error", "-nostdin", "-f", "concat", "-safe", "0", "-i", request.frameList};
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
    a.insert(a.end(), {"-c:v", "libx264", "-preset", "medium", "-crf", "20", "-r", number(request.fps, 3)});
    if (plan.audio)
        a.insert(a.end(), {"-c:a", "aac", "-b:a", "160k", "-ar", "44100", "-ac", "2"});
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
struct Differences {
    std::vector<std::string> lines;
    long long total = 0;
    void add(std::string line)
    {
        ++total;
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

nlohmann::json RecordingComparison::toJson() const
{
    nlohmann::json j = {{"reproduced", reproduced}, {"frames", frames}, {"identicalPictures", identicalPictures}, {"differences", differences},
                        {"notes", notes}};
    if (moreDifferences > 0)
        j["moreDifferences"] = moreDifferences;
    return j;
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
    c.moreDifferences = out.total - static_cast<long long>(out.lines.size());
    c.differences = std::move(out.lines);
    return c;
}

}  // namespace resonant::demo
