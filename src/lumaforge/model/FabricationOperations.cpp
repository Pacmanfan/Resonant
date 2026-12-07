#include "FabricationOperations.h"

#include "FabricationEngineering.h"
#include "compute/ThreadPool.h"
#include "foundation/Time.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <thread>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
namespace fab = resonant::fabrication;
namespace fs = std::filesystem;

namespace {

using R = Result<json>;

std::unique_ptr<resonant::compute::ThreadPool> makePool()
{
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    return std::make_unique<resonant::compute::ThreadPool>(static_cast<int>(cores > 2 ? cores - 1 : cores));
}

bool flag(const json& args, const char* key, bool fallback = false)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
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

std::string today()
{
    return resonant::utcNowIso8601().substr(0, 10);
}

DiffractiveDesign designArgument(const json& args, const FabricationContext& ctx)
{
    json given = args.value("design", json());
    if (given.is_null()) {
        if (!ctx.projectDesign.is_object() || ctx.projectDesign.empty())
            throw std::invalid_argument("'design' is required (no diffractive project is open)");
        given = ctx.projectDesign;
    }
    auto d = diffractiveDesignFromJson(given);
    if (!d)
        throw std::invalid_argument("design: " + d.message());
    return d.value();
}

FabricationSelection selectionOf(const FabricationContext& ctx)
{
    auto s = fabricationSelectionFromJson(ctx.section.value("selection", json()));
    return s ? s.value() : FabricationSelection{};
}

FabricationLibrary libraryOf(const FabricationContext& ctx)
{
    return FabricationLibrary::assemble(ctx.userDirectory, ctx.section, ctx.calibrations);
}

// The process, device and material of a call: its arguments, else the project's selection (the
// process then the design's); a profile given inline joins the library for the call.
ResolvedProcess resolved(const json& args, const FabricationContext& ctx, FabricationLibrary& library, const DiffractiveDesign* design)
{
    const FabricationSelection sel = selectionOf(ctx);
    std::string process = text(args, "process");
    if (args.contains("profile") && !args["profile"].is_null()) {
        auto p = fab::processProfileFromJson(args["profile"]);
        if (!p)
            throw std::invalid_argument("profile: " + p.message());
        if (p.value().id.empty())
            throw std::invalid_argument("profile: a process profile needs an id");
        bool replaced = false;
        for (fab::ProcessProfile& x : library.processes)
            if (x.id == p.value().id) {
                x = p.value();
                replaced = true;
            }
        if (!replaced)
            library.processes.push_back(p.value());
        library.origins["process:" + p.value().id] = "call";
        process = p.value().id;
    }
    if (process.empty())
        process = sel.process;
    if (process.empty() && design)
        process = design->process;
    if (process.empty())
        throw std::invalid_argument("'process' (an id of fabrication.library) or 'profile' is required (none is selected)");
    const std::string device = args.contains("device") ? text(args, "device") : sel.device;
    const std::string material = args.contains("material") ? text(args, "material") : sel.material;
    auto r = resolveProcess(library, process, device, material);
    if (!r)
        throw std::invalid_argument(r.message());
    return r.take();
}

const fab::ReplicationChain& chainArgument(const json& args, const FabricationContext& ctx, FabricationLibrary& library)
{
    if (args.contains("chainProfile") && !args["chainProfile"].is_null()) {
        auto c = fab::replicationChainFromJson(args["chainProfile"]);
        if (!c)
            throw std::invalid_argument("chainProfile: " + c.message());
        library.chains.push_back(c.value());
        return library.chains.back();
    }
    std::string id = text(args, "chain");
    if (id.empty())
        id = selectionOf(ctx).chain;
    if (id.empty())
        throw std::invalid_argument("'chain' (an id of replication.chains) or 'chainProfile' is required");
    for (const fab::ReplicationChain& c : library.chains)
        if (c.id == id)
            return c;
    throw std::invalid_argument("no replication chain '" + id + "'");
}

json resolvedSummary(const ResolvedProcess& r)
{
    json j = {{"process", r.profile.id},
              {"processName", r.profile.name},
              {"device", r.device ? json(r.device->id) : json(nullptr)},
              {"material", r.material ? json(r.material->id) : json(nullptr)},
              {"calibrationStatus", r.profile.calibrationStatus},
              {"statements", r.statements}};
    return j;
}

R library(const FabricationContext& ctx)
{
    json out = libraryOf(ctx).toJson();
    out["userDirectory"] = ctx.userDirectory.string();
    return out;
}

R processes(const FabricationContext& ctx)
{
    const FabricationLibrary l = libraryOf(ctx);
    json list = json::array();
    for (const fab::ProcessProfile& p : l.processes) {
        json j = p.toJson();
        j["origin"] = l.origin("process", p.id);
        list.push_back(j);
    }
    return json{{"processes", list},
                {"note", "The built-in profiles are generic family templates: nominal orders of magnitude for each family, nothing "
                         "demonstrated. A machine's values come from its device profile and its calibration (fabrication.resolve)."}};
}

R save(const json& args, const FabricationContext& ctx, FabricationUpdate& update)
{
    const std::string kind = text(args, "kind");
    if (std::find(fabricationProfileKinds().begin(), fabricationProfileKinds().end(), kind) == fabricationProfileKinds().end())
        throw std::invalid_argument("'kind' is device, process, material, chain or calibration");
    if (!args.contains("profile") || !args["profile"].is_object())
        throw std::invalid_argument("'profile' (the profile's JSON) is required");
    const std::string scope = args.contains("scope") ? text(args, "scope") : "project";
    if (scope == "user") {
        auto file = saveUserProfile(ctx.userDirectory, kind, args["profile"]);
        if (!file)
            return R::failure(file.message());
        return json{{"scope", "user"}, {"file", file.value().string()}};
    }
    if (scope != "project")
        throw std::invalid_argument("'scope' is project or user");
    if (!ctx.hasProject)
        throw std::invalid_argument("no project is open (save to the user's library with scope: user)");
    update.section = ctx.section;
    update.calibrations = ctx.calibrations;
    auto saved = saveProjectProfile(update.section, update.calibrations, kind, args["profile"], libraryOf(ctx), text(args, "change"), today());
    if (!saved)
        return R::failure(saved.message());
    update.changed = true;
    return json{{"scope", "project"}, {"profile", saved.value()}};
}

R selection(const FabricationContext& ctx)
{
    return json{{"selection", selectionOf(ctx).toJson()}};
}

R select(const json& args, const FabricationContext& ctx, FabricationUpdate& update)
{
    if (!ctx.hasProject)
        throw std::invalid_argument("no project is open");
    FabricationSelection s = selectionOf(ctx);
    const FabricationLibrary l = libraryOf(ctx);
    auto exists = [](const auto& list, const std::string& id) {
        for (const auto& x : list)
            if (x.id == id)
                return true;
        return false;
    };
    if (args.contains("process")) {
        s.process = text(args, "process");
        if (!s.process.empty() && !exists(l.processes, s.process))
            throw std::invalid_argument("no process profile '" + s.process + "'");
    }
    if (args.contains("device")) {
        s.device = text(args, "device");
        if (!s.device.empty() && !exists(l.devices, s.device))
            throw std::invalid_argument("no device profile '" + s.device + "'");
    }
    if (args.contains("material")) {
        s.material = text(args, "material");
        if (!s.material.empty() && !exists(l.materials, s.material))
            throw std::invalid_argument("no material profile '" + s.material + "'");
    }
    if (args.contains("chain")) {
        s.chain = text(args, "chain");
        if (!s.chain.empty() && !exists(l.chains, s.chain))
            throw std::invalid_argument("no replication chain '" + s.chain + "'");
    }
    if (args.contains("job")) {
        if (auto js = fab::jobSettingsFromJson(args["job"]); !js)
            throw std::invalid_argument("job: " + js.message());
        s.job = args["job"].is_null() ? json::object() : args["job"];
    }
    if (!s.device.empty() && !s.process.empty()) {
        for (const fab::DeviceProfile& d : l.devices)
            if (d.id == s.device && !d.process.empty() && d.process != s.process)
                throw std::invalid_argument("the device '" + s.device + "' runs the process '" + d.process + "', not '" + s.process + "'");
    }
    update.section = ctx.section;
    update.calibrations = ctx.calibrations;
    update.section["selection"] = s.toJson();
    update.changed = true;
    return json{{"selection", s.toJson()}};
}

R resolve(const json& args, const FabricationContext& ctx)
{
    FabricationLibrary l = libraryOf(ctx);
    const ResolvedProcess r = resolved(args, ctx, l, nullptr);
    return r.toJson();
}

double roughness(const json& args)
{
    const auto it = args.find("roughness");
    if (it == args.end() || it->is_null())
        return 0.0;
    if (!it->is_number() || it->get<double>() < 0.0)
        throw std::invalid_argument("'roughness' is the roughness the optics tolerates, Ra in metres");
    return it->get<double>();
}

R feasibility(const json& args, const FabricationContext& ctx)
{
    const DiffractiveDesign d = designArgument(args, ctx);
    FabricationLibrary l = libraryOf(ctx);
    const ResolvedProcess r = resolved(args, ctx, l, &d);
    const auto pool = makePool();
    FabricationRoute route;
    route.needs = needsOf(r, roughness(args));
    auto a = assessFabrication(d, r.profile, l.processes, flag(args, "preview"), pool.get(), route);
    if (!a)
        return R::failure(a.message());
    json out = a.value().toJson(flag(args, "values"));
    out["resolved"] = resolvedSummary(r);
    return out;
}

R optimize(const json& args, const FabricationContext& ctx)
{
    const DiffractiveDesign d = designArgument(args, ctx);
    FabricationLibrary l = libraryOf(ctx);
    const ResolvedProcess r = resolved(args, ctx, l, &d);
    const auto pool = makePool();
    auto o = optimizeForProcess(d, r, l.processes, flag(args, "preview"), pool.get());
    if (!o)
        return R::failure(o.message());
    json out = o.value().toJson();
    out["resolved"] = resolvedSummary(r);
    return out;
}

R chains(const FabricationContext& ctx)
{
    const FabricationLibrary l = libraryOf(ctx);
    json list = json::array();
    for (const fab::ReplicationChain& c : l.chains) {
        json j = c.toJson();
        j["origin"] = l.origin("chain", c.id);
        list.push_back(j);
    }
    return json{{"chains", list}};
}

R replication(const json& args, const FabricationContext& ctx)
{
    const DiffractiveDesign d = designArgument(args, ctx);
    FabricationLibrary l = libraryOf(ctx);
    const ResolvedProcess r = resolved(args, ctx, l, &d);
    const fab::ReplicationChain chain = chainArgument(args, ctx, l);
    const auto pool = makePool();
    auto a = assessReplication(d, r, chain, l.processes, flag(args, "precompensate", true), flag(args, "preview"), pool.get());
    if (!a)
        return R::failure(a.message());
    json out = a.value().toJson(flag(args, "values"));
    out["resolved"] = resolvedSummary(r);
    return out;
}

Result<PreparedJob> jobOf(const json& args, const FabricationContext& ctx)
{
    FabricationLibrary l = libraryOf(ctx);
    json settings = args.contains("settings") ? args["settings"] : selectionOf(ctx).job;
    const std::string artifactId = text(args, "artifact");
    if (!artifactId.empty()) {
        const ResolvedProcess r = resolved(args, ctx, l, nullptr);
        for (const fab::CalibrationArtifact& a :
             fab::calibrationArtifacts(r.profile, r.device ? &*r.device : nullptr, args.value("pitch", 0.0), args.value("wavelength", 633e-9)))
            if (a.id == artifactId)
                return prepareArtifactJob(a, r, settings);
        throw std::invalid_argument("no calibration artifact '" + artifactId + "' (calibration.artifacts lists them)");
    }
    const DiffractiveDesign d = designArgument(args, ctx);
    const ResolvedProcess r = resolved(args, ctx, l, &d);
    return prepareDesignJob(d, r, settings);
}

R prepare(const json& args, const FabricationContext& ctx)
{
    auto job = jobOf(args, ctx);
    if (!job)
        return R::failure(job.message());
    return job.value().toJson(flag(args, "hatch"), flag(args, "values"));
}

R exportJobFiles(const json& args, const FabricationContext& ctx)
{
    const std::string directory = text(args, "directory");
    if (directory.empty())
        throw std::invalid_argument("'directory' is required");
    auto job = jobOf(args, ctx);
    if (!job)
        return R::failure(job.message());
    std::string stem = text(args, "stem");
    if (stem.empty())
        stem = "lumaforge-job";
    auto files = fab::exportJob(job.value().job, job.value().relief, directory, stem);
    if (!files)
        return R::failure(files.message());
    json list = json::array();
    for (const fs::path& f : files.value())
        list.push_back(f.string());
    json out = job.value().toJson(false);
    out["directory"] = directory;
    out["files"] = list;
    out["executed"] = false;
    return out;
}

R artifacts(const json& args, const FabricationContext& ctx)
{
    FabricationLibrary l = libraryOf(ctx);
    const ResolvedProcess r = resolved(args, ctx, l, nullptr);
    json list = json::array();
    for (const fab::CalibrationArtifact& a : fab::calibrationArtifacts(r.profile, r.device ? &*r.device : nullptr, args.value("pitch", 0.0),
                                                                      args.value("wavelength", 633e-9)))
        list.push_back(a.toJson(flag(args, "values")));
    return json{{"artifacts", list},
                {"resolved", resolvedSummary(r)},
                {"quantities", fab::measuredQuantities()},
                {"note", "Make an artifact (jobs.prepare {artifact}), measure it, and record the run (calibration.run: the actual "
                         "parameters and each step's measured value); its deviations give the values calibration.apply adds as the "
                         "calibration's next revision. Values measured elsewhere go in directly (calibration.record). Only measured "
                         "values become demonstrated."}};
}

R record(const json& args, const FabricationContext& ctx, FabricationUpdate& update)
{
    const std::string scope = args.contains("scope") ? text(args, "scope") : "project";
    const FabricationLibrary l = libraryOf(ctx);
    auto c = recordCalibration(l, args, today());
    if (!c)
        return R::failure(c.message());
    if (scope == "user") {
        auto file = saveUserProfile(ctx.userDirectory, "calibration", c.value().toJson());
        if (!file)
            return R::failure(file.message());
        return json{{"scope", "user"}, {"file", file.value().string()}, {"calibration", c.value().toJson()}};
    }
    if (scope != "project")
        throw std::invalid_argument("'scope' is project or user");
    if (!ctx.hasProject)
        throw std::invalid_argument("no project is open (record into the user's library with scope: user)");
    update.section = ctx.section;
    update.calibrations = ctx.calibrations;
    auto saved = saveProjectProfile(update.section, update.calibrations, "calibration", c.value().toJson(), l, {}, today());
    if (!saved)
        return R::failure(saved.message());
    update.changed = true;
    return json{{"scope", "project"}, {"calibration", saved.value()}};
}

}  // namespace

