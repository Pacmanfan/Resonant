// Physical information processing as a service (REQ-CHAT-20261128-143, RES-PHC-006, ADR-000259):
// the catalog and the validation of a design. Nothing here computes a physical response or
// changes the project.
#include "services/Services.h"

#include <filesystem>
#include <fstream>
#include <optional>

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "compute/Compute.h"
#include "coupling/ComputingExperiment.h"
#include "coupling/ComputingRequests.h"
#include "coupling/ComputingStudio.h"
#include "coupling/ComputingViews.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "project/ProjectSerializer.h"
#include "simulation/Job.h"

#include <mutex>

namespace resonant::services {

using nlohmann::json;

Outcome<json> PhysicalComputingService::describe(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    json catalog = computing::catalogJson();
    catalog["example"] = computing::exampleDesignJson();
    catalog["requests"] = coupling::computingRequestCatalog()["requests"];
    return catalog;
}

Outcome<json> PhysicalComputingService::validate(const CallContext& c, const json& document)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto read = computing::designFromJson(document);
    if (!read)
        return invalid(read.message(), "design");
    const computing::PhysicalComputingDesign& design = read.value();
    json issues = json::array();
    for (const auto& i : computing::validateDesign(design))
        issues.push_back({{"path", i.path}, {"message", i.message}});
    // The material configuration against the project's field-programmable materials (RES-PHC-055).
    json stale = json::array(), warnings = json::array();
    if (computing::hasMaterialConfiguration(design)) {
        auto materials = fpcm::workspaceOf(s_.project());
        if (!materials) {
            issues.push_back({{"path", "devices"}, {"message", "the project's field-programmable materials cannot be read: " + materials.message()}});
        } else {
            const auto report = computing::checkMaterialReferences(design, materials.value());
            for (const auto& i : report.issues)
                issues.push_back({{"path", i.path}, {"message", i.message}});
            for (const auto& i : report.stale)
                stale.push_back({{"path", i.path}, {"message", i.message}});
            for (const auto& i : report.warnings)
                warnings.push_back({{"path", i.path}, {"message", i.message}});
        }
    }
    json out = {{"valid", issues.empty()}, {"issues", issues}, {"stale", stale}, {"warnings", warnings}};
    if (!issues.empty()) {
        out["design"] = computing::toJson(design);
        return out;
    }
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return invalid(normalized.message(), "design");
    const computing::PhysicalComputingDesign& n = normalized.value();
    json devices = json::object(), configurations = json::object(), realizable = json::object();
    for (const auto& d : n.devices)
        devices[d.identity.id] = computing::contentKey(d);
    for (const auto& cfg : n.configurations)
        configurations[cfg.identity.id] = computing::configurationKey(n, cfg);
    for (const auto& op : n.task.operations) {
        json list = json::array();
        for (const auto& r : computing::realizability(n, op.id))
            list.push_back({{"device", r.device}, {"possible", r.possible}, {"reasons", r.reasons}});
        realizable[op.id] = list;
    }
    out["design"] = computing::toJson(n);
    out["keys"] = {{"design", computing::contentKey(n)}, {"devices", devices}, {"configurations", configurations}};
    out["layers"] = computing::layerMap(n);
    out["realizability"] = realizable;
    return out;
}

