#include "LumaForgeService.h"

#include "WaveOperations.h"
#include "DiffractiveDesign.h"
#include "DiffractiveAnalysis.h"
#include "DiffractiveOperations.h"
#include "FabricationOperations.h"
#include "LaboratoryOperations.h"
#include "ConditionDesign.h"
#include "HybridBench.h"

#include "CapabilityMatrix.h"
#include "ChoiceCatalog.h"
#include "DesignWorkflow.h"
#include "DesignFeasibility.h"
#include "ExampleBuilder.h"
#include "LumaConditions.h"
#include "LumaDesign.h"
#include "LumaFabrication.h"
#include "LumaPackage.h"
#include "LumaScene.h"
#include "LumaStudies.h"
#include "PropagationModels.h"
#include "SourcePresets.h"
#include "LumaVersion.h"
#include "TargetAssessment.h"
#include "TargetPipeline.h"

#include "compute/ThreadPool.h"
#include "foundation/Id.h"
#include "foundation/Time.h"
#include "optics/ImageFile.h"
#include "optics/Tracer.h"

#include <cctype>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <thread>

namespace lumaforge {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr std::uintmax_t kMaxImportBytes = 64u * 1024u * 1024u;

struct Failure {
    std::string code, message;
};

[[noreturn]] void fail(const std::string& code, const std::string& message)
{
    throw Failure{code, message};
}

std::string stringArgument(const json& args, const char* key, bool required = true)
{
    if (!args.contains(key)) {
        if (required)
            fail("invalid-argument", std::string("the argument '") + key + "' is required");
        return {};
    }
    if (!args[key].is_string())
        fail("invalid-argument", std::string("the argument '") + key + "' must be a string");
    return args[key].get<std::string>();
}

int intArgument(const json& args, const char* key, int fallback, int lowest, int highest)
{
    if (!args.contains(key))
        return fallback;
    if (!args[key].is_number_integer())
        fail("invalid-argument", std::string("the argument '") + key + "' must be a whole number");
    const int n = args[key].get<int>();
    if (n < lowest || n > highest)
        fail("invalid-argument", std::string("'") + key + "' must be " + std::to_string(lowest) + " to " + std::to_string(highest));
    return n;
}

// The target's processing operations and their parameters, for target.operations.
json processingCatalogue()
{
    return json::array({
        {{"op", "grayscale"}, {"label", "Grey conversion"}, {"parameters", {{"channel", "luminance | average | red | green | blue"}}}, {"note", "first step only"}},
        {{"op", "crop"}, {"label", "Crop"}, {"parameters", {{"left", "0..1"}, {"bottom", "0..1"}, {"right", "0..1"}, {"top", "0..1"}}},
         {"note", "the kept window's edges as fractions of the picture (0 at the left and bottom, 1 at the right and top)"}},
        {{"op", "rotate"}, {"label", "Rotate"}, {"parameters", {{"degrees", "counter-clockwise; quarter turns are exact"}}}},
        {{"op", "flip"}, {"label", "Mirror"}, {"parameters", {{"axis", "horizontal | vertical"}}}},
        {{"op", "resize"}, {"label", "Resize"}, {"parameters", {{"nx", "1..4096"}, {"ny", "1..4096"}}}, {"note", "pixels, area-weighted"}},
        {{"op", "aspect"}, {"label", "Aspect ratio"}, {"parameters", {{"ratio", "width / height"}, {"fit", "crop | pad"}}}},
        {{"op", "invert"}, {"label", "Invert"}, {"parameters", json::object()}},
        {{"op", "brightness"}, {"label", "Brightness"}, {"parameters", {{"amount", "-1..1, added"}}}},
        {{"op", "contrast"}, {"label", "Contrast"}, {"parameters", {{"amount", "0..4, a factor about mid-grey"}}}},
        {{"op", "gamma"}, {"label", "Gamma"}, {"parameters", {{"gamma", "0.1..10"}}}},
        {{"op", "threshold"}, {"label", "Threshold"}, {"parameters", {{"level", "0..1"}}}, {"note", "makes the target black and white"}},
    });
}

int stageArgument(const json& args)
{
    if (!args.contains("stage"))
        fail("invalid-argument", "the argument 'stage' is required (1 to 6, or a stage id)");
    if (args["stage"].is_number_integer()) {
        const int n = args["stage"].get<int>();
        if (n < 1 || n > 6)
            fail("invalid-argument", "'stage' must be 1 to 6");
        return n;
    }
    if (args["stage"].is_string())
        if (const StageInfo* s = findStage(args["stage"].get<std::string>()))
            return s->number;
    fail("invalid-argument", "'stage' must be 1 to 6 or one of target, light, projection, design, calculate, fabricate");
}

// path -> value of every leaf, for comparing snapshots.
void flatten(const json& value, const std::string& prefix, std::map<std::string, json>& out)
{
    if (value.is_object() && !value.empty()) {
        for (auto it = value.begin(); it != value.end(); ++it)
            flatten(it.value(), prefix.empty() ? it.key() : prefix + "." + it.key(), out);
        return;
    }
    out[prefix] = value;
}

bool insideFolder(const fs::path& path, const fs::path& folder)
{
    std::error_code ec;
    const fs::path a = fs::weakly_canonical(path, ec);
    const fs::path b = fs::weakly_canonical(folder, ec);
    if (ec)
        return false;
    const fs::path relative = a.lexically_relative(b);
    return !relative.empty() && *relative.begin() != ".." && relative != ".";
}

SceneOptions sceneOptions(const json& args)
{
    SceneOptions o;
    if (args.contains("quality")) {
        o.quality = stringArgument(args, "quality");
        if (o.quality != "preview" && o.quality != "design" && o.quality != "validation")
            fail("invalid-argument", "'quality' is preview, design or validation");
    }
    auto count = [&](const char* key, std::uint64_t maximum) -> std::uint64_t {
        if (!args.contains(key))
            return 0;
        if (!args[key].is_number_integer() || args[key].get<std::int64_t>() < 1 || args[key].get<std::uint64_t>() > maximum)
            fail("invalid-argument", std::string("'") + key + "' must be a whole number from 1 to " + std::to_string(maximum));
        return args[key].get<std::uint64_t>();
    };
    o.rays = count("rays", 100000000);
    o.seed = count("seed", std::uint64_t(1) << 53);
    o.resolution = int(count("resolution", 1024));
    return o;
}

json compareSnapshots(const json& from, const json& to)
{
    std::map<std::string, json> a, b;
    flatten(from, "", a);
    flatten(to, "", b);
    json differences = json::array();
    for (const auto& [path, value] : a) {
        auto other = b.find(path);
        if (other == b.end())
            differences.push_back({{"path", path}, {"from", value}, {"to", nullptr}});
        else if (other->second != value)
            differences.push_back({{"path", path}, {"from", value}, {"to", other->second}});
    }
    for (const auto& [path, value] : b)
        if (!a.count(path))
            differences.push_back({{"path", path}, {"from", nullptr}, {"to", value}});
    return differences;
}

}  // namespace

LumaForgeService::LumaForgeService(fs::path examplesRoot) : examplesRoot_(std::move(examplesRoot)) {}

void LumaForgeService::setExamplesRoot(fs::path root)
{
    examplesRoot_ = std::move(root);
}

void LumaForgeService::setDemosRoot(fs::path root)
{
    demosRoot_ = std::move(root);
}

fs::path LumaForgeService::demosRoot() const
{
    if (!demosRoot_.empty() || examplesRoot_.empty())
        return demosRoot_;
    fs::path examples = examplesRoot_.lexically_normal();
    if (examples.filename().empty())
        examples = examples.parent_path();
    std::error_code ec;
    for (const char* name : {"demos", "lumaforge-demos"}) {
        const fs::path candidate = examples.parent_path() / name;
        if (fs::exists(candidate / "catalog.json", ec))
            return candidate;
    }
    return {};
}

