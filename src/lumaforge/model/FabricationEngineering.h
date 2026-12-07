// LumaForge's fabrication engineering (REQ-CHAT-20261206-027; RES-LUMA-031, RES-OFAB-001..009;
// docs/lumaforge/FABRICATION_ENGINEERING.md). It brings the shared fabrication libraries to a
// design, consuming them and adding nothing of its own physics:
//   - the library: the built-in device, process, material and replication profiles, the user's
//     library folder (devices/, processes/, materials/, chains/, calibrations/: one JSON profile
//     per file) and the project's own copies, a later source replacing an earlier one of the same
//     id (built-in < user < project), each entry with its origin;
//   - resolveProcess: the process as the chosen device runs it (fabrication/DeviceProfile:
//     effectiveProcess) with the device's calibration applied when it was measured on the chosen
//     material (fabrication/ProcessCalibration), otherwise said;
//   - the replication route: the master made by the process, precompensated for the chain's
//     shrinkage, then copied (fabrication/Replication); the copy's relief simulated by the
//     design's own forward model beside the ideal;
//   - fabrication-aware design: variants of the design that the process makes better (fewer
//     levels; a larger period for a grating or a beam splitter), each re-simulated as designed and
//     as made, beside the original (never substituted silently);
//   - jobs: the design's relief as a job for the device, its preview and preflight
//     (fabrication/FabricationJob), exported, never executed;
//   - calibration: the test artifacts for the process and device, and measurements recorded as
//     new revisions of a calibration (reading measurements from images is the experimental phase's,
//     REQ-CHAT-20261206-028).
#pragma once

#include "DiffractiveDesign.h"
#include "fabrication/DeviceProfile.h"
#include "fabrication/FabricationJob.h"
#include "fabrication/ProcessCalibration.h"
#include "fabrication/ProcessFeasibility.h"
#include "fabrication/Replication.h"
#include "foundation/Result.h"
#include "optics/MaterialProfile.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace lumaforge {

struct FabricationLibrary {
    std::vector<resonant::fabrication::DeviceProfile> devices;
    std::vector<resonant::fabrication::ProcessProfile> processes;
    std::vector<resonant::optics::MaterialProfile> materials;
    std::vector<resonant::fabrication::ReplicationChain> chains;
    std::vector<resonant::fabrication::CalibrationProfile> calibrations;
    std::map<std::string, std::string> origins;  // "<kind>:<id>" -> builtin | user | project
    std::vector<std::string> problems;           // user files that could not be read, with why

    // The built-ins; then `userDirectory` (when it exists); then the project's section and calibrations.
    static FabricationLibrary assemble(const std::filesystem::path& userDirectory, const nlohmann::json& projectSection,
                                       const nlohmann::json& projectCalibrations);
    std::string origin(const std::string& kind, const std::string& id) const;
    nlohmann::json toJson() const;
};

// The kinds of profile: device | process | material | chain | calibration.
const std::vector<std::string>& fabricationProfileKinds();
// Validates a profile of a kind; returns it normalized (as its toJson writes it).
resonant::Result<nlohmann::json> normalizeFabricationProfile(const std::string& kind, const nlohmann::json& profile);
// The project's section and calibrations well formed (every copy a valid profile).
resonant::Status validateFabricationEngineering(const nlohmann::json& section, const nlohmann::json& calibrations);

// Saves a profile into the project's section (its copies; a calibration into `calibrations`),
// replacing one of the same id; a device replacing another becomes its next version (with
// `change`). Returns the saved profile.
resonant::Result<nlohmann::json> saveProjectProfile(nlohmann::json& section, nlohmann::json& calibrations, const std::string& kind,
                                                    const nlohmann::json& profile, const FabricationLibrary& library,
                                                    const std::string& change, const std::string& date);
// Writes a profile to the user library folder (<directory>/<kind>s/<id>.json). Returns the file.
resonant::Result<std::filesystem::path> saveUserProfile(const std::filesystem::path& directory, const std::string& kind,
                                                        const nlohmann::json& profile);