namespace {

json workspaceOf(const Project& p)
{
    json w = p.extensions.value(PhysicalComputingService::kExtension, json::object());
    if (!w.is_object() || w.empty())
        w = {{"format", "resonant.physical-computing-workspace"}, {"version", 1}, {"designs", json::array()}};
    if (!w.contains("designs") || !w["designs"].is_array())
        w["designs"] = json::array();
    return w;
}

class ComputingJob final : public Job {
public:
    ComputingJob(std::string name, computing::PhysicalComputingDesign design, json request, std::optional<json> recorded = std::nullopt,
                 std::optional<fpcm::Workspace> materials = std::nullopt)
        : name_(std::move(name)), design_(std::move(design)), request_(std::move(request)), recorded_(std::move(recorded)), materials_(std::move(materials))
    {
    }
    std::string name() const override { return name_; }
    JobEnd run(JobContext& context) override
    {
        // A recorded run is not computed again; a programmed design runs with the materials copied when the job started.
        auto r = recorded_ ? Result<json>(*recorded_)
                           : coupling::runComputingRequest(design_, request_, &context, materials_ ? &*materials_ : nullptr);
        if (context.cancelRequested())
            return JobEnd::cancelled();
        if (!r)
            return JobEnd::failed(r.message());
        std::lock_guard lock(mutex_);
        result_ = std::make_shared<const json>(r.take());
        return JobEnd::completed();
    }
    std::shared_ptr<const json> result() const
    {
        std::lock_guard lock(mutex_);
        return result_;
    }

private:
    std::string name_;
    computing::PhysicalComputingDesign design_;
    json request_;
    std::optional<json> recorded_;
    std::optional<fpcm::Workspace> materials_;
    mutable std::mutex mutex_;
    std::shared_ptr<const json> result_;
};

// The project's field-programmable materials when a design has a material configuration
// (REQ-CHAT-20261128-170, RES-PHC-073): its requests run with them; none otherwise.
Result<std::optional<fpcm::Workspace>> materialsFor(const Project& project, const computing::PhysicalComputingDesign& design)
{
    using R = Result<std::optional<fpcm::Workspace>>;
    if (!computing::hasMaterialConfiguration(design))
        return std::optional<fpcm::Workspace>();
    auto w = fpcm::workspaceOf(project);
    if (!w)
        return R::failure("the project's field-programmable materials cannot be read: " + w.message());
    return std::optional<fpcm::Workspace>(w.take());
}

}  // namespace

Outcome<Mutation> PhysicalComputingService::change(const CallContext& c, const std::string& operation, const std::string& description,
                                                   const std::function<Outcome<bool>(Project&)>& apply)
{
    if (auto a = s_.authorize(c, Permission::Modify); !a)
        return a.error();
    auto copy = deserializeProject(serializeProject(s_.project()));
    if (!copy)
        return ServiceError::make(ErrorCode::Internal, "the project could not be copied: " + copy.message());
    Project& changed = *copy.value().project;
    auto ok = apply(changed);
    if (!ok)
        return ok.error();
    return s_.applyCopy(c, operation, changed, description);
}

Outcome<json> PhysicalComputingService::designs(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return workspaceOf(s_.project())["designs"];
}

Outcome<Mutation> PhysicalComputingService::setDesign(const CallContext& c, const json& document)
{
    auto read = computing::designFromJson(document);
    if (!read)
        return invalid(read.message(), "design");
    if (const auto issues = computing::validateDesign(read.value()); !issues.empty())
        return invalid("the design is not valid: " + issues.front().path + ": " + issues.front().message, "design");
    if (computing::hasMaterialConfiguration(read.value())) {
        auto materials = fpcm::workspaceOf(s_.project());
        if (!materials)
            return invalid("the project's field-programmable materials cannot be read: " + materials.message(), "design");
        const auto report = computing::checkMaterialReferences(read.value(), materials.value());
        if (!report.ok())
            return invalid("the design's material configuration is not valid: " + report.issues.front().path + ": " + report.issues.front().message, "design");
    }
    const std::string id = read.value().identity.id;
    const json stored = computing::toJson(read.value());
    return change(c, "PhysicalComputingService.SetPhysicalComputingDesign", "Set physical computing design " + id, [stored, id](Project& p) -> Outcome<bool> {
        json w = workspaceOf(p);
        bool replaced = false;
        for (json& d : w["designs"])
            if (d.value("id", std::string()) == id) {
                d = stored;
                replaced = true;
            }
        if (!replaced)
            w["designs"].push_back(stored);
        p.extensions[kExtension] = w;
        return true;
    });
}

Outcome<Mutation> PhysicalComputingService::deleteDesign(const CallContext& c, const std::string& id)
{
    return change(c, "PhysicalComputingService.DeletePhysicalComputingDesign", "Delete physical computing design " + id, [id](Project& p) -> Outcome<bool> {
        json w = workspaceOf(p);
        json kept = json::array();
        for (const json& d : w["designs"])
            if (d.value("id", std::string()) != id)
                kept.push_back(d);
        if (kept.size() == w["designs"].size())
            return notFound("there is no physical computing design '" + id + "'", "design", id);
        w["designs"] = kept;
        p.extensions[kExtension] = w;
        return true;
    });
}

