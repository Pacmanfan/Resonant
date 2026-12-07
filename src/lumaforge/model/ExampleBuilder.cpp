#include "ExampleBuilder.h"

#include "DesignWorkflow.h"
#include "LumaDesign.h"
#include "LumaForgeService.h"
#include "LumaPackage.h"
#include "LumaScene.h"
#include "LumaVersion.h"
#include "SimulationRecord.h"

#include "optics/ImageFile.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace lumaforge {

namespace fs = std::filesystem;
using nlohmann::json;
namespace optics = resonant::optics;

namespace {

std::string fixed(double v, int decimals)
{
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", decimals, v);
    return buf;
}

std::string readText(const fs::path& path)
{
    std::ifstream in(path);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

// A service reply's result, or its error as a failure.
Result<json> callService(LumaForgeService& service, const std::string& op, const json& args = json::object())
{
    const json reply = service.call(op, args);
    if (!reply.value("ok", false))
        return Result<json>::failure(op + ": " + reply.value("error", json::object()).value("message", std::string("failed")));
    return reply.value("result", json());
}

// The calculated numbers appended to the example's notes, so the notes never disagree with the
// design they describe.
std::string calculatedSection(const json& design)
{
    const json a = design.value("analysis", json::object());
    std::string s = "\n\n## As calculated\n\n";
    s += "LumaForge " + std::string(kLumaForgeVersion) + " calculated this example at " + design.value("quality", std::string()) +
         " quality (" + design.value("fidelity", std::string()) + " fidelity of the optical engine) and checked it by an independent "
         "forward simulation:\n\n";
    s += "- verdict: " + a.value("verdict", std::string()) + " (" + a.value("headline", std::string()) + ")\n";
    for (const json& l : a.value("lines", json::array()))
        s += "- " + l.value("label", std::string()) +
             (l.value("id", std::string()) == "robustness" ? std::string(" (the similarity's drop in the worst small misalignment traced)")
                                                          : std::string()) +
             ": " + l.value("shown", std::string()) +
             (l.value("rating", std::string()).empty() ? std::string() : " (" + l.value("rating", std::string()) + ")") + "\n";
    const json surface = design.value("surface", json::object());
    s += "- the optic: relief " + fixed(1000.0 * surface.value("sag", 0.0), 2) + " mm, steepest slope " +
         fixed(std::atan(surface.value("maxSlope", 0.0)) * 180.0 / M_PI, 0) + "°\n";
    s += "\nStep 5 shows these with what each means, and the Comparison tab the target beside the simulated image.\n";
    return s;
}

// A kept study's numbers, appended to the notes after the design's (the recipe's "studies").
std::string studySection(const json& study)
{
    const std::string kind = study.value("study", std::string());
    std::string s;
    if (kind == "colour") {
        s = "\n## The colours, as calculated\n\nThe experiment workspace's colour analysis (Design > Experiment Workspace > Colour), kept "
            "with the project:\n\n";
        for (const json& c : study.value("channels", json::array()))
            s += "- " + fixed(1e9 * c.value("wavelength", 0.0), 0) + " nm: refractive index " + fixed(c.value("index", 0.0), 4) +
                 ", similarity " + fixed(c.value("ncc", 0.0), 2) + ", size " + fixed(c.value("scale", 1.0), 4) + " of the reference\n";
        s += "- the colours' pictures differ in size by " + fixed(1000.0 * study.value("lateralColour", 0.0), 2) + " mm and their centres by " +
             fixed(1000.0 * study.value("centroidSpread", 0.0), 2) + " mm; the material's Abbe number is " + fixed(study.value("abbe", 0.0), 1) +
             "\n- under white light the similarity is " + fixed(study.value("whiteNcc", 0.0), 2) + "\n";
    } else if (kind == "robustness") {
        s = "\n## Its robustness, as calculated\n\n" + study.value("summary", std::string()) + "\n";
    }
    return s;
}

}  // namespace

json ExampleMetrics::toJson() const
{
    return {{"ncc", ncc}, {"ssim", ssim}, {"efficiency", efficiency}, {"blankNcc", blankNcc}, {"verdict", verdict}, {"quality", quality}};
}

ExampleMetrics ExampleMetrics::fromJson(const json& j)
{
    ExampleMetrics m;
    m.ncc = j.value("ncc", 0.0);
    m.ssim = j.value("ssim", 0.0);
    m.efficiency = j.value("efficiency", 0.0);
    m.blankNcc = j.value("blankNcc", 0.0);
    m.verdict = j.value("verdict", std::string());
    m.quality = j.value("quality", std::string());
    return m;
}

ExampleMetrics exampleMetrics(const json& design)
{
    const json a = design.value("analysis", json::object());
    ExampleMetrics m;
    m.ncc = a.value("metrics", json::object()).value("ncc", 0.0);
    m.ssim = a.value("metrics", json::object()).value("ssim", 0.0);
    m.efficiency = a.value("efficiency", 0.0);
    m.blankNcc = a.value("blankMetrics", json::object()).value("ncc", 0.0);
    m.verdict = a.value("verdict", std::string());
    m.quality = design.value("quality", std::string());
    return m;
}

json ExampleExpectation::toJson() const
{
    return {{"version", version},
            {"metrics", metrics.toJson()},
            {"tolerance", {{"ncc", toleranceNcc}, {"ssim", toleranceSsim}, {"efficiency", toleranceEfficiency}}}};
}

ExampleExpectation ExampleExpectation::fromJson(const json& j)
{
    ExampleExpectation e;
    e.version = j.value("version", 1);
    e.metrics = ExampleMetrics::fromJson(j.value("metrics", json::object()));
    const json t = j.value("tolerance", json::object());
    e.toleranceNcc = t.value("ncc", e.toleranceNcc);
    e.toleranceSsim = t.value("ssim", e.toleranceSsim);
    e.toleranceEfficiency = t.value("efficiency", e.toleranceEfficiency);
    return e;
}

Status writeExampleThumbnail(const LumaProject& project, const fs::path& png, int width, int height)
{
    const json* design = latestDesign(project);
    if (!design)
        return Status::failure("the example has no design to show");
    auto images = designImages(project, *design);
    if (!images)
        return Status::failure(images.message());
    const DesignImages& im = images.value();
    if (im.nx <= 0 || im.ny <= 0 || im.width <= 0 || im.height <= 0)
        return Status::failure("the design's simulation has no image");
    // The image's rectangle fitted into the thumbnail, sampled bilinearly from the cells.
    const double aspect = im.width / im.height;
    double w = width, h = width / aspect;
    if (h > height) {
        h = height;
        w = height * aspect;
    }
    const double x0 = 0.5 * (width - w), y0 = 0.5 * (height - h);
    optics::Raster out(width, height);
    double peak = 0;
    for (double v : im.validated)
        peak = std::max(peak, v);
    auto cell = [&](int i, int j) {
        i = std::clamp(i, 0, im.nx - 1);
        j = std::clamp(j, 0, im.ny - 1);
        return im.validated[std::size_t(j) * im.nx + i];
    };
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const double u = (x + 0.5 - x0) / w, v = (y + 0.5 - y0) / h;
            if (u < 0 || u > 1 || v < 0 || v > 1)
                continue;
            const double fi = u * im.nx - 0.5, fj = v * im.ny - 0.5;
            const int i = int(std::floor(fi)), j = int(std::floor(fj));
            const double a = fi - i, b = fj - j;
            out.at(x, y) = (1 - a) * (1 - b) * cell(i, j) + a * (1 - b) * cell(i + 1, j) + (1 - a) * b * cell(i, j + 1) + a * b * cell(i + 1, j + 1);
        }
    std::error_code ec;
    if (png.has_parent_path())
        fs::create_directories(png.parent_path(), ec);
    return optics::writeGrayPng(png.string(), out, peak);
}

