// Scientific presentation sequences (RES-DEMO-025, REQ-CHAT-20261128-037): the presentation
// timeline (every lane laid out in time, open waits marked, scrubbing), the presentation editor's
// changes (durations, paces, annotation and narration positions, order, transitions; the sequence
// stays valid), the step paces and scene transitions, and the presentation annotations (every
// kind checked, kept through JSON, numbers only from what the run computed). No window, no clock.
#include "demo/Demo.h"
#include "demo/PresentationTimeline.h"
#include "demo/RunState.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>

using namespace resonant;
using namespace resonant::demo;
using json = nlohmann::json;

namespace {

const std::filesystem::path kSource = RESONANT_SOURCE_DIR;

json sequenceJson(const json& steps)
{
    return {{"format", kSequenceFormat}, {"version", 1}, {"id", "talk"}, {"name", "A talk"}, {"steps", steps}};
}

DemoSequence sequenceOf(const json& steps)
{
    auto s = sequenceFromJson(sequenceJson(steps));
    EXPECT_TRUE(s.ok()) << s.message();
    return s.ok() ? s.take() : DemoSequence{};
}

std::string refusedBecause(const json& steps)
{
    auto s = sequenceFromJson(sequenceJson(steps));
    return s.ok() ? std::string("accepted") : s.message();
}

// A short talk over every lane.
json talk()
{
    return json::array(
        {{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", "examples/mechanics/a-vibrating-beam.resonant"}}}},
         {{"id", "turn"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 90}, {"seconds", 4}}}},
         {{"id", "modal"}, {"action", "run"}, {"params", {{"what", "mechanics.modal"}, {"structure", "ex-me-beam"}}},
          {"caption", {{"text", "Modes calculated in this run"}, {"provenance", "computed"}}}},
         {{"id", "mode"}, {"action", "show"}, {"params", {{"panel", "mechanics"}, {"domain", "mechanics"}, {"result", 0}, {"item", 0}}},
          {"narration", "The first mode: the beam bends once and its tip moves the most."},
          {"annotations",
           {{{"kind", "label"}, {"text", "the tip"}, {"anchor", "world"}, {"point", {0.5, 0.0, 0.0}}, {"at", 1.0}, {"seconds", 2.0}, {"fadeIn", 0.5}},
            {{"kind", "value"}, {"text", "f1"}, {"value", {{"step", "modal"}, {"pointer", "/frequenciesHz/0"}}}, {"unit", "Hz"}, {"x", 0.8}, {"y", 0.1}}}},
          {"pace", {{"mode", "fixed"}, {"seconds", 6}}}},
         {{"id", "beat"}, {"action", "marker"}, {"params", {{"name", "first mode"}}}},
         {{"id", "ask"}, {"action", "pause"}, {"params", {{"text", "Questions?"}}}},
         {{"id", "wide"}, {"action", "visualization"}, {"params", {{"domain", "mechanics"}, {"animate", true}}},
          {"transition", {{"kind", "dissolve"}, {"seconds", 1.5}}}, {"pace", "calculation"}}});
}

}  // namespace