Result<computing::PhysicalComputingDesign> PhysicalComputingService::designOf(const json& request) const
{
    using R = Result<computing::PhysicalComputingDesign>;
    if (!request.is_object())
        return R::failure("a request is an object");
    if (request.contains("design"))
        return computing::designFromJson(request["design"]);
    const std::string id = request.value("designId", std::string());
    const json workspace = workspaceOf(s_.project());  // named: a member of a temporary would dangle
    for (const json& d : workspace["designs"])
        if (d.value("id", std::string()) == id)
            return computing::designFromJson(d);
    return R::failure(id.empty() ? "a request names its design (design or designId)" : "there is no stored physical computing design '" + id + "'");
}

// A full-wave request may name a recorded run of the same design and configuration ("recorded":
// a path relative to the project's folder): it is used, and says so, when this machine has no
// usable CUDA device or the request asks for it ("useRecorded"); otherwise the run is computed
// (REQ-CHAT-20261128-152, RES-PHC-050).
static Result<std::optional<json>> recordedFullWave(Session& s, const computing::PhysicalComputingDesign& design, json& body)
{
    using R = Result<std::optional<json>>;
    if (body.value("kind", std::string()) != "full-wave" || !body.contains("recorded"))
        return std::optional<json>();
    const std::string path = body["recorded"].is_string() ? body["recorded"].get<std::string>() : std::string();
    const bool asked = body.value("useRecorded", false);
    body.erase("recorded");
    body.erase("useRecorded");
    const auto caps = compute::detectCompute();
    if (!asked && caps.cudaBuilt && !caps.cudaDevices.empty())
        return std::optional<json>();
    const std::string project = s.host().filePath();
    if (path.empty() || project.empty())
        return R::failure("the recorded run needs a path and a saved project to find it from");
    const std::filesystem::path file = std::filesystem::path(project).parent_path() / path;
    std::ifstream in(file);
    if (!in)
        return R::failure("the recorded run '" + path + "' cannot be read");
    json rec;
    try {
        in >> rec;
    } catch (const json::exception& e) {
        return R::failure("the recorded run '" + path + "' is not JSON: " + e.what());
    }
    if (rec.value("format", std::string()) != coupling::kComputingResultFormat || rec.value("kind", std::string()) != "full-wave")
        return R::failure("'" + path + "' is not a recorded full-wave result");
    if (rec.value("designKey", std::string()) != computing::contentKey(design))
        return R::failure("the recorded run '" + path + "' is of another revision of the design: compute it again");
    if (rec["request"].value("configuration", std::string()) != body.value("configuration", std::string()))
        return R::failure("the recorded run '" + path + "' is of the configuration '" + rec["request"].value("configuration", std::string()) + "'");
    json& result = rec["result"];
    result["computedIn"] = "a recorded run (computed " + result.value("created", std::string()) + " on " + result["grid"].value("backend", std::string()) +
                           (asked ? "; the request asked for it)" : "; this machine has no usable CUDA device)");
    result["recordedFrom"] = path;
    rec["request"] = body;
    return std::optional<json>(rec);
}

Outcome<json> PhysicalComputingService::run(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto d = designOf(request);
    if (!d)
        return invalid(d.message(), "request");
    json body = request;
    body.erase("design");
    auto recorded = recordedFullWave(s_, d.value(), body);
    if (!recorded)
        return invalid(recorded.message(), "recorded");
    if (recorded.value())
        return *recorded.value();
    auto materials = materialsFor(s_.project(), d.value());
    if (!materials)
        return invalid(materials.message(), "request");
    auto r = coupling::runComputingRequest(d.value(), body, nullptr, materials.value() ? &*materials.value() : nullptr);
    if (!r)
        return invalid(r.message(), "request");
    return r.take();
}

