// Demonstration authoring and validation (RES-DEMO-028, REQ-CHAT-20261128-044): the authoring
// workspace's changes (steps from their action's template, duplicated, removed, their content
// replaced and renamed with what reads them, presenter notes, camera keyframes, visualization states,
// the profile's metadata, configuration and recording defaults, a new demonstration), each checked
// like a file; and a demonstration checked before it runs - physics engines, datasets, geometry,
// visualization, step dependencies, camera, recording, output - with every bundled demonstration
// ready. No window, no clock.
#include "demo/Demo.h"
#include "demo/DemoAuthoring.h"
#include "demo/DemoValidation.h"
#include "demo/Recording.h"
#include "project/ProjectSerializer.h"
#include "scene/Scene.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>

#include <unistd.h>

using namespace resonant;
using namespace resonant::demo;
using json = nlohmann::json;

namespace {

const std::filesystem::path kSource = RESONANT_SOURCE_DIR;
const char* kBeam = "examples/mechanics/a-vibrating-beam.resonant";

DemoSequence sequenceOf(const json& steps)
{
    auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "talk"}, {"name", "A talk"}, {"steps", steps}});
    EXPECT_TRUE(s.ok()) << s.message();
    return s.ok() ? s.take() : DemoSequence{};
}

DemoSequence beamTalk()
{
    return sequenceOf(json::array({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                                   {{"id", "modal"}, {"action", "run"}, {"params", {{"what", "mechanics.modal"}, {"structure", "ex-me-beam"}}}},
                                   {{"id", "mode"}, {"action", "show"}, {"params", {{"panel", "mechanics"}}},
                                    {"annotations", {{{"kind", "value"}, {"text", "f1"}, {"value", {{"step", "modal"}, {"pointer", "/frequenciesHz/0"}}}, {"unit", "Hz"}}}}},
                                   {{"id", "check"}, {"action", "verify"}, {"params", {{"step", "modal"}, {"pointer", "/frequenciesHz/0"}, {"min", 10.0}, {"max", 20.0}}}}}));
}

std::vector<std::string> ids(const DemoSequence& s)
{
    std::vector<std::string> out;
    for (const DemoStep& d : s.steps)
        out.push_back(d.id);
    return out;
}

// What this test machine's core can say about itself: every engine, the projects under the sources.
ValidationEnvironment environment(const std::filesystem::path& output)
{
    ValidationEnvironment env;
    env.resources = kSource;
    env.engines = physicsEngines();
    env.projectObjects = [](const std::string& path, std::string& why) -> std::optional<std::vector<std::string>> {
        auto loaded = loadProjectFile(kSource / path);
        if (!loaded) {
            why = loaded.message();
            return std::nullopt;
        }
        std::vector<std::string> out;
        loaded.value().project->scene.forEach([&out](const SceneObject& o) {
            out.push_back(o.state.name);
            out.push_back(o.id().str());
        });
        return out;
    };
    std::ifstream in(kSource / "demos/cameras/bookmarks.json");
    auto bookmarks = bookmarkLibraryFromJson(json::parse(in));
    EXPECT_TRUE(bookmarks.ok()) << bookmarks.message();
    if (bookmarks)
        env.bookmarks = bookmarks.take();
    env.output = output;
    return env;
}

bool has(const ValidationReport& r, const std::string& category, const std::string& severity, const std::string& words)
{
    return std::any_of(r.issues.begin(), r.issues.end(), [&](const ValidationIssue& i) {
        return i.category == category && i.severity == severity && i.message.find(words) != std::string::npos;
    });
}

std::string listed(const ValidationReport& r)
{
    std::string out;
    for (const ValidationIssue& i : r.issues)
        out += i.severity + " " + i.text() + "\n";
    return out;
}

}  // namespace

