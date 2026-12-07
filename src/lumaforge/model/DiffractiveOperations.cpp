#include "DiffractiveOperations.h"

#include "ColourDesign.h"
#include "DiffractiveDesign.h"
#include "HologramPictures.h"
#include "HybridBench.h"
#include "Playground.h"
#include "compute/ThreadPool.h"
#include "fabrication/MeshExport.h"
#include "fabrication/ProcessFeasibility.h"
#include "fabrication/ReliefExport.h"
#include "optics/BroadbandWave.h"
#include "optics/DiffractiveStructure.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <thread>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
namespace fab = resonant::fabrication;
namespace optics = resonant::optics;

namespace {

using R = Result<json>;

std::unique_ptr<resonant::compute::ThreadPool> makePool()
{
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    return std::make_unique<resonant::compute::ThreadPool>(static_cast<int>(cores > 2 ? cores - 1 : cores));
}

bool flag(const json& args, const char* key)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return false;
    if (!it->is_boolean())
        throw std::invalid_argument(std::string("'") + key + "' must be true or false");
    return it->get<bool>();
}

std::string text(const json& args, const char* key)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return {};
    if (!it->is_string())
        throw std::invalid_argument(std::string("'") + key + "' must be a string");
    return it->get<std::string>();
}

DiffractiveDesign designArgument(const json& args, const json& projectDesign)
{
    json given = args.value("design", json());
    if (given.is_null()) {
        if (!projectDesign.is_object() || projectDesign.empty())
            throw std::invalid_argument("'design' is required (no diffractive project is open)");
        given = projectDesign;
    }
    auto d = diffractiveDesignFromJson(given);
    if (!d)
        throw std::invalid_argument("design: " + d.message());
    return d.value();
}

std::vector<fab::ProcessProfile> library() { return fab::genericProcessProfiles(); }

fab::ProcessProfile processArgument(const json& args, const DiffractiveDesign& design)
{
    if (args.contains("profile") && !args["profile"].is_null()) {
        auto p = fab::processProfileFromJson(args["profile"]);
        if (!p)
            throw std::invalid_argument("profile: " + p.message());
        return p.value();
    }
    std::string id = text(args, "process");
    if (id.empty())
        id = design.process;
    if (id.empty())
        throw std::invalid_argument("'process' (a profile id of fabrication.processes) or 'profile' is required");
    const std::vector<fab::ProcessProfile> all = library();
    const fab::ProcessProfile* p = fab::findProcessProfile(all, id);
    if (!p)
        throw std::invalid_argument("no process profile '" + id + "' (fabrication.processes lists them)");
    return *p;
}

R goals()
{
    json list = json::array();
    for (const DiffractiveGoal& g : diffractiveGoals())
        list.push_back({{"id", g.id}, {"label", g.label}, {"explanation", g.explanation}, {"phase", g.phase}, {"available", g.available}});
    return json{{"goals", list}};
}

R structures()
{
    json list = json::array();
    for (const std::string& p : optics::structurePrimitives())
        list.push_back({{"id", p}, {"summary", optics::structurePrimitiveSummary(p)}});
    return json{{"primitives", list}, {"hologram", "a computer-generated hologram arrives as a phase map from the holography phase"}};
}

R algorithms()
{
    json list = json::array();
    for (const optics::WaveDesignAlgorithm* a : optics::waveDesignAlgorithms())
        list.push_back({{"id", a->id()}, {"name", a->name()}, {"description", a->description()}});
    list.push_back({{"id", "auto"}, {"name", "Both in turn"}, {"description", "gerchberg-saxton, then adjoint-gradient from its result"}});
    return json{{"algorithms", list},
                {"initialPhases", {"auto", "random", "quadratic", "conical", "flat"}},
                {"shapes", optics::beamShapeKinds()},
                {"geometry", "the element before an ideal thin lens; the shape is made in the lens's focal plane"},
                {"validation", "every reported figure comes from an independent forward propagation of the finished element"}};
}

