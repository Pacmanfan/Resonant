// Inverse optical design of a project (REQ-CHAT-20261206-016, RES-LUMA-012, RES-LUMA-013,
// RES-LUMA-014, ADR-000337).
//
// A design is calculated in four steps, each on the shared optical engine:
//   1. The problem: the project's processed target (TargetPipeline), its light (SourcePresets),
//      its optic and its projection, stated as the engine's caustic design problem (DesignSpec).
//      The design target is the intended image on the projection surface.
//   2. The inverse solver: a design method turns the problem into a surface. This version's
//      method is optimal-transport caustic design on the engine's round API (prepareDesign,
//      designRound, correctDistribution, designScore): target mapping, ray mapping, surface
//      reconstruction with regularization and a slope limit, and rounds of forward-validated
//      correction, the best round chosen by the goal's weights. Each round's surface and its
//      trace are reported as they happen (the preliminary geometry).
//   3. The independent validation: the designed surface is placed in the project's assembly and
//      LumaForge's own scene of it (LumaScene: the screen 1.5 times the image, its own seed) is
//      traced by the engine. That trace, not the solver's own, is the predicted projection.
//   4. The analysis (LumaAnalysis): the validated projection compared with the target, and its
//      sensitivity to the light's direction and to the projection distance, by further traces.
// The forward simulation (tracer) and the inverse solver are separate: a method only proposes a
// surface; what the surface does is always measured by tracing it.
//
// Geometry in the project's frame (LumaScene): a refractive design shapes the plate's exit face,
// which is the assembly component's `back` face (the light enters the flat `front`); a
// reflective design shapes the mirror's face (`front`). The face's heights are the engine's
// height field, along the face's outward normal, on the plate's base thickness.
//
// The project records each design in its history:
//   {"kind": "design", "id", "createdUtc", "method", "architecture", "quality", "fidelity",
//    "goal", "seed", "inputHash", "validated": true, "simulation": the validation's run id,
//    "settings": the engine's design settings, "surface": {...}, "solver": {...},
//    "analysis": {...} (LumaAnalysis), "seconds", "files": {...}}
// with the newest design's grids as package files (the target, the solver's prediction, the
// validated projection, the error map and the surface heights, little-endian doubles, row j * nx
// + i, i along the image's x, j up) and the engine's design report:
//   designs/<id>/target.f64, predicted.f64, validated.f64, difference.f64, heights.f64,
//   designs/<id>/report.json
// The project's assembly becomes the designed optic, and the validation trace is recorded as a
// forward simulation of it. A design is current while the configuration it was calculated from
// (the target and its file, the light, the projection and the design settings) is unchanged.
#pragma once
#include "LumaAnalysis.h"
#include "LumaProject.h"
#include "LumaScene.h"
#include "OpticsEngine.h"
#include "SimulationRecord.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <string>
#include <vector>

