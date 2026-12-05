#include "coupling/ArchitectureWorkspace.h"

#include "coupling/MatterMicrostructure.h"
#include "laboratory/Laboratory.h"
#include "matter/ArchitectureElements.h"
#include "matter/Manufacturability.h"
#include "matter/PropertyResolution.h"
#include "optimization/Persistence.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace resonant::coupling {

using json = nlohmann::json;

namespace {

json where(const std::string& panel, const std::string& tab, const std::string& service)
{
    json w = {{"service", service}};
    if (panel == "Matter") {
        w["panel"] = panel;
        w["tab"] = tab;
    } else {
        w["dock"] = panel;
    }
    return w;
}

json entry(const std::string& id, const std::string& title, const std::string& status, json evidence, json place)
{
    return {{"id", id}, {"title", title}, {"status", status}, {"evidence", std::move(evidence)}, {"where", std::move(place)}};
}

// The laboratory's records of an architecture: the studies that link it, their kept calibrations and
// the validations of those.
struct LabRecords {
    std::vector<std::string> studies;
    size_t datasets = 0;
    std::vector<std::string> calibrations;
    std::vector<json> validations;
    std::string error;
};

LabRecords labRecordsOf(const Project& project, const std::string& id)
{
    LabRecords out;
    auto lab = laboratory::workspaceOf(project);
    if (!lab) {
        out.error = lab.message();
        return out;
    }
    std::set<std::string> studies;
    for (const auto& study : lab.value().studies)
        for (const auto& link : study.models)
            if (link.kind == "matter-architecture" && link.id == id) {
                studies.insert(study.id);
                out.studies.push_back(study.id);
                out.datasets += study.datasets.size();
                break;
            }
    std::set<std::string> calibrations;
    for (const json& c : lab.value().calibrations)
        if (studies.count(c.value("study", std::string()))) {
            calibrations.insert(c.value("id", std::string()));
            out.calibrations.push_back(c.value("id", std::string()));
        }
    for (const json& v : lab.value().validations)
        if (calibrations.count(v.value("calibration", std::string())))
            out.validations.push_back({{"id", v.value("id", std::string())}, {"calibration", v.value("calibration", std::string())},
                                       {"status", v.value("status", std::string())}});
    return out;
}

// Optimization problems whose adapter is the architecture's, and their runs.
std::pair<std::vector<std::string>, size_t> optimizationsOf(const Project& project, const std::string& id)
{
    const optimization::OptimizationWorkspace w = optimization::workspaceOf(project);
    std::vector<std::string> problems;
    for (const auto& p : w.problems)
        if (p.adapterId == "matter" && p.adapterConfig.value("architecture", std::string()) == id)
            problems.push_back(p.id);
    size_t runs = 0;
    for (const auto& r : w.runs)
        if (std::find(problems.begin(), problems.end(), r.problem.value("id", std::string())) != problems.end())
            ++runs;
    return {problems, runs};
}

// A property through a region's thickness (s from 0 to 1): a graded region's mass and its effective values
// in a comparison are the mean over the thickness, not the value at one point (REQ-CHAT-20261128-050: the
// mid-thickness of a field measured from the nearest face is its extreme). Midpoint rule on 64 points: exact
// for a constant and for a profile linear on each half, second order otherwise.
matter::ResolvedProperty meanThrough(const matter::Architecture& a, const matter::FunctionalRegion& r, const std::string& key,
                                     const MaterialLibrary& library)
{
    constexpr int n = 64;
    matter::ResolvedProperty mean = matter::resolve(a, r, key, 0.5, library);
    if (!mean.ok() || !std::isfinite(mean.value))
        return mean;
    double sum = 0.0;
    for (int i = 0; i < n; ++i) {
        const matter::ResolvedProperty p = matter::resolve(a, r, key, (i + 0.5) / n, library);
        if (!p.ok() || !std::isfinite(p.value))
            return p;
        sum += p.value;
    }
    mean.value = sum / n;
    return mean;
}

}  // namespace