Result<BuiltExample> buildExample(const ExampleCatalog& catalog, const std::string& id, const fs::path& folder, const fs::path& thumbnail)
{
    using R = Result<BuiltExample>;
    const auto start = std::chrono::steady_clock::now();
    const ExampleEntry* entry = catalog.find(id);
    if (!entry)
        return R::failure("there is no example '" + id + "'");
    if (!entry->recipe.is_object())
        return R::failure("the example '" + id + "' has no recipe");
    const json& recipe = entry->recipe;

    LumaForgeService service;  // no example library: the project is an ordinary new design
    if (auto r = callService(service, "project.new", {{"name", entry->name}}); !r)
        return R::failure(r.message());
    for (const json& step : recipe["steps"]) {
        if (step.contains("importImage")) {
            const fs::path picture = catalog.root / step["importImage"].get<std::string>();
            if (auto r = callService(service, "target.importImage", {{"path", picture.string()}}); !r)
                return R::failure(r.message());
            continue;
        }
        if (auto r = callService(service, "workflow.update", step); !r)
            return R::failure(r.message());
    }
    for (int s = 1; s <= 4; ++s)
        if (auto r = callService(service, "workflow.confirm", {{"stage", s}}); !r)
            return R::failure(r.message());
    auto run = callService(service, "design.run", recipe.value("design", json::object()));
    if (!run)
        return R::failure(id + ": " + run.message());
    const json design = run.value().value("design", json::object());

    std::string notes;
    if (recipe.contains("notes")) {
        const fs::path notesFile = catalog.root / recipe["notes"].get<std::string>();
        notes = readText(notesFile);
        if (notes.empty())
            return R::failure("the example's notes " + notesFile.string() + " are missing or empty");
    }
    while (!notes.empty() && (notes.back() == '\n' || notes.back() == ' '))
        notes.pop_back();
    notes += calculatedSection(design);
    // Studies of the designed optic kept with the example (the experiment workspace's).
    for (const json& kind : recipe.value("studies", json::array())) {
        auto study = callService(service, "study." + kind.get<std::string>(), {{"quality", "preview"}, {"record", true}});
        if (!study)
            return R::failure(id + ": " + study.message());
        json kept = study.value();
        kept["study"] = kind.get<std::string>();
        notes += studySection(kept);
    }
    if (auto r = callService(service, "project.setNotes", {{"text", notes}}); !r)
        return R::failure(r.message());

    std::error_code ec;
    fs::remove_all(folder, ec);
    if (auto r = callService(service, "project.save", {{"path", folder.string()}, {"folder", true}}); !r)
        return R::failure(r.message());
    if (!thumbnail.empty())
        if (Status s = writeExampleThumbnail(service.project(), thumbnail); !s)
            return R::failure("the thumbnail: " + s.message());

    BuiltExample b;
    b.id = id;
    b.folder = folder;
    b.designId = design.value("id", std::string());
    b.metrics = exampleMetrics(design);
    b.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return b;
}

