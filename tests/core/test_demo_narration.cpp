// The demonstration standard, data side (REQ-CHAT-20261128-183, RES-DEMO-013..016,
// ADR-000246): narration as one text per step with a checked honesty rule; the voice from a
// recording, then the synthesizer, then none; the video planned from the frames and clips at
// their recorded times; tours with optional stops; and every bundled demonstration narrated.
#include "demo/Demo.h"
#include "demo/Narration.h"
#include "demo/Recording.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace resonant::demo;
using json = nlohmann::json;

namespace {
const std::filesystem::path kSource = RESONANT_SOURCE_DIR;

json sequenceJson(const json& steps)
{
    return {{"format", kSequenceFormat}, {"version", 1}, {"id", "test"}, {"steps", steps}};
}

// A folder of this test's own, emptied first.
std::filesystem::path scratch(const std::string& name)
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("resonant-narration-" + name);
    std::error_code error;
    std::filesystem::remove_all(folder, error);
    std::filesystem::create_directories(folder);
    return folder;
}

// A PCM WAV file of `seconds` of a quiet tone: 16-bit mono at 8 kHz.
void writeWav(const std::filesystem::path& file, double seconds)
{
    const std::uint32_t rate = 8000, samples = static_cast<std::uint32_t>(std::lround(seconds * rate)), bytes = samples * 2;
    std::ofstream out(file, std::ios::binary);
    const auto u32 = [&](std::uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
    const auto u16 = [&](std::uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };
    out.write("RIFF", 4);
    u32(36 + bytes);
    out.write("WAVEfmt ", 8);
    u32(16);
    u16(1);
    u16(1);
    u32(rate);
    u32(rate * 2);
    u16(2);
    u16(16);
    out.write("data", 4);
    u32(bytes);
    for (std::uint32_t k = 0; k < samples; ++k)
        u16(static_cast<std::uint16_t>(static_cast<std::int16_t>(2000.0 * std::sin(2.0 * 3.14159265358979 * 440.0 * k / rate))));
}

int countOf(const std::string& text, const std::string& what)
{
    int n = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
        ++n;
    return n;
}

bool has(const std::vector<std::string>& arguments, const std::string& value)
{
    return std::find(arguments.begin(), arguments.end(), value) != arguments.end();
}
}  // namespace

// --- narration ------------------------------------------------------------------------------

TEST(DemoNarration, ANarrationIsOneTextGivenAsAStringOrWithARecording)
{
    auto s = sequenceFromJson(sequenceJson(
        {{{"id", "plain"}, {"action", "presenter"}, {"narration", "The array makes a beam."}},
         {{"id", "voiced"}, {"action", "presenter"}, {"narration", {{"text", "A recorded line."}, {"audio", "demos/audio/test/voiced.wav"}}}},
         {{"id", "old"}, {"action", "pause"}, {"params", {{"text", "An older pause text."}}}},
         {{"id", "described"}, {"action", "pause"}, {"description", "Only a description."}},
         {{"id", "silent"}, {"action", "presenter"}, {"description", "Says nothing."}}}));
    ASSERT_TRUE(s.ok()) << s.message();
    const auto& steps = s.value().steps;
    EXPECT_EQ(narrationText(steps[0]), "The array makes a beam.");
    EXPECT_EQ(steps[1].narration.audio, "demos/audio/test/voiced.wav");
    // A pause written before narration existed is narrated by its text (or its description).
    EXPECT_EQ(narrationText(steps[2]), "An older pause text.");
    EXPECT_EQ(narrationText(steps[3]), "Only a description.");
    EXPECT_TRUE(narrationText(steps[4]).empty());
    // It survives a round trip, in the short form when there is no recording.
    const json again = toJson(s.value());
    EXPECT_EQ(again["steps"][0]["narration"], "The array makes a beam.");
    EXPECT_EQ(again["steps"][1]["narration"]["audio"], "demos/audio/test/voiced.wav");
    EXPECT_FALSE(again["steps"][2].contains("narration"));
    auto reread = sequenceFromJson(again);
    ASSERT_TRUE(reread.ok()) << reread.message();
    EXPECT_EQ(reread.value().steps[1].narration.text, "A recorded line.");
    // Not a text and not an object, or an empty one: refused.
    EXPECT_FALSE(sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "presenter"}, {"narration", 3}}})).ok());
    EXPECT_FALSE(sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "presenter"}, {"narration", {{"audio", "a.wav"}}}}})).ok());
}

TEST(DemoNarration, TheProvenanceIsTheCaptionsAndExplanatoryNarrationHoldsNoNumber)
{
    // Without a caption a narration is explanatory, and then it holds no number.
    auto words = sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "presenter"}, {"narration", "Sixteen elements, driven in phase."}}}));
    ASSERT_TRUE(words.ok()) << words.message();
    EXPECT_EQ(narrationProvenance(words.value().steps[0]), "explanatory");
    auto number = sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "presenter"}, {"narration", "The peak is 142 pascal."}}}));
    ASSERT_FALSE(number.ok());
    EXPECT_NE(number.message().find("explanatory narration holds no number"), std::string::npos) << number.message();
    // The same number on a step whose caption says where it comes from is accepted, with that provenance.
    for (const char* provenance : {"computed", "idealized", "synthetic", "measured"}) {
        auto stated = sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "presenter"}, {"narration", "The peak is 142 pascal."},
                                                      {"caption", {{"text", "Peak of the field"}, {"provenance", provenance}}}}}));
        ASSERT_TRUE(stated.ok()) << stated.message();
        EXPECT_EQ(narrationProvenance(stated.value().steps[0]), provenance);
        EXPECT_TRUE(narrationProblem(stated.value().steps[0]).empty());
    }
    // An explanatory caption does not license a number either.
    EXPECT_FALSE(sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "presenter"}, {"narration", "About 16 Hz."},
                                                 {"caption", {{"text", "In words"}, {"provenance", "explanatory"}}}}}))
                     .ok());
    // An older pause text is left valid (it loads), and the rule still names its problem.
    auto old = sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "pause"}, {"params", {{"text", "The S11 is stored."}}}}}));
    ASSERT_TRUE(old.ok()) << old.message();
    EXPECT_FALSE(narrationProblem(old.value().steps[0]).empty());
}

TEST(DemoNarration, ARecordedNarrationIsAReadableWavInsideTheResources)
{
    const auto withAudio = [](const std::string& audio) {
        return sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "presenter"}, {"narration", {{"text", "A line."}, {"audio", audio}}}}}));
    };
    EXPECT_TRUE(withAudio("demos/audio/a/x.wav").ok());
    for (const char* bad : {"/abs/x.wav", "../outside/x.wav", "demos/audio/x.mp3", ".wav"}) {
        auto s = withAudio(bad);
        ASSERT_FALSE(s.ok()) << bad;
        EXPECT_NE(s.message().find(".wav file inside the resources"), std::string::npos) << s.message();
    }
    // The duration comes from the file itself.
    const auto folder = scratch("wav");
    writeWav(folder / "line.wav", 1.25);
    auto seconds = wavSeconds(folder / "line.wav");
    ASSERT_TRUE(seconds.ok()) << seconds.message();
    EXPECT_NEAR(seconds.value(), 1.25, 1e-3);
    std::ofstream(folder / "text.wav") << "not audio at all";
    EXPECT_FALSE(wavSeconds(folder / "text.wav").ok());
    EXPECT_FALSE(wavSeconds(folder / "absent.wav").ok());
    {
        // A header without samples is not a clip.
        writeWav(folder / "empty.wav", 0.0);
        EXPECT_FALSE(wavSeconds(folder / "empty.wav").ok());
    }

    // A demonstration that names a recording which is not there is reported, not loaded without it.
    std::filesystem::create_directories(folder / "demos/profiles");
    std::filesystem::create_directories(folder / "demos/sequences");
    json profile = {{"format", kProfileFormat}, {"version", 1}, {"id", "voiced"}, {"name", "Voiced"}, {"sequence", "demos/sequences/voiced.json"},
                    {"story", {{"problem", "p"}, {"calculate", "c"}, {"assumptions", "a"}}}};
    std::ofstream(folder / "demos/profiles/voiced.json") << profile.dump();
    json sequence = sequenceJson({{{"id", "say"}, {"action", "presenter"}, {"narration", {{"text", "A line."}, {"audio", "demos/audio/voiced/say.wav"}}}}});
    std::ofstream(folder / "demos/sequences/voiced.json") << sequence.dump();
    DemoLibrary missing = loadDemoLibrary(folder);
    EXPECT_TRUE(missing.demos.empty());
    ASSERT_EQ(missing.errors.size(), 1u);
    EXPECT_NE(missing.errors.front().find("demos/audio/voiced/say.wav does not exist"), std::string::npos) << missing.errors.front();
    std::filesystem::create_directories(folder / "demos/audio/voiced");
    writeWav(folder / "demos/audio/voiced/say.wav", 0.5);
    DemoLibrary present = loadDemoLibrary(folder);
    EXPECT_TRUE(present.errors.empty());
    EXPECT_EQ(present.demos.size(), 1u);
}