// Steps: a template of every action fits a sequence; inserted, duplicated, removed and replaced only
// while the sequence stays valid; a renamed step takes what reads it along.
TEST(DemoAuthoring, StepsAreAddedDuplicatedRemovedAndRewrittenOnlyWhileTheSequenceStaysValid)
{
    const DemoSequence talk = beamTalk();
    for (const std::string& action : stepActions()) {
        const DemoStep step = stepTemplate(action, talk);
        EXPECT_EQ(step.id, action + "-1");
        auto added = insertStep(talk, static_cast<int>(talk.steps.size()), step);
        EXPECT_TRUE(added.ok()) << action << ": " << added.message();
        // The step reads back from its own JSON as it was.
        auto again = stepFromJson(stepToJson(step));
        ASSERT_TRUE(again.ok()) << again.message();
        EXPECT_EQ(stepToJson(again.value()), stepToJson(step));
    }
    // A second step of an action gets the next number; a place outside the sequence and a used id are refused.
    auto one = insertStep(talk, 1, stepTemplate("marker", talk));
    ASSERT_TRUE(one.ok());
    EXPECT_EQ(stepTemplate("marker", one.value()).id, "marker-2");
    EXPECT_EQ(ids(one.value())[1], "marker-1");
    EXPECT_FALSE(insertStep(talk, 9, stepTemplate("marker", talk)).ok());
    DemoStep twice = stepTemplate("marker", talk);
    twice.id = "open";
    EXPECT_NE(insertStep(talk, 1, twice).message().find("already has a step 'open'"), std::string::npos);
    // A verification inserted before the step it reads is refused with the reason.
    DemoStep early = stepTemplate("verify", talk);
    early.params["step"] = "modal";
    EXPECT_NE(insertStep(talk, 1, early).message().find("earlier step"), std::string::npos) << insertStep(talk, 1, early).message();

    // Removing the calculation that a number and a check read is refused; the check itself can go.
    auto removed = removeStep(talk, "modal");
    EXPECT_FALSE(removed.ok());
    EXPECT_NE(removed.message().find("cannot be removed"), std::string::npos) << removed.message();
    auto lighter = removeStep(talk, "check");
    ASSERT_TRUE(lighter.ok()) << lighter.message();
    EXPECT_EQ(ids(lighter.value()), (std::vector<std::string>{"open", "modal", "mode"}));
    EXPECT_FALSE(removeStep(sequenceOf(json::array({{{"id", "only"}, {"action", "marker"}, {"params", {{"name", "m"}}}}})), "only").ok());

    // Duplicates follow their original, with new ids (and their own screenshot or export file).
    auto copied = duplicateStep(talk, "mode");
    ASSERT_TRUE(copied.ok()) << copied.message();
    EXPECT_EQ(ids(copied.value()), (std::vector<std::string>{"open", "modal", "mode", "mode-1", "check"}));
    DemoSequence shots = sequenceOf(json::array({{{"id", "shot-2"}, {"action", "capture"}, {"params", {{"name", "a.png"}}}}}));
    auto shot = duplicateStep(shots, "shot-2");
    ASSERT_TRUE(shot.ok()) << shot.message();
    EXPECT_EQ(shot.value().steps[1].id, "shot-1");
    EXPECT_EQ(shot.value().steps[1].params["name"], "shot-1.png");

    // The content replaced: a renamed calculation renames the number shown and the check that read it.
    DemoStep modal = talk.steps[1];
    modal.id = "modes";
    modal.description = "The beam's natural frequencies";
    modal.caption = "Modes calculated in this run";
    modal.provenance = "computed";
    auto renamed = replaceStep(talk, "modal", modal);
    ASSERT_TRUE(renamed.ok()) << renamed.message();
    EXPECT_EQ(renamed.value().steps[1].id, "modes");
    EXPECT_EQ(renamed.value().steps[2].annotations[0].value["step"], "modes");
    EXPECT_EQ(renamed.value().steps[3].params["step"], "modes");
    // A caption without its provenance, a used id, an unknown action: refused with the reason.
    modal.provenance.clear();
    EXPECT_NE(replaceStep(talk, "modal", modal).message().find("provenance"), std::string::npos);
    modal.provenance = "computed";
    modal.id = "open";
    EXPECT_FALSE(replaceStep(talk, "modal", modal).ok());
    EXPECT_FALSE(stepFromJson({{"id", "x"}, {"action", "teleport"}}).ok());

    // Parameters replaced (a visualization state) are checked like the step's own.
    auto shown = setStepParams(talk, "mode", {{"panel", "mechanics"}, {"tab", "modes"}});
    ASSERT_TRUE(shown.ok()) << shown.message();
    EXPECT_EQ(shown.value().steps[2].params["tab"], "modes");
    EXPECT_FALSE(setStepParams(talk, "open", json::object()).ok());  // a project step needs its path
}

