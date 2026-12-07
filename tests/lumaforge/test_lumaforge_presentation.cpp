// The narrated presentation of a Demo Studio demonstration (REQ-CHAT-20261207-003, RES-LUMA-040,
// ADR-000339): the rules of presentation.json (a title first, one run, results only after it, no
// typed number, no result named before the run), the placeholders filled from a run with their
// formats, and the nine bundled presentations read. That every bundled presentation can be
// filled from its demonstration's run is checked with the runs test_lumaforge_demos.cpp computes.
#include "DemoPresentation.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <set>

using namespace lumaforge;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

DemoInfo someDemo()
{
    DemoInfo d;
    d.id = "rainbow-signature";
    d.letter = "A";
    d.title = "Rainbow Signature";
    return d;
}

json step(const std::string& id, const std::string& show, const std::string& narration, const std::string& view = {})
{
    json s = {{"id", id}, {"show", show}, {"narration", narration}};
    if (!view.empty())
        s["view"] = view;
    return s;
}

json document(const json& steps)
{
    return {{"format", kDemoPresentationFormat}, {"version", kDemoPresentationVersion}, {"steps", steps}};
}

json goodSteps()
{
    return json::array({step("title", "title", "A grating splits light."), step("settings", "settings", "A period of {parameter:period} micrometres."),
                        step("run", "run", "Run it."), step("orders", "view", "{value:ordersChecked|integer} orders.", "orders"),
                        step("checks", "criteria", "All {criteria} criteria, {met} met.")});
}

std::string refusal(const json& steps)
{
    const auto read = presentationFromJson(document(steps), someDemo());
    return read ? std::string() : read.message();
}

DemoRun someRun()
{
    DemoRun run;
    run.id = "rainbow-signature";
    run.values = {{"ordersChecked", 155}, {"share", 0.8112208}, {"tiny", -0.0001}, {"energy", {{"signal", 2.5e-5}}}, {"name", "angle"}};
    run.measurements = json::array({{{"id", "dominant"}, {"name", "Dominant wavelength"}, {"value", 588.5235}, {"unit", "nm"}},
                                    {{"id", "orders"}, {"name", "A table"}, {"table", json::array()}}});
    run.parameters = {{"period", 1.6}, {"depth", 120.0}, {"light", "sunlight"}, {"levels", 8}};
    DemoCriterion met;
    met.criterion.id = "order-directions";
    met.result.passed = true;
    met.result.value = 0.0736344636;
    DemoCriterion unmeasured;
    unmeasured.criterion.id = "nothing";
    unmeasured.result.passed = false;
    run.criteria = {met, unmeasured};
    DemoView view;
    view.id = "orders";
    run.views = {view};
    return run;
}

}  // namespace

TEST(LumaDemoStudio, APresentationIsATitleASingleRunAndResultsAfterIt)
{
    const auto read = presentationFromJson(document(goodSteps()), someDemo());
    ASSERT_TRUE(read) << read.message();
    ASSERT_EQ(read.value().steps.size(), 5u);
    EXPECT_EQ(read.value().demo, "rainbow-signature");
    EXPECT_EQ(read.value().steps[3].view, "orders");

    // The document itself.
    EXPECT_FALSE(presentationFromJson(json::object(), someDemo()));
    json other = document(goodSteps());
    other["version"] = kDemoPresentationVersion + 1;
    EXPECT_NE(presentationFromJson(other, someDemo()).message().find("version"), std::string::npos);
    EXPECT_NE(refusal(json::array()).find("no steps"), std::string::npos);

    // Its order.
    json steps = goodSteps();
    steps.erase(0);
    EXPECT_NE(refusal(steps).find("title card is the first"), std::string::npos);
    steps = goodSteps();
    steps.push_back(step("again", "title", "Once more."));
    EXPECT_NE(refusal(steps).find("title card is the first"), std::string::npos);
    steps = goodSteps();
    steps.erase(2);
    EXPECT_NE(refusal(steps).find("before the run"), std::string::npos);
    steps = goodSteps();
    steps.push_back(step("rerun", "run", "Again."));
    EXPECT_NE(refusal(steps).find("run once"), std::string::npos);
    steps = goodSteps();
    steps.push_back(step("late", "settings", "The settings again."));
    EXPECT_NE(refusal(steps).find("come before the run"), std::string::npos);
    steps = json::array({step("title", "title", "A title."), step("run", "run", "Run it.")});
    EXPECT_NE(refusal(steps).find("shows no result"), std::string::npos);

    // Its steps.
    steps = goodSteps();
    steps[1]["id"] = "title";
    EXPECT_NE(refusal(steps).find("id used before"), std::string::npos);
    steps = goodSteps();
    steps[1]["show"] = "fireworks";
    EXPECT_NE(refusal(steps).find("not something a step can show"), std::string::npos);
    steps = goodSteps();
    steps[1]["narration"] = "";
    EXPECT_NE(refusal(steps).find("no narration"), std::string::npos);
    steps = goodSteps();
    steps[3].erase("view");
    EXPECT_NE(refusal(steps).find("names no view"), std::string::npos);
    steps = goodSteps();
    steps[4]["view"] = "orders";
    EXPECT_NE(refusal(steps).find("only a view step names a view"), std::string::npos);

    // The still picture: one, at a view.
    steps = goodSteps();
    steps[3]["thumbnail"] = true;
    EXPECT_TRUE(refusal(steps).empty()) << refusal(steps);
    steps[4]["thumbnail"] = true;
    EXPECT_NE(refusal(steps).find("still picture"), std::string::npos);
}

