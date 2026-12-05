// Programmable structures in the Experimental Laboratory (REQ-CHAT-20261128-141, RES-PGM-044):
// the predictions a measurement of a programmable structure is compared with, per configuration
// and through a transition, from the same models as every other result.
//
//   programmable.transmission      transmitted / incident power to a port over frequency, of one
//                                  configuration's waveguide (plane-wave network)
//   programmable.joint-trajectory  a joint's coordinate over the simulated transition between two
//                                  configurations (its time history, not only its ends)
//   programmable.transition-energy the electrical and switching energy of a transition (one value)
//
// Configuration keys: "structure" (an id stored in the project), "configuration", "ports", "port",
// "wallLosses" (transmission); "from", "to", "joint" (trajectory, energy). The models have no
// adjustable parameters of their own: a calibration adjusts the structure, never the prediction.
// A measurement of a programmable structure records the configuration state during its
// acquisition (`acquisitionState`, `acquisitionTransition`: the acquisition's "programmable"
// object; or, in an imported file's metadata, the lines "structure", "configuration",
// "geometry revision" and "transition: <from> -> <to>"). A comparison with a programmable model
// is refused when the measurement does not say which state it was acquired in, or names another
// configuration, transition or geometry (`checkAcquisition`).
//
// A model link of kind "programmable-structure" records the content key of the structure's design
// and saved configurations, so a changed design or a redefined configuration makes the comparison
// stale; moving the structure between its configurations does not.
#pragma once

#include "coupling/LaboratoryModels.h"
#include "experiments/MeasurementRecord.h"
#include "programmable/ProgrammableStructure.h"

#include <string>
#include <vector>

namespace resonant::coupling {

std::vector<LabModel> programmableLabModels();
Result<Prediction> predictProgrammable(const std::string& modelId, const nlohmann::json& configuration, const std::vector<double>& axis,
                                       const Project& project);
// The configuration state during an acquisition, for a measurement's acquisition["programmable"]:
// the structure, the saved configuration the state equals (or none), the state and its
// geometry, material and topology revisions.
nlohmann::json acquisitionState(const programmable::Structure& structure, const programmable::ConfigurationState& state);
// A measured transition: its two configurations and the state it started from.
nlohmann::json acquisitionTransition(const programmable::Structure& structure, const std::string& from, const std::string& to);
// Whether a measurement was acquired in the state a programmable model predicts (what was checked).
Result<nlohmann::json> checkAcquisition(const experiments::MeasurementRecord& record, const std::string& modelId, const nlohmann::json& configuration,
                                        const Project& project);

// The fingerprint of a structure a model link points to (its design and saved configurations),
// empty when it is gone.
std::string programmableRevision(const Project& project, const std::string& structureId);

}  // namespace resonant::coupling