TEST(DemoTimeline, EveryLaneOfASequenceIsLaidOutInTime)
{
    const DemoSequence s = sequenceOf(talk());
    TimelineOptions o;
    o.narrationSeconds = {0.0, 0.0, 0.0, 3.0};  // the mode's narration has a 3 s clip
    o.openSeconds = 2.0;
    const PresentationTimeline t = buildTimeline(s, o);
    ASSERT_EQ(t.steps.size(), 7u);
    // open: an instant; turn: its 4 s; modal: a calculation, open, drawn at 2 s; mode: the fixed 6 s (more
    // than its narration's 3 s + 0.6 s and its label's 3 s); beat: an instant; ask: the presenter, open, and
    // its text is read (a pause's text is its narration: at least 2 s on screen, and the breath of 0.6 s);
    // wide: waits for the calculations, open, at least its dissolve's 1.5 s.
    const std::vector<double> starts = {0.0, 0.0, 4.0, 6.0, 12.0, 12.0, 14.6};
    const std::vector<double> lengths = {0.0, 4.0, 2.0, 6.0, 0.0, 2.6, 2.0};
    for (size_t k = 0; k < starts.size(); ++k) {
        EXPECT_DOUBLE_EQ(t.steps[k].start, starts[k]) << t.steps[k].id;
        EXPECT_DOUBLE_EQ(t.steps[k].seconds, lengths[k]) << t.steps[k].id;
    }
    EXPECT_DOUBLE_EQ(t.seconds, 16.6);
    EXPECT_TRUE(t.steps[2].open);
    EXPECT_EQ(t.steps[2].waitsFor, "calculation");
    EXPECT_EQ(t.steps[5].waitsFor, "presenter");
    EXPECT_EQ(t.steps[6].waitsFor, "calculation");
    EXPECT_EQ(t.steps[3].pace, "fixed");
    // Every lane the request names has its items.
    const auto count = [&](TimelineLane lane) { return t.inLane(lane).size(); };
    EXPECT_EQ(count(TimelineLane::Steps), 7u);
    EXPECT_EQ(count(TimelineLane::Camera), 1u);
    EXPECT_EQ(count(TimelineLane::Simulation), 1u);
    EXPECT_EQ(count(TimelineLane::Visualization), 2u);  // the mode shown, the animation
    EXPECT_EQ(count(TimelineLane::Graphs), 1u);         // the mechanics panel
    EXPECT_EQ(count(TimelineLane::Annotations), 1u);
    EXPECT_EQ(count(TimelineLane::Callouts), 1u);
    EXPECT_EQ(count(TimelineLane::Narration), 2u);  // the mode's narration and the pause's text
    EXPECT_EQ(count(TimelineLane::Markers), 1u);
    // The label is shown from 1 s into its step for 2 s; the callout until its step ends; the narration from its start.
    const TimelineItem& label = *t.inLane(TimelineLane::Annotations).front();
    EXPECT_DOUBLE_EQ(label.start, 7.0);
    EXPECT_DOUBLE_EQ(label.seconds, 2.0);
    const TimelineItem& callout = *t.inLane(TimelineLane::Callouts).front();
    EXPECT_DOUBLE_EQ(callout.start, 6.0);
    EXPECT_DOUBLE_EQ(callout.seconds, 6.0);
    EXPECT_DOUBLE_EQ(t.inLane(TimelineLane::Narration).front()->seconds, 3.0);
    EXPECT_EQ(t.inLane(TimelineLane::Steps)[6]->transition, "dissolve");
    // Without a clip the narration is given its reading time; without following it, it does not hold the step.
    TimelineOptions read = o;
    read.narrationSeconds.clear();
    EXPECT_DOUBLE_EQ(buildTimeline(s, read).inLane(TimelineLane::Narration).front()->seconds, readingSeconds(narrationText(s.steps[3])));
    // Played faster (the tempo of rehearsals and tests), the camera's 4 s take 1 s.
    TimelineOptions fast = o;
    fast.cameraTimeScale = 4.0;
    EXPECT_DOUBLE_EQ(buildTimeline(s, fast).steps[1].seconds, 1.0);
    // Written for a tool or a page.
    const json j = t.toJson();
    EXPECT_DOUBLE_EQ(j["seconds"].get<double>(), 16.6);
    EXPECT_EQ(j["items"].size(), t.items.size());
}

TEST(DemoTimeline, ScrubbingFindsTheStepAndWhatIsShownAtATime)
{
    TimelineOptions o;
    o.narrationSeconds = {0.0, 0.0, 0.0, 3.0};
    const PresentationTimeline t = buildTimeline(sequenceOf(talk()), o);
    EXPECT_EQ(t.stepAt(-1.0), -1);
    EXPECT_EQ(t.stepAt(0.0), 1);   // open and turn begin together: the later one is shown
    EXPECT_EQ(t.stepAt(3.9), 1);
    EXPECT_EQ(t.stepAt(4.0), 2);
    EXPECT_EQ(t.stepAt(7.5), 3);
    EXPECT_EQ(t.stepAt(99.0), 6);
    EXPECT_DOUBLE_EQ(t.startOf(3), 6.0);
    // At 7.5 s: the mode step, its label (1..3 s into it), its panel, its callout and its narration (the change of
    // what is drawn was an instant, at 6 s).
    std::vector<std::string> lanes;
    for (const TimelineItem* i : t.at(7.5))
        lanes.push_back(std::string(toString(i->lane)));
    EXPECT_EQ(lanes, (std::vector<std::string>{"steps", "annotations", "graphs", "callouts", "narration"}));
    std::vector<std::string> atSix;
    for (const TimelineItem* i : t.at(6.0))
        atSix.push_back(std::string(toString(i->lane)));
    EXPECT_NE(std::find(atSix.begin(), atSix.end(), "visualization"), atSix.end());
    // The marker is an instant, on at exactly its time.
    bool marker = false;
    for (const TimelineItem* i : t.at(12.0))
        marker = marker || i->lane == TimelineLane::Markers;
    EXPECT_TRUE(marker);
}