// The computer-generated holograms (REQ-CHAT-20261206-025): the algorithms with what each makes and
// when the later ones arrive, the encodings, the planes and the built-in pictures.
R hologramChoices()
{
    json list = json::array();
    for (const optics::HologramAlgorithmInfo& a : optics::hologramAlgorithms())
        list.push_back({{"id", a.id}, {"name", a.name}, {"description", a.description}, {"encodings", a.encodings},
                        {"available", a.available}, {"arrives", a.arrives.empty() ? json(nullptr) : json(a.arrives)}});
    json pictures = json::array();
    for (const BuiltInPicture& p : builtInPictures())
        pictures.push_back({{"id", p.id}, {"name", p.name}, {"description", p.description}, {"binary", p.binary}});
    return json{{"algorithms", list},
                {"encodings", {"phase", "complex", "amplitude"}},
                {"planes", {"lens", "fresnel"}},
                {"initialPhases", {"quadratic", "random"}},
                {"pictures", pictures},
                {"pictureKinds", {"builtin", "text", "image", "svg", "shapes", "values"}},
                {"validation", "every reported figure comes from an independent forward propagation of the finished hologram"}};
}

// An image file read into a picture the design carries ("values"), so that the design does not
// depend on the file.
R hologramPictureFromFile(const json& args)
{
    if (!args.contains("path") || !args["path"].is_string())
        return R::failure("'path' (an image file) is required");
    if (args.contains("side") && !args["side"].is_number_integer())
        return R::failure("'side' is a whole number of pixels");
    if (args.contains("binary") && !args["binary"].is_boolean())
        return R::failure("'binary' is true or false");
    auto spec = pictureFromImageFile(args["path"].get<std::string>(), static_cast<std::size_t>(std::max(0, args.value("side", 160))),
                                     args.value("binary", false));
    if (!spec)
        return R::failure(spec.message());
    return json{{"picture", spec.value()}, {"description", pictureDescription(spec.value())}};
}

R recommend(const json& args, const json& projectDesign)
{
    const DiffractiveDesign d = designArgument(args, projectDesign);
    auto rec = recommendStructure(d);
    if (!rec)
        return R::failure(rec.message());
    json out = rec.value().toJson();
    DiffractiveDesign designed = d;
    designed.structure = rec.value().structure;
    out["design"] = designed.toJson();
    return out;
}

R simulate(const json& args, const json& projectDesign)
{
    const DiffractiveDesign d = designArgument(args, projectDesign);
    const auto pool = makePool();
    auto sim = simulateDiffractive(d, flag(args, "preview"), pool.get());
    if (!sim)
        return R::failure(sim.message());
    return sim.value().toJson(flag(args, "values"));
}

R relief(const json& args, const json& projectDesign)
{
    const DiffractiveDesign d = designArgument(args, projectDesign);
    auto r = diffractiveRelief(d, flag(args, "preview"));
    if (!r)
        return R::failure(r.message());
    const fab::MicroRelief& relief = r.value();
    json out = {{"inspection", fab::inspectRelief(relief).toJson()},
                {"grid", {{"nx", relief.nx}, {"ny", relief.ny}, {"pitchX", relief.dx}, {"pitchY", relief.dy}}},
                {"levels", relief.levels}};
    const std::string directory = text(args, "directory");
    if (directory.empty())
        return out;
    std::vector<std::string> formats = {"png", "csv", "masks"};
    if (args.contains("formats")) {
        if (!args["formats"].is_array())
            throw std::invalid_argument("'formats' must be a list (png, csv, masks, stl-binary, stl-ascii, obj, ply, 3mf, step)");
        formats.clear();
        for (const json& f : args["formats"]) {
            if (!f.is_string())
                throw std::invalid_argument("'formats' must be a list of names");
            formats.push_back(f.get<std::string>());
        }
    }
    const std::filesystem::path dir(directory);
    const std::string stem = d.goal + "-relief";
    json files = json::array();
    for (const std::string& f : formats) {
        if (f == "png") {
            auto sidecar = fab::writeHeightMapPng(relief, dir / (stem + ".png"));
            if (!sidecar)
                return R::failure(sidecar.message());
            files.push_back((dir / (stem + ".png")).string());
            files.push_back((dir / (stem + ".png.json")).string());
            out["heightMap"] = sidecar.value();
        } else if (f == "csv") {
            if (auto s = fab::writeHeightCsv(relief, dir / (stem + ".csv")); !s)
                return R::failure(s.message());
            files.push_back((dir / (stem + ".csv")).string());
        } else if (f == "masks") {
            if (relief.levels.size() < 2) {
                out["masks"] = "a continuous relief has no levels: no masks written";
                continue;
            }
            auto masks = fab::writeLevelMasks(relief, dir, stem);
            if (!masks)
                return R::failure(masks.message());
            for (const auto& p : masks.value())
                files.push_back(p.string());
        } else if (const auto mesh = fab::meshFormatFromId(f)) {
            const double base = args.contains("base") && args["base"].is_number() ? args["base"].get<double>() : 0.5e-3;
            auto solid = fab::reliefSolid(relief, base);
            if (!solid)
                return R::failure(solid.message());
            const fab::MeshFormatInfo& info = fab::meshFormatInfo(*mesh);
            const auto path = dir / (stem + "." + info.extension);
            fab::ExportHeader header;
            header.title = "LumaForge diffractive relief";
            header.description = solid.value().description;
            if (auto s = fab::writeMeshFile(path, {solid.value()}, *mesh, header); !s)
                return R::failure(s.message());
            files.push_back(path.string());
        } else {
            throw std::invalid_argument("unknown format '" + f + "' (png, csv, masks, stl-binary, stl-ascii, obj, ply, 3mf, step)");
        }
    }
    out["directory"] = directory;
    out["files"] = files;
    return out;
}

