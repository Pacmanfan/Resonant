#pragma once

// The energy harvester in the experimental laboratory (Prompt 33 stage 7, REQ-CHAT-20261128-120; RES-REH-039..042): the
// device's predictions as the laboratory model "acoustic.energy-harvester" (coupling/LaboratoryModels), so that the
// laboratory's existing workflow applies to a harvester without a second one - imports that keep the original file and
// its SHA-256 with the instrument, sampling, calibration, units, uncertainty, sensor location, excitation, environment
// and references; comparisons that weigh both uncertainties with their residuals; calibration of physical parameters
// with their identifiability; validation on data that was not used to calibrate; a calibration applied only as a new
// device and revision.
//
//   acoustic.energy-harvester   the coupled steady response of a device (the project's, by id or by revision, or inline,
//                               with optional changes by parameter path for the measured setup: a load, the incident
//                               amplitude) over the drive frequency:
//                               - voltage, current, power: at the load (peak amplitudes; the power time-averaged);
//                               - displacement, velocity, acceleration: of the cantilever's tip (an accelerometer reads
//                                 omega^2 times the deflection);
//                               - cavity-pressure: a probe microphone in the Helmholtz cavity;
//                               - incident-pressure: the reference microphone's incident wave at the aperture, device
//                                 absent;
//                               - impedance: the electrical impedance at the terminals, |V_oc / I_sc| of the linear device
//                                 (what an impedance analyzer measures with the sound off).
//                               A temperature is not an output: the model has no thermal state (the measurement records
//                               it as an environmental condition).
//
// Its parameters are the physical properties a measurement can inform, by parameter path: the cantilever's modal damping,
// the transducer's d31 and permittivity, the layers' moduli and the Helmholtz cavity's effective length. The setup's
// values (the load, the incident amplitude) are the configuration's changes, never calibrated.

#include "coupling/EnergyHarvester.h"
#include "coupling/LaboratoryModels.h"

#include <map>
#include <string>
#include <vector>

namespace resonant {
class Project;
}

namespace resonant::coupling {

inline constexpr const char* kHarvesterLabModel = "acoustic.energy-harvester";

LabModel harvesterLaboratoryModel();
Result<std::vector<LabModelParameter>> harvesterLaboratoryParameters(const nlohmann::json& configuration, const Project& project);
Result<Prediction> predictHarvesterLaboratory(const nlohmann::json& configuration, const std::map<std::string, double>& parameters,
                                              const std::vector<double>& frequencies, const Project& project);
// The device a configuration names (with the setup's changes applied), and the same with parameter values set.
Result<HarvesterDevice> harvesterLaboratoryDevice(const nlohmann::json& configuration, const Project& project);
Result<HarvesterDevice> withHarvesterLaboratoryParameters(const HarvesterDevice& device, const std::map<std::string, double>& parameters);

// What the laboratory's records say about a device against experiment (RES-REH-042): the calibrations and validations of
// the harvester model whose configuration names it, and the status that follows - "unvalidated against experiment" when
// no independent validation exists, and never "validated against experiment" from synthetic or simulated data.
struct HarvesterValidationStatus {
    std::string status;  // unvalidated against experiment | calibrated, not independently validated | validated against
                         // synthetic data only (not experimental) | validated against experiment | not consistent with experiment
    std::vector<nlohmann::json> calibrations, validations;  // the records' summaries (id, datasets, provenance, status)
    nlohmann::json toJson() const;
};
HarvesterValidationStatus harvesterValidationStatus(const Project& project, const std::string& deviceId);

}  // namespace resonant::coupling
