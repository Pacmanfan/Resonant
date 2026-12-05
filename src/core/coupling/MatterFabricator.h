#pragma once

// The Matter Fabricator Studio's model (REQ-CHAT-20261130-018, Prompt 40 stage 8; RES-VMF-050..055; ADR-000293;
// docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 7; docs/physics/MATTER_FABRICATOR_STUDIO.md).
//
// Four experiments, each a configuration of models built in the earlier stages. This adds no physics:
// - "chladni": grains on a vibrating plate (coupling/ChladniPlate), with the plate's outline, thickness, edge
//   and material, the drive's frequency (or one of the plate's computed modes), point and peak acceleration,
//   and the grains;
// - "bowl": a singing bowl holding water (coupling/SingingBowl, coupling/BowlWater), with the bowl's
//   dimensions and material, the fill depth, the singing mode driven and the rim's amplitude (or a fraction
//   of the first nonlinear onset);
// - "sculptor": particles held and moved by a programmable field (coupling/AcousticAssembly), with two opposed
//   arrays, the medium and the particle, and a pattern of traps reconfigured into another; the field and the
//   radiation force are shown on a plane;
// - "assembly": a target arrangement (a target design of the workspace: the object-design view) assembled
//   from a disordered start, with its metrics and fabrication record.
//
// A run gives:
// - the datasets of the visualization model (ParticleDataset, FieldDataset) that the application draws
//   through its layer stack;
// - the suggested layers, the playback span and the program's phases;
// - a summary of every quantity computed, with its unit, model and validity, and of what is not calculated.
// Nothing is drawn that a model did not compute.
//
// The project keeps the experiments and the target designs in its extension "matterFabricator"
// (resonant.matter-fabricator-workspace, version 1).

#include "coupling/AcousticAssembly.h"
#include "foundation/Result.h"
#include "geometry/TriangleMesh.h"
#include "visualization/FieldDataset.h"
#include "visualization/ParticleDataset.h"
#include "visualization/VisualizationScene.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace resonant {
class JobContext;
class Project;
}  // namespace resonant

namespace resonant::coupling {

inline constexpr const char* kMatterFabricatorExtension = "matterFabricator";
inline constexpr const char* kMatterFabricatorFormat = "resonant.matter-fabricator-workspace";

enum class MatterExperimentKind { Chladni, Bowl, Sculptor, Assembly };
std::string_view toString(MatterExperimentKind kind);
std::optional<MatterExperimentKind> matterExperimentKindFromString(std::string_view text);
// "Chladni plate", "Spouting bowl", "Acoustic matter sculptor", "Three-dimensional assembly".
std::string matterExperimentTitle(MatterExperimentKind kind);

// A target arrangement as the object-design view states it: a generated pattern (line, ring, square lattice,
// grid) or an object of listed positions; every position with the same tolerance.
struct TargetDesign {
    std::string id, name;
    std::string kind = "line";       // line, ring, square-lattice, grid, object
    Vec3 centre = Vec3::Zero();      // m
    int count = 3;                   // line, ring: positions
    double length = 0.01;            // line: m from the first position to the last
    Vec3 direction = Vec3::UnitX();  // line
    double radius = 0.004;           // ring: m
    Vec3 normal = Vec3::UnitZ();     // ring, square lattice: the plane's normal
    double spacing = 0.005;          // square lattice, grid: m between neighbours
    int columns = 2, rows = 2, layers = 2;  // square lattice: columns x rows; grid: columns x rows x layers
    std::vector<Vec3> positions;     // object: m
    double tolerance = 0.5e-3;       // m: a particle within it of its position is placed

    // The positions (the stage 5 target builders), refused when the design cannot be built.
    Result<AssemblyTarget> target() const;
    nlohmann::json toJson() const;
    static Result<TargetDesign> fromJson(const nlohmann::json& j);
};

struct MatterExperiment {
    std::string id, name;
    MatterExperimentKind kind = MatterExperimentKind::Chladni;
    // What differs from the kind's defaults (matterExperimentDefaults), by the keys the defaults show.
    nlohmann::json parameters = nlohmann::json::object();

