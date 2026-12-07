// LumaForgeService's fabrication engineering operations (REQ-CHAT-20261206-027, RES-LUMA-031,
// RES-LUMA-037): thin JSON over FabricationEngineering.h and the shared fabrication libraries.
// Lengths in metres. The process, device and material default to the project's selection
// (fabrication.select), the process then to the design's.
//
//   fabrication.library      every device, process, material, replication chain and calibration
//                            profile with its origin (builtin, user, project)
//   fabrication.processes    the process profiles (as fabrication.library lists them)
//   fabrication.save         a profile kept in the project or the user's library {kind, profile,
//                            scope: project | user, change?}
//   fabrication.selection    the project's choice; fabrication.select changes it
//   fabrication.resolve      the process as the device runs it, its calibration applied
//   fabrication.feasibility  a design's relief judged against the resolved process, as made
//                            against ideal {design?, process? | profile?, device?, material?,
//                            roughness?, preview?, values?}
//   fabrication.optimize     the design's variants the process makes better, each re-simulated
//   replication.chains       the replication chains
//   replication.assess       the copy of the master the process makes, simulated against ideal
//   jobs.prepare             the design's relief (or a calibration artifact) as a job: preview
//                            and preflight; jobs.export writes it (never executes it)
//   calibration.artifacts    the test structures for the process and device (eleven since phase 7)
//   calibration.record       measurements as the next revision of a calibration (the laboratory's
//                            calibration.run and calibration.apply record a run and apply it,
//                            LaboratoryOperations.h)
#pragma once

#include "LumaForgeService.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace lumaforge {

struct FabricationContext {
    bool hasProject = false;
    nlohmann::json projectDesign;                                // the open diffractive project's design (null: none)
    nlohmann::json section = nlohmann::json::object();          // the project's fabricationEngineering
    nlohmann::json calibrations = nlohmann::json::array();      // the project's calibrations
    std::filesystem::path userDirectory;                         // the user's library folder (empty: none)
};

struct FabricationUpdate {
    bool changed = false;  // the project's section or calibrations changed
    nlohmann::json section, calibrations;
};

const std::vector<OperationInfo>& fabricationOperations();

std::optional<resonant::Result<nlohmann::json>> fabricationOperation(const std::string& operation, const nlohmann::json& arguments,
                                                                     const FabricationContext& context, FabricationUpdate& update);

}  // namespace lumaforge