// Presenter notes, camera keyframes from a camera as it is, and the workspace's layers as a state.
TEST(DemoAuthoring, NotesCameraKeysAndVisualizationStatesAreWrittenIntoTheSequence)
{
    DemoSequence talk = beamTalk();
    StepNotes parts;
    parts.talkingPoints = {"the first mode bends the beam once", "  "};
    parts.explanation = "Euler-Bernoulli: f1 = 0.56 sqrt(EI / (m L^4))";
    parts.keyResults = {"16.3 Hz"};
    parts.warnings = {"the clamp is ideal"};
    parts.narrationSeconds = 12.0;
    auto noted = setStepNotes(talk, "mode", "Point at the tip.", parts);
    ASSERT_TRUE(noted.ok()) << noted.message();
    const DemoStep& mode = noted.value().steps[2];
    EXPECT_EQ(mode.notes, "Point at the tip.");
    EXPECT_EQ(mode.notesParts.talkingPoints, std::vector<std::string>{"the first mode bends the beam once"});  // the blank line is dropped
    EXPECT_EQ(notesText(mode).find("Point at the tip."), 0u);
    parts.narrationSeconds = 900.0;
    EXPECT_FALSE(setStepNotes(talk, "mode", "", parts).ok());

    // A camera step becomes a keyframe track: keys from the camera, sorted by time, checked.
    DemoStep camera = stepTemplate("camera", talk);
    camera.params["safety"] = {{"mode", "check"}};
    auto withCamera = insertStep(talk, 1, camera);
    ASSERT_TRUE(withCamera.ok()) << withCamera.message();
    CameraState c;
    c.target = Vec3(0.25, 0.0, 0.0);
    c.yaw = -0.5;
    c.pitch = 0.3;
    c.distance = 1.2;
    const json late = cameraKey(4.0, c);
    c.yaw = 0.25;
    const json early = cameraKey(2.0, c);
    EXPECT_NEAR(early["yaw"].get<double>(), 0.25 * 180.0 / 3.14159265358979323846, 1e-3);
    EXPECT_EQ(early["target"], json::array({0.25, 0.0, 0.0}));
    auto keyed = setCameraKeys(withCamera.value(), camera.id, {late, early});
    ASSERT_TRUE(keyed.ok()) << keyed.message();
    const DemoStep& track = keyed.value().steps[1];
    EXPECT_EQ(track.params["op"], "keyframes");
    EXPECT_FALSE(track.params.contains("bookmark"));          // the pose of the move it was is gone
    EXPECT_EQ(track.params["safety"]["mode"], "check");       // its safety rules are kept
    const auto keys = cameraKeys(track);
    ASSERT_EQ(keys.size(), 2u);
    EXPECT_DOUBLE_EQ(keys[0]["time"].get<double>(), 2.0);
    EXPECT_DOUBLE_EQ(keys[1]["time"].get<double>(), 4.0);
    // Two keys at one time, a key without a time, keys for a step that is not a camera: refused.
    EXPECT_NE(setCameraKeys(withCamera.value(), camera.id, {early, early}).message().find("in order of time"), std::string::npos);
    EXPECT_FALSE(setCameraKeys(withCamera.value(), camera.id, {json{{"yaw", 10}}}).ok());
    EXPECT_FALSE(setCameraKeys(withCamera.value(), "mode", {early}).ok());
    EXPECT_TRUE(cameraKeys(talk.steps[2]).empty());

    // The workspace's layers as one state: an ensemble that replaces the stack (two layers or more), or a
    // clear and an add (one layer); each is a valid layers step.
    const json field = {{"id", "field"}, {"name", "field"}, {"technique", "color-map"}, {"dataset", "wave/field"}};
    json lines = field;
    lines["id"] = lines["name"] = "lines";
    lines["technique"] = "contours";
    const auto several = visualizationState(json::array({field, lines}));
    ASSERT_EQ(several.size(), 1u);
    EXPECT_EQ(several[0]["op"], "ensemble");
    EXPECT_TRUE(several[0]["replace"].get<bool>());
    EXPECT_EQ(several[0]["layers"].size(), 2u);
    const auto one = visualizationState(json::array({field}));
    ASSERT_EQ(one.size(), 2u);
    EXPECT_EQ(one[0]["op"], "clear");
    EXPECT_EQ(one[1]["layer"]["id"], "field");
    EXPECT_TRUE(visualizationState(json::array()).empty());
    DemoSequence shown = talk;
    for (const json& params : several) {
        DemoStep layers = stepTemplate("layers", shown);
        layers.params = params;
        auto added = insertStep(shown, static_cast<int>(shown.steps.size()), layers);
        ASSERT_TRUE(added.ok()) << added.message();
        shown = added.take();
    }
}

