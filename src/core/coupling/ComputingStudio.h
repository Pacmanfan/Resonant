#pragma once

// The Physical Computing Studio's core (Prompt 37 sections 15, 16 and 20, REQ-CHAT-20261128-170,
// RES-PHC-072..077, ADR-000304): what the Studio, the automation API and MCP share besides the
// requests themselves (coupling/ComputingRequests).
//
//   modules        the Studio's eleven modules A..K, each naming the sections of the one design
//                  it edits, the request kinds it runs and the existing editors it opens - the
//                  modules are views of the same design, never separate data
//   module table   the rows a module shows: the objects of its sections, read from the design
//   sections       a module's part of a design, and the design with that part replaced (the whole
//                  design is validated afterwards, as always)
//   edits          a design edit for automation: an object of a section set or removed, the task
//                  replaced, or one material-state setting of a configuration (shunts, channel
//                  controls, a snapshot) set at the material's current revision; a device or a
//                  configuration whose physical content changes becomes a new revision chained to
//                  the previous one's key (RES-PHC-005), and so does the design
//   experiments    a laboratory study for a design's configuration with its measurement plan
//                  (excitation, readout, the transfer to estimate), linking the design
//   provenance     what a result rests on: the request, the design and configuration keys, the
//                  material revisions, the model (backend, solver, version, fidelity), the solver
//                  settings and the calibration profiles of the readouts it used
//   export         a result with its provenance as JSON, or its views as CSV
//
// Nothing here computes physics: the requests do, through the existing solvers.

#include "computing/PhysicalComputing.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace resonant::fpcm {
struct Workspace;
}

namespace resonant::coupling {

struct StudioModule {
    std::string id, letter, title, purpose;
    std::vector<std::string> sections;  // top-level sections of the design it edits ("task", "devices", ...)
    std::vector<std::string> requests;  // request kinds it runs (coupling/ComputingRequests)
    std::vector<std::string> editors;   // existing editors it opens: geometry, materials, material-state, resonators, metamaterials, programmable-structures, laboratory
    std::vector<std::string> actions;   // other actions: import, laboratory, acquire, experiment, export
};
const std::vector<StudioModule>& computingStudioModules();
const StudioModule* computingStudioModule(std::string_view id);
nlohmann::json computingStudioModulesJson();

// The sections a design document has (in the order of the format).
const std::vector<std::string>& computingDesignSections();

// The rows of a module's table: {"columns": [...], "rows": [[...], ...]} from a design document.
nlohmann::json computingModuleTable(const nlohmann::json& design, std::string_view module);

// A module's part of a design ({"<section>": value, ...}) and the design with that part replaced.
// Only the module's own sections may be given; the result is a design document (not yet validated).
nlohmann::json computingModuleSections(const nlohmann::json& design, std::string_view module);
Result<nlohmann::json> withComputingModuleSections(const nlohmann::json& design, std::string_view module, const nlohmann::json& sections);

// The designs a document holds: a design itself, or the designs a project file keeps.
Result<std::vector<nlohmann::json>> computingDesignsIn(const nlohmann::json& document);
// A physical network imported into a design (RES-PHC-072): the devices of another design (all, or
// those named) with the configurations, encodings, excitations, readouts and calibrations that
// belong to them. An id the design already uses is refused; the task is left as it is.
Result<nlohmann::json> importComputingNetwork(const nlohmann::json& design, const nlohmann::json& source, const std::vector<std::string>& devices = {});
// A configuration of a device made from a saved configuration of a programmable structure
// (configurationFromProgrammable: the structure's connection states on the couplings whose
// physicalRef names them) and added to the design; the structure is not changed.
Result<nlohmann::json> importProgrammableConfiguration(const nlohmann::json& design, const std::string& device, const nlohmann::json& structure,
                                                       const std::string& configuration, const std::string& id);

// A design edit (RES-PHC-076):
//   {"op": "set", "section": S, "item": {...}}         S a list section: the item with the same id is
//                                                       replaced, else added; "representations" and
//                                                       "operations" are the task's lists
//   {"op": "set", "section": "task", "item": {...}}     the task replaced
//   {"op": "remove", "section": S, "id": "..."}
//   {"op": "material-state", "configuration": "...", "setting": {"region", "cells", "shunt" | "controls" |
//    "snapshot"}}                                       the configuration's setting of the same region and
//                                                       cells replaced (else added), at the material's
//                                                       current revision
// The edited design is read strictly and validated (and checked against the materials when it has a
// material configuration); refused with the first issue. Returns {"design", "changed": [...],
// "revisions": [{"object", "revision", "parentKey"}]}.
Result<nlohmann::json> editComputingDesign(const nlohmann::json& design, const nlohmann::json& edit, const fpcm::Workspace* materials);

// A laboratory study (the laboratory's own study document) for one configuration of a stored design
// and its measurement plan: {"designId", "configuration", "excitation", "readout", "input",
// "output", "id", "name", "objective"}. The excitation and the readout must belong to the
// configuration's device, the input be one of the excitation's channels and the output be read by a
// sensor of the readout. A programmed configuration is planned with its material states (the
// laboratory measures the network the materials program).
Result<nlohmann::json> computingExperimentStudy(const computing::PhysicalComputingDesign& design, const nlohmann::json& spec);

// What a result rests on (RES-PHC-077), from a result of runComputingRequest and its design.
nlohmann::json computingProvenance(const nlohmann::json& result, const computing::PhysicalComputingDesign* design = nullptr);

// A result exported: "json" (the result with its provenance, format resonant.physical-computing-export)
// or "csv" (each view's curves: view, curve, x, y, with the units and the records as comments).
Result<std::string> exportComputingResult(const nlohmann::json& result, std::string_view format, const computing::PhysicalComputingDesign* design = nullptr);

}  // namespace resonant::coupling
