// MatterService (REQ-CHAT-20261127-001, RES-FAM-019, ADR-000228).
#include "services/Services.h"

#include "coupling/MatterAnalyses.h"
#include "coupling/MatterCharacterization.h"
#include "laboratory/Laboratory.h"
#include "laboratory/Validation.h"
#include "coupling/MatterExploration.h"
#include "coupling/MatterManufacturing.h"
#include "coupling/AtomisticBridge.h"
#include "coupling/ArchitectureVisualization.h"
#include "coupling/ArchitectureWorkspace.h"
#include "coupling/MatterMicrostructure.h"
#include "coupling/MultiscaleDerivations.h"
#include "coupling/MatterMultiphysics.h"
#include "coupling/MatterSystems.h"
#include "coupling/MatterVisualization.h"
#include "coupling/VisualizationAdapters.h"
#include "geometry/StepWriter.h"
#include "foundation/Time.h"
#include "matter/Manufacturing.h"
#include "matter/Manufacturability.h"
#include "matter/MatterArchitecture.h"
#include "matter/ArchitectureElements.h"
#include "matter/Families.h"
#include "matter/FieldConsistency.h"
#include "matter/Hierarchy.h"
#include "matter/Mixing.h"
#include "matter/PropertyField.h"
#include "project/ProjectSerializer.h"
#include "visualization/DatasetJson.h"

#include <cmath>
#include <sstream>

namespace resonant::services {

using nlohmann::json;
namespace fam = matter;

namespace {

Outcome<fam::Workspace> workspace(const Project& p)
{
    auto w = fam::workspaceOf(p);
    if (!w)
        return ServiceError::make(ErrorCode::FailedPrecondition, "the project's architectures cannot be read: " + w.message());
    return w.value();
}

Outcome<fam::Architecture> find(const Project& p, const std::string& id)
{
    auto w = workspace(p);
    if (!w)
        return w.error();
    const fam::Architecture* a = w.value().find(id);
    if (!a)
        return notFound("the architecture '" + id + "'", "matter-architecture", id);
    return *a;
}

json issuesJson(const std::vector<fam::Issue>& issues)
{
    json out = json::array();
    for (const auto& i : issues)
        out.push_back(i.toJson());
    return out;
}

std::vector<fam::ResidualStress> residualOf(const fam::Architecture& a, const MaterialLibrary& lib)
{
    std::vector<fam::ResidualStress> out;
    for (const json& r : coupling::processResidualStresses(a, lib))
        if (r.contains("stress"))
            out.push_back({r["interface"].get<std::string>(), r["layer"].get<std::string>(), r["stress"].get<double>(), r["temperature"].get<double>(),
                           r["basis"].get<std::string>()});
    return out;
}

std::string number(double v)
{
    std::ostringstream s;
    s.precision(4);
    s << v;
    return s.str();
}

json storedSystems(const Project& p)
{
    if (!p.extensions.is_object() || !p.extensions.contains("multiphysics") || !p.extensions["multiphysics"].is_object())
        return json::array();
    return p.extensions["multiphysics"].value("systems", json::array());
}

// The analyses a stack can run, with default options, for reports and comparisons.
json applicableMetrics(const fam::Architecture& a, const fam::Stack& s, const MaterialLibrary& lib)
{
    json out = json::object();
    for (const char* analysis : {"laminate", "modes", "thermal", "harvester", "electromagnetic"}) {
        auto r = coupling::analyzeStack(a, s.id, analysis, json::object(), lib);
        if (r)
            out[analysis] = r.value()["metrics"];
    }
    return out;
}

std::string escape(const std::string& text)
{
    std::string out;
    for (char ch : text) {
        if (ch == '<')
            out += "&lt;";
        else if (ch == '>')
            out += "&gt;";
        else if (ch == '&')
            out += "&amp;";
        else
            out += ch;
    }
    return out;
}

}  // namespace

Outcome<Mutation> MatterService::change(const CallContext& c, const std::string& operation, const std::string& description,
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

Outcome<json> MatterService::architectures(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto w = workspace(s_.project());
    if (!w)
        return w.error();
    json out = json::array();
    for (const auto& a : w.value().architectures) {
        const auto issues = fam::validate(a, &s_.project());
        int errors = 0, warnings = 0;
        for (const auto& i : issues) {
            if (i.severity == "error")
                ++errors;
            else if (i.severity == "warning")
                ++warnings;
        }
        json stacks = json::array();
        for (const auto& s : a.stacks)
            stacks.push_back({{"id", s.id}, {"name", s.name}, {"layers", s.layers.size()}, {"thickness", s.thickness()}});
        out.push_back({{"id", a.id},
                       {"name", a.name},
                       {"description", a.description},
                       {"representation", a.representation},
                       {"parent", a.parent},
                       {"revision", fam::revision(a)},
                       {"objects", a.objects},
                       {"regions", a.regions.size()},
                       {"stacks", stacks},
                       {"interfaces", a.interfaces.size()},
                       {"functions", a.functions.size()},
                       {"errors", errors},
                       {"warnings", warnings}});
    }
    return out;
}

Outcome<json> MatterService::architecture(const CallContext& c, const std::string& id)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto a = find(s_.project(), id);
    if (!a)
        return a.error();
    json out = a.value().toJson();
    out["revision"] = fam::revision(a.value());
    out["issues"] = issuesJson(fam::validate(a.value(), &s_.project()));
    return out;
}

Outcome<MatterChange> MatterService::setArchitecture(const CallContext& c, const json& doc, const std::string& description)
{
    auto parsed = fam::Architecture::fromJson(doc);
    if (!parsed)
        return invalid(parsed.message(), "architecture");
    const fam::Architecture a = parsed.value();
    const auto issues = fam::validate(a, &s_.project());
    for (const auto& i : issues)
        if (i.severity == "error")
            return invalid("the architecture is not valid: " + i.message, i.element);
    // An architecture that others were derived from is not replaced in place (RES-FAM-032).
    if (auto w = workspace(s_.project()); w) {
        const fam::Architecture* existing = w.value().find(a.id);
        const auto derived = fam::revisionsDerivedFrom(w.value(), a.id);
        if (existing && !derived.empty() && fam::revision(*existing) != fam::revision(a)) {
            std::string names;
            for (const auto& d : derived)
                names += (names.empty() ? "" : ", ") + d;
            return invalid("the architecture '" + a.id + "' is the source of " + names + ": change it as a new revision (DeriveArchitectureRevision), not in place",
                           "architecture");
        }
    }
    const std::string text = description.empty() ? "Set architecture " + (a.name.empty() ? a.id : a.name) : description;
    auto m = change(c, "MatterService.SetArchitecture", text, [a](Project& p) -> Outcome<bool> {
        auto w = workspace(p);
        if (!w)
            return w.error();
        fam::Workspace ws = w.value();
        if (fam::Architecture* existing = ws.find(a.id))
            *existing = a;
        else
            ws.architectures.push_back(a);
        fam::storeWorkspace(p, ws);
        return true;
    });
    if (!m)
        return m.error();
    return MatterChange{m.value(), {{"id", a.id}, {"revision", fam::revision(a)}, {"issues", issuesJson(issues)}}};
}

Outcome<Mutation> MatterService::deleteArchitecture(const CallContext& c, const std::string& id)
{
    if (auto a = find(s_.project(), id); !a)
        return a.error();
    // An architecture that others refer to is not deleted under them (RES-FAM-033).
    if (auto w = workspace(s_.project()); w) {
        const auto users = fam::usedBy(w.value(), id);
        if (!users.empty()) {
            std::string names;
            for (const auto& u : users)
                names += (names.empty() ? "" : ", ") + u;
            return invalid("the architecture '" + id + "' is referred to by " + names + ": remove those references first", "architecture");
        }
    }
    return change(c, "MatterService.DeleteArchitecture", "Delete architecture " + id, [id](Project& p) -> Outcome<bool> {
        auto w = workspace(p);
        if (!w)
            return w.error();
        fam::Workspace ws = w.value();
        std::erase_if(ws.architectures, [&](const fam::Architecture& a) { return a.id == id; });
        fam::storeWorkspace(p, ws);
        return true;
    });
}

Outcome<MatterChange> MatterService::duplicateArchitecture(const CallContext& c, const std::string& id, const std::string& newId, const std::string& name)
{
    auto a = find(s_.project(), id);
    if (!a)
        return a.error();
    if (newId.empty())
        return invalid("the alternative needs an id", "newId");
    if (auto w = workspace(s_.project()); w && w.value().find(newId))
        return ServiceError::make(ErrorCode::AlreadyExists, "the architecture '" + newId + "' exists already");
    fam::Architecture copy = a.value();
    copy.id = newId;
    copy.name = name.empty() ? a.value().name + " (alternative)" : name;
    copy.parent = id;
    copy.records.clear();  // manufacturing history belongs to what was made, not to an alternative
    if (copy.representation == "as-built")
        copy.representation = "as-designed";
    auto m = change(c, "MatterService.DuplicateArchitecture", "Duplicate architecture " + id + " as " + newId, [copy](Project& p) -> Outcome<bool> {
        auto w = workspace(p);
        if (!w)
            return w.error();
        fam::Workspace ws = w.value();
        ws.architectures.push_back(copy);
        fam::storeWorkspace(p, ws);
        return true;
    });
    if (!m)
        return m.error();
    return MatterChange{m.value(), {{"id", newId}, {"parent", id}, {"revision", fam::revision(copy)}}};
}

Outcome<json> MatterService::validate(const CallContext& c, const json& spec)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    fam::Architecture a;
    if (spec.contains("architecture") && spec["architecture"].is_string()) {
        auto found = find(s_.project(), spec["architecture"].get<std::string>());
        if (!found)
            return found.error();
        a = found.value();
    } else {
        auto parsed = fam::Architecture::fromJson(spec);
        if (!parsed)
            return json{{"valid", false}, {"issues", json::array({{{"severity", "error"}, {"code", "unreadable"}, {"element", ""}, {"message", parsed.message()}}})}};
        a = parsed.value();
    }
    const auto issues = fam::validate(a, &s_.project());
    return json{{"valid", !fam::hasErrors(issues)}, {"issues", issuesJson(issues)}, {"revision", fam::revision(a)}};
}