Outcome<JobView> PhysicalComputingService::start(const CallContext& c, const json& request)
{
    auto a = s_.authorize(c, Permission::Execute);
    if (!a)
        return a.error();
    auto d = designOf(request);
    if (!d)
        return invalid(d.message(), "request");
    json body = request;
    body.erase("design");
    auto recorded = recordedFullWave(s_, d.value(), body);
    if (!recorded)
        return invalid(recorded.message(), "recorded");
    auto materials = materialsFor(s_.project(), d.value());
    if (!materials)
        return invalid(materials.message(), "request");
    const std::string name = "physical computing: " + body.value("kind", std::string("request"));
    auto job = std::make_shared<ComputingJob>(name, d.take(), body, recorded.value(), materials.take());
    const Id jobId = s_.host().jobs().submit(job);
    const std::uint64_t revision = s_.projectRevision();
    JobRecord record;
    record.jobId = jobId.str();
    record.type = kResultKind;
    record.sessionId = a.value().sessionId;
    record.onFinished = [job, revision, name](Session& session, const JobInfo& info) {
        const auto doc = job->result();
        if (!doc)
            return;
        json finished = *doc;
        finished["jobId"] = info.id.str();
        finished["projectRevision"] = revision;
        ResultEntry entry;
        entry.kind = kResultKind;
        entry.name = name;
        entry.jobId = info.id.str();
        entry.projectRevision = revision;
        entry.document = std::make_shared<const json>(std::move(finished));
        const std::string resultId = session.addResult(std::move(entry));
        if (const JobRecord* r = session.jobRecord(info.id.str()))
            const_cast<JobRecord*>(r)->resultIds.push_back(resultId);
    };
    s_.trackJob(std::move(record));
    if (const auto info = s_.host().jobs().info(jobId))
        return s_.services().jobs.view(*info);
    JobView v;
    v.id = jobId.str();
    return v;
}

Outcome<json> PhysicalComputingService::result(const CallContext& c, const std::string& resultId)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    const ResultEntry* entry = s_.result(resultId);
    if (!entry || entry->kind != kResultKind || !entry->document)
        return notFound("there is no physical computing result '" + resultId + "'", "result", resultId);
    json d = *entry->document;
    d["resultId"] = resultId;
    return d;
}

Outcome<json> PhysicalComputingService::views(const CallContext& c, const json& result)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    if (!result.is_object() || result.value("format", std::string()) != coupling::kComputingResultFormat || !result.contains("result"))
        return invalid("views are built from a result of RunPhysicalComputing (format resonant.physical-computing-result)", "result");
    try {
        const auto v = coupling::computingViews(result["result"]);
        return json{{"views", coupling::toJson(v)}, {"pipeline", coupling::computingPipeline(result["result"], v)}};
    } catch (const std::exception& e) {
        return invalid(std::string("the result is not complete: ") + e.what(), "result");
    }
}

Outcome<LabChange> PhysicalComputingService::acquire(const CallContext& c, const json& spec)
{
    if (auto a = s_.authorize(c, Permission::Modify); !a)
        return a.error();
    auto design = designOf(spec);
    if (!design)
        return ServiceError::make(ErrorCode::InvalidArgument, design.message());
    static const std::set<std::string> known = {"design", "designId", "configuration", "excitation", "readout", "sampleRate", "duration", "settle",
                                                "method", "truth", "seed", "fileName", "study", "role"};
    for (const auto& [k, ignored] : spec.items())
        if (!known.count(k))
            return ServiceError::make(ErrorCode::InvalidArgument, "'" + k + "' is not a field of an acquisition");
    coupling::AcquisitionSpec a;
    a.configuration = spec.value("configuration", std::string());
    a.excitation = spec.value("excitation", std::string());
    a.readout = spec.value("readout", std::string());
    a.sampleRateHz = spec.value("sampleRate", 0.0);
    a.duration = spec.value("duration", 0.0);
    a.settle = spec.value("settle", 0.0);
    a.method = spec.value("method", std::string("periodic"));
    a.seed = spec.value("seed", 1);
    a.fileName = spec.value("fileName", std::string("synthetic-acquisition.csv"));
    try {
        a.truth = spec.value("truth", std::map<std::string, double>());
    } catch (const json::exception&) {
        return ServiceError::make(ErrorCode::InvalidArgument, "the truth is {\"<element>.<parameter>\": value in SI}");
    }
    // A programmed design is acquired through the project's materials (REQ-CHAT-20261128-172).
    auto materials = materialsFor(s_.project(), design.value());
    if (!materials)
        return ServiceError::make(ErrorCode::InvalidArgument, materials.message());
    auto acquired = coupling::syntheticAcquisition(design.value(), a, nullptr, materials.value() ? &*materials.value() : nullptr);
    if (!acquired)
        return ServiceError::make(ErrorCode::InvalidArgument, acquired.message());
    json import = {{"content", acquired.value().csv}, {"fileName", a.fileName}, {"provenance", "synthetic"}, {"role", spec.value("role", std::string("raw"))}};
    if (spec.contains("study"))
        import["study"] = spec["study"];
    auto imported = s_.services().laboratory.importDataset(c, import);
    if (!imported)
        return imported.error();
    LabChange out = imported.take();
    out.result = {{"acquisition", acquired.value().record}, {"import", out.result}};
    return out;
}

