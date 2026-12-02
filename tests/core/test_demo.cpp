// Demonstrations (REQ-CHAT-20261126-010, RES-DEMO-*): every bundled profile
// and sequence loads and validates; broken ones are refused with the reason;
// run manifests carry what a recording needs.
#include "demo/Demo.h"
#include "foundation/Version.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>

using namespace resonant::demo;

namespace {
const std::filesystem::path kSource = RESONANT_SOURCE_DIR;
}

TEST(Demo, EveryBundledDemonstrationLoadsAndTellsItsStory)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    EXPECT_TRUE(library.errors.empty()) << library.errors.front();
    ASSERT_GE(library.demos.size(), 8u);  // A to H, and those added since
    std::set<std::string> domains;
    for (const LoadedDemo& d : library.demos) {
        SCOPED_TRACE(d.profile.id);
        EXPECT_TRUE(d.profile.validate().ok());
        EXPECT_TRUE(d.sequence.validate().ok());
        EXPECT_FALSE(d.sequence.steps.empty());
        EXPECT_TRUE(std::filesystem::exists(kSource / d.profile.project)) << d.profile.project;
        EXPECT_TRUE(std::filesystem::exists(kSource / d.profile.notes)) << d.profile.notes;
        EXPECT_FALSE(d.profile.story.meaning.empty());
        EXPECT_FALSE(d.profile.story.inspect.empty());
        EXPECT_FALSE(d.profile.story.value.empty());
        for (const auto& shot : d.profile.screenshots)
            EXPECT_TRUE(std::filesystem::exists(kSource / "help/src/images/screenshots" / shot)) << shot;
        // Every project a step opens exists.
        for (const DemoStep& s : d.sequence.steps) {
            if (s.action == "open-project") {
                EXPECT_TRUE(std::filesystem::exists(kSource / s.params["path"].get<std::string>()));
            }
        }
        domains.insert(d.profile.domain);
        // A round trip keeps the profile and the sequence.
        EXPECT_EQ(toJson(profileFromJson(toJson(d.profile)).take()), toJson(d.profile));
        EXPECT_EQ(toJson(sequenceFromJson(toJson(d.sequence)).take()), toJson(d.sequence));
    }
    for (const char* domain : {"acoustic", "mechanical", "electromagnetic", "cross-domain", "optimization", "experimental", "automation"})
        EXPECT_TRUE(domains.contains(domain)) << domain;
    EXPECT_NE(library.find("demo-g-experimental-correlation"), nullptr);
    EXPECT_EQ(library.find("demo-g-experimental-correlation")->profile.status, "partial");
    EXPECT_FALSE(library.find("demo-g-experimental-correlation")->profile.remaining.empty());
}

TEST(Demo, BrokenSequencesAndProfilesAreRefusedWithTheReason)
{
    nlohmann::json seq = {{"format", kSequenceFormat}, {"version", 1}, {"id", "s"}, {"steps", {{{"id", "a"}, {"action", "teleport"}}}}};
    auto r = sequenceFromJson(seq);
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.message().find("unknown action 'teleport'"), std::string::npos);
    seq["steps"] = {{{"id", "a"}, {"action", "run"}}};
    EXPECT_NE(sequenceFromJson(seq).message().find("needs the parameter 'what'"), std::string::npos);
    seq["steps"] = {{{"id", "a"}, {"action", "pause"}}, {{"id", "a"}, {"action", "pause"}}};
    EXPECT_NE(sequenceFromJson(seq).message().find("used twice"), std::string::npos);
    seq["steps"] = {{{"id", "a"}, {"action", "capture"}, {"params", {{"name", "../escape.png"}}}}};
    EXPECT_NE(sequenceFromJson(seq).message().find("file name ending in .png"), std::string::npos);
    seq["steps"] = {{{"id", "a"}, {"action", "pause"}, {"timeoutSeconds", 0}}};
    EXPECT_NE(sequenceFromJson(seq).message().find("timeout must be positive"), std::string::npos);
    seq["format"] = "something-else";
    EXPECT_FALSE(sequenceFromJson(seq).ok());
    nlohmann::json profile = {{"format", kProfileFormat}, {"version", 1}, {"id", "p"}, {"name", "P"}, {"status", "partial"}, {"sequence", "x.json"},
                              {"story", {{"problem", "a"}, {"calculate", "b"}, {"assumptions", "c"}}}};
    EXPECT_NE(profileFromJson(profile).message().find("says what remains"), std::string::npos);
    profile["status"] = "available";
    profile["story"].erase("assumptions");
    EXPECT_NE(profileFromJson(profile).message().find("assumptions"), std::string::npos);
}