R processes()
{
    json list = json::array();
    for (const fab::ProcessProfile& p : library())
        list.push_back(p.toJson());
    return json{{"processes", list},
                {"note", "Generic family templates: nominal orders of magnitude for each family, nothing demonstrated. A machine's own "
                         "characterized profile arrives with the fabrication phase (REQ-CHAT-20261206-027)."}};
}

R feasibility(const json& args, const json& projectDesign)
{
    const DiffractiveDesign d = designArgument(args, projectDesign);
    const fab::ProcessProfile process = processArgument(args, d);
    const auto pool = makePool();
    auto a = assessFabrication(d, process, library(), flag(args, "preview"), pool.get());
    if (!a)
        return R::failure(a.message());
    return a.value().toJson(flag(args, "values"));
}

R presets()
{
    json list = json::array();
    for (const PlaygroundPreset& p : playgroundPresets())
        list.push_back({{"id", p.id}, {"label", p.label}, {"explanation", p.explanation}, {"settings", p.settings.toJson()}});
    return json{{"presets", list}};
}

R playground(const json& args)
{
    auto s = playgroundSettingsFromJson(args.value("settings", json::object()));
    if (!s)
        return R::failure(s.message());
    const auto pool = makePool();
    auto r = computePlayground(s.value(), flag(args, "preview"), pool.get());
    if (!r)
        return R::failure(r.message());
    json out = r.value().toJson(flag(args, "values"));
    out["settings"] = s.value().toJson();
    return out;
}

double number(const json& args, const char* key, double fallback)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_number())
        throw std::invalid_argument(std::string("'") + key + "' must be a number");
    return it->get<double>();
}

HybridAssembly assemblyArgument(const json& args, const json& projectAssembly)
{
    json given = args.value("assembly", json());
    if (given.is_null())
        given = projectAssembly.is_object() && !projectAssembly.empty() ? projectAssembly : defaultHybridAssembly().toJson();
    auto a = HybridAssembly::fromJson(given);
    if (!a)
        throw std::invalid_argument(a.message());
    return a.value();
}

R hybridSimulate(const json& args, const json& projectAssembly)
{
    const HybridAssembly a = assemblyArgument(args, projectAssembly);
    const auto pool = makePool();
    auto r = simulateHybrid(a, flag(args, "preview"), pool.get());
    if (!r)
        return R::failure(r.message());
    json out = r.value().toJson(flag(args, "values"));
    out["assembly"] = a.toJson();
    return out;
}

