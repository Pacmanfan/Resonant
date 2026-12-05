// Reusable demonstration components (RES-DEMO-029, REQ-CHAT-20261128-045): the component format and
// its checks, parameters filled in, a sequence's `use` steps and annotation sets expanded into
// ordinary steps (every kind: camera sequences, visualization presets, presentation sequences,
// annotation sets, data displays), recording profiles as components, the timeline of a sequence that
// uses components, components made from a demonstration's parts, every bundled component valid
// and used, and a component file read through the versioning migrations (REQ-CHAT-20261204-005). No
// window, no clock.
#include "demo/Demo.h"
#include "demo/DemoComponents.h"
#include "demo/DemoValidation.h"
#include "demo/PresentationTimeline.h"
#include "demo/Recording.h"
#include "demo/Versioning.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>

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

json component(const std::string& id, const std::string& kind, const json& rest)
{
    json j = {{"format", kComponentFormat}, {"version", 1}, {"id", id}, {"kind", kind}, {"name", id}};
    for (auto it = rest.begin(); it != rest.end(); ++it)
        j[it.key()] = it.value();
    return j;
}

ComponentLibrary bundled()
{
    ComponentLibrary library;
    loadComponents(library, kSource / "demos" / "components", "bundled");
    return library;
}

std::vector<std::string> ids(const DemoSequence& s)
{
    std::vector<std::string> out;
    for (const DemoStep& d : s.steps)
        out.push_back(d.id);
    return out;
}

}  // namespace