Outcome<json> MatterService::capabilities(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    json solvers = json::array(), interfaceModels = json::array(), processes = json::array(), mechanisms = json::array(), mixing = json::object();
    for (const auto& cap : coupling::matterCapabilities()) {
        json j = cap.toJson();
        json metrics = json::array();
        for (const auto& m : coupling::matterMetrics(cap.id))
            metrics.push_back({{"key", m.key}, {"label", m.label}, {"unit", m.unit}, {"definition", m.definition}});
        j["metrics"] = metrics;
        solvers.push_back(j);
    }
    for (const auto& k : fam::interfaceModelKinds()) {
        json params = json::array();
        for (const auto& [key, unit] : k.parameters)
            params.push_back({{"key", key}, {"unit", unit}});
        interfaceModels.push_back({{"id", k.id}, {"title", k.title}, {"physics", k.physics}, {"parameters", params}, {"description", k.description}});
    }
    for (const auto& k : fam::processKinds())
        processes.push_back({{"id", k.id}, {"title", k.title}, {"category", k.category}, {"constraints", k.constraints}, {"description", k.description}});
    json constraintKeys = json::array();
    for (const auto& k : fam::constraintKeys())
        constraintKeys.push_back({{"key", k.key}, {"unit", k.unit}, {"type", k.type}, {"title", k.title}, {"meaning", k.meaning}});
    for (const auto& m : coupling::mechanisms())
        mechanisms.push_back(m.toJson());
    for (auto kind : {fam::PropertyKind::Density, fam::PropertyKind::SpecificHeat, fam::PropertyKind::Transport, fam::PropertyKind::Elastic, fam::PropertyKind::Expansion})
        mixing[std::string(fam::toString(kind))] = fam::methodsFor(kind);
    json featureKinds = json::array(), featureShapes = json::array();
    for (const auto& k : fam::featureKinds())
        featureKinds.push_back({{"id", k.id}, {"title", k.title}, {"needsMaterial", k.needsMaterial}, {"shapes", k.shapes}, {"description", k.description}});
    for (const auto& sh : fam::featureShapes())
        featureShapes.push_back({{"id", sh.id}, {"title", sh.title}, {"dimensions", sh.dimensions}, {"volume", sh.volume}});
    json familyList = json::array(), functionKindList = json::array();
    for (const auto& family : fam::families())
        familyList.push_back(family.toJson());
    for (const auto& k : fam::functionKinds())
        functionKindList.push_back({{"id", k.id}, {"title", k.title}, {"quantity", k.quantity}, {"metrics", k.metrics}});
    json viewFields = json::array();
    for (const auto& f : coupling::matterViewFields())
        viewFields.push_back({{"key", f.key}, {"label", f.label}, {"unit", f.unit}, {"sampling", f.sampling}, {"needs", f.needs}, {"available", f.available}});
    return json{{"analyses", solvers},
                {"viewFields", viewFields},
                {"cadFormats", json::array({"step", "stl"})},
                {"interfaceModels", interfaceModels},
                {"processes", processes},
                {"processConstraints", constraintKeys},
                {"mechanisms", mechanisms},
                {"mixingMethods", mixing},
                {"fieldKinds", fam::fieldKinds()},
                {"anisotropicKinds", fam::anisotropicKinds()},
                {"provenance", fam::provenanceKinds()},
                {"featureKinds", featureKinds},
                {"featureShapes", featureShapes},
                {"revisionReasons", fam::revisionReasons()},
                {"families", familyList},
                {"functionKinds", functionKindList},
                {"hierarchyLevels", fam::hierarchyLevels()},
                {"referenceKinds", fam::referenceKinds()},
                {"constructionKinds", fam::constructionKinds()},
                {"evaluations", evaluations()}};
}

