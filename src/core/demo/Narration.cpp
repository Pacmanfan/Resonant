#include "demo/Narration.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace resonant::demo {

using json = nlohmann::json;

std::string_view toString(VoiceSource source)
{
    switch (source) {
    case VoiceSource::Recorded: return "recorded";
    case VoiceSource::Synthesized: return "synthesized";
    case VoiceSource::None: return "none";
    }
    return "none";
}

std::string findProgram(const std::string& name)
{
    if (name.empty())
        return {};
    std::error_code error;
    if (name.find('/') != std::string::npos)
        return std::filesystem::is_regular_file(name, error) ? name : std::string();
    const char* path = std::getenv("PATH");
    if (!path)
        return {};
    std::stringstream folders(path);
    std::string folder;
#ifdef _WIN32
    const char separator = ';';
    const std::vector<std::string> suffixes = {".exe", ""};
#else
    const char separator = ':';
    const std::vector<std::string> suffixes = {""};
#endif
    while (std::getline(folders, folder, separator)) {
        if (folder.empty())
            continue;
        for (const std::string& suffix : suffixes) {
            const std::filesystem::path candidate = std::filesystem::path(folder) / (name + suffix);
            if (std::filesystem::is_regular_file(candidate, error))
                return candidate.string();
        }
    }
    return {};
}

namespace {
// A tool named by the environment, else found on the PATH under one of its names.
std::string tool(const char* variable, const std::vector<std::string>& names)
{
    if (const char* named = std::getenv(variable); named && *named) {
        if (std::string(named) == "none")
            return {};
        return findProgram(named);
    }
    for (const std::string& name : names)
        if (std::string found = findProgram(name); !found.empty())
            return found;
    return {};
}

// An engine is named, never located: a value that looks like a path is not written anywhere.
std::string engineName(const std::string& name)
{
    if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos || name.size() > 64)
        return kUnnamedEngine;
    return name;
}

std::uint32_t le32(const unsigned char* p)
{
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) | (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}
}  // namespace

VoiceTools findVoiceTools()
{
    VoiceTools tools{tool("RESONANT_ESPEAK_NG", {"espeak-ng"}), tool("RESONANT_FFMPEG", {"ffmpeg"}),
                     tool("RESONANT_AUDIO_PLAYER", {"aplay", "paplay", "pw-play", "ffplay"}), {}, {}};
    if (const char* command = std::getenv("RESONANT_NARRATION_COMMAND"); command && *command && std::string(command) != "none") {
        tools.voiceCommand = command;
        const char* engine = std::getenv("RESONANT_NARRATION_ENGINE");
        tools.voiceEngine = engineName(engine ? engine : "");
    }
    return tools;
}

std::vector<std::string> splitCommand(const std::string& line)
{
    std::vector<std::string> words;
    std::string word;
    bool open = false;  // a word has begun (an empty quoted word counts)
    char quote = 0;
    for (char c : line) {
        if (quote) {
            if (c == quote)
                quote = 0;
            else
                word += c;
        } else if (c == '\'' || c == '"') {
            quote = c;
            open = true;
        } else if (c == ' ' || c == '\t') {
            if (open)
                words.push_back(word);
            word.clear();
            open = false;
        } else {
            word += c;
            open = true;
        }
    }
    if (open)
        words.push_back(word);
    return words;
}

namespace {
bool substitute(std::vector<std::string>& words, const std::string& name, const std::string& value)
{
    bool found = false;
    for (std::string& w : words)
        for (size_t at = w.find(name); at != std::string::npos; at = w.find(name, at + value.size())) {
            w.replace(at, name.size(), value);
            found = true;
        }
    return found;
}
}  // namespace

bool voiceCommandIsBatch(const std::string& commandTemplate)
{
    return commandTemplate.find("{batch}") != std::string::npos;
}