TEST(DemoNarration, TheVoiceComesFromARecordingThenTheSynthesizerThenNone)
{
    const auto folder = scratch("voice");
    std::filesystem::create_directories(folder / "demos/audio/t");
    writeWav(folder / "demos/audio/t/say.wav", 0.75);
    std::ofstream(folder / "demos/audio/t/broken.wav") << "noise";
    DemoStep recorded;
    recorded.id = "say";
    recorded.action = "presenter";
    recorded.narration = {"A recorded line.", "demos/audio/t/say.wav"};
    DemoStep plain = recorded;
    plain.narration.audio.clear();
    DemoStep broken = recorded;
    broken.narration.audio = "demos/audio/t/broken.wav";
    DemoStep silent;
    silent.id = "silent";
    silent.action = "presenter";
    const VoiceTools with{"/usr/bin/espeak-ng", "", "", "", ""}, without{};

    // (a) the step's recording, whether or not a synthesizer exists;
    for (const VoiceTools& tools : {with, without}) {
        const VoicePlan plan = planVoice(recorded, folder, tools, true);
        EXPECT_EQ(plan.source, VoiceSource::Recorded);
        EXPECT_EQ(plan.file, (folder / "demos/audio/t/say.wav").string());
    }
    // (b) else the configured voice command, before espeak-ng;
    VoiceTools configured = with;
    configured.voiceCommand = "speak --text {text} --out {out}";
    configured.voiceEngine = "local-neural-voice";
    const VoicePlan own = planVoice(plain, folder, configured, true);
    EXPECT_EQ(own.source, VoiceSource::Synthesized);
    EXPECT_TRUE(own.command);
    EXPECT_EQ(own.engine, "local-neural-voice");
    EXPECT_EQ(planVoice(recorded, folder, configured, true).source, VoiceSource::Recorded);  // a recording still comes first
    // an engine "named" by a path is not named at all: no path reaches a manifest;
    configured.voiceEngine = "/somewhere/private/voice";
    EXPECT_EQ(planVoice(plain, folder, configured, true).engine, kUnnamedEngine);
    // (c) else espeak-ng, when it is installed;
    const VoicePlan robot = planVoice(plain, folder, with, true);
    EXPECT_EQ(robot.source, VoiceSource::Synthesized);
    EXPECT_FALSE(robot.command);
    EXPECT_EQ(robot.engine, kEspeakEngine);
    // (d) else none, with the reason.
    const VoicePlan none = planVoice(plain, folder, without, true);
    EXPECT_EQ(none.source, VoiceSource::None);
    EXPECT_NE(none.reason.find("espeak-ng"), std::string::npos) << none.reason;
    EXPECT_NE(none.reason.find("shown on screen only"), std::string::npos) << none.reason;
    // A recording that cannot be used is reported; a synthetic voice does not quietly replace it.
    const VoicePlan unusable = planVoice(broken, folder, with, true);
    EXPECT_EQ(unusable.source, VoiceSource::None);
    EXPECT_NE(unusable.reason.find("cannot be used"), std::string::npos) << unusable.reason;
    // No voice asked for, or nothing to say: none, and it says which.
    EXPECT_EQ(planVoice(recorded, folder, with, false).source, VoiceSource::None);
    EXPECT_NE(planVoice(recorded, folder, with, false).reason.find("no voice was asked for"), std::string::npos);
    EXPECT_NE(planVoice(silent, folder, with, true).reason.find("no narration"), std::string::npos);
    EXPECT_EQ(std::string(toString(VoiceSource::Synthesized)), "synthesized");
}

TEST(DemoNarration, TheRunStatesWhichVoiceWasUsedAndWhatItIs)
{
    const VoiceTools with{"/usr/bin/espeak-ng", "", "", "", ""};
    const json synthesized = voiceStatement(0, {{"espeak-ng", 5}}, 0, with, true);
    EXPECT_EQ(synthesized["voice"], "synthesized");
    const std::string said = synthesized["statement"];
    // A synthesized voice is the application's narration: not a measurement, not a person.
    EXPECT_NE(said.find("espeak-ng"), std::string::npos) << said;
    EXPECT_NE(said.find("not a measurement"), std::string::npos) << said;
    EXPECT_NE(said.find("a recording per step or a configured voice replaces it"), std::string::npos) << said;
    EXPECT_EQ(synthesized["engines"]["espeak-ng"], 5);
    EXPECT_EQ(synthesized["voiceCommand"], "not configured");
    // A configured engine is named (a name, never a path) and called what it is: synthetic speech.
    VoiceTools configured = with;
    configured.voiceCommand = "speak {text} {out}";
    configured.voiceEngine = "local-neural-voice";
    const json engine = voiceStatement(0, {{"local-neural-voice", 4}, {"espeak-ng", 1}}, 0, configured, true);
    EXPECT_EQ(engine["voice"], "synthesized");
    EXPECT_EQ(engine["synthesized"], 5);
    EXPECT_EQ(engine["engines"]["local-neural-voice"], 4);
    EXPECT_EQ(engine["voiceCommand"], "configured (local-neural-voice)");
    const std::string named = engine["statement"];
    EXPECT_NE(named.find("synthetic voice from the configured voice engine 'local-neural-voice'"), std::string::npos) << named;
    EXPECT_NE(named.find("not a live human recording"), std::string::npos) << named;
    EXPECT_EQ(engine.dump().find("speak {text}"), std::string::npos);  // the command line itself is nobody's business
    const json mixed = voiceStatement(2, {{"espeak-ng", 3}}, 1, with, true);
    EXPECT_EQ(mixed["voice"], "recorded and synthesized");
    EXPECT_NE(mixed["statement"].get<std::string>().find("supplied material"), std::string::npos);
    EXPECT_NE(mixed["statement"].get<std::string>().find("without a voice"), std::string::npos);
    EXPECT_EQ(voiceStatement(0, {}, 4, {}, true)["voice"], "none");
    EXPECT_EQ(voiceStatement(0, {}, 4, {}, true)["synthesizer"], "not found");
    EXPECT_NE(voiceStatement(0, {}, 4, with, false)["statement"].get<std::string>().find("No voice was asked for"), std::string::npos);
    EXPECT_NE(voiceStatement(0, {}, 0, with, true)["statement"].get<std::string>().find("no narration"), std::string::npos);
    // The text is the single source of both.
    EXPECT_NE(synthesized["source"].get<std::string>().find("single source"), std::string::npos);

    // Without a clip a narration stays for a reading time: longer for more words, never under two seconds.
    EXPECT_DOUBLE_EQ(readingSeconds("Short."), 2.0);
    EXPECT_NEAR(readingSeconds("one two three four five six seven eight nine ten eleven twelve thirteen"), 1.0 + 13 / 2.6, 1e-9);
    EXPECT_GT(readingSeconds(std::string(400, 'a') + " b c d e f g h i j k l m n o p q r s t"), readingSeconds("a b c d"));

    // The synthesizer is told the text after "--", so a line that begins with a dash is not an option.
    const auto arguments = synthesizerArguments("-A dash first.", "out.wav");
    ASSERT_GE(arguments.size(), 4u);
    EXPECT_EQ(arguments.back(), "-A dash first.");
    EXPECT_EQ(arguments[arguments.size() - 2], "--");
    EXPECT_TRUE(has(arguments, "out.wav"));
    EXPECT_EQ(playerArguments("/usr/bin/aplay", "clip.wav"), (std::vector<std::string>{"-q", "clip.wav"}));
    EXPECT_TRUE(has(playerArguments("/usr/bin/ffplay", "clip.wav"), "-autoexit"));
}