Result<std::vector<BuiltExample>> rebuildExampleLibrary(const fs::path& root, const std::string& only)
{
    using R = Result<std::vector<BuiltExample>>;
    auto catalog = loadExampleCatalog(root);
    if (!catalog)
        return R::failure(catalog.message());
    // Ordered, so that rewriting the catalogue keeps its hand-written order of keys.
    nlohmann::ordered_json document = nlohmann::ordered_json::parse(readText(root / "catalog.json"), nullptr, false);
    if (document.is_discarded())
        return R::failure("the example catalogue is not valid JSON");
    std::vector<BuiltExample> built;
    for (const ExampleEntry& e : catalog.value().entries) {
        if (!e.recipe.is_object() || (!only.empty() && e.id != only))
            continue;
        const std::string thumbnail = "thumbnails/" + e.id + ".png";
        auto b = buildExample(catalog.value(), e.id, root / e.id, root / thumbnail);
        if (!b)
            return R::failure(e.id + ": " + b.message());
        ExampleExpectation expectation = e.expected.is_object() ? ExampleExpectation::fromJson(e.expected) : ExampleExpectation();
        if (e.expected.is_object() && expectation.metrics.toJson() != b.value().metrics.toJson())
            ++expectation.version;  // new expected values: a new version of the expectation
        expectation.metrics = b.value().metrics;
        for (nlohmann::ordered_json& j : document["examples"])
            if (j.value("id", std::string()) == e.id) {
                j["folder"] = e.id;
                j["thumbnail"] = thumbnail;
                j["status"] = "available";
                j["statusNote"] = "";
                j["expected"] = nlohmann::ordered_json::parse(expectation.toJson().dump());
            }
        built.push_back(b.take());
    }
    if (built.empty())
        return R::failure(only.empty() ? std::string("no example has a recipe") : "there is no example '" + only + "' with a recipe");
    std::ofstream out(root / "catalog.json");
    if (!(out << document.dump(2) << "\n"))
        return R::failure("cannot write catalog.json");
    return built;
}