TEST(Demo, RunManifestsCarryWhatARecordingNeeds)
{
    DemoRun run;
    run.profileId = "demo-b-acoustic-focusing";
    run.sequenceId = "demo-b-acoustic-focusing";
    run.sequenceVersion = "1";
    run.applicationVersion = resonant::kApplicationVersion;
    run.projectFile = "examples/acoustics/b-linear-array.resonant";
    run.projectSha256 = sha256OfFile(kSource / run.projectFile);
    run.status = "completed";
    run.screenshots = {"focus.png"};
    run.notes = {"open: say what the array is"};
    StepRun s;
    s.id = "open";
    s.action = "open-project";
    run.steps.push_back(s);
    const nlohmann::json j = toJson(run);
    EXPECT_EQ(j["format"], kRunFormat);
    for (const char* key : {"profile", "sequenceVersion", "applicationVersion", "project", "simulation", "screenshots", "notes", "status", "startedUtc",
                            "finishedUtc", "steps"})
        EXPECT_TRUE(j.contains(key)) << key;
    EXPECT_EQ(j["project"]["sha256"].get<std::string>().size(), 64u);
    EXPECT_EQ(j["steps"][0]["outcome"], "done");
}

TEST(Demo, Sha256MatchesTheStandardTestVectors)
{
    const auto file = std::filesystem::temp_directory_path() / "resonant-sha-test";
    std::ofstream(file, std::ios::binary) << "abc";
    EXPECT_EQ(sha256OfFile(file), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    std::ofstream(file, std::ios::binary | std::ios::trunc) << "";
    EXPECT_EQ(sha256OfFile(file), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    std::ofstream(file, std::ios::binary | std::ios::trunc) << std::string(1000, 'a');
    EXPECT_EQ(sha256OfFile(file), "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
    EXPECT_EQ(sha256OfFile(file.string() + "-missing"), "");
}

TEST(Demo, CaptionsStateTheirProvenanceAndExportsStayInTheRunFolder)
{
    const auto seq = [](nlohmann::json step) {
        return sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "t"}, {"steps", nlohmann::json::array({step})}});
    };
    EXPECT_TRUE(seq({{"id", "a"}, {"action", "pause"}, {"caption", {{"text", "computed now"}, {"provenance", "computed"}}}}));
    EXPECT_FALSE(seq({{"id", "a"}, {"action", "pause"}, {"caption", "no provenance"}}));
    EXPECT_FALSE(seq({{"id", "a"}, {"action", "pause"}, {"caption", {{"text", "x"}, {"provenance", "measured-ish"}}}}));
    EXPECT_TRUE(seq({{"id", "e"}, {"action", "export"}, {"params", {{"method", "SceneService/GetSceneSnapshot"}, {"file", "scene.json"}}}}));
    EXPECT_FALSE(seq({{"id", "e"}, {"action", "export"}, {"params", {{"method", "SceneService/GetSceneSnapshot"}, {"file", "../escape.json"}}}}));
    EXPECT_FALSE(seq({{"id", "e"}, {"action", "export"}, {"params", {{"file", "x.json"}}}}));
    // The manifest says what the run folder is: application output only.
    DemoRun run;
    run.exports.push_back({"e", "scene.json", "/resonant.v1.SceneService/GetSceneSnapshot", "abc", 3});
    run.frames = {{"fps", 10.0}, {"count", 4}};
    const auto j = toJson(run);
    EXPECT_EQ(j["exports"][0]["file"], "scene.json");
    EXPECT_EQ(j["frames"]["count"], 4);
    EXPECT_NE(j["applicationOutput"].get<std::string>().find("application"), std::string::npos);
}


// --- The demonstration definition (REQ-CHAT-20261128-034, RES-DEMO-022) -----------------------

namespace {
nlohmann::json minimalProfile()
{
    return {{"format", kProfileFormat}, {"version", 1}, {"id", "demo-x"}, {"name", "X"}, {"status", "available"},
            {"sequence", "demos/sequences/x.json"},
            {"story", {{"problem", "p"}, {"calculate", "c"}, {"assumptions", "a"}}}};
}
nlohmann::json sequenceWith(const nlohmann::json& steps)
{
    return {{"format", kSequenceFormat}, {"version", 1}, {"id", "x"}, {"steps", steps}};
}
std::string refusal(const nlohmann::json& profile)
{
    auto p = profileFromJson(profile);
    return p.ok() ? std::string() : p.message();
}
std::string sequenceRefusal(const nlohmann::json& steps)
{
    auto s = sequenceFromJson(sequenceWith(steps));
    return s.ok() ? std::string() : s.message();
}
}  // namespace

