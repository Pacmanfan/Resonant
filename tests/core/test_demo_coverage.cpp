// Demonstration coverage (REQ-CHAT-20261128-054, RES-DEMO-031, ADR-000317): the registry loads and
// is checked; a demonstration shows a capability only through a step that does it, never through
// a screenshot; the five categories follow from the demonstrations as they are; the report in
// docs/demos/DEMONSTRATION_COVERAGE.md is the one generated from the repository now.
#include "demo/Coverage.h"
#include "demo/Demo.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace resonant::demo;
using json = nlohmann::json;

namespace {

const std::filesystem::path kSource = RESONANT_SOURCE_DIR;

json registryWith(const json& capabilities)
{
    return {{"format", kCoverageFormat}, {"version", 1}, {"capabilities", capabilities}};
}

DemoLibrary libraryOf(const std::vector<std::pair<json, json>>& demos)
{
    DemoLibrary library;
    for (const auto& [profile, steps] : demos) {
        LoadedDemo d;
        d.profile = profileFromJson(profile).take();
        d.sequence = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", d.profile.id}, {"steps", steps}}).take();
        library.demos.push_back(d);
    }
    return library;
}

json profile(const std::string& id, const std::string& status = "available")
{
    json p = {{"format", kProfileFormat}, {"version", 2}, {"profileVersion", "1"}, {"id", id}, {"name", id}, {"status", status},
              {"sequence", "demos/sequences/" + id + ".json"}, {"story", {{"problem", "p"}, {"calculate", "c"}, {"assumptions", "a"}}}};
    if (status == "partial")
        p["remaining"] = {"the rest"};
    return p;
}

}  // namespace

TEST(DemoCoverage, TheRegistryLoadsAndEveryEntryIsChecked)
{
    auto r = loadCoverage(kSource / "demos/coverage.json");
    ASSERT_TRUE(r.ok()) << r.message();
    EXPECT_GE(r.value().entries.size(), 41u);  // the earlier report's features, and those added since
    int existing = 0;
    for (const CoverageEntry& e : r.value().entries)
        existing += e.introduced == "existing" ? 1 : 0;
    EXPECT_EQ(existing, 41);
    // Wrong entries are refused with the reason.
    const auto refusal = [](const json& c) {
        auto x = coverageFromJson(registryWith(json::array({c})));
        return x.ok() ? std::string() : x.message();
    };
    EXPECT_NE(refusal({{"id", "x"}, {"name", "X"}, {"demonstrations", {"demo-a"}}}).find("evidence"), std::string::npos);
    EXPECT_NE(refusal({{"id", "x"}, {"name", "X"}, {"supported", false}}).find("what is missing"), std::string::npos);
    EXPECT_NE(refusal({{"id", "x"}, {"name", "X"}, {"evidence", {{"runs", {"a"}}}}, {"demonstrations", {{{"id", "d"}, {"partial", true}}}}}).find("scope"),
              std::string::npos);
    EXPECT_NE(refusal({{"id", "x"}, {"name", "X"}, {"introduced", "yesterday"}}).find("existing or new"), std::string::npos);
    json twice = registryWith({{{"id", "x"}, {"name", "X"}}, {{"id", "x"}, {"name", "Y"}}});
    EXPECT_NE(coverageFromJson(twice).message().find("twice"), std::string::npos);
    json newer = registryWith(json::array());
    newer["version"] = 2;
    EXPECT_NE(coverageFromJson(newer).message().find("written by a newer Resonant"), std::string::npos);
}