TEST(DemoTimeline, TheEditorChangesDurationsPacesPositionsOrderAndTransitions)
{
    const DemoSequence s = sequenceOf(talk());
    // Duration: a fixed pace; 0 gives the step back its own pace.
    auto longer = setStepDuration(s, "beat", 3.5);
    ASSERT_TRUE(longer.ok()) << longer.message();
    EXPECT_EQ(longer.value().steps[4].pace.mode, "fixed");
    EXPECT_DOUBLE_EQ(buildTimeline(longer.value()).steps[4].seconds, 3.5);
    EXPECT_TRUE(setStepDuration(longer.value(), "beat", 0.0).value().steps[4].pace.empty());
    EXPECT_FALSE(setStepDuration(s, "beat", 7200.0).ok());
    EXPECT_FALSE(setStepDuration(s, "nothing", 1.0).ok());
    // Pace: presenter-controlled, a condition, automatic.
    auto presenter = setStepPace(s, "beat", {"presenter", 0.0, json::object()});
    ASSERT_TRUE(presenter.ok());
    EXPECT_EQ(buildTimeline(presenter.value()).steps[4].waitsFor, "presenter");
    auto condition = setStepPace(s, "beat", {"condition", 0.0, {{"minModes", 3}}});
    ASSERT_TRUE(condition.ok()) << condition.message();
    EXPECT_FALSE(setStepPace(s, "beat", {"condition", 0.0, {{"sunny", true}}}).ok());
    EXPECT_TRUE(setStepPace(condition.value(), "beat", {"auto", 0.0, json::object()}).value().steps[4].pace.empty());
    // Event positioning: the label from 2.5 s for 1 s (its fade shortened to fit), the narration from 1 s.
    auto moved = positionAnnotation(s, "mode", 0, 2.5, 0.4);
    ASSERT_TRUE(moved.ok()) << moved.message();
    const StepAnnotation& a = moved.value().steps[3].annotations[0];
    EXPECT_DOUBLE_EQ(a.at, 2.5);
    EXPECT_DOUBLE_EQ(a.seconds, 0.4);
    EXPECT_LE(a.fadeIn + a.fadeOut, 0.4 + 1e-12);
    EXPECT_FALSE(positionAnnotation(s, "mode", 5, 1.0, 1.0).ok());
    auto later = positionNarration(s, "mode", 1.0);
    ASSERT_TRUE(later.ok());
    EXPECT_DOUBLE_EQ(later.value().steps[3].narration.delay, 1.0);
    EXPECT_FALSE(positionNarration(s, "turn", 1.0).ok());  // it says nothing
    // Order: a step moved; never before the result it shows (the value reads the modal run), never before the project.
    auto reordered = moveStep(s, "beat", 1);
    ASSERT_TRUE(reordered.ok()) << reordered.message();
    EXPECT_EQ(reordered.value().steps[1].id, "beat");
    const auto early = moveStep(s, "mode", 1);
    ASSERT_FALSE(early.ok());
    EXPECT_NE(early.message().find("earlier step"), std::string::npos) << early.message();
    EXPECT_FALSE(moveStep(s, "turn", 0).ok());
    // A scene transition added and removed.
    auto fade = setStepTransition(s, "beat", {"fade", 2.0, "ease-in-out", "#101010"});
    ASSERT_TRUE(fade.ok()) << fade.message();
    EXPECT_EQ(fade.value().steps[4].transition.kind, "fade");
    EXPECT_TRUE(setStepTransition(fade.value(), "beat", {}).value().steps[4].transition.empty());
    EXPECT_FALSE(setStepTransition(s, "beat", {"wipe", 1.0, "smooth", "#000000"}).ok());
    // The edited sequence is kept through its file format.
    auto again = sequenceFromJson(toJson(fade.value()));
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(toJson(again.value()), toJson(fade.value()));
}

