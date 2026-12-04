#pragma once

// Field-responsive materials in the Experimental Laboratory (Prompt 36 stage 10,
// REQ-CHAT-20261128-162, RES-FPCM-037..040): the laboratory's own import, comparison,
// calibration, identifiability and independent validation applied to the field-programmable
// materials - no second laboratory. This file adds what a field-responsive material needs on top:
//
// Laboratory models (predictions from the mechanisms of coupling/FpcmMechanisms and the drive of
// coupling/FpcmSwitching, as functions of the material's own parameters):
//   fpcm.induced-strain   a cell's free in-plane strain S1, thickness strain S3 or restrained
//                         biaxial prestress over the voltage across it (RES-FPCM-008);
//                         parameters material:<id>.d31 (S1, prestress) or .d33 (S3)
//   fpcm.shunt-response   the stress amplitude at a stated strain amplitude, or the loss factor, of
//                         a shunted layer over frequency (RES-FPCM-009); parameters
//                         material:<id>.youngsModulus, .d31 and .eps33T (relative)
//   fpcm.switching        the actual voltage of a channel over time after a commanded step,
//                         through the first-order law (RES-FPCM-014); parameter material:<id>.tau
// Configuration keys: "material" (an id of the project's workspace) and the model's own
// ("thickness", "output", "area", "shunt", "strainAmplitude", "from", "to", "stepTime"). The
// stiffness a shunt state determines is never a laboratory parameter: only the material's constants
// are, within half and one and a half times their values.
//
// Characterization of what the mechanisms do not model (characterizeFpcm): a strain-voltage loop
// (the linear fit against the material's slope, the loop's area relative to its span, the widest
// separation of its branches), repeated cycling (the drift per cycle against the model's none, the
// cycle count in the envelope), temperature dependence (the relative temperature coefficient
// against the model's none, each temperature in the envelope) and a switching record (rise and
// settling time, the fitted time constant against the law's). They report; they never change a model.
//
// Synthetic measurements (fpcmSyntheticMeasurement): without samples or test equipment, a file from
// a stated "built" material (`truth`), noise and seed, whose header says provenance synthetic and
// "not a physical measurement"; the laboratory imports it like any file and labels it synthetic.
//
// Calibration (calibratedFpcmRevision): applied, a calibration of an fpcm model creates a calibrated
// copy "<material>-<suffix>" of each material it estimated - its fitted parameters (provenance
// fitted, the standard error as the uncertainty, the calibration as the source), its calibration
// profile (the calibration, its datasets, the revision it produced) - beside the original, which is
// not changed. The copy's status is "validated" only when the laboratory holds a validation of that
// calibration that passed on datasets the calibration did not use and when no dataset of either is
// synthetic; otherwise "calibrated", with a note saying why.

#include "coupling/LaboratoryModels.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kFpcmStrainModel = "fpcm.induced-strain";
inline constexpr const char* kFpcmShuntModel = "fpcm.shunt-response";
inline constexpr const char* kFpcmSwitchingModel = "fpcm.switching";

std::vector<LabModel> fpcmLabModels();
bool isFpcmLabModel(std::string_view id);
Result<std::vector<LabModelParameter>> fpcmLabParameters(const std::string& modelId, const nlohmann::json& configuration, const Project& project);
Result<Prediction> predictFpcmLab(const std::string& modelId, const nlohmann::json& configuration, const std::map<std::string, double>& parameters,
                                  const std::vector<double>& axis, const Project& project);
// The same on a workspace (the studio's evaluations and the synthetic generator).
Result<Prediction> predictFpcmLab(const std::string& modelId, const nlohmann::json& configuration, const std::map<std::string, double>& parameters,
                                  const std::vector<double>& axis, const fpcm::Workspace& workspace);

// {"model" | "kind": hysteresis, cycling, temperature, "configuration", "axis", "truth", "noise"
// (relative to the largest value), "seed", "fileName", the kind's own keys}: {"content", "fileName",
// "label": "synthetic", "statement", "columns"}.
Result<nlohmann::json> fpcmSyntheticMeasurement(const fpcm::Workspace& workspace, const nlohmann::json& spec);

// {"kind": hysteresis | cycling | temperature | switching, "material", and the kind's data arrays}.
Result<nlohmann::json> characterizeFpcm(const fpcm::Workspace& workspace, const nlohmann::json& request);

// A kept calibration of an fpcm model applied (see above). `synthetic` says whether a laboratory
// dataset is synthetic; `validations` are the laboratory's validation records. Returns {"workspace"
// (the materials with the copies), "materialCopies": {original: {id, revision, status, note}},
// "from": {original: revision}}.
Result<nlohmann::json> calibratedFpcmRevision(const Project& project, const nlohmann::json& calibration, const std::vector<nlohmann::json>& validations,
                                              const std::function<bool(const std::string&)>& synthetic, const std::string& suffix,
                                              const std::string& date);

}  // namespace resonant::coupling