TEST(DemoDefinition, AProfileDescribesItsObjectivesConfigurationAndChecksAndKeepsThemThroughJson)
{
    nlohmann::json j = minimalProfile();
    j["objective"] = "show how the focus of an array follows its phases";
    j["learningObjectives"] = {"what a focal gain is", "how steering changes it"};
    j["capabilities"] = {"acoustics.field", "acoustics.focus"};
    j["simulation"] = {{"frequencyHz", 40000}, {"model", "free field"}};
    j["geometry"] = {"array", "focus marker"};
    j["materials"] = {"air"};
    j["timing"] = {{"budgetSeconds", 120}};
    j["verification"] = {{{"id", "gain"}, {"step", "focus"}, {"pointer", "/gain"}, {"min", 1.0}, {"unit", "1"}, {"description", "the focus gains"}}};
    j["export"] = {{"recordingProfile", "standard"}, {"package", true}};
    j["camera"] = {{"preset", "frame-all"}, {"yaw", -90}, {"pitch", 10}};
    j["visualization"] = {{"acoustics", "decibels"}};
    auto p = profileFromJson(j);
    ASSERT_TRUE(p.ok()) << p.message();
    const DemoProfile& profile = p.value();
    EXPECT_EQ(profile.objective, "show how the focus of an array follows its phases");
    EXPECT_EQ(profile.learningObjectives.size(), 2u);
    EXPECT_EQ(profile.capabilities, (std::vector<std::string>{"acoustics.field", "acoustics.focus"}));
    EXPECT_EQ(profile.simulation.value("frequencyHz", 0), 40000);
    EXPECT_EQ(profile.geometry.size(), 2u);
    EXPECT_DOUBLE_EQ(profile.budgetSeconds, 120.0);
    ASSERT_EQ(profile.verification.size(), 1u);
    EXPECT_EQ(profile.verification[0].step, "focus");
    ASSERT_TRUE(profile.verification[0].min.has_value());
    EXPECT_FALSE(profile.verification[0].max.has_value());
    EXPECT_EQ(profile.exportConfig.recordingProfile, "standard");
    EXPECT_TRUE(profile.exportConfig.package);
    EXPECT_EQ(toJson(profileFromJson(toJson(profile)).take()), toJson(profile));
    // A profile written before the definition existed is still read, with an empty definition.
    auto old = profileFromJson(minimalProfile());
    ASSERT_TRUE(old.ok());
    EXPECT_TRUE(old.value().capabilities.empty());
    EXPECT_FALSE(toJson(old.value()).contains("verification"));
}