Outcome<json> MatterService::mechanisms(const CallContext& c, const std::string& from, const std::string& to, const std::string& architectureId)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    std::optional<fam::Architecture> a;
    if (!architectureId.empty()) {
        auto found = find(s_.project(), architectureId);
        if (!found)
            return found.error();
        a = found.value();
    }
    return coupling::mechanismsFor(from, to, a ? &*a : nullptr, s_.project());
}

Outcome<json> MatterService::check(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& analysis)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    auto r = coupling::checkMatterStack(a.value(), stackId, analysis, s_.project().materials);
    if (!r)
        return invalid(r.message(), "analysis");
    return r.value().toJson();
}

Outcome<json> MatterService::analyze(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& analysis,
                                     const json& options)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    auto r = coupling::analyzeStack(a.value(), stackId, analysis, options, s_.project().materials);
    if (!r)
        return ServiceError::make(ErrorCode::FailedPrecondition, r.message());
    return r.value();
}

Outcome<json> MatterService::effectiveProperties(const CallContext& c, const std::string& architectureId, const std::string& regionId)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    json r = coupling::effectiveRegionProperties(a.value(), regionId, s_.project().materials);
    if (r.is_null())
        return notFound("the region '" + regionId + "'", "matter-region", regionId);
    return r;
}

Outcome<json> MatterService::manufacturability(const CallContext& c, const std::string& architectureId)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    json residual = json::array();
    for (const json& r : coupling::processResidualStresses(a.value(), s_.project().materials))
        residual.push_back(r);
    json out = fam::checkManufacturing(a.value(), residualOf(a.value(), s_.project().materials)).toJson();
    out["residualStresses"] = residual;
    return out;
}

Outcome<json> MatterService::explore(const CallContext& c, const std::string& architectureId)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    return coupling::explore(a.value(), s_.project());
}

Outcome<json> MatterService::pathway(const CallContext& c, const std::string& architectureId, const std::string& functionId, const json& options)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    auto r = coupling::evaluatePathway(a.value(), functionId, options, s_.project().materials);
    if (!r)
        return invalid(r.message(), "function");
    return r.value();
}

Outcome<MatterChange> MatterService::createPhysicalSystem(const CallContext& c, const std::string& architectureId, const std::string& stackId,
                                                          const json& options)
{
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    auto sys = coupling::stackToPhysicalSystem(a.value(), stackId, options, s_.project().materials);
    if (!sys)
        return ServiceError::make(ErrorCode::FailedPrecondition, sys.message());
    const json doc = sys.value().system.toJson();
    const std::string id = sys.value().system.id;
    const bool replace = options.value("replace", false);
    for (const json& existing : storedSystems(s_.project()))
        if (existing.value("id", std::string()) == id && !replace)
            return ServiceError::make(ErrorCode::AlreadyExists, "the physical system '" + id + "' exists already (pass replace to overwrite it)");
    auto m = change(c, "MatterService.CreatePhysicalSystem", "Create physical system " + id + " from " + architectureId, [doc, id](Project& p) -> Outcome<bool> {
        json systems = json::array();
        for (const json& existing : storedSystems(p))
            if (existing.value("id", std::string()) != id)
                systems.push_back(existing);
        systems.push_back(doc);
        p.extensions["multiphysics"] = {{"format", "resonant.multiphysics"}, {"version", 1}, {"systems", systems}};
        return true;
    });
    if (!m)
        return m.error();
    return MatterChange{m.value(), {{"system", doc}, {"notes", sys.value().notes}}};
}

