// LumaForgeService's laboratory operations (REQ-CHAT-20261206-028). See LaboratoryOperations.h.
#include "LaboratoryOperations.h"

#include "LumaLaboratory.h"

#include "compute/ThreadPool.h"
#include "fabrication/ProcessCalibration.h"
#include "foundation/Time.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <stdexcept>
#include <thread>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
namespace fab = resonant::fabrication;
namespace fs = std::filesystem;

namespace {

using R = Result<json>;

std::string text(const json& args, const char* key, const std::string& fallback = {})
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_string())
        throw std::invalid_argument(std::string("'") + key + "' must be a string");
    return it->get<std::string>();
}

bool flag(const json& args, const char* key, bool fallback)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_boolean())
        throw std::invalid_argument(std::string("'") + key + "' must be true or false");
    return it->get<bool>();
}

const LumaProject& requireProject(const LaboratoryContext& ctx)
{
    if (!ctx.project)
        throw std::invalid_argument("no project is open: experiments are kept in a project (create or open one)");
    return *ctx.project;
}

FabricationContext fabricationContext(const LaboratoryContext& ctx)
{
    FabricationContext f;
    f.hasProject = ctx.project != nullptr;
    if (ctx.project) {
        const LumaProject& p = *ctx.project;
        f.projectDesign = p.kind == "diffractive" || p.kind == "hologram" ? p.diffractive : json();
        f.section = p.fabricationEngineering;
        f.calibrations = p.calibrations;
    }
    f.userDirectory = ctx.userDirectory;
    return f;
}

BlobLookup lookup(const LaboratoryContext& ctx, const LaboratoryUpdate& update)
{
    return [&ctx, &update](const std::string& path) -> const std::string* {
        if (auto it = update.blobs.find(path); it != update.blobs.end())
            return &it->second;
        if (ctx.project)
            if (auto it = ctx.project->blobs.find(path); it != ctx.project->blobs.end())
                return &it->second;
        return nullptr;
    };
}

json experimentsOf(const LaboratoryContext& ctx, const LaboratoryUpdate& update)
{
    if (update.changed)
        return update.experiments;
    return ctx.project && ctx.project->experiments.is_array() ? ctx.project->experiments : json::array();
}

json requireExperiment(const json& experiments, const std::string& id)
{
    if (id.empty())
        throw std::invalid_argument("'experiment' (an id of experiment.list) is required");
    const json* e = findExperiment(experiments, id);
    if (!e)
        throw std::invalid_argument("the project has no experiment '" + id + "'");
    return *e;
}

void store(LaboratoryUpdate& update, json experiments, const json& experiment)
{
    bool replaced = false;
    for (json& e : experiments)
        if (e.value("id", std::string()) == experiment.value("id", std::string())) {
            e = experiment;
            replaced = true;
        }
    if (!replaced)
        experiments.push_back(experiment);
    update.experiments = std::move(experiments);
    update.changed = true;
}

json listEntry(const json& e)
{
    json j = {{"id", e.value("id", std::string())},
              {"name", e.value("name", std::string())},
              {"kind", e.value("kind", std::string())},
              {"status", e.value("status", std::string())},
              {"revision", e.value("revision", 1)},
              {"createdUtc", e.value("createdUtc", std::string())},
              {"modifiedUtc", e.value("modifiedUtc", std::string())},
              {"measurements", e.value("measurements", json::array()).size()},
              {"photographs", e.value("photographs", json::array()).size()},
              {"analyses", e.value("analyses", json::array()).size()}};
    if (e.contains("artifact"))
        j["artifact"] = e["artifact"].value("id", std::string());
    if (e.contains("design"))
        j["goal"] = e["design"].value("goal", json());
    return j;
}

std::string readFile(const std::string& path)
{
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec)
        throw std::invalid_argument("cannot read " + path);
    if (size > (std::uintmax_t(256) << 20))
        throw std::invalid_argument(path + " is larger than 256 MB");
    std::ifstream in(path, std::ios::binary);
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!in && !in.eof())
        throw std::invalid_argument("cannot read " + path);
    return data;
}

