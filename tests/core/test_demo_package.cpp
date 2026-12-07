// Demonstration packages (REQ-CHAT-20261128-046, RES-DEMO-030, ADR-000310): a bundled demonstration
// is exported with its definition, configuration (geometry, materials), datasets with their
// provenance, camera bookmarks, notes and the asset manifest; the package is checked and imported
// and loads as the same demonstration; a tampered package, a path leaving it or a link is refused;
// the user's own files and data that may not be passed on are left out without the explicit
// authorization, never named by where they lie; an older demonstration is packaged in the current
// format; an imported package's own components load with it and its uses resolve to them, and a
// component written by a newer Resonant refuses the import (REQ-CHAT-20261204-005).
#include "demo/Demo.h"
#include "demo/DemoComponents.h"
#include "demo/Package.h"

#include <gtest/gtest.h>

#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace resonant::demo;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

const fs::path kSource = RESONANT_SOURCE_DIR;

std::string readText(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

void writeText(const fs::path& file, const std::string& text)
{
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
}

// A fresh folder of the test's own, removed afterwards.
// Where the user's own files are put: outside Resonant's resources (the source tree of a development build), or
// they are resources. The test runner's TMPDIR may be inside the checkout (scripts/run_tests.py scratch_root keeps
// socket paths short), and then the system's /tmp is used (REQ-AUTO-20261202-002).
fs::path outsideResources()
{
    const fs::path temp = fs::weakly_canonical(fs::temp_directory_path());
    const fs::path relative = temp.lexically_relative(fs::weakly_canonical(kSource));
    const bool inside = !relative.empty() && *relative.begin() != "..";
    return inside ? fs::path("/tmp") : temp;
}

struct Scratch {
    fs::path path;
    explicit Scratch(const std::string& name)
        : path(outsideResources() / ("resonant-demo-package-" + name + "-" + std::to_string(::getpid())))
    {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~Scratch() { fs::remove_all(path); }
};

const LoadedDemo& bundled(const DemoLibrary& library, const std::string& id)
{
    const LoadedDemo* d = library.find(id);
    EXPECT_NE(d, nullptr) << id;
    return *d;
}

PackageOptions options()
{
    PackageOptions o;
    o.applicationVersion = "test";
    o.createdUtc = "2026-12-04T00:00:00Z";
    return o;
}

const json* assetAt(const json& manifest, const std::string& path)
{
    for (const char* list : {"assets", "excluded"})
        for (const json& a : manifest[list])
            if (a["path"] == path)
                return &a;
    return nullptr;
}

}  // namespace

TEST(DemoPackage, ABundledDemonstrationIsExportedWithWhatItNeedsAndTheManifestSaysWhatEachFileIs)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    ASSERT_TRUE(library.errors.empty()) << library.errors.front();
    Scratch out("export");
    const fs::path folder = out.path / "demo-l";
    auto plan = planPackage(bundled(library, "demo-l-experiment-to-model"), kSource, library.bookmarks, options());
    ASSERT_TRUE(plan.ok()) << plan.message();
    EXPECT_TRUE(plan.value().needingAuthorization().empty());  // all of it is Resonant's own
    auto written = writePackage(plan.value(), folder);
    ASSERT_TRUE(written.ok()) << written.message();
    const json manifest = json::parse(readText(folder / "package.json"));
    EXPECT_EQ(manifest, written.value());
    EXPECT_EQ(manifest["format"], kPackageFormat);
    EXPECT_EQ(manifest["version"], 1);
    EXPECT_EQ(manifest["demonstration"]["id"], "demo-l-experiment-to-model");
    EXPECT_EQ(manifest["demonstration"]["profileFormat"], 2);
    EXPECT_FALSE(manifest["demonstration"]["profileVersion"].get<std::string>().empty());
    EXPECT_TRUE(manifest["excluded"].empty()) << manifest["excluded"].dump();
    // The parts the request lists, each in it.
    const json* definition = assetAt(manifest, "demos/profiles/demo-l-experiment-to-model.json");
    ASSERT_NE(definition, nullptr);
    EXPECT_EQ((*definition)["role"], "definition");
    ASSERT_NE(assetAt(manifest, "demos/sequences/demo-l-experiment-to-model.json"), nullptr);
    const json* project = assetAt(manifest, "examples/laboratory/c-thermal-slab.resonant");
    ASSERT_NE(project, nullptr);
    EXPECT_EQ((*project)["role"], "configuration");
    for (const char* data : {"examples/laboratory/data/c-thermal-run1.csv", "examples/laboratory/data/c-thermal-run2.csv"}) {
        const json* a = assetAt(manifest, data);
        ASSERT_NE(a, nullptr) << data;
        EXPECT_EQ((*a)["role"], "dataset");
        EXPECT_EQ((*a)["provenance"], "synthetic");  // as the profile states it, never a measurement
    }
    const json* notes = assetAt(manifest, "demos/presenter_notes/demo-l-experiment-to-model.md");
    ASSERT_NE(notes, nullptr);
    EXPECT_EQ((*notes)["role"], "documentation");
    ASSERT_NE(assetAt(manifest, "README.md"), nullptr);
    EXPECT_FALSE(manifest["contents"]["geometry"]["projects"][0]["objects"].empty());
    EXPECT_FALSE(manifest["contents"]["materials"]["projects"][0]["materials"].empty());
    EXPECT_TRUE(manifest["contents"].contains("visualization"));
    EXPECT_TRUE(manifest["contents"].contains("camera"));
    EXPECT_TRUE(manifest["contents"].contains("narration"));
    // Every file: Resonant's own, under its licence, with its size and SHA-256 as written.
    for (const json& a : manifest["assets"]) {
        SCOPED_TRACE(a["path"].get<std::string>());
        EXPECT_EQ(a["origin"], "resources");
        // Resonant's licence as it is now (the LGPL, version 3, since 2026-12-07), not the one it replaced.
        const std::string licence = a["licence"].get<std::string>();
        EXPECT_NE(licence.find("GNU Lesser General Public License, version 3"), std::string::npos) << licence;
        EXPECT_EQ(licence.find("MIT"), std::string::npos) << licence;
        EXPECT_EQ(a["sha256"], sha256OfFile(folder / a["path"].get<std::string>()));
        EXPECT_EQ(a["bytes"], fs::file_size(folder / a["path"].get<std::string>()));
    }
    // A copied file is the same file; nothing names where Resonant lies on this machine.
    EXPECT_EQ(sha256OfFile(folder / "examples/laboratory/data/c-thermal-run1.csv"), sha256OfFile(kSource / "examples/laboratory/data/c-thermal-run1.csv"));
    for (const char* file : {"package.json", "README.md", "demos/profiles/demo-l-experiment-to-model.json"})
        EXPECT_EQ(readText(folder / file).find(kSource.string()), std::string::npos) << file;
    // A package is written into a new or empty folder only.
    EXPECT_NE(writePackage(plan.value(), folder).message().find("not empty"), std::string::npos);
}