TEST(DemoAnnotations, EveryKindIsCheckedAndKeptThroughItsFile)
{
    const json kinds = json::array(
        {{{"kind", "callout"}, {"text", "the focus"}, {"anchor", "viewport"}, {"x", 0.4}, {"y", 0.3}},
         {{"kind", "label"}, {"text", "the array"}, {"anchor", "world"}, {"object", "ex-c-array"}},
         {{"kind", "arrow"}, {"anchor", "world"}, {"point", {0.0, 0.0, 0.1}}, {"to", {0.0, 0.0, 0.0}}, {"color", "#ffcc00"}},
         {{"kind", "leader"}, {"text", "the target"}, {"x", 0.8}, {"y", 0.2}, {"to", "ex-c-target"}},
         {{"kind", "highlight"}, {"x", 0.2}, {"y", 0.2}, {"width", 0.3}, {"height", 0.2}, {"text", "the focal region"}},
         {{"kind", "highlight"}, {"anchor", "world"}, {"point", {0.0, 0.0, 0.06}}, {"width", 0.01}},
         {{"kind", "box"}, {"anchor", "world"}, {"object", "ex-c-array"}},
         {{"kind", "marker"}, {"anchor", "world"}, {"point", {0.0, 0.0, 0.06}}},
         {{"kind", "quantity"}, {"text", "sound pressure p"}, {"unit", "Pa"}, {"x", 0.1}, {"y", 0.9}},
         {{"kind", "equation"}, {"text", "p(r) = A e^{ikr} / r"}, {"x", 0.5}, {"y", 0.95}},
         {{"kind", "legend"}, {"legend", json::array({json::array({"#440154", "low"}), json::array({"#fde725", "high"})})}, {"x", 0.9}, {"y", 0.5}, {"at", 0.5}, {"seconds", 3}, {"fadeIn", 0.5}, {"fadeOut", 0.5}},
         // A title card (REQ-CHAT-20261206-009): the title and the line beneath it, over the picture.
         {{"kind", "title"}, {"text", "SCULPTING LIGHT"}, {"subtitle", "Eight Computational Optics Experiments"}, {"x", 0.5}, {"y", 0.4}}});
    const json steps = json::array({{{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}}},
                                    {{"id", "show"}, {"action", "presenter"}, {"annotations", kinds}},
                                    {{"id", "number"}, {"action", "presenter"},
                                     {"annotations", {{{"kind", "value"}, {"text", "peak"}, {"anchor", "world"}, {"object", "ex-c-target"},
                                                       {"value", {{"step", "field"}, {"pointer", "/peakPa"}}}, {"unit", "Pa"}, {"digits", 4}}}}}});
    auto s = sequenceFromJson(sequenceJson(steps));
    ASSERT_TRUE(s.ok()) << s.message();
    ASSERT_EQ(s.value().steps[1].annotations.size(), kinds.size());
    for (size_t k = 0; k < kinds.size(); ++k)
        EXPECT_EQ(s.value().steps[1].annotations[k].kind, kinds[k]["kind"].get<std::string>());
    EXPECT_EQ(s.value().steps[2].annotations[0].digits, 4);
    EXPECT_TRUE(s.value().steps[1].annotations[10].timed());
    EXPECT_EQ(s.value().steps[1].annotations[11].subtitle, "Eight Computational Optics Experiments");
    auto again = sequenceFromJson(toJson(s.value()));
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(toJson(again.value()), toJson(s.value()));
    // Each kind's own needs, refused with the reason.
    const auto refused = [](const json& annotation) {
        return refusedBecause(json::array({{{"id", "x"}, {"action", "presenter"}, {"annotations", json::array({annotation})}}}));
    };
    EXPECT_NE(refused({{"kind", "sparkle"}, {"text", "?"}}).find("unknown annotation kind"), std::string::npos);
    EXPECT_NE(refused({{"kind", "label"}, {"anchor", "world"}, {"text", "a"}}).find("point"), std::string::npos);
    EXPECT_NE(refused({{"kind", "label"}, {"anchor", "world"}, {"text", "a"}, {"point", {0, 0, 0}}, {"object", "b"}}).find("one of them"), std::string::npos);
    EXPECT_NE(refused({{"kind", "box"}, {"x", 0.5}, {"y", 0.5}}).find("bounding box"), std::string::npos);
    EXPECT_NE(refused({{"kind", "arrow"}, {"x", 0.5}, {"y", 0.5}}).find("points at"), std::string::npos);
    EXPECT_NE(refused({{"kind", "label"}, {"text", "a"}, {"to", {0.1, 0.1}}}).find("only an arrow or a leader"), std::string::npos);
    EXPECT_NE(refused({{"kind", "highlight"}, {"x", 0.5}, {"y", 0.5}, {"width", 0.2}}).find("rectangle"), std::string::npos);
    EXPECT_NE(refused({{"kind", "value"}, {"text", "v"}, {"unit", "Pa"}}).find("this run computed"), std::string::npos);
    EXPECT_NE(refused({{"kind", "quantity"}, {"text", "p"}}).find("unit"), std::string::npos);
    EXPECT_NE(refused({{"kind", "legend"}, {"legend", json::array({json::array({"red", "hot"})})}}).find("#rrggbb"), std::string::npos);
    EXPECT_NE(refused({{"kind", "equation"}, {"text", "E = mc^2"}, {"anchor", "world"}, {"point", {0, 0, 0}}}).find("on the screen"), std::string::npos);
    EXPECT_NE(refused({{"kind", "label"}, {"text", "a"}, {"seconds", 1}, {"fadeIn", 0.8}, {"fadeOut", 0.8}}).find("fades fit"), std::string::npos);
    EXPECT_NE(refused({{"kind", "label"}, {"text", "a"}, {"glow", 1}}).find("unknown annotation field"), std::string::npos);
    EXPECT_NE(refused({{"kind", "title"}, {"subtitle", "no title"}}).find("says what it shows"), std::string::npos);
    EXPECT_NE(refused({{"kind", "title"}, {"text", "T"}, {"anchor", "world"}, {"point", {0, 0, 0}}}).find("on the screen"), std::string::npos);
    EXPECT_NE(refused({{"kind", "label"}, {"text", "a"}, {"subtitle", "b"}}).find("only a title"), std::string::npos);
    // A number shown comes from an earlier step's result: never a later one, never typed in.
    const std::string later = refusedBecause(json::array(
        {{{"id", "show"}, {"action", "presenter"}, {"annotations", {{{"kind", "value"}, {"text", "v"}, {"unit", "Pa"}, {"value", {{"step", "field"}, {"pointer", "/p"}}}}}}},
         {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "r"}}}}}));
    EXPECT_NE(later.find("earlier step"), std::string::npos) << later;
    EXPECT_NE(refused({{"kind", "value"}, {"text", "v"}, {"unit", "Pa"}, {"value", 812.0}}).find("{step"), std::string::npos);
}