const std::vector<OperationInfo>& LumaForgeService::operations()
{
    static const std::vector<OperationInfo> list = [] {
        std::vector<OperationInfo> l = {
        {"service.describe", "the service's name, version, API version and operations", false},
        {"choices.list", "the guided workflow's choices: light, projection, architecture, goal, quality, pattern, fabrication, material", false},
        {"capabilities.get", "the physics capability matrix and what this version can calculate", false},
        {"project.new", "start a new design from the preferences' defaults {name?, kind? (freeform | diffractive)}", true},
        {"project.open", "open a .lumaforge package or a project folder {path}", true},
        {"project.save", "save the project {path?, folder?}; without a path, where it was last saved", true},
        {"project.duplicate", "make an untitled copy of the open project with a new id {name?}", true},
        {"project.close", "close the open project", true},
        {"project.get", "the open project's document, path and modified state", false},
        {"project.rename", "rename the open project {name}", true},
        {"project.setNotes", "replace the project's notes and observations {text}", true},
        {"target.importImage", "import an image file as the target {path}: PNG, JPEG, BMP or SVG, read by the optical engine and kept in the "
                               "project; the target takes the picture's proportions", true},
        {"target.operations", "the target's processing operations and their parameters", false},
        {"target.preview", "the processed target: what the engine read or drew, the steps, its grid, lit fraction and mean "
                           "{resolution? (16..1024), path? (writes a grey PNG)}", false},
        {"target.distribution", "the engine's target distribution of the processed target, peak 1, row 0 at the bottom {nx?, ny?} (at most 65536 cells)", false},
        {"target.assess", "the achievable-target assessment: what a passive optic can reproduce with this light, distance and optic, and the "
                          "adjustments that would help {resolution?}", false},
        {"workflow.status", "each stage's state, the current stage, the next step, the recommendation and the notes", false},
        {"workflow.update", "change a stage's settings {stage, settings}", true},
        {"workflow.confirm", "confirm a stage's choices {stage}", true},
        {"examples.list", "the example library's catalogue", false},
        {"examples.open", "open an untitled copy of an example {id}", true},
        {"revisions.list", "the project's revisions", false},
        {"revisions.create", "record the current design as a revision {summary}", true},
        {"revisions.revert", "restore the design of a revision {id}", true},
        {"revisions.compare", "the differences between two revisions, or a revision and the current design {from, to?}", false},
        {"light.presets", "the light presets: the engine source kind each becomes, its parameters (SI units, ranges) and its assumptions", false},
        {"scene.get", "the optical scene built from the project for the engine {quality?, rays?, seed?, resolution?}", false},
        {"assembly.get", "the optical assembly: the project's, or the unshaped blank until a design exists", false},
        {"assembly.set", "replace the project's optical assembly {assembly}", true},
        {"assembly.reset", "return to the unshaped blank", true},
        {"simulation.run", "trace the project's scene with the optical engine and keep the result {quality?, rays?, seed?, resolution?}", true},
        {"simulation.list", "the project's forward simulations", false},
        {"simulation.get", "a simulation's record, whether it is current, and a plain summary {id?}", false},
        {"simulation.irradiance", "a simulation's irradiance grid on the projection surface (W/m^2) {id?}", false},
        {"design.feasibility", "whether the design can be calculated before the calculation: the blockers and limits with their reasons "
                               "and the changes that help, the bends and slopes the optic needs, the target assessment", false},
        {"design.methods", "the inverse-design methods and the goal's objective weights and surface limits", false},
        {"design.run", "calculate the optical design: the inverse solver, an independent forward simulation of the designed optic and "
                       "the analysis; the optic becomes the designed one {quality?, method?, corrections? (0..10), sensitivity?, refine?}", true},
        {"design.list", "the project's designs", false},
        {"design.get", "a design's record, whether it is current, and a plain summary {id?}", false},
        {"design.images", "the newest design's grids: the target, the solver's prediction, the validated projection, the error map and the "
                          "surface heights {id?, path? (writes PNGs into the directory), values? (the grids' numbers)}", false},
        {"design.report", "the newest design's report from the inverse solver {id?, path? (writes it as JSON)}", false},
        {"conditions.get", "the design's light conditions: the project's own light and target, and the further conditions one optic is "
                           "designed for together", false},
        {"conditions.set", "set the further light conditions {conditions: [{id, name?, light: {preset parameters, SI}, target: {kind: "
                           "text | pattern | custom, ...}, weight?}] (at most 3; [] for none)}", true},
        {"study.parameters", "the parameters an experiment can sweep for this project, with their units, ranges and the project's values", false},
        {"study.sweep", "trace the designed optic with one parameter swept, each point compared with the design's target {parameter, "
                        "from?, to?, steps? (1..24), values?, materials? (for material), quality?, path? (writes each picture as PNG), "
                        "record? (keep the summary in the project's history)}", false},
        {"study.robustness", "the designed optic's tolerance: the light, its placement, its manufacture and its material changed a little, "
                             "each traced {quality?, record?}", false},
        {"study.colour", "the engine's chromatic analysis of the current design: the picture at 630, 532 and 450 nm and under white light "
                         "{quality?, path? (writes the pictures as PNG), record?}", false},
        {"study.list", "the studies kept in the project's history", false},
        {"propagation.models", "how a project's light is calculated (geometric optics for a freeform design; the scalar wave model "
                               "where it applies) and the diffraction estimate for the project", false},
        {"fabrication.options", "the fabrication workflows, the project's options with their defaults, and the export formats", false},
        {"fabrication.generate", "derive the physical geometry from the optic, validate it and trace its optical surfaces {workflow?, options?, component?}", false},
        {"fabrication.export", "generate the geometry and write it, with its report, into a directory; recorded in the project "
                               "{directory, formats?, baseName?, workflow?, options?, component?}", true},
        {"fabrication.exports", "the project's recorded exports of physical geometry", false},
        {"fabrication.report", "an export's fabrication report, kept in the project {id?}", false},
        {"examples.check", "check a finished example against its versioned expectation: its stored project complete and current, and "
                           "with rebuild, made again from its recipe through the optical engine and compared {id, rebuild?}", false},
        };
        // The wave optics, diffractive and Demo Studio operations (REQ-CHAT-20261206-022).
        const std::vector<OperationInfo>& wave = waveOperations();
        l.insert(l.end(), wave.begin(), wave.end());
        // The diffractive designer, the fabrication feasibility and the Playground (REQ-CHAT-20261206-023).
        l.push_back({"diffractive.get", "the open project's kind and diffractive design (the default design for a freeform project)",
                     false});
        l.push_back({"diffractive.set", "replace the open project's diffractive design {design}; the project becomes diffractive (a "
                                        "hologram project for the image and hologram goals)",
                     true});
        l.push_back({"diffractive.design", "design a beam shaper (REQ-CHAT-20261206-024) or a hologram (image and hologram goals, "
                                           "REQ-CHAT-20261206-025) and keep its phase in the open project's design: the metrics of "
                                           "the independent validation, the convergence, the statements {design?}",
                     true});
        const std::vector<OperationInfo>& diffractive = diffractiveOperations();
        l.insert(l.end(), diffractive.begin(), diffractive.end());
        // The Advanced Workspace's analyses (REQ-CHAT-20261206-029).
        const std::vector<OperationInfo>& analysis = diffractiveAnalysisOperations();
        l.insert(l.end(), analysis.begin(), analysis.end());
        // The fabrication engineering (REQ-CHAT-20261206-027): devices, materials, replication,
        // jobs and calibration.
        const std::vector<OperationInfo>& fabrication = fabricationOperations();
        l.insert(l.end(), fabrication.begin(), fabrication.end());
        // The laboratory (REQ-CHAT-20261206-028): experiments, measurements and calibration runs.
        const std::vector<OperationInfo>& laboratory = laboratoryOperations();
        l.insert(l.end(), laboratory.begin(), laboratory.end());
        // The Hybrid Optical Assembly, structural colour and coherence (REQ-CHAT-20261206-026).
        l.push_back({"hybrid.get", "the open project's kind and hybrid assembly (the default assembly for another kind)", false});
        l.push_back({"hybrid.set", "replace the open project's hybrid assembly {assembly}; the project becomes a Hybrid Optical Assembly",
                     true});
        const std::vector<OperationInfo>& hybrid = hybridOperations();
        l.insert(l.end(), hybrid.begin(), hybrid.end());
        return l;
    }();
    return list;
}

std::string operationAccess(const std::string& operation)
{
    static const std::set<std::string> modify = {"project.new", "project.duplicate", "project.close", "project.rename", "project.setNotes",
                                                 "workflow.update", "workflow.confirm", "examples.open", "revisions.create",
                                                 "revisions.revert", "assembly.set", "assembly.reset", "conditions.set",
                                                 "diffractive.set", "diffractive.design", "hybrid.set", "fabrication.save",
                                                 "fabrication.select", "calibration.record", "experiment.create", "experiment.update",
                                                 "measurement.import", "measurement.analyze", "calibration.run", "calibration.analyze",
                                                 "calibration.apply"};
    static const std::set<std::string> execute = {"simulation.run", "design.run", "study.sweep", "study.robustness", "study.colour",
                                                  "fabrication.generate", "examples.check", "wave.propagate", "diffractive.zonePlate",
                                                  "demos.run", "diffractive.simulate", "fabrication.feasibility", "playground.compute",
                                                  "hybrid.simulate", "fabrication.optimize", "replication.assess", "jobs.prepare",
                                                  "diffractive.element", "diffractive.spectrum", "diffractive.propagate",
                                                  "diffractive.focalRegion"};
    static const std::set<std::string> files = {"project.open", "project.save", "target.importImage", "fabrication.export",
                                                "hologram.picture", "jobs.export"};
    if (modify.count(operation))
        return "modify";
    if (execute.count(operation))
        return "execute";
    if (files.count(operation))
        return "files";
    return "read";
}

