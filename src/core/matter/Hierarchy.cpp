#include "matter/Hierarchy.h"

#include "laboratory/Sha256.h"
#include "multiscale/Representation.h"
#include "project/Project.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

namespace resonant::matter {

using nlohmann::json;

namespace {

bool contains(const std::vector<std::string>& v, const std::string& s)
{
    return std::find(v.begin(), v.end(), s) != v.end();
}

// The level a multiscale scale corresponds to.
std::string levelOfScale(multiscale::Scale scale)
{
    switch (scale) {
    case multiscale::Scale::Electronic:
    case multiscale::Scale::Atomistic:
    case multiscale::Scale::Molecular:
        return "constituent";
    case multiscale::Scale::Microstructure:
        return "microstructure";
    case multiscale::Scale::Effective:
    case multiscale::Scale::Continuum:
        return "";  // an effective or continuum description has no level of its own: it stands for the one it replaces
    }
    return "";
}

}  // namespace

const std::vector<std::string>& hierarchyLevels()
{
    static const std::vector<std::string> levels{"constituent", "microstructure", "unit-cell", "mesostructure", "component", "assembly"};
    return levels;
}

int levelRank(const std::string& level)
{
    const auto& levels = hierarchyLevels();
    const auto it = std::find(levels.begin(), levels.end(), level);
    return it == levels.end() ? -1 : static_cast<int>(it - levels.begin());
}

const std::vector<std::string>& referenceKinds()
{
    static const std::vector<std::string> kinds{"architecture", "representation", "unit-cell", "material", "geometry"};
    return kinds;
}

const std::vector<std::string>& constructionKinds()
{
    static const std::vector<std::string> kinds{"imported", "procedural", "parametric", "unit-cell-assembly", "boolean", "spatial-assignment"};
    return kinds;
}

json referenceJson(const Reference& r)
{
    return {{"id", r.id},           {"kind", r.kind},         {"target", r.target},   {"revision", r.revision},     {"level", r.level},
            {"regions", r.regions}, {"role", r.role},         {"construction", r.construction}, {"placement", r.placement},
            {"parameters", r.parameters}, {"source", r.source}, {"sourceRevision", r.sourceRevision}, {"note", r.note}};
}

Result<Reference> referenceFrom(const json& j)
{
    if (!j.is_object())
        return Result<Reference>::failure("a reference is an object");
    Reference r;
    r.id = j.value("id", std::string());
    r.kind = j.value("kind", std::string());
    r.target = j.value("target", std::string());
    r.revision = j.value("revision", std::string());
    r.level = j.value("level", std::string());
    const json regions = j.value("regions", json::array());
    for (const json& e : regions)
        if (e.is_string())
            r.regions.push_back(e.get<std::string>());
    r.role = j.value("role", std::string());
    r.construction = j.value("construction", std::string());
    r.placement = j.contains("placement") && j["placement"].is_object() ? j["placement"] : json::object();
    r.parameters = j.contains("parameters") && j["parameters"].is_object() ? j["parameters"] : json::object();
    r.source = j.value("source", std::string());
    r.sourceRevision = j.value("sourceRevision", std::string());
    r.note = j.value("note", std::string());
    return r;
}

std::string geometryRevision(const Project& project, const std::string& objectId)
{
    const SceneObject* object = project.scene.find(Id(objectId));
    if (!object || !object->state.geometry)
        return {};
    json content{{"kind", object->state.geometry->kindId()}};
    json parameters = json::object();
    for (const auto& [key, value] : object->state.geometry->parameters())
        parameters[key] = value;
    content["parameters"] = parameters;
    return laboratory::sha256Hex(content.dump()).substr(0, 16);
}

ResolvedReference resolveReference(const Reference& r, const Workspace& workspace, const Project* project)
{
    ResolvedReference out;
    if (r.kind == "architecture") {
        if (const Architecture* target = workspace.find(r.target)) {
            out.found = true;
            out.level = target->level;
            out.revision = revision(*target);
            out.title = target->name;
        }
    } else if (r.kind == "material") {
        out.level = "constituent";
        if (!project) {
            out.verified = false;
        } else if (const Material* material = project->materials.find(Id(r.target))) {
            out.found = true;
            out.revision = multiscale::materialContentKey(*material);
            out.title = material->name();
        }
    } else if (r.kind == "representation") {
        if (!project) {
            out.verified = false;
        } else if (auto model = multiscale::modelOf(*project); model) {
            const multiscale::MultiscaleModel& m = model.value();
            if (const multiscale::Representation* representation = m.find(r.target)) {
                out.found = true;
                out.level = levelOfScale(representation->scale);
                out.revision = representation->revision();
                out.title = representation->name;
                out.note = std::string(multiscale::toString(representation->scale)) + " scale, " + representation->kind;
            }
        }
    } else if (r.kind == "geometry") {
        if (!r.source.empty()) {
            // An imported file: its revision is the one the reference records.
            out.found = true;
            out.verified = false;
            out.revision = r.sourceRevision;
            out.title = r.source;
            out.note = "an imported file; its revision is the recorded one";
        } else if (!project) {
            out.verified = false;
        } else if (const SceneObject* object = project->scene.find(Id(r.target))) {
            out.found = true;
            out.revision = geometryRevision(*project, r.target);
            out.title = object->state.name;
            out.note = out.revision.empty() ? "the object has no engineering geometry" : "geometry " + object->state.geometry->kindId();
        }
    } else if (r.kind == "unit-cell") {
        out.verified = false;
        out.level = "unit-cell";
        out.note = "a unit cell of a wave structure: resolved by the wave-structure analyses, not looked up here";
    }
    return out;
}

void validateHierarchy(const Architecture& a, const Project* project, std::vector<Issue>& out)
{
    auto error = [&](const std::string& code, const std::string& element, const std::string& message) { out.push_back({"error", code, element, message}); };
    auto warning = [&](const std::string& code, const std::string& element, const std::string& message) { out.push_back({"warning", code, element, message}); };
    auto info = [&](const std::string& code, const std::string& element, const std::string& message) { out.push_back({"info", code, element, message}); };
    if (!a.level.empty() && levelRank(a.level) < 0)
        error("unknown-level", a.id, "'" + a.level + "' is not a level (constituent, microstructure, unit-cell, mesostructure, component, assembly)");
    if (a.references.empty())
        return;
    // The project's architectures, with this one as it is being validated.
    Workspace workspace;
    if (project)
        if (auto stored = workspaceOf(*project); stored)
            workspace = stored.value();
    if (Architecture* existing = workspace.find(a.id))
        *existing = a;
    else
        workspace.architectures.push_back(a);

    std::set<std::string> ids;
    for (const auto& r : a.references) {
        if (r.id.empty())
            error("missing-id", "reference", "a reference needs an id");
        else if (!ids.insert(r.id).second)
            error("duplicate-id", r.id, "the reference id '" + r.id + "' is used twice");
        if (!contains(referenceKinds(), r.kind)) {
            error("unknown-reference-kind", r.id, "'" + r.kind + "' is not something an architecture can refer to");
            continue;
        }
        if (r.target.empty() && r.source.empty()) {
            error("empty-reference", r.id, "the reference '" + r.id + "' names nothing");
            continue;
        }
        if (r.kind == "architecture" && r.target == a.id) {
            error("reference-cycle", r.id, "the architecture '" + a.id + "' refers to itself");
            continue;
        }
        for (const auto& region : r.regions)
            if (!a.region(region))
                error("unknown-region", r.id, "the reference '" + r.id + "' is used in the region '" + region + "', which the architecture does not define");
        if (!r.level.empty() && levelRank(r.level) < 0)
            error("unknown-level", r.id, "'" + r.level + "' is not a level");

        const ResolvedReference target = resolveReference(r, workspace, project);
        if (!target.found && target.verified && (project || r.kind == "architecture"))
            error("unknown-reference-target", r.id, "the " + r.kind + " '" + r.target + "' that '" + r.id + "' refers to does not exist");
        if (!target.verified && r.kind == "unit-cell")
            info("unverified-reference", r.id, "the unit cell '" + r.target + "' is not looked up here: " + target.note);
        if (target.found && !r.revision.empty() && !target.revision.empty() && r.revision != target.revision)
            warning("stale-reference", r.id,
                    "'" + r.id + "' was made against revision " + r.revision + " of '" + r.target + "', which is now " + target.revision);

        // Levels descend: what is referenced lies below what refers to it.
        const std::string below = !target.level.empty() ? target.level : r.level;
        if (!a.level.empty() && !below.empty() && levelRank(below) >= 0 && levelRank(a.level) >= 0) {
            if (levelRank(below) >= levelRank(a.level))
                error("level-not-lower", r.id,
                      "the " + a.level + " architecture '" + a.id + "' refers to the " + below + " '" + r.target + "': a reference goes to a lower level");
        } else if (r.kind == "architecture") {
            info("level-unstated", r.id, "the level of '" + a.id + "' or of '" + r.target + "' is not stated: their order is not checked");
        }

        // How the geometry it stands for is constructed.
        if (!r.construction.empty()) {
            if (!contains(constructionKinds(), r.construction)) {
                error("unknown-construction", r.id, "'" + r.construction + "' is not a construction");
            } else if (r.construction == "imported") {
                if (r.source.empty())
                    error("import-without-source", r.id, "the imported geometry of '" + r.id + "' names no source file");
                if (r.sourceRevision.empty())
                    warning("import-without-revision", r.id, "the imported geometry of '" + r.id + "' records no revision (a checksum) of its source");
            } else if (r.construction == "unit-cell-assembly") {
                const json counts = r.placement.value("counts", json::array());
                bool ok = counts.is_array() && counts.size() == 3;
                for (size_t k = 0; ok && k < 3; ++k)
                    ok = counts[k].is_number_integer() && counts[k].get<int>() >= 1;
                if (!ok)
                    error("assembly-without-counts", r.id, "the assembly of '" + r.id + "' needs the number of cells in three directions (placement.counts)");
            } else if (r.construction == "boolean") {
                const json operands = r.parameters.value("operands", json::array());
                const std::string operation = r.parameters.value("operation", std::string());
                if (!operands.is_array() || operands.size() < 2 || (operation != "union" && operation != "difference" && operation != "intersection"))
                    error("boolean-without-operands", r.id, "the Boolean construction of '" + r.id + "' needs an operation (union, difference, intersection) and two operands");
                else
                    info("boolean-not-evaluated", r.id,
                         "the Boolean construction of '" + r.id + "' is recorded with its operands; Resonant has no solid Boolean operations, so the resulting solid is not computed");
            } else if (r.construction == "parametric") {
                if (r.kind != "geometry" || !r.source.empty())
                    error("parametric-without-geometry", r.id, "a parametric construction refers to a scene object's engineering geometry");
            } else if (r.construction == "procedural") {
                if (r.kind != "representation" && r.kind != "unit-cell")
                    error("procedural-without-generator", r.id, "a procedural construction refers to a generated representation or a unit cell");
            }
        }
    }

    // No cycles through architectures.
    std::function<bool(const std::string&, std::set<std::string>&)> reaches = [&](const std::string& from, std::set<std::string>& seen) {
        const Architecture* node = workspace.find(from);
        if (!node)
            return false;
        for (const auto& r : node->references) {
            if (r.kind != "architecture")
                continue;
            if (r.target == a.id)
                return true;
            if (seen.insert(r.target).second && reaches(r.target, seen))
                return true;
        }
        return false;
    };
    for (const auto& r : a.references) {
        if (r.kind != "architecture" || r.target == a.id)
            continue;
        std::set<std::string> seen{r.target};
        if (reaches(r.target, seen))
            error("reference-cycle", r.id, "the reference '" + r.id + "' to '" + r.target + "' leads back to '" + a.id + "'");
    }
}

namespace {

struct Walk {
    const Workspace& workspace;
    const Project* project;
    std::set<std::string> definitions;  // "kind:target", each once
    int references = 0;
    int stale = 0, missing = 0, unverified = 0;
    int depth = 0;
};

json nodeOf(Walk& walk, const Architecture& a, std::set<std::string> path, int depth, std::string& deep)
{
    walk.depth = std::max(walk.depth, depth);
    path.insert(a.id);
    json children = json::array();
    std::string below;
    for (const auto& r : a.references) {
        ++walk.references;
        walk.definitions.insert(r.kind + ":" + (r.target.empty() ? r.source : r.target));
        const ResolvedReference target = resolveReference(r, walk.workspace, walk.project);
        const bool stale = target.found && !r.revision.empty() && !target.revision.empty() && r.revision != target.revision;
        if (stale)
            ++walk.stale;
        if (!target.found && target.verified)
            ++walk.missing;
        if (!target.verified)
            ++walk.unverified;
        json child{{"reference", r.id},
                   {"kind", r.kind},
                   {"target", r.target.empty() ? r.source : r.target},
                   {"title", target.title},
                   {"level", !target.level.empty() ? target.level : r.level},
                   {"regions", r.regions},
                   {"role", r.role},
                   {"construction", r.construction},
                   {"found", target.found},
                   {"verified", target.verified},
                   {"pinnedRevision", r.revision},
                   {"revision", target.revision},
                   {"stale", stale},
                   {"note", target.note}};
        if (r.construction == "unit-cell-assembly")
            child["placement"] = r.placement;
        std::string childDeep = target.revision;
        if (r.kind == "architecture" && target.found && !path.count(r.target)) {
            const Architecture* next = walk.workspace.find(r.target);
            const json sub = nodeOf(walk, *next, path, depth + 1, childDeep);
            child["children"] = sub["children"];
            child["deepRevision"] = childDeep;
        }
        below += r.id + "=" + childDeep + ";";
        children.push_back(child);
    }
    deep = laboratory::sha256Hex(revision(a) + "|" + below).substr(0, 16);
    return {{"id", a.id}, {"name", a.name}, {"level", a.level}, {"revision", revision(a)}, {"children", children}};
}

}  // namespace

json hierarchyOf(const Workspace& workspace, const Project* project, const std::string& id)
{
    const Architecture* a = workspace.find(id);
    if (!a)
        return json::object();
    Walk walk{workspace, project, {}, 0, 0, 0, 0, 0};
    std::string deep;
    json out = nodeOf(walk, *a, {}, 0, deep);
    out["deepRevision"] = deep;
    out["references"] = walk.references;
    out["definitions"] = walk.definitions.size();
    out["depth"] = walk.depth;
    out["stale"] = walk.stale;
    out["missing"] = walk.missing;
    out["unverified"] = walk.unverified;
    out["usedBy"] = usedBy(workspace, id);
    out["levels"] = hierarchyLevels();
    out["note"] = "References are resolved to their targets; nothing is copied. The deep revision changes when this architecture or anything below it changes.";
    return out;
}

std::vector<std::string> usedBy(const Workspace& workspace, const std::string& id)
{
    std::vector<std::string> out;
    for (const auto& a : workspace.architectures) {
        if (a.id == id)
            continue;
        for (const auto& r : a.references)
            if (r.kind == "architecture" && r.target == id) {
                out.push_back(a.id);
                break;
            }
    }
    return out;
}

}  // namespace resonant::matter
