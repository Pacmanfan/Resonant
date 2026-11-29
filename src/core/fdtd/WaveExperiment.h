#pragma once

// A wave experiment: a reference study stored with its project that compares
// what two configurations of a structure do to the same wave.
//
// The experiment is data (the project extension "waveExperiment"): which
// region is simulated, which emitter is the source, where the target region
// lies and how large it is, where the observation region begins, and the
// configurations - each a list of scene objects to show and to hide. It
// holds no result and no expected value: every number comes from running a
// configuration through the full-wave solver (prepare / simulate) and reading
// the run with fdtd::transientMetrics.
#include "fdtd/TransientMetrics.h"

namespace resonant::fdtd {

inline constexpr const char* kWaveExperimentKey = "waveExperiment";

struct WaveConfiguration {
    std::string id, name, role, description;  // role: "reference" or "engineered"
    std::vector<std::string> show, hide;       // scene objects (id or name)
};

struct WaveExperiment {
    std::string id, title, summary;
    std::string region, source, target;        // scene objects (id or name)
    double targetRadius = 0.0;                 // m
    double sourceExclusion = 0.0;              // m
    bool observationHalfSpace = false;
    Vec3 observationOrigin = Vec3::Zero();
    Vec3 observationNormal = Vec3::UnitX();
    Vec3 structureCentre = Vec3::Zero();
    double structureRadius = 0.0;              // m, bounding sphere of the structure
    // Numerical conditions shared by every configuration, so that their runs
    // can be compared cell by cell: the cell size is the wavelength of the
    // signal's highest frequency in the slowest material of ANY configuration
    // divided by `cellsPerWavelength` (0: the project's solver settings are
    // used as they are), and the simulated time is `travelTime` plus the
    // length of the signal (0: the solver settings' duration).
    double cellsPerWavelength = 0.0;
    double travelTime = 0.0;                   // s
    std::vector<WaveConfiguration> configurations;
    std::vector<std::string> fidelity;         // what the model is and leaves out, in sentences
    nlohmann::json design = nlohmann::json::object();

    const WaveConfiguration* find(const std::string& idOrRole) const;
};

// The experiment of a project; a failure says what is missing or wrong.
Result<WaveExperiment> waveExperimentOf(const Project& project);

// A scene object by id, else by name; null when there is none.
const SceneObject* experimentObject(const Project& project, const std::string& reference);

// The visibility every object named by a configuration must have, as
// (object id, visible) pairs; a failure names a missing object.
Result<std::vector<std::pair<Id, bool>>> configurationVisibility(const Project& project, const WaveConfiguration& configuration);
// Applies it to the project directly (tests, scripts; the application uses undoable commands).
Status applyConfiguration(Project& project, const WaveConfiguration& configuration);

// Where the run of this experiment is measured (target, source exclusion, observation region).
Result<MetricsRequest> metricsRequestOf(const Project& project, const WaveExperiment& experiment);

struct WaveRunOptions {
    // Scales the frequency of every emitter and of the signal. The geometry
    // stays as it is, so 0.5 is the same experiment with a structure half as
    // many wavelengths across: with the experiment's cellsPerWavelength rule
    // the cells double in size and the work falls to a sixteenth. It is a
    // different physical case and is recorded with the run.
    double frequencyScale = 1.0;
    // Where the runs are calculated: "project" (the project's solver settings,
    // the default), "cpu", "cuda", or "fastest" - CUDA when a device can hold
    // the problem, the CPU otherwise. An explicit request of the caller, never
    // a silent switch: the backend that ran is recorded with each run. CPU and
    // CUDA runs agree to rounding, not bit for bit.
    std::string backend = "project";
};

// One configuration ready to run: the plan, the grid and what it was made from.
struct PreparedConfiguration {
    WaveConfiguration configuration;
    Prepared prepared;
    FdtdSettings settings;
    acoustics::Medium medium;
    ResultMetadata metadata;
    std::string name;
    double frequencyHz = 0.0;   // of the experiment's source, after scaling
    double amplitudePa = 0.0;   // its amplitude at 1 m
};

// Plans one configuration on a copy of the project (the project itself is not
// changed). A refused plan is a failure with the solver's reason.
Result<PreparedConfiguration> prepareConfiguration(const Project& project, const WaveExperiment& experiment,
                                                   const std::string& configuration, const WaveRunOptions& options = {});

// Prepares and runs one configuration, synchronously.
Result<std::shared_ptr<const FdtdResult>> runConfiguration(const Project& project, const WaveExperiment& experiment,
                                                           const std::string& configuration, const WaveRunOptions& options = {},
                                                           JobContext* context = nullptr);

}  // namespace resonant::fdtd