json architectureWorkspace(const matter::Workspace& workspace, const Project& project, const std::string& id)
{
    const matter::Architecture* found = workspace.find(id);
    if (!found)
        return json(nullptr);
    const matter::Architecture& a = *found;
    const auto issues = matter::validate(a, &project);
    size_t missingMaterials = 0, errors = 0;
    for (const auto& i : issues) {
        missingMaterials += i.code == "unknown-material" ? 1 : 0;
        errors += i.severity == "error" ? 1 : 0;
    }
    // What the architecture holds.
    std::map<std::string, int> featureKinds;
    std::set<std::string> families;
    for (const auto& f : a.features) {
        ++featureKinds[f.kind];
        if (!f.family.empty())
            families.insert(f.family);
    }
    size_t composed = 0, withMaterial = 0, oriented = 0;
    for (const auto& r : a.regions) {
        composed += r.composition.constituents.empty() ? 0 : 1;
        withMaterial += r.materialId.empty() && r.composition.constituents.empty() ? 0 : 1;
        oriented += r.orientation ? 1 : 0;
    }
    for (const auto& f : a.features)
        oriented += f.orientation ? 1 : 0;
    size_t layers = 0;
    for (const auto& s : a.stacks)
        layers += s.layers.size();
    size_t processUsers = 0;
    for (const auto& r : a.regions)
        processUsers += r.process.empty() ? 0 : 1;
    const matter::ManufacturabilityReport m = matter::manufacturabilityReport(a);
    const json transfers = transferStatus(a, project);
    const int stale = transfers.value("stale", 0);  // the transfers whose detailed model has changed since
    const LabRecords lab = labRecordsOf(project, id);
    const auto [problems, runs] = optimizationsOf(project, id);
    size_t revised = 0;
    for (const auto& h : a.history)
        revised += h.reason == "original" || h.reason.empty() ? 0 : 1;
    const std::vector<std::string> derived = matter::revisionsDerivedFrom(workspace, id);
    // The laboratory's validation records say "validated within uncertainty", "not validated" or "not assessed (...)"
    // (LaboratoryStudies.cpp); a validated record was counted as open until the flagship demonstration's conclusion
    // showed it (REQ-CHAT-20261128-112). The shorter words are kept for records written by other tools.
    size_t failedValidations = 0, passedValidations = 0;
    for (const json& v : lab.validations) {
        const std::string s = v.value("status", std::string());
        failedValidations += s == "not validated" || s == "failed" || s == "inconsistent" || s == "rejected" ? 1 : 0;
        passedValidations += s == "validated within uncertainty" || s == "passed" || s == "consistent" || s == "validated" ? 1 : 0;
    }

    json items = json::array();
    const auto status = [](bool done, bool attention = false) { return attention ? "attention" : done ? "done" : "open"; };
    items.push_back(entry("architecture", "Material architecture", status(!a.regions.empty()),
                          {{"regions", a.regions.size()}, {"representation", a.representation}, {"families", families}},
                          where("Matter", "Regions", "MatterService.SetArchitecture")));
    items.push_back(entry("geometry", "Geometry hierarchy", status(!a.features.empty() || !a.stacks.empty() || !a.references.empty()),
                          {{"features", featureKinds}, {"stacks", a.stacks.size()}, {"layers", layers}, {"level", a.level}, {"references", a.references.size()}},
                          where("Matter", "Stack", "MatterService.EvaluateArchitecture hierarchy, elements")));
    items.push_back(entry("constituents", "Constituent materials", status(withMaterial > 0, missingMaterials > 0),
                          {{"regionsWithMaterial", withMaterial}, {"composed", composed}, {"unknownMaterials", missingMaterials}},
                          where("Matter", "Regions", "MatterService.SetArchitecture (the editor's Regions tab)")));
    items.push_back(entry("interfaces", "Interfaces", status(!a.interfaces.empty()), {{"interfaces", a.interfaces.size()}},
                          where("Matter", "Stack", "MatterService.SetArchitecture (the editor's Interfaces tab)")));
    items.push_back(entry("fields", "Grading and orientation fields", status(!a.fields.empty() || !a.materialFields.empty() || oriented > 0),
                          {{"propertyFields", a.fields.size()}, {"materialFields", a.materialFields.size()}, {"oriented", oriented}},
                          where("Matter", "Regions", "MatterService.EvaluateArchitecture anisotropy (the editor's Material Fields tab)")));
    items.push_back(entry("properties", "Physical properties", status(withMaterial > 0, missingMaterials > 0),
                          {{"origins", "MatterService.EvaluateArchitecture origins"}, {"regions", a.regions.size()}},
                          where("Matter", "Regions", "MatterService.GetEffectiveProperties")));
    items.push_back(entry("process", "Manufacturing process", status(!a.processes.empty()), {{"processes", a.processes.size()}, {"regionsMade", processUsers}},
                          where("Matter", "Manufacture", "MatterService.CheckManufacturability")));
    items.push_back(entry("solvers", "Solver selection", status(!a.stacks.empty() || !a.features.empty()),
                          {{"stackAnalyses", a.stacks.empty() ? json("none: no stack") : json("laminate, modes, thermal, harvester and the 3D analyses")},
                           {"cellAnalyses", a.features.empty() ? json("none: no feature") : json("microstructure, homogenize, scale-separation, transfer")}},
                          where("Matter", "Analyze", "MatterService.GetMatterCapabilities, CheckStackCompatibility")));
    items.push_back(entry("multiscale", "Multiscale analysis", status(!a.transfers.empty(), stale > 0), {{"transfers", a.transfers.size()}, {"stale", stale}},
                          where("Material Scales", "", "MatterService.EvaluateArchitecture homogenize, transfer")));
    items.push_back(entry("optimization", "Optimization", status(!problems.empty()), {{"problems", problems}, {"runs", runs}},
                          where("Optimization Studio", "", "OptimizationService (adapter \"matter\")")));
    items.push_back(entry("experiment", "Experimental data", status(lab.datasets > 0), {{"studies", lab.studies}, {"datasets", lab.datasets}},
                          where("Laboratory", "", "LaboratoryService.ImportDataset")));
    items.push_back(entry("calibration", "Calibration", status(!lab.calibrations.empty()), {{"calibrations", lab.calibrations}},
                          where("Laboratory", "", "LaboratoryService.Calibrate, AcceptCalibration, ApplyCalibration")));
    items.push_back(entry("validation", "Validation", status(passedValidations > 0, failedValidations > 0), {{"validations", lab.validations}},
                          where("Laboratory", "", "LaboratoryService.Validate")));
    items.push_back(entry("visualization", "Visualization", status(!a.stacks.empty() || !a.features.empty()),
                          {{"views", "the stack view, and the internal architecture of each feature in the visualization workspace"}},
                          where("Matter", "3D View", "MatterService.GetMaterialView, EvaluateArchitecture visualization")));
    items.push_back(entry("history", "Revision history", status(revised > 0 || !derived.empty()),
                          {{"records", a.history.size()}, {"revisions", revised}, {"derived", derived}, {"parent", a.parent}},
                          where("Matter", "History", "MatterService.DeriveArchitectureRevision, EvaluateArchitecture history")));

    // The guided workflow: the request's fourteen steps.
    const auto item = [&](const std::string& key) -> const json& {
        for (const json& i : items)
            if (i["id"] == key)
                return i;
        return items[0];
    };
    json steps = json::array();
    const auto step = [&](int n, const std::string& key, const std::string& title, const std::string& s, json evidence, json place) {
        json e = entry(key, title, s, std::move(evidence), std::move(place));
        e["step"] = n;
        steps.push_back(std::move(e));
    };
    const bool family = !families.empty() || composed > 0;
    step(1, "family", "Select a material architecture family", family ? "done" : "open",
         {{"families", families}, {"compositions", composed}}, where("Matter", "Regions", "MatterService.EvaluateArchitecture families"));
    step(2, "geometry", "Define or import geometry", item("geometry")["status"], item("geometry")["evidence"], item("geometry")["where"]);
    step(3, "constituents", "Assign constituent materials", item("constituents")["status"], item("constituents")["evidence"], item("constituents")["where"]);
    step(4, "interfaces", "Define interfaces", item("interfaces")["status"], item("interfaces")["evidence"], item("interfaces")["where"]);
    step(5, "fields", "Configure spatial property fields", item("fields")["status"], item("fields")["evidence"], item("fields")["where"]);
    step(6, "process", "Select the manufacturing process", item("process")["status"], item("process")["evidence"], item("process")["where"]);
    {
        std::string s = "open";
        if (!a.processes.empty())
            s = m.status == "feasible" ? "done" : "attention";
        step(7, "manufacturability", "Evaluate manufacturability", s,
             {{"status", m.status}, {"violated", m.count("feature-size", "violated") + m.count("support", "violated") + m.count("geometry", "violated") +
                                                    m.count("access", "violated") + m.count("material", "violated") + m.count("layers", "violated")},
              {"notAssessed", static_cast<int>(std::count_if(m.findings.begin(), m.findings.end(),
                                                               [](const matter::ManufacturabilityFinding& f) { return f.status == "not-assessed"; }))}},
             where("Matter", "Manufacture", "MatterService.EvaluateArchitecture manufacturability"));
    }
    step(8, "analyses", "Select physical analyses", item("solvers")["status"], item("solvers")["evidence"], item("solvers")["where"]);
    if (a.features.empty() && a.regions.end() == std::find_if(a.regions.begin(), a.regions.end(), [](const auto& r) { return r.microstructure.has_value(); }))
        step(9, "multiscale", "Run multiscale calculations where appropriate", "not-applicable",
             {{"reason", "no feature and no region microstructure: nothing below the component scale to homogenize"}}, item("multiscale")["where"]);
    else
        step(9, "multiscale", "Run multiscale calculations where appropriate", item("multiscale")["status"], item("multiscale")["evidence"],
             item("multiscale")["where"]);
    step(10, "optimize", "Optimize the architecture", item("optimization")["status"], item("optimization")["evidence"], item("optimization")["where"]);
    step(11, "measurements", "Import experimental measurements", item("experiment")["status"], item("experiment")["evidence"], item("experiment")["where"]);
    step(12, "calibrate", "Calibrate supported parameters", item("calibration")["status"], item("calibration")["evidence"], item("calibration")["where"]);
    step(13, "validate", "Validate against independent measurements", item("validation")["status"], item("validation")["evidence"],
         item("validation")["where"]);
    step(14, "revision", "Save a new material revision", item("history")["status"], item("history")["evidence"], item("history")["where"]);
    json next = nullptr;
    for (const json& s : steps)
        if (s["status"] == "open" || s["status"] == "attention") {
            next = s;
            break;
        }
    json out = {{"architecture", id},
                {"revision", matter::revision(a)},
                {"errors", errors},
                {"items", items},
                {"steps", steps},
                {"next", next},
                {"note", "read from the project: nothing here runs an analysis or changes the architecture"}};
    if (!lab.error.empty())
        out["laboratory"] = "the project's laboratory could not be read: " + lab.error;
    return out;
}