// The format: kinds, parameters declared and used, the body of each kind checked, refusals with the reason.
TEST(DemoComponents, AComponentIsCheckedLikeTheStepsItBecomes)
{
    auto orbit = componentFromJson(component("turn", "camera-sequence",
                                             {{"parameters", {{"degrees", {{"default", 90}}}, {"subject", json::object()}}},
                                              {"steps", {{{"id", "look"}, {"action", "camera"}, {"params", {{"op", "focus"}, {"object", "${subject}"}, {"seconds", 1}}}},
                                                         {{"id", "go"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", "${degrees}"}, {"seconds", 3}}}}}}}));
    ASSERT_TRUE(orbit.ok()) << orbit.message();
    EXPECT_EQ(orbit.value().parameters.size(), 2u);
    EXPECT_EQ(orbit.value().sha256.size(), 64u);
    // Read back from its own JSON as it was.
    auto again = componentFromJson(toJson(orbit.value()));
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(toJson(again.value()), toJson(orbit.value()));

    const auto refused = [](const json& j) {
        auto c = componentFromJson(j);
        return c.ok() ? std::string("accepted") : c.message();
    };
    EXPECT_NE(refused(component("Turn", "camera-sequence", {})).find("lower-case"), std::string::npos);
    EXPECT_NE(refused(component("t", "hologram", {})).find("unknown component kind"), std::string::npos);
    EXPECT_NE(refused(component("t", "camera-sequence", {{"steps", {{{"id", "m"}, {"action", "marker"}, {"params", {{"name", "x"}}}}}}})).find("every step of a camera sequence"),
              std::string::npos);
    EXPECT_NE(refused(component("t", "presentation-sequence", {{"steps", {{{"id", "m"}, {"action", "marker"}, {"params", {{"name", "${title}"}}}}}}})).find("${title}"),
              std::string::npos);
    EXPECT_NE(refused(component("t", "presentation-sequence", {{"steps", {{{"id", "m"}, {"action", "marker"}, {"params", json::object()}}}}})).find("needs a name"),
              std::string::npos);
    EXPECT_NE(refused(component("t", "presentation-sequence", {{"steps", {{{"id", "u"}, {"action", "use"}, {"params", {{"component", "turn"}}}}}}})).find("other components"),
              std::string::npos);
    EXPECT_NE(refused(component("t", "visualization-preset", {{"action", "visualization"}, {"params", {{"domain", "mechanics"}, {"quantity", "colour"}}}})),
              "accepted");
    EXPECT_NE(refused(component("t", "annotation-set", {{"annotations", {{{"kind", "label"}}}}})).find("says what it shows"), std::string::npos);
    EXPECT_NE(refused(component("t", "recording-profile", {{"profile", {{"width", 10}}}})), "accepted");
    EXPECT_NE(refused({{"format", "resonant.demo-sequence"}}).find("not a demonstration component"), std::string::npos);
}

// Parameters: defaults, values of any JSON type, text inside longer strings; an unknown or a missing one refused.
TEST(DemoComponents, ParametersAreFilledInAndAMissingOneIsNamed)
{
    auto c = componentFromJson(component("say", "presentation-sequence",
                                         {{"parameters", {{"title", {{"description", "the part's title"}}}, {"seconds", {{"default", 4}}}}},
                                          {"steps", {{{"id", "m"}, {"action", "marker"}, {"params", {{"name", "Part: ${title}"}}}, {"pace", {{"mode", "fixed"}, {"seconds", "${seconds}"}}}}}}}));
    ASSERT_TRUE(c.ok()) << c.message();
    auto body = instantiate(c.value(), {{"title", "Modes"}});
    ASSERT_TRUE(body.ok()) << body.message();
    EXPECT_EQ(body.value()["steps"][0]["params"]["name"], "Part: Modes");
    EXPECT_EQ(body.value()["steps"][0]["pace"]["seconds"], 4);  // the default, as a number
    EXPECT_EQ(instantiate(c.value(), {{"title", "x"}, {"seconds", 9.5}}).value()["steps"][0]["pace"]["seconds"], 9.5);
    EXPECT_NE(instantiate(c.value(), json::object()).message().find("needs the parameter 'title' (the part's title)"), std::string::npos);
    EXPECT_NE(instantiate(c.value(), {{"title", "x"}, {"colour", "red"}}).message().find("has no parameter 'colour'"), std::string::npos);
}

// A sequence uses components of every kind; the expansion is a valid sequence of ordinary steps.
TEST(DemoComponents, UsesExpandIntoOrdinaryStepsOfEveryKind)
{
    const ComponentLibrary library = bundled();
    ASSERT_TRUE(library.errors.empty()) << library.errors.front();
    const DemoSequence talk = sequenceOf(json::array(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
         {{"id", "intro"}, {"action", "use"}, {"params", {{"component", "section-opening"}, {"with", {{"title", "The beam"}, {"narration", "A beam, clamped at one end."}}}}}},
         {{"id", "reveal"}, {"action", "use"}, {"params", {{"component", "orbit-reveal"}, {"with", {{"subject", "ex-me-beam"}}}}}},
         {{"id", "modal"}, {"action", "run"}, {"params", {{"what", "mechanics.modal"}, {"structure", "ex-me-beam"}}}},
         {{"id", "shape"}, {"action", "use"}, {"params", {{"component", "mode-shape"}}}},
         {{"id", "f1"}, {"action", "use"},
          {"params", {{"component", "computed-number"},
                      {"with", {{"panel", "mechanics"}, {"source", "modal"}, {"pointer", "/frequenciesHz/0"}, {"label", "first mode"}, {"unit", "Hz"}}}}}},
         {{"id", "scale"}, {"action", "show"}, {"params", {{"panel", "mechanics"}}},
          {"annotations", {{{"kind", "set"}, {"set", "field-scale-legend"}, {"with", {{"title", "displacement"}}}},
                           {{"kind", "label"}, {"text", "the tip"}, {"x", 0.5}, {"y", 0.5}}}}}}));
    EXPECT_TRUE(usesComponents(talk));
    std::vector<ComponentUse> uses;
    std::vector<int> origin;
    auto expanded = expandComponents(talk, library, &uses, &origin);
    ASSERT_TRUE(expanded.ok()) << expanded.message();
    const DemoSequence& e = expanded.value();
    EXPECT_FALSE(usesComponents(e));
    EXPECT_EQ(ids(e), (std::vector<std::string>{"open", "intro.marker", "intro.overview", "reveal.frame", "reveal.orbit", "modal", "shape.preset", "f1.show",
                                                 "scale"}));
    EXPECT_EQ(origin, (std::vector<int>{0, 1, 1, 2, 2, 3, 4, 5, 6}));
    EXPECT_EQ(e.steps[1].params["name"], "The beam");
    EXPECT_EQ(e.steps[2].narration.text, "A beam, clamped at one end.");
    EXPECT_EQ(e.steps[3].params["object"], "ex-me-beam");
    EXPECT_EQ(e.steps[6].action, "visualization");
    EXPECT_TRUE(e.steps[6].params["animate"].get<bool>());
    ASSERT_EQ(e.steps[7].annotations.size(), 1u);
    EXPECT_EQ(e.steps[7].annotations[0].value["step"], "modal");  // a number the run computed, never typed in
    ASSERT_EQ(e.steps[8].annotations.size(), 2u);
    EXPECT_EQ(e.steps[8].annotations[0].kind, "legend");
    EXPECT_EQ(e.steps[8].annotations[0].text, "displacement");
    EXPECT_EQ(e.steps[8].annotations[1].kind, "label");
    // Every use is recorded with what it became, the component's origin and SHA-256.
    ASSERT_EQ(uses.size(), 5u);
    EXPECT_EQ(uses[1].component, "orbit-reveal");
    EXPECT_EQ(uses[1].steps, (std::vector<std::string>{"reveal.frame", "reveal.orbit"}));
    EXPECT_EQ(uses[1].origin, "bundled");
    EXPECT_EQ(uses[1].sha256.size(), 64u);
    EXPECT_EQ(uses[4].kind, "annotation-set");

    // Refusals name the use: a missing component, a kind that does not fit there, a missing parameter, and a
    // number read before it is calculated.
    const auto refused = [&](const json& steps) {
        auto r = expandComponents(sequenceOf(steps), library);
        return r.ok() ? std::string("accepted") : r.message();
    };
    EXPECT_NE(refused(json::array({{{"id", "u"}, {"action", "use"}, {"params", {{"component", "no-such"}}}}})).find("talk/u: no component 'no-such'"), std::string::npos);
    EXPECT_NE(refused(json::array({{{"id", "u"}, {"action", "use"}, {"params", {{"component", "square-1080"}}}}})).find("cannot be used here"), std::string::npos);
    EXPECT_NE(refused(json::array({{{"id", "u"}, {"action", "use"}, {"params", {{"component", "section-opening"}}}}})).find("needs the parameter 'narration'"),
              std::string::npos);
    EXPECT_NE(refused(json::array({{{"id", "f"}, {"action", "use"},
                                    {"params", {{"component", "computed-number"},
                                                {"with", {{"panel", "mechanics"}, {"source", "later"}, {"pointer", "/x"}, {"label", "x"}, {"unit", "Hz"}}}}}},
                                   {{"id", "later"}, {"action", "marker"}, {"params", {{"name", "m"}}}}}))
                  .find("earlier step"),
              std::string::npos);
    // A sequence that uses nothing is returned as it is.
    const DemoSequence plain = sequenceOf(json::array({{{"id", "m"}, {"action", "marker"}, {"params", {{"name", "m"}}}}}));
    EXPECT_EQ(toJson(expandComponents(plain, library).value()), toJson(plain));
}

// The timeline of a sequence that uses components: a use lasts as long as what it becomes.
TEST(DemoComponents, TheTimelineLaysOutAUseAsTheStepsItBecomes)
{
    const ComponentLibrary library = bundled();
    const DemoSequence talk = sequenceOf(json::array({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                                                      {{"id", "reveal"}, {"action", "use"}, {"params", {{"component", "orbit-reveal"}, {"with", {{"seconds", 5}}}}}},
                                                      {{"id", "end"}, {"action", "marker"}, {"params", {{"name", "end"}}}}}));
    const PresentationTimeline t = buildComponentTimeline(talk, library);
    ASSERT_EQ(t.steps.size(), 3u);
    EXPECT_EQ(t.steps[1].id, "reveal");
    EXPECT_NEAR(t.steps[1].seconds, 2.0 + 5.0, 1e-9);  // the framing (2 s) and the orbit (5 s)
    EXPECT_NEAR(t.steps[2].start, t.steps[1].start + t.steps[1].seconds, 1e-9);
    ASSERT_EQ(t.inLane(TimelineLane::Camera).size(), 2u);
    for (const TimelineItem* i : t.inLane(TimelineLane::Camera))
        EXPECT_EQ(i->step, 1);
    EXPECT_EQ(t.stepAt(t.steps[1].start + 6.0), 1);
}

// Recording profiles as components, offered with the built-in ones.
TEST(DemoComponents, ARecordingProfileComponentIsARecordingProfile)
{
    const ComponentLibrary library = bundled();
    const DemoComponent* square = library.find("square-1080");
    ASSERT_NE(square, nullptr);
    auto r = recordingProfileOf(*square);
    ASSERT_TRUE(r.ok()) << r.message();
    EXPECT_EQ(r.value().width, 1080);
    EXPECT_EQ(r.value().height, 1080);
    EXPECT_EQ(r.value().clock, "frames");
    addRecordingProfiles({r.value()});
    const RecordingProfile* found = findRecordingProfile("square-1080");
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->name, square->name);
    EXPECT_NE(findRecordingProfile("standard"), nullptr);
    // A component cannot replace a built-in profile.
    RecordingProfile standard = *findRecordingProfile("standard");
    standard.width = 640;
    addRecordingProfiles({standard});
    EXPECT_EQ(findRecordingProfile("standard")->width, 1920);
    // A demonstration profile may then name it as its recording default.
    DemoProfile p;
    p.id = "square";
    p.name = "square";
    p.status = "planned";
    p.story.problem = p.story.calculate = p.story.assumptions = "x";
    p.exportConfig.recordingProfile = "square-1080";
    EXPECT_TRUE(p.validate().ok()) << p.validate().message();
}

// Components made from a demonstration's parts (the authoring workspace's Save as Component).
TEST(DemoComponents, ComponentsAreMadeFromStepsAndAnnotations)
{
    const DemoSequence talk = sequenceOf(json::array({{{"id", "turn"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 90}, {"seconds", 3}}}},
                                                      {{"id", "show"}, {"action", "visualization"}, {"params", {{"domain", "mechanics"}, {"quantity", "displacement"}}},
                                                       {"annotations", {{{"kind", "label"}, {"text", "the tip"}, {"x", 0.5}, {"y", 0.5}}}}}}));
    auto camera = componentFromSteps("my-turn", "camera-sequence", "My turn", {talk.steps[0]});
    ASSERT_TRUE(camera.ok()) << camera.message();
    EXPECT_EQ(camera.value().body["steps"][0]["params"]["degrees"], 90);
    EXPECT_FALSE(componentFromSteps("my-turn", "camera-sequence", "x", talk.steps).ok());  // not every step is a camera step
    auto preset = componentFromSteps("my-view", "visualization-preset", "My view", {talk.steps[1]});
    ASSERT_TRUE(preset.ok()) << preset.message();
    EXPECT_EQ(preset.value().body["action"], "visualization");
    auto labels = componentFromAnnotations("my-labels", "My labels", talk.steps[1].annotations);
    ASSERT_TRUE(labels.ok()) << labels.message();
    EXPECT_EQ(labels.value().kind, "annotation-set");
    // Used again in another sequence, they give back the same steps and annotations.
    ComponentLibrary library;
    library.add(camera.take());
    library.add(labels.take());
    auto again = expandComponents(sequenceOf(json::array({{{"id", "again"}, {"action", "use"}, {"params", {{"component", "my-turn"}}}},
                                                          {{"id", "s"}, {"action", "marker"}, {"params", {{"name", "m"}}},
                                                           {"annotations", {{{"kind", "set"}, {"set", "my-labels"}}}}}})),
                                  library);
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(again.value().steps[0].params, talk.steps[0].params);
    EXPECT_EQ(again.value().steps[1].annotations[0].text, "the tip");
}

// A component file is read through the versioning migrations (REQ-CHAT-20261204-005, RES-DEMO-030): the
// component format's version, the oldest it reads and its history are in the registry; a file of another
// version is refused with the registry's reasons, one written by a newer Resonant saying so.
TEST(DemoComponents, AComponentFileIsReadThroughTheVersioningMigrations)
{
    const SchemaInfo* schema = findSchema(kComponentFormat);
    ASSERT_NE(schema, nullptr);
    EXPECT_EQ(schema->current, kComponentFormatVersion);
    EXPECT_FALSE(schema->history.empty());
    const json file = component("turn", "camera-sequence", {{"steps", {{{"id", "go"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 90}, {"seconds", 2}}}}}}});
    auto current = componentFromJson(file);
    ASSERT_TRUE(current.ok()) << current.message();
    EXPECT_EQ(current.value().migration.format, kComponentFormat);
    EXPECT_EQ(current.value().migration.from, kComponentFormatVersion);
    EXPECT_EQ(current.value().migration.to, kComponentFormatVersion);
    EXPECT_FALSE(current.value().migration.migrated());
    // What migrateDocument says, word for word, is what reading the component says.
    for (const json& version : {json(kComponentFormatVersion + 1), json(kComponentFormatVersion - 1), json("1"), json()}) {
        json other = file;
        if (version.is_null())
            other.erase("version");
        else
            other["version"] = version;
        json copy = other;
        const auto expected = migrateDocument(copy, kComponentFormat);
        ASSERT_FALSE(expected.ok()) << version.dump();
        const auto read = componentFromJson(other);
        ASSERT_FALSE(read.ok()) << version.dump();
        EXPECT_EQ(read.message(), expected.message()) << version.dump();
    }
    json newer = file;
    newer["version"] = kComponentFormatVersion + 1;
    EXPECT_NE(componentFromJson(newer).message().find("written by a newer Resonant"), std::string::npos) << componentFromJson(newer).message();
    // In a folder, such a file is reported by its name with the reason, and the others load.
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "resonant-components-versions-test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "turn.json") << file.dump();
    newer["id"] = "later";
    std::ofstream(folder / "later.json") << newer.dump();
    ComponentLibrary library;
    loadComponents(library, folder, "user");
    EXPECT_NE(library.find("turn"), nullptr);
    EXPECT_EQ(library.find("later"), nullptr);
    ASSERT_EQ(library.errors.size(), 1u);
    EXPECT_NE(library.errors.front().find("later.json"), std::string::npos);
    EXPECT_NE(library.errors.front().find("newer Resonant"), std::string::npos);
    std::filesystem::remove_all(folder);
}

// Every bundled component is valid, every kind has one, and the user's replace bundled ones by id.
TEST(DemoComponents, EveryBundledComponentIsValidAndEveryKindHasOne)
{
    const ComponentLibrary library = bundled();
    ASSERT_TRUE(library.errors.empty()) << library.errors.front();
    for (const std::string& kind : componentKinds())
        EXPECT_TRUE(std::any_of(library.components.begin(), library.components.end(), [&](const DemoComponent& c) { return c.kind == kind; })) << kind;
    for (const DemoComponent& c : library.components) {
        EXPECT_TRUE(c.validate().ok()) << c.id << ": " << c.validate().message();
        EXPECT_FALSE(c.description.empty()) << c.id;
        EXPECT_EQ(c.origin, "bundled");
    }
    const std::filesystem::path user = std::filesystem::temp_directory_path() / "resonant-components-test";
    std::filesystem::create_directories(user);
    std::ofstream(user / "orbit-reveal.json") << component("orbit-reveal", "camera-sequence",
                                                           {{"steps", {{{"id", "spin"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 360}, {"seconds", 8}}}}}}})
                                                     .dump();
    std::ofstream(user / "broken.json") << "{";
    ComponentLibrary both = library;
    loadComponents(both, user, "user");
    EXPECT_EQ(both.find("orbit-reveal")->origin, "user");
    EXPECT_EQ(both.find("orbit-reveal")->body["steps"].size(), 1u);
    ASSERT_EQ(both.errors.size(), 1u);
    EXPECT_NE(both.errors.front().find("broken.json"), std::string::npos);
    std::filesystem::remove_all(user);
}
