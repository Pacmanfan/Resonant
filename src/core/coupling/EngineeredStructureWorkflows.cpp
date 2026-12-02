#include "coupling/EngineeredStructureWorkflows.h"

#include "coupling/EngineeredStructureAnalyses.h"
#include "foundation/Log.h"
#include "functional/FunctionalStudy.h"
#include "project/Project.h"

namespace resonant::coupling {

using json = nlohmann::json;
using automation::ActionContext;

namespace {

// Metric keys contain dots ("gap.relativeWidth"); a workflow reference walks dots as a path, so the same
// values are also given under keys with underscores ("gap_relativeWidth").
json underscored(const functional::Values& metrics)
{
    json out = json::object();
    for (const auto& [key, value] : metrics) {
        std::string k = key;
        for (char& c : k)
            if (c == '.')
                c = '_';
        out[k] = value;
    }
    return out;
}

const char* kDesignWorkflow = R"json({
  "format": "resonant.workflow", "version": 1,
  "id": "acoustic.metamaterial-design", "workflowVersion": "1", "category": "acoustics",
  "name": "Acoustic metamaterial: unit cell, band gap, finite structure, focusing lens",
  "description": "The guided design of an engineered acoustic structure: a unit cell of rods in air and its band structure with the gap along the propagation direction; a finite slab of that cell in the full-wave solver, with the reflected, transmitted and remaining energy; a graded lens of the same rods and the energy it concentrates in a target region against the run without it. Every number is computed; the checks fail the workflow when the structure does not do what it is designed for.",
  "requires": [], "expectedSeconds": 30, "docs": ["opt.engineered-wave-structures", "opt.metamaterials"],
  "parameters": [
    {"id": "latticeConstant", "label": "Lattice constant", "type": "number", "default": 0.02, "unit": "m"},
    {"id": "rodRadius", "label": "Rod radius", "type": "number", "default": 0.008, "unit": "m"},
    {"id": "cells", "label": "Cells of the finite slab", "type": "integer", "default": 4, "unit": ""},
    {"id": "lensFrequency", "label": "Operating frequency of the lens", "type": "number", "default": 5000, "unit": "Hz"}
  ],
  "steps": [
    {"id": "cell", "action": "functional.define", "params": {"structure": {
        "id": "wf-crystal", "name": "Sonic crystal (unit cell)", "domains": ["acoustic"],
        "analysis": {"kind": "acoustic.periodic-bands", "settings": {
          "cell": {"id": "cell", "name": "Rod in air", "lattice": {"kind": "square", "a": 0.02}, "matrixMaterial": "mat-air",
                   "regions": [{"id": "inclusion", "role": "inclusion", "treatment": "material", "material": "mat-steel",
                                "shape": {"kind": "circle", "centre": [0.01, 0.01, 0.0], "radius": 0.006}}]},
          "parameters": {"lattice.a": "${latticeConstant}", "region/inclusion/radius": "${rodRadius}"},
          "harmonics": 6, "bands": 4, "pointsPerSegment": 12}}}}},
    {"id": "bands", "action": "functional.analyze", "params": {"structure": "wf-crystal"}, "dependsOn": ["cell"]},
    {"id": "gap", "action": "workflow.check", "params": {"value": "${steps.bands.values.gap_directional_relativeWidth}", "min": 0.05,
        "message": "the cell has no gap along the propagation direction: enlarge the rods"}},
    {"id": "slab", "action": "functional.define", "params": {"structure": {
        "id": "wf-slab", "name": "Finite slab of the crystal", "domains": ["acoustic"],
        "analysis": {"kind": "acoustic.structure-transmission", "settings": {
          "structure": {"id": "slab", "name": "Slab", "counts": ["${cells}", 1, 1], "periodicity": "finite",
                        "cell": {"id": "cell", "name": "Rigid rod in air", "lattice": {"kind": "square", "a": 0.02}, "matrixMaterial": "mat-air",
                                 "regions": [{"id": "inclusion", "role": "inclusion", "treatment": "rigid", "material": "",
                                              "shape": {"kind": "circle", "centre": [0.01, 0.01, 0.0], "radius": 0.006}}]}},
          "parameters": {"lattice.a": "${latticeConstant}", "region/inclusion/radius": "${rodRadius}"},
          "frequenciesHz": ["${steps.bands.values.gap_directional_centre}"], "pointsPerWavelength": 16}}}}, "dependsOn": ["bands"]},
    {"id": "transmission", "action": "functional.analyze", "params": {"structure": "wf-slab"}, "dependsOn": ["slab"]},
    {"id": "stopped", "action": "workflow.check", "params": {"value": "${steps.transmission.values.transmission_mean}", "max": 0.05,
        "message": "the finite slab transmits more than 5 % at the centre of the gap: add cells"}},
    {"id": "balance", "action": "workflow.check", "params": {"value": "${steps.transmission.values.energy_balanceVerified}", "min": 1,
        "message": "the energy balance of the full-wave run is not verified"}},
    {"id": "lens", "action": "functional.define", "params": {"structure": {
        "id": "wf-lens", "name": "Graded rod lens", "domains": ["acoustic"],
        "analysis": {"kind": "acoustic.structure-focusing", "settings": {
          "lens": {"kind": "graded-index", "latticeConstant": 0.01, "rows": 15, "columns": 6, "maxRadius": 0.0035, "minRadius": 0.0015,
                   "background": "mat-air", "origin": [0.05, -0.075, 0.0]},
          "frequencyHz": "${lensFrequency}", "cellSize": 0.00125, "regionMin": [0.0, -0.11, 0.0], "regionMax": [0.28, 0.11, 0.0],
          "source": "plane", "sourcePosition": [0.02, 0.0, 0.0],
          "target": {"shape": "circle", "centre": [0.15, 0.0], "radius": 0.012},
          "reference": {"shape": "circle", "centre": [0.15, 0.09], "radius": 0.012}}}}}},
    {"id": "focus", "action": "functional.analyze", "params": {"structure": "wf-lens"}, "dependsOn": ["lens"]},
    {"id": "concentrated", "action": "workflow.check", "params": {"value": "${steps.focus.values.focus_gain}", "min": 1.2,
        "message": "the lens does not raise the energy density in the target over the run without it"}},
    {"id": "report", "action": "report.html", "params": {"path": "metamaterial-design.html", "title": "Acoustic metamaterial: cell, slab and lens",
        "sections": [{"heading": "Unit cell: band structure", "data": "${steps.bands.metrics}"},
                     {"heading": "Finite slab: transmission and energy", "data": "${steps.transmission.metrics}"},
                     {"heading": "Graded lens: focusing measures", "data": "${steps.focus.metrics}"}]}}
  ],
  "outputs": ["steps.bands.values.gap_directional_centre", "steps.transmission.values.transmission_mean", "steps.focus.values.focus_gain"]
})json";

}  // namespace