TEST(DemoPackage, APackageIsCheckedImportedAndLoadsAsTheSameDemonstration)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    const LoadedDemo& g = bundled(library, "demo-g-experimental-correlation");
    Scratch out("import");
    const fs::path folder = out.path / "package", demonstrations = out.path / "demonstrations";
    ASSERT_TRUE(writePackage(planPackage(g, kSource, library.bookmarks, options()).take(), folder).ok());
    auto check = checkPackage(folder);
    ASSERT_TRUE(check.ok()) << check.message();
    EXPECT_EQ(check.value().demonstration, "demo-g-experimental-correlation");
    EXPECT_TRUE(check.value().warnings.empty());
    // The application's own demonstration keeps its id: a package cannot replace it.
    auto refused = importPackage(folder, demonstrations, {"demo-g-experimental-correlation"}, false);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("has its own demonstration"), std::string::npos) << refused.message();
    // Into a library of its own: the same demonstration, from its folder.
    auto imported = importPackage(folder, demonstrations, {}, false);
    ASSERT_TRUE(imported.ok()) << imported.message();
    EXPECT_EQ(imported.value(), demonstrations / "demo-g-experimental-correlation");
    DemoLibrary mine;
    addImportedDemonstrations(mine, demonstrations);
    ASSERT_TRUE(mine.errors.empty()) << mine.errors.front();
    ASSERT_EQ(mine.demos.size(), 1u);
    const LoadedDemo& copy = mine.demos.front();
    EXPECT_EQ(copy.origin, "imported");
    EXPECT_EQ(copy.root, imported.value());
    EXPECT_EQ(toJson(copy.profile), toJson(g.profile));
    EXPECT_EQ(copy.sequence.steps.size(), g.sequence.steps.size());
    EXPECT_TRUE(fs::exists(copy.root / copy.profile.project));
    EXPECT_TRUE(fs::exists(copy.root / copy.profile.datasets.front().file));
    // Imported once; again only to replace it.
    EXPECT_NE(importPackage(folder, demonstrations, {}, false).message().find("already imported"), std::string::npos);
    EXPECT_TRUE(importPackage(folder, demonstrations, {}, true).ok());
    // Into the library it joins, its id is refused when that library already has it.
    DemoLibrary withBundled = library;
    addImportedDemonstrations(withBundled, demonstrations);
    EXPECT_EQ(withBundled.demos.size(), library.demos.size());
    ASSERT_FALSE(withBundled.errors.empty());
    EXPECT_NE(withBundled.errors.back().find("already in use"), std::string::npos);
    // Exported again, an imported demonstration keeps what its package said about each file.
    auto again = planPackage(copy, kSource, library.bookmarks, options());
    ASSERT_TRUE(again.ok()) << again.message();
    for (const PackageAsset& a : again.value().assets)
        if (a.path == "examples/experiments/rlc_antenna_and_line.s2p") {
            EXPECT_EQ(a.origin, "resources");
            EXPECT_EQ(a.provenance, "synthetic");
            EXPECT_TRUE(a.included);
        }
}