// The voice command is the user's own command line: split into words here (no shell), with the
// line and its file put in; lines an engine has spoken are kept by engine and text.
TEST(DemoNarration, TheVoiceCommandIsATemplateRunWithoutAShell)
{
    EXPECT_EQ(splitCommand("python3 voice.py  --speaker 'Some One' --note \"a b\" --empty ''"),
              (std::vector<std::string>{"python3", "voice.py", "--speaker", "Some One", "--note", "a b", "--empty", ""}));
    EXPECT_TRUE(splitCommand("   ").empty());
    auto line = voiceCommandArguments("speak --voice 'My Voice' --text {text} --out={out}", "It's \"quoted\"; $(not run) & more", "clips/a b.wav");
    ASSERT_TRUE(line.ok()) << line.message();
    // The text is one argument, exactly as written: nothing in it is interpreted.
    EXPECT_EQ(line.value(), (std::vector<std::string>{"speak", "--voice", "My Voice", "--text", "It's \"quoted\"; $(not run) & more", "--out=clips/a b.wav"}));
    // A narration that mentions a placeholder is spoken as it is.
    auto literal = voiceCommandArguments("speak {text} {out}", "Write {out} here.", "x.wav");
    ASSERT_TRUE(literal.ok());
    EXPECT_EQ(literal.value()[1], "Write {out} here.");
    EXPECT_NE(voiceCommandArguments("speak {text}", "a", "b").message().find("needs {text} and {out}"), std::string::npos);
    EXPECT_FALSE(voiceCommandArguments("", "a", "b").ok());
    // A command that takes a list is started once for all lines.
    EXPECT_TRUE(voiceCommandIsBatch("speak --batch {batch}"));
    EXPECT_FALSE(voiceCommandIsBatch("speak {text} {out}"));
    auto batch = voiceBatchArguments("speak --batch {batch}", "lines.tsv");
    ASSERT_TRUE(batch.ok());
    EXPECT_EQ(batch.value(), (std::vector<std::string>{"speak", "--batch", "lines.tsv"}));
    EXPECT_FALSE(voiceBatchArguments("speak {text} {out}", "lines.tsv").ok());
    EXPECT_EQ(voiceBatchList({{"a.wav", "First line."}, {"b.wav", "Second\tline,\nstill one."}}), "a.wav\tFirst line.\nb.wav\tSecond line, still one.\n");
    // The cache: the same engine and text give the same name; another engine or text, another.
    const std::string name = voiceCacheName("local-neural-voice", "The array makes a beam.");
    EXPECT_EQ(name.size(), 64u + 4u);
    EXPECT_EQ(name, voiceCacheName("local-neural-voice", "The array makes a beam."));
    EXPECT_NE(name, voiceCacheName("local-neural-voice", "The array makes a beam!"));
    EXPECT_NE(name, voiceCacheName("espeak-ng", "The array makes a beam."));
    EXPECT_EQ(sha256OfText("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

    // Configured by the environment; "none" switches it off.
    setenv("RESONANT_NARRATION_COMMAND", "speak {text} {out}", 1);
    setenv("RESONANT_NARRATION_ENGINE", "local-neural-voice", 1);
    EXPECT_EQ(findVoiceTools().voiceCommand, "speak {text} {out}");
    EXPECT_EQ(findVoiceTools().voiceEngine, "local-neural-voice");
    unsetenv("RESONANT_NARRATION_ENGINE");
    EXPECT_EQ(findVoiceTools().voiceEngine, kUnnamedEngine);
    setenv("RESONANT_NARRATION_COMMAND", "none", 1);
    EXPECT_TRUE(findVoiceTools().voiceCommand.empty());
    unsetenv("RESONANT_NARRATION_COMMAND");
    EXPECT_TRUE(findVoiceTools().voiceCommand.empty());
}

TEST(DemoNarration, TheToolsAreFoundOnThePathOrNamedByTheEnvironmentAndNeverRequired)
{
    EXPECT_FALSE(findProgram("sh").empty());
    EXPECT_TRUE(findProgram("resonant-no-such-program").empty());
    EXPECT_TRUE(findProgram("").empty());
    EXPECT_TRUE(findProgram("/no/such/folder/ffmpeg").empty());
    // "none" switches a tool off; a named program that does not exist is not found.
    const char* before = std::getenv("RESONANT_FFMPEG");
    const std::string saved = before ? before : "";
    setenv("RESONANT_FFMPEG", "none", 1);
    EXPECT_TRUE(findVoiceTools().encoder.empty());
    setenv("RESONANT_FFMPEG", "/no/such/ffmpeg", 1);
    EXPECT_TRUE(findVoiceTools().encoder.empty());
    setenv("RESONANT_FFMPEG", findProgram("sh").c_str(), 1);
    EXPECT_EQ(findVoiceTools().encoder, findProgram("sh"));
    if (before)
        setenv("RESONANT_FFMPEG", saved.c_str(), 1);
    else
        unsetenv("RESONANT_FFMPEG");
}

TEST(DemoNarration, EveryBundledDemonstrationIsNarratedHonestly)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    ASSERT_TRUE(library.errors.empty()) << library.errors.front();
    for (const char* id : {"demo-a-overview", "demo-b-acoustic-focusing", "demo-c-passive-focusing", "demo-d-mechanical-resonance", "demo-e-rf-antennas",
                           "demo-f-inverse-design", "demo-g-experimental-correlation", "demo-h-python-automation"})
        EXPECT_NE(library.find(id), nullptr) << id;
    for (const LoadedDemo& d : library.demos) {
        if (d.profile.status == "planned")
            continue;
        SCOPED_TRACE(d.profile.id);
        int narrated = 0;
        for (const DemoStep& s : d.sequence.steps) {
            const std::string text = narrationText(s);
            if (text.empty())
                continue;
            ++narrated;
            SCOPED_TRACE(s.id);
            // The rule holds for what is shown and spoken, older pause texts included.
            EXPECT_TRUE(narrationProblem(s).empty()) << text;
            // A step that calculates says where its result comes from.
            if (s.action == "run" || s.action == "experiment-data" || s.action == "python" || s.action == "promote") {
                EXPECT_NE(narrationProvenance(s), "explanatory") << "a calculating step's narration needs a caption with its provenance";
            }
            // A sentence, not a label: it ends like one and is short enough to be read on screen.
            EXPECT_GE(text.size(), 20u) << text;
            EXPECT_LE(text.size(), 240u) << text;
            EXPECT_TRUE(text.back() == '.' || text.back() == ',' || text.back() == ':') << text;
        }
        // The standard: a demonstration introduces itself and narrates its steps.
        EXPECT_FALSE(narrationText(d.sequence.steps.front()).empty()) << "the first step introduces the demonstration";
        EXPECT_GE(narrated, 5);
        // Every simulation it runs is narrated.
        for (const DemoStep& s : d.sequence.steps)
            if (s.action == "run") {
                EXPECT_FALSE(narrationText(s).empty()) << s.id;
            }
    }
    // Synthetic data is called synthetic wherever it is spoken about (demonstration G).
    const LoadedDemo* g = library.find("demo-g-experimental-correlation");
    ASSERT_NE(g, nullptr);
    int synthetic = 0;
    for (const DemoStep& s : g->sequence.steps)
        if (s.action == "experiment-data" || s.id == "explain-import" || s.id == "explain-compare") {
            EXPECT_EQ(narrationProvenance(s), "synthetic") << s.id;
            EXPECT_NE(s.caption.find("not a measurement"), std::string::npos) << s.id;
            ++synthetic;
        }
    EXPECT_EQ(synthetic, 4);
    EXPECT_NE(narrationText(g->sequence.steps.front()).find("synthetic"), std::string::npos);
}

// The place and level of a narration in the sound, a step's other sounds and its notes in parts
// (REQ-CHAT-20261128-043, RES-DEMO-017).
TEST(DemoNarration, ANarrationHasAPlaceAndALevelAndAStepMayCarryOtherSounds)
{
    auto s = sequenceFromJson(sequenceJson(
        {{{"id", "say"}, {"action", "presenter"},
          {"narration", {{"text", "After a moment, quietly."}, {"delay", 1.5}, {"pauseAfter", 0.75}, {"volume", 0.5}, {"fadeIn", 0.2}, {"fadeOut", 0.4}}},
          {"sounds", {{{"file", "demos/audio/t/bell.wav"}, {"label", "a recording of a struck bell (supplied)"}, {"offset", 2.0}, {"volume", 0.8}, {"fadeOut", 1.0}}}}},
         {{"id", "hold"}, {"action", "pause"}, {"params", {{"text", "An older pause."}}}, {"narration", {{"pauseAfter", 2.0}}}}}));
    ASSERT_TRUE(s.ok()) << s.message();
    const StepNarration& n = s.value().steps[0].narration;
    EXPECT_DOUBLE_EQ(n.delay, 1.5);
    EXPECT_DOUBLE_EQ(n.pauseAfter, 0.75);
    EXPECT_DOUBLE_EQ(n.volume, 0.5);
    EXPECT_DOUBLE_EQ(n.fadeIn, 0.2);
    EXPECT_DOUBLE_EQ(n.fadeOut, 0.4);
    ASSERT_EQ(s.value().steps[0].sounds.size(), 1u);
    EXPECT_EQ(s.value().steps[0].sounds[0].label, "a recording of a struck bell (supplied)");
    EXPECT_DOUBLE_EQ(s.value().steps[0].sounds[0].offset, 2.0);
    // A pause keeps its own text and may still be placed.
    EXPECT_EQ(narrationText(s.value().steps[1]), "An older pause.");
    EXPECT_DOUBLE_EQ(s.value().steps[1].narration.pauseAfter, 2.0);
    // A round trip keeps all of it, and a plain narration stays a plain text.
    auto again = sequenceFromJson(toJson(s.value()));
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_DOUBLE_EQ(again.value().steps[0].narration.volume, 0.5);
    EXPECT_DOUBLE_EQ(again.value().steps[0].sounds[0].fadeOut, 1.0);
    EXPECT_DOUBLE_EQ(again.value().steps[1].narration.pauseAfter, 2.0);

    const auto refused = [](const json& step) {
        auto r = sequenceFromJson(sequenceJson(json::array({step})));
        return r.ok() ? std::string("accepted") : r.message();
    };
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"narration", {{"text", "Too loud."}, {"volume", 9.0}}}}).find("between 0 and 4"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"narration", {{"text", "Before it began."}, {"delay", -1.0}}}}).find("between 0 and 60 seconds"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"narration", {{"text", "A long fade."}, {"fadeOut", 300.0}}}}).find("between 0 and 60 seconds"), std::string::npos);
    // A sound is supplied material: it is a WAV inside the resources and says what it is.
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"sounds", {{{"file", "demos/audio/t/bell.wav"}}}}}).find("says what it is"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"sounds", {{{"file", "/abs/bell.wav"}, {"label", "a bell"}}}}}).find(".wav file inside the resources"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"sounds", {{{"file", "a.wav"}, {"label", "a bell"}, {"volume", -1.0}}}}}).find("sound - "), std::string::npos);
}

