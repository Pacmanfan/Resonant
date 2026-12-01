// Physical information processing as a service (REQ-CHAT-20261128-143, RES-PHC-006, ADR-000259):
// the catalog and the validation of a design. Nothing here computes a physical response or
// changes the project.
#include "services/Services.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingExperiment.h"
#include "coupling/ComputingRequests.h"
#include "coupling/ComputingViews.h"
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
    json out = {{"valid", issues.empty()}, {"issues", issues}};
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
    ComputingJob(std::string name, computing::PhysicalComputingDesign design, json request)
        : name_(std::move(name)), design_(std::move(design)), request_(std::move(request))
    {
    }
    std::string name() const override { return name_; }
    JobEnd run(JobContext& context) override
    {
        auto r = coupling::runComputingRequest(design_, request_, &context);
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
    mutable std::mutex mutex_;
    std::shared_ptr<const json> result_;
};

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

Outcome<json> PhysicalComputingService::run(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto d = designOf(request);
    if (!d)
        return invalid(d.message(), "request");
    json body = request;
    body.erase("design");
    auto r = coupling::runComputingRequest(d.value(), body, nullptr);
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
    const std::string name = "physical computing: " + body.value("kind", std::string("request"));
    auto job = std::make_shared<ComputingJob>(name, d.take(), body);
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
    auto acquired = coupling::syntheticAcquisition(design.value(), a, nullptr);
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

}  // namespace resonant::services