TEST(DemoPackage, ATamperedPackageAPathLeavingItOrALinkIsRefused)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    Scratch out("tamper");
    const fs::path original = out.path / "original";
    ASSERT_TRUE(writePackage(planPackage(bundled(library, "demo-g-experimental-correlation"), kSource, library.bookmarks, options()).take(), original).ok());
    const auto fresh = [&](const std::string& name) {
        const fs::path copy = out.path / name;
        fs::copy(original, copy, fs::copy_options::recursive);
        return copy;
    };
    // A changed file.
    fs::path p = fresh("changed");
    writeText(p / "examples/experiments/rlc_antenna_and_line.s2p", "! not the data the package was written with\n");
    EXPECT_NE(checkPackage(p).message().find("size or SHA-256 differs"), std::string::npos);
    // A missing file.
    p = fresh("missing");
    fs::remove(p / "examples/experiments/rlc_antenna_and_line.s2p");
    EXPECT_NE(checkPackage(p).message().find("listed but missing"), std::string::npos);
    // A path that would leave the package.
    p = fresh("escaping");
    json manifest = json::parse(readText(p / "package.json"));
    manifest["assets"].push_back({{"path", "../outside.txt"}, {"sha256", "x"}, {"bytes", 1}});
    writeText(p / "package.json", manifest.dump(1));
    EXPECT_NE(checkPackage(p).message().find("leave the package"), std::string::npos);
    manifest["assets"].back()["path"] = "/etc/passwd";
    writeText(p / "package.json", manifest.dump(1));
    EXPECT_NE(checkPackage(p).message().find("leave the package"), std::string::npos);
    // A link in place of a file.
    p = fresh("linked");
    fs::remove(p / "demos/presenter_notes/demo-g-experimental-correlation.md");
    fs::create_symlink(kSource / "demos/presenter_notes/demo-g-experimental-correlation.md", p / "demos/presenter_notes/demo-g-experimental-correlation.md");
    EXPECT_NE(checkPackage(p).message().find("symbolic link"), std::string::npos);
    // A file the manifest does not list is reported and never imported; a second profile is refused.
    p = fresh("extra");
    writeText(p / "examples/run-me.sh", "echo not listed\n");
    auto check = checkPackage(p);
    ASSERT_TRUE(check.ok()) << check.message();
    ASSERT_EQ(check.value().warnings.size(), 1u);
    EXPECT_NE(check.value().warnings[0].find("not imported: examples/run-me.sh"), std::string::npos);
    auto imported = importPackage(p, out.path / "demonstrations", {}, false);
    ASSERT_TRUE(imported.ok()) << imported.message();
    EXPECT_FALSE(fs::exists(imported.value() / "examples/run-me.sh"));
    fs::copy_file(p / "demos/profiles/demo-g-experimental-correlation.json", p / "demos/profiles/another.json");
    EXPECT_NE(checkPackage(p).message().find("exactly the demonstration"), std::string::npos);
    // No manifest, or a manifest of a newer package format.
    p = fresh("newer");
    manifest = json::parse(readText(p / "package.json"));
    manifest["version"] = 2;
    writeText(p / "package.json", manifest.dump(1));
    EXPECT_NE(checkPackage(p).message().find("written by a newer Resonant"), std::string::npos);
    EXPECT_NE(checkPackage(out.path / "nothing-here").message().find("no package.json"), std::string::npos);
}

