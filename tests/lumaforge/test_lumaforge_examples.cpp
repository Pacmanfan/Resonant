// The example library (REQ-CHAT-20261206-018, RES-LUMA-016). Every finished example is a complete
// LumaForge project made from its catalogue recipe through LumaForgeService: a target, a light, a
// material, the designed optic, the projection, a design validated by an independent forward
// simulation, that simulation, the quality measures and notes. The catalogue holds each example's
// versioned expected metrics with their tolerances; the stored projects must match them, and a
// rebuild from the recipe must reproduce them (LumaExampleRebuild, the "examples" group), so the
// examples are regression tests of the optical engine and of LumaForge.
#include "ExampleBuilder.h"
#include "ExampleCatalog.h"
#include "DesignWorkflow.h"
#include "LumaAnalysis.h"
#include "LumaConditions.h"
#include "LumaDesign.h"
#include "LumaStudies.h"
#include "LumaPackage.h"
#include "SimulationRecord.h"

#include "optics/ImageMetrics.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>

namespace fs = std::filesystem;
using nlohmann::json;
using namespace lumaforge;
namespace optics = resonant::optics;

namespace {

struct TempDir {
    fs::path path;
    TempDir()
    {
        path = fs::temp_directory_path() / ("lumaforge-examples-" + std::to_string(std::random_device()()));
        fs::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

fs::path libraryRoot() { return fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge"; }

ExampleCatalog library()
{
    auto c = loadExampleCatalog(libraryRoot());
    EXPECT_TRUE(c) << c.message();
    return c ? c.take() : ExampleCatalog{};
}

std::string readFile(const fs::path& p)
{
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

// The examples the library must hold finished (the five the specification requires, the sixth,
// seventh and eighth); LumaExampleRebuild has one rebuild test for each.
const std::vector<std::string> kFinished = {"light-writes-a-word",      "a-picture-made-of-light", "the-solar-signature",
                                            "laser-light-sculptor",     "the-reflective-signature", "many-places-at-once",
                                            "one-object-two-images",    "chromatic-light"};

std::string joined(const std::vector<std::string>& lines)
{
    std::string s;
    for (const std::string& l : lines)
        s += "\n  " + l;
    return s;
}

// A copy of the library's catalogue and one example's folder in `dir`, for checks that change them.
ExampleCatalog libraryCopy(const fs::path& dir, const std::string& id, const std::function<void(json&)>& edit = {})
{
    fs::copy(libraryRoot() / id, dir / id, fs::copy_options::recursive);
    fs::copy(libraryRoot() / "sources", dir / "sources", fs::copy_options::recursive);
    json catalog = json::parse(readFile(libraryRoot() / "catalog.json"));
    json only = json::array();
    for (const json& e : catalog["examples"])
        if (e.value("id", std::string()) == id)
            only.push_back(e);
    catalog["examples"] = only;  // the other examples' folders are not copied
    if (edit)
        edit(catalog);
    std::ofstream(dir / "catalog.json") << catalog.dump(2);
    auto c = loadExampleCatalog(dir);
    EXPECT_TRUE(c) << c.message();
    return c ? c.take() : ExampleCatalog{};
}

json& entryOf(json& catalog, const std::string& id)
{
    for (json& e : catalog["examples"])
        if (e.value("id", std::string()) == id)
            return e;
    throw std::runtime_error("no example " + id);
}

void checkRebuild(const std::string& id)
{
    const ExampleCatalog catalog = library();
    TempDir dir;
    const ExampleCheck c = checkExample(catalog, id, dir.path / id);
    EXPECT_TRUE(c.ok) << id << ":" << joined(c.problems);
    // Reported with the run: how close the rebuild came to the stored example.
    std::cout << id << ": rebuilt similarity " << c.rebuilt.ncc << " (stored " << c.stored.ncc << ", expected "
              << c.expected.metrics.ncc << " +- " << c.expected.toleranceNcc << "), structural " << c.rebuilt.ssim << ", light "
              << c.rebuilt.efficiency << ", verdict " << c.rebuilt.verdict << "\n";
    // The rebuilt project is complete in its own right.
    auto rebuilt = loadLumaProject(dir.path / id);
    ASSERT_TRUE(rebuilt) << rebuilt.message();
    const json* d = latestDesign(rebuilt.value().project);
    ASSERT_NE(d, nullptr);
    EXPECT_TRUE(designCurrent(rebuilt.value().project, *d));
    EXPECT_GT(c.rebuilt.ncc, c.rebuilt.blankNcc + 0.1) << "the design does much better than the unshaped optic";
}

}  // namespace

TEST(LumaExampleLibrary, EveryFinishedExampleIsCompleteAndMatchesItsExpectation)
{
    const ExampleCatalog catalog = library();
    std::set<std::string> withRecipe;
    for (const ExampleEntry& e : catalog.entries) {
        if (!e.recipe.is_object())
            continue;
        withRecipe.insert(e.id);
        SCOPED_TRACE(e.id);
        EXPECT_TRUE(e.available());
        EXPECT_EQ(e.folder, e.id);
        EXPECT_EQ(e.thumbnail, "thumbnails/" + e.id + ".png");
        EXPECT_TRUE(fs::is_regular_file(catalog.root / e.thumbnail));
        ASSERT_TRUE(e.expected.is_object());
        const ExampleExpectation x = ExampleExpectation::fromJson(e.expected);
        EXPECT_GE(x.version, 1);
        EXPECT_GT(x.toleranceNcc, 0.0);
        EXPECT_LE(x.toleranceNcc, 0.05) << "a tolerance wide enough to forgive rounding, narrow enough to catch a regression";
        EXPECT_EQ(x.metrics.verdict, "good") << "the library's examples show what LumaForge does well";

        const ExampleCheck c = checkExample(catalog, e.id);
        EXPECT_TRUE(c.ok) << joined(c.problems);
        EXPECT_NEAR(c.stored.ncc, x.metrics.ncc, 1e-9) << "the catalogue records the stored example's own numbers";

        // The notes explain the example, say how to explore and change it, and end with the
        // numbers it was calculated with.
        auto copy = openExampleCopy(catalog, e.id);
        ASSERT_TRUE(copy) << copy.message();
        const std::string& notes = copy.value().project.notes;
        for (const char* section : {"## What it shows", "## Explore it", "## Change it", "## As calculated"})
            EXPECT_NE(notes.find(section), std::string::npos) << section;
        char similarity[32];
        std::snprintf(similarity, sizeof similarity, "Similarity: %.2f", c.stored.ncc);
        EXPECT_NE(notes.find(similarity), std::string::npos) << similarity;
        // Opening gives an untitled copy; the stored example is never the project being edited.
        EXPECT_EQ(copy.value().project.info.origin, "example:" + e.id);
    }
    for (const std::string& id : kFinished)
        EXPECT_TRUE(withRecipe.count(id)) << id << " is finished";
    EXPECT_EQ(withRecipe.size(), kFinished.size()) << "a new finished example needs its rebuild test in LumaExampleRebuild";
}

TEST(LumaExampleLibrary, EachThumbnailIsTheStoredSimulationNotTheTarget)
{
    const ExampleCatalog catalog = library();
    TempDir dir;
    for (const std::string& id : kFinished) {
        SCOPED_TRACE(id);
        const ExampleEntry* e = catalog.find(id);
        ASSERT_NE(e, nullptr);
        auto copy = openExampleCopy(catalog, id);
        ASSERT_TRUE(copy) << copy.message();
        const fs::path png = dir.path / (id + ".png");
        ASSERT_TRUE(writeExampleThumbnail(copy.value().project, png));
        const std::string stored = readFile(catalog.root / e->thumbnail), drawn = readFile(png);
        EXPECT_EQ(stored, drawn) << "the stored thumbnail is drawn from the stored design's validated simulation";
        // A 320 x 180 PNG (the header's width and height).
        ASSERT_GT(stored.size(), 24u);
        auto be32 = [&](std::size_t at) {
            return (unsigned(std::uint8_t(stored[at])) << 24) | (unsigned(std::uint8_t(stored[at + 1])) << 16) |
                   (unsigned(std::uint8_t(stored[at + 2])) << 8) | unsigned(std::uint8_t(stored[at + 3]));
        };
        EXPECT_EQ(stored.substr(1, 3), "PNG");
        EXPECT_EQ(be32(16), 320u);
        EXPECT_EQ(be32(20), 180u);
    }
    // Without a design there is nothing to show.
    EXPECT_FALSE(writeExampleThumbnail(LumaProject::create("Empty"), dir.path / "empty.png"));
}

TEST(LumaExampleLibrary, ACheckNamesWhatDoesNotMatch)
{
    TempDir dir;
    const std::string id = "the-reflective-signature";
    {
        // Expectations the stored example does not meet.
        const ExampleCatalog catalog = libraryCopy(dir.path, id, [&](json& c) {
            json& e = entryOf(c, id);
            e["expected"]["metrics"]["ncc"] = 0.5;
            e["expected"]["metrics"]["quality"] = "validation";
        });
        const ExampleCheck c = checkExample(catalog, id);
        EXPECT_FALSE(c.ok);
        const std::string all = joined(c.problems);
        EXPECT_NE(all.find("stored similarity"), std::string::npos) << all;
        EXPECT_NE(all.find("expected 0.5000"), std::string::npos) << all;
        EXPECT_NE(all.find("quality design, expected validation"), std::string::npos) << all;
    }
    {
        // An entry without expectations is not a regression test.
        TempDir other;
        const ExampleCatalog catalog = libraryCopy(other.path, id, [&](json& c) { entryOf(c, id).erase("expected"); });
        const ExampleCheck c = checkExample(catalog, id);
        EXPECT_FALSE(c.ok);
        EXPECT_NE(joined(c.problems).find("no expected metrics"), std::string::npos);
    }
    {
        // A stored project whose design no longer matches its configuration.
        TempDir other;
        const ExampleCatalog catalog = libraryCopy(other.path, id);
        auto loaded = loadLumaProject(other.path / id);
        ASSERT_TRUE(loaded) << loaded.message();
        LumaProject p = loaded.take().project;
        p.projection.distance *= 1.2;
        ASSERT_TRUE(saveLumaFolder(p, other.path / id));
        const ExampleCheck c = checkExample(catalog, id);
        EXPECT_FALSE(c.ok);
        const std::string all = joined(c.problems);
        EXPECT_NE(all.find("the design does not match"), std::string::npos) << all;
        EXPECT_NE(all.find("the simulation does not match"), std::string::npos) << all;
    }
    EXPECT_FALSE(checkExample(library(), "no-such-example").ok);
}

TEST(LumaExampleLibrary, RecipesAndExpectationsAreCheckedWhenTheCatalogueLoads)
{
    TempDir dir;
    auto write = [&](const json& entry) {
        std::ofstream(dir.path / "catalog.json")
            << json{{"format", "lumaforge-example-catalog"}, {"examples", json::array({entry})}}.dump();
        return loadExampleCatalog(dir.path);
    };
    const json base = {{"id", "x"}, {"name", "X"}, {"description", "An example."}, {"status", "in-preparation"}};
    json e = base;
    e["recipe"] = {{"design", json::object()}};
    auto r = write(e);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("recipe"), std::string::npos) << r.message();
    e = base;
    e["expected"] = {{"version", 1}};
    r = write(e);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("expected"), std::string::npos) << r.message();
    e = base;
    e["recipe"] = {{"steps", json::array()}};
    r = write(e);
    ASSERT_TRUE(r) << r.message();
    EXPECT_TRUE(r.value().entries.front().recipe.is_object());

    // Building needs an entry with a recipe; the library rebuild says which is missing.
    EXPECT_FALSE(buildExample(r.value(), "nothing", dir.path / "nothing"));
    const ExampleCatalog real = library();
    auto noRecipe = buildExample(real, "starter-luma", dir.path / "starter");
    ASSERT_FALSE(noRecipe);
    EXPECT_NE(noRecipe.message().find("no recipe"), std::string::npos) << noRecipe.message();
    auto none = rebuildExampleLibrary(dir.path, "nothing");
    EXPECT_FALSE(none);
}

TEST(LumaExampleLibrary, TheSpotsExampleSharesTheLightAsAsked)
{
    const ExampleCatalog catalog = library();
    auto copy = openExampleCopy(catalog, "many-places-at-once");
    ASSERT_TRUE(copy) << copy.message();
    const LumaProject& p = copy.value().project;
    EXPECT_EQ(p.target.kind, "custom");
    EXPECT_EQ(p.target.definition.value("kind", std::string()), "points");
    const json* d = latestDesign(p);
    ASSERT_NE(d, nullptr);
    const json shares = d->value("analysis", json::object()).value("shares", json::array());
    ASSERT_EQ(shares.size(), 3u);
    const double asked[3] = {1.0 / 6.0, 2.0 / 6.0, 3.0 / 6.0};
    for (std::size_t k = 0; k < 3; ++k) {
        EXPECT_NEAR(shares[k].value("asked", 0.0), asked[k], 0.02) << k;
        EXPECT_NEAR(shares[k].value("achieved", 0.0), asked[k], 0.03) << k;
    }
    EXPECT_GT(d->value("analysis", json::object()).value("inSpots", 0.0), 0.8) << "the low floor keeps the light on the spots";
}

TEST(LumaExampleLibrary, TheTwoImagesExampleShowsEachPictureUnderItsOwnLight)
{
    const ExampleCatalog catalog = library();
    auto copy = openExampleCopy(catalog, "one-object-two-images");
    ASSERT_TRUE(copy) << copy.message();
    const LumaProject& p = copy.value().project;
    ASSERT_TRUE(hasConditions(p));
    const json* d = latestDesign(p);
    ASSERT_NE(d, nullptr);
    EXPECT_TRUE(designCurrent(p, *d));
    EXPECT_EQ(d->value("method", std::string()), "multi-condition");
    const json conditions = d->value("conditions", json::array());
    ASSERT_EQ(conditions.size(), 2u);
    for (std::size_t k = 0; k < 2; ++k) {
        SCOPED_TRACE(k);
        const json against = conditions[k].value("nccAgainst", json::array());
        ASSERT_EQ(against.size(), 2u);
        // Each picture is its own target's, not the other's.
        EXPECT_GT(conditions[k].value("ncc", 0.0), 0.75);
        EXPECT_GT(against[k].get<double>() - against[1 - k].get<double>(), 0.5);
        EXPECT_GT(conditions[k].value("efficiency", 0.0), 0.3);
        // The second light's pictures are kept in the project.
        auto images = designImages(p, *d, int(k));
        ASSERT_TRUE(images) << images.message();
    }
    bool separation = false;
    for (const json& l : d->value("analysis", json::object()).value("lines", json::array()))
        if (l.value("id", std::string()) == "separation")
            separation = l.value("value", 0.0) > 0.5;
    EXPECT_TRUE(separation);
}

TEST(LumaExampleLibrary, TheChromaticExampleKeepsItsColourAnalysis)
{
    const ExampleCatalog catalog = library();
    auto copy = openExampleCopy(catalog, "chromatic-light");
    ASSERT_TRUE(copy) << copy.message();
    const LumaProject& p = copy.value().project;
    EXPECT_EQ(p.design.material, "polycarbonate");
    const json* study = nullptr;
    for (const json& h : p.history)
        if (h.value("kind", std::string()) == "study" && h.value("study", std::string()) == "colour")
            study = &h;
    ASSERT_NE(study, nullptr);
    const json channels = study->value("channels", json::array());
    ASSERT_EQ(channels.size(), 3u);
    // Polycarbonate bends blue more than red: the blue ring is the larger, by millimetres.
    EXPECT_GT(channels[2].value("index", 0.0), channels[0].value("index", 0.0) + 0.02);
    EXPECT_GT(channels[2].value("scale", 0.0), channels[0].value("scale", 0.0));
    EXPECT_GT(study->value("lateralColour", 0.0), 0.001);
    EXPECT_LT(study->value("abbe", 0.0), 35.0);
    // The kept study is the analysis of this design: traced again, it gives the same numbers.
    auto again = colourAnalysis(p);
    ASSERT_TRUE(again) << again.message();
    EXPECT_NEAR(again.value().chromatic.lateralColour, study->value("lateralColour", 0.0), 1e-9);
    EXPECT_NE(p.notes.find("The colours, as calculated"), std::string::npos);
}

TEST(LumaAnalysis, SpotSharesCountTheLightAroundEachSpot)
{
    // Two spots on a 1 x 1 m grid of 10 x 10 cells: one cell lit at each, 1 : 3, and a faint glow.
    optics::Raster v(10, 10);
    v.at(2, 2) = 1.0;
    v.at(7, 7) = 3.0;
    const json points = json::array({{{"position", {-0.25, -0.25}}, {"power", 1}, {"radius", 0.05}},
                                     {{"position", {0.25, 0.25}}, {"power", 3}, {"radius", 0.05}}});
    std::vector<double> s = spotShares(v, 1.0, 1.0, points);
    ASSERT_EQ(s.size(), 2u);
    EXPECT_NEAR(s[0], 0.25, 1e-12);
    EXPECT_NEAR(s[1], 0.75, 1e-12);
    // Light far from both spots counts for neither.
    v.at(0, 9) = 4.0;
    s = spotShares(v, 1.0, 1.0, points);
    EXPECT_NEAR(s[0], 1.0 / 8.0, 1e-12);
    EXPECT_NEAR(s[1], 3.0 / 8.0, 1e-12);
    EXPECT_TRUE(spotShares(v, 1.0, 1.0, json::array()).empty());
}

// ---- Rebuilt from their recipes (the "examples" group, t2): each runs the design at design quality.

TEST(LumaExampleRebuild, LightWritesAWord) { checkRebuild("light-writes-a-word"); }
TEST(LumaExampleRebuild, APictureMadeOfLight) { checkRebuild("a-picture-made-of-light"); }
TEST(LumaExampleRebuild, TheSolarSignature) { checkRebuild("the-solar-signature"); }
TEST(LumaExampleRebuild, LaserLightSculptor) { checkRebuild("laser-light-sculptor"); }
TEST(LumaExampleRebuild, TheReflectiveSignature) { checkRebuild("the-reflective-signature"); }
TEST(LumaExampleRebuild, ManyPlacesAtOnce) { checkRebuild("many-places-at-once"); }
TEST(LumaExampleRebuild, OneObjectTwoImages) { checkRebuild("one-object-two-images"); }
TEST(LumaExampleRebuild, ChromaticLight) { checkRebuild("chromatic-light"); }