Outcome<MatterChange> MatterService::compare(const CallContext& c, const json& spec)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    const json ids = spec.value("architectures", json::array());
    if (!ids.is_array() || ids.size() < 2)
        return invalid("a comparison needs at least two architectures", "architectures");
    json analyses = spec.value("analyses", json::array());
    if (analyses.empty())
        analyses = json::array({{{"analysis", "laminate"}}, {{"analysis", "modes"}}, {{"analysis", "thermal"}}, {{"analysis", "harvester"}}});
    json columns = json::array(), table = json::object();
    for (const json& id : ids) {
        auto a = find(s_.project(), id.get<std::string>());
        if (!a)
            return a.error();
        const std::string stack = spec.value("stack", a.value().stacks.empty() ? std::string() : a.value().stacks.front().id);
        json column{{"architecture", a.value().id}, {"name", a.value().name}, {"revision", fam::revision(a.value())}, {"representation", a.value().representation}};
        json refusals = json::object();
        for (const json& item : analyses) {
            const std::string analysis = item.value("analysis", std::string());
            auto r = coupling::analyzeStack(a.value(), stack, analysis, item.value("options", json::object()), s_.project().materials);
            if (!r) {
                refusals[analysis] = r.message();
                continue;
            }
            for (const auto& [k, v] : r.value()["metrics"].items())
                table[analysis + "." + k][a.value().id] = v;
        }
        // The internal geometry and the layers together (RES-FAM-049), as the optimizer and the guided workflow
        // count them (REQ-CHAT-20261128-050): a lattice the process cannot make is not feasible because its layers are.
        const auto report = fam::manufacturabilityReport(a.value(), residualOf(a.value(), s_.project().materials));
        table["manufacturing.status"][a.value().id] = report.status;
        table["manufacturing.violations"][a.value().id] = report.count("", "violated");
        table["manufacturing.unassessed"][a.value().id] = report.count("", "not-assessed");
        // Geometry, constituent and effective properties, mass, uncertainty and the laboratory's agreement
        // (REQ-CHAT-20261128-111, section 13.2).
        const json aspects = coupling::comparisonAspects(a.value(), s_.project());
        for (const auto& [k, v] : aspects["rows"].items())
            table[k][a.value().id] = v;
        if (!aspects["missing"].empty())
            column["notFormed"] = aspects["missing"];
        column["refusals"] = refusals;
        columns.push_back(column);
    }
    json result{{"id", spec.value("id", "cmp-" + std::to_string(std::hash<std::string>{}(ids.dump()) % 100000))},
                {"created", utcNowIso8601()},
                {"architectures", columns},
                {"metrics", table},
                {"note", "values side by side: no single score is formed, and a better prediction is not a validated design"}};
    MatterChange out{Mutation{}, result};
    if (spec.value("keep", false)) {
        auto m = change(c, "MatterService.CompareArchitectures", "Keep a comparison of architectures", [result](Project& p) -> Outcome<bool> {
            auto w = workspace(p);
            if (!w)
                return w.error();
            fam::Workspace ws = w.value();
            ws.comparisons.push_back(result);
            fam::storeWorkspace(p, ws);
            return true;
        });
        if (!m)
            return m.error();
        out.mutation = m.value();
        out.result["kept"] = true;
    }
    return out;
}

Outcome<MatterChange> MatterService::addRecord(const CallContext& c, const std::string& architectureId, const json& record)
{
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    json withId = record;
    if (withId.value("id", std::string()).empty())
        withId["id"] = "rec-" + std::to_string(a.value().records.size() + 1);
    if (withId.value("date", std::string()).empty())
        withId["date"] = utcNowIso8601().substr(0, 10);
    json doc = a.value().toJson();
    for (const json& r : doc["records"])
        if (r.value("id", std::string()) == withId["id"].get<std::string>())
            return ServiceError::make(ErrorCode::AlreadyExists, "the record '" + withId["id"].get<std::string>() + "' exists already");
    doc["records"].push_back(withId);
    auto parsed = fam::Architecture::fromJson(doc);
    if (!parsed)
        return invalid(parsed.message(), "record");
    const fam::Architecture updated = parsed.value();
    for (const auto& i : fam::validate(updated, &s_.project()))
        if (i.severity == "error" && i.element == withId["id"].get<std::string>())
            return invalid(i.message, "record");
    auto m = change(c, "MatterService.AddManufacturingRecord", "Add manufacturing record " + withId["id"].get<std::string>(), [updated](Project& p) -> Outcome<bool> {
        auto w = workspace(p);
        if (!w)
            return w.error();
        fam::Workspace ws = w.value();
        *ws.find(updated.id) = updated;
        fam::storeWorkspace(p, ws);
        return true;
    });
    if (!m)
        return m.error();
    return MatterChange{m.value(), withId};
}