TEST(DemoPackage, TheUsersOwnFilesAndDataThatMayNotBePassedOnNeedTheExplicitAuthorization)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    Scratch out("private");
    // A demonstration that uses the user's own measurement (outside Resonant's resources) and a
    // dataset its profile marks as not redistributable.
    const fs::path own = out.path / "my-lab" / "bench-run-7.csv";
    writeText(own, "# measured on the user's own bench\nfrequency [Hz], magnitude\n1, 2\n");
    json profile = toJson(bundled(library, "demo-g-experimental-correlation").profile);
    profile["id"] = "demo-g-with-my-data";
    profile["datasets"] = {{{"file", own.string()}, {"origin", "measured"}, {"source", "bench 7, 2026-12-01"}},
                           {{"file", "examples/experiments/rlc_antenna_and_line.s2p"}, {"origin", "synthetic"}, {"licence", "example terms: not for redistribution"},
                            {"redistributable", false}}};
    auto p = profileFromJson(profile);
    ASSERT_TRUE(p.ok()) << p.message();
    LoadedDemo demo = bundled(library, "demo-g-experimental-correlation");
    demo.profile = p.take();

    // Without the authorization: listed, left out, and never named by where they lie.
    auto plan = planPackage(demo, kSource, library.bookmarks, options());
    ASSERT_TRUE(plan.ok()) << plan.message();
    EXPECT_EQ(plan.value().needingAuthorization().size(), 2u);
    ASSERT_TRUE(writePackage(plan.value(), out.path / "without").ok());
    const std::string manifestText = readText(out.path / "without/package.json");
    const json manifest = json::parse(manifestText);
    ASSERT_EQ(manifest["excluded"].size(), 2u) << manifest["excluded"].dump();
    const json* mine = assetAt(manifest, "user/bench-run-7.csv");
    ASSERT_NE(mine, nullptr);
    EXPECT_EQ((*mine)["origin"], "user");
    EXPECT_EQ((*mine)["provenance"], "measured");
    EXPECT_NE((*mine)["reason"].get<std::string>().find("authorization"), std::string::npos);
    const json* restricted = assetAt(manifest, "examples/experiments/rlc_antenna_and_line.s2p");
    ASSERT_NE(restricted, nullptr);
    EXPECT_FALSE((*restricted)["redistributable"].get<bool>());
    EXPECT_NE((*restricted)["reason"].get<std::string>().find("not redistributable"), std::string::npos);
    EXPECT_FALSE(fs::exists(out.path / "without/user/bench-run-7.csv"));
    EXPECT_FALSE(fs::exists(out.path / "without/examples/experiments/rlc_antenna_and_line.s2p"));
    EXPECT_FALSE(manifest.contains("authorization"));
    EXPECT_EQ(manifestText.find(out.path.string()), std::string::npos);
    EXPECT_EQ(readText(out.path / "without/README.md").find(out.path.string()), std::string::npos);
    auto check = checkPackage(out.path / "without");
    ASSERT_TRUE(check.ok()) << check.message();
    EXPECT_EQ(check.value().warnings.size(), 2u);  // what the exporter left out, said on import

    // Including them needs the authorization stated, and it is recorded.
    PackageOptions authorized = options();
    authorized.includePrivate = true;
    EXPECT_NE(planPackage(demo, kSource, library.bookmarks, authorized).message().find("authorization stated"), std::string::npos);
    authorized.authorization = "the bench's owner, for the project's partners";
    auto included = planPackage(demo, kSource, library.bookmarks, authorized);
    ASSERT_TRUE(included.ok()) << included.message();
    auto written = writePackage(included.value(), out.path / "with");
    ASSERT_TRUE(written.ok()) << written.message();
    EXPECT_TRUE(written.value()["excluded"].empty());
    EXPECT_EQ(written.value()["authorization"]["statement"], "the bench's owner, for the project's partners");
    EXPECT_EQ(sha256OfFile(out.path / "with/user/bench-run-7.csv"), sha256OfFile(own));
    // The packaged profile names the file where the package holds it.
    const json packaged = json::parse(readText(out.path / "with/demos/profiles/demo-g-with-my-data.json"));
    EXPECT_EQ(packaged["datasets"][0]["file"], "user/bench-run-7.csv");
    EXPECT_EQ(readText(out.path / "with/package.json").find(out.path.string()), std::string::npos);
    auto importedWith = importPackage(out.path / "with", out.path / "demonstrations", {}, false);
    ASSERT_TRUE(importedWith.ok()) << importedWith.message();
    EXPECT_TRUE(fs::exists(importedWith.value() / "user/bench-run-7.csv"));
}