TEST(DemoPace, PacesAndSceneTransitionsAreCheckedAndCountAsWaits)
{
    const auto refused = [](const json& extra) {
        json step = {{"id", "x"}, {"action", "presenter"}};
        step.update(extra);
        return refusedBecause(json::array({step}));
    };
    EXPECT_NE(refused({{"pace", "whenever"}}).find("unknown pace"), std::string::npos);
    EXPECT_NE(refused({{"pace", {{"mode", "fixed"}}}}).find("0 to 3600"), std::string::npos);
    EXPECT_NE(refused({{"pace", {{"mode", "presenter"}, {"seconds", 2}}}}).find("only a fixed pace"), std::string::npos);
    EXPECT_NE(refused({{"pace", {{"mode", "condition"}}}}).find("names it"), std::string::npos);
    EXPECT_NE(refused({{"pace", {{"mode", "condition"}, {"until", {{"weather", "fine"}}}}}}).find("unknown condition"), std::string::npos);
    EXPECT_NE(refused({{"pace", {{"mode", "auto"}, {"when", 1}}}}).find("unknown pace field"), std::string::npos);
    EXPECT_NE(refused({{"transition", {{"kind", "wipe"}, {"seconds", 1}}}}).find("dissolve or a fade"), std::string::npos);
    EXPECT_NE(refused({{"transition", {{"kind", "fade"}, {"seconds", 60}}}}).find("0 to 30 seconds"), std::string::npos);
    EXPECT_NE(refused({{"transition", {{"kind", "fade"}, {"seconds", 1}, {"color", "black"}}}}).find("#rrggbb"), std::string::npos);
    EXPECT_NE(refused({{"transition", {{"kind", "fade"}, {"seconds", 1}, {"easing", "bouncy"}}}}).find("easing"), std::string::npos);
    // A step with a pace, and a camera shot that takes time, wait (RES-DEMO-023's operations).
    const DemoSequence s = sequenceOf(talk());
    for (const char* id : {"turn", "mode", "wide"}) {
        const auto it = std::find_if(s.steps.begin(), s.steps.end(), [&](const DemoStep& d) { return d.id == id; });
        const std::vector<std::string> ops = stepOperations(*it);
        EXPECT_NE(std::find(ops.begin(), ops.end(), "wait"), ops.end()) << id;
    }
    const std::vector<std::string> cut = stepOperations(sequenceOf(json::array({{{"id", "c"}, {"action", "camera"}, {"params", {{"preset", "top"}}}}})).steps[0]);
    EXPECT_EQ(std::find(cut.begin(), cut.end(), "wait"), cut.end()) << "a cut takes no time";
    // The bundled demonstrations still load.
    const DemoLibrary library = loadDemoLibrary(kSource);
    EXPECT_TRUE(library.errors.empty()) << library.errors.front();
}
