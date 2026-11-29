// The voice of a narration (RES-DEMO-014, ADR-000246). A step's narration text is the single
// source of what is shown and of what is spoken. The voice comes from the first source that
// applies: a recorded file the step names (a human voice-over), else the configured voice command
// (any local speech engine the user has set up, for example a local neural voice), else speech
// synthesized by espeak-ng when it is installed, else none (the text is shown only). This is planning and file reading
// only: the application runs the tools. Synthesized speech is application-generated narration,
// never a measurement.
#pragma once

#include "demo/Demo.h"

#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <string_view>
#include <vector>

namespace resonant::demo {

enum class VoiceSource { Recorded, Synthesized, None };
std::string_view toString(VoiceSource source);

// The external programs narration and recording use. Empty: not available. Nothing is bundled
// or installed: they are found on the PATH, or named by RESONANT_ESPEAK_NG, RESONANT_FFMPEG and
// RESONANT_AUDIO_PLAYER (the value "none" switches one off).
//
// The voice command (RESONANT_NARRATION_COMMAND) is a command line of the user's own that writes
// a narration as a WAV file: its words are split here (quotes group words; no shell runs it), and
// "{text}" and "{out}" stand for one line and its file, or "{batch}" for a file listing several
// lines ("<out file><TAB><text>" each), so an engine that is slow to start is started once.
// RESONANT_NARRATION_ENGINE names the engine in manifests and on screen: a name, never a path.
struct VoiceTools {
    std::string synthesizer;  // espeak-ng
    std::string encoder;      // ffmpeg
    std::string player;       // aplay, paplay, pw-play or ffplay (live voice only)
    std::string voiceCommand; // the configured voice command; empty: none
    std::string voiceEngine;  // its name
};
inline constexpr const char* kEspeakEngine = "espeak-ng";
inline constexpr const char* kUnnamedEngine = "configured voice command";
std::string findProgram(const std::string& name);  // the executable on the PATH; empty when absent
VoiceTools findVoiceTools();

struct VoicePlan {
    VoiceSource source = VoiceSource::None;
    std::string file;    // Recorded: the supplied file (absolute)
    std::string reason;  // None: why there is no voice
    std::string engine;  // Synthesized: which engine speaks (the configured one, or espeak-ng)
    bool command = false;  // Synthesized through the configured voice command
};
// `wanted`: whether a voice was asked for at all (a run may show the text only).
VoicePlan planVoice(const DemoStep& step, const std::filesystem::path& resourceRoot, const VoiceTools& tools, bool wanted);

// How long a narration without a clip stays on screen: a reading time from its length.
double readingSeconds(const std::string& text);
// The duration of a PCM WAV file, from its header.
Result<double> wavSeconds(const std::filesystem::path& file);

// The synthesizer's arguments that write `text` into the WAV file `output`.
std::vector<std::string> synthesizerArguments(const std::string& text, const std::string& output);
// The player's arguments that play `file` and exit.
std::vector<std::string> playerArguments(const std::string& player, const std::string& file);

// The configured voice command.
std::vector<std::string> splitCommand(const std::string& line);  // its words; '…' and "…" group, no shell
bool voiceCommandIsBatch(const std::string& commandTemplate);
// The program and arguments for one line ({text}, {out}) or for a batch file ({batch}); a
// template without its placeholders, or without a program, is refused with the reason.
Result<std::vector<std::string>> voiceCommandArguments(const std::string& commandTemplate, const std::string& text, const std::string& output);
Result<std::vector<std::string>> voiceBatchArguments(const std::string& commandTemplate, const std::string& batchFile);
std::string voiceBatchList(const std::vector<std::pair<std::string, std::string>>& outputAndText);
// A line spoken by an engine is kept under this name, so the same line is not synthesized twice.
std::string voiceCacheName(const std::string& engine, const std::string& text);

// The run's statement of which voice was used (the manifest's `narration`): `synthesized`
// counts the steps by engine.
nlohmann::json voiceStatement(int recorded, const std::map<std::string, int>& synthesized, int none, const VoiceTools& tools, bool wanted);

}  // namespace resonant::demo