TEST(DemoPackage, AnOlderDemonstrationIsPackagedInTheCurrentFormatAndSaysSo)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    LoadedDemo demo = bundled(library, "demo-g-experimental-correlation");
    auto old = profileFromJson(json::parse(readText(kSource / "tests/data/demos/profile-v1-demo-g-experimental-correlation.json")));
    ASSERT_TRUE(old.ok()) << old.message();
    demo.profile = old.take();
    ASSERT_TRUE(demo.profile.migration.migrated());
    Scratch out("older");
    auto written = writePackage(planPackage(demo, kSource, library.bookmarks, options()).take(), out.path / "p");
    ASSERT_TRUE(written.ok()) << written.message();
    EXPECT_EQ(written.value()["demonstration"]["writtenInProfileFormat"], 1);
    EXPECT_EQ(written.value()["migration"]["from"], 1);
    const json packaged = json::parse(readText(out.path / "p/demos/profiles/demo-g-experimental-correlation.json"));
    EXPECT_EQ(packaged["version"], 2);
    EXPECT_EQ(packaged["datasets"][0]["origin"], "synthetic");
    EXPECT_NE(assetAt(written.value(), "demos/profiles/demo-g-experimental-correlation.json")->value("note", std::string()).find("format 1"),
              std::string::npos);
}