// The profile: metadata, initial configuration and recording defaults merged in and checked; a new
// demonstration that is valid from the start.
TEST(DemoAuthoring, TheProfileIsEditedAndANewDemonstrationStartsValid)
{
    auto draft = newDemonstration("my-beam", "My beam");
    ASSERT_TRUE(draft.ok()) << draft.message();
    DemoDraft d = draft.take();
    EXPECT_EQ(d.profile.sequence, "demos/sequences/my-beam.json");
    EXPECT_TRUE(d.sequence.validate().ok());
    EXPECT_FALSE(newDemonstration("My Beam", "x").ok());
    EXPECT_FALSE(newDemonstration("beam", "").ok());

    auto edited = editProfile(d.profile, {{"name", "The vibrating beam"},
                                          {"objective", "Show the first bending mode"},
                                          {"learningObjectives", {"a mode is a shape and a frequency"}},
                                          {"project", kBeam},
                                          {"camera", {{"preset", "iso"}}},
                                          {"visualization", {{"mechanics", "displacement"}}},
                                          {"capabilities", {"mechanics.modal"}},
                                          {"timing", {{"budgetSeconds", 120}}},
                                          {"export", {{"recordingProfile", "standard"}, {"package", true}}},
                                          {"story", {{"meaning", "the beam's first mode"}}}});
    ASSERT_TRUE(edited.ok()) << edited.message();
    const DemoProfile& p = edited.value();
    EXPECT_EQ(p.name, "The vibrating beam");
    EXPECT_EQ(p.objective, "Show the first bending mode");
    EXPECT_EQ(p.camera["preset"], "iso");
    EXPECT_DOUBLE_EQ(p.budgetSeconds, 120.0);
    EXPECT_EQ(p.exportConfig.recordingProfile, "standard");
    EXPECT_TRUE(p.exportConfig.package);
    EXPECT_EQ(p.story.meaning, "the beam's first mode");
    EXPECT_FALSE(p.story.problem.empty());  // the rest of the story is kept
    // Removing a field, and refusals with the reason.
    auto plain = editProfile(p, {{"export", nullptr}, {"objective", nullptr}});
    ASSERT_TRUE(plain.ok()) << plain.message();
    EXPECT_TRUE(plain.value().exportConfig.empty());
    EXPECT_TRUE(plain.value().objective.empty());
    EXPECT_NE(editProfile(p, {{"capabilities", {"teleportation"}}}).message().find("unknown physics capability"), std::string::npos);
    EXPECT_NE(editProfile(p, {{"export", {{"recordingProfile", "cinema-70mm"}}}}).message().find("unknown recording profile"), std::string::npos);
    EXPECT_NE(editProfile(p, {{"camera", {{"preset", "sideways"}}}}).message().find("initial camera"), std::string::npos);
    EXPECT_FALSE(editProfile(p, {{"id", "another"}}).ok());
    EXPECT_FALSE(editProfile(p, {{"status", "finished"}}).ok());
}