TEST(DemoDefinition, AWrongDefinitionIsRefusedWithTheReason)
{
    const auto with = [](const char* key, const nlohmann::json& value) {
        nlohmann::json j = minimalProfile();
        j[key] = value;
        return refusal(j);
    };
    EXPECT_NE(with("capabilities", {"teleportation"}).find("unknown physics capability 'teleportation'"), std::string::npos);
    EXPECT_NE(with("timing", {{"budgetSeconds", -1}}).find("time budget"), std::string::npos);
    EXPECT_NE(with("geometry", {""}).find("empty entry"), std::string::npos);
    EXPECT_NE(with("camera", {{"preset", "underneath"}}).find("unknown camera preset 'underneath'"), std::string::npos);
    EXPECT_NE(with("camera", {{"roll", 3}}).find("unknown camera parameter 'roll'"), std::string::npos);
    EXPECT_NE(with("visualization", {{"wave", "cinematic"}}).find("unknown visualization domain 'wave'"), std::string::npos);
    EXPECT_NE(with("visualization", {{"acoustics", "loudness"}}).find("unknown acoustics quantity 'loudness'"), std::string::npos);
    EXPECT_NE(with("export", {{"recordingProfile", "cinema"}}).find("unknown recording profile 'cinema'"), std::string::npos);
    EXPECT_NE(with("export", "standard").find("export is {recordingProfile, package}"), std::string::npos);
    EXPECT_NE(with("timing", {{"budgetSeconds", "two minutes"}}).find("timing is {budgetSeconds}"), std::string::npos);
    // Verification criteria: one source, a JSON pointer, a range, unique ids.
    EXPECT_NE(with("verification", {{{"id", "a"}, {"pointer", "/x"}, {"min", 0}}}).find("step or file"), std::string::npos);
    EXPECT_NE(with("verification", {{{"id", "a"}, {"step", "s"}, {"file", "f.json"}, {"pointer", "/x"}, {"min", 0}}}).find("step or file"),
              std::string::npos);
    EXPECT_NE(with("verification", {{{"id", "a"}, {"step", "s"}, {"pointer", "x"}, {"min", 0}}}).find("JSON pointer"), std::string::npos);
    EXPECT_NE(with("verification", {{{"id", "a"}, {"step", "s"}, {"pointer", "/x"}}}).find("checks a range"), std::string::npos);
    EXPECT_NE(with("verification", {{{"id", "a"}, {"step", "s"}, {"pointer", "/x"}, {"min", 2}, {"max", 1}}}).find("min is not above max"),
              std::string::npos);
    EXPECT_NE(with("verification", {{{"id", "a"}, {"file", "../x.json"}, {"pointer", "/x"}, {"min", 0}}}).find("plain name"), std::string::npos);
    EXPECT_NE(with("verification", {{{"id", "a"}, {"step", "s"}, {"pointer", "/x"}, {"min", 0}}, {{"id", "a"}, {"step", "s"}, {"pointer", "/y"}, {"max", 1}}})
                  .find("used twice"),
              std::string::npos);
    // The engine's step parameters are checked before a run too.
    EXPECT_NE(sequenceRefusal({{{"id", "c"}, {"action", "camera"}, {"params", {{"preset", "sideways"}}}}}).find("unknown camera preset"),
              std::string::npos);
    EXPECT_NE(sequenceRefusal({{{"id", "v"}, {"action", "visualization"}, {"params", {{"domain", "acoustics"}, {"slices", 3}}}}})
                  .find("unknown visualization parameter 'slices'"),
              std::string::npos);
}

TEST(DemoDefinition, AProfileMatchesItsSequenceCapabilitiesStepsAndExports)
{
    auto seq = sequenceFromJson(sequenceWith({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "p.resonant"}}}},
                                              {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}}}},
                                              {{"id", "save"}, {"action", "export"}, {"params", {{"method", "acoustics.results"}, {"file", "field.json"}}}}}));
    ASSERT_TRUE(seq.ok()) << seq.message();
    DemoProfile p = profileFromJson(minimalProfile()).take();
    EXPECT_TRUE(checkDefinition(p, seq.value()).ok()) << "no capabilities declared: nothing to match";
    p.capabilities = {"mechanics.modal"};
    resonant::Status st = checkDefinition(p, seq.value());
    ASSERT_FALSE(st.ok());
    EXPECT_NE(st.message().find("uses 'acoustics.field'"), std::string::npos);
    p.capabilities = {"acoustics.field"};
    EXPECT_TRUE(checkDefinition(p, seq.value()).ok());
    VerificationCriterion c;
    c.id = "peak";
    c.step = "missing";
    c.pointer = "/peak";
    c.max = 1.0;
    p.verification = {c};
    st = checkDefinition(p, seq.value());
    ASSERT_FALSE(st.ok());
    EXPECT_NE(st.message().find("does not have"), std::string::npos);
    p.verification[0].step.clear();
    p.verification[0].file = "other.json";
    st = checkDefinition(p, seq.value());
    ASSERT_FALSE(st.ok());
    EXPECT_NE(st.message().find("no export step"), std::string::npos);
    p.verification[0].file = "field.json";
    EXPECT_TRUE(checkDefinition(p, seq.value()).ok());
}

TEST(DemoDefinition, ACriterionChecksTheComputedNumberAndSaysWhy)
{
    const nlohmann::json result = {{"modes", {{{"frequency", 412.5}}, {{"frequency", 1290.0}}}}, {"name", "plate"}};
    VerificationCriterion c;
    c.id = "first-mode";
    c.step = "modal";
    c.pointer = "/modes/0/frequency";
    c.unit = "Hz";
    c.min = 400.0;
    c.max = 425.0;
    VerificationResult r = evaluateCriterion(c, result);
    EXPECT_TRUE(r.passed) << r.message;
    ASSERT_TRUE(r.value.has_value());
    EXPECT_DOUBLE_EQ(*r.value, 412.5);
    c.max = 410.0;
    r = evaluateCriterion(c, result);
    EXPECT_FALSE(r.passed);
    EXPECT_NE(r.message.find("outside [400, 410] Hz"), std::string::npos) << r.message;
    c.pointer = "/modes/5/frequency";
    r = evaluateCriterion(c, result);
    EXPECT_FALSE(r.passed);
    EXPECT_NE(r.message.find("no value at /modes/5/frequency"), std::string::npos);
    c.pointer = "/name";
    r = evaluateCriterion(c, result);
    EXPECT_FALSE(r.passed);
    EXPECT_NE(r.message.find("holds no number"), std::string::npos);
    EXPECT_EQ(toJson(r).value("passed", true), false);
}

