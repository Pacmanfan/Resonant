#pragma once

// The Electric Bell in the experimental laboratory (REQ-CHAT-20261128-072, RES-BELL-032, -033):
// the bell's predictions as a laboratory model, so that the laboratory's import, comparison,
// calibration, identifiability and independent validation apply to it unchanged - no second
// framework.
//
//   conversion.electric-bell   the steady harmonic response of a bell system (one of the
//                              project's, by id, or inline, with optional changes by parameter
//                              path for the measured setup) over the drive frequency: the
//                              terminal voltage, the load current or power, or the tip
//                              displacement or velocity (peak amplitudes; the power is the time
//                              average), at the source's stated amplitude and the stated load.
//
// Its parameters are physical properties of the system by parameter path, the ones a
// measurement can inform: the modal damping ratio, the transducer's d31 and permittivity,
// the layers' moduli and the tip mass. A calibration changes them only through an explicit
// new system and revision in the project (LaboratoryService.ApplyCalibration); the measured
// files and the original system are never changed.

#include "coupling/ElectricBell.h"
#include "coupling/LaboratoryModels.h"

#include <map>
#include <string>

namespace resonant::coupling {

inline constexpr const char* kBellLabModel = "conversion.electric-bell";

LabModel bellLaboratoryModel();
Result<std::vector<LabModelParameter>> bellLaboratoryParameters(const nlohmann::json& configuration, const Project& project);
Result<Prediction> predictBellLaboratory(const nlohmann::json& configuration, const std::map<std::string, double>& parameters, const std::vector<double>& axis,
                                         const Project& project);
// The system a configuration names (with its changes applied), and the same with parameter values set.
Result<ElectricBellSystem> bellLaboratorySystem(const nlohmann::json& configuration, const Project& project);
Result<ElectricBellSystem> withBellLaboratoryParameters(const ElectricBellSystem& system, const std::map<std::string, double>& parameters);

}  // namespace resonant::coupling