Outcome<std::string> MatterService::report(const CallContext& c, const std::string& architectureId, const std::string& format)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto found = find(s_.project(), architectureId);
    if (!found)
        return found.error();
    const fam::Architecture& a = found.value();
    const MaterialLibrary& lib = s_.project().materials;
    struct Section {
        std::string heading;
        std::vector<std::string> lines;
    };
    std::vector<Section> sections;
    sections.push_back({"Architecture", {a.description, "Representation: " + a.representation + " (revision " + fam::revision(a) + ")",
                                         a.parent.empty() ? std::string() : "An alternative of '" + a.parent + "'."}});
    Section regions{"Regions", {}};
    for (const auto& r : a.regions) {
        std::string source = !r.materialId.empty() ? r.materialId : r.composition.empty() ? "no material" : "a composition (" + r.composition.method + ")";
        regions.lines.push_back("- " + r.id + " (" + r.role + ", " + r.extent + " of " + r.object + "): " + source +
                                (r.process.empty() ? "" : "; made by " + r.process) + (r.anisotropic.empty() ? "" : "; anisotropic sets stated"));
    }
    sections.push_back(regions);
    for (const auto& s : a.stacks) {
        Section st{"Stack " + s.id, {}};
        for (const auto& l : s.layers)
            st.lines.push_back("- " + l.id + ": " + l.region + ", " + number(l.thickness * 1e6) + " um" + (l.angle != 0.0 ? ", at " + number(l.angle) + " rad" : "") +
                               (l.pattern.kind == "uniform" ? "" : ", " + l.pattern.kind + " (" + number(100.0 * l.pattern.coverage()) + " %)"));
        const json metrics = applicableMetrics(a, s, lib);
        for (const auto& [analysis, m] : metrics.items()) {
            std::string line = "- " + analysis + ":";
            for (const auto& [k, v] : m.items())
                if (v.is_number())
                    line += " " + k + " = " + number(v.get<double>()) + ";";
            st.lines.push_back(line);
        }
        sections.push_back(st);
    }
    Section interfaces{"Interfaces", {}};
    for (const auto& i : a.interfaces) {
        std::string models;
        for (const auto& m : i.models) {
            models += (models.empty() ? "" : ", ") + m.kind;
            for (const auto& [k, v] : m.parameters)
                models += " " + k + " = " + number(v.value) + " " + v.unit + " (" + v.provenance + ")";
        }
        interfaces.lines.push_back("- " + i.id + " between " + i.regions[0] + " and " + i.regions[1] + ": " + (models.empty() ? "no model" : models));
    }
    sections.push_back(interfaces);
    const auto mc = fam::checkManufacturing(a, residualOf(a, lib));
    Section manufacturing{"Manufacturing: " + mc.status, {}};
    for (const auto& v : mc.violations)
        manufacturing.lines.push_back("- violation: " + v.message);
    for (const auto& u : mc.unassessed)
        manufacturing.lines.push_back("- not assessed: " + u.message);
    sections.push_back(manufacturing);
    const json ex = coupling::explore(a, s_.project());
    Section findings{"Findings (from the records and computations)", {}};
    for (const json& f : ex["findings"])
        findings.lines.push_back("- " + f["statement"].get<std::string>() + " [" + f["basis"].get<std::string>() + "]");
    sections.push_back(findings);
    Section hypotheses{"Hypotheses (to test, not results)", {}};
    for (const json& h : ex["hypotheses"])
        hypotheses.lines.push_back("- " + h["statement"].get<std::string>());
    sections.push_back(hypotheses);
    sections.push_back({"Limitations", {"Every value here is a prediction of the architecture's analyses: an optimized or explored architecture is not a validated one.",
                                        ex["disclaimer"].get<std::string>()}});
    std::ostringstream out;
    if (format == "html") {
        out << "<!doctype html><html><head><meta charset=\"utf-8\"><title>" << escape(a.name) << "</title></head><body><h1>" << escape(a.name) << "</h1>\n";
        for (const auto& s : sections) {
            out << "<h2>" << escape(s.heading) << "</h2>\n<ul>\n";
            for (const auto& l : s.lines)
                if (!l.empty())
                    out << "<li>" << escape(l.rfind("- ", 0) == 0 ? l.substr(2) : l) << "</li>\n";
            out << "</ul>\n";
        }
        out << "</body></html>\n";
    } else if (format == "markdown") {
        out << "# " << a.name << "\n";
        for (const auto& s : sections) {
            out << "\n## " << s.heading << "\n\n";
            for (const auto& l : s.lines)
                if (!l.empty())
                    out << l << "\n";
        }
    } else {
        return invalid("the format is markdown or html", "format");
    }
    return out.str();
}

Outcome<json> MatterService::materialView(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& field,
                                          const json& options)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto found = find(s_.project(), architectureId);
    if (!found)
        return found.error();
    if (!found.value().stack(stackId))
        return notFound("the stack '" + stackId + "'", "matter-stack", stackId);
    auto view = coupling::buildMatterView(found.value(), stackId, s_.project().materials, field, options);
    if (!view)
        return invalid(view.message(), field.empty() ? "options" : "field");
    return view.value().toJson();
}

Outcome<MatterService::CadExport> MatterService::exportCad(const CallContext& c, const std::string& architectureId, const std::string& stackId,
                                                           const std::string& format, const json& options)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    if (format != "step" && format != "stl")
        return invalid("the CAD format is step or stl", "format");
    auto found = find(s_.project(), architectureId);
    if (!found)
        return found.error();
    const fam::Architecture& a = found.value();
    if (!a.stack(stackId))
        return notFound("the stack '" + stackId + "'", "matter-stack", stackId);
    auto view = coupling::buildMatterView(a, stackId, s_.project().materials, {}, options);
    if (!view)
        return invalid(view.message(), "options");
    std::vector<geometry::NamedSolid> solids;
    for (const auto& r : view.value().regions) {
        geometry::NamedSolid s;
        s.name = r.id;
        s.description = r.label + (r.material.empty() ? std::string() : " (material " + r.material + ")");
        s.positions = r.positions;
        s.triangles = r.triangles;
        solids.push_back(std::move(s));
    }
    CadExport out;
    out.notes = {"one closed solid per region, in metres, in the stack's own frame (x along its length, z its normal from the base)",
                 "the boundaries between regions survive as the solids' own surfaces; the quadratic element faces are faceted (8 triangles each)",
                 "not carried: materials and their properties (only the material id, in the description), graded and tensor fields, anisotropy and "
                 "orientation, interfaces and their models, processes, functions, units other than metres, colours"};
    if (format == "step") {
        geometry::StepHeader h;
        h.fileName = a.id + "-" + stackId + ".stp";
        h.description = "Resonant architecture " + a.id + ", stack " + stackId + " (revision " + fam::revision(a) + ")";
        h.timestamp = utcNowIso8601();
        auto text = geometry::writeStepSolids(solids, h);
        if (!text)
            return invalid(text.message(), "architecture");
        out.content = text.value();
        out.fileExtension = "stp";
        out.notes.push_back("STEP AP214: each region a product with a FACETED_BREP (planar triangular faces); no assembly structure or presentation");
    } else {
        auto text = geometry::writeStlSolids(solids);
        if (!text)
            return invalid(text.message(), "architecture");
        out.content = text.value();
        out.fileExtension = "stl";
        out.notes.push_back("ASCII STL: one 'solid <region>' block per region; many readers keep only the first block or merge them");
    }
    return out;
}

