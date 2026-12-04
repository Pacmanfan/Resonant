#include "coupling/MatterWorkflows.h"

#include "coupling/ArchitectureWorkspace.h"
#include "coupling/MatterMicrostructure.h"
#include "foundation/Log.h"
#include "matter/ArchitectureElements.h"
#include "matter/Manufacturability.h"
#include "project/Project.h"

namespace resonant::coupling {

using json = nlohmann::json;
using automation::ActionContext;

namespace {

Result<matter::Workspace> workspaceAndArchitecture(const Project& project, const json& p, std::string& id)
{
    using R = Result<matter::Workspace>;
    if (!p.contains("architecture") || !p["architecture"].is_string() || p["architecture"].get<std::string>().empty())
        return R::failure("name the architecture ('architecture': its id)");
    id = p["architecture"].get<std::string>();
    auto w = matter::workspaceOf(project);
    if (!w)
        return R::failure(w.message());
    if (!w.value().find(id))
        return R::failure("the project has no architecture '" + id + "'");
    return w;
}

// The guided review: the workspace of an architecture, its manufacturability, the cell of one of its
// features homogenized, and a report; every number read or computed, the checks failing the run with the
// reason where the architecture has an error or the cell is not resolved.
const char* kReviewWorkflow = R"json({
  "format": "resonant.workflow", "version": 1,
  "id": "matter.architecture-review", "workflowVersion": "1", "category": "matter",
  "name": "Architected matter: the guided review of an architecture",
  "description": "Walks one architecture through the guided workflow of the Architected Matter workspace: where each of the fourteen steps stands (read from the project), its manufacturability question by question, the effective conductivity of a feature's cell by periodic homogenization with its resolution, and a report. The checks fail the run where the architecture has a structural error or the cell's model does not resolve its phases.",
  "requires": [], "expectedSeconds": 20, "docs": ["concepts.architected-matter"],
  "parameters": [
    {"id": "architecture", "label": "Architecture", "type": "string", "default": "arch-multi", "unit": ""},
    {"id": "feature", "label": "Feature whose cell is homogenized", "type": "string", "default": "core-lattice", "unit": ""},
    {"id": "voxels", "label": "Voxels per cell edge", "type": "integer", "default": 40, "unit": ""},
    {"id": "voidConductivity", "label": "Conductivity of the pores", "type": "number", "default": 0.026, "unit": "W/(m K)"}
  ],
  "steps": [
    {"id": "guide", "action": "matter.workspace", "params": {"architecture": "${architecture}"}},
    {"id": "valid", "action": "workflow.check", "params": {"value": "${steps.guide.values.errors}", "max": 0,
        "message": "the architecture has structural errors: correct them in the Matter editor first"}, "dependsOn": ["guide"]},
    {"id": "manufacture", "action": "matter.manufacturability", "params": {"architecture": "${architecture}"}, "dependsOn": ["valid"]},
    {"id": "cell", "action": "matter.homogenize", "params": {"architecture": "${architecture}", "feature": "${feature}", "property": "thermal",
        "voxels": "${voxels}", "voidConductivity": "${voidConductivity}"}, "dependsOn": ["valid"]},
    {"id": "resolved", "action": "workflow.check", "params": {"value": "${steps.cell.values.reliable}", "min": 1,
        "message": "the cell's voxel model does not resolve every phase: raise the voxels"}, "dependsOn": ["cell"]},
    {"id": "report", "action": "report.html", "params": {"path": "architecture-review.html", "title": "Architected matter: guided review",
        "sections": [{"heading": "Where the fourteen steps stand", "data": "${steps.guide.values}"},
                     {"heading": "Manufacturability", "data": "${steps.manufacture.values}"},
                     {"heading": "The cell's effective conductivity", "data": "${steps.cell.values}"}]}, "dependsOn": ["resolved", "manufacture"]}
  ],
  "outputs": ["steps.guide.values.done", "steps.manufacture.values.feasible", "steps.cell.values.kxx"]
})json";

}  // namespace