TEST(DemoNarration, AStepMayPlayASoundItsDemonstrationComputed)
{
    // A computed sound (REQ-CHAT-20261128-048, RES-DEMO-017): a WAV the run's own calculation wrote into the
    // run folder, named by `output` instead of `file`, labelled with what computed it.
    auto s = sequenceFromJson(sequenceJson(
        {{{"id", "ring"}, {"action", "presenter"},
          {"sounds", {{{"output", "hand-bell-listener.wav"}, {"label", "the struck bell's ringing at the listener, computed in this run"}, {"offset", 0.3}}}}}}));
    ASSERT_TRUE(s.ok()) << s.message();
    ASSERT_EQ(s.value().steps[0].sounds.size(), 1u);
    const StepSound& sound = s.value().steps[0].sounds[0];
    EXPECT_EQ(sound.output, "hand-bell-listener.wav");
    EXPECT_TRUE(sound.file.empty());
    EXPECT_DOUBLE_EQ(sound.offset, 0.3);
    // A round trip keeps it computed.
    auto again = sequenceFromJson(toJson(s.value()));
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(again.value().steps[0].sounds[0].output, "hand-bell-listener.wav");
    EXPECT_TRUE(again.value().steps[0].sounds[0].file.empty());
    const auto refused = [](const json& step) {
        auto r = sequenceFromJson(sequenceJson(json::array({step})));
        return r.ok() ? std::string("accepted") : r.message();
    };
    // It says what computed it, lies in the run folder, and is not also a supplied file.
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"sounds", {{{"output", "bell.wav"}}}}}).find("what computed it"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"sounds", {{{"output", "../bell.wav"}, {"label", "a bell"}}}}}).find("in the run folder"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"sounds", {{{"output", "bell.mp3"}, {"label", "a bell"}}}}}).find("in the run folder"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"action", "presenter"}, {"sounds", {{{"output", "bell.wav"}, {"file", "demos/audio/t/bell.wav"}, {"label", "a bell"}}}}})
                  .find("not both"),
              std::string::npos);
}

TEST(DemoNarration, PresenterNotesKeepTheirTextAndMayComeInParts)
{
    auto s = sequenceFromJson(sequenceJson(
        {{{"id", "old"}, {"action", "presenter"}, {"notes", "Point at the element table."}},
         {{"id", "parts"}, {"action", "presenter"},
          {"notes", {{"text", "Slow down here."},
                     {"talkingPoints", {"Same hardware, new phases.", "Nothing mechanical moves."}},
                     {"explanation", "Each element's phase compensates its path length to the target."},
                     {"keyResults", {"The focused peak is several times the uniform one."}},
                     {"warnings", {"Free-field model: no reflections."}},
                     {"narrationSeconds", 8}}}}}));
    ASSERT_TRUE(s.ok()) << s.message();
    // The existing notes are kept as they were.
    EXPECT_EQ(s.value().steps[0].notes, "Point at the element table.");
    EXPECT_TRUE(s.value().steps[0].notesParts.empty());
    EXPECT_EQ(notesText(s.value().steps[0]), "Point at the element table.");
    const DemoStep& parts = s.value().steps[1];
    EXPECT_EQ(parts.notes, "Slow down here.");
    EXPECT_EQ(parts.notesParts.talkingPoints.size(), 2u);
    EXPECT_DOUBLE_EQ(parts.notesParts.narrationSeconds, 8.0);
    // One text for the presenter: the free text, the warnings first, then the rest under their headings.
    EXPECT_EQ(notesText(parts), "Slow down here.\n"
                                "Warning: Free-field model: no reflections.\n"
                                "- Same hardware, new phases.\n"
                                "- Nothing mechanical moves.\n"
                                "Explanation: Each element's phase compensates its path length to the target.\n"
                                "Key result: The focused peak is several times the uniform one.\n"
                                "Suggested narration: about 8 s");
    // They survive a round trip in parts; plain notes stay a plain text.
    const json again = toJson(s.value());
    EXPECT_EQ(again["steps"][0]["notes"], "Point at the element table.");
    EXPECT_EQ(again["steps"][1]["notes"]["warnings"][0], "Free-field model: no reflections.");
    auto reread = sequenceFromJson(again);
    ASSERT_TRUE(reread.ok()) << reread.message();
    EXPECT_EQ(notesText(reread.value().steps[1]), notesText(parts));
    // Notes are for the presenter: they are never the narration.
    EXPECT_TRUE(narrationText(parts).empty());
    EXPECT_FALSE(sequenceFromJson(sequenceJson({{{"id", "x"}, {"action", "presenter"}, {"notes", {{"narrationSeconds", -3}}}}})).ok());
}

// Presentation annotations (REQ-CHAT-20261128-040, RES-DEMO-018): callouts a step shows.
TEST(DemoNarration, AStepMayPointAtThingsWithCallouts)
{
    auto s = sequenceFromJson(sequenceJson({{{"id", "point"}, {"action", "presenter"},
                                             {"annotations", {{{"x", 0.5}, {"y", 0.25}, {"text", "the focus"}, {"anchor", "viewport"}}, {{"x", 0.9}, {"y", 0.9}, {"text", "the caption"}}}}}}));
    ASSERT_TRUE(s.ok()) << s.message();
    const auto& a = s.value().steps[0].annotations;
    ASSERT_EQ(a.size(), 2u);
    EXPECT_EQ(a[0].anchor, "viewport");
    EXPECT_EQ(a[1].anchor, "window");  // the default
    EXPECT_DOUBLE_EQ(a[0].y, 0.25);
    auto again = sequenceFromJson(toJson(s.value()));
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(again.value().steps[0].annotations[1].text, "the caption");
    const auto refused = [](const json& annotation) {
        auto r = sequenceFromJson(sequenceJson(json::array({json{{"id", "x"}, {"action", "presenter"}, {"annotations", json::array({annotation})}}})));
        return r.ok() ? std::string("accepted") : r.message();
    };
    EXPECT_NE(refused({{"x", 1.5}, {"y", 0.5}, {"text", "outside"}}).find("inside its anchor"), std::string::npos);
    EXPECT_NE(refused({{"x", 0.5}, {"y", 0.5}, {"text", "where"}, {"anchor", "screen"}}).find("window or to the viewport"), std::string::npos);
    EXPECT_NE(refused({{"x", 0.5}, {"y", 0.5}}).find("says what it points at"), std::string::npos);
}

// --- the video ------------------------------------------------------------------------------

TEST(DemoRecording, FramesArePlacedAtTheirTimesAndClipsWhereTheirStepsBegan)
{
    VideoRequest request;
    request.fps = 10.0;
    // Captured unevenly: a busy step delayed the third frame.
    request.frames = {{"frame-000000.png", 0.0}, {"frame-000001.png", 0.5}, {"frame-000002.png", 2.0}};
    request.clips = {{"say", "narration/001-say.wav", 0.5, 1.0}, {"more", "narration/002-more.wav", 1.75, 0.5}};
    request.output = "demo.mp4";
    auto plan = planVideo(request);
    ASSERT_TRUE(plan.ok()) << plan.message();
    const VideoPlan& p = plan.value();
    // The last frame at 2.0 s, the last word at 2.25 s, half a second of tail: 2.75 s, 28 frames at 10 per second.
    EXPECT_EQ(p.frames, 28);
    EXPECT_NEAR(p.seconds, 2.8, 1e-9);
    // Each video frame shows the newest captured frame at its instant: the three captured frames stay for
    // 5, 15 and 8 video frames - whole frames, so nothing drifts (and the format's closing repeat).
    EXPECT_EQ(p.frameList, "ffconcat version 1.0\n"
                           "file 'frame-000000.png'\nduration 0.500000\n"
                           "file 'frame-000001.png'\nduration 1.500000\n"
                           "file 'frame-000002.png'\nduration 0.800000\n"
                           "file 'frame-000002.png'\n");
    EXPECT_EQ(p.frameList.rfind("ffconcat version 1.0\n", 0), 0u);
    // Each clip is an input, delayed to the time its step began.
    EXPECT_TRUE(p.audio);
    EXPECT_TRUE(has(p.arguments, "narration/001-say.wav"));
    EXPECT_TRUE(has(p.arguments, "narration/002-more.wav"));
    const auto filter = std::find(p.arguments.begin(), p.arguments.end(), "-filter_complex");
    ASSERT_NE(filter, p.arguments.end());
    const std::string graph = *(filter + 1);
    EXPECT_NE(graph.find("[1:a]"), std::string::npos) << graph;
    EXPECT_NE(graph.find("adelay=500:all=1[a1]"), std::string::npos) << graph;
    EXPECT_NE(graph.find("adelay=1750:all=1[a2]"), std::string::npos) << graph;
    EXPECT_NE(graph.find("amix=inputs=2:normalize=0"), std::string::npos) << graph;
    EXPECT_NE(graph.find("fps=10.000"), std::string::npos) << graph;
    // H.264 and AAC in an MP4 every player reads; the output is the last argument; nothing waits for input.
    for (const char* needed : {"libx264", "aac", "-nostdin", "frames/video-frames.txt", "+faststart"})
        EXPECT_TRUE(has(p.arguments, needed)) << needed;
    EXPECT_NE(graph.find("format=yuv420p"), std::string::npos);
    EXPECT_NE(graph.find("scale=trunc(iw/2)*2:trunc(ih/2)*2"), std::string::npos);
    EXPECT_EQ(p.arguments.back(), "demo.mp4");
    const auto t = std::find(p.arguments.begin(), p.arguments.end(), "-t");
    ASSERT_NE(t, p.arguments.end());
    EXPECT_EQ(*(t + 1), "2.800");
}