R hybridRequirements(const json& args, const json& projectAssembly)
{
    const HybridAssembly a = assemblyArgument(args, projectAssembly);
    auto route = hybridRoute(a);
    auto req = hybridPlateRequirements(a);
    if (!req)
        return R::failure(req.message());
    return json{{"plate", req.value()}, {"route", route ? json(route.value()) : json(nullptr)},
                {"routeRefused", route ? json(nullptr) : json(route.message())}};
}

json colourJson(const optics::ColourResponse& r)
{
    return {{"rgb", {r.rgb[0], r.rgb[1], r.rgb[2]}},
            {"xyz", {r.xyz[0], r.xyz[1], r.xyz[2]}},
            {"luminance", r.luminance},
            {"whiteLuminance", r.whiteLuminance},
            {"dominantWavelength", r.dominantWavelength},
            {"predictedWavelength", r.predictedWavelength}};
}

// The colour of a structural-colour design under the given angles, and of the matched pigment.
R colourStructural(const json& args, const json& projectDesign)
{
    json given = args.value("design", json());
    DiffractiveDesign d = defaultColourDesign();
    if (!given.is_null() || (projectDesign.is_object() && projectDesign.value("goal", std::string()) == "structural-colour")) {
        d = designArgument(args, projectDesign);
        if (!isColourGoal(d.goal))
            throw std::invalid_argument("the design's goal is '" + d.goal + "', not structural-colour");
    }
    const double light = number(args, "lightAngle", d.colour.lightAngle), view = number(args, "viewAngle", d.colour.viewAngle);
    const double tilt = number(args, "tilt", 0.0);
    auto r = colourAt(d, light, view, tilt);
    if (!r)
        return R::failure(r.message());
    auto pigment = matchedPigmentAt(d, light, view, tilt);
    json out = colourJson(r.value());
    out["pigment"] = pigment ? colourJson(pigment.value()) : json(nullptr);
    if (flag(args, "spectrum"))
        out["spectrum"] = {{"wavelengths", r.value().wavelengths}, {"response", r.value().response}, {"illuminant", r.value().illuminant}};
    out["design"] = d.toJson();
    return out;
}

R colourIlluminantList()
{
    json list = json::array();
    for (const ColourIlluminant& i : colourIlluminants())
        list.push_back({{"id", i.id}, {"label", i.label}, {"model", i.model}});
    return json{{"illuminants", list}};
}

// The coherence a light keeps: its coherence length and width.
R coherence(const json& args)
{
    const std::string light = text(args, "light").empty() ? std::string("white-led") : text(args, "light");
    auto spectrum = light == "laser" ? Result<optics::Spectrum>(optics::Spectrum::monochromatic(number(args, "wavelength", 633e-9)))
                                     : illuminantSpectrum(light);
    if (!spectrum)
        return R::failure(spectrum.message());
    const double radius = number(args, "angularRadius", 0.0);
    if (!(radius >= 0.0 && radius < 0.5))
        return R::failure("the source's angular radius is between 0 and 0.5 rad");
    const optics::CoherenceEstimate c = optics::coherenceOf(spectrum.value(), radius);
    return json{{"light", light},
                {"meanWavelength", c.meanWavelength},
                {"bandwidth", c.bandwidth},
                {"coherenceLength", c.coherenceLength},
                {"coherenceWidth", c.coherenceWidth},
                {"statement", c.statement}};
}

}  // namespace