void registerMatterActions(automation::ActionRegistry& registry)
{
    registry.add({"matter.workspace", "matter", "Where each step of the guided workflow of an architecture stands, read from the project (changes nothing)",
                  {{"architecture", "architecture id"}},
                  {"steps", "items", "next", "values"}},
                 [](ActionContext& c, const json& p) -> Result<json> {
                     std::string id;
                     auto w = workspaceAndArchitecture(c.project, p, id);
                     if (!w)
                         return Result<json>::failure(w.message());
                     json guide = architectureWorkspace(w.value(), c.project, id);
                     json values = {{"errors", guide.value("errors", 0)}};
                     int done = 0, open = 0, attention = 0;
                     for (const json& s : guide["steps"]) {
                         const std::string status = s.value("status", std::string());
                         done += status == "done" ? 1 : 0;
                         open += status == "open" ? 1 : 0;
                         attention += status == "attention" ? 1 : 0;
                         values["step_" + std::to_string(s.value("step", 0))] = status;
                     }
                     values["done"] = done;
                     values["open"] = open;
                     values["attention"] = attention;
                     values["next"] = guide["next"].is_object() ? guide["next"].value("step", 0) : 0;
                     guide["values"] = values;
                     return guide;
                 });
    registry.add({"matter.manufacturability", "matter", "The manufacturability report of an architecture, question by question (changes nothing)",
                  {{"architecture", "architecture id"}},
                  {"status", "findings", "values"}},
                 [](ActionContext& c, const json& p) -> Result<json> {
                     std::string id;
                     auto w = workspaceAndArchitecture(c.project, p, id);
                     if (!w)
                         return Result<json>::failure(w.message());
                     const matter::ManufacturabilityReport r = matter::manufacturabilityReport(*w.value().find(id));
                     int violated = 0, unassessed = 0;
                     for (const auto& f : r.findings) {
                         violated += f.status == "violated" ? 1 : 0;
                         unassessed += f.status == "not-assessed" ? 1 : 0;
                     }
                     json out = r.toJson();
                     out["values"] = {{"status", r.status}, {"feasible", r.status == "feasible" ? 1 : 0}, {"violated", violated}, {"notAssessed", unassessed}};
                     return out;
                 });
    registry.add({"matter.homogenize", "matter", "The effective property of a feature's or a region's cell by periodic homogenization (changes nothing)",
                  {{"architecture", "architecture id"}, {"feature", "feature id (or 'region')"}, {"region", "region id"},
                   {"property", "thermal or elastic"}, {"voxels", "voxels per cell edge"}, {"voidConductivity", "W/(m K) of the pores (thermal)"}},
                  {"tensor", "values"}},
                 [](ActionContext& c, const json& p) -> Result<json> {
                     std::string id;
                     auto w = workspaceAndArchitecture(c.project, p, id);
                     if (!w)
                         return Result<json>::failure(w.message());
                     json options = json::object();
                     for (const char* key : {"feature", "region", "property", "voxels", "voidConductivity", "requiredVoxels"})
                         if (p.contains(key))
                             options[key] = p[key];
                     auto r = homogenizeMicrostructure(*w.value().find(id), c.project, options);
                     if (!r)
                         return Result<json>::failure(r.message());
                     json out = r.value();
                     json values = {{"reliable", out.value("reliable", false) ? 1 : 0}};
                     if (out.value("property", std::string()) == "thermal" && out["tensor"].is_array()) {
                         values["kxx"] = out["tensor"][0][0];
                         values["kyy"] = out["tensor"][1][1];
                         values["kzz"] = out["tensor"][2][2];
                     }
                     out["values"] = values;
                     return out;
                 });
    registry.add({"matter.revise", "matter", "Save a new revision derived from an architecture (the source is never overwritten; one undoable change)",
                  {{"architecture", "the source architecture id"}, {"architectureDocument", "the changed architecture (default: the source unchanged)"},
                   {"newId", "the new architecture's id"}, {"reason", "calibrated, optimized, derived, as-built"}, {"basis", "what it rests on"},
                   {"evidence", "datasets, validations, runs"}, {"date", "UTC date"}},
                  {"architecture", "revision", "record"}},
                 [](ActionContext& c, const json& p) -> Result<json> {
                     using R = Result<json>;
                     std::string id;
                     auto w = workspaceAndArchitecture(c.project, p, id);
                     if (!w)
                         return R::failure(w.message());
                     const matter::Architecture& source = *w.value().find(id);
                     matter::Architecture changed = source;
                     if (p.contains("architectureDocument")) {
                         auto parsed = matter::Architecture::fromJson(p["architectureDocument"]);
                         if (!parsed)
                             return R::failure(parsed.message());
                         changed = parsed.value();
                     }
                     matter::RevisionRequest request;
                     request.newId = p.value("newId", std::string());
                     request.name = p.value("name", std::string());
                     request.reason = p.value("reason", std::string());
                     request.basis = p.value("basis", std::string());
                     request.evidence = p.value("evidence", std::vector<std::string>{});
                     request.date = p.value("date", std::string());
                     request.note = p.value("note", std::string());
                     if (w.value().find(request.newId))
                         return R::failure("the project has an architecture '" + request.newId + "' already");
                     auto derived = matter::deriveRevision(source, changed, request);
                     if (!derived)
                         return R::failure(derived.message());
                     // The same rules as MatterService.DeriveArchitectureRevision: a revision with a structural error is refused.
                     for (const auto& issue : matter::validate(derived.value(), &c.project))
                         if (issue.severity == "error")
                             return R::failure("the revision is not valid: " + issue.message);
                     matter::Workspace ws = w.value();
                     ws.architectures.push_back(derived.value());
                     matter::storeWorkspace(c.project, ws);
                     const json record = derived.value().history.empty() ? json(nullptr) : matter::revisionRecordJson(derived.value().history.back());
                     return json{{"architecture", request.newId}, {"revision", matter::revision(derived.value())}, {"record", record}};
                 });
}

void registerMatterWorkflows(automation::WorkflowLibrary& library)
{
    auto w = automation::workflowFromJson(json::parse(kReviewWorkflow));
    if (!w) {
        logError("automation", "the architecture review workflow is invalid: " + w.message());
        return;
    }
    library.add(w.take(), "built-in");
}

}  // namespace resonant::coupling