std::string requiredAccess(const std::string& operation, const json& arguments)
{
    if (arguments.is_object())
        for (const char* key : {"path", "directory"})
            if (const auto it = arguments.find(key); it != arguments.end() && it->is_string() && !it->get<std::string>().empty())
                return "files";
    // A profile or calibration kept in the user's library is written to its folder.
    if ((operation == "fabrication.save" || operation == "calibration.record" || operation == "calibration.apply") && arguments.is_object() &&
        arguments.value("scope", std::string()) == "user")
        return "files";
    return operationAccess(operation);
}

Result<json> LumaForgeService::recordLaboratory(const LaboratoryUpdate& update, std::uint64_t basedOn)
{
    if (!project_)
        return Result<json>::failure("no project is open");
    if (basedOn != changes_)
        return Result<json>::failure("the project changed while this was calculated: calculate it again");
    applyLaboratoryUpdate(*project_, update);
    touch();
    return json{{"experiments", project_->experiments.size()}};
}

Result<json> LumaForgeService::recordStudy(const std::string& study, json summary)
{
    if (!project_)
        return Result<json>::failure("no project is open");
    if (study != "sweep" && study != "robustness" && study != "colour")
        return Result<json>::failure("unknown study '" + study + "'");
    summary["kind"] = "study";
    summary["study"] = study;
    summary["id"] = "study-" + resonant::Id::generate().str().substr(0, 8);
    summary["createdUtc"] = resonant::utcNowIso8601();
    project_->history.push_back(summary);
    touch();
    return summary;
}

Result<json> LumaForgeService::recordDesign(const DesignOutcome& outcome)
{
    if (!project_)
        return Result<json>::failure("no project is open");
    if (outcome.validationScene.built.scene.id != project_->info.id)
        return Result<json>::failure("the design belongs to another project");
    auto entry = lumaforge::recordDesign(*project_, outcome);
    if (entry)
        touch();
    return entry;
}

Result<GeneratedGeometry> LumaForgeService::generateGeometry(const json& overrides) const
{
    if (!project_)
        return Result<GeneratedGeometry>::failure("no project is open");
    return lumaforge::generateGeometry(*project_, overrides);
}

Result<json> LumaForgeService::recordExport(const GeneratedGeometry& geometry, const ExportRequest& request)
{
    if (!project_)
        return Result<json>::failure("no project is open");
    if (!geometryCurrent(*project_, geometry))
        return Result<json>::failure("the design changed after this geometry was generated: generate it again");
    auto entry = exportGeometry(*project_, geometry, request);
    if (entry)
        touch();
    return entry;
}

Result<PreparedSimulation> LumaForgeService::prepareSimulation(const SceneOptions& options) const
{
    if (!project_)
        return Result<PreparedSimulation>::failure("no project is open");
    return lumaforge::prepareSimulation(*project_, options);
}

Result<json> LumaForgeService::recordSimulation(const PreparedSimulation& prepared, const resonant::optics::TraceResult& result)
{
    if (!project_)
        return Result<json>::failure("no project is open");
    if (prepared.built.scene.id != project_->info.id)
        return Result<json>::failure("the simulation belongs to another project");
    auto entry = lumaforge::recordSimulation(*project_, prepared, result);
    if (entry)
        touch();
    return entry;
}

LumaProject& LumaForgeService::requireProject()
{
    if (!project_)
        fail("failed-precondition", "no project is open");
    return *project_;
}

void LumaForgeService::touch()
{
    modified_ = true;
    ++changes_;
}

json LumaForgeService::call(const std::string& operation, const json& arguments)
{
    try {
        if (!arguments.is_object())
            fail("invalid-argument", "the arguments must be a JSON object");
        return {{"ok", true}, {"result", dispatch(operation, arguments)}};
    } catch (const Failure& f) {
        return {{"ok", false}, {"error", {{"code", f.code}, {"message", f.message}}}};
    } catch (const json::exception& e) {
        return {{"ok", false}, {"error", {{"code", "invalid-argument"}, {"message", e.what()}}}};
    }
}