const std::vector<OperationInfo>& diffractiveOperations()
{
    static const std::vector<OperationInfo> list = {
        {"diffractive.goals", "the diffractive designer's goals: what each does, and the phase that delivers it", false},
        {"diffractive.structures", "the engine's diffractive structure primitives and what each is", false},
        {"diffractive.recommend", "the structure a design's goal calls for and why {design?} (the open project's design when none)",
         false},
        {"diffractive.algorithms", "the inverse-design algorithms, initial phases and beam shapes of the beam shaper", false},
        {"diffractive.simulate", "calculate a diffractive design with the engine's wave optics: the orders, the focus, the vortex, "
                                 "the inverse-designed beam shaper or the hologram's reconstruction and sensitivities, the figure "
                                 "of merit against its reference, the metrics, the views {design?, preview?, values?}",
         false},
        {"diffractive.relief", "the design's relief and its inspection; with directory, its export {design?, preview?, directory?, "
                               "formats? (png, csv, masks, stl-binary, stl-ascii, obj, ply, 3mf, step), base?}",
         false},
        {"fabrication.processes", "the fabrication process profiles (the generic family templates) with every limit's basis", false},
        {"fabrication.feasibility", "a design's relief assessed against a process: the checks, the three resolutions, the "
                                    "classification, alternatives, and the as-made relief simulated against the ideal {design?, "
                                    "process? | profile?, preview?, values?}",
         false},
        {"hologram.algorithms", "the computer-generated hologram's algorithms (with the later ones and the request that brings "
                                "them), encodings, reconstruction planes, starting phases and built-in pictures",
         false},
        {"hologram.picture", "an image file read into a picture a hologram design carries {path, side? (pixels, 160), binary?}",
         false},
        {"playground.presets", "the Optical Playground's beginner presets", false},
        {"playground.compute", "compute the Optical Playground's bench with wave, geometric or hybrid optics, in coherent or partially "
                               "coherent light {settings, preview?, values?}",
         false},
    };
    return list;
}

std::optional<Result<json>> diffractiveOperation(const std::string& op, const json& args, const json& projectDesign)
{
    try {
        if (op == "diffractive.goals")
            return goals();
        if (op == "diffractive.structures")
            return structures();
        if (op == "diffractive.recommend")
            return recommend(args, projectDesign);
        if (op == "diffractive.algorithms")
            return algorithms();
        if (op == "diffractive.simulate")
            return simulate(args, projectDesign);
        if (op == "diffractive.relief")
            return relief(args, projectDesign);
        if (op == "fabrication.processes")
            return processes();
        if (op == "fabrication.feasibility")
            return feasibility(args, projectDesign);
        if (op == "hologram.algorithms")
            return hologramChoices();
        if (op == "hologram.picture")
            return hologramPictureFromFile(args);
        if (op == "playground.presets")
            return presets();
        if (op == "playground.compute")
            return playground(args);
    } catch (const std::invalid_argument& e) {
        return R::failure(e.what());
    }
    return std::nullopt;
}

const std::vector<OperationInfo>& hybridOperations()
{
    static const std::vector<OperationInfo> list = {
        {"hybrid.simulate", "simulate a Hybrid Optical Assembly through the engine's hybrid coordinator (rays: each order a source "
                            "traced through the real lenses; wave: the laser's field through the plate and ideal lenses): the screen, "
                            "the orders' spots against the paraxial prediction, each component's model and the plate's fabrication "
                            "requirements {assembly?, preview?, values?} (the open hybrid project's assembly when none)",
         false},
        {"hybrid.requirements", "the plate's fabrication requirements (relief depth, smallest feature, aspect ratio, levels) and the "
                                "route the assembly takes {assembly?}",
         false},
        {"colour.structural", "the colour of a structural-colour design from its computed spectral response, and of the pigment "
                              "matched to it {design?, lightAngle?, viewAngle?, tilt?, spectrum?}",
         false},
        {"colour.illuminants", "the broadband lights of the colour calculations and their models", false},
        {"wave.coherence", "the coherence a light keeps: its coherence length λ²/Δλ and its coherence width 0.16 λ/ρ {light: "
                           "laser | sunlight | white-led | halogen-lamp, wavelength?, angularRadius?}",
         false},
    };
    return list;
}

std::optional<Result<json>> hybridOperation(const std::string& op, const json& args, const json& projectAssembly,
                                            const json& projectDesign)
{
    try {
        if (op == "hybrid.simulate")
            return hybridSimulate(args, projectAssembly);
        if (op == "hybrid.requirements")
            return hybridRequirements(args, projectAssembly);
        if (op == "colour.structural")
            return colourStructural(args, projectDesign);
        if (op == "colour.illuminants")
            return colourIlluminantList();
        if (op == "wave.coherence")
            return coherence(args);
    } catch (const std::invalid_argument& e) {
        return R::failure(e.what());
    }
    return std::nullopt;
}

}  // namespace lumaforge