TEST(DemoRecording, ANarrationLongerThanThePictureExtendsTheVideoAndOneClipNeedsNoMix)
{
    VideoRequest request;
    request.fps = 30.0;
    request.frames = {{"frame-000000.png", 0.0}, {"frame-000001.png", 1.0}};
    request.clips = {{"say", "narration/001-say.wav", 0.5, 4.0}};
    auto plan = planVideo(request);
    ASSERT_TRUE(plan.ok()) << plan.message();
    // The voice ends at 4.5 s: the last picture stays until then (and the tail).
    EXPECT_EQ(plan.value().frames, 150);
    EXPECT_NEAR(plan.value().seconds, 5.0, 1e-9);
    const std::string graph = *(std::find(plan.value().arguments.begin(), plan.value().arguments.end(), "-filter_complex") + 1);
    EXPECT_EQ(graph.find("amix"), std::string::npos) << graph;
    EXPECT_NE(graph.find("[a1]anull,apad[a]"), std::string::npos) << graph;
}

TEST(DemoRecording, WithoutClipsThereIsNoSoundTrackUnlessASilentOneIsAskedFor)
{
    VideoRequest request;
    request.fps = 25.0;
    request.frames = {{"frame-000000.png", 0.0}, {"frame-000001.png", 0.4}, {"it's.png", 0.8}};
    auto mute = planVideo(request);
    ASSERT_TRUE(mute.ok()) << mute.message();
    EXPECT_FALSE(mute.value().audio);
    EXPECT_FALSE(has(mute.value().arguments, "aac"));
    EXPECT_FALSE(has(mute.value().arguments, "[a]"));
    // A quote in a name is quoted the way the list format reads it.
    EXPECT_NE(mute.value().frameList.find("file 'it'\\''s.png'"), std::string::npos) << mute.value().frameList;
    request.silentTrack = true;
    auto silent = planVideo(request);
    ASSERT_TRUE(silent.ok());
    EXPECT_TRUE(silent.value().audio);
    EXPECT_TRUE(has(silent.value().arguments, "anullsrc=r=44100:cl=stereo"));
    EXPECT_TRUE(has(silent.value().arguments, "1:a"));
    EXPECT_TRUE(has(silent.value().arguments, "aac"));
}

TEST(DemoRecording, WhatCannotMakeAVideoIsRefusedWithTheReason)
{
    VideoRequest request;
    EXPECT_NE(planVideo(request).message().find("no frames were captured"), std::string::npos);
    request.frames = {{"a.png", 0.0}, {"b.png", 1.0}};
    request.fps = 0.0;
    EXPECT_NE(planVideo(request).message().find("frame rate"), std::string::npos);
    request.fps = 30.0;
    request.frames = {{"a.png", 1.0}, {"b.png", 0.5}};
    EXPECT_NE(planVideo(request).message().find("not in time order"), std::string::npos);
    request.frames = {{"a.png", 0.0}, {"b.png", 1.0}};
    request.clips = {{"say", "", 0.0, 1.0}};
    EXPECT_NE(planVideo(request).message().find("step 'say'"), std::string::npos);
    request.clips = {{"say", "say.wav", 0.0, 0.0}};
    EXPECT_FALSE(planVideo(request).ok());
}

TEST(DemoRecording, AClipsLevelAndFadesShapeItBeforeItIsPlaced)
{
    VideoRequest request;
    request.fps = 10.0;
    request.frames = {{"a.png", 0.0}, {"b.png", 6.0}};
    request.clips = {{"say", "narration/001-say.wav", 1.5, 4.0, 0.5, 0.2, 0.4}, {"bell", "sounds/001-1.wav", 2.0, 1.0}};
    auto plan = planVideo(request);
    ASSERT_TRUE(plan.ok()) << plan.message();
    const std::string graph = *(std::find(plan.value().arguments.begin(), plan.value().arguments.end(), "-filter_complex") + 1);
    // Fade in from its start, fade out to its end, its level, and only then its place in the run.
    EXPECT_NE(graph.find("afade=t=in:st=0:d=0.200,afade=t=out:st=3.600:d=0.400,volume=0.500,adelay=1500:all=1[a1]"), std::string::npos) << graph;
    // A clip left as it is gets no filter of its own.
    EXPECT_NE(graph.find("channel_layouts=stereo,adelay=2000:all=1[a2]"), std::string::npos) << graph;
    // A fade longer than the clip is the clip's whole length, not more.
    request.clips = {{"short", "s.wav", 0.0, 0.3, 1.0, 2.0, 2.0}};
    plan = planVideo(request);
    ASSERT_TRUE(plan.ok());
    const std::string cut = *(std::find(plan.value().arguments.begin(), plan.value().arguments.end(), "-filter_complex") + 1);
    EXPECT_NE(cut.find("afade=t=in:st=0:d=0.300,afade=t=out:st=0.000:d=0.300,adelay=0"), std::string::npos) << cut;
    request.clips = {{"bad", "s.wav", 0.0, 1.0, -1.0}};
    EXPECT_FALSE(planVideo(request).ok());
}

// The narration as subtitles: SubRip, in time order, one cue at a time.
TEST(DemoRecording, TheNarrationIsExportedAsSubRipSubtitles)
{
    const std::string srt = toSrt({{7.9, 12.0, "The focusing command calculates, for each element, the phase that makes its wave arrive at the target in step."},
                                   {0.5, 3.75, "A linear array."},
                                   {3600.0 + 62.5, 3600.0 + 65.0, "Much later."},
                                   {12.0, 12.01, "Too short to read."},
                                   {11.0, 13.0, ""}});
    EXPECT_EQ(srt, "1\n00:00:00,500 --> 00:00:03,750\nA linear array.\n\n"
                   // A long line is wrapped at spaces; a cue ends when the next one begins.
                   "2\n00:00:07,900 --> 00:00:11,000\nThe focusing command calculates, for each\nelement, the phase that makes its wave\narrive at the target in step.\n\n"
                   "3\n01:01:02,500 --> 01:01:05,000\nMuch later.\n\n");
    EXPECT_TRUE(toSrt({}).empty());
}

TEST(DemoRecording, TheVideosOfATourAreJoinedInOrder)
{
    const std::string list = joinList({"demo-a/demo-a.mp4", "demo-b/demo-b.mp4"});
    EXPECT_LT(list.find("demo-a/demo-a.mp4"), list.find("demo-b/demo-b.mp4"));
    EXPECT_EQ(countOf(list, "file '"), 2);
    const auto voiced = joinArguments("tour-videos.txt", "tour.mp4", true);
    EXPECT_TRUE(has(voiced, "tour-videos.txt"));
    EXPECT_TRUE(has(voiced, "aac"));
    EXPECT_EQ(voiced.back(), "tour.mp4");
    const auto mute = joinArguments("tour-videos.txt", "tour.mp4", false);
    EXPECT_TRUE(has(mute, "-an"));
    EXPECT_FALSE(has(mute, "aac"));
}

// --- tours ----------------------------------------------------------------------------------

namespace {
DemoLibrary libraryOf(const std::vector<std::pair<std::string, std::string>>& idsAndStatus)
{
    DemoLibrary library;
    for (const auto& [id, status] : idsAndStatus) {
        LoadedDemo d;
        d.profile.id = id;
        d.profile.name = "Demonstration " + id;
        d.profile.status = status;
        DemoStep step;
        step.id = "only";
        step.action = "presenter";
        d.sequence.id = id;
        d.sequence.steps.push_back(step);
        library.demos.push_back(d);
    }
    return library;
}
json tourJson(const json& demos)
{
    return {{"format", kTourFormat}, {"version", 1}, {"id", "t"}, {"name", "A tour"}, {"demos", demos}};
}
}  // namespace

TEST(DemoTours, ATourNamesDemonstrationsInOrderAndSurvivesARoundTrip)
{
    auto t = tourFromJson(tourJson({"one", {{"demo", "two"}, {"narration", "Next, the second."}}, {{"demo", "later"}, {"optional", true}}}));
    ASSERT_TRUE(t.ok()) << t.message();
    ASSERT_EQ(t.value().entries.size(), 3u);
    EXPECT_EQ(t.value().entries[0].demo, "one");
    EXPECT_FALSE(t.value().entries[0].optional);
    EXPECT_EQ(t.value().entries[1].narration, "Next, the second.");
    EXPECT_TRUE(t.value().entries[2].optional);
    const json again = toJson(t.value());
    EXPECT_EQ(again["demos"][0], "one");
    EXPECT_EQ(again["demos"][2]["optional"], true);
    auto reread = tourFromJson(again);
    ASSERT_TRUE(reread.ok()) << reread.message();
    EXPECT_EQ(reread.value().entries[1].narration, "Next, the second.");
}