json LumaForgeService::dispatch(const std::string& op, const json& args)
{
    if (op == "service.describe") {
        json list = json::array();
        for (const OperationInfo& o : operations())
            list.push_back({{"name", o.name}, {"summary", o.summary}, {"mutating", o.mutating}, {"access", operationAccess(o.name)}});
        return {{"name", kLumaForgeName}, {"version", kLumaForgeVersion}, {"apiVersion", kServiceApiVersion}, {"operations", list}};
    }
    if (op == "choices.list")
        return choicesJson();
    if (op == "capabilities.get")
        return capabilitiesJson();

    if (op == "project.new") {
        const std::string kind = args.contains("kind") ? stringArgument(args, "kind") : std::string("freeform");
        if (kind != "freeform" && kind != "diffractive" && kind != "hologram" && kind != "hybrid")
            fail("invalid-argument", "the kind is freeform, diffractive, hologram or hybrid");
        LumaProject p = LumaProject::create(stringArgument(args, "name", false));
        preferences_.applyTo(p);
        if (kind == "diffractive") {
            p.kind = kind;
            auto designed = withRecommendedStructure(DiffractiveDesign{});
            p.diffractive = designed ? designed.value().toJson() : DiffractiveDesign{}.toJson();
        } else if (kind == "hologram") {
            // A picture projected by a phase hologram (REQ-CHAT-20261206-025): its phase is
            // computed when the design is calculated.
            p.kind = kind;
            p.diffractive = defaultHologramDesign().toJson();
        } else if (kind == "hybrid") {
            // A Hybrid Optical Assembly (REQ-CHAT-20261206-026): its assembly is the project's design.
            p.kind = kind;
            p.diffractive = defaultHybridAssembly().toJson();
        }
        project_ = std::move(p);
        path_.clear();
        loadNotes_.clear();
        modified_ = false;
        ++changes_;
        return {{"id", project_->info.id}, {"name", project_->info.name}};
    }
    if (op == "project.open") {
        const fs::path path = stringArgument(args, "path");
        auto loaded = loadLumaProject(path);
        if (!loaded)
            fail("io", loaded.message());
        project_ = std::move(loaded.value().project);
        loadNotes_ = std::move(loaded.value().notes);
        path_ = path;
        // A project inside the example library opens as an untitled copy: the originals stay
        // as they are, however they were opened.
        if (!examplesRoot_.empty() && insideFolder(path, examplesRoot_)) {
            const fs::path folder = fs::weakly_canonical(path).lexically_relative(fs::weakly_canonical(examplesRoot_));
            project_->info.id = resonant::Id::generate().str();
            project_->info.origin = "example:" + folder.begin()->string();
            path_.clear();
            loadNotes_.push_back("opened as a copy: the example library's originals are never changed");
        }
        modified_ = false;
        ++changes_;
        return {{"id", project_->info.id}, {"name", project_->info.name}, {"notes", loadNotes_}, {"path", path_.string()}};
    }
    if (op == "project.save") {
        LumaProject& p = requireProject();
        fs::path path = args.contains("path") ? fs::path(stringArgument(args, "path")) : path_;
        if (path.empty())
            fail("failed-precondition", "the project has not been saved yet: give a path");
        const bool folder = args.value("folder", false);
        LumaProject saved = p;
        saved.info.modifiedUtc = resonant::utcNowIso8601();
        if (Status s = folder ? saveLumaFolder(saved, path) : saveLumaPackage(saved, path); !s)
            fail("io", s.message());
        p.info.modifiedUtc = saved.info.modifiedUtc;
        path_ = path;
        modified_ = false;
        ++changes_;
        return {{"path", path_.string()}};
    }
    if (op == "project.duplicate") {
        LumaProject& p = requireProject();
        const std::string previous = p.info.id;
        p.info.id = resonant::Id::generate().str();
        p.info.origin = "duplicate:" + previous;
        const std::string name = stringArgument(args, "name", false);
        p.info.name = name.empty() ? p.info.name + " (copy)" : name;
        p.info.createdUtc = p.info.modifiedUtc = resonant::utcNowIso8601();
        path_.clear();
        touch();
        return {{"id", p.info.id}, {"name", p.info.name}, {"origin", p.info.origin}};
    }
    if (op == "project.close") {
        project_.reset();
        path_.clear();
        modified_ = false;
        ++changes_;
        return json::object();
    }
    if (op == "project.get") {
        const LumaProject& p = requireProject();
        return {{"document", toDocument(p)}, {"notes", p.notes}, {"path", path_.string()}, {"modified", modified_}};
    }
    if (op == "project.rename") {
        const std::string name = stringArgument(args, "name");
        if (name.find_first_not_of(" \t") == std::string::npos)
            fail("invalid-argument", "a project needs a name");
        requireProject().info.name = name;
        touch();
        return {{"name", name}};
    }
    if (op == "project.setNotes") {
        requireProject().notes = stringArgument(args, "text");
        touch();
        return json::object();
    }

    if (op == "target.importImage") {
        LumaProject& p = requireProject();
        const fs::path path = stringArgument(args, "path");
        std::string extension = path.extension().string();
        for (char& c : extension)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (extension == ".jpeg")
            extension = ".jpg";
        if (extension != ".png" && extension != ".jpg" && extension != ".bmp" && extension != ".svg")
            fail("invalid-argument", "LumaForge imports PNG, JPEG, BMP and SVG images");
        std::error_code ec;
        const auto bytes = fs::file_size(path, ec);
        if (ec)
            fail("io", "cannot read " + path.filename().string());
        if (bytes == 0 || bytes > kMaxImportBytes)
            fail("invalid-argument", "the image is empty or larger than 64 MB");
        std::ifstream in(path, std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (!in && !in.eof())
            fail("io", "cannot read " + path.filename().string());
        // The engine reads it now, so a file it cannot read is refused here rather than at design time.
        auto size = pictureSize(extension, data);
        if (!size)
            fail("invalid-argument", "cannot read " + path.filename().string() + ": " + size.message());
        for (auto it = p.blobs.begin(); it != p.blobs.end();)
            it = it->first.rfind("target/original.", 0) == 0 ? p.blobs.erase(it) : std::next(it);
        const std::string name = "target/original" + extension;
        p.blobs[name] = std::move(data);
        p.target.kind = "image";
        p.target.image = name;
        p.target.imageName = path.filename().string();
        // The target takes the picture's proportions at the projected image's width, and starts
        // without processing: the earlier steps belonged to another picture.
        const auto [w, h] = size.value();
        p.target.width = p.projection.size;
        p.target.height = p.projection.size * h / w;
        p.target.processing = json::array();
        touch();
        return {{"image", name}, {"imageName", p.target.imageName}, {"bytes", bytes}, {"pixels", {w, h}}, {"width", p.target.width},
                {"height", p.target.height}};
    }
    if (op == "target.operations")
        return processingCatalogue();
    if (op == "target.preview" || op == "target.assess") {
        const LumaProject& p = requireProject();
        const int resolution = intArgument(args, "resolution", 256, 16, 1024);
        auto t = processTarget(p, resolution);
        if (!t)
            fail("failed-precondition", t.message());
        if (op == "target.assess") {
            json a = assessTarget(t.value().fitted, p).toJson();
            a["target"] = t.value().summary();
            return a;
        }
        json out = t.value().summary();
        const std::string path = stringArgument(args, "path", false);
        if (!path.empty()) {
            resonant::optics::Raster r(t.value().fitted.nx, t.value().fitted.ny);
            r.v = t.value().fitted.v;
            if (Status s = resonant::optics::writeGrayPng(path, r, 1.0); !s)
                fail("io", s.message());
            out["written"] = path;
        }
        return out;
    }
    if (op == "target.distribution") {
        const LumaProject& p = requireProject();
        const auto [width, height] = targetRectangle(p);
        const auto [gx, gy] = targetGrid(width, height, 128);
        const int nx = intArgument(args, "nx", gx, 2, 4096), ny = intArgument(args, "ny", gy, 2, 4096);
        if (nx * ny > 65536)
            fail("invalid-argument", "nx * ny must be at most 65536");
        auto t = processTarget(p, std::max(256, std::max(nx, ny)));
        if (!t)
            fail("failed-precondition", t.message());
        if (!t.value().hasDistribution)
            fail("failed-precondition", t.value().problem);
        const auto d = t.value().distribution.resampled(nx, ny);
        return {{"nx", d.nx},
                {"ny", d.ny},
                {"width", d.width},
                {"height", d.height},
                {"description", d.description},
                {"litFraction", d.litFraction()},
                {"values", d.values}};
    }
    if (op == "workflow.status") {
        const LumaProject& p = requireProject();
        json status = evaluateWorkflow(p).toJson();
        const Recommendation r = recommendArchitecture(p);
        status["recommendation"] = {{"architecture", r.architecture}, {"why", r.why.toJson()}};
        json notes = json::array();
        for (const Explanation& e : configurationNotes(p))
            notes.push_back(e.toJson());
        status["notes"] = notes;
        return status;
    }
    if (op == "workflow.update") {
        LumaProject& p = requireProject();
        const int stage = stageArgument(args);
        const json settings = args.value("settings", json::object());
        if (!settings.is_object())
            fail("invalid-argument", "'settings' must be an object");
        switch (stage) {
        case 1: {
            auto v = targetFromJson(settings, p.target);
            if (!v)
                fail("invalid-argument", v.message());
            if (v.value().kind == "image" && !v.value().image.empty() && !p.blobs.count(v.value().image))
                fail("invalid-argument", "target.image names '" + v.value().image + "', which the project does not contain");
            if (settings.contains("definition") && !v.value().definition.empty()) {
                // The engine checks a custom definition: it must draw on a small grid.
                auto drawn = resonant::optics::makeTargetDistribution(v.value().definition, 16, 16, p.projection.size,
                                                                      p.projection.size * v.value().height / v.value().width);
                if (!drawn)
                    fail("invalid-argument", "target.definition: " + drawn.message());
            }
            // The target's width is the projected image's width.
            if (settings.contains("width") && v.value().width != p.target.width) {
                p.projection.size = v.value().width;
            } else if (v.value().width != p.projection.size && v.value().width > 0) {
                v.value().height *= p.projection.size / v.value().width;
                v.value().width = p.projection.size;
            }
            p.target = v.take();
            break;
        }
        case 2: {
            auto v = lightFromJson(settings, p.light);
            if (!v)
                fail("invalid-argument", v.message());
            // Another preset starts from its own defaults unless parameters are given with it.
            if (v.value().preset != p.light.preset && !settings.contains("parameters"))
                v.value().parameters = json::object();
            if (Status s = validateLightParameters(v.value()); !s)
                fail("invalid-argument", s.message());
            p.light = v.take();
            break;
        }
        case 3: {
            auto v = projectionFromJson(settings, p.projection);
            if (!v)
                fail("invalid-argument", v.message());
            if (Status s = validateProjectionAdvanced(v.value()); !s)
                fail("invalid-argument", s.message());
            p.projection = v.take();
            // The target keeps its proportions at the projected image's width.
            if (p.target.width > 0 && p.target.width != p.projection.size) {
                p.target.height *= p.projection.size / p.target.width;
                p.target.width = p.projection.size;
            }
            break;
        }
        case 4:
        case 5: {
            auto v = designFromJson(settings, p.design);
            if (!v)
                fail("invalid-argument", v.message());
            if (Status s = validateDesignAdvanced(v.value()); !s)
                fail("invalid-argument", s.message());
            p.design = v.take();
            break;
        }
        case 6: {
            auto v = fabricationFromJson(settings, p.fabrication);
            if (!v)
                fail("invalid-argument", v.message());
            if (Status s = validateFabricationAdvanced(v.value()); !s)
                fail("invalid-argument", s.message());
            p.fabrication = v.take();
            break;
        }
        }
        touch();
        return evaluateWorkflow(p).toJson();
    }
    if (op == "workflow.confirm") {
        LumaProject& p = requireProject();
        const int stage = stageArgument(args);
        const WorkflowStatus before = evaluateWorkflow(p);
        if (stage >= 5)
            fail("failed-precondition", "stage " + std::to_string(stage) + " is complete when its results exist, not by confirmation");
        if (!before.stages[std::size_t(stage - 1)].available)
            fail("failed-precondition", "complete the stages before stage " + std::to_string(stage) + " first");
        if (stage == 1 && !p.target.hasContent())
            fail("failed-precondition", "the target is empty: type a word, choose a pattern or import an image");
        p.confirmed.insert(stage);
        touch();
        return evaluateWorkflow(p).toJson();
    }

    if (op == "examples.list") {
        if (examplesRoot_.empty())
            return json::array();
        auto catalog = loadExampleCatalog(examplesRoot_);
        if (!catalog)
            fail("unavailable", catalog.message());
        return catalog.value().toJson();
    }
    if (op == "examples.check") {
        const std::string id = stringArgument(args, "id");
        if (examplesRoot_.empty())
            fail("unavailable", "no example library is installed");
        auto catalog = loadExampleCatalog(examplesRoot_);
        if (!catalog)
            fail("unavailable", catalog.message());
        if (!catalog.value().find(id))
            fail("not-found", "there is no example '" + id + "'");
        fs::path rebuildInto;
        if (args.value("rebuild", false)) {
            std::error_code ec;
            rebuildInto = fs::temp_directory_path(ec) / ("lumaforge-check-" + id + "-" + resonant::Id::generate().str());
        }
        const ExampleCheck check = checkExample(catalog.value(), id, rebuildInto);
        if (!rebuildInto.empty()) {
            std::error_code ec;
            fs::remove_all(rebuildInto, ec);
        }
        return check.toJson();
    }
    if (op == "examples.open") {
        const std::string id = stringArgument(args, "id");
        if (examplesRoot_.empty())
            fail("unavailable", "no example library is installed");
        auto catalog = loadExampleCatalog(examplesRoot_);
        if (!catalog)
            fail("unavailable", catalog.message());
        if (!catalog.value().find(id))
            fail("not-found", "there is no example '" + id + "'");
        auto loaded = openExampleCopy(catalog.value(), id);
        if (!loaded)
            fail("failed-precondition", loaded.message());
        project_ = std::move(loaded.value().project);
        loadNotes_ = std::move(loaded.value().notes);
        path_.clear();
        modified_ = false;
        ++changes_;
        return {{"id", project_->info.id}, {"name", project_->info.name}, {"origin", project_->info.origin}};
    }

    if (op == "light.presets")
        return lightPresetsJson();
    if (op == "scene.get") {
        const LumaProject& p = requireProject();
        auto built = buildScene(p, sceneOptions(args));
        if (!built)
            fail("failed-precondition", built.message());
        const BuiltScene& b = built.value();
        return {{"scene", b.scene.toJson()},
                {"assembly", b.assembly.toJson()},
                {"blank", isBlank(b.assembly)},
                {"aperture", {{"width", b.aperture.width}, {"height", b.aperture.height}, {"front", b.aperture.front}}},
                {"screen",
                 {{"shape", b.screen.shape},
                  {"imageWidth", b.screen.imageWidth},
                  {"imageHeight", b.screen.imageHeight},
                  {"width", b.screen.width},
                  {"height", b.screen.height},
                  {"radius", b.screen.radius}}},
                {"quality", b.quality},
                {"configurationHash", b.configurationHash},
                {"notes", b.notes}};
    }
    if (op == "assembly.get") {
        const LumaProject& p = requireProject();
        auto a = projectAssembly(p);
        if (!a)
            fail("failed-precondition", a.message());
        const bool own = p.assembly.is_object() && p.assembly.contains("components") && !p.assembly["components"].empty();
        return {{"assembly", a.value().toJson()}, {"blank", isBlank(a.value())}, {"origin", own ? "project" : "blank"}};
    }
    if (op == "assembly.set") {
        LumaProject& p = requireProject();
        if (!args.contains("assembly"))
            fail("invalid-argument", "the argument 'assembly' is required");
        auto a = resonant::optics::OpticalAssembly::fromJson(args["assembly"]);
        if (!a)
            fail("invalid-argument", a.message());
        if (a.value().components.empty())
            fail("invalid-argument", "an assembly needs at least one component (assembly.reset returns to the blank)");
        p.assembly = a.value().toJson();
        touch();
        return {{"components", a.value().components.size()}, {"blank", isBlank(a.value())}};
    }
    if (op == "assembly.reset") {
        requireProject().assembly = json::object();
        touch();
        return json::object();
    }
    if (op == "simulation.run") {
        auto prepared = prepareSimulation(sceneOptions(args));
        if (!prepared)
            fail("failed-precondition", prepared.message());
        const resonant::optics::TraceResult r = resonant::optics::trace(prepared.value().compiled);
        auto entry = recordSimulation(prepared.value(), r);
        if (!entry)
            fail("failed-precondition", entry.message());
        return {{"run", entry.value()}, {"current", true}, {"description", describeSimulation(entry.value())}};
    }
    if (op == "design.feasibility")
        return assessFeasibility(requireProject()).toJson();
    if (op == "design.methods") {
        const GoalSettings g = goalSettings(requireProject());
        return {{"methods", designMethodsJson()},
                {"goal", requireProject().design.goal},
                {"objectives",
                 {{"weightNcc", g.weightNcc},
                  {"weightSsim", g.weightSsim},
                  {"weightRmse", g.weightRmse},
                  {"weightEfficiency", g.weightEfficiency},
                  {"smoothing", g.smoothing},
                  {"maxSlope", g.maxSlope},
                  {"maxSag", g.maxSag}}}};
    }
    if (op == "design.run") {
        DesignOptions o;
        o.quality = stringArgument(args, "quality", false);
        o.method = stringArgument(args, "method", false);
        o.corrections = intArgument(args, "corrections", -1, -1, 10);
        if (args.contains("sensitivity")) {
            if (!args["sensitivity"].is_boolean())
                fail("invalid-argument", "the argument 'sensitivity' must be true or false");
            o.sensitivity = args["sensitivity"].get<bool>();
        }
        if (args.contains("refine")) {
            if (!args["refine"].is_boolean())
                fail("invalid-argument", "the argument 'refine' must be true or false");
            o.refine = args["refine"].get<bool>();
        }
        const DesignFeasibility f = assessFeasibility(requireProject());
        if (!f.canCalculate())
            fail("failed-precondition", f.summary);
        auto outcome = calculateDesign(requireProject(), o);
        if (!outcome)
            fail("failed-precondition", outcome.message());
        auto entry = recordDesign(outcome.value());
        if (!entry)
            fail("failed-precondition", entry.message());
        return {{"design", entry.value()}, {"current", true}, {"description", describeDesign(entry.value())}};
    }
    if (op == "conditions.get")
        return conditionsJson(requireProject());
    if (op == "conditions.set") {
        LumaProject& p = requireProject();
        if (!args.contains("conditions") || !args["conditions"].is_array())
            fail("invalid-argument", "the argument 'conditions' must be a list ([] for none)");
        LumaProject changed = p;
        if (args["conditions"].empty())
            changed.design.advanced.erase("conditions");
        else
            changed.design.advanced["conditions"] = args["conditions"];
        if (Status s = validateDesignAdvanced(changed.design); !s)
            fail("invalid-argument", s.message());
        for (std::size_t k = 1; k <= args["conditions"].size(); ++k)
            if (Status s = validateLightParameters(conditionProject(changed, k).light); !s)
                fail("invalid-argument", "conditions[" + std::to_string(k - 1) + "].light: " + s.message());
        p.design = changed.design;
        touch();
        return conditionsJson(p);
    }
    if (op == "study.parameters") {
        json list = json::array();
        for (const SweepParameter& sp : sweepParameters(requireProject()))
            list.push_back({{"id", sp.id}, {"label", sp.label}, {"unit", sp.unit}, {"scale", sp.scale}, {"from", sp.from}, {"to", sp.to},
                            {"current", sp.current}, {"categorical", sp.categorical}, {"description", sp.description}});
        return list;
    }
    if (op == "study.sweep" || op == "study.robustness" || op == "study.colour") {
        const std::string quality = args.contains("quality") ? stringArgument(args, "quality") : std::string("preview");
        const std::string path = stringArgument(args, "path", false);
        json summary;
        if (op == "study.sweep") {
            const std::string parameter = stringArgument(args, "parameter");
            std::vector<double> values;
            std::vector<std::string> materials;
            if (args.contains("values")) {
                if (!args["values"].is_array())
                    fail("invalid-argument", "the argument 'values' must be a list of numbers (SI)");
                for (const json& v : args["values"]) {
                    if (!v.is_number())
                        fail("invalid-argument", "the argument 'values' must be a list of numbers (SI)");
                    values.push_back(v.get<double>());
                }
            } else if (args.contains("materials")) {
                if (!args["materials"].is_array())
                    fail("invalid-argument", "the argument 'materials' must be a list of material ids");
                for (const json& v : args["materials"]) {
                    if (!v.is_string())
                        fail("invalid-argument", "the argument 'materials' must be a list of material ids");
                    materials.push_back(v.get<std::string>());
                }
            } else {
                const auto params = sweepParameters(requireProject());
                const auto found = std::find_if(params.begin(), params.end(), [&](const SweepParameter& sp) { return sp.id == parameter; });
                if (found == params.end())
                    fail("invalid-argument", "'" + parameter + "' cannot be swept for this project");
                if (found->categorical)
                    fail("invalid-argument", "give the materials to compare: materials: [ids]");
                auto number = [&](const char* key, double fallback) {
                    if (!args.contains(key))
                        return fallback;
                    if (!args[key].is_number())
                        fail("invalid-argument", std::string("the argument '") + key + "' must be a number (SI)");
                    return args[key].get<double>();
                };
                values = sweepValues(number("from", found->from), number("to", found->to), intArgument(args, "steps", 5, 1, 24));
            }
            auto r = runSweep(requireProject(), parameter, values, materials, quality);
            if (!r)
                fail("failed-precondition", r.message());
            summary = r.value().toJson();
            if (!path.empty()) {
                std::error_code ec;
                std::filesystem::create_directories(path, ec);
                const SweepResult& sr = r.value();
                double sumT = 0;
                for (double v : sr.target.v)
                    sumT += v;
                const double white = sr.target.v.empty() ? 1.0 : *std::max_element(sr.target.v.begin(), sr.target.v.end());
                json written = json::array();
                if (Status st = resonant::optics::writeGrayPng((std::filesystem::path(path) / "target.png").string(), sr.target, white); !st)
                    fail("io", st.message());
                written.push_back("target.png");
                for (std::size_t k = 0; k < sr.points.size(); ++k) {
                    resonant::optics::Raster pic = sr.points[k].picture;
                    double sum = 0;
                    for (double v : pic.v)
                        sum += v;
                    for (double& v : pic.v)
                        v *= sum > 0 ? sumT / sum : 0.0;
                    const std::string name = "point-" + std::to_string(k + 1) + ".png";
                    if (Status st = resonant::optics::writeGrayPng((std::filesystem::path(path) / name).string(), pic, white); !st)
                        fail("io", st.message());
                    written.push_back(name);
                }
                summary["written"] = written;
            }
        } else if (op == "study.robustness") {
            auto r = robustnessAnalysis(requireProject(), quality);
            if (!r)
                fail("failed-precondition", r.message());
            summary = r.value().toJson();
        } else {
            auto r = colourAnalysis(requireProject(), quality);
            if (!r)
                fail("failed-precondition", r.message());
            summary = r.value().toJson();
            if (!path.empty()) {
                std::error_code ec;
                std::filesystem::create_directories(path, ec);
                json written = json::array();
                const auto& c = r.value().chromatic;
                for (auto [name, image] : {std::pair<const char*, const resonant::optics::ColorImage*>{"colours.png", &c.combined},
                                           {"white-light.png", &c.whiteLight}}) {
                    if (image->width == 0)
                        continue;
                    float peak = 0;
                    for (float v : image->rgb)
                        peak = std::max(peak, v);
                    if (Status st = resonant::optics::writeColorPng((std::filesystem::path(path) / name).string(), *image, peak > 0 ? peak : 1.0); !st)
                        fail("io", st.message());
                    written.push_back(name);
                }
                summary["written"] = written;
            }
        }
        if (args.value("record", false)) {
            json kept = summary;
            kept.erase("written");
            auto entry = recordStudy(op.substr(6), kept);
            if (!entry)
                fail("failed-precondition", entry.message());
            summary["id"] = entry.value()["id"];
        }
        return summary;
    }
    if (op == "study.list") {
        json list = json::array();
        for (const json& h : requireProject().history)
            if (h.is_object() && h.value("kind", std::string()) == "study")
                list.push_back(h);
        return list;
    }
    if (op == "propagation.models")
        return {{"models", propagationModelsJson()}, {"diffraction", project_ ? diffractionEstimate(*project_).toJson() : json(nullptr)}};
    if (op == "design.list") {
        const LumaProject& p = requireProject();
        json list = json::array();
        for (const json& h : p.history)
            if (h.is_object() && h.value("kind", std::string()) == "design")
                list.push_back({{"id", h.value("id", std::string())},
                                {"createdUtc", h.value("createdUtc", std::string())},
                                {"quality", h.value("quality", std::string())},
                                {"method", h.value("method", std::string())},
                                {"verdict", h.value("analysis", json::object()).value("verdict", std::string())},
                                {"validated", h.value("validated", false)},
                                {"hasFiles", !h.value("files", json::object()).empty()},
                                {"current", designCurrent(p, h)}});
        return list;
    }
    if (op == "design.get" || op == "design.images" || op == "design.report") {
        const LumaProject& p = requireProject();
        const std::string id = stringArgument(args, "id", false);
        const json* d = id.empty() ? latestDesign(p) : findDesign(p, id);
        if (!d)
            fail("not-found", id.empty() ? std::string("the project has no design yet") : "there is no design '" + id + "'");
        if (op == "design.get")
            return {{"design", *d}, {"current", designCurrent(p, *d)}, {"description", describeDesign(*d)}};
        const std::string path = stringArgument(args, "path", false);
        if (op == "design.report") {
            const std::string file = d->value("files", json::object()).value("report", std::string());
            const auto blob = p.blobs.find(file);
            if (file.empty() || blob == p.blobs.end())
                fail("failed-precondition", "only the newest design keeps its report; calculate again to see this one");
            json report = json::parse(blob->second, nullptr, false);
            if (report.is_discarded())
                fail("failed-precondition", "the design's report cannot be read");
            if (!path.empty()) {
                std::ofstream out(path);
                if (!(out << report.dump(1) << "\n"))
                    fail("io", "cannot write " + path);
            }
            return report;
        }
        const int condition = intArgument(args, "condition", 0, 0, kMaxExtraConditions);
        auto images = designImages(p, *d, condition);
        if (!images)
            fail("failed-precondition", images.message());
        const DesignImages& im = images.value();
        json out = {{"id", d->value("id", std::string())},
                    {"nx", im.nx},
                    {"ny", im.ny},
                    {"width", im.width},
                    {"height", im.height},
                    {"surfaceNodes", {im.surfaceNx, im.surfaceNy}},
                    {"surfaceSize", {im.surfaceWidth, im.surfaceHeight}},
                    {"layout", "row j * nx + i; i along the image's x (the viewer's right), j up"},
                    {"units",
                     {{"target", "relative, peak 1"},
                      {"predicted", "W per cell (the solver's own trace)"},
                      {"validated", "W/m^2 (the independent forward simulation)"},
                      {"difference", "validated scaled to the target's total, minus the target"},
                      {"heights", "m along the face's outward normal"}}}};
        if (args.value("values", false)) {
            out["target"] = im.target;
            out["predicted"] = im.predicted;
            out["validated"] = im.validated;
            out["difference"] = im.difference;
            out["heights"] = im.heights;
        }
        if (!path.empty()) {
            namespace optics = resonant::optics;
            std::error_code ec;
            std::filesystem::create_directories(path, ec);
            auto raster = [](int nx, int ny, const std::vector<double>& v) {
                optics::Raster r(nx, ny);
                r.v = v;
                return r;
            };
            const optics::Raster T = raster(im.nx, im.ny, im.target), V = raster(im.nx, im.ny, im.validated),
                                 P = raster(im.nx, im.ny, im.predicted), D = raster(im.nx, im.ny, im.difference),
                                 H = raster(im.surfaceNx, im.surfaceNy, im.heights);
            double sumT = 0, sumV = 0, sumP = 0;
            for (std::size_t k = 0; k < T.v.size(); ++k) {
                sumT += T.v[k];
                sumV += V.v[k];
                sumP += k < P.v.size() ? P.v[k] : 0.0;
            }
            optics::Raster Vs = V, Ps = P;  // on the target's scale
            for (double& v : Vs.v)
                v *= sumV > 0 ? sumT / sumV : 0.0;
            for (double& v : Ps.v)
                v *= sumP > 0 ? sumT / sumP : 0.0;
            const double white = *std::max_element(T.v.begin(), T.v.end());
            const double hmax = H.v.empty() ? 0.0 : *std::max_element(H.v.begin(), H.v.end());
            json written = json::array();
            if (!P.v.empty()) {
                if (Status st = optics::writeGrayPng((std::filesystem::path(path) / "predicted.png").string(), Ps, white); !st)
                    fail("io", std::string("predicted.png: ") + st.message());
                written.push_back("predicted.png");
            }
            for (auto [name, status] : {std::pair<const char*, Status>{"target.png", optics::writeGrayPng((std::filesystem::path(path) / "target.png").string(), T, white)},
                                        {"validated.png", optics::writeGrayPng((std::filesystem::path(path) / "validated.png").string(), Vs, white)},
                                        {"difference.png", optics::writeDivergingPng((std::filesystem::path(path) / "difference.png").string(), D, 0.5 * white)},
                                        {"surface.png", optics::writeGrayPng((std::filesystem::path(path) / "surface.png").string(), H, hmax > 0 ? hmax : 1.0)}}) {
                if (!status)
                    fail("io", std::string(name) + ": " + status.message());
                written.push_back(name);
            }
            out["written"] = written;
        }
        return out;
    }
    if (op == "simulation.list") {
        const LumaProject& p = requireProject();
        json list = json::array();
        for (const json& h : p.history)
            if (h.is_object() && h.value("kind", std::string()) == "forward-simulation")
                list.push_back({{"id", h.value("id", std::string())},
                                {"createdUtc", h.value("createdUtc", std::string())},
                                {"quality", h.value("quality", std::string())},
                                {"rays", h.value("rays", 0)},
                                {"blank", h.value("blank", true)},
                                {"hasFiles", !h.value("files", json::object()).empty()},
                                {"current", simulationCurrent(p, h)}});
        return list;
    }
    if (op == "simulation.get" || op == "simulation.irradiance") {
        const LumaProject& p = requireProject();
        const std::string id = stringArgument(args, "id", false);
        const json* run = id.empty() ? latestSimulation(p) : findSimulation(p, id);
        if (!run)
            fail("not-found", id.empty() ? std::string("the project has no simulation yet") : "there is no simulation '" + id + "'");
        if (op == "simulation.get")
            return {{"run", *run}, {"current", simulationCurrent(p, *run)}, {"description", describeSimulation(*run)}};
        auto image = simulationImage(p, *run);
        if (!image)
            fail("failed-precondition", image.message());
        const ScreenImage& s = image.value();
        return {{"id", run->value("id", std::string())},
                {"nx", s.nx},
                {"ny", s.ny},
                {"width", s.width},
                {"height", s.height},
                {"imageWidth", s.imageWidth},
                {"imageHeight", s.imageHeight},
                {"unit", "W/m^2"},
                {"layout", "row j * nx + i; i along the surface's local x (the viewer's right), j along its local y (up)"},
                {"peak", s.peak()},
                {"mean", s.mean()},
                {"irradiance", s.irradiance}};
    }

    if (op == "fabrication.options") {
        const LumaProject& p = requireProject();
        auto options = fabricationOptions(p);
        json formats = json::array();
        for (const auto& f : resonant::fabrication::meshFormats())
            formats.push_back({{"id", f.id}, {"extension", f.extension}, {"name", f.name}, {"units", f.units}});
        return {{"workflows", resonant::fabrication::fabricationWorkflowIds()},
                {"workflow", p.fabrication.workflow},
                {"options", options ? options.value().toJson() : json(nullptr)},
                {"problem", options ? std::string() : options.message()},
                {"defaults", resonant::fabrication::FabricationOptions{}.toJson()},
                {"formats", formats}};
    }
    if (op == "fabrication.generate") {
        auto g = generateGeometry(args);
        if (!g)
            fail("failed-precondition", g.message());
        return g.value().summary();
    }
    if (op == "fabrication.export") {
        json overrides = json::object();
        for (const char* key : {"workflow", "options", "component"})
            if (args.contains(key))
                overrides[key] = args[key];
        auto g = generateGeometry(overrides);
        if (!g)
            fail("failed-precondition", g.message());
        ExportRequest request;
        request.directory = stringArgument(args, "directory", true);
        request.baseName = stringArgument(args, "baseName", false);
        if (args.contains("formats")) {
            if (!args["formats"].is_array())
                fail("invalid-argument", "formats: a list of format ids");
            request.formats.clear();
            for (const json& f : args["formats"]) {
                if (!f.is_string())
                    fail("invalid-argument", "formats: a list of format ids");
                request.formats.push_back(f.get<std::string>());
            }
        }
        auto entry = recordExport(g.value(), request);
        if (!entry)
            fail("failed-precondition", entry.message());
        return {{"export", entry.value()}, {"summary", g.value().summary()}};
    }
    if (op == "fabrication.exports")
        return requireProject().exports;
    if (op == "fabrication.report") {
        const LumaProject& p = requireProject();
        const std::string id = stringArgument(args, "id", false);
        const json* found = nullptr;
        for (const json& e : p.exports)
            if (e.is_object() && (id.empty() || e.value("id", std::string()) == id))
                found = &e;
        if (!found)
            fail("not-found", id.empty() ? std::string("the project has no export yet") : "there is no export '" + id + "'");
        const auto blob = p.blobs.find(found->value("report", std::string()));
        if (blob == p.blobs.end())
            fail("not-found", "the export's report is not in the project");
        return json::parse(blob->second);
    }

    if (op == "revisions.list") {
        json list = json::array();
        for (const Revision& r : requireProject().revisions)
            list.push_back({{"id", r.id}, {"parent", r.parent}, {"createdUtc", r.createdUtc}, {"summary", r.summary}, {"metrics", r.metrics}});
        return list;
    }
    if (op == "revisions.create") {
        LumaProject& p = requireProject();
        Revision r;
        r.id = "rev-" + std::to_string(p.revisions.size() + 1);
        r.parent = p.revisions.empty() ? std::string() : p.revisions.back().id;
        r.createdUtc = resonant::utcNowIso8601();
        r.summary = stringArgument(args, "summary", false);
        r.snapshot = p.designSnapshot();
        p.revisions.push_back(r);
        touch();
        return {{"id", r.id}, {"parent", r.parent}};
    }
    if (op == "revisions.revert") {
        LumaProject& p = requireProject();
        const std::string id = stringArgument(args, "id");
        for (const Revision& r : p.revisions)
            if (r.id == id) {
                if (Status s = p.restoreSnapshot(r.snapshot); !s)
                    fail("failed-precondition", "revision " + id + " cannot be restored: " + s.message());
                touch();
                return {{"restored", id}};
            }
        fail("not-found", "there is no revision '" + id + "'");
    }
    if (op == "revisions.compare") {
        const LumaProject& p = requireProject();
        auto snapshotOf = [&](const std::string& id) -> json {
            if (id.empty() || id == "current")
                return p.designSnapshot();
            for (const Revision& r : p.revisions)
                if (r.id == id)
                    return r.snapshot;
            fail("not-found", "there is no revision '" + id + "'");
        };
        const std::string from = stringArgument(args, "from");
        const std::string to = stringArgument(args, "to", false);
        return {{"from", from}, {"to", to.empty() ? "current" : to}, {"differences", compareSnapshots(snapshotOf(from), snapshotOf(to))}};
    }
    if (op == "diffractive.get") {
        const LumaProject& p = requireProject();
        json design = p.diffractive;
        if (design.empty()) {
            auto designed = withRecommendedStructure(DiffractiveDesign{});
            design = designed ? designed.value().toJson() : DiffractiveDesign{}.toJson();
        }
        return {{"kind", p.kind}, {"design", design}};
    }
    if (op == "diffractive.set") {
        LumaProject& p = requireProject();
        if (!args.contains("design"))
            fail("invalid-argument", "the argument 'design' is required");
        auto d = diffractiveDesignFromJson(args["design"]);
        if (!d)
            fail("invalid-argument", d.message());
        p.kind = isHologramGoal(d.value().goal) ? "hologram" : "diffractive";
        p.diffractive = d.value().toJson();
        touch();
        return {{"kind", p.kind}, {"design", p.diffractive}};
    }
    if (op == "diffractive.design") {
        LumaProject& p = requireProject();
        json given = args.value("design", json());
        if (given.is_null())
            given = p.kind == "diffractive" || p.kind == "hologram" ? p.diffractive : json();
        if (!given.is_object() || given.empty())
            fail("invalid-argument", "'design' is required (the open project has no diffractive design)");
        auto d = diffractiveDesignFromJson(given);
        if (!d)
            fail("invalid-argument", d.message());
        if (d.value().goal != "beam-shape" && !isHologramGoal(d.value().goal) && !isTwoImagesGoal(d.value().goal))
            fail("invalid-argument", "only a beam-shape, image, hologram or two-images design is inverse-designed (its goal is '" +
                                         d.value().goal + "')");
        const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
        resonant::compute::ThreadPool pool(static_cast<int>(cores > 2 ? cores - 1 : cores));
        if (isTwoImagesGoal(d.value().goal)) {
            // One element for two conditions (REQ-CHAT-20261206-026): each condition's independent propagation.
            auto two = designTwoImages(d.value(), false, &pool);
            if (!two)
                fail("invalid-argument", two.message());
            const resonant::optics::WaveConditionsResult& r = two.value().result;
            json conditions = json::array();
            for (const resonant::optics::WaveConditionOutcome& o : r.outcomes) {
                const resonant::optics::WaveDesignMetrics& m = o.validation.metrics;
                json c = {{"name", o.name},
                          {"metrics", {{"efficiency", m.efficiency}, {"correlation", m.correlation}, {"rmsError", m.rmsError},
                                       {"uniformity", m.uniformity}, {"speckleContrast", m.speckleContrast}}},
                          {"pictureCorrelation", o.pictureCorrelation},
                          {"reliable", o.validation.reliable}};
                c["alone"] = o.aloneValidated ? json{{"efficiency", o.alone.metrics.efficiency}, {"correlation", o.alone.metrics.correlation}}
                                              : json(nullptr);
                conditions.push_back(c);
            }
            json history = json::array();
            for (const auto& it : r.history)
                history.push_back({{"stage", it.stage}, {"iteration", it.iteration}, {"error", it.error}});
            p.kind = "diffractive";
            p.diffractive = two.value().design.toJson();
            touch();
            return {{"conditions", conditions},     {"depth", r.depth},           {"levels", r.levels},
                    {"analysis", r.analysis},       {"compromises", r.compromises}, {"history", history},
                    {"statements", r.statements},   {"seconds", r.seconds},       {"designKey", two.value().design.designKey}};
        }
        if (isHologramGoal(d.value().goal)) {
            auto hologram = designHologramElement(d.value(), false, &pool);
            if (!hologram)
                fail("invalid-argument", hologram.message());
            const resonant::optics::HologramResult& r = hologram.value().result;
            const resonant::optics::WaveDesignMetrics& m = r.reconstruction.metrics;
            const auto& e = r.reconstruction.energy;
            json history = json::array();
            for (const auto& it : r.design.history)
                history.push_back({{"stage", it.stage}, {"iteration", it.iteration}, {"error", it.error}});
            p.kind = "hologram";
            p.diffractive = hologram.value().design.toJson();
            touch();
            return {{"encoding", resonant::optics::hologramEncodingId(r.encoding)},
                    {"algorithm", r.algorithm},
                    {"metrics", {{"efficiency", m.efficiency}, {"windowShare", m.windowShare}, {"rmsError", m.rmsError},
                                 {"correlation", m.correlation}, {"uniformity", m.uniformity}, {"speckleContrast", m.speckleContrast},
                                 {"outsideShare", m.outsideShare}}},
                    {"energy", {{"incident", e.incident}, {"absorbed", e.absorbed}, {"window", e.window}, {"signal", e.signal},
                                {"outsideWindow", e.outsideWindow}, {"unaccounted", e.unaccounted}}},
                    {"validation", {{"method", r.reconstruction.method}, {"upsample", r.reconstruction.upsample},
                                    {"padding", r.reconstruction.padding}, {"grid", r.reconstruction.gridNx},
                                    {"reliable", r.reconstruction.reliable}}},
                    {"history", history},
                    {"statements", r.statements},
                    {"seconds", r.seconds},
                    {"designKey", hologram.value().design.designKey}};
        }
        auto designed = designBeamShaper(d.value(), false, &pool);
        if (!designed)
            fail("invalid-argument", designed.message());
        const resonant::optics::WaveDesignResult& r = designed.value().result;
        auto metrics = [](const resonant::optics::WaveDesignMetrics& m) {
            return json{{"efficiency", m.efficiency}, {"windowShare", m.windowShare}, {"rmsError", m.rmsError},
                        {"correlation", m.correlation}, {"uniformity", m.uniformity}, {"speckleContrast", m.speckleContrast},
                        {"outsideShare", m.outsideShare}};
        };
        json history = json::array();
        for (const auto& it : r.history)
            history.push_back({{"stage", it.stage}, {"iteration", it.iteration}, {"error", it.error}});
        const auto& e = r.validation.energy;
        p.kind = "diffractive";
        p.diffractive = designed.value().design.toJson();
        touch();
        return {{"algorithm", r.algorithm},
                {"initial", r.initial},
                {"metrics", metrics(r.validation.metrics)},
                {"initialMetrics", r.initialValidated ? metrics(r.initialValidation.metrics) : json(nullptr)},
                {"continuousMetrics", metrics(r.continuousValidation.metrics)},
                {"energy", {{"incident", e.incident}, {"window", e.window}, {"signal", e.signal}, {"outsideWindow", e.outsideWindow},
                            {"unaccounted", e.unaccounted}}},
                {"validation", {{"method", r.validation.method}, {"upsample", r.validation.upsample}, {"padding", r.validation.padding},
                                {"grid", r.validation.gridNx}, {"reliable", r.validation.reliable}}},
                {"history", history},
                {"statements", r.statements},
                {"seconds", r.seconds},
                {"designKey", designed.value().design.designKey}};
    }
    // The diffractive designer, fabrication feasibility and Playground (DiffractiveOperations.h),
    // with the open diffractive project's design when none is given.
    {
        const json projectDesign =
            project_ && (project_->kind == "diffractive" || project_->kind == "hologram") ? project_->diffractive : json();
        // The Hybrid Optical Assembly (REQ-CHAT-20261206-026): the open hybrid project's assembly.
        if (op == "hybrid.get") {
            const LumaProject& p = requireProject();
            return {{"kind", p.kind}, {"assembly", p.kind == "hybrid" ? p.diffractive : defaultHybridAssembly().toJson()}};
        }
        if (op == "hybrid.set") {
            LumaProject& p = requireProject();
            if (!args.contains("assembly"))
                fail("invalid-argument", "the argument 'assembly' is required");
            auto a = HybridAssembly::fromJson(args["assembly"]);
            if (!a)
                fail("invalid-argument", a.message());
            if (Status v = validateHybrid(a.value()); !v)
                fail("invalid-argument", v.message());
            p.kind = "hybrid";
            p.diffractive = a.value().toJson();
            touch();
            return {{"kind", p.kind}, {"assembly", p.diffractive}};
        }
        const json projectAssembly = project_ && project_->kind == "hybrid" ? project_->diffractive : json();
        if (std::optional<Result<json>> h = hybridOperation(op, args, projectAssembly, projectDesign)) {
            if (!*h)
                fail("invalid-argument", h->message());
            return std::move(h->value());
        }
        // The fabrication engineering (FabricationOperations.h): the library, the project's choice
        // and its own profiles and calibrations.
        {
            FabricationContext context;
            context.hasProject = project_.has_value();
            context.projectDesign = projectDesign;
            if (project_) {
                context.section = project_->fabricationEngineering;
                context.calibrations = project_->calibrations;
            }
            context.userDirectory = fabricationLibrary_;
            FabricationUpdate update;
            if (std::optional<Result<json>> f = fabricationOperation(op, args, context, update)) {
                if (!*f)
                    fail("invalid-argument", f->message());
                if (update.changed && project_) {
                    project_->fabricationEngineering = update.section;
                    project_->calibrations = update.calibrations;
                    touch();
                }
                return std::move(f->value());
            }
        }
        // The laboratory (LaboratoryOperations.h): the project's experiments, their files and the
        // calibration runs.
        {
            LaboratoryContext context;
            context.project = project_ ? &*project_ : nullptr;
            context.userDirectory = fabricationLibrary_;
            LaboratoryUpdate update;
            if (std::optional<Result<json>> l = laboratoryOperation(op, args, context, update)) {
                if (!*l)
                    fail("invalid-argument", l->message());
                if (project_ && (update.changed || update.fabrication.changed || !update.blobs.empty())) {
                    applyLaboratoryUpdate(*project_, update);
                    touch();
                }
                return std::move(l->value());
            }
        }
        if (std::optional<Result<json>> d = diffractiveOperation(op, args, projectDesign)) {
            if (!*d)
                fail("invalid-argument", d->message());
            return std::move(d->value());
        }
        // The Advanced Workspace's analyses (REQ-CHAT-20261206-029, DiffractiveAnalysis.h).
        if (std::optional<Result<json>> a = diffractiveAnalysisOperation(op, args, projectDesign)) {
            if (!*a)
                fail("invalid-argument", a->message());
            return std::move(a->value());
        }
    }
    // The wave optics, diffractive and Demo Studio operations (WaveOperations.h).
    if (std::optional<Result<json>> wave = waveOperation(op, args, demosRoot())) {
        if (!*wave)
            fail("invalid-argument", wave->message());
        return std::move(wave->value());
    }
    fail("not-found", "there is no operation '" + op + "'");
}

}  // namespace lumaforge
