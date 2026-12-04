// Field-programmable constitutive materials as a service (REQ-CHAT-20261128-160, RES-FPCM-032,
// ADR-000312): the workspace a project keeps, every evaluation and edit by name, and the long
// evaluations as jobs. Evaluations read the project and change nothing; every edit is an undoable
// change of the project, made by the same core functions - and the same envelope and fidelity checks -
// as the studio's. A job runs the same evaluation with cancellation and keeps its result in the session.
#include "services/Services.h"

#include "coupling/FpcmOperations.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "project/ProjectSerializer.h"
#include "simulation/Job.h"

#include <mutex>
#include <set>

namespace resonant::services {

using nlohmann::json;

namespace {

class FpcmJob final : public Job {
public:
    FpcmJob(std::string name, json request) : name_(std::move(name)), request_(std::move(request)) {}
    std::string name() const override { return name_; }
    JobEnd run(JobContext& context) override
    {
        auto r = coupling::evaluateFpcm(request_, nullptr, &context);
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
    json request_;
    mutable std::mutex mutex_;
    std::shared_ptr<const json> result_;
};

}  // namespace

Outcome<Mutation> FieldProgrammableMaterialService::change(const CallContext& c, const std::string& operation, const std::string& description,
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

Outcome<json> FieldProgrammableMaterialService::catalog(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::fpcmCatalog();
}

Outcome<json> FieldProgrammableMaterialService::workspace(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto w = fpcm::workspaceOf(s_.project());
    if (!w)
        return invalid(w.message(), "project");
    return w.value().toJson();
}

Outcome<json> FieldProgrammableMaterialService::evaluate(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto r = coupling::evaluateFpcm(request, &s_.project());
    if (!r)
        return invalid(r.message(), "request");
    return r.take();
}

Outcome<Mutation> FieldProgrammableMaterialService::edit(const CallContext& c, const json& request)
{
    const std::string op = request.value("operation", std::string());
    return change(c, "FieldProgrammableMaterialService.Edit", "Field-programmable materials: " + op, [request](Project& p) -> Outcome<bool> {
        auto w = fpcm::workspaceOf(p);
        if (!w)
            return invalid(w.message(), "project");
        auto edited = coupling::editFpcm(w.value(), request);
        if (!edited)
            return invalid(edited.message(), "edit");
        fpcm::storeWorkspace(p, edited.value());
        return true;
    });
}

Outcome<JobView> FieldProgrammableMaterialService::start(const CallContext& c, const json& request)
{
    auto a = s_.authorize(c, Permission::Execute);
    if (!a)
        return a.error();
    static const std::set<std::string> jobs{"simulate", "sweep", "compare", "wave", "sensitivity", "inverseDesign", "scene", "export", "lensStudy"};
    const std::string op = request.value("operation", std::string());
    if (!jobs.count(op))
        return invalid("'" + op + "' does not run as a job (simulate, sweep, compare, wave, sensitivity, inverseDesign, scene, export, lensStudy)", "operation");
    // The job works on a copy of the workspace as it is now: later edits do not change a running job.
    json body = request;
    if (!body.contains("workspace")) {
        auto w = fpcm::workspaceOf(s_.project());
        if (!w)
            return invalid(w.message(), "project");
        body["workspace"] = w.value().toJson();
    }
    const std::string name = "field-programmable materials: " + op;
    auto job = std::make_shared<FpcmJob>(name, body);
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

Outcome<json> FieldProgrammableMaterialService::result(const CallContext& c, const std::string& resultId)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    const ResultEntry* entry = s_.result(resultId);
    if (!entry || entry->kind != kResultKind || !entry->document)
        return notFound("there is no field-programmable materials result '" + resultId + "'", "result", resultId);
    json d = *entry->document;
    d["resultId"] = resultId;
    return d;
}

}  // namespace resonant::services