std::string base64Decode(const std::string& in)
{
    static const std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int value = 0, bits = -8;
    for (char c : in) {
        if (c == '=' || std::isspace(static_cast<unsigned char>(c)))
            continue;
        const auto k = chars.find(c);
        if (k == std::string::npos)
            throw std::invalid_argument("'data' is not base64");
        value = (value << 6) + static_cast<int>(k);
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<char>((value >> bits) & 0xff));
            bits -= 8;
        }
    }
    return out;
}

std::unique_ptr<resonant::compute::ThreadPool> poolFor(const LaboratoryContext& ctx)
{
    if (ctx.pool)
        return nullptr;
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    return std::make_unique<resonant::compute::ThreadPool>(static_cast<int>(cores > 2 ? cores - 1 : cores));
}

R create(const json& args, const LaboratoryContext& ctx, LaboratoryUpdate& update)
{
    const LumaProject& p = requireProject(ctx);
    const auto own = poolFor(ctx);
    auto d = createDesignExperiment(p, p.fabricationEngineering.value("selection", json::object()), args, ctx.pool ? ctx.pool : own.get());
    if (!d)
        return R::failure(d.message());
    store(update, experimentsOf(ctx, update), d.value().experiment);
    for (auto& [k, v] : d.value().blobs)
        update.blobs[k] = v;
    return d.value().experiment;
}

R list(const json& args, const LaboratoryContext& ctx, const LaboratoryUpdate& update)
{
    const std::string kind = text(args, "kind");
    json out = json::array();
    for (const json& e : experimentsOf(ctx, update))
        if (kind.empty() || e.value("kind", std::string()) == kind)
            out.push_back(listEntry(e));
    json result = {{"experiments", out}, {"hasProject", ctx.project != nullptr}};
    if (ctx.project)
        result["designFingerprint"] = designFingerprint(*ctx.project);
    return result;
}

R get(const json& args, const LaboratoryContext& ctx, const LaboratoryUpdate& update)
{
    const json e = requireExperiment(experimentsOf(ctx, update), text(args, "id"));
    json out = e;
    if (args.contains("revision") && !args["revision"].is_null()) {
        const int r = args["revision"].get<int>();
        if (r != e.value("revision", 1)) {
            bool found = false;
            for (const json& h : e.value("history", json::array()))
                if (h.value("revision", 1) == r) {
                    out = h;
                    found = true;
                }
            if (!found)
                throw std::invalid_argument("the experiment has no revision " + std::to_string(r));
        }
    }
    if (ctx.project && e.value("kind", std::string()) == "design")
        out["designChanged"] = e["design"].value("project", std::string()) == ctx.project->info.id &&
                               e["design"].value("fingerprint", std::string()) != designFingerprint(*ctx.project);
    return out;
}

R updateExperiment(const json& args, const LaboratoryContext& ctx, LaboratoryUpdate& upd)
{
    requireProject(ctx);
    const json experiments = experimentsOf(ctx, upd);
    const json e = requireExperiment(experiments, text(args, "id"));
    const json changes = args.value("changes", json::object());
    if (!changes.is_object() || changes.empty())
        throw std::invalid_argument("'changes' lists the fields to change");
    static const std::set<std::string> allowed = {"name",    "notes",   "status",  "fabricationDate", "processSettings", "conditions",
                                                  "job",     "material", "process", "device",          "calibration"};
    static const std::set<std::string> statuses = {"planned", "fabricated", "measured", "analyzed", "abandoned"};
    std::string what;
    for (const auto& [k, v] : changes.items()) {
        if (!allowed.count(k))
            throw std::invalid_argument("'" + k + "' cannot be changed (measurements, analyses, the design and the prediction are "
                                        "recorded, never edited)");
        if ((k == "processSettings" || k == "conditions" || k == "job") && !v.is_object())
            throw std::invalid_argument("'" + k + "' is an object");
        if (k == "status" && (!v.is_string() || !statuses.count(v.get<std::string>())))
            throw std::invalid_argument("'status' is planned, fabricated, measured, analyzed or abandoned");
        what += (what.empty() ? "" : ", ") + k;
    }
    json c = changes;
    if (c.contains("fabricationDate") && !c.contains("status") && e.value("status", std::string()) == "planned")
        c["status"] = "fabricated";
    const json next = revisedExperiment(e, c, text(args, "summary", "changed " + what));
    store(upd, experiments, next);
    return next;
}