TEST(DemoCoverage, ADemonstrationShowsACapabilityOnlyThroughAStepThatDoesIt)
{
    const DemoLibrary library = libraryOf({
        {profile("demo-x"), json::array({{{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}}}, {"expect", {{"acousticResults", 1}}}}})},
        {profile("demo-y"), json::array({{{"id", "look"}, {"action", "workspace"}, {"params", {{"panel", "mechanics"}}}}})},
        {profile("demo-z", "partial"), json::array({{{"id", "modal"}, {"action", "run"}, {"params", {{"what", "mechanics.modal"}}}}})},
    });
    auto registry = coverageFromJson(registryWith({
        {{"id", "field"}, {"name", "Field"}, {"evidence", {{"runs", {"acoustics.field"}}}}, {"demonstrations", {"demo-x"}}},
        // The panel is on screen in demo-y, but no step calculates: it is not evidence.
        {{"id", "modal"}, {"name", "Modal"}, {"evidence", {{"runs", {"mechanics.modal"}}}}, {"demonstrations", {"demo-y"}}},
        {{"id", "modal-z"}, {"name", "Modal in a partial one"}, {"evidence", {{"runs", {"mechanics.modal"}}}}, {"demonstrations", {"demo-z"}}},
        {{"id", "prepared"}, {"name", "Prepared"}, {"prepared", {"demos/scenarios/electric-bell.json"}}},
        {{"id", "nothing"}, {"name", "Nothing"}},
        {{"id", "missing"}, {"name", "Missing"}, {"supported", false}, {"unsupported", "not built"}},
    }));
    ASSERT_TRUE(registry.ok()) << registry.message();
    const CoverageReport report = assessCoverage(registry.value(), library, kSource);
    ASSERT_EQ(report.rows.size(), 6u);
    EXPECT_EQ(report.rows[0].category, CoverageCategory::Demonstrated);
    EXPECT_EQ(report.rows[0].shownBy.at(0).steps, std::vector<std::string>{"field"});
    EXPECT_EQ(report.rows[0].verification, "checked by its steps' expected states");
    EXPECT_EQ(report.rows[1].category, CoverageCategory::NotDemonstrated);
    ASSERT_FALSE(report.rows[1].problems.empty());
    EXPECT_NE(report.rows[1].problems.back().find("none of its steps shows the capability"), std::string::npos);
    EXPECT_EQ(report.rows[2].category, CoverageCategory::Partial);  // the demonstration itself is partial
    EXPECT_EQ(report.rows[2].verification, "shown, not checked numerically");
    EXPECT_EQ(report.rows[3].category, CoverageCategory::Prepared);
    EXPECT_EQ(report.rows[4].category, CoverageCategory::NotDemonstrated);
    EXPECT_EQ(report.rows[5].category, CoverageCategory::NotSupported);
    EXPECT_EQ(report.counts.at(CoverageCategory::Demonstrated), 1);
    const std::string md = report.markdown();
    EXPECT_NE(md.find("| Field | existing | demonstrated |"), std::string::npos) << md;
    EXPECT_NE(md.find("never evidence"), std::string::npos);
}

TEST(DemoCoverage, TheVisualizationTechniquesAreReadFromTheSequence)
{
    auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "s"}, {"steps", {
        {{"id", "v"}, {"action", "visualization"}, {"params", {{"domain", "acoustics"}, {"quantity", "decibels"}}}},
        {{"id", "c"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 90}, {"seconds", 3}}}},
        {{"id", "p"}, {"action", "camera"}, {"params", {{"preset", "frame-all"}}}},
        {{"id", "l"}, {"action", "layers"}, {"params", {{"op", "compare"}, {"from", "a"}, {"to", "b"}, {"mode", "wipe"}, {"seconds", 2}}}},
        {{"id", "a"}, {"action", "pause"}, {"params", {{"text", "Look."}}}, {"transition", {{"kind", "dissolve"}, {"seconds", 1}}},
         {"annotations", {{{"kind", "label"}, {"text", "here"}}}}}}}});
    ASSERT_TRUE(s.ok()) << s.message();
    EXPECT_EQ(visualizationTechniques(s.value()),
              (std::vector<std::string>{"acoustics field: decibels", "annotation: label", "camera: fixed view", "camera: orbit", "comparison (wipe)",
                                        "scene dissolve"}));
}

TEST(DemoCoverage, TheBundledCoverageHasNoProblemAndItsReportIsCurrent)
{
    auto registry = loadCoverage(kSource / "demos/coverage.json");
    ASSERT_TRUE(registry.ok()) << registry.message();
    const DemoLibrary library = loadDemoLibrary(kSource);
    const CoverageReport report = assessCoverage(registry.value(), library, kSource);
    for (const std::string& p : report.problems)
        ADD_FAILURE() << p;
    std::ifstream in(kSource / "docs/demos/DEMONSTRATION_COVERAGE.md");
    std::stringstream current;
    current << in.rdbuf();
    EXPECT_EQ(current.str(), report.markdown()) << "docs/demos/DEMONSTRATION_COVERAGE.md is out of date: run resonant --demo-coverage docs/demos/DEMONSTRATION_COVERAGE.md";
}
