#include "demo/Recording.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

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

}  // namespace resonant::demo