Outcome<json> MatterService::evaluate(const CallContext& c, const std::string& architectureId, const std::string& operation, const json& options)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto a = find(s_.project(), architectureId);
    if (!a)
        return a.error();
    json out;
    if (operation == "elements") {
        out = fam::elementsReport(a.value());
    } else if (operation == "origins") {
        out = fam::propertyOrigins(a.value());
    } else if (operation == "functions") {
        json rows = json::array();
        for (const auto& fs : fam::functionSupport(a.value()))
            rows.push_back({{"function", fs.function}, {"kind", fs.kind}, {"status", fs.status}, {"metrics", fs.metrics}, {"message", fs.message}});
        out = {{"architecture", architectureId},
               {"functions", rows},
               {"note", "measurable: a target and an analysis that measures it; stated: a target no analysis here measures; intent: a documented intent; "
                        "label: neither, and no performance is inferred from it."}};
    } else if (operation == "families") {
        // Each feature that names a family: its relative density from the family, against what it states.
        json rows = json::array();
        for (const auto& f : a.value().features) {
            if (f.family.empty())
                continue;
            json row{{"feature", f.id}, {"family", f.family}, {"region", f.region}};
            const fam::Family* family = fam::findFamily(f.family);
            auto density = fam::familyDensityOf(f);
            if (!family || !density) {
                row["error"] = density.message();
                rows.push_back(row);
                continue;
            }
            row["relativeDensity"] = density.value().value;
            row["method"] = density.value().method;
            row["error"] = density.value().error;
            row["behaviour"] = family->behaviour;
            auto parameters = fam::familyParametersOf(f);
            if (auto closed = fam::closedFormDensity(*family, parameters.value()); closed)
                row["closedForm"] = {{"value", closed.value().value}, {"exact", closed.value().exact}, {"expression", closed.value().expression},
                                     {"validity", closed.value().validity}};
            if (f.volumeFraction) {
                row["stated"] = f.volumeFraction->value;
                row["statedAgrees"] = std::abs(f.volumeFraction->value - density.value().value) <=
                                      std::max({f.volumeFraction->uncertainty.value_or(0.0), 3.0 * density.value().error, 0.02 * density.value().value});
            }
            json laws = json::array();
            for (const auto& law : family->laws) {
                json l = law.toJson();
                l["value"] = law.at(density.value().value);
                laws.push_back(l);
            }
            row["relations"] = laws;
            rows.push_back(row);
        }
        out = {{"architecture", architectureId},
               {"features", rows},
               {"note", "A relation is a relative value (of the solid's own property) in the stated direction, within its stated validity; "
                        "it belongs to its family and is not a computed property of this architecture."}};
    } else if (operation == "lamina") {
        const std::string regionId = options.value("region", std::string());
        const fam::FunctionalRegion* region = a.value().region(regionId);
        if (!region)
            return invalid("the architecture has no region '" + regionId + "'", "region");
        auto lamina = fam::laminaOfRegion(*region, options.value("fibre", std::string()), options.value("aspectRatio", 0.0), s_.project().materials);
        if (!lamina)
            return invalid(lamina.message(), "region");
        const fam::AnisotropicSet set = fam::elasticSetOf(lamina.value());
        json values = json::object();
        for (const auto& [key, v] : set.values)
            values[key] = v.toJson();
        out = {{"architecture", architectureId}, {"region", regionId}, {"lamina", lamina.value().toJson()}, {"elasticSet", {{"values", values}}},
               {"note", "An estimate, not a measurement. The 1 axis is the fibre direction; the layer's in-plane angle places it in the stack."}};
    } else if (operation == "anisotropy") {
        out = fam::anisotropyReport(a.value(), options);
    } else if (operation == "microstructure") {
        auto report = coupling::explicitMicrostructure(a.value(), s_.project(), options);
        if (!report)
            return invalid(report.message(), "options");
        out = report.value();
    } else if (operation == "workspace") {
        // Where each part of the work on this architecture is done and how far it has got; the fourteen
        // steps of the guided workflow with the next one (REQ-CHAT-20261128-111). Nothing is changed.
        auto w = workspace(s_.project());
        if (!w)
            return w.error();
        out = coupling::architectureWorkspace(w.value(), s_.project(), architectureId);
    } else if (operation == "visualization") {
        // The architecture's datasets for the visualization engine (REQ-CHAT-20261128-110): a stack's view
        // ("stack", "field", "viewOptions": the 3D view of RES-FAM-025 as a dataset) and the internal
        // architecture of a feature or region (coupling::architectureView); their rows, the levels from the
        // component to the local region, and the datasets themselves with "datasets": true.
        coupling::ArchitectureView view;
        const bool inside = options.contains("feature") || options.contains("region");
        if (!inside && !options.contains("stack"))
            return invalid("name a stack (its view), or a feature or region (its internal architecture)", "options");
        if (options.contains("stack")) {
            const std::string stack = options.value("stack", std::string());
            auto built = coupling::buildMatterView(a.value(), stack, s_.project().materials, options.value("field", std::string()),
                                                   options.value("viewOptions", json::object()));
            if (!built)
                return invalid(built.message(), "stack");
            auto dataset = coupling::matterViewDataset(std::make_shared<const coupling::MatterView>(std::move(built.value())));
            if (!dataset)
                return invalid(dataset.message(), "stack");
            view.datasets.push_back({architectureId + "/" + stack + "/view", std::make_shared<const visualization::FieldDataset>(std::move(dataset.value()))});
        }
        if (inside) {
            auto inner = coupling::architectureView(a.value(), s_.project(), options);
            if (!inner)
                return invalid(inner.message(), "options");
            for (auto& d : inner.value().datasets)
                view.datasets.push_back(std::move(d));
            view.navigation = std::move(inner.value().navigation);
            view.manufacturing = std::move(inner.value().manufacturing);
            view.warnings = std::move(inner.value().warnings);
        }
        out = {{"datasets", view.summary()}, {"navigation", view.navigation}, {"manufacturing", view.manufacturing}, {"warnings", view.warnings}};
        if (options.value("datasets", false)) {
            json full = json::array();
            for (const auto& d : view.datasets)
                full.push_back({{"id", d.id}, {"dataset", visualization::toJson(*d.dataset)}});
            out["data"] = full;
        }
    } else if (operation == "homogenize") {
        auto report = coupling::homogenizeMicrostructure(a.value(), s_.project(), options);
        if (!report)
            return invalid(report.message(), "options");
        out = report.value();
    } else if (operation == "scale-separation" || operation == "finite-cells" || operation == "transfer") {
        auto report = operation == "scale-separation" ? coupling::scaleSeparationOf(a.value(), s_.project(), options)
                      : operation == "finite-cells"   ? coupling::finiteCellStudy(a.value(), s_.project(), options)
                                                      : coupling::transferPlan(a.value(), s_.project(), options);
        if (!report)
            return invalid(report.message(), "options");
        out = report.value();
    } else if (operation == "transfers") {
        out = coupling::transferStatus(a.value(), s_.project());
    } else if (operation == "atomistic-bridge") {
        // The atomistic-to-continuum workflow (RES-MSC-020): from a representation at the atomistic
        // scale to a transfer plan for a region. Nothing is changed.
        const std::string representation = options.value("representation", std::string());
        auto multiscaleModel = multiscale::modelOf(s_.project());
        if (!multiscaleModel)
            return ServiceError::make(ErrorCode::FailedPrecondition, "the project's multiscale model cannot be read: " + multiscaleModel.message());
        const multiscale::Representation* rep = multiscaleModel.value().find(representation);
        if (!rep)
            return ServiceError::make(ErrorCode::NotFound, "the atomistic bridge starts from a representation at the atomistic scale: '" + representation + "' is not one");
        auto model = coupling::atomisticModelOf(*rep);
        if (!model)
            return ServiceError::make(ErrorCode::FailedPrecondition, model.message());
        coupling::AtomisticTask task;
        task.property = options.value("property", std::string("elastic-constants"));
        task.structure = model.value().structure;
        task.forceField = model.value().forceField;
        task.temperature = options.value("temperature", 0.0);
        task.pressure = options.value("pressure", 0.0);
        task.strain = options.value("strain", 1e-4);
        const coupling::BridgeWorkflow workflow = coupling::runBridgeWorkflow(options.value("engine", std::string("resonant.lattice-statics")), task, options);
        out = workflow.toJson();
        out["representation"] = representation;
        if (options.contains("region")) {
            auto plan = coupling::bridgeTransferPlan(a.value(), workflow, options["region"].get<std::string>(), representation);
            if (plan)
                out["plan"] = plan.value();
            else
                out["planRefused"] = plan.message();
        }
    } else if (operation == "characterization") {
        // The laboratory's view of this architecture (RES-FAM-052): what each kind of measurement is
        // compared with, the specimens of the studies that link it, and with "asBuilt": <study id> the
        // plan of an as-built revision from that study's measured dimensions.
        json kinds = json::array();
        for (const auto& k : coupling::characterizationKinds())
            kinds.push_back({{"id", k.id}, {"title", k.title}, {"measured", k.measured}, {"model", k.model}, {"analysis", k.analysis}, {"metric", k.metric},
                             {"axisOption", k.axisOption}, {"comparison", k.comparison}, {"status", k.status}, {"note", k.note}});
        auto lab = laboratory::workspaceOf(s_.project());
        if (!lab)
            return ServiceError::make(ErrorCode::FailedPrecondition, "the project's laboratory cannot be read: " + lab.message());
        json specimens = json::array();
        for (const auto& study : lab.value().studies)
            for (const auto& link : study.models)
                if (link.kind == "matter-architecture" && link.id == architectureId) {
                    specimens.push_back(coupling::specimenAssessment(study, s_.project()));
                    break;
                }
        out = {{"architecture", architectureId}, {"revision", fam::revision(a.value())}, {"measurements", kinds}, {"specimens", specimens}};
        // "repeatability": {"values": [...], "unit"}: the statistics of repeated measurements (RES-FAM-053).
        if (options.contains("repeatability")) {
            auto r = laboratory::repeatability(options["repeatability"].value("values", std::vector<double>{}), options["repeatability"].value("unit", std::string()));
            if (!r)
                return ServiceError::make(ErrorCode::InvalidArgument, r.message());
            out["repeatability"] = r.value().toJson();
        }
        // "calibration": <id>: what applying that kept calibration would revise; nothing is changed.
        if (options.contains("calibration")) {
            const json* cal = lab.value().record("calibrations", options["calibration"].get<std::string>());
            if (!cal)
                return ServiceError::make(ErrorCode::NotFound, "there is no kept calibration '" + options["calibration"].get<std::string>() + "'");
            auto plan = coupling::calibratedRevisionPlan(a.value(), *cal, lab.value().validations, options);
            if (!plan)
                return ServiceError::make(ErrorCode::FailedPrecondition, plan.message());
            out["calibration"] = plan.value();
        }
        if (options.contains("asBuilt")) {
            const laboratory::Study* study = lab.value().study(options["asBuilt"].get<std::string>());
            if (!study)
                return ServiceError::make(ErrorCode::NotFound, "there is no study '" + options["asBuilt"].get<std::string>() + "'");
            auto plan = coupling::asBuiltPlan(a.value(), *study);
            if (!plan)
                return ServiceError::make(ErrorCode::FailedPrecondition, plan.message());
            out["asBuilt"] = plan.value();
        }
    } else if (operation == "multiphysics") {
        out = coupling::multiphysicsCoverage(a.value(), options.value("stack", a.value().stacks.empty() ? std::string() : a.value().stacks.front().id),
                                             s_.project().materials);
    } else if (operation == "manufacturability") {
        out = fam::manufacturabilityReport(a.value(), residualOf(a.value(), s_.project().materials)).toJson();
    } else if (operation == "process-state") {
        out = coupling::processInducedState(a.value(), s_.project().materials, options.value("reference", 293.15));
    } else if (operation == "hierarchy") {
        auto w = workspace(s_.project());
        if (!w)
            return w.error();
        out = fam::hierarchyOf(w.value(), &s_.project(), architectureId);
    } else if (operation == "history") {
        json records = json::array();
        for (const auto& r : a.value().history)
            records.push_back(fam::revisionRecordJson(r));
        json derived = json::array();
        if (auto w = workspace(s_.project()); w)
            for (const auto& d : fam::revisionsDerivedFrom(w.value(), architectureId))
                derived.push_back(d);
        out = {{"architecture", architectureId}, {"parent", a.value().parent}, {"history", records}, {"derived", derived}};
    } else {
        std::string known;
        for (const auto& op : evaluations())
            known += (known.empty() ? "" : ", ") + op;
        return invalid("'" + operation + "' is not an evaluation of an architecture (" + known + ")", "operation");
    }
    out["operation"] = operation;
    out["revision"] = fam::revision(a.value());
    return out;
}