namespace lumaforge {

// What a design method is asked to solve.
struct DesignTask {
    resonant::optics::DesignSpec spec;  // the engine's caustic design problem
    std::string architecture;           // the effective architecture: single-freeform | reflective
    std::string quality;                // preview | design | validation
    std::string goal;
    std::string inputHash;              // designInputHash of the project
    std::vector<std::string> notes;     // plain sentences: how the problem was stated
    // Several illumination conditions (LumaConditions, REQ-CHAT-20261206-019): condition k's
    // problem (0: `spec`, the project's own light) with its id, name and weight. Empty for a
    // design for one light; the multi-condition method designs one optic for all of them.
    std::vector<resonant::optics::DesignSpec> conditionSpecs;
    std::vector<resonant::optics::IlluminationCondition> conditions;
};

// A round of a method, as it happens: the preliminary surface and the solver's own forward trace
// of it on the target's grid (shown while the design is calculated).
struct DesignRoundPreview {
    int round = 0, rounds = 1;                 // 1-based
    resonant::optics::HeightField field;       // the round's surface (the designed face's heights)
    resonant::optics::Raster target, result;   // the target and the round's traced power per cell
    double width = 0, height = 0;              // m: the target's rectangle
    resonant::optics::ImageComparison metrics;
    double efficiency = 0;
    bool best = false;                         // the best round so far
};
using DesignRoundCallback = std::function<void(const DesignRoundPreview&)>;

// An inverse solver: an optimizer over the shared engine's physics. Methods are interchangeable:
// each proposes a surface for a problem, and the same independent forward validation and analysis
// judge every one. New methods (gradient-based, evolutionary, stochastic, adjoint, hybrid) are
// added to designMethods(); none traces light itself.
class DesignMethod {
public:
    virtual ~DesignMethod() = default;
    virtual std::string id() const = 0;
    virtual std::string name() const = 0;
    virtual std::string description() const = 0;
    // Empty when the method can solve the problem, otherwise why it cannot.
    virtual std::string unsupported(const DesignTask& problem) const = 0;
    virtual Result<resonant::optics::DesignResult> solve(const DesignTask& problem, const resonant::optics::TraceControl& control,
                                                         const DesignRoundCallback& onRound = {}) const = 0;
};

const std::vector<const DesignMethod*>& designMethods();
const DesignMethod* findDesignMethod(const std::string& id);
nlohmann::json designMethodsJson();

// The goal's weights for choosing the best round, and its surface regularization; an advanced
// setting (design.advanced: weightNcc, weightSsim, weightRmse, weightEfficiency, smoothing,
// maxSlope, maxSag, corrections) replaces the goal's value.
struct GoalSettings {
    double weightNcc = 1.0, weightSsim = 0.5, weightRmse = 0.0, weightEfficiency = 0.5;
    double smoothing = 0.0;  // the surface's smoothing weight (node spacing squared)
    double maxSlope = 0.0;   // a limit on the surface slope (0: none)
    double maxSag = 0.0;     // m: reported against (0: none)
};
GoalSettings goalSettings(const LumaProject& project);

struct DesignOptions {
    std::string quality;      // "": the project's (preview | design | validation)
    std::string method;       // "": the first method that supports the problem
    int corrections = -1;     // forward-validated correction rounds; -1: design.advanced or the quality's
    bool sensitivity = true;  // trace the light's direction and the projection distance changed
    bool refine = false;      // two more correction rounds than the quality's (Refine)
};

// The architectures this version can design (single-freeform, reflective), and why another cannot.
bool designableArchitecture(const std::string& architecture);
std::string effectiveDesignArchitecture(const LumaProject& project);

// The hash of what determines a design (not the quality): the target and its file, the light, the
// projection, and the design settings.
std::string designInputHash(const LumaProject& project);

Result<DesignTask> designTask(const LumaProject& project, const DesignOptions& options = {});

// Progress over the whole calculation, with the stage in plain words.
struct DesignControl {
    std::function<bool()> cancelled;
    std::function<void(double fraction, const std::string& stage)> progress;
    DesignRoundCallback round;  // each round's preliminary surface and traced projection
};

// One illumination condition's independent check (a multi-condition design): LumaForge's own
// forward simulation of the one designed optic under that condition's light.
struct ConditionCheck {
    std::string id, name;
    double weight = 1, share = 0;                  // its weight; its share of the optic's aperture
    resonant::optics::Raster target, validated;    // on the design's grid; validated in W/m²
    std::vector<unsigned char> mask;               // the target's lit part
    resonant::optics::ImageComparison metrics;     // validated against its own target
    double efficiency = 0;                         // power in the intended image / power reaching the optic
    double ownFraction = -1;                       // the solver's: the picture's light through its own band (-1: not measured)
    std::vector<double> ncc;                       // the validated picture against every condition's target
};

struct DesignOutcome {
    DesignTask problem;
    std::string method;
    resonant::optics::DesignResult design;     // the inverse solver's result
    resonant::optics::OpticalAssembly assembly;  // the project's optic with the designed surface
    PreparedSimulation validationScene;         // LumaForge's scene of the designed optic
    resonant::optics::TraceResult validation;   // its forward trace
    resonant::optics::Raster validated;         // its intended image, on the target's grid (W/m²)
    DesignAnalysis analysis;
    std::vector<ConditionCheck> conditions;     // a multi-condition design's every condition (0: the project's light)
    double seconds = 0;
};

// The lines (each condition's picture, the pictures' separation), the limitation and the verdict
// of a multi-condition design's checks.
void addConditionAnalysis(DesignAnalysis& analysis, const std::vector<ConditionCheck>& checks);

// The designed optic: the project's blank with the designed face.
Result<resonant::optics::OpticalAssembly> designedAssembly(const LumaProject& project, const resonant::optics::HeightField& field);

// Solves, validates and analyses (steps 2-4) without changing the project.
Result<DesignOutcome> calculateDesign(const LumaProject& project, const DesignOptions& options = {}, const DesignControl& control = {});
// Records the outcome: the assembly, the validation as a forward simulation, the design entry and
// its files (the previous designs' files are released). Returns the entry.
Result<nlohmann::json> recordDesign(LumaProject& project, const DesignOutcome& outcome);

const nlohmann::json* latestDesign(const LumaProject& project);
const nlohmann::json* findDesign(const LumaProject& project, const std::string& id);
bool designCurrent(const LumaProject& project, const nlohmann::json& design);

// The newest design's grids (on the target's grid).
struct DesignImages {
    int nx = 0, ny = 0;
    double width = 0, height = 0;      // m: the intended image
    std::vector<double> target;        // relative, peak 1
    std::vector<double> predicted;     // the solver's own final trace, W per cell
    std::vector<double> validated;     // the independent validation, W/m², the intended image
    std::vector<double> difference;    // validated scaled to the target's total, minus the target
    int surfaceNx = 0, surfaceNy = 0;
    double surfaceWidth = 0, surfaceHeight = 0;
    std::vector<double> heights;       // m, the designed face
};
// `condition`: a multi-condition design's condition (0: the project's own light); its target and
// validated picture (predicted is the solver's for condition 0 only, empty for the others).
Result<DesignImages> designImages(const LumaProject& project, const nlohmann::json& design, int condition = 0);

// One line per point of the design's result, for a summary.
std::vector<std::string> describeDesign(const nlohmann::json& design);

}  // namespace lumaforge
