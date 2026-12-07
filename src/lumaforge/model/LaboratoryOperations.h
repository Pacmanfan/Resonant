// LumaForgeService's laboratory operations (REQ-CHAT-20261206-028, RES-LUMA-032, RES-LUMA-033,
// RES-OFAB-009, RES-OFAB-010): thin JSON over LumaLaboratory.h, optics/OpticalMeasurement and
// fabrication/ProcessCalibration. Lengths in metres, angles in radians.
//
//   experiment.create     a design experiment of the open project: its design as it is and the
//                         forward simulation's prediction {name?, notes?, conditions?,
//                         processSettings?, fabricationDate?, job?, predict?}
//   experiment.list       the project's experiments {kind?}
//   experiment.get        one experiment {id, revision?} (an earlier revision from its history)
//   experiment.update     a new revision with changed fields {id, changes: {name, notes, status,
//                         fabricationDate, processSettings, conditions, job, material, process,
//                         device, calibration}, summary?}
//   experiment.compare    two experiments side by side {a, b}
//   experiment.report     the report as markdown or html {id, format?}; with {directory} written
//                         there (<name>.md or .html, and the record as .json)
//   measurement.import    a file into an experiment {experiment, path | data (base64) + fileName,
//                         kind?, provenance, pixelPitch?, channel?, decodeSrgb?, role?, z?,
//                         conditions?, caption?, note?}
//   measurement.analyze   an analysis recorded in the experiment {experiment, kind: image | orders
//                         | beam | focus | reconstruction | spectrum | scalar, measurement?,
//                         frames?, settings?, record?: true}
//   calibration.run       a calibration artifact made and measured, as a calibration experiment
//                         with its deviation analysis {artifact, process?, device?, material?,
//                         pitch?, wavelength?, parameters?, job?, date?, by?, method?, note?, steps,
//                         files?, name?}
//   calibration.analyze   a calibration experiment's deviations, revised with new steps {experiment,
//                         steps?, method?, note?}
//   calibration.apply     the run's measurements as the next revision of the calibration of its
//                         device, process and material {experiment, id?, name?, scope?}
#pragma once

#include "FabricationOperations.h"
#include "LumaProject.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace lumaforge {

struct LaboratoryContext {
    const LumaProject* project = nullptr;    // the open project (experiments are kept in it); null: none
    std::filesystem::path userDirectory;     // the user's fabrication library folder
    resonant::compute::ThreadPool* pool = nullptr;
};

struct LaboratoryUpdate {
    bool changed = false;                       // the project's experiments changed
    nlohmann::json experiments;                 // then: all of them
    std::map<std::string, std::string> blobs;   // files the project gains
    FabricationUpdate fabrication;              // calibration.apply into the project
};

const std::vector<OperationInfo>& laboratoryOperations();

std::optional<resonant::Result<nlohmann::json>> laboratoryOperation(const std::string& operation, const nlohmann::json& arguments,
                                                                    const LaboratoryContext& context, LaboratoryUpdate& update);

// The project with the update applied.
void applyLaboratoryUpdate(LumaProject& project, const LaboratoryUpdate& update);

}  // namespace lumaforge