TEST(DemoPackage, TheReusableComponentsASequenceUsesArePackaged)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    LoadedDemo demo = bundled(library, "demo-d-mechanical-resonance");
    Scratch out("components");
    // A component of the user's own, named by a `set` annotation, beside a bundled one a `use` step names.
    const fs::path mine = out.path / "my-components";
    writeText(mine / "my-legend.json", json{{"format", "resonant.demo-component"}, {"version", 1}, {"id", "my-legend"}, {"kind", "annotation-set"},
                                            {"name", "My legend"}, {"annotations", json::array()}}
                                           .dump(1));
    auto extra = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "x"}, {"steps", {
        {{"id", "reveal"}, {"action", "use"}, {"params", {{"component", "orbit-reveal"}, {"with", {{"subject", "ex-me-beam"}}}}}},
        {{"id", "legend"}, {"action", "pause"}, {"params", {{"text", "Look."}}}, {"annotations", {{{"kind", "set"}, {"set", "my-legend"}}}}}}}});
    ASSERT_TRUE(extra.ok()) << extra.message();
    for (const DemoStep& s : extra.value().steps)
        demo.sequence.steps.push_back(s);
    PackageOptions o = options();
    o.componentFolders = {mine};
    auto plan = planPackage(demo, kSource, library.bookmarks, o);
    ASSERT_TRUE(plan.ok()) << plan.message();
    const json manifest = packageManifest(plan.value());
    const json* bundledComponent = assetAt(manifest, "demos/components/orbit-reveal.json");
    ASSERT_NE(bundledComponent, nullptr) << manifest["assets"].dump();
    EXPECT_EQ((*bundledComponent)["role"], "component");
    EXPECT_EQ((*bundledComponent)["origin"], "resources");
    // The user's own component keeps the place the package's components are read from, and needs the authorization.
    const json* own = assetAt(manifest, "demos/components/my-legend.json");
    ASSERT_NE(own, nullptr);
    EXPECT_EQ((*own)["origin"], "user");
    EXPECT_NE((*own).value("reason", std::string()).find("authorization"), std::string::npos);
    EXPECT_EQ(manifest["contents"]["components"].size(), 2u);
}

