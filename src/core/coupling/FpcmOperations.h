#pragma once

// Field-programmable constitutive materials through the application services (Prompt 36 stage 8,
// REQ-CHAT-20261128-160; RES-FPCM-027..032, ADR-000312): every edit and every evaluation by name,
// with the same validation, envelope and fidelity checks as the core - the studio and an automation
// client cannot bypass an operating limit or a model's restriction, because they call the same
// functions.
//
// Edits ({"operation", ...}) return the changed workspace; it validates (fpcm::Workspace::validate)
// or the edit is refused:
//   setMaterial {"item"}               removeMaterial {"id"} (refused while a region uses it)
//   setChannel {"item"}                removeChannel {"id"} (refused while an electrode drives it)
//   setRegion {"item"}                 removeRegion {"id"} (with its snapshots)
//   addElectrode {"region", "item"}    removeElectrode {"region", "id"}
//   segmentElectrodes {"region", "input", "minimum", "maximum", "prefix"}: one top electrode and one
//                      channel per cell, and a full bottom ground electrode
//   saveState {"region", "configuration", "id", "kind": commanded, "frequency"}: a commanded snapshot
//   removeState {"id"}
//
// A configuration names what every cell is commanded to (RES-FPCM-017):
//   {"snapshot": id} | {"uniform": {"controls", "shunt"}} | {"cells": [{"controls", "shunt"}, ...]}
//   | {"base": command, "areas": [{"x0", "y0", "x1", "y1", "command"}]} (cells whose centre lies in an
//   area take its command) | {"graded": {"control", "field": property field, "base"}}
//   | {"fromField": {"voltages": {channel: V}}} (the cells' equivalent voltages from the solved field)
//   | {"lens": {"plate", "axisOffset", "halfAperture", "contrast"}} (each cell's shunt from the lens law, RES-FPCM-033)
//   with "region" and "frequency".
//
// Evaluations ({"operation", "workspace" (inline) | the project's, ...}) change nothing:
//   describe      validity, materials with revisions and calibration, regions, channels, stale snapshots
//   mechanism     {"material"}: the constitutive model, state variables, controls, changes with their
//                 kinds and relations, the operating envelope, the fidelity and what is missing
//   respond       {"material", "controls", "thickness", "area", "frequency", "shunt"}: one cell's response
//   field         {"region", "voltages", "settings"}: the solved control field (RES-FPCM-010, -011)
//   properties    {"configuration"}: the property maps (RES-FPCM-017..019)
//   wave          {"configuration", "plate", "source", "targets", "frequency"}: the plate's field
//   compare       {"baseline", "configuration", "plate", "source", "targets", "search", "frequency"}
//   sweep         {"configuration", "plate", "source", "targets", "frequencies"}: target energies
//   simulate      {"voltages", "configuration", "plate", "source", "targets", "frequency", "settings"}:
//                 the coupled chain, each coupling stated
//   inverseDesign {"region", "plate", "source", "targets", "frequency", "objective", "choices",
//                 "budget", "algorithm", "seed"}: the optimization framework's adapter
//   sensitivity   {"configuration", "plate", "source", "target", "frequency", "alternatives"}
//   transition    {"material", "drive", "from", "to", "duration"} or {"region", "fromState", "toState",
//                 "duration"}: a channel step, or the change between two snapshots
//   cycle         {"material", "drive", "amplitude", "frequency", "cycles", "thermalResistance"}
//   uncertainty   {"material", "input", "property", "component", "samples", "seed"}
//   validation    {"material"}: calibration, parameters with provenance and uncertainty, the envelope,
//                 the validation status, stale snapshots, the reference tests
//   scene         the datasets of the visualization engine (coupling/FpcmVisualization.h)
//   export        {"evaluations": [...]}: a report document with the workspace and the results
//   lens          {"region", "plate", "frequency", "profile": {"axisOffset", "halfAperture", "contrast"}}: the lens law's
//                 cells (coupling/FpcmLens, RES-FPCM-033)
//   lensStudy     {"design": changes to the reference design}: EPEWL-1, the electrically programmable elastic-wave
//                 lens (RES-FPCM-033..036), as a job too

#include "coupling/FpcmPropertyFields.h"
#include "coupling/FpcmWaves.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

namespace resonant {
class Project;
class JobContext;
}

namespace resonant::coupling {

inline constexpr const char* kFpcmReportFormat = "resonant.fpcm-report";

nlohmann::json fpcmCatalog();
Result<fpcm::Workspace> editFpcm(const fpcm::Workspace& workspace, const nlohmann::json& edit);
// The workspace a request works on: "workspace" (inline) or the project's.
Result<fpcm::Workspace> requestedWorkspace(const nlohmann::json& request, const Project* project);
Result<FpcmConfiguration> configurationFromJson(const fpcm::Workspace& workspace, const nlohmann::json& j);
Result<FpcmShunt> shuntFromJson(const nlohmann::json& j);
// One evaluation; `context` (optional) reports progress and is checked for cancellation between solves.
Result<nlohmann::json> evaluateFpcm(const nlohmann::json& request, const Project* project, JobContext* context = nullptr);

}  // namespace resonant::coupling