Result<std::vector<std::string>> voiceCommandArguments(const std::string& commandTemplate, const std::string& text, const std::string& output)
{
    using R = Result<std::vector<std::string>>;
    std::vector<std::string> words = splitCommand(commandTemplate);
    if (words.empty())
        return R::failure("the voice command is empty");
    // The file first: a narration that happens to contain "{out}" is then left as it is.
    const bool out = substitute(words, "{out}", output);
    const bool said = substitute(words, "{text}", text);
    if (!out || !said)
        return R::failure("the voice command needs {text} and {out} (or {batch})");
    return words;
}

Result<std::vector<std::string>> voiceBatchArguments(const std::string& commandTemplate, const std::string& batchFile)
{
    using R = Result<std::vector<std::string>>;
    std::vector<std::string> words = splitCommand(commandTemplate);
    if (words.empty())
        return R::failure("the voice command is empty");
    if (!substitute(words, "{batch}", batchFile))
        return R::failure("the voice command has no {batch}");
    return words;
}

std::string voiceBatchList(const std::vector<std::pair<std::string, std::string>>& outputAndText)
{
    std::string list;
    for (const auto& [output, text] : outputAndText) {
        std::string line = text;
        for (char& c : line)
            if (c == '\t' || c == '\n' || c == '\r')
                c = ' ';  // one line each
        list += output + "\t" + line + "\n";
    }
    return list;
}

std::string voiceCacheName(const std::string& engine, const std::string& text)
{
    return sha256OfText(engine + "\n" + text) + ".wav";
}

VoicePlan planVoice(const DemoStep& step, const std::filesystem::path& root, const VoiceTools& tools, bool wanted)
{
    VoicePlan plan;
    if (narrationText(step).empty()) {
        plan.reason = "the step has no narration";
        return plan;
    }
    if (!wanted) {
        plan.reason = "no voice was asked for: the narration is shown on screen only";
        return plan;
    }
    if (!step.narration.audio.empty()) {
        const std::filesystem::path file = root / step.narration.audio;
        if (auto seconds = wavSeconds(file); seconds) {
            plan.source = VoiceSource::Recorded;
            plan.file = file.string();
            return plan;
        } else {
            // A recording that cannot be used is not replaced by a synthetic voice behind the author's back.
            plan.reason = "the recording " + step.narration.audio + " cannot be used (" + seconds.message() + "): the narration is shown on screen only";
            return plan;
        }
    }
    if (!tools.voiceCommand.empty()) {
        plan.source = VoiceSource::Synthesized;
        plan.engine = engineName(tools.voiceEngine);
        plan.command = true;
        return plan;
    }
    if (!tools.synthesizer.empty()) {
        plan.source = VoiceSource::Synthesized;
        plan.engine = kEspeakEngine;
        return plan;
    }
    plan.reason = "no recording is supplied for this step, no voice command is configured and no speech synthesizer (espeak-ng) was found: "
                  "the narration is shown on screen only";
    return plan;
}

double readingSeconds(const std::string& text)
{
    std::istringstream words(text);
    std::string word;
    int count = 0;
    while (words >> word)
        ++count;
    // About 155 words a minute, and never less than two seconds on screen.
    return std::max(2.0, 1.0 + count / 2.6);
}