// The project's choice: process, device, material, chain and job settings.
struct FabricationSelection {
    std::string process, device, material, chain;
    nlohmann::json job = nlohmann::json::object();  // JobSettings
    nlohmann::json toJson() const;
};
resonant::Result<FabricationSelection> fabricationSelectionFromJson(const nlohmann::json& j);

struct ResolvedProcess {
    resonant::fabrication::ProcessProfile profile;
    std::optional<resonant::fabrication::DeviceProfile> device;
    std::optional<resonant::optics::MaterialProfile> material;
    double depthPerPass = 0.0;  // from the calibration [m]; 0: unknown
    std::vector<std::string> statements;
    nlohmann::json toJson() const;
};
resonant::Result<ResolvedProcess> resolveProcess(const FabricationLibrary& library, const std::string& process,
                                                 const std::string& device = {}, const std::string& material = {});
// The processes of the library as `resolved` would judge alternatives: the library's processes.
resonant::fabrication::AssessmentNeeds needsOf(const ResolvedProcess& resolved, double maxRoughness = 0.0);

// The replication route: what the chain makes of the master the process makes.
struct ReplicationAssessment {
    FabricationAssessment assessment;              // the copy's figure against the ideal, the process's checks
    resonant::fabrication::ReplicationResult chain;  // the stages, warnings and statements of the master the process makes
    std::vector<std::string> statements;
    nlohmann::json toJson(bool withValues = false) const;
};
resonant::Result<ReplicationAssessment> assessReplication(const DiffractiveDesign& design, const ResolvedProcess& process,
                                                          const resonant::fabrication::ReplicationChain& chain,
                                                          const std::vector<resonant::fabrication::ProcessProfile>& library,
                                                          bool precompensate = true, bool preview = false,
                                                          resonant::compute::ThreadPool* pool = nullptr);

// Fabrication-aware design: the original and its variants, each simulated as designed and as made.
struct FabricationVariant {
    std::string id, label, tradeoff;
    DiffractiveDesign design;
    FabricationAssessment assessment;
    nlohmann::json toJson() const;
};
struct FabricationOptimization {
    std::vector<FabricationVariant> variants;  // the original first
    std::string recommended;                   // the variant with the best figure as made among those the process makes
    double originalIdeal = 0.0;                // the original's ideal figure
    std::vector<std::string> statements;
    nlohmann::json toJson() const;
};
resonant::Result<FabricationOptimization> optimizeForProcess(const DiffractiveDesign& design, const ResolvedProcess& process,
                                                             const std::vector<resonant::fabrication::ProcessProfile>& library,
                                                             bool preview = false, resonant::compute::ThreadPool* pool = nullptr);

// The design's relief as a job for the resolved device; with its preview and preflight.
struct PreparedJob {
    resonant::fabrication::MicroRelief relief;
    resonant::fabrication::FabricationJob job;
    resonant::fabrication::Preflight preflight;
    std::vector<std::string> statements;
    // withValues: the relief's view with its heights (the "view" key; its axes and scale otherwise).
    nlohmann::json toJson(bool withHatch = false, bool withValues = false) const;
};
resonant::Result<PreparedJob> prepareDesignJob(const DiffractiveDesign& design, const ResolvedProcess& process,
                                               const nlohmann::json& settings);
// A calibration artifact as a job (its relief).
resonant::Result<PreparedJob> prepareArtifactJob(const resonant::fabrication::CalibrationArtifact& artifact, const ResolvedProcess& process,
                                                 const nlohmann::json& settings);

// A calibration's next revision with `measurements` (a new calibration when `id` is not in the
// library: it needs the device, process and material).
resonant::Result<resonant::fabrication::CalibrationProfile> recordCalibration(const FabricationLibrary& library, const nlohmann::json& args,
                                                                             const std::string& date);

}  // namespace lumaforge