R compare(const json& args, const LaboratoryContext& ctx, const LaboratoryUpdate& update)
{
    const json experiments = experimentsOf(ctx, update);
    const json a = requireExperiment(experiments, text(args, "a"));
    const json b = requireExperiment(experiments, text(args, "b"));
    return compareExperiments(a, b);
}

R report(const json& args, const LaboratoryContext& ctx, const LaboratoryUpdate& update)
{
    const json e = requireExperiment(experimentsOf(ctx, update), text(args, "id"));
    const std::string format = text(args, "format", "markdown");
    auto r = experimentReport(e, format);
    if (!r)
        return R::failure(r.message());
    json out = {{"format", format}, {"report", r.value()}};
    const std::string directory = text(args, "directory");
    if (!directory.empty()) {
        std::error_code ec;
        fs::create_directories(directory, ec);
        std::string stem;
        for (char c : e.value("name", std::string("experiment")))
            stem.push_back(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' ? c : '-');
        stem = stem.substr(0, 60) + "-r" + std::to_string(e.value("revision", 1));
        const fs::path doc = fs::path(directory) / (stem + (format == "html" ? ".html" : ".md"));
        const fs::path rec = fs::path(directory) / (stem + ".json");
        for (const auto& [path, content] : std::vector<std::pair<fs::path, std::string>>{{doc, r.value()}, {rec, e.dump(2)}}) {
            const fs::path tmp = path.string() + ".part";
            {
                std::ofstream o(tmp, std::ios::binary);
                o << content;
                if (!o)
                    return R::failure("cannot write " + tmp.string());
            }
            fs::rename(tmp, path, ec);
            if (ec)
                return R::failure("cannot write " + path.string() + ": " + ec.message());
        }
        out["files"] = {doc.string(), rec.string()};
    }
    return out;
}

R importMeasurementOp(const json& args, const LaboratoryContext& ctx, LaboratoryUpdate& update)
{
    requireProject(ctx);
    const json experiments = experimentsOf(ctx, update);
    const json e = requireExperiment(experiments, text(args, "experiment"));
    json a = args;
    std::string bytes;
    const std::string path = text(args, "path");
    if (!path.empty()) {
        bytes = readFile(path);
        if (!a.contains("fileName"))
            a["fileName"] = fs::path(path).filename().string();
    } else if (args.contains("data")) {
        bytes = base64Decode(text(args, "data"));
    } else {
        throw std::invalid_argument("'path' or 'data' (base64, with 'fileName') is required");
    }
    auto f = readMeasurementFile(e, bytes, a);
    if (!f)
        return R::failure(f.message());
    const bool photo = f.value().entry.value("kind", std::string()) == "photograph";
    json list = e.value(photo ? "photographs" : "measurements", json::array());
    list.push_back(f.value().entry);
    json changes = {{photo ? "photographs" : "measurements", list}};
    const std::string status = e.value("status", std::string());
    if (!photo && (status == "planned" || status == "fabricated"))
        changes["status"] = "measured";
    const json next = revisedExperiment(e, changes, "imported " + f.value().entry.value("originalName", std::string()));
    store(update, experiments, next);
    update.blobs[f.value().path] = f.value().bytes;
    return json{{"experiment", e.value("id", std::string())}, {"revision", next["revision"]}, {"measurement", f.value().entry}};
}

R analyze(const json& args, const LaboratoryContext& ctx, LaboratoryUpdate& update)
{
    requireProject(ctx);
    const json experiments = experimentsOf(ctx, update);
    const json e = requireExperiment(experiments, text(args, "experiment"));
    auto a = analyzeExperiment(e, args, lookup(ctx, update));
    if (!a)
        return R::failure(a.message());
    json out = {{"analysis", a.value().analysis}, {"measured", a.value().measured}};
    if (flag(args, "record", true)) {
        json analyses = e.value("analyses", json::array());
        analyses.push_back(a.value().analysis);
        json measured = e.value("measured", json::object());
        for (const auto& [k, v] : a.value().measured.items())
            measured[k] = v;
        json changes = {{"analyses", analyses}, {"measured", measured}};
        if (e.value("status", std::string()) != "abandoned")
            changes["status"] = "analyzed";
        const json next = revisedExperiment(e, changes, a.value().analysis.value("kind", std::string()) + " analysis " +
                                                            a.value().analysis.value("id", std::string()));
        store(update, experiments, next);
        for (const auto& [k, v] : a.value().blobs)
            update.blobs[k] = v;
        out["revision"] = next["revision"];
    }
    out["recorded"] = flag(args, "record", true);
    return out;
}

// The artifact as the library resolves the process and device, with what it is generated from.
fab::CalibrationArtifact artifactOf(const json& args, const LaboratoryContext& ctx, json& resolved, json& settings)
{
    const std::string id = text(args, "artifact");
    if (id.empty())
        throw std::invalid_argument("'artifact' (an id of calibration.artifacts) is required");
    json a = {{"values", false}};
    for (const char* k : {"process", "device", "material", "pitch", "wavelength"})
        if (args.contains(k))
            a[k] = args[k];
    FabricationUpdate ignored;
    auto r = fabricationOperation("calibration.artifacts", a, fabricationContext(ctx), ignored);
    if (!r || !*r)
        throw std::invalid_argument(r ? r->message() : std::string("the calibration artifacts are not available"));
    resolved = r->value().value("resolved", json::object());
    settings = {{"pitch", args.value("pitch", 0.0)}, {"wavelength", args.value("wavelength", 633e-9)}};
    for (const json& x : r->value().value("artifacts", json::array()))
        if (x.value("id", std::string()) == id) {
            fab::CalibrationArtifact c;
            c.id = id;
            c.label = x.value("label", std::string());
            c.measures = x.value("measures", std::string());
            c.description = x.value("description", std::string());
            c.steps = x.value("steps", std::vector<double>());
            c.stepUnit = x.value("stepUnit", std::string("m"));
            c.stepLabels = x.value("stepLabels", std::vector<std::string>());
            c.measure = x.value("measure", std::string());
            c.measuredUnit = x.value("measuredUnit", std::string("m"));
            return c;
        }
    throw std::invalid_argument("no calibration artifact '" + id + "' (calibration.artifacts lists them)");
}

json artifactJson(const fab::CalibrationArtifact& a)
{
    return {{"id", a.id},       {"label", a.label},           {"measures", a.measures},     {"description", a.description},
            {"steps", a.steps}, {"stepUnit", a.stepUnit},     {"stepLabels", a.stepLabels}, {"measure", a.measure},
            {"measuredUnit", a.measuredUnit}};
}

fab::CalibrationArtifact artifactFrom(const json& j)
{
    fab::CalibrationArtifact c;
    c.id = j.value("id", std::string());
    c.label = j.value("label", std::string());
    c.measures = j.value("measures", std::string());
    c.description = j.value("description", std::string());
    c.steps = j.value("steps", std::vector<double>());
    c.stepUnit = j.value("stepUnit", std::string("m"));
    c.stepLabels = j.value("stepLabels", std::vector<std::string>());
    c.measure = j.value("measure", std::string());
    c.measuredUnit = j.value("measuredUnit", std::string("m"));
    return c;
}

R calibrationRun(const json& args, const LaboratoryContext& ctx, LaboratoryUpdate& update)
{
    requireProject(ctx);
    json resolved, settings;
    const fab::CalibrationArtifact artifact = artifactOf(args, ctx, resolved, settings);
    if (!resolved.value("device", json()).is_string() || !resolved.value("material", json()).is_string())
        throw std::invalid_argument("a calibration run is of a device and a material: choose them (fabrication.select) or give 'device' "
                                    "and 'material'");
    const json experiments = experimentsOf(ctx, update);
    json r = {{"id", newExperimentId(experiments, "cal")},
              {"artifact", artifact.id},
              {"device", resolved["device"]},
              {"process", resolved.value("process", std::string())},
              {"material", resolved["material"]},
              {"job", text(args, "job")},
              {"date", text(args, "date", resonant::utcNowIso8601().substr(0, 10))},
              {"by", text(args, "by")},
              {"method", text(args, "method")},
              {"note", text(args, "note")},
              {"parameters", args.value("parameters", json::object())},
              {"artifactSettings", settings},
              {"steps", args.value("steps", json::array())},
              {"files", args.value("files", json::array())}};
    // The calibration in use when it was made.
    for (const json& c : ctx.project->calibrations)
        if (c.value("device", std::string()) == r["device"].get<std::string>() &&
            c.value("process", std::string()) == r["process"].get<std::string>() &&
            c.value("material", std::string()) == r["material"].get<std::string>()) {
            r["calibration"] = c.value("id", std::string());
            r["calibrationRevision"] = c.value("revision", 0);
        }
    auto run = fab::calibrationRunFromJson(r);
    if (!run)
        return R::failure(run.message());
    auto d = fab::analyzeDeviations(artifact, run.value());
    if (!d)
        return R::failure(d.message());
    const std::string now = resonant::utcNowIso8601();
    const json e = {{"id", run.value().id},
                    {"kind", "calibration"},
                    {"name", text(args, "name", artifact.label + " on " + run.value().device + ", " + run.value().material)},
                    {"createdUtc", now},
                    {"modifiedUtc", now},
                    {"revision", 1},
                    {"summary", "calibration run recorded"},
                    {"status", "analyzed"},
                    {"notes", run.value().note},
                    {"artifact", artifactJson(artifact)},
                    {"run", run.value().toJson()},
                    {"deviation", d.value().toJson()},
                    {"process", run.value().process},
                    {"device", {{"id", run.value().device}}},
                    {"material", run.value().material},
                    {"calibration", run.value().calibration.empty()
                                        ? json(nullptr)
                                        : json{{"id", run.value().calibration}, {"revision", run.value().calibrationRevision}}},
                    {"job", {{"id", run.value().job}}},
                    {"processSettings", run.value().parameters},
                    {"fabricationDate", run.value().date},
                    {"conditions", args.value("conditions", json::object())},
                    {"measurements", json::array()},
                    {"photographs", json::array()},
                    {"analyses", json::array()},
                    {"measured", json::object()},
                    {"history", json::array()}};
    json withMeasured = e;
    for (const fab::Measurement& m : d.value().measurements)
        withMeasured["measured"][m.quantity] = {{"value", m.value}, {"unit", m.quantity == "maxSlope" ? "rad" : "m"}, {"analysis", "deviation"}};
    store(update, experiments, withMeasured);
    return withMeasured;
}

R calibrationAnalyze(const json& args, const LaboratoryContext& ctx, LaboratoryUpdate& update)
{
    requireProject(ctx);
    const json experiments = experimentsOf(ctx, update);
    const json e = requireExperiment(experiments, text(args, "experiment"));
    if (e.value("kind", std::string()) != "calibration")
        throw std::invalid_argument("the experiment '" + e.value("id", std::string()) + "' is not a calibration run");
    json runJson = e.value("run", json::object());
    const bool revise = args.contains("steps");
    if (revise) {
        runJson["steps"] = args["steps"];
        if (args.contains("method"))
            runJson["method"] = text(args, "method");
    }
    auto run = fab::calibrationRunFromJson(runJson);
    if (!run)
        return R::failure(run.message());
    auto d = fab::analyzeDeviations(artifactFrom(e.value("artifact", json::object())), run.value());
    if (!d)
        return R::failure(d.message());
    if (!revise)
        return d.value().toJson();
    json measured = json::object();
    for (const fab::Measurement& m : d.value().measurements)
        measured[m.quantity] = {{"value", m.value}, {"unit", m.quantity == "maxSlope" ? "rad" : "m"}, {"analysis", "deviation"}};
    const json next = revisedExperiment(e, {{"run", run.value().toJson()}, {"deviation", d.value().toJson()}, {"measured", measured}},
                                        text(args, "note", "the run's measurements revised"));
    store(update, experiments, next);
    return next;
}

R calibrationApply(const json& args, const LaboratoryContext& ctx, LaboratoryUpdate& update)
{
    requireProject(ctx);
    const json experiments = experimentsOf(ctx, update);
    const json e = requireExperiment(experiments, text(args, "experiment"));
    if (e.value("kind", std::string()) != "calibration")
        throw std::invalid_argument("the experiment '" + e.value("id", std::string()) + "' is not a calibration run");
    const json deviation = e.value("deviation", json::object());
    const json measurements = deviation.value("measurements", json::array());
    if (measurements.empty())
        throw std::invalid_argument("the run supports no calibration value: nothing to apply (see its deviation statements)");
    const json run = e.value("run", json::object());
    const std::string device = run.value("device", std::string()), process = run.value("process", std::string()),
                      material = run.value("material", std::string());
    // The calibration of this device, process and material (the newest of the library), else a new one.
    std::string id = text(args, "id");
    const FabricationContext fctx = fabricationContext(ctx);
    if (id.empty()) {
        FabricationUpdate ignored;
        auto lib = fabricationOperation("fabrication.library", json::object(), fctx, ignored);
        if (lib && *lib)
            for (const json& c : lib->value().value("calibrations", json::array()))
                if (c.value("device", std::string()) == device && c.value("process", std::string()) == process &&
                    c.value("material", std::string()) == material)
                    id = c.value("id", std::string());
    }
    if (id.empty()) {
        for (char ch : device + "-" + material)
            id.push_back(std::isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '_' || ch == '.' ? ch : '-');
    }
    json record = {{"id", id},
                   {"name", text(args, "name", id)},
                   {"device", device},
                   {"process", process},
                   {"material", material},
                   {"measurements", measurements},
                   {"note", "from calibration run " + e.value("id", std::string()) + " (" + e.value("name", std::string()) + ")"},
                   {"scope", text(args, "scope", "project")}};
    FabricationUpdate fupd;
    auto r = fabricationOperation("calibration.record", record, fctx, fupd);
    if (!r || !*r)
        return R::failure(r ? r->message() : std::string("the calibration could not be recorded"));
    const json calibration = r->value().value("calibration", json::object());
    json applied = e.value("applied", json::array());
    applied.push_back({{"calibration", calibration.value("id", id)},
                       {"revision", calibration.value("revision", 0)},
                       {"scope", record["scope"]},
                       {"appliedUtc", resonant::utcNowIso8601()}});
    const json next = revisedExperiment(e, {{"applied", applied}}, "applied to calibration " + calibration.value("id", id) + " revision " +
                                                                       std::to_string(calibration.value("revision", 0)));
    store(update, experiments, next);
    if (fupd.changed)
        update.fabrication = fupd;
    json out = r->value();
    out["experiment"] = next;
    return out;
}

}  // namespace