const std::vector<std::string>& MatterService::evaluations()
{
    static const std::vector<std::string> ops{"elements", "origins", "history", "hierarchy", "families", "functions", "lamina", "anisotropy", "microstructure", "homogenize", "scale-separation", "finite-cells", "transfer", "transfers", "process-state", "manufacturability", "multiphysics", "atomistic-bridge", "characterization", "visualization", "workspace"};
    return ops;
}

Outcome<MatterChange> MatterService::deriveRevision(const CallContext& c, const std::string& sourceId, const json& changed, const json& request)
{
    auto source = find(s_.project(), sourceId);
    if (!source)
        return source.error();
    fam::Architecture next = source.value();
    if (changed.is_object() && !changed.empty()) {
        auto parsed = fam::Architecture::fromJson(changed);
        if (!parsed)
            return invalid(parsed.message(), "architecture");
        next = parsed.value();
    }
    fam::RevisionRequest r;
    r.newId = request.value("newId", std::string());
    r.name = request.value("name", std::string());
    r.reason = request.value("reason", std::string());
    r.basis = request.value("basis", std::string());
    r.note = request.value("note", std::string());
    const json evidence = request.value("evidence", json::array());
    for (const json& e : evidence)
        if (e.is_string())
            r.evidence.push_back(e.get<std::string>());
    r.date = utcNowIso8601();
    if (auto w = workspace(s_.project()); w && w.value().find(r.newId))
        return ServiceError::make(ErrorCode::AlreadyExists, "the architecture '" + r.newId + "' exists already");
    auto derived = fam::deriveRevision(source.value(), next, r);
    if (!derived)
        return invalid(derived.message(), "revision");
    const fam::Architecture a = derived.value();
    const auto issues = fam::validate(a, &s_.project());
    for (const auto& i : issues)
        if (i.severity == "error")
            return invalid("the revision is not valid: " + i.message, i.element);
    auto m = change(c, "MatterService.DeriveArchitectureRevision", "Derive " + a.id + " from " + sourceId + " (" + r.reason + ")", [a](Project& p) -> Outcome<bool> {
        auto w = workspace(p);
        if (!w)
            return w.error();
        fam::Workspace ws = w.value();
        ws.architectures.push_back(a);
        fam::storeWorkspace(p, ws);
        return true;
    });
    if (!m)
        return m.error();
    return MatterChange{m.value(),
                        {{"id", a.id}, {"parent", sourceId}, {"revision", fam::revision(a)}, {"record", fam::revisionRecordJson(a.history.back())}, {"issues", issuesJson(issues)}}};
}