json comparisonAspects(const matter::Architecture& a, const Project& project)
{
    json rows = json::object();
    json missing = json::array();
    // Geometry.
    std::map<std::string, int> kinds;
    std::set<std::string> families;
    for (const auto& f : a.features) {
        ++kinds[f.kind];
        if (!f.family.empty())
            families.insert(f.family);
        if (f.volumeFraction)
            rows["geometry.volumeFraction." + f.id] = f.volumeFraction->value;
    }
    rows["geometry.regions"] = a.regions.size();
    rows["geometry.features"] = a.features.size();
    for (const auto& [k, n] : kinds)
        rows["geometry.features." + k] = n;
    std::string familyList;
    for (const auto& f : families)
        familyList += (familyList.empty() ? "" : ", ") + f;
    rows["geometry.families"] = familyList;
    rows["geometry.stacks"] = a.stacks.size();
    if (!a.stacks.empty()) {
        rows["geometry.layers"] = a.stacks.front().layers.size();
        rows["geometry.thickness"] = a.stacks.front().thickness();
    }
    // Constituents and effective properties, and the mass of the first stack.
    static const std::vector<std::string> keys{"mechanical.density", "mechanical.youngsModulus", "thermal.thermalConductivity"};
    for (const auto& r : a.regions) {
        std::vector<matter::Constituent> constituents = r.composition.constituents;
        if (constituents.empty() && !r.materialId.empty()) {
            matter::Constituent c;
            c.id = r.materialId;
            c.materialId = r.materialId;
            c.fraction = 1.0;
            constituents.push_back(c);
        }
        for (const auto& c : constituents) {
            if (c.materialId.empty())
                continue;
            for (const std::string& key : keys) {
                const matter::ResolvedProperty p = matter::constituentProperty(c, key, project.materials);
                if (p.ok() && std::isfinite(p.value))
                    rows["constituents." + r.id + "." + c.id + "." + key] = p.value;
            }
        }
        for (const std::string& key : keys) {
            const matter::ResolvedProperty p = meanThrough(a, r, key, project.materials);
            if (p.ok() && std::isfinite(p.value))
                rows["effective." + r.id + "." + key] = p.value;
            else
                missing.push_back("effective." + r.id + "." + key + ": " + p.message);
        }
    }
    if (!a.stacks.empty()) {
        double mass = 0.0;
        bool complete = true;
        for (const auto& l : a.stacks.front().layers) {
            const matter::FunctionalRegion* r = a.region(l.region);
            const matter::ResolvedProperty rho = r ? meanThrough(a, *r, "mechanical.density", project.materials) : matter::ResolvedProperty{};
            if (!r || !rho.ok() || !std::isfinite(rho.value)) {
                complete = false;
                missing.push_back("mass: the density of layer " + l.id + " is not known");
                continue;
            }
            mass += rho.value * l.thickness;
        }
        if (complete)
            rows["mass.perArea"] = mass;
    } else {
        missing.push_back("mass.perArea: no stack");
    }
    // Uncertainty of the stated values.
    const json origins = matter::propertyOrigins(a);
    size_t with = 0, without = 0;
    double largest = 0.0;
    for (const json& v : origins.value("values", json::array())) {
        if (v["uncertainty"].is_number()) {
            ++with;
            const double value = v.value("value", 0.0);
            if (value != 0.0)
                largest = std::max(largest, std::abs(v["uncertainty"].get<double>() / value));
        } else {
            ++without;
        }
    }
    rows["uncertainty.statedValues"] = with + without;
    rows["uncertainty.withUncertainty"] = with;
    rows["uncertainty.withoutUncertainty"] = without;
    if (with > 0)
        rows["uncertainty.largestRelative"] = largest;
    // Agreement with experiment.
    const LabRecords lab = labRecordsOf(project, a.id);
    rows["experiment.studies"] = lab.studies.size();
    rows["experiment.calibrations"] = lab.calibrations.size();
    rows["experiment.validations"] = lab.validations.size();
    std::string verdicts;
    for (const json& v : lab.validations)
        verdicts += (verdicts.empty() ? "" : ", ") + v.value("status", std::string());
    rows["experiment.validationStatus"] = lab.validations.empty() ? std::string("no validation") : verdicts;
    return {{"rows", rows}, {"missing", missing}};
}

}  // namespace resonant::coupling