const std::vector<OperationInfo>& laboratoryOperations()
{
    static const std::vector<OperationInfo> list = {
        {"experiment.create", "a physical experiment of the open design: the design as it is, its forward simulation's prediction "
                              "(figures, orders, predicted pictures) {name?, notes?, conditions?, processSettings?, fabricationDate?, job?, "
                              "predict?}",
         true},
        {"experiment.list", "the project's experiments (design and calibration runs) {kind?}", false},
        {"experiment.get", "one experiment with its measurements, analyses and history {id, revision?}", false},
        {"experiment.update", "a new revision with changed fields {id, changes: {name, notes, status, fabricationDate, processSettings, "
                              "conditions, job, material, process, device, calibration}, summary?}; nothing recorded is overwritten",
         true},
        {"experiment.compare", "two experiments side by side, field by field {a, b}", false},
        {"experiment.report", "the experiment's report, markdown or html {id, format?, directory?}", false},
        {"measurement.import", "a measurement file into an experiment {experiment, path | data + fileName, kind?: image | grid | "
                               "spectrum | photograph, provenance: measured | synthetic, pixelPitch?, channel?, decodeSrgb?, role?, z?, "
                               "conditions?, caption?, note?}",
         true},
        {"measurement.analyze", "an analysis of an experiment's measurements, compared with its prediction and recorded {experiment, "
                                "kind: image | orders | beam | focus | reconstruction | spectrum | scalar, measurement?, frames?, "
                                "settings?, record?}",
         true},
        {"calibration.run", "a calibration artifact made and measured: the run (actual parameters, steps measured) and its deviations "
                            "as a calibration experiment {artifact, process?, device?, material?, pitch?, wavelength?, parameters?, job?, "
                            "date?, by?, method?, note?, steps, files?, name?}",
         true},
        {"calibration.analyze", "a calibration run's deviations; with steps, revised {experiment, steps?, method?, note?}", true},
        {"calibration.apply", "a calibration run's measurements as the next revision of its device's calibration {experiment, id?, "
                              "name?, scope?: project | user}",
         true},
    };
    return list;
}