Result<double> wavSeconds(const std::filesystem::path& file)
{
    using R = Result<double>;
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return R::failure("the file cannot be read");
    std::error_code error;
    const auto size = std::filesystem::file_size(file, error);
    unsigned char head[12];
    if (!in.read(reinterpret_cast<char*>(head), 12) || std::memcmp(head, "RIFF", 4) != 0 || std::memcmp(head + 8, "WAVE", 4) != 0)
        return R::failure("not a WAV file");
    std::uint32_t byteRate = 0;
    std::uint64_t position = 12;
    unsigned char chunk[8];
    while (in.read(reinterpret_cast<char*>(chunk), 8)) {
        position += 8;
        std::uint64_t length = le32(chunk + 4);
        if (std::memcmp(chunk, "fmt ", 4) == 0) {
            unsigned char fmt[16];
            if (length < 16 || !in.read(reinterpret_cast<char*>(fmt), 16))
                return R::failure("a damaged WAV header");
            byteRate = le32(fmt + 8);
            in.seekg(static_cast<std::streamoff>(length - 16 + (length & 1)), std::ios::cur);
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            if (byteRate == 0)
                return R::failure("a WAV file without a format");
            // A streamed file may not state its length: what is in the file counts.
            const std::uint64_t available = !error && size > position ? size - position : 0;
            if (length == 0 || length == 0xffffffffu || length > available)
                length = available;
            if (length == 0)
                return R::failure("a WAV file without samples");
            return static_cast<double>(length) / byteRate;
        } else
            in.seekg(static_cast<std::streamoff>(length + (length & 1)), std::ios::cur);
        position += length + (length & 1);
    }
    return R::failure("a WAV file without samples");
}

std::vector<std::string> synthesizerArguments(const std::string& text, const std::string& output)
{
    // A calm rate; "--" so a narration that begins with a dash is not read as an option.
    return {"-v", "en-us", "-s", "150", "-w", output, "--", text};
}

std::vector<std::string> playerArguments(const std::string& player, const std::string& file)
{
    const std::string name = std::filesystem::path(player).filename().string();
    if (name.rfind("ffplay", 0) == 0)
        return {"-nodisp", "-autoexit", "-loglevel", "quiet", file};
    if (name.rfind("aplay", 0) == 0)
        return {"-q", file};
    return {file};
}

json voiceStatement(int recorded, const std::map<std::string, int>& byEngine, int none, const VoiceTools& tools, bool wanted)
{
    int synthesized = 0;
    json engines = json::object();
    for (const auto& [engine, count] : byEngine)
        if (count > 0) {
            synthesized += count;
            engines[engine] = count;
        }
    std::string voice = "none";
    if (recorded > 0 && synthesized > 0)
        voice = "recorded and synthesized";
    else if (recorded > 0)
        voice = "recorded";
    else if (synthesized > 0)
        voice = "synthesized";
    std::string statement;
    if (recorded + synthesized + none == 0)
        statement = "This demonstration has no narration.";
    else if (!wanted)
        statement = "No voice was asked for: the narration was shown on screen only.";
    else {
        if (recorded > 0)
            statement += std::to_string(recorded) + " step(s) spoken from a recorded voice-over supplied with the demonstration (supplied material, not application output). ";
        for (const auto& [engine, count] : byEngine) {
            if (count <= 0)
                continue;
            if (engine == kEspeakEngine)
                statement += std::to_string(count) + " step(s) spoken by a synthesized voice (espeak-ng): application-generated narration, robotic, "
                             "not a measurement and not a human recording; a recording per step or a configured voice replaces it. ";
            else
                statement += std::to_string(count) + " step(s) spoken by a synthetic voice from the configured voice engine '" + engine +
                             "': speech generated from the narration text for this run, not a measurement and not a live human recording. ";
        }
        if (none > 0)
            statement += std::to_string(none) + " step(s) shown on screen without a voice (the reason is given with each step).";
        while (!statement.empty() && statement.back() == ' ')
            statement.pop_back();
    }
    return {{"voice", voice},
            {"recorded", recorded},
            {"synthesized", synthesized},
            {"engines", engines},
            {"voiceCommand", tools.voiceCommand.empty() ? "not configured" : "configured (" + engineName(tools.voiceEngine) + ")"},
            {"withoutVoice", none},
            {"synthesizer", tools.synthesizer.empty() ? "not found" : std::filesystem::path(tools.synthesizer).filename().string()},
            {"statement", statement},
            {"source", "the narration text of each step is the single source of what is shown on screen and of what is spoken"}};
}

}  // namespace resonant::demo