const std::vector<OperationInfo>& fabricationOperations()
{
    static const std::vector<OperationInfo> list = {
        {"fabrication.library", "every device, process, material, replication chain and calibration profile with its origin (builtin, "
                                "user, project) and the user's library folder",
         false},
        {"fabrication.processes", "the fabrication process profiles (the generic family templates and the user's and project's own) "
                                  "with every limit's basis",
         false},
        {"fabrication.save", "keep a profile in the project or the user's library {kind: device | process | material | chain | "
                             "calibration, profile, scope?: project | user, change?}; a device replacing another becomes its next "
                             "version",
         true},
        {"fabrication.selection", "the project's fabrication choice: process, device, material, replication chain, job settings", false},
        {"fabrication.select", "change the project's fabrication choice {process?, device?, material?, chain?, job?}", true},
        {"fabrication.resolve", "the process as the device runs it (the device's own limits, unknown where it states none) with its "
                                "calibration applied on the material {process?, device?, material?}",
         false},
        {"fabrication.feasibility", "a design's relief assessed against the resolved process: the checks, the three resolutions, the "
                                    "classification, alternatives, and the as-made relief simulated against the ideal {design?, process? "
                                    "| profile?, device?, material?, roughness?, preview?, values?}",
         false},
        {"fabrication.optimize", "fabrication-aware design: the design's variants (fewer levels, a larger period) each simulated as "
                                 "designed and as made beside the original {design?, process?, device?, material?, preview?}",
         false},
        {"replication.chains", "the replication chains (masters, molds and casts) with their materials' shrinkage, rounding and "
                               "resolution",
         false},
        {"replication.assess", "the copy of the master the process makes, through a replication chain: its stages, warnings with "
                               "locations, and the copy simulated against the ideal {design?, process?, device?, material?, chain? | "
                               "chainProfile?, precompensate?, preview?, values?}",
         false},
        {"jobs.prepare", "the design's relief (or a calibration artifact) as a job for the device: layers, passes, hatch, time, and the "
                         "preflight {design? | artifact?, process?, device?, material?, settings?, hatch?}; never executed",
         false},
        {"jobs.export", "write a prepared job (JSON, SVG hatch, PNG layers, height map, mesh) {..., directory, stem?}; never executed",
         false},
        {"calibration.artifacts", "the calibration test structures for the process and device, with what to measure on each step "
                                  "{process?, device?, pitch?, wavelength? (the zone plate's), values?}",
         false},
        {"calibration.record", "measurements as the next revision of a calibration {id, device?, process?, material?, measurements: "
                               "[{quantity, value, artifact?, method?}], note?, scope?: project | user}",
         true},
    };
    return list;
}

std::optional<Result<json>> fabricationOperation(const std::string& op, const json& args, const FabricationContext& ctx,
                                                 FabricationUpdate& update)
{
    try {
        if (op == "fabrication.library")
            return library(ctx);
        if (op == "fabrication.processes")
            return processes(ctx);
        if (op == "fabrication.save")
            return save(args, ctx, update);
        if (op == "fabrication.selection")
            return selection(ctx);
        if (op == "fabrication.select")
            return select(args, ctx, update);
        if (op == "fabrication.resolve")
            return resolve(args, ctx);
        if (op == "fabrication.feasibility")
            return feasibility(args, ctx);
        if (op == "fabrication.optimize")
            return optimize(args, ctx);
        if (op == "replication.chains")
            return chains(ctx);
        if (op == "replication.assess")
            return replication(args, ctx);
        if (op == "jobs.prepare")
            return prepare(args, ctx);
        if (op == "jobs.export")
            return exportJobFiles(args, ctx);
        if (op == "calibration.artifacts")
            return artifacts(args, ctx);
        if (op == "calibration.record")
            return record(args, ctx, update);
    } catch (const std::invalid_argument& e) {
        return R::failure(e.what());
    }
    return std::nullopt;
}

}  // namespace lumaforge