TEST(LumaDemoStudio, ANarrationHoldsNoTypedNumberAndForetellsNoResult)
{
    // A digit outside a placeholder.
    json steps = goodSteps();
    steps[3]["narration"] = "155 orders were found.";
    EXPECT_NE(refusal(steps).find("typed digit"), std::string::npos);
    steps = goodSteps();
    steps[1]["narration"] = "A period of 1.6 micrometres.";
    EXPECT_NE(refusal(steps).find("typed digit"), std::string::npos);
    EXPECT_EQ(typedDigits("In {value:a1|fixed2} of 31 cases, {criteria}."), "31");
    EXPECT_TRUE(typedDigits("In {value:a1|fixed2} cases.").empty());

    // A result before the run has computed it: only settings may be named there, and at the run.
    steps = goodSteps();
    steps[1]["narration"] = "It will find {value:ordersChecked|integer} orders.";
    EXPECT_NE(refusal(steps).find("before the run has computed it"), std::string::npos);
    steps = goodSteps();
    steps[2]["narration"] = "Run it: all {criteria} criteria will be met.";
    EXPECT_NE(refusal(steps).find("before the run has computed it"), std::string::npos);
    steps = goodSteps();
    steps[2]["narration"] = "Run it with a period of {parameter:period} micrometres.";
    EXPECT_TRUE(refusal(steps).empty()) << refusal(steps);

    // Placeholders that cannot be read.
    for (const char* bad : {"{value:x", "{wish:x}", "{value}", "{criteria:x}", "{value:x|roman}", "{seconds}"}) {
        steps = goodSteps();
        steps[3]["narration"] = std::string("It says ") + bad;
        EXPECT_FALSE(refusal(steps).empty()) << bad;
    }
}