// REQ-CHAT-20261204-005: a demonstration that uses a component of its author's own is exported (with the
// authorization), imported, and its use resolves to the component that came with it - for it alone.
TEST(DemoPackage, AnImportedPackagesOwnComponentsLoadWithItAndItsUsesResolveToThem)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    LoadedDemo demo = bundled(library, "demo-d-mechanical-resonance");
    demo.profile.id = "demo-d-own-component";
    demo.profile.name = "D. Mechanical resonance, with a turn of its own";
    Scratch out("own-components");
    const fs::path mine = out.path / "my-components";
    const json turn = {{"format", "resonant.demo-component"},
                       {"version", 1},
                       {"id", "my-turn"},
                       {"kind", "camera-sequence"},
                       {"name", "My turn"},
                       {"parameters", {{"subject", {{"description", "what to frame"}}}}},
                       {"steps", {{{"id", "frame"}, {"action", "camera"}, {"params", {{"op", "focus"}, {"object", "${subject}"}, {"seconds", 1}}}},
                                  {{"id", "turn"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 45}, {"seconds", 1}}}}}}};
    writeText(mine / "my-turn.json", turn.dump(1));
    auto extra = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "x"}, {"steps", {
        {{"id", "spin"}, {"action", "use"}, {"params", {{"component", "my-turn"}, {"with", {{"subject", "ex-me-beam"}}}}}}}}});
    ASSERT_TRUE(extra.ok()) << extra.message();
    demo.sequence.steps.push_back(extra.value().steps.front());
    PackageOptions o = options();
    o.componentFolders = {mine};
    o.includePrivate = true;
    o.authorization = "the component's author, to be passed on with the demonstration";
    const fs::path folder = out.path / "package", demonstrations = out.path / "demonstrations";
    ASSERT_TRUE(writePackage(planPackage(demo, kSource, library.bookmarks, o).take(), folder).ok());
    ASSERT_TRUE(fs::exists(folder / "demos" / "components" / "my-turn.json"));
    auto imported = importPackage(folder, demonstrations, {}, false);
    ASSERT_TRUE(imported.ok()) << imported.message();
    DemoLibrary shared;
    addImportedDemonstrations(shared, demonstrations);
    ASSERT_EQ(shared.demos.size(), 1u);
    const LoadedDemo& copy = shared.demos.front();
    EXPECT_EQ(packageComponentFolder(copy), imported.value() / "demos" / "components");

    // The bundled and the user's components alone do not know it; with the package's own, the use resolves.
    ComponentLibrary base;
    loadComponents(base, kSource / "demos" / "components", "bundled");
    ASSERT_TRUE(base.errors.empty()) << base.errors.front();
    auto without = expandComponents(copy.sequence, base);
    ASSERT_FALSE(without.ok());
    EXPECT_NE(without.message().find("my-turn"), std::string::npos) << without.message();
    const ComponentLibrary withOwn = componentLibraryFor(copy, base);
    EXPECT_TRUE(withOwn.errors.empty()) << withOwn.errors.front();
    ASSERT_NE(withOwn.find("my-turn"), nullptr);
    EXPECT_EQ(withOwn.find("my-turn")->origin, "package");
    EXPECT_EQ(withOwn.components.size(), base.components.size() + 1);
    std::vector<ComponentUse> uses;
    auto expanded = expandComponents(copy.sequence, withOwn, &uses);
    ASSERT_TRUE(expanded.ok()) << expanded.message();
    ASSERT_EQ(uses.size(), 1u);
    EXPECT_EQ(uses.front().component, "my-turn");
    EXPECT_EQ(uses.front().origin, "package");
    EXPECT_EQ(uses.front().steps, (std::vector<std::string>{"spin.frame", "spin.turn"}));
    EXPECT_EQ(expanded.value().steps.size(), copy.sequence.steps.size() + 1);
    EXPECT_EQ(expanded.value().steps[expanded.value().steps.size() - 2].params["object"], "ex-me-beam");
    // A bundled demonstration keeps the library as it is.
    EXPECT_EQ(componentLibraryFor(bundled(library, "demo-d-mechanical-resonance"), base).components.size(), base.components.size());

    // A package's own version of a bundled component replaces it for that demonstration only (loaded after the
    // bundled and the user's); a package component that cannot be read is reported with the demonstration.
    writeText(packageComponentFolder(copy) / "orbit-reveal.json",
              json{{"format", "resonant.demo-component"}, {"version", 1}, {"id", "orbit-reveal"}, {"kind", "camera-sequence"}, {"name", "Their orbit"},
                   {"steps", {{{"id", "spin"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 360}, {"seconds", 4}}}}}}}
                  .dump());
    writeText(packageComponentFolder(copy) / "broken.json", "{");
    const ComponentLibrary replaced = componentLibraryFor(copy, base);
    EXPECT_EQ(replaced.find("orbit-reveal")->origin, "package");
    EXPECT_EQ(replaced.find("orbit-reveal")->name, "Their orbit");
    EXPECT_EQ(base.find("orbit-reveal")->origin, "bundled");
    ASSERT_EQ(replaced.errors.size(), 1u);
    EXPECT_NE(replaced.errors.front().find("demo-d-own-component"), std::string::npos) << replaced.errors.front();
    EXPECT_NE(replaced.errors.front().find("broken.json"), std::string::npos) << replaced.errors.front();

    // A package whose component was written by a newer Resonant is refused at import, with the reason.
    json later = turn;
    later["version"] = 2;
    writeText(mine / "my-turn.json", later.dump(1));
    const fs::path newer = out.path / "newer";
    ASSERT_TRUE(writePackage(planPackage(demo, kSource, library.bookmarks, o).take(), newer).ok());
    auto refused = checkPackage(newer);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("demos/components/my-turn.json"), std::string::npos) << refused.message();
    EXPECT_NE(refused.message().find("newer Resonant"), std::string::npos) << refused.message();
    EXPECT_FALSE(importPackage(newer, out.path / "other", {}, false).ok());
}