TEST(DemoDefinition, MarkersWaitsAndVerificationStepsAreCheckedBeforeARun)
{
    EXPECT_NE(sequenceRefusal({{{"id", "m"}, {"action", "marker"}, {"params", nlohmann::json::object()}}}).find("a marker needs a name"),
              std::string::npos);
    EXPECT_NE(sequenceRefusal({{{"id", "w"}, {"action", "wait"}, {"params", {{"until", "tomorrow"}}}}}).find("until 'idle'"), std::string::npos);
    EXPECT_NE(sequenceRefusal({{{"id", "v"}, {"action", "verify"}, {"params", {{"step", "later"}, {"pointer", "/x"}, {"min", 0}}}},
                               {{"id", "later"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}}}}})
                  .find("result of an earlier step"),
              std::string::npos);
    EXPECT_TRUE(sequenceRefusal({{{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}}}},
                                 {{"id", "m"}, {"action", "marker"}, {"params", {{"name", "field shown"}}}},
                                 {{"id", "w"}, {"action", "wait"}, {"params", {{"until", "idle"}}}},
                                 {{"id", "v"}, {"action", "verify"}, {"params", {{"step", "field"}, {"pointer", "/results"}, {"min", 1}}}}})
                    .empty());
}

TEST(DemoDefinition, DemonstrationDDescribesEveryPartOfItsDefinitionAndChecksItsFirstModeAgainstTheory)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    const LoadedDemo* d = library.find("demo-d-mechanical-resonance");
    ASSERT_NE(d, nullptr);
    const DemoProfile& p = d->profile;
    // Identity, description, objectives, physics, configuration, geometry, materials, view, steps,
    // notes, timing, expected observations, numerical checks and export (REQ-CHAT-20261128-034).
    EXPECT_FALSE(p.id.empty() || p.name.empty() || p.description.empty() || p.objective.empty());
    EXPECT_GE(p.learningObjectives.size(), 2u);
    EXPECT_EQ(p.capabilities, (std::vector<std::string>{"mechanics.modal", "mechanics.harmonic"}));
    EXPECT_FALSE(p.simulation.empty());
    EXPECT_FALSE(p.geometry.empty() || p.materials.empty() || p.expected.empty() || p.notes.empty());
    EXPECT_FALSE(p.camera.empty());
    EXPECT_FALSE(d->sequence.steps.empty());
    EXPECT_GT(p.budgetSeconds, 0.0);
    EXPECT_EQ(p.exportConfig.recordingProfile, "standard");
    EXPECT_TRUE(checkDefinition(p, d->sequence).ok());
    // The criterion's range is the Euler-Bernoulli cantilever's first bending frequency +-3 %,
    // computed here independently of the profile: f1 = (beta1 L)^2 / (2 pi L^2) sqrt(E I / (rho A)).
    ASSERT_EQ(p.verification.size(), 1u);
    const VerificationCriterion& c = p.verification[0];
    const double L = 0.5, b = 0.03, h = 0.005, E = 69e9, rho = 2700.0, beta1L = 1.875104068711961;
    const double f1 = beta1L * beta1L / (2.0 * 3.14159265358979323846 * L * L) * std::sqrt(E * (b * h * h * h / 12.0) / (rho * b * h));
    EXPECT_NEAR(f1, 16.33, 0.01);
    ASSERT_TRUE(c.min && c.max);
    EXPECT_NEAR(*c.min, 0.97 * f1, 0.01);
    EXPECT_NEAR(*c.max, 1.03 * f1, 0.01);
    EXPECT_EQ(c.step, "modal");
    EXPECT_EQ(c.unit, "Hz");
    EXPECT_TRUE(evaluateCriterion(c, {{"frequenciesHz", {f1, 98.0}}}).passed);
    EXPECT_FALSE(evaluateCriterion(c, {{"frequenciesHz", {2.0 * f1}}}).passed) << "the second bending mode is no first mode";
}
