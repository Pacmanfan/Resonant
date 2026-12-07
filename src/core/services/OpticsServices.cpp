// The optical engine as a service (REQ-CHAT-20261206-006, RES-COPT-031, ADR-000336): the scenes and
// designs a project keeps, the catalog, every operation of the engine by name through the one funnel
// (coupling/OpticsOperations.h), long operations as jobs with progress and cancellation, their results
// kept by the session, and their export. The automation API, the Python client, the MCP tools, the
// Optical Engineering workspace and Demo Studio all call these operations; there is no other path to
// the engine above the core.
#include "services/Services.h"

#include "coupling/OpticsOperations.h"
#include "coupling/OpticsVisualization.h"
#include "project/ProjectSerializer.h"
#include "simulation/Job.h"

#include <filesystem>
#include <map>
#include <mutex>
#include <set>

namespace resonant::services {

using nlohmann::json;
using coupling::OpticsDocument;
using coupling::OpticsRunObjects;

namespace {

class OpticsJob final : public Job {
public:
    OpticsJob(std::string name, json request, coupling::OpticsInputs inputs)
        : name_(std::move(name)), request_(std::move(request)), inputs_(std::move(inputs))
    {
    }
    std::string name() const override { return name_; }
    JobEnd run(JobContext& context) override
    {
        auto r = coupling::runOptics(request_, inputs_, &context);
        if (context.cancelRequested())
            return JobEnd::cancelled();
        if (!r)
            return JobEnd::failed(r.message());
        std::lock_guard lock(mutex_);
        run_ = std::make_shared<coupling::OpticsRun>(r.take());
        return JobEnd::completed();
    }
    std::shared_ptr<const coupling::OpticsRun> run() const
    {
        std::lock_guard lock(mutex_);
        return run_;
    }

private:
    std::string name_;
    json request_;
    coupling::OpticsInputs inputs_;
    mutable std::mutex mutex_;
    std::shared_ptr<const coupling::OpticsRun> run_;
};

const json& workspaceOf(const Project& p)
{
    static const json empty = json::object();
    auto it = p.extensions.find(OpticsService::kExtension);
    return (it != p.extensions.end() && it->is_object()) ? *it : empty;
}

json scenesOf(const Project& p)
{
    const json& w = workspaceOf(p);
    return w.contains("scenes") && w["scenes"].is_object() ? w["scenes"] : json::object();
}

void storeScenes(Project& p, const json& scenes)
{
    json w = workspaceOf(p);
    w["format"] = "resonant.optics-workspace";
    w["version"] = 1;
    w["scenes"] = scenes;
    p.extensions[OpticsService::kExtension] = w;
}

// A stored document and where its relative files are found.
Result<OpticsDocument> storedOf(const json& scenes, const std::string& name)
{
    if (!scenes.contains(name) || !scenes[name].is_object() || !scenes[name].contains("document"))
        return Result<OpticsDocument>::failure("the project keeps no optics scene '" + name + "'");
    OpticsDocument d;
    d.document = scenes[name]["document"];
    d.baseDirectory = scenes[name].value("baseDirectory", std::string());
    // A scene kept from an example finds the example's files (its pictures, its drawings) where this installation
    // keeps the examples: a project kept on another machine, or a bundled example project, names another folder or
    // none (REQ-CHAT-20261206-007).
    if (const std::string origin = scenes[name].value("origin", std::string());
        origin.rfind("example:", 0) == 0 && (d.baseDirectory.empty() || !std::filesystem::is_directory(d.baseDirectory)))
        d.baseDirectory = coupling::opticsExamplesDirectory();
    d.origin = "scene:" + name;
    auto kind = coupling::opticsDocumentKind(d.document);
    if (!kind)
        return Result<OpticsDocument>::failure(kind.message());
    d.kind = kind.value();
    return d;
}

bool namesFile(const json& request)
{
    if (request.contains("file"))
        return true;
    return false;
}

}  // namespace

coupling::OpticsInputs OpticsService::inputs(const json& request)
{
    coupling::OpticsInputs in;
    // Everything a run reads is taken now, on the owner thread: the project's materials and documents
    // (a job works on the project as it was when it started; later edits do not change it) and the
    // earlier results the request names ("result", "results", "target"). The materials live as long
    // as the lambdas that hold them.
    auto materials = std::make_shared<MaterialLibrary>(s_.project().materials);
    in.materials = materials.get();
    const json scenes = scenesOf(s_.project());
    in.storedDocument = [scenes, materials](const std::string& name) { return storedOf(scenes, name); };
    std::vector<std::string> ids;
    if (request.is_object()) {
        for (const char* k : {"result", "target"})
            if (request.contains(k) && request[k].is_string())
                ids.push_back(request[k].get<std::string>());
        if (request.contains("results") && request["results"].is_array())
            for (const json& r : request["results"])
                if (r.is_string())
                    ids.push_back(r.get<std::string>());
    }
    auto previous = std::make_shared<std::map<std::string, coupling::OpticsPrevious>>();
    for (const std::string& id : ids) {
        const ResultEntry* e = s_.result(id);
        if (!e || e->kind != kResultKind || !e->document)
            continue;
        (*previous)[id] = coupling::OpticsPrevious{*e->document, kept(id)};
    }
    in.previous = [previous](const std::string& id) -> std::optional<coupling::OpticsPrevious> {
        auto it = previous->find(id);
        if (it == previous->end())
            return std::nullopt;
        return it->second;
    };
    return in;
}

std::shared_ptr<const OpticsRunObjects> OpticsService::kept(const std::string& resultId) const
{
    std::lock_guard lock(mutex_);
    for (const auto& [id, objects] : kept_)
        if (id == resultId)
            return objects;
    for (const auto& [scene, design] : sceneDesigns_)
        if (design.first == resultId)
            return design.second;
    return nullptr;
}

void OpticsService::keep(const std::string& resultId, std::shared_ptr<const OpticsRunObjects> objects, const std::string& scene)
{
    if (!objects)
        return;
    std::lock_guard lock(mutex_);
    if (!scene.empty())
        sceneDesigns_[scene] = {resultId, objects};
    kept_.emplace_back(resultId, std::move(objects));
    while (kept_.size() > kKeptRuns)
        kept_.pop_front();
}

std::string OpticsService::addRun(const coupling::OpticsRun& run, const std::string& name, const std::string& jobId,
                                  std::uint64_t revision)
{
    json document = run.document;
    document["projectRevision"] = revision;
    if (!jobId.empty())
        document["jobId"] = jobId;
    ResultEntry entry;
    entry.kind = kResultKind;
    entry.name = name;
    entry.jobId = jobId;
    entry.projectRevision = revision;
    entry.document = std::make_shared<const json>(std::move(document));
    const std::string id = s_.addResult(std::move(entry));
    // A design of a kept scene ("input": {"origin": "scene:<name>"}) stays in full as that scene's latest design.
    std::string scene;
    if (run.document.value("operation", std::string()) == "design" && run.document.contains("input") && run.document["input"].is_object())
        if (const std::string origin = run.document["input"].value("origin", std::string()); origin.rfind("scene:", 0) == 0)
            scene = origin.substr(6);
    keep(id, run.objects, scene);
    return id;
}

Outcome<Mutation> OpticsService::change(const CallContext& c, const std::string& operation, const std::string& description,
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

Outcome<json> OpticsService::catalog(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::opticsCatalog(&s_.project().materials);
}

Outcome<json> OpticsService::scenes(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    json list = json::array();
    const json all = scenesOf(s_.project());  // items() of a temporary would outlive it
    for (const auto& [name, entry] : all.items()) {
        const json doc = entry.value("document", json::object());
        auto kind = coupling::opticsDocumentKind(doc);
        list.push_back({{"name", name},
                        {"kind", kind ? kind.value() : std::string("unknown")},
                        {"title", doc.value("name", std::string())},
                        {"origin", entry.value("origin", std::string())}});
    }
    return json{{"scenes", list}};
}

Outcome<json> OpticsService::scene(const CallContext& c, const std::string& name)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    const json scenes = scenesOf(s_.project());
    auto d = storedOf(scenes, name);
    if (!d)
        return notFound(d.message(), "optics scene", name);
    return json{{"name", name},
                {"kind", d.value().kind},
                {"document", d.value().document},
                {"baseDirectory", d.value().baseDirectory},
                {"origin", scenes[name].value("origin", std::string())}};
}

Outcome<Mutation> OpticsService::setScene(const CallContext& c, const std::string& name, const json& source)
{
    if (name.empty())
        return invalid("a scene's name may not be empty", "name");
    if (namesFile(source))
        if (auto a = s_.authorize(c, Permission::Files); !a)
            return a.error();
    // The document as given (inline, an example, another stored scene or a file), validated by the
    // engine before it is kept.
    auto d = coupling::resolveOpticsDocument(source, inputs(source));
    if (!d)
        return invalid(d.message(), "document");
    if (auto v = coupling::validateOpticsDocument(d.value(), &s_.project().materials); !v)
        return invalid(v.message(), "document");
    OpticsDocument doc = d.take();
    // An inline document kept under a name the project already keeps is that scene edited (the workspace's design
    // parameters are applied this way, as one step): the scene keeps its origin, so that its original can be restored.
    if (const json kept = scenesOf(s_.project()); doc.origin == "document" && kept.contains(name))
        doc.origin = kept[name].value("origin", doc.origin);
    return change(c, "OpticsService.SetOpticsScene", "Optics: keep '" + name + "'", [name, doc](Project& p) -> Outcome<bool> {
        json scenes = scenesOf(p);
        scenes[name] = {{"document", doc.document}, {"baseDirectory", doc.baseDirectory}, {"origin", doc.origin}};
        storeScenes(p, scenes);
        return true;
    });
}

Outcome<Mutation> OpticsService::setScenePart(const CallContext& c, const std::string& name, const std::string& part, const json& value)
{
    static const std::set<std::string> fixed{"format", "version"};
    if (part.empty() || fixed.count(part))
        return invalid("part '" + part + "': a member of the document other than format and version (source, element, target, "
                       "distribution, targets, selected, settings, media, ambient, sources, elements, volumes, probes, parts, "
                       "conditions, chromatic, ...)",
                       "part");
    const json scenes = scenesOf(s_.project());
    auto d = storedOf(scenes, name);
    if (!d)
        return notFound(d.message(), "optics scene", name);
    OpticsDocument doc = d.take();
    if (value.is_null())
        doc.document.erase(part);
    else
        doc.document[part] = value;
    auto kind = coupling::opticsDocumentKind(doc.document);
    if (!kind)
        return invalid(kind.message(), "value");
    doc.kind = kind.value();
    if (auto v = coupling::validateOpticsDocument(doc, &s_.project().materials); !v)
        return invalid(v.message(), "value");
    const std::string origin = scenes[name].value("origin", std::string());
    return change(c, "OpticsService.SetOpticsScenePart", "Optics: set " + part + " of '" + name + "'",
                  [name, doc, origin](Project& p) -> Outcome<bool> {
                      json all = scenesOf(p);
                      all[name] = {{"document", doc.document}, {"baseDirectory", doc.baseDirectory}, {"origin", origin}};
                      storeScenes(p, all);
                      return true;
                  });
}

Outcome<Mutation> OpticsService::deleteScene(const CallContext& c, const std::string& name)
{
    if (!scenesOf(s_.project()).contains(name))
        return notFound("the project keeps no optics scene '" + name + "'", "optics scene", name);
    return change(c, "OpticsService.DeleteOpticsScene", "Optics: delete '" + name + "'", [name](Project& p) -> Outcome<bool> {
        json all = scenesOf(p);
        all.erase(name);
        storeScenes(p, all);
        return true;
    });
}

Outcome<json> OpticsService::evaluate(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    if (namesFile(request))
        if (auto a = s_.authorize(c, Permission::Files); !a)
            return a.error();
    auto r = coupling::runOptics(request, inputs(request));
    if (!r)
        return invalid(r.message(), "request");
    const std::string op = request.value("operation", std::string());
    if (op == "validate")
        return r.value().document;
    const std::string id = addRun(r.value(), "optics: " + op, {}, s_.projectRevision());
    json out = coupling::selectOpticsResult(r.value().document, request.value("include", json()));
    out["resultId"] = id;
    return out;
}

Outcome<JobView> OpticsService::start(const CallContext& c, const json& request)
{
    auto a = s_.authorize(c, Permission::Execute);
    if (!a)
        return a.error();
    if (namesFile(request))
        if (auto f = s_.authorize(c, Permission::Files); !f)
            return f.error();
    static const std::set<std::string> jobs{"forward", "design", "analysis", "sensitivity", "compare"};
    const std::string op = request.value("operation", std::string());
    if (!jobs.count(op))
        return invalid("'" + op + "' does not run as a job (forward, design, analysis, sensitivity, compare)", "operation");
    const std::string name = "optics: " + op;
    auto job = std::make_shared<OpticsJob>(name, request, inputs(request));
    const Id jobId = s_.host().jobs().submit(job);
    const std::uint64_t revision = s_.projectRevision();
    JobRecord record;
    record.jobId = jobId.str();
    record.type = kResultKind;
    record.sessionId = a.value().sessionId;
    record.onFinished = [job, revision, name](Session& session, const JobInfo& info) {
        const auto run = job->run();
        if (!run)
            return;
        const std::string resultId = session.services().optics.addRun(*run, name, info.id.str(), revision);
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

Outcome<json> OpticsService::result(const CallContext& c, const std::string& resultId, const json& include)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    const ResultEntry* entry = s_.result(resultId);
    if (!entry || entry->kind != kResultKind || !entry->document)
        return notFound("there is no optics result '" + resultId + "'", "result", resultId);
    json d = coupling::selectOpticsResult(*entry->document, include);
    d["resultId"] = resultId;
    d["kept"] = kept(resultId) != nullptr;
    return d;
}

Outcome<json> OpticsService::exportResult(const CallContext& c, const std::string& resultId, const std::string& folder,
                                          const std::vector<std::string>& formats)
{
    if (auto a = s_.authorize(c, Permission::Files); !a)
        return a.error();
    const ResultEntry* entry = s_.result(resultId);
    if (!entry || entry->kind != kResultKind || !entry->document)
        return notFound("there is no optics result '" + resultId + "'", "result", resultId);
    const auto objects = kept(resultId);
    auto files = coupling::exportOptics(*entry->document, objects.get(), folder, formats);
    if (!files)
        return invalid(files.message(), "folder");
    return json{{"folder", folder}, {"files", files.value()}, {"engineOutputs", objects != nullptr}};
}

Outcome<std::shared_ptr<const coupling::OpticsView>> OpticsService::view(const CallContext& c, const std::string& resultId,
                                                                         const std::string& which, const json& options)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    const ResultEntry* entry = s_.result(resultId);
    if (!entry || entry->kind != kResultKind || !entry->document)
        return notFound("there is no optics result '" + resultId + "'", "result", resultId);
    const auto objects = kept(resultId);
    if (!objects)
        return invalid("the result '" + resultId + "' is no longer kept in full (the session keeps the latest " + std::to_string(kKeptRuns) +
                           " runs and each kept scene's latest design): run it again to see it",
                       "result_id");
    const MaterialLibrary materials = s_.project().materials;
    auto v = coupling::opticsView(*objects, which, options, &materials, "optics/" + resultId);
    if (!v)
        return invalid(v.message(), "view");
    return std::shared_ptr<const coupling::OpticsView>(std::make_shared<coupling::OpticsView>(v.take()));
}

Outcome<json> OpticsService::viewJson(const CallContext& c, const std::string& resultId, const std::string& which, const json& options,
                                      bool datasets)
{
    auto v = view(c, resultId, which, options);
    if (!v)
        return v.error();
    return coupling::opticsViewJson(*v.value(), datasets);
}

}  // namespace resonant::services
