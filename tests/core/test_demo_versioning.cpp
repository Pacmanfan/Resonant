// Demonstration versioning (REQ-CHAT-20261128-046, RES-DEMO-030, ADR-000310): every demonstration
// format has a version and a history; a version 1 profile (the real one Demonstration G had before
// version 2, kept in tests/data/demos) is read through the migration; a migrated file keeps its
// layout; a newer or unknown version is refused with the reason; every bundled profile is current.
#include "demo/Assets.h"
#include "demo/Coverage.h"
#include "demo/Demo.h"
#include "demo/DemoComponents.h"
#include "demo/Package.h"
#include "demo/Versioning.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

using namespace resonant::demo;
using json = nlohmann::json;

namespace {

const std::filesystem::path kSource = RESONANT_SOURCE_DIR;
const std::filesystem::path kVersionOne = kSource / "tests/data/demos/profile-v1-demo-g-experimental-correlation.json";

std::string readText(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

json versionOneProfile(const json& data)
{
    return {{"format", kProfileFormat}, {"version", 1}, {"id", "demo-x"}, {"name", "X"}, {"sequence", "demos/sequences/x.json"},
            {"data", data}, {"story", {{"problem", "p"}, {"calculate", "c"}, {"assumptions", "a"}}}};
}

}  // namespace

TEST(DemoVersioning, EveryDemonstrationFormatHasAVersionAndAHistory)
{
    for (const char* format : {kProfileFormat, kSequenceFormat, kTourFormat, kCameraBookmarksFormat, kPackageFormat, kRunFormat, kComponentFormat, kCoverageFormat,
                               kAssetsFormat, kResultSummaryFormat}) {
        SCOPED_TRACE(format);
        const SchemaInfo* info = findSchema(format);
        ASSERT_NE(info, nullptr);
        EXPECT_GE(info->current, info->oldest);
        EXPECT_GE(info->oldest, 1);
        // One entry per version, in order, each saying when, by which request and what changed.
        ASSERT_EQ(info->history.size(), static_cast<size_t>(info->current));
        for (size_t k = 0; k < info->history.size(); ++k) {
            EXPECT_EQ(info->history[k].version, static_cast<int>(k) + 1);
            EXPECT_EQ(info->history[k].date.size(), 10u);
            EXPECT_EQ(info->history[k].request.rfind("REQ-", 0), 0u);
            EXPECT_FALSE(info->history[k].summary.empty());
        }
    }
    EXPECT_EQ(currentSchemaVersion(kProfileFormat), 2);
    EXPECT_EQ(findSchema(kProfileFormat)->oldest, 1);
    EXPECT_EQ(currentSchemaVersion("resonant-project"), 0);  // not a demonstration format
    // What the profile writes is the current version.
    auto p = profileFromJson(versionOneProfile(json::array()));
    ASSERT_TRUE(p.ok()) << p.message();
    EXPECT_EQ(toJson(p.value())["version"], 2);
}

TEST(DemoVersioning, AVersionOneProfileIsReadThroughTheMigration)
{
    // Demonstration G's profile as it was in version 1.
    const json old = json::parse(readText(kVersionOne));
    ASSERT_EQ(old["version"], 1);
    ASSERT_TRUE(old.contains("data"));
    auto p = profileFromJson(old);
    ASSERT_TRUE(p.ok()) << p.message();
    const DemoProfile& profile = p.value();
    EXPECT_EQ(profile.id, "demo-g-experimental-correlation");
    EXPECT_EQ(profile.profileVersion, "1");
    ASSERT_EQ(profile.datasets.size(), 1u);
    EXPECT_EQ(profile.datasets[0].file, "examples/experiments/rlc_antenna_and_line.s2p");
    EXPECT_EQ(profile.datasets[0].origin, "synthetic");
    EXPECT_TRUE(profile.datasets[0].redistributable);
    // What reading it changed is kept with it.
    EXPECT_TRUE(profile.migration.migrated());
    EXPECT_EQ(profile.migration.from, 1);
    EXPECT_EQ(profile.migration.to, 2);
    EXPECT_EQ(profile.migration.changes.size(), 2u);
    EXPECT_TRUE(profile.migration.warnings.empty());
    // Everything else reads as before.
    EXPECT_EQ(profile.name, old["name"].get<std::string>());
    EXPECT_EQ(profile.status, "partial");
    EXPECT_EQ(profile.remaining.size(), old["remaining"].size());
    EXPECT_EQ(profile.story.problem, old["story"]["problem"].get<std::string>());
    // Written again, it is a version 2 profile.
    const json now = toJson(profile);
    EXPECT_EQ(now["version"], 2);
    EXPECT_FALSE(now.contains("data"));
    EXPECT_EQ(now["datasets"][0]["origin"], "synthetic");
    auto again = profileFromJson(now);
    ASSERT_TRUE(again.ok());
    EXPECT_FALSE(again.value().migration.migrated());
    EXPECT_EQ(toJson(again.value()), now);
}

TEST(DemoVersioning, AnOriginTheOldProfileDidNotStateIsLeftForTheAuthorToState)
{
    auto p = profileFromJson(versionOneProfile({"examples/x/measured-run.csv (MEASURED)", "data/plain.json", "a hand-drawn sketch of the rig",
                                                "results.json (computed)"}));
    ASSERT_TRUE(p.ok()) << p.message();
    const auto& d = p.value().datasets;
    ASSERT_EQ(d.size(), 4u);
    EXPECT_EQ(d[0].file, "examples/x/measured-run.csv");
    EXPECT_EQ(d[0].origin, "measured");
    EXPECT_EQ(d[1].file, "data/plain.json");
    EXPECT_EQ(d[1].origin, "unstated");
    EXPECT_TRUE(d[2].file.empty());
    EXPECT_EQ(d[2].description, "a hand-drawn sketch of the rig");
    EXPECT_EQ(d[3].origin, "computed");
    // The two whose origin the text did not give are named for the author.
    ASSERT_EQ(p.value().migration.warnings.size(), 2u);
    EXPECT_NE(p.value().migration.warnings[0].find("data/plain.json"), std::string::npos);
    // A version 1 profile with something that is not a text in data is refused with the reason.
    auto bad = profileFromJson(versionOneProfile({42}));
    ASSERT_FALSE(bad.ok());
    EXPECT_NE(bad.message().find("data[0] is not a text"), std::string::npos) << bad.message();
}

TEST(DemoVersioning, ANewerOrUnsupportedVersionIsRefusedWithTheReason)
{
    json newer = toJson(profileFromJson(versionOneProfile(json::array())).take());
    newer["version"] = 3;
    auto r = profileFromJson(newer);
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.message().find("written by a newer Resonant"), std::string::npos) << r.message();
    EXPECT_NE(r.message().find("versions 1 to 2"), std::string::npos) << r.message();
    newer["version"] = 0;
    r = profileFromJson(newer);
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.message().find("reads versions 1 to 2"), std::string::npos) << r.message();
    newer["version"] = "2";
    r = profileFromJson(newer);
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.message().find("no version"), std::string::npos) << r.message();
    // A version 2 profile names its datasets as objects, with a known origin, and has its own version.
    json v2 = toJson(profileFromJson(versionOneProfile(json::array())).take());
    v2["datasets"] = {{{"file", "a.csv"}, {"origin", "guessed"}}};
    EXPECT_NE(profileFromJson(v2).message().find("unknown origin 'guessed'"), std::string::npos);
    v2["datasets"] = {{{"file", "a.csv"}, {"origin", "synthetic"}, {"colour", "red"}}};
    EXPECT_NE(profileFromJson(v2).message().find("unknown dataset field 'colour'"), std::string::npos);
    v2["datasets"] = json::array();
    v2["profileVersion"] = "";
    EXPECT_NE(profileFromJson(v2).message().find("profileVersion"), std::string::npos);
    // The other formats go through the same check.
    const json sequence = {{"format", kSequenceFormat}, {"version", 2}, {"id", "s"}, {"steps", json::array()}};
    EXPECT_NE(sequenceFromJson(sequence).message().find("written by a newer Resonant"), std::string::npos);
    const json tour = {{"format", kTourFormat}, {"version", 7}, {"id", "t"}, {"demos", {"a"}}};
    EXPECT_NE(tourFromJson(tour).message().find("written by a newer Resonant"), std::string::npos);
    json package = {{"format", kPackageFormat}, {"version", 2}};
    auto m = migrateDocument(package, kPackageFormat);
    ASSERT_FALSE(m.ok());
    EXPECT_NE(m.message().find("demonstration package version 2"), std::string::npos) << m.message();
    json notAProfile = {{"format", kSequenceFormat}, {"version", 1}};
    EXPECT_NE(migrateDocument(notAProfile, kProfileFormat).message().find("not a demonstration profile"), std::string::npos);
}

