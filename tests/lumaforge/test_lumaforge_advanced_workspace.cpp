// The Advanced Workspace's analyses (REQ-CHAT-20261206-029; prompt §25.2, RES-LUMA-026,
// RES-LUMA-038, RES-LUMA-039): the element plane, its frequency domain, the propagation with the
// numerical controls chosen, the focal region and the material's dispersion, each the engine's
// wave optics on the design (DiffractiveAnalysis.h); the inverse design's iterations as a design
// field; the feasibility overlay; every operation of the service documented in API.md; and a
// project that still calculates the same after its folder is moved.
#include "DiffractiveAnalysis.h"
#include "DiffractiveDesign.h"
#include "DiffractiveOperations.h"
#include "LumaForgeService.h"
#include "fabrication/ProcessFeasibility.h"

#include <gtest/gtest.h>

#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

using namespace lumaforge;
using nlohmann::json;
namespace fs = std::filesystem;
namespace fab = resonant::fabrication;

namespace {

struct TempDir {
    fs::path path;
    TempDir() : path(fs::temp_directory_path() / ("lumaforge-advanced-" + std::to_string(::getpid()) + "-" + std::to_string(std::rand())))
    {
        fs::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

json ok(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump().substr(0, 800);
    return reply.value("result", json());
}

std::string errorMessage(const json& reply) { return reply.value("error", json::object()).value("message", std::string()); }

json viewById(const json& views, const std::string& id)
{
    for (const json& v : views)
        if (v.value("id", std::string()) == id)
            return v;
    return json();
}

std::set<std::string> viewIds(const json& views)
{
    std::set<std::string> ids;
    for (const json& v : views)
        ids.insert(v.value("id", std::string()));
    return ids;
}

DiffractiveDesign focusDesign()
{
    DiffractiveDesign d;
    d.goal = "focus";
    d.focalLength = 0.05;
    d.aperture = 1e-3;
    d.levels = 4;
    return d;
}

json analyse(const std::string& op, json args, const DiffractiveDesign& d)
{
    auto r = diffractiveAnalysisOperation(op, args, d.toJson());
    EXPECT_TRUE(r.has_value()) << op;
    if (!r)
        return json();
    EXPECT_TRUE(*r) << op << ": " << r->message();
    return *r ? r->value() : json();
}

std::string refusal(const std::string& op, json args, const DiffractiveDesign& d)
{
    auto r = diffractiveAnalysisOperation(op, args, d.toJson());
    if (!r || *r)
        return {};
    return r->message();
}

}  // namespace

// The element plane of the default grating (10°, eight levels in PMMA at 633 nm): a pure phase
// element passes all the light, its eight levels span 7/8 of a wave, and the relief is inspected.
TEST(LumaDiffractiveService, TheElementPlaneIsTheSimulationsOwnSampling)
{
    DiffractiveDesign d;
    const json e = analyse("diffractive.element", {{"values", true}}, d);
    EXPECT_EQ(e["layout"], "periodic");
    EXPECT_FALSE(e["mask"].get<bool>());
    EXPECT_NEAR(e["transmittance"].get<double>(), 1.0, 1e-9);
    EXPECT_NEAR(e["opaqueShare"].get<double>(), 0.0, 1e-12);
    const double span = e["phaseRange"]["maximum"].get<double>() - e["phaseRange"]["minimum"].get<double>();
    EXPECT_NEAR(span, 2.0 * M_PI * 7.0 / 8.0, 0.05);
    EXPECT_TRUE(e["relief"].contains("summary")) << e["relief"].dump();
    for (const char* id : {"incident", "phase", "amplitude", "leaving-phase"})
        EXPECT_TRUE(viewIds(e["views"]).count(id)) << id;
    const json phase = viewById(e["views"], "phase");
    EXPECT_EQ(phase["values"].size(), phase["nx"].get<std::size_t>() * phase["ny"].get<std::size_t>());
    // A view read back from its JSON is the same view (the window draws what the operation returns).
    const DemoView back = demoViewFromJson(phase);
    EXPECT_EQ(back.id, "phase");
    EXPECT_EQ(back.values.size(), phase["values"].size());
    EXPECT_DOUBLE_EQ(back.dx, phase["dx"].get<double>());
    // Without values, none are sent.
    const json slim = analyse("diffractive.element", json::object(), d);
    EXPECT_FALSE(viewById(slim["views"], "phase").contains("values"));
}

// The frequency domain: the grating's light leaves at sin θ = λ/p = sin 10°, with most of the
// power (an eight-level staircase sends 95 % into its first order).
TEST(LumaDiffractiveService, TheSpectrumFindsTheGratingsOrder)
{
    DiffractiveDesign d;
    const json s = analyse("diffractive.spectrum", json::object(), d);
    ASSERT_FALSE(s["peaks"].empty());
    const json& first = s["peaks"][0];
    EXPECT_NEAR(first["alpha"].get<double>(), std::sin(d.deflection), 0.01);
    EXPECT_NEAR(first["beta"].get<double>(), 0.0, 0.01);
    EXPECT_GT(first["share"].get<double>(), 0.85);
    EXPECT_LT(first["share"].get<double>(), 1.0 + 1e-9);
    EXPECT_GE(s["evanescentShare"].get<double>(), 0.0);
    EXPECT_LT(s["bandEdgeShare"].get<double>(), 0.01);
    EXPECT_EQ(s["padding"], 1);  // a periodic tile is not padded
    EXPECT_TRUE(viewIds(s["views"]).count("far-field")) << s["views"].dump().substr(0, 300);
}

// Propagation with the numerical controls chosen: to the focus the zone plate concentrates the
// light on the axis; the engine's checks come back with their numbers; a method the engine
// rejects for the distance is refused with its reason unless an unreliable result is accepted.
TEST(LumaDiffractiveService, PropagationTakesTheControlsChosenAndReportsTheEnginesChecks)
{
    const DiffractiveDesign d = focusDesign();
    // Padded too little for the distance, the engine refuses and says how much is needed.
    const std::string tooLittle = refusal("diffractive.propagate", {{"distance", d.focalLength}, {"padding", 2}}, d);
    EXPECT_NE(tooLittle.find("padding"), std::string::npos) << tooLittle;
    // The padding the engine recommends (none given).
    const json p = analyse("diffractive.propagate", {{"distance", d.focalLength}, {"values", true}}, d);
    EXPECT_TRUE(p["diagnostics"]["reliable"].get<bool>()) << p["diagnostics"].dump();
    EXPECT_FALSE(p["diagnostics"]["checks"].empty());
    EXPECT_FALSE(p["recommendation"].value("reason", std::string()).empty());
    EXPECT_GT(p["diagnostics"]["grid"]["nx"].get<std::size_t>(), p["output"]["nx"].get<std::size_t>());  // padded, then cropped
    const double in = p["diagnostics"]["inputPower"].get<double>(), out = p["diagnostics"]["outputPower"].get<double>();
    EXPECT_GT(in, 0.0);
    EXPECT_NEAR(out + p["diagnostics"]["outsideWindowPower"].get<double>(), in, 0.02 * in);
    const json irradiance = viewById(p["views"], "irradiance");
    ASSERT_FALSE(irradiance.is_null()) << p["views"].dump().substr(0, 300);
    // The brightest sample lies at the centre (the focus on the axis).
    const std::size_t nx = irradiance["nx"].get<std::size_t>(), ny = irradiance["ny"].get<std::size_t>();
    const std::vector<double> v = irradiance["values"].get<std::vector<double>>();
    ASSERT_EQ(v.size(), nx * ny);
    const std::size_t peak = static_cast<std::size_t>(std::max_element(v.begin(), v.end()) - v.begin());
    EXPECT_NEAR(static_cast<double>(peak % nx), static_cast<double>(nx) / 2.0, 0.03 * static_cast<double>(nx));
    EXPECT_NEAR(static_cast<double>(peak / nx), static_cast<double>(ny) / 2.0, 0.03 * static_cast<double>(ny));

    // Fraunhofer 1 mm behind the element: refused with the engine's reason; accepted, marked unreliable.
    const std::string why = refusal("diffractive.propagate", {{"distance", 1e-3}, {"method", "fraunhofer"}}, d);
    EXPECT_FALSE(why.empty());
    const json forced = analyse("diffractive.propagate", {{"distance", 1e-3}, {"method", "fraunhofer"}, {"acceptUnreliable", true}}, d);
    EXPECT_FALSE(forced["diagnostics"]["reliable"].get<bool>());
    EXPECT_EQ(forced["method"], "fraunhofer");

    // Into a lens's focal plane.
    const json lens = analyse("diffractive.propagate", {{"lens", true}, {"focalLength", 0.1}}, d);
    EXPECT_TRUE(lens["request"]["lens"].get<bool>());
    EXPECT_NE(refusal("diffractive.propagate", {{"method", "no-such-method"}, {"distance", 0.01}}, d), "");
    EXPECT_NE(refusal("diffractive.propagate", json::object(), d), "");  // a distance is needed
}

// The focal region: the axial scan finds the zone plate's focus at its focal length.
TEST(LumaDiffractiveService, TheFocalRegionFindsTheFocus)
{
    const DiffractiveDesign d = focusDesign();
    const json f = analyse("diffractive.focalRegion", {{"count", 61}}, d);
    EXPECT_NEAR(f["axis"]["peakDistance"].get<double>(), d.focalLength, 0.05 * d.focalLength);
    EXPECT_DOUBLE_EQ(f["from"].get<double>(), 0.5 * d.focalLength);
    EXPECT_DOUBLE_EQ(f["to"].get<double>(), 1.5 * d.focalLength);
    const std::set<std::string> ids = viewIds(f["views"]);
    EXPECT_EQ(ids.size(), 2u);
    // A grating has no focus: its range must be given.
    DiffractiveDesign g;
    EXPECT_NE(refusal("diffractive.focalRegion", json::object(), g), "");
    EXPECT_NE(refusal("diffractive.focalRegion", {{"from", 0.02}, {"to", 0.01}}, d), "");
}

// The material's dispersion from the engine's catalogue: PMMA's index at 589 nm (1.4906 from
// the catalogue's own formula) and the depth of one wave of phase λ/(n − 1).
TEST(LumaDiffractiveService, TheMaterialIsTheEnginesCatalogue)
{
    DiffractiveDesign d;
    const json m = analyse("materials.dispersion", {{"wavelength", 589e-9}}, d);
    EXPECT_EQ(m["material"]["id"], "pmma");
    const double n = m["at"]["n"].get<double>();
    EXPECT_NEAR(n, 1.4906, 0.002);
    EXPECT_NEAR(m["oneWaveDepth"].get<double>(), 589e-9 / (n - 1.0), 1e-12);
    EXPECT_EQ(m["n"].size(), 81u);
    EXPECT_FALSE(m["material"].value("source", std::string()).empty());
    // A reflective element: λ/2n₀, whatever the material.
    DiffractiveDesign r = d;
    r.mode = "reflection";
    EXPECT_NEAR(analyse("materials.dispersion", {{"wavelength", 600e-9}}, r)["oneWaveDepth"].get<double>(), 300e-9, 1e-15);
    // Without a design or a material: the catalogue.
    auto list = diffractiveAnalysisOperation("materials.dispersion", json::object(), json());
    ASSERT_TRUE(list && *list);
    EXPECT_GE(list->value()["materials"].size(), 5u);
    EXPECT_NE(refusal("materials.dispersion", {{"material", "unobtainium"}}, d).find("catalogue"), std::string::npos);
}

// The analyses refuse what they cannot answer: an inverse design not yet calculated, a
// structural colour.
TEST(LumaDiffractiveService, TheAnalysesRefuseWhatHasNoElementYet)
{
    DiffractiveDesign shaper;
    shaper.goal = "beam-shape";
    shaper.beam = "gaussian";
    shaper.beamWaist = 0.5e-3;
    shaper.aperture = 3e-3;
    shaper.focalLength = 0.2;
    shaper.samples = 64;
    shaper.levels = 0;
    shaper.shape.kind = "top-hat";
    shaper.shape.radius = 0.5e-3;
    EXPECT_NE(refusal("diffractive.element", json::object(), shaper).find("calculate the design first"), std::string::npos);
    EXPECT_NE(refusal("diffractive.spectrum", json::object(), shaper).find("calculate the design first"), std::string::npos);
    DiffractiveDesign colour;
    colour.goal = "structural-colour";
    EXPECT_NE(refusal("diffractive.element", json::object(), colour).find("structural-colour"), std::string::npos);
}

// The inverse design's iterations: absent unless set (a design without it keeps its text and its
// fingerprint), 5..2000, part of the design's key, and used: fewer iterations converge less.
TEST(LumaDiffractiveService, TheInverseDesignsIterationsAreADesignField)
{
    DiffractiveDesign d;
    d.goal = "beam-shape";
    d.beam = "gaussian";
    d.beamWaist = 0.5e-3;
    d.aperture = 3e-3;
    d.focalLength = 0.2;
    d.samples = 64;
    d.levels = 0;
    d.shape.kind = "top-hat";
    d.shape.radius = 0.5e-3;
    EXPECT_FALSE(d.toJson()["target"].contains("iterations"));
    const std::string key = beamShapeKey(d);
    DiffractiveDesign few = d;
    few.iterations = 5;
    EXPECT_EQ(few.toJson()["target"]["iterations"], 5);
    EXPECT_NE(beamShapeKey(few), key);
    auto back = diffractiveDesignFromJson(few.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().iterations, 5);
    DiffractiveDesign bad = d;
    bad.iterations = 3;
    EXPECT_FALSE(validateDiffractiveDesign(bad));
    bad.iterations = 2001;
    EXPECT_FALSE(validateDiffractiveDesign(bad));

    // Designed (a full calculation: a preview keeps no design), the iterations are those asked.
    auto quick = simulateDiffractive(few);
    ASSERT_TRUE(quick) << quick.message();
    auto full = simulateDiffractive(d);
    ASSERT_TRUE(full) << full.message();
    ASSERT_TRUE(quick.value().designed.has_value());
    ASSERT_TRUE(full.value().designed.has_value());
    EXPECT_EQ(quick.value().designed->designKey, beamShapeKey(few));
    EXPECT_TRUE(beamShapeDesigned(*quick.value().designed));
    const double run = quick.value().metrics.value("iterations", 0.0), standard = full.value().metrics.value("iterations", 0.0);
    EXPECT_GT(run, 0.0);
    EXPECT_LT(run, standard);
    EXPECT_LE(run, 2.0 * 5.0 + 1.0);  // at most the asked iterations in each of auto's stages, and the start

    // The designed element is then analysable.
    const json e = analyse("diffractive.element", json::object(), *full.value().designed);
    EXPECT_EQ(e["layout"], "aperture");
}

// The feasibility overlay: where the process changes the relief, as made − as designed, in nm,
// beside the two reliefs; zero where the process leaves the relief alone.
TEST(LumaDiffractiveService, TheFeasibilityOverlayShowsWhereTheProcessChangesTheRelief)
{
    DiffractiveDesign d;
    const auto library = fab::genericProcessProfiles();
    ASSERT_FALSE(library.empty());
    auto a = assessFabrication(d, library.front(), library, true);
    ASSERT_TRUE(a) << a.message();
    const DemoView& change = a.value().madeChange;
    ASSERT_FALSE(change.values.empty());
    EXPECT_EQ(change.kind, "difference");
    EXPECT_EQ(change.unit, "nm");
    EXPECT_EQ(change.values.size(), change.nx * change.ny);
    const json j = a.value().toJson(true);
    ASSERT_EQ(j["views"].size(), 3u);
    EXPECT_EQ(j["views"][2]["id"], "process-change");

    // The overlay of identical reliefs is zero everywhere; of a raised relief, the rise.
    auto relief = diffractiveRelief(d, true);
    ASSERT_TRUE(relief) << relief.message();
    const DemoView same = reliefChangeView(relief.value(), relief.value());
    ASSERT_FALSE(same.values.empty());
    for (double v : same.values)
        EXPECT_DOUBLE_EQ(v, 0.0);
    fab::MicroRelief raised = relief.value();
    for (double& h : raised.height)
        h += 10e-9;
    for (double v : reliefChangeView(relief.value(), raised).values)
        EXPECT_NEAR(v, 10.0, 1e-6);
    // The relief read back from its picture (the Playground's 3D surface): the same grid and heights.
    const DemoView shown = reliefView(relief.value(), "relief", "The relief");
    const fab::MicroRelief back = reliefFromView(shown);
    ASSERT_EQ(back.nx, shown.nx);
    EXPECT_NEAR(back.dx * static_cast<double>(back.nx), relief.value().dx * static_cast<double>(relief.value().nx),
                relief.value().dx * 2.0);
    const auto [lo, hi] = std::minmax_element(relief.value().height.begin(), relief.value().height.end());
    EXPECT_NEAR(*std::max_element(back.height.begin(), back.height.end()), *hi - *lo, 1e-12);
    EXPECT_TRUE(reliefFromView(change).height.empty());  // not a relief
    fab::MicroRelief other = relief.value();
    other.nx /= 2;
    other.height.resize(other.nx * other.ny);
    EXPECT_TRUE(reliefChangeView(relief.value(), other).values.empty());
}

// Through the service: the operations are listed with their access, work on the open project's
// design, and every operation the service lists is documented in docs/lumaforge/API.md (prompt §27).
TEST(LumaDiffractiveService, TheAnalysesAreServiceOperationsAndEveryOperationIsDocumented)
{
    LumaForgeService service;
    const json described = ok(service.call("service.describe"));
    std::set<std::string> names;
    for (const json& o : described["operations"])
        names.insert(o.value("name", std::string()));
    for (const OperationInfo& o : diffractiveAnalysisOperations())
        EXPECT_TRUE(names.count(o.name)) << o.name;
    EXPECT_EQ(operationAccess("diffractive.element"), "execute");
    EXPECT_EQ(operationAccess("diffractive.propagate"), "execute");
    EXPECT_EQ(operationAccess("materials.dispersion"), "read");

    ok(service.call("project.new", {{"name", "Zone plate"}, {"kind", "diffractive"}}));
    json design = ok(service.call("diffractive.get"))["design"];
    design["goal"] = "focus";
    ok(service.call("diffractive.set", {{"design", design}}));
    const json element = ok(service.call("diffractive.element"));
    EXPECT_EQ(element["layout"], "aperture");
    EXPECT_EQ(element["design"]["goal"], "focus");
    const json material = ok(service.call("materials.dispersion"));
    EXPECT_EQ(material["material"]["id"], "pmma");
    EXPECT_NE(errorMessage(service.call("diffractive.propagate", {{"distance", -1.0}})), "");

    std::ifstream in(fs::path(LUMAFORGE_SOURCE_DIR) / "docs" / "lumaforge" / "API.md");
    ASSERT_TRUE(in) << "docs/lumaforge/API.md";
    std::stringstream text;
    text << in.rdbuf();
    const std::string api = text.str();
    std::size_t documented = 0;
    for (const std::string& name : names) {
        EXPECT_NE(api.find("`" + name + "`"), std::string::npos) << name << " is not documented in docs/lumaforge/API.md";
        documented += api.find("`" + name + "`") != std::string::npos;
    }
    EXPECT_EQ(documented, names.size());
}

// A project is portable (prompt §28): saved, its folder moved elsewhere and reopened, it holds the
// same design and calculates the same figures; nothing in it names the folder it was saved in.
TEST(LumaProjectPackage, AProjectMovedElsewhereCalculatesTheSame)
{
    for (const bool folder : {true, false}) {
        SCOPED_TRACE(folder ? "a project folder" : "a project package");
        TempDir dir;
        const fs::path first = dir.path / "first" / "Zone plate";
        const fs::path moved = dir.path / "elsewhere" / "Zone plate";
        json before;
        fs::create_directories(first.parent_path());
        {
            LumaForgeService service;
            ok(service.call("project.new", {{"name", "Zone plate"}, {"kind", "diffractive"}}));
            json design = ok(service.call("diffractive.get"))["design"];
            design["goal"] = "focus";
            design["levels"] = 4;
            ok(service.call("diffractive.set", {{"design", design}}));
            before = ok(service.call("diffractive.simulate", {{"preview", true}}));
            ok(service.call("project.save", {{"path", first.string()}, {"folder", folder}}));
        }
        ASSERT_TRUE(fs::exists(first));
        // No file of the project names the folder it was saved in.
        auto check = [&](const fs::path& file) {
            std::ifstream f(file, std::ios::binary);
            std::stringstream bytes;
            bytes << f.rdbuf();
            EXPECT_EQ(bytes.str().find(first.parent_path().string()), std::string::npos) << file;
        };
        if (folder) {
            for (const auto& entry : fs::recursive_directory_iterator(first))
                if (entry.is_regular_file() && entry.file_size() < 4'000'000)
                    check(entry.path());
        } else {
            check(first);
        }
        fs::create_directories(moved.parent_path());
        fs::rename(first, moved);
        LumaForgeService service;
        ok(service.call("project.open", {{"path", moved.string()}}));
        const json design = ok(service.call("diffractive.get"))["design"];
        EXPECT_EQ(design["goal"], "focus");
        EXPECT_EQ(design["levels"], 4);
        const json after = ok(service.call("diffractive.simulate", {{"preview", true}}));
        EXPECT_DOUBLE_EQ(after["figure"]["value"].get<double>(), before["figure"]["value"].get<double>());
        EXPECT_DOUBLE_EQ(after["transmittance"].get<double>(), before["transmittance"].get<double>());
        for (const char* key : {"focalLength", "spotRadius"})
            EXPECT_DOUBLE_EQ(after["focus"][key].get<double>(), before["focus"][key].get<double>()) << key;
        EXPECT_EQ(after["views"].size(), before["views"].size());
    }
}

// Found in the performance review (REQ-CHAT-20261206-029): the full calculation of the designer's
// default eight-level lens was refused (the angular spectrum's band limit at the focus removed
// 0.13 % of the light, the staircase's higher orders). The focal plane is then computed as the
// engine recommends, and the figure meets its scalar-theory reference.
TEST(LumaDiffractive, TheEightLevelLensIsCalculatedInFull)
{
    DiffractiveDesign d;
    d.goal = "focus";
    d.focalLength = 0.05;
    d.aperture = 1e-3;
    d.levels = 8;
    auto s = simulateDiffractive(d);
    ASSERT_TRUE(s) << s.message();
    EXPECT_NEAR(s.value().focalLength, 0.05, 0.05 * 0.02);
    EXPECT_NEAR(s.value().spotRadius, s.value().airyRadius, 0.15 * s.value().airyRadius);
    ASSERT_GT(s.value().figureReference, 0.0);
    EXPECT_NEAR(s.value().figure, s.value().figureReference, 0.05);
    bool stated = false;
    for (const std::string& line : s.value().statements)
        stated = stated || line.find("as the engine recommends") != std::string::npos;
    EXPECT_TRUE(stated);
}