Outcome<std::string> MatterService::exportLayers(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& format)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto found = find(s_.project(), architectureId);
    if (!found)
        return found.error();
    const fam::Architecture& a = found.value();
    const fam::Stack* s = a.stack(stackId);
    if (!s)
        return notFound("the stack '" + stackId + "'", "matter-stack", stackId);
    json rows = json::array();
    for (size_t i = 0; i < s->layers.size(); ++i) {
        const fam::Layer& l = s->layers[i];
        const fam::FunctionalRegion* r = a.region(l.region);
        const fam::Interface* above = i + 1 < s->layers.size() ? a.interfaceBetween(l.region, s->layers[i + 1].region) : nullptr;
        rows.push_back({{"layer", l.id},
                        {"region", l.region},
                        {"role", r ? r->role : std::string()},
                        {"material", r ? r->materialId : std::string()},
                        {"thickness_m", l.thickness},
                        {"angle_rad", l.angle},
                        {"pattern", l.pattern.kind},
                        {"coverage", l.pattern.coverage()},
                        {"process", r ? r->process : std::string()},
                        {"interface_above", above ? above->id : std::string()}});
    }
    if (format == "json")
        return json{{"architecture", a.id}, {"revision", fam::revision(a)}, {"stack", s->id}, {"axis", s->axis}, {"layers", rows}}.dump(2);
    if (format != "csv")
        return invalid("the format is csv or json", "format");
    std::ostringstream out;
    out << "# architecture: " << a.id << " (revision " << fam::revision(a) << "), stack " << s->id << ", from the substrate outwards along " << s->axis << "\n";
    out << "layer,region,role,material,thickness_m,angle_rad,pattern,coverage,process,interface_above\n";
    for (const json& r : rows)
        out << r["layer"].get<std::string>() << ',' << r["region"].get<std::string>() << ',' << r["role"].get<std::string>() << ','
            << r["material"].get<std::string>() << ',' << r["thickness_m"].get<double>() << ',' << r["angle_rad"].get<double>() << ','
            << r["pattern"].get<std::string>() << ',' << r["coverage"].get<double>() << ',' << r["process"].get<std::string>() << ','
            << r["interface_above"].get<std::string>() << '\n';
    return out.str();
}

}  // namespace resonant::services