json ExampleCheck::toJson() const
{
    json j = {{"id", id}, {"ok", ok}, {"problems", problems}, {"stored", stored.toJson()}, {"expected", expected.toJson()}};
    if (wasRebuilt)
        j["rebuilt"] = rebuilt.toJson();
    return j;
}

ExampleCheck checkExample(const ExampleCatalog& catalog, const std::string& id, const fs::path& rebuildInto)
{
    ExampleCheck c;
    c.id = id;
    auto problem = [&](std::string what) {
        c.ok = false;
        c.problems.push_back(std::move(what));
    };
    const ExampleEntry* entry = catalog.find(id);
    if (!entry) {
        problem("there is no example '" + id + "'");
        return c;
    }
    if (!entry->expected.is_object())
        problem("the catalogue has no expected metrics for it");
    c.expected = ExampleExpectation::fromJson(entry->expected.is_object() ? entry->expected : json::object());
    auto compare = [&](const ExampleMetrics& m, const std::string& which) {
        const ExampleMetrics& x = c.expected.metrics;
        if (std::abs(m.ncc - x.ncc) > c.expected.toleranceNcc)
            problem(which + " similarity " + fixed(m.ncc, 4) + ", expected " + fixed(x.ncc, 4) + " ± " + fixed(c.expected.toleranceNcc, 3));
        if (std::abs(m.ssim - x.ssim) > c.expected.toleranceSsim)
            problem(which + " structural similarity " + fixed(m.ssim, 4) + ", expected " + fixed(x.ssim, 4) + " ± " +
                    fixed(c.expected.toleranceSsim, 3));
        if (std::abs(m.efficiency - x.efficiency) > c.expected.toleranceEfficiency)
            problem(which + " light in the image " + fixed(m.efficiency, 4) + ", expected " + fixed(x.efficiency, 4) + " ± " +
                    fixed(c.expected.toleranceEfficiency, 3));
        if (m.quality != x.quality)
            problem(which + " quality " + m.quality + ", expected " + x.quality);
    };

    // The stored example: complete and current.
    auto copy = openExampleCopy(catalog, id);
    if (!copy) {
        problem(copy.message());
        return c;
    }
    const LumaProject& p = copy.value().project;
    if (!p.target.hasContent())
        problem("no target");
    if (p.light.preset.empty())
        problem("no light");
    if (p.design.material.empty())
        problem("no material");
    if (p.notes.empty())
        problem("no notes (explanation and instructions)");
    auto assembly = projectAssembly(p);
    if (!assembly || isBlank(assembly.value()))
        problem("the optic is not a designed one");
    const json* design = latestDesign(p);
    if (!design) {
        problem("no design");
    } else {
        if (!design->value("validated", false))
            problem("the design is not validated by forward simulation");
        if (!designCurrent(p, *design))
            problem("the design does not match the example's configuration");
        if (auto images = designImages(p, *design); !images)
            problem("the design's grids: " + images.message());
        c.stored = exampleMetrics(*design);
        compare(c.stored, "stored");
    }
    const json* run = latestSimulation(p);
    if (!run)
        problem("no forward simulation");
    else if (!simulationCurrent(p, *run))
        problem("the simulation does not match the example's configuration");
    if (!evaluateWorkflow(p).stages[4].complete)
        problem("step 5 is not complete");

    // Built again from its recipe.
    if (!rebuildInto.empty()) {
        auto b = buildExample(catalog, id, rebuildInto);
        if (!b) {
            problem("rebuilding: " + b.message());
        } else {
            c.rebuilt = b.value().metrics;
            c.wasRebuilt = true;
            compare(c.rebuilt, "rebuilt");
            if (c.rebuilt.verdict != c.expected.metrics.verdict)
                problem("rebuilt verdict " + c.rebuilt.verdict + ", expected " + c.expected.metrics.verdict);
        }
    }
    return c;
}

}  // namespace lumaforge