    // The defaults with the parameters merged over them (RFC 7386 merge patch).
    nlohmann::json effectiveParameters() const;
    nlohmann::json toJson() const;
    static Result<MatterExperiment> fromJson(const nlohmann::json& j);
};

// Every parameter of a kind, with its default: the reference configuration of the kind.
nlohmann::json matterExperimentDefaults(MatterExperimentKind kind);
// An experiment of the kind with the defaults (id: the kind's name).
MatterExperiment defaultMatterExperiment(MatterExperimentKind kind);

struct MatterFabricatorWorkspace {
    std::vector<MatterExperiment> experiments;
    std::vector<TargetDesign> targets;

    const MatterExperiment* experiment(const std::string& id) const;
    const TargetDesign* target(const std::string& id) const;
    // Adds, or replaces the one with the same id (ids unique and not empty).
    Status put(const MatterExperiment& experiment);
    Status put(const TargetDesign& target);
    bool removeExperiment(const std::string& id);
    bool removeTarget(const std::string& id);
    Status validate() const;
    nlohmann::json toJson() const;
    static Result<MatterFabricatorWorkspace> fromJson(const nlohmann::json& j);
};

// An empty workspace when the project holds none.
Result<MatterFabricatorWorkspace> matterFabricatorWorkspaceOf(const Project& project);
void storeMatterFabricatorWorkspace(Project& project, const MatterFabricatorWorkspace& workspace);

// The materials an experiment can name for a plate or a bowl: the project's materials with mechanical
// properties, the example library's, and the bell bronze of the reference bowl (stated, typical values).
std::vector<std::string> matterStructuralMaterials(const Project* project);
// The kinds, their titles and defaults, the materials, the particle materials, the media and the target kinds.
nlohmann::json matterFabricatorCatalog(const Project* project);

// The plate's lowest natural frequencies (Hz) for a Chladni experiment's plate (the plate model's own).
Result<std::vector<double>> chladniPlateModes(const MatterExperiment& experiment, const Project* project, int count = 8);

struct MatterRun {
    MatterExperimentKind kind = MatterExperimentKind::Chladni;
    std::string experiment;  // the experiment's id
    // {"title", "model", "fidelity", "quantities": [{"name", "value", "unit", "note"}], "labels": [...],
    //  "validity": [...], "notCalculated": [...], "assumptions": [...]}
    nlohmann::json summary;
    std::vector<std::pair<std::string, std::shared_ptr<const visualization::FieldDataset>>> fields;
    std::vector<std::pair<std::string, std::shared_ptr<const visualization::ParticleDataset>>> particles;
    std::vector<visualization::Layer> layers;   // the suggested layers, in drawing order
    double startTime = 0.0, endTime = 0.0;      // s of simulated time: the playback span
    std::vector<std::pair<std::string, double>> marks;  // the program's phases (name, start)
    std::string timeScale;                      // what the time stands for ("simulated time from the start of the drive")
    Aabb bounds;                                // what the view frames
    std::string camera;                         // the view to frame from: "top", "front", "right", "oblique" (empty: as it is)
    double seconds = 0.0;                       // computing time
    // The stage 5 run (sculptor and assembly): its record and metrics.
    std::shared_ptr<const AssemblyRun> assembly;
};

// A target's positions and tolerances (a cross and a circle at each) as lines that the viewport's geometry
// technique draws: the object-design view's preview.
std::shared_ptr<const visualization::FieldDataset> targetMarksDataset(const std::string& id, const AssemblyTarget& target);

// The assembly model's settings of a sculptor or assembly experiment (what its run takes), without running it.
Result<AssemblySettings> matterAssemblySettings(const MatterExperiment& experiment, const MatterFabricatorWorkspace& workspace);

// Runs an experiment; an assembly experiment's target is the workspace's target design it names.
Result<MatterRun> runMatterExperiment(const MatterExperiment& experiment, const MatterFabricatorWorkspace& workspace,
                                      const Project* project, JobContext* context = nullptr);

}  // namespace resonant::coupling