TEST(DemoTours, BrokenToursAreRefusedWithTheReason)
{
    EXPECT_NE(tourFromJson({{"format", "something"}}).message().find("not a demonstration tour"), std::string::npos);
    EXPECT_NE(tourFromJson(tourJson(json::array())).message().find("names no demonstration"), std::string::npos);
    EXPECT_NE(tourFromJson(tourJson({"one", "one"})).message().find("named twice"), std::string::npos);
    EXPECT_NE(tourFromJson(tourJson({{{"optional", true}}})).message().find("needs its demonstration's id"), std::string::npos);
    EXPECT_FALSE(tourFromJson(tourJson({7})).ok());
    // An introduction is said before anything is computed: words only.
    EXPECT_NE(tourFromJson(tourJson({{{"demo", "one"}, {"narration", "A gain of 12 decibels awaits."}}})).message().find("holds no number"), std::string::npos);
}

TEST(DemoTours, OptionalStopsAreSkippedWithTheReasonAndAMissingStopIsAnError)
{
    const DemoLibrary library = libraryOf({{"one", "available"}, {"two", "partial"}, {"planned", "planned"}});
    auto tour = tourFromJson(tourJson({"one", {{"demo", "not-written-yet"}, {"optional", true}}, "two", {{"demo", "planned"}, {"optional", true}}}));
    ASSERT_TRUE(tour.ok()) << tour.message();
    auto stops = resolveTour(tour.value(), library);
    ASSERT_TRUE(stops.ok()) << stops.message();
    ASSERT_EQ(stops.value().size(), 4u);
    EXPECT_TRUE(stops.value()[0].plays);
    EXPECT_FALSE(stops.value()[1].plays);
    EXPECT_NE(stops.value()[1].reason.find("not in this installation"), std::string::npos) << stops.value()[1].reason;
    EXPECT_TRUE(stops.value()[2].plays);  // a partial demonstration runs (and says what remains)
    EXPECT_FALSE(stops.value()[3].plays);
    EXPECT_NE(stops.value()[3].reason.find("planned, not implemented"), std::string::npos);
    // The same stops, not optional: the tour cannot be run, and says which stop.
    auto strict = tourFromJson(tourJson({"one", "not-written-yet"}));
    ASSERT_TRUE(strict.ok());
    auto refused = resolveTour(strict.value(), library);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("not-written-yet"), std::string::npos) << refused.message();
    EXPECT_NE(refused.message().find("not optional"), std::string::npos) << refused.message();
    // A tour of nothing but absent optional stops has nothing to show.
    auto empty = tourFromJson(tourJson({{{"demo", "a"}, {"optional", true}}}));
    ASSERT_TRUE(empty.ok());
    EXPECT_NE(resolveTour(empty.value(), library).message().find("none of its demonstrations"), std::string::npos);
}

TEST(DemoTours, AStopIsIntroducedByANarratedFirstStep)
{
    const DemoLibrary library = libraryOf({{"one", "available"}});
    const LoadedDemo& demo = library.demos.front();
    const DemoSequence said = withTourIntroduction(demo, {"one", false, "Next, the first one."});
    ASSERT_EQ(said.steps.size(), 2u);
    EXPECT_EQ(said.steps[0].id, kTourIntroductionStep);
    EXPECT_EQ(said.steps[0].action, "pause");
    EXPECT_EQ(narrationText(said.steps[0]), "Next, the first one.");
    EXPECT_EQ(said.steps[1].id, "only");
    EXPECT_TRUE(said.validate().ok());
    // Without its own words, the demonstration's name introduces it.
    EXPECT_EQ(narrationText(withTourIntroduction(demo, {"one", false, ""}).steps[0]), "Demonstration one");
    // A name with a number in it is not spoken as an explanation.
    LoadedDemo numbered = demo;
    numbered.profile.name = "Mode 3 of the beam";
    const DemoSequence plain = withTourIntroduction(numbered, {"one", false, ""});
    EXPECT_TRUE(narrationProblem(plain.steps[0]).empty());
    EXPECT_TRUE(plain.validate().ok());
}

TEST(DemoTours, TheBundledTourWalksEveryBundledDemonstration)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    ASSERT_TRUE(library.errors.empty()) << library.errors.front();
    const DemoTour* tour = library.findTour("standard-tour");
    ASSERT_NE(tour, nullptr);
    EXPECT_EQ(library.findTour("no-such-tour"), nullptr);
    auto stops = resolveTour(*tour, library);
    ASSERT_TRUE(stops.ok()) << stops.message();
    std::vector<std::string> playing;
    for (const TourStop& s : stops.value()) {
        if (s.plays)
            playing.push_back(s.entry.demo);
        else
            EXPECT_TRUE(s.entry.optional) << s.entry.demo;
        EXPECT_FALSE(s.entry.narration.empty()) << s.entry.demo;
    }
    // The eight bundled demonstrations, in order, before whatever was added since.
    const std::vector<std::string> first = {"demo-a-overview",    "demo-b-acoustic-focusing", "demo-c-passive-focusing",         "demo-d-mechanical-resonance",
                                            "demo-e-rf-antennas", "demo-f-inverse-design",    "demo-g-experimental-correlation", "demo-h-python-automation"};
    ASSERT_GE(playing.size(), first.size());
    EXPECT_TRUE(std::equal(first.begin(), first.end(), playing.begin()));
    // A tour file that cannot be resolved is reported by the library.
    const auto folder = scratch("tours");
    std::filesystem::create_directories(folder / "demos/profiles");
    std::filesystem::create_directories(folder / "demos/tours");
    std::ofstream(folder / "demos/tours/broken.json") << tourJson({"absent"}).dump();
    const DemoLibrary broken = loadDemoLibrary(folder);
    EXPECT_TRUE(broken.tours.empty());
    ASSERT_FALSE(broken.errors.empty());
    EXPECT_NE(broken.errors.back().find("broken.json"), std::string::npos) << broken.errors.back();
}

// --- deterministic recording (RES-DEMO-019, REQ-CHAT-20261128-041) -----------------------------

TEST(DemoRecording, TheFrameClockCountsWholeFramesNotTheWallClock)
{
    EXPECT_EQ(recordingClockFromString("frames"), RecordingClock::Frames);
    EXPECT_EQ(recordingClockFromString("wall"), RecordingClock::Wall);
    EXPECT_FALSE(recordingClockFromString("real-time").has_value());
    EXPECT_EQ(toString(RecordingClock::Frames), "frames");
    FrameClock clock(30.0);
    EXPECT_EQ(clock.frames(), 0);
    EXPECT_EQ(clock.now(), 0.0);  // frame 0 is at the start
    // A hold of one second is thirty frames: it has not ended after twenty-nine, it has after thirty.
    for (int k = 0; k < 29; ++k)
        clock.tick();
    EXPECT_FALSE(clock.reached(1.0));
    clock.tick();
    EXPECT_TRUE(clock.reached(1.0));
    EXPECT_EQ(clock.now(), 1.0);
    // Whole frames are counted, so an hour of frames is an hour exactly - adding a thirtieth of a
    // second 108 000 times would not be.
    FrameClock hour(30.0);
    double added = 0.0;
    for (int k = 0; k < 108000; ++k) {
        hour.tick();
        added += 1.0 / 30.0;
    }
    EXPECT_EQ(hour.now(), 3600.0);
    EXPECT_NE(added, 3600.0);
    EXPECT_EQ(hour.timeOf(45), 1.5);
    // The frames a span takes: the first whole number that covers it.
    EXPECT_EQ(clock.framesFor(0.0), 0);
    EXPECT_EQ(clock.framesFor(0.001), 1);
    EXPECT_EQ(clock.framesFor(0.5), 15);
    EXPECT_EQ(clock.framesFor(2.0 / 3.0), 20);
    EXPECT_EQ(clock.framesFor(0.51), 16);
    EXPECT_EQ(FrameClock(0.0).fps(), 30.0);  // a clock always has a rate
}