TEST(LumaDemoStudio, ANarrationIsFilledFromTheRunItPresents)
{
    const DemoRun run = someRun();
    const auto say = [&](const std::string& text) {
        const auto filled = narrate(text, run);
        EXPECT_TRUE(filled) << text << ": " << filled.message();
        return filled ? filled.value() : std::string();
    };
    EXPECT_EQ(say("Nothing to fill."), "Nothing to fill.");
    EXPECT_EQ(say("{value:ordersChecked|integer} orders"), "155 orders");
    EXPECT_EQ(say("{value:share}"), "0.811");
    EXPECT_EQ(say("{value:share|percent} percent"), "81 percent");
    EXPECT_EQ(say("{value:share|percent1}"), "81.1");
    EXPECT_EQ(say("{value:share|fixed1} {value:share|fixed2} {value:share|fixed3}"), "0.8 0.81 0.811");
    EXPECT_EQ(say("{value:tiny|fixed2}"), "0.00");
    EXPECT_EQ(say("{value:tiny|integer}"), "0");
    EXPECT_EQ(say("{value:energy.signal}"), "2.5e-05");
    EXPECT_EQ(say("{measurement:dominant|integer} nanometres"), "589 nanometres");
    EXPECT_EQ(say("{criterion:order-directions|fixed2}"), "0.07");
    EXPECT_EQ(say("{parameter:period} and {parameter:depth} in {parameter:light}, {parameter:levels} levels"), "1.6 and 120 in sunlight, 8 levels");
    EXPECT_EQ(say("{met} of {criteria}"), "1 of 2");

    // What the run cannot fill is said, by name.
    for (const char* missing : {"{value:absent}", "{value:name}", "{value:energy}", "{measurement:absent}", "{measurement:orders}",
                                "{criterion:absent}", "{criterion:nothing}", "{parameter:absent}", "{parameter:light|fixed1}"}) {
        const auto filled = narrate(missing, run);
        EXPECT_FALSE(filled) << missing;
        EXPECT_FALSE(filled.message().empty()) << missing;
    }

    // Every step in turn; a view the run does not have is a failure of its step.
    auto read = presentationFromJson(document(goodSteps()), someDemo());
    ASSERT_TRUE(read) << read.message();
    const auto lines = narrateAll(read.value(), run);
    ASSERT_TRUE(lines) << lines.message();
    ASSERT_EQ(lines.value().size(), 5u);
    EXPECT_EQ(lines.value()[1], "A period of 1.6 micrometres.");
    EXPECT_EQ(lines.value()[3], "155 orders.");
    EXPECT_EQ(lines.value()[4], "All 2 criteria, 1 met.");
    json steps = goodSteps();
    steps[3]["view"] = "elsewhere";
    read = presentationFromJson(document(steps), someDemo());
    ASSERT_TRUE(read) << read.message();
    const auto without = narrateAll(read.value(), run);
    ASSERT_FALSE(without);
    EXPECT_NE(without.message().find("orders"), std::string::npos);
    EXPECT_NE(without.message().find("elsewhere"), std::string::npos);
}

TEST(LumaDemoStudio, EveryDemonstrationHasAPresentationThatReadsAndTellsItsStory)
{
    const fs::path root = fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge-demos";
    const auto demos = loadDemoCatalogue(root.string());
    ASSERT_TRUE(demos) << demos.message();
    ASSERT_EQ(demos.value().size(), 9u);
    std::set<std::string> videos;
    for (const DemoInfo& d : demos.value()) {
        const auto read = loadDemoPresentation(d);
        ASSERT_TRUE(read) << d.id << ": " << read.message();
        const DemoPresentation& p = read.value();
        // A title, how it works, the settings, the run, at least two views, the checks, the limits.
        std::multiset<std::string> shown;
        for (const PresentationStep& s : p.steps) {
            shown.insert(s.show);
            EXPECT_GE(s.narration.size(), 40u) << d.id << " " << s.id;
            EXPECT_LE(s.narration.size(), 420u) << d.id << " " << s.id << ": too long to be read on the narration bar";
            EXPECT_TRUE(typedDigits(s.narration).empty()) << d.id << " " << s.id;
        }
        for (const char* needed : {"title", "explanation", "settings", "run", "criteria", "details"})
            EXPECT_EQ(shown.count(needed), 1u) << d.id << " " << needed;
        EXPECT_GE(shown.count("view"), 2u) << d.id;
        // The title card says the demonstration's name, and the last step that nothing was made.
        EXPECT_EQ(p.steps.front().narration.rfind(d.title + ".", 0), 0u) << d.id << ": the title card starts with the title";
        EXPECT_NE(p.steps.back().narration.find("simulation"), std::string::npos) << d.id << ": the last step says what the result is";
        EXPECT_TRUE(videos.insert(demoVideoId(d)).second);
        EXPECT_EQ(demoVideoName(d), "LumaForge " + d.letter + ". " + d.title);
    }
    EXPECT_TRUE(videos.count("lumaforge-a-rainbow-signature"));
    EXPECT_TRUE(videos.count("lumaforge-i-structural-color"));
    // No presentation: said, with the file's name.
    DemoInfo none = demos.value().front();
    none.directory = (root / "no-such-demonstration").string();
    EXPECT_NE(loadDemoPresentation(none).message().find(kDemoPresentationFile), std::string::npos);
}