// --- the Physical Computing Studio's automation (REQ-CHAT-20261128-170, RES-PHC-076) ----------------

Outcome<ComputingChange> PhysicalComputingService::edit(const CallContext& c, const std::string& designId, const json& editSpec)
{
    if (auto a = s_.authorize(c, Permission::Modify); !a)
        return a.error();
    const json workspace = workspaceOf(s_.project());  // named: a member of a temporary would dangle
    json stored;
    for (const json& d : workspace["designs"])
        if (d.value("id", std::string()) == designId)
            stored = d;
    if (stored.is_null())
        return notFound("there is no stored physical computing design '" + designId + "'", "design", designId);
    std::optional<fpcm::Workspace> materials;
    if (auto w = fpcm::workspaceOf(s_.project()); w)
        materials = w.take();
    auto edited = coupling::editComputingDesign(stored, editSpec, materials ? &*materials : nullptr);
    if (!edited)
        return invalid(edited.message(), "edit");
    const json next = edited.value()["design"];
    const std::string what = editSpec.value("op", std::string()) + " " +
                             (editSpec.contains("section") ? editSpec.value("section", std::string()) : editSpec.value("configuration", std::string()));
    auto m = change(c, "PhysicalComputingService.EditPhysicalComputingDesign", "Edit physical computing design " + designId + ": " + what,
                    [next, designId](Project& p) -> Outcome<bool> {
                        json w = workspaceOf(p);
                        for (json& d : w["designs"])
                            if (d.value("id", std::string()) == designId)
                                d = next;
                        p.extensions[kExtension] = w;
                        return true;
                    });
    if (!m)
        return m.error();
    ComputingChange out;
    out.mutation = m.take();
    out.result = edited.take();
    return out;
}

Outcome<std::string> PhysicalComputingService::exportResult(const CallContext& c, const json& spec)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    json result = spec.value("result", json());
    if (spec.contains("resultId")) {
        const ResultEntry* entry = s_.result(spec.value("resultId", std::string()));
        if (!entry || entry->kind != kResultKind || !entry->document)
            return notFound("there is no physical computing result '" + spec.value("resultId", std::string()) + "'", "result", spec.value("resultId", std::string()));
        result = *entry->document;
    }
    // The design it was computed on, for its revisions, material revisions and calibration profiles.
    std::optional<computing::PhysicalComputingDesign> design;
    if (result.is_object() && result.contains("request")) {
        const json request = result["request"];
        if (auto d = designOf(spec.contains("design") || spec.contains("designId") ? spec : request); d && computing::contentKey(d.value()) == result.value("designKey", std::string()))
            design = d.take();
    }
    auto text = coupling::exportComputingResult(result, spec.value("format", std::string("json")), design ? &*design : nullptr);
    if (!text)
        return invalid(text.message(), "result");
    return text.take();
}

Outcome<ComputingChange> PhysicalComputingService::createExperiment(const CallContext& c, const json& spec)
{
    if (auto a = s_.authorize(c, Permission::Modify); !a)
        return a.error();
    if (!spec.is_object() || !spec.contains("designId"))
        return invalid("an experiment names a design kept in the project (designId): the laboratory links what the project holds", "designId");
    auto design = designOf(spec);
    if (!design)
        return invalid(design.message(), "designId");
    auto planned = coupling::computingExperimentStudy(design.value(), spec);
    if (!planned)
        return invalid(planned.message(), "experiment");
    auto set = s_.services().laboratory.setStudy(c, planned.value()["study"]);
    if (!set)
        return set.error();
    ComputingChange out;
    out.mutation = set.take();
    out.result = planned.take();
    return out;
}

}  // namespace resonant::services