void registerEngineeredStructureActions(automation::ActionRegistry& registry)
{
    registry.add({"functional.define", "functional", "Add or replace a functional structure of the project (one undoable change)",
                  {{"structure", "a functional-structure document (id, name, domains, analysis with its settings, parameters, ...)"}},
                  {"id", "analysis", "issues"}},
                 [](ActionContext& c, const json& p) -> Result<json> {
                     using R = Result<json>;
                     if (!p.contains("structure") || !p["structure"].is_object())
                         return R::failure("functional.define needs a 'structure' document");
                     json document = p["structure"];
                     document["format"] = functional::kFormat;
                     document["version"] = functional::kVersion;
                     auto structure = functional::FunctionalStructure::fromJson(document);
                     if (!structure)
                         return R::failure(structure.message());
                     json issues = json::array();
                     for (const functional::Issue& i : functional::validateStructure(structure.value(), c.project))
                         issues.push_back({{"field", i.field}, {"message", i.message}});
                     auto existing = functional::structuresOf(c.project);
                     if (!existing)
                         return R::failure(existing.message());
                     std::vector<functional::FunctionalStructure> all = existing.value();
                     bool replaced = false;
                     for (functional::FunctionalStructure& s : all)
                         if (s.id == structure.value().id) {
                             s = structure.value();
                             replaced = true;
                         }
                     if (!replaced)
                         all.push_back(structure.value());
                     functional::storeStructures(c.project, all);
                     return json{{"id", structure.value().id}, {"analysis", structure.value().analysis.kind}, {"issues", issues}, {"replaced", replaced}};
                 });
    registry.add({"functional.analyze", "functional", "Run the analysis of a functional structure and return its metrics",
                  {{"structure", "structure id (default: the first)"}, {"model", "model id (default: the analysis's first)"},
                   {"set", "free parameter values to use: {\"<id>\": <number>}"}},
                  {"metrics", "values", "model", "fidelity", "warnings"}},
                 [](ActionContext& c, const json& p) -> Result<json> {
                     using R = Result<json>;
                     auto all = functional::structuresOf(c.project);
                     if (!all)
                         return R::failure(all.message());
                     if (all.value().empty())
                         return R::failure("the project has no functional structure");
                     functional::FunctionalStructure structure = all.value().front();
                     if (p.contains("structure")) {
                         if (!p["structure"].is_string())
                             return R::failure("functional.analyze: 'structure' must be a structure id");
                         const std::string id = p["structure"].get<std::string>();
                         bool found = false;
                         for (const functional::FunctionalStructure& s : all.value())
                             if (s.id == id) {
                                 structure = s;
                                 found = true;
                             }
                         if (!found)
                             return R::failure("the project has no functional structure '" + id + "'");
                     }
                     const json set = p.value("set", json::object());
                     for (auto it = set.begin(); it != set.end(); ++it) {
                         functional::Parameter* q = structure.parameter(it.key());
                         if (!q || q->kind != functional::ParameterKind::Free || !it.value().is_number())
                             return R::failure("functional.analyze: '" + it.key() + "' is not a free parameter with a number");
                         q->value = it.value().get<double>();
                     }
                     auto outcome = functional::evaluateStructure(structure, c.project, functional::AnalysisRegistry::instance(),
                                                                  p.value("model", std::string()), c.job);
                     if (!outcome)
                         return R::failure(outcome.message());
                     json metrics = json::object();
                     for (const auto& [key, value] : outcome.value().metrics)
                         metrics[key] = value;
                     return json{{"structure", structure.id}, {"analysis", structure.analysis.kind}, {"metrics", metrics},
                                 {"values", underscored(outcome.value().metrics)}, {"model", outcome.value().modelId},
                                 {"fidelity", outcome.value().details.value("fidelity", json(nullptr))}, {"warnings", outcome.value().warnings},
                                 {"assumptions", outcome.value().assumptions}};
                 });
}

void registerEngineeredStructureWorkflows(automation::WorkflowLibrary& library)
{
    auto w = automation::workflowFromJson(json::parse(kDesignWorkflow));
    if (!w) {
        logError("automation", "the metamaterial design workflow is invalid: " + w.message());
        return;
    }
    library.add(w.take(), "built-in");
}

}  // namespace resonant::coupling