namespace {
// A recording as a manifest and a frame index: three frames of two steps on the frame clock.
std::pair<json, json> recordingOf(const std::string& clock = "frames")
{
    const json manifest = {
        {"profile", "demo-x"},
        {"sequence", "demo-x"},
        {"sequenceVersion", "1"},
        {"status", "completed"},
        {"startedUtc", "2026-11-29T10:00:00Z"},
        {"reproduction",
         {{"clock", {{"name", clock}, {"fps", 10.0}}},
          {"configuration", {{"sequence", {{"id", "demo-x"}, {"sha256", "aa"}}}, {"project", {{"file", "p.resonant"}, {"sha256", "bb"}}}}},
          {"application", {{"name", "Resonant"}, {"version", "0.1.0"}}},
          {"solvers", {{{"domain", "acoustics"}, {"solver", "acoustic.freefield.analytical"}, {"version", "1"}, {"results", 1}}}},
          {"datasets", {{{"role", "project"}, {"file", "p.resonant"}, {"sha256", "bb"}}}},
          {"seeds", json::array()},
          {"camera", {{{"step", "open"}, {"camera", {{"yaw", 30.0}}}}}},
          {"timing", {{"wallSeconds", 4.2}}}}},
        {"steps",
         {{{"id", "open"}, {"action", "open-project"}, {"outcome", "done"}, {"seconds", 0.3}, {"result", {{"objects", 4}}}},
          {{"id", "field"}, {"action", "run"}, {"outcome", "done"}, {"seconds", 1.7}, {"startedUtc", "2026-11-29T10:00:01Z"},
           {"result", {{"peakPa", 12.5}, {"elapsedSeconds", 1.6}}}, {"narration", {{"text", "The field."}, {"startSeconds", 0.1}, {"seconds", 1.0}}}}}},
        {"frames", {{"fps", 10.0}, {"count", 3}, {"size", {640, 480}}}}};
    const json frames = {{"fps", 10.0},
                         {"frames",
                          {{{"frame", "frame-000000.png"}, {"seconds", 0.0}, {"step", "start"}, {"camera", {{"yaw", 0.0}}}, {"sha256", "f0"}},
                           {{"frame", "frame-000001.png"}, {"seconds", 0.1}, {"step", "open"}, {"camera", {{"yaw", 30.0}}}, {"sha256", "f1"}},
                           {{"frame", "frame-000002.png"}, {"seconds", 0.2}, {"step", "field"}, {"camera", {{"yaw", 30.0}}}, {"sha256", "f2"}}}}};
    return {manifest, frames};
}
bool mentions(const RecordingComparison& c, const std::string& text)
{
    return std::any_of(c.differences.begin(), c.differences.end(), [&](const std::string& d) { return d.find(text) != std::string::npos; });
}
}  // namespace

TEST(DemoRecording, TwoRecordingsAreComparedFrameByFrameAndResultByResult)
{
    auto [manifest, frames] = recordingOf();
    // The same recording: reproduced, every picture identical.
    RecordingComparison same = compareRecordings(manifest, frames, manifest, frames);
    EXPECT_TRUE(same.reproduced) << (same.differences.empty() ? "" : same.differences.front());
    EXPECT_EQ(same.frames, 3);
    EXPECT_EQ(same.identicalPictures, 3);
    EXPECT_TRUE(same.notes.empty());
    // Another run on another day, slower: dates, wall-clock durations and speeds are not compared.
    json later = manifest;
    later["startedUtc"] = "2026-12-01T08:00:00Z";
    later["steps"][1]["seconds"] = 9.9;
    later["steps"][1]["startedUtc"] = "2026-12-01T08:00:07Z";
    later["steps"][1]["result"]["elapsedSeconds"] = 8.8;
    later["reproduction"]["timing"]["wallSeconds"] = 40.0;
    EXPECT_TRUE(compareRecordings(manifest, frames, later, frames).reproduced);
    // The same for a panel's summary line that reports how long the solver took: its label says so.
    json summary = manifest;
    summary["steps"][1]["result"]["summary"] = {"Frequency=40000 Hz", "Solver time=0.031 s"};
    json slower = summary;
    slower["steps"][1]["result"]["summary"][1] = "Solver time=0.022 s";
    EXPECT_TRUE(compareRecordings(summary, frames, slower, frames).reproduced);
    slower["steps"][1]["result"]["summary"][0] = "Frequency=40001 Hz";  // a computed value is compared
    EXPECT_TRUE(mentions(compareRecordings(summary, frames, slower, frames), "summary[0]"));

    // A different picture, a frame at another time, another camera: each is named with its frame.
    json other = frames;
    other["frames"][2]["sha256"] = "ff";
    other["frames"][1]["seconds"] = 0.15;
    other["frames"][1]["camera"]["yaw"] = 31.0;
    RecordingComparison c = compareRecordings(manifest, frames, manifest, other);
    EXPECT_FALSE(c.reproduced);
    EXPECT_EQ(c.identicalPictures, 2);
    EXPECT_TRUE(mentions(c, "frame 2: the pictures differ"));
    EXPECT_TRUE(mentions(c, "frame 1 seconds"));
    EXPECT_TRUE(mentions(c, "frame 1 camera.yaw"));
    // A frame more or fewer.
    json shorter = frames;
    shorter["frames"].erase(2);
    EXPECT_TRUE(mentions(compareRecordings(manifest, frames, manifest, shorter), "frames: 3 vs 2"));
    // A different computed result, or a different configuration, application or solver version.
    json changed = manifest;
    changed["steps"][1]["result"]["peakPa"] = 12.6;
    changed["reproduction"]["configuration"]["project"]["sha256"] = "cc";
    changed["reproduction"]["solvers"][0]["version"] = "2";
    changed["reproduction"]["application"]["version"] = "0.2.0";
    c = compareRecordings(manifest, frames, changed, frames);
    EXPECT_FALSE(c.reproduced);
    EXPECT_TRUE(mentions(c, "steps[field].result.peakPa: 12.5 vs 12.6"));
    EXPECT_TRUE(mentions(c, "reproduction.configuration.project.sha256"));
    EXPECT_TRUE(mentions(c, "reproduction.solvers[0].version"));
    EXPECT_TRUE(mentions(c, "reproduction.application.version"));
    // What was said and when: the narration is compared too.
    json said = manifest;
    said["steps"][1]["narration"]["startSeconds"] = 0.2;
    EXPECT_TRUE(mentions(compareRecordings(manifest, frames, said, frames), "steps[field].narration.startSeconds"));
}

TEST(DemoRecording, WhatCannotBeComparedIsSaid)
{
    auto [manifest, frames] = recordingOf();
    // Frames without the fingerprint of their pixels: the pictures were not compared, so the
    // recordings are not shown to be the same.
    json unhashed = frames;
    for (json& f : unhashed["frames"])
        f.erase("sha256");
    RecordingComparison c = compareRecordings(manifest, unhashed, manifest, unhashed);
    EXPECT_FALSE(c.reproduced);
    EXPECT_TRUE(mentions(c, "3 frame(s) without the SHA-256 of their pixels"));
    // A recording on the wall clock is compared like any other, with a note on why it rarely matches.
    auto [wall, wallFrames] = recordingOf("wall");
    c = compareRecordings(wall, wallFrames, wall, wallFrames);
    EXPECT_TRUE(c.reproduced);
    ASSERT_EQ(c.notes.size(), 1u);
    EXPECT_NE(c.notes[0].find("wall clock"), std::string::npos);
    EXPECT_TRUE(mentions(compareRecordings(manifest, frames, wall, wallFrames), "reproduction.clock.name"));
    // A manifest from before deterministic recording, or no frame index at all.
    json old = manifest;
    old.erase("reproduction");
    EXPECT_TRUE(mentions(compareRecordings(old, frames, manifest, frames), "no reproduction record"));
    EXPECT_TRUE(mentions(compareRecordings(manifest, json(), manifest, frames), "no frame index"));
    // Many differences: all counted, the first ones listed.
    json noisy = frames;
    for (int k = 0; k < 100; ++k)
        noisy["frames"].push_back({{"frame", "x"}, {"seconds", 1.0 + k}, {"step", "end"}, {"sha256", "zz"}});
    json many = frames;
    for (int k = 0; k < 100; ++k)
        many["frames"].push_back({{"frame", "x"}, {"seconds", 2.0 + k}, {"step", "later"}, {"sha256", "yy"}});
    c = compareRecordings(manifest, noisy, manifest, many);
    EXPECT_EQ(c.differences.size(), RecordingComparison::kMaxDifferences);
    EXPECT_GT(c.moreDifferences, 200);
    EXPECT_FALSE(c.toJson()["reproduced"].get<bool>());
    // The machine's own measurements are never compared.
    for (const char* key : {"elapsedSeconds", "wallSeconds", "cellUpdatesPerSecond", "startedUtc"})
        EXPECT_TRUE(isMachineMeasurement(key)) << key;
    EXPECT_FALSE(isMachineMeasurement("seconds"));  // a duration on the run's clock is part of the recording
}

// --- recording quality and the presentation package (RES-DEMO-020, REQ-CHAT-20261128-042) -------

TEST(DemoRecording, TheEncoderSettingsReachFfmpegAndAreChecked)
{
    VideoRequest request;
    request.fps = 30.0;
    request.frames = {{"frame-000000.png", 0.0}, {"frame-000001.png", 1.0}};
    request.output = "demo.mp4";
    const auto after = [](const std::vector<std::string>& a, const std::string& key) {
        const auto it = std::find(a.begin(), a.end(), key);
        return it == a.end() || it + 1 == a.end() ? std::string() : *(it + 1);
    };
    // The defaults are those of every earlier recording.
    auto plan = planVideo(request);
    ASSERT_TRUE(plan.ok()) << plan.message();
    EXPECT_EQ(after(plan.value().arguments, "-crf"), "20");
    EXPECT_EQ(after(plan.value().arguments, "-preset"), "medium");
    EXPECT_FALSE(has(plan.value().arguments, "-progress"));
    // A quality factor and an effort; the sound's bitrate; progress on the standard output.
    request.encoder = {16, 0, "slow", 192};
    request.clips = {{"say", "narration/001-say.wav", 0.0, 0.5}};
    request.progress = true;
    plan = planVideo(request);
    ASSERT_TRUE(plan.ok()) << plan.message();
    EXPECT_EQ(after(plan.value().arguments, "-crf"), "16");
    EXPECT_EQ(after(plan.value().arguments, "-preset"), "slow");
    EXPECT_EQ(after(plan.value().arguments, "-b:a"), "192k");
    EXPECT_EQ(after(plan.value().arguments, "-progress"), "pipe:1");
    EXPECT_EQ(plan.value().arguments.back(), "demo.mp4");
    // Or a target bitrate instead of the quality factor, with the peaks it may reach.
    request.encoder = {20, 8000, "medium", 160};
    plan = planVideo(request);
    ASSERT_TRUE(plan.ok());
    EXPECT_FALSE(has(plan.value().arguments, "-crf"));
    EXPECT_EQ(after(plan.value().arguments, "-b:v"), "8000k");
    EXPECT_EQ(after(plan.value().arguments, "-maxrate"), "12000k");
    EXPECT_EQ(after(plan.value().arguments, "-bufsize"), "16000k");
    // What the encoder cannot do is refused with the reason.
    for (const EncoderSettings& wrong : {EncoderSettings{60, 0, "medium", 160}, EncoderSettings{20, 0, "instant", 160}, EncoderSettings{20, -5, "medium", 160},
                                         EncoderSettings{20, 0, "medium", 8}}) {
        request.encoder = wrong;
        EXPECT_FALSE(planVideo(request).ok()) << wrong.crf << " " << wrong.preset;
    }
}