// Every part of the check finds what it is for, names the step and says what is missing.
TEST(DemoValidation, EveryPartFindsWhatIsMissingAndNamesIt)
{
    const std::filesystem::path out = std::filesystem::temp_directory_path() / "resonant-validation-test";
    std::filesystem::create_directories(out);
    ValidationEnvironment env = environment(out);
    // A demonstration with nothing wrong is ready, and every part checked something.
    auto clean = validateDemonstration(beamTalk(), nullptr, env);
    EXPECT_TRUE(clean.ok()) << listed(clean);
    EXPECT_EQ(clean.issues.size(), 0u) << listed(clean);
    EXPECT_EQ(clean.summary().rfind("Ready: ", 0), 0u) << clean.summary();
    EXPECT_EQ(clean.checked.size(), validationCategories().size());
    for (const char* part : {"physics", "geometry", "dependencies", "output"})
        EXPECT_GT(std::find_if(clean.checked.begin(), clean.checked.end(), [&](const auto& c) { return c.first == part; })->second, 0) << part;

    // physics: an engine this installation lacks, Python that cannot run, an unknown calculation, a workflow it lacks.
    ValidationEnvironment bare = env;
    bare.engines.erase(std::remove(bare.engines.begin(), bare.engines.end(), "mechanics"), bare.engines.end());
    bare.engines.erase(std::remove(bare.engines.begin(), bare.engines.end(), "python"), bare.engines.end());
    bare.pythonProblem = "no Python interpreter was found";
    const DemoSequence physics = sequenceOf(json::array({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                                                         {{"id", "modal"}, {"action", "run"}, {"params", {{"what", "mechanics.modal"}}}},
                                                         {{"id", "fit"}, {"action", "python"}, {"params", {{"code", "print(1)"}}}},
                                                         {{"id", "warp"}, {"action", "run"}, {"params", {{"what", "warp.drive"}}}},
                                                         {{"id", "flow"}, {"action", "workflow"}, {"params", {{"id", "no-such-workflow"}}}}}));
    auto r = validateDemonstration(physics, nullptr, bare);
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(has(r, "physics", "error", "the mechanics engine, which this installation does not provide")) << listed(r);
    EXPECT_TRUE(has(r, "physics", "error", "Python, which this installation cannot run (no Python interpreter was found)")) << listed(r);
    EXPECT_TRUE(has(r, "physics", "error", "unknown calculation 'warp.drive'")) << listed(r);
    EXPECT_TRUE(has(r, "physics", "error", "the workflow 'no-such-workflow'")) << listed(r);
    EXPECT_EQ(r.in("physics").front()->step, "modal");
    DemoProfile profile;
    profile.id = "needs";
    profile.capabilities = {"mechanics.harmonic"};
    profile.requires_ = {"python", "a-telescope"};
    r = validateDemonstration(beamTalk(), &profile, bare);
    EXPECT_TRUE(has(r, "physics", "error", "declares 'mechanics.harmonic'")) << listed(r);
    EXPECT_TRUE(has(r, "physics", "error", "requires Python")) << listed(r);
    EXPECT_TRUE(has(r, "physics", "warning", "'a-telescope'")) << listed(r);
    EXPECT_EQ(r.demonstration, "needs");

    // datasets: a profile's dataset file and a step's data file that are not there; words cannot be checked.
    profile = DemoProfile{};
    profile.id = "data";
    profile.datasets = {{"examples/experiments/rlc_antenna_and_line.s2p", "", "synthetic"},
                        {"examples/experiments/gone.s2p", "", "measured"},
                        {"", "a notebook of readings", "unstated"}};
    const DemoSequence data = sequenceOf(json::array({{{"id", "import"}, {"action", "experiment-data"},
                                                       {"params", {{"op", "import-touchstone"}, {"experiment", "e"}, {"file", "examples/no-such.s2p"}}}}}));
    r = validateDemonstration(data, &profile, env);
    EXPECT_TRUE(has(r, "datasets", "error", "'examples/experiments/gone.s2p' is missing")) << listed(r);
    EXPECT_TRUE(has(r, "datasets", "error", "'examples/no-such.s2p' is missing")) << listed(r);
    EXPECT_TRUE(has(r, "datasets", "warning", "names no file")) << listed(r);
    EXPECT_FALSE(has(r, "datasets", "error", "rlc_antenna_and_line")) << listed(r);

    // geometry: a project that is not there; objects its scene does not have (an error where the step would
    // fail, a warning where a calculation keeps its own selection or an earlier step may create the object).
    const DemoSequence geometry = sequenceOf(json::array(
        {{{"id", "lost"}, {"action", "open-project"}, {"params", {{"path", "examples/no-such-project.resonant"}}}},
         {{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
         {{"id", "pick"}, {"action", "select"}, {"params", {{"object", "the-tower"}}}},
         {{"id", "modal"}, {"action", "run"}, {"params", {{"what", "mechanics.modal"}, {"structure", "the-tower"}}}},
         {{"id", "label"}, {"action", "show"}, {"params", {{"panel", "mechanics"}}},
          {"annotations", {{{"kind", "label"}, {"text", "x"}, {"anchor", "world"}, {"object", "the-tower"}}}}},
         {{"id", "add"}, {"action", "project-action"}, {"params", {{"id", "scene.add"}, {"params", {{"type", "region"}, {"id", "r"}}}}}},
         {{"id", "pick-new"}, {"action", "select"}, {"params", {{"object", "r"}}}},
         {{"id", "pick-beam"}, {"action", "select"}, {"params", {{"object", "ex-me-beam"}}}}}));
    r = validateDemonstration(geometry, nullptr, env);
    EXPECT_TRUE(has(r, "geometry", "error", "the project 'examples/no-such-project.resonant' is missing")) << listed(r);
    EXPECT_TRUE(has(r, "geometry", "error", "the object to select 'the-tower' is not in the project '" + std::string(kBeam) + "'")) << listed(r);
    EXPECT_TRUE(has(r, "geometry", "warning", "the structure 'the-tower'")) << listed(r);
    EXPECT_TRUE(has(r, "geometry", "error", "an annotation's object 'the-tower'")) << listed(r);
    EXPECT_TRUE(has(r, "geometry", "warning", "'r' is not in the project")) << listed(r);
    EXPECT_TRUE(has(r, "geometry", "warning", "the step 'add' may create it")) << listed(r);
    for (const ValidationIssue* i : r.in("geometry"))
        EXPECT_NE(i->step, "pick-beam") << i->text();

    // visualization: an unknown operation, a layer not added since the last clear, an unknown quantity, a
    // comparison of a state never saved.
    const DemoSequence visual = sequenceOf(json::array(
        {{{"id", "clear"}, {"action", "layers"}, {"params", {{"op", "clear"}}}},
         {{"id", "add"}, {"action", "layers"}, {"params", {{"op", "add"}, {"layer", {{"id", "field"}, {"technique", "color-map"}, {"dataset", "d"}}}}}},
         {{"id", "fade"}, {"action", "layers"}, {"params", {{"op", "animate"}, {"layer", "field"}, {"set", {{"opacity", 0.5}}}, {"seconds", 1}}}},
         {{"id", "ghost"}, {"action", "layers"}, {"params", {{"op", "visible"}, {"layer", "pressure"}, {"visible", false}}}},
         {{"id", "twist"}, {"action", "layers"}, {"params", {{"op", "rotate"}}}},
         {{"id", "save"}, {"action", "layers"}, {"params", {{"op", "save-state"}, {"name", "before"}}}},
         {{"id", "diff"}, {"action", "layers"}, {"params", {{"op", "compare"}, {"from", "before"}, {"to", "after"}, {"mode", "wipe"}, {"seconds", 1}}}}}));
    r = validateDemonstration(visual, nullptr, env);
    EXPECT_TRUE(has(r, "visualization", "error", "the layer 'pressure' is not in the workspace")) << listed(r);
    EXPECT_TRUE(has(r, "visualization", "error", "unknown layers operation 'rotate'")) << listed(r);
    EXPECT_TRUE(has(r, "visualization", "warning", "'after' is not saved earlier")) << listed(r);
    EXPECT_FALSE(has(r, "visualization", "warning", "'before'")) << listed(r);
    EXPECT_FALSE(has(r, "visualization", "error", "'field'")) << listed(r);
    profile = DemoProfile{};
    profile.id = "view";
    profile.visualization = {{"mechanics", "colour"}};
    EXPECT_TRUE(has(validateDemonstration(beamTalk(), &profile, env), "visualization", "error", "initial visualization"));

    // dependencies: a presentation played before it is prepared, a check of a file nothing writes, a computed
    // sound nothing writes, a profile's check of a step the sequence does not have.
    const DemoSequence order = sequenceOf(json::array(
        {{{"id", "play"}, {"action", "bell"}, {"params", {{"op", "play"}, {"seconds", 1}}}},
         {{"id", "check"}, {"action", "verify"}, {"params", {{"file", "report.json"}, {"pointer", "/x"}, {"min", 0}}}},
         {{"id", "ring"}, {"action", "pause"}, {"params", {{"text", "Listen."}}}, {"sounds", {{{"output", "ringing.wav"}, {"label", "the bell, computed in this run"}}}}},
         {{"id", "report"}, {"action", "export"}, {"params", {{"method", "ResultsService/ListResults"}, {"file", "report.json"}}}}}));
    profile = DemoProfile{};
    profile.id = "order";
    VerificationCriterion c;
    c.id = "f1";
    c.step = "modal";
    c.pointer = "/x";
    c.min = 1.0;
    profile.verification = {c};
    r = validateDemonstration(order, &profile, env);
    EXPECT_TRUE(has(r, "dependencies", "error", "needs an earlier 'bell' step with op 'prepare'")) << listed(r);
    EXPECT_TRUE(has(r, "dependencies", "error", "'report.json', which no earlier step writes")) << listed(r);
    EXPECT_TRUE(has(r, "dependencies", "error", "'ringing.wav', which no earlier step writes")) << listed(r);
    EXPECT_TRUE(has(r, "dependencies", "error", "the check 'f1' reads the step 'modal'")) << listed(r);

    // camera: a bookmark nobody has, an object the scene does not have, a broken initial camera.
    const DemoSequence camera = sequenceOf(json::array(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
         {{"id", "look"}, {"action", "camera"}, {"params", {{"op", "bookmark"}, {"bookmark", "balcony"}, {"seconds", 2}}}},
         {{"id", "circle"}, {"action", "camera"},
          {"params", {{"op", "path"}, {"seconds", 4}, {"path", {{"kind", "circular"}, {"relativeTo", "the-tower"}, {"radius", 3}}}}}},
         {{"id", "front"}, {"action", "camera"}, {"params", {{"op", "bookmark"}, {"bookmark", "front"}, {"object", "ex-me-beam"}, {"seconds", 2}}}}}));
    r = validateDemonstration(camera, nullptr, env);
    EXPECT_TRUE(has(r, "camera", "error", "the camera bookmark 'balcony'")) << listed(r);
    EXPECT_TRUE(has(r, "camera", "error", "the camera frames the object 'the-tower'")) << listed(r);
    for (const ValidationIssue* i : r.in("camera"))
        EXPECT_NE(i->step, "front") << i->text();
    // A sequence's own bookmark is known.
    DemoSequence own = camera;
    CameraBookmark balcony;
    balcony.id = "balcony";
    balcony.subject = "scene";
    own.bookmarks.push_back(balcony);
    EXPECT_FALSE(has(validateDemonstration(own, nullptr, env), "camera", "error", "'balcony'"));

    // recording: a video without an encoder, an unknown recording profile, a voice that cannot speak.
    ValidationEnvironment recording = env;
    recording.video = true;
    recording.voice = true;
    recording.package = true;
    recording.frameRate = 30.0;
    recording.recordingProfile = "cinema-70mm";
    const DemoSequence said = sequenceOf(json::array({{{"id", "hello"}, {"action", "marker"}, {"params", {{"name", "m"}}}, {"narration", "Hello."}}}));
    r = validateDemonstration(said, nullptr, recording);
    EXPECT_TRUE(has(r, "recording", "error", "no video encoder (ffmpeg) was found")) << listed(r);
    EXPECT_TRUE(has(r, "recording", "error", "the recording profile 'cinema-70mm' does not exist")) << listed(r);
    EXPECT_TRUE(has(r, "recording", "warning", "1 narrated step(s) have no recorded voice-over")) << listed(r);
    recording.encoderAvailable = recording.synthesizerAvailable = true;
    recording.recordingProfile = "standard";
    EXPECT_TRUE(validateDemonstration(said, nullptr, recording).in("recording").empty()) << listed(validateDemonstration(said, nullptr, recording));

    // output: no folder, a file in its place, files written twice.
    ValidationEnvironment nowhere = env;
    nowhere.output.clear();
    EXPECT_TRUE(has(validateDemonstration(said, nullptr, nowhere), "output", "error", "no output folder"));
    const std::filesystem::path file = out / "a-file";
    std::ofstream(file) << "x";
    nowhere.output = file;
    EXPECT_TRUE(has(validateDemonstration(said, nullptr, nowhere), "output", "error", "is a file, not a folder"));
    nowhere.output = out / "new" / "deeper";  // created when the run starts
    EXPECT_TRUE(validateDemonstration(said, nullptr, nowhere).in("output").empty());
    const DemoSequence twice = sequenceOf(json::array({{{"id", "a"}, {"action", "capture"}, {"params", {{"name", "view.png"}}}},
                                                      {{"id", "b"}, {"action", "capture"}, {"params", {{"name", "view.png"}}}}}));
    EXPECT_TRUE(has(validateDemonstration(twice, nullptr, env), "output", "warning", "captures 'view.png' again"));

    // The report as the manifest keeps it.
    const json j = validateDemonstration(physics, nullptr, bare).toJson();
    EXPECT_FALSE(j["ok"].get<bool>());
    EXPECT_GE(j["errors"].get<int>(), 4);
    EXPECT_EQ(j["issues"][0]["category"], "physics");
    EXPECT_TRUE(j["checked"].contains("output"));
    std::filesystem::remove_all(out);
}

// The output folder is judged by what this user may do there, as the operating system says, not by
// whether any write bit is set (REQ-AUTO-20261207-001): root writes into Fedora's /root (mode 0550),
// which the bits alone refused; and the owner of a folder whose only write bits are its group's and
// others' cannot write there, which the bits alone accepted. The folder that does not exist yet is
// judged by the nearest existing one above it.
TEST(DemoValidation, TheOutputFolderIsJudgedByWhatThisUserMayWriteThere)
{
    namespace fs = std::filesystem;
    const fs::path out = fs::temp_directory_path() / "resonant-validation-output-test";
    fs::remove_all(out);
    fs::create_directories(out);
    ValidationEnvironment env = environment(out);
    const DemoSequence said = sequenceOf(json::array({{{"id", "hello"}, {"action", "marker"}, {"params", {{"name", "m"}}}}}));
    const bool root = ::geteuid() == 0;
    const auto judged = [&](const fs::path& folder) {
        env.output = folder;
        return validateDemonstration(said, nullptr, env);
    };

    // An ordinary folder of this user's, and one under it that the run will create.
    EXPECT_TRUE(judged(out).in("output").empty()) << listed(judged(out));
    EXPECT_TRUE(judged(out / "run" / "deeper").in("output").empty()) << listed(judged(out / "run" / "deeper"));

    // Read and search only (0550, Fedora's /root): writable for root only.
    const fs::path readOnly = out / "read-only";
    fs::create_directories(readOnly);
    fs::permissions(readOnly, fs::perms::owner_read | fs::perms::owner_exec | fs::perms::group_read | fs::perms::group_exec);
    for (const fs::path& f : {readOnly, readOnly / "demo-run"}) {
        if (root)
            EXPECT_TRUE(judged(f).in("output").empty()) << f << ": root may write here\n" << listed(judged(f));
        else
            EXPECT_TRUE(has(judged(f), "output", "error", "the output folder is not writable")) << f << "\n" << listed(judged(f));
    }

    // Write bits for the group and others but none for the owner (0577): the owner may not write.
    const fs::path othersOnly = out / "others-only";
    fs::create_directories(othersOnly);
    fs::permissions(othersOnly, fs::perms::owner_read | fs::perms::owner_exec | fs::perms::group_all | fs::perms::others_all);
    if (!root)
        EXPECT_TRUE(has(judged(othersOnly / "demo-run"), "output", "error", "the output folder is not writable")) << listed(judged(othersOnly / "demo-run"));

    // Read and write but no search (0600): a folder that cannot be entered is refused.
    const fs::path closed = out / "closed";
    fs::create_directories(closed);
    fs::permissions(closed, fs::perms::owner_read | fs::perms::owner_write);
    if (!root)
        EXPECT_TRUE(has(judged(closed), "output", "error", "the output folder is not writable")) << listed(judged(closed));

    for (const fs::path& f : {readOnly, othersOnly, closed})
        fs::permissions(f, fs::perms::owner_all);
    fs::remove_all(out);
}

// Every bundled demonstration is ready to run on a machine that has every engine: no errors.
TEST(DemoValidation, EveryBundledDemonstrationIsReadyToRun)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    ASSERT_TRUE(library.errors.empty()) << library.errors.front();
    ASSERT_GE(library.demos.size(), 8u);
    const std::filesystem::path out = std::filesystem::temp_directory_path();
    ValidationEnvironment env = environment(out);
    env.bookmarks = library.bookmarks;
    for (const LoadedDemo& d : library.demos) {
        if (d.profile.status == "planned")
            continue;
        const ValidationReport r = validateDemonstration(d.sequence, &d.profile, env);
        EXPECT_TRUE(r.ok()) << d.profile.id << ":\n" << listed(r);
        int checks = 0;
        for (const auto& [part, n] : r.checked)
            checks += n;
        EXPECT_GT(checks, 3) << d.profile.id;
    }
}