TEST(DemoVersioning, AMigratedFileKeepsItsLayoutAndChangesOnlyWhatTheMigrationChanged)
{
    const std::string text = readText(kVersionOne);
    auto migrated = migrateText(text);
    ASSERT_TRUE(migrated.ok()) << migrated.message();
    const std::string& out = migrated.value().text;
    ASSERT_FALSE(out.empty());
    EXPECT_EQ(migrated.value().record.from, 1);
    EXPECT_EQ(migrated.value().record.to, 2);
    // The keys keep their order: profileVersion follows version, datasets takes data's place.
    const nlohmann::ordered_json before = nlohmann::ordered_json::parse(text), after = nlohmann::ordered_json::parse(out);
    std::vector<std::string> keysBefore, keysAfter;
    for (auto it = before.begin(); it != before.end(); ++it)
        keysBefore.push_back(it.key() == "data" ? "datasets" : it.key());
    for (auto it = after.begin(); it != after.end(); ++it)
        if (it.key() != "profileVersion")
            keysAfter.push_back(it.key());
    EXPECT_EQ(keysBefore, keysAfter);
    std::vector<std::string> order;
    for (auto it = after.begin(); it != after.end() && order.size() < 3; ++it)
        order.push_back(it.key());
    EXPECT_EQ(order, (std::vector<std::string>{"format", "version", "profileVersion"}));
    // The same indentation and line end; every line the migration did not touch is unchanged.
    EXPECT_EQ(out.substr(0, 3), text.substr(0, 3));
    EXPECT_EQ(out.back(), text.back());
    std::istringstream a(text), b(out);
    std::set<std::string> linesAfter;
    for (std::string line; std::getline(b, line);)
        linesAfter.insert(line);
    int kept = 0, changed = 0;
    for (std::string line; std::getline(a, line);)
        (linesAfter.count(line) ? kept : changed) += 1;
    EXPECT_EQ(changed, 3);  // "version": 1, "data": [, the dataset's text
    EXPECT_GT(kept, 20);
    // A current file is left as it is.
    auto current = migrateText(out);
    ASSERT_TRUE(current.ok());
    EXPECT_FALSE(current.value().record.migrated());
    EXPECT_TRUE(current.value().text.empty());
    // Not a demonstration file, or not JSON: refused with the reason.
    EXPECT_NE(migrateText(R"({"format": "resonant-project", "schemaVersion": 3})").message().find("not one of Resonant's demonstration formats"),
              std::string::npos);
    EXPECT_NE(migrateText("{").message().find("not JSON"), std::string::npos);
}

TEST(DemoVersioning, EveryBundledProfileIsCurrentAndItsDatasetsSayWhereTheyComeFrom)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    ASSERT_TRUE(library.errors.empty()) << library.errors.front();
    for (const LoadedDemo& d : library.demos) {
        SCOPED_TRACE(d.profile.id);
        EXPECT_EQ(d.profile.migration.to, currentSchemaVersion(kProfileFormat));
        EXPECT_FALSE(d.profile.profileVersion.empty());
        EXPECT_EQ(d.origin, "bundled");
        EXPECT_EQ(d.root, kSource);
        // A profile written in the current format states each dataset's origin, and the file is there.
        if (!d.profile.migration.migrated())
            for (const DatasetReference& data : d.profile.datasets) {
                EXPECT_NE(data.origin, "unstated") << data.file;
                if (!data.file.empty())
                    EXPECT_TRUE(std::filesystem::exists(kSource / data.file)) << data.file;
            }
    }
}