std::optional<Result<json>> laboratoryOperation(const std::string& op, const json& args, const LaboratoryContext& ctx,
                                                LaboratoryUpdate& update)
{
    static const std::set<std::string> names = [] {
        std::set<std::string> s;
        for (const OperationInfo& o : laboratoryOperations())
            s.insert(o.name);
        return s;
    }();
    if (!names.count(op))
        return std::nullopt;
    try {
        if (op == "experiment.create")
            return create(args, ctx, update);
        if (op == "experiment.list")
            return list(args, ctx, update);
        if (op == "experiment.get")
            return get(args, ctx, update);
        if (op == "experiment.update")
            return updateExperiment(args, ctx, update);
        if (op == "experiment.compare")
            return compare(args, ctx, update);
        if (op == "experiment.report")
            return report(args, ctx, update);
        if (op == "measurement.import")
            return importMeasurementOp(args, ctx, update);
        if (op == "measurement.analyze")
            return analyze(args, ctx, update);
        if (op == "calibration.run")
            return calibrationRun(args, ctx, update);
        if (op == "calibration.analyze")
            return calibrationAnalyze(args, ctx, update);
        if (op == "calibration.apply")
            return calibrationApply(args, ctx, update);
    } catch (const std::invalid_argument& e) {
        return R::failure(e.what());
    } catch (const nlohmann::json::exception& e) {
        return R::failure(std::string("an argument has the wrong type: ") + e.what());
    }
    return std::nullopt;
}

void applyLaboratoryUpdate(LumaProject& project, const LaboratoryUpdate& update)
{
    if (update.changed)
        project.experiments = update.experiments;
    for (const auto& [k, v] : update.blobs)
        project.blobs[k] = v;
    if (update.fabrication.changed) {
        project.fabricationEngineering = update.fabrication.section;
        project.calibrations = update.fabrication.calibrations;
    }
}

}  // namespace lumaforge