TEST(DemoRecording, TheEncodersProgressIsReadFromItsOwnLines)
{
    EncoderProgress progress;
    std::string pending;
    // A chunk can end in the middle of a line.
    readEncoderProgress("frame=10\nfps=29.5\nout_time_us=500000\ntotal_size=12", pending, progress);
    EXPECT_EQ(progress.frames, 10);
    EXPECT_DOUBLE_EQ(progress.seconds, 0.5);
    EXPECT_EQ(progress.bytes, 0);
    EXPECT_EQ(pending, "total_size=12");
    readEncoderProgress("34\nprogress=continue\n", pending, progress);
    EXPECT_EQ(progress.bytes, 1234);
    EXPECT_FALSE(progress.done);
    EXPECT_TRUE(pending.empty());
    readEncoderProgress("frame=60\nout_time_us=N/A\nprogress=end\n", pending, progress);
    EXPECT_EQ(progress.frames, 60);
    EXPECT_DOUBLE_EQ(progress.seconds, 0.0);  // "N/A" is no time
    EXPECT_TRUE(progress.done);
}

TEST(DemoRecording, TheRecordingProfilesAreValidAndSayWhatTheyAreFor)
{
    std::vector<std::string> ids;
    for (const RecordingProfile& p : recordingProfiles()) {
        ids.push_back(p.id);
        EXPECT_TRUE(p.validate().ok()) << p.id << ": " << p.validate().message();
        EXPECT_FALSE(p.name.empty());
        EXPECT_FALSE(p.purpose.empty());
        const json j = toJson(p);
        EXPECT_EQ(j["id"], p.id);
        EXPECT_EQ(j["size"][0], p.width);
        EXPECT_TRUE(j["encoder"].contains("crf") || j["encoder"].contains("bitrateKbps"));
    }
    EXPECT_EQ(ids, (std::vector<std::string>{"preview", "standard", "high-quality", "presentation", "high-resolution"}));
    // 1080p is the least a presentation is recorded at; the high-resolution profile is 4K.
    for (const char* id : {"standard", "high-quality", "presentation"}) {
        const RecordingProfile* p = findRecordingProfile(id);
        ASSERT_NE(p, nullptr) << id;
        EXPECT_GE(p->width, 1920);
        EXPECT_GE(p->height, 1080);
        EXPECT_EQ(p->clock, "frames") << "every frame of a recording that is kept is rendered";
    }
    EXPECT_EQ(findRecordingProfile("presentation")->composition, "presentation");
    EXPECT_GT(findRecordingProfile("presentation")->encoder.bitrateKbps, 0) << "a predictable size for sharing";
    EXPECT_EQ(findRecordingProfile("high-quality")->encoder.bitrateKbps, 0) << "the quality factor decides";
    EXPECT_EQ(findRecordingProfile("high-resolution")->width, 3840);
    EXPECT_EQ(findRecordingProfile("high-resolution")->height, 2160);
    EXPECT_EQ(findRecordingProfile("preview")->clock, "wall");
    EXPECT_EQ(findRecordingProfile("cinema"), nullptr);
    EXPECT_EQ(volumeSamplesFor("standard"), 260);  // the wave experiment's own
    EXPECT_GT(volumeSamplesFor("high"), volumeSamplesFor("standard"));
    // What a recording cannot be.
    RecordingProfile p = *findRecordingProfile("standard");
    p.width = 1921;
    EXPECT_FALSE(p.validate().ok());
    p = *findRecordingProfile("standard");
    p.fps = 90.0;
    EXPECT_FALSE(p.validate().ok());
    p = *findRecordingProfile("standard");
    p.antialiasing = 3;
    EXPECT_FALSE(p.validate().ok());
    p = *findRecordingProfile("standard");
    p.renderQuality = "ultra";
    EXPECT_FALSE(p.validate().ok());
}

TEST(DemoRecording, APresentationPackageSaysWhatTheRecordingIsWithoutTheApplication)
{
    auto [run, frames] = recordingOf();
    run["applicationVersion"] = "0.1.0";
    run["finishedUtc"] = "2026-11-29T10:01:00Z";
    run["simulation"] = {{"acoustics", {{"model", "acoustic.freefield.analytical"}}}};
    run["steps"][1]["caption"] = {{"text", "Field calculated in this run"}, {"provenance", "computed"}};
    run["narration"] = {{"statement", "1 step(s) spoken by a synthesized voice (espeak-ng)."}};
    run["exports"] = {{{"step", "field"}, {"file", "field.json"}, {"method", "results.get"}, {"sha256", "ee"}}};
    run["video"] = {{"status", "written"}, {"file", "demo-x.mp4"}, {"size", {1920, 1080}}, {"fps", 30.0}, {"seconds", 12.5}, {"sha256", "vv"},
                    {"validated", {{"ok", true}, {"codec", "h264"}}}};
    run["reproduction"]["nondeterminism"] = {"dates differ"};
    const json m = presentationManifest(run, "Demonstration X", {"idealized emitters"}, {"demo-x.mp4", "run-manifest.json"});
    EXPECT_EQ(m["format"], "resonant.presentation-package");
    EXPECT_EQ(m["demonstration"]["id"], "demo-x");
    EXPECT_EQ(m["demonstration"]["name"], "Demonstration X");
    EXPECT_EQ(m["demonstration"]["version"], "1");
    EXPECT_EQ(m["demonstration"]["sha256"], "aa");
    EXPECT_EQ(m["application"]["version"], "0.1.0");
    EXPECT_EQ(m["solvers"][0]["solver"], "acoustic.freefield.analytical");
    EXPECT_EQ(m["simulation"]["acoustics"]["model"], "acoustic.freefield.analytical");
    EXPECT_EQ(m["datasets"][0]["sha256"], "bb");
    EXPECT_EQ(m["camera"][0]["step"], "open");
    EXPECT_EQ(m["video"]["size"][0], 1920);
    EXPECT_EQ(m["video"]["fps"], 30.0);
    EXPECT_EQ(m["video"]["seconds"], 12.5);
    EXPECT_EQ(m["video"]["validated"]["ok"], true);
    EXPECT_EQ(m["recordedUtc"], "2026-11-29T10:00:00Z");
    EXPECT_EQ(m["provenance"]["captions"][0]["provenance"], "computed");
    EXPECT_NE(m["provenance"]["voice"].get<std::string>().find("espeak-ng"), std::string::npos);
    EXPECT_EQ(m["limitations"][0], "idealized emitters");
    EXPECT_EQ(m["nondeterminism"][0], "dates differ");
    EXPECT_EQ(m["files"].size(), 2u);
    // The results, readable: captions with their provenance and what each step calculated, never the
    // machine's own measurements.
    const std::string summary = resultSummary(run);
    EXPECT_NE(summary.find("| field | done | Field calculated in this run | computed |"), std::string::npos) << summary;
    EXPECT_NE(summary.find("- peakPa: 12.5"), std::string::npos) << summary;
    EXPECT_EQ(summary.find("elapsedSeconds"), std::string::npos);
    EXPECT_NE(summary.find("| field.json | results.get | ee |"), std::string::npos);
    EXPECT_NE(summary.find("espeak-ng"), std::string::npos);
    // How to make it again and check it.
    const std::string how = reproductionInstructions(run, "resonant --run-demo demo-x --demo-video --recording-profile presentation");
    EXPECT_NE(how.find("Resonant 0.1.0"), std::string::npos) << how;
    EXPECT_NE(how.find("resonant --run-demo demo-x --demo-video --recording-profile presentation"), std::string::npos);
    EXPECT_NE(how.find("SHA-256 aa"), std::string::npos);
    EXPECT_NE(how.find("`p.resonant`, SHA-256 bb"), std::string::npos);
    EXPECT_NE(how.find("resonant --compare-demo-runs"), std::string::npos);
    EXPECT_NE(how.find("acoustics acoustic.freefield.analytical version 1"), std::string::npos);
    EXPECT_NE(how.find("- dates differ"), std::string::npos);
}
