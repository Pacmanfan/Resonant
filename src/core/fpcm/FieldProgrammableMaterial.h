#pragma once

// Field-Programmable Constitutive Materials (Prompt 36, REQ-CHAT-20261128-153, RES-FPCM-001..006,
// ADR-000279): the description of a material whose state - and through it its constitutive
// response - can be deliberately changed by an applied field or another controllable stimulus.
//
// The concepts are kept apart:
//   identity and composition   the library material or matter-architecture region it is (never
//                              copied: referenced with the revision it was taken at)
//   baseline constitutive      the referenced material's own properties, as they are
//   internal state             named state variables (reversible, irreversible, history) and
//                              their values: commanded, actual and measured are separate records
//   control inputs             the external fields or stimuli that act on it, by channel
//   mechanism                  the physical mechanism (mechanisms catalogue) that relates control
//                              inputs and state to the constitutive response, and what kind of
//                              change it makes to each property: intrinsic (the material's own
//                              constitutive response), effective (the apparent response through
//                              coupling, constraint, prestress or a circuit), geometric (the
//                              shape) or configuration (connectivity - programmable structures)
//   transition law             how the actual state follows the commanded one (instantaneous,
//                              first-order relaxation, threshold switching, hysteresis)
//   spatial distribution       uniform, by addressable cells of a region, or a property field
//   electrodes and channels    the electrical control geometry and its limits
//   operating envelope         validated, documented and hard limits of every controlled quantity
//   calibration, uncertainty   the laboratory calibration it rests on and the parameters' spread
//
// Every state snapshot names the material's content revision and the model configuration it
// was computed or commanded for; a snapshot of another revision is stale and is reported so.
//
// This module holds no physics (the layering rule of the data modules): the mechanisms'
// constitutive equations are in the domains and their adapters in src/core/coupling.

#include "foundation/Result.h"
#include "materialstate/StateModel.h"
#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant {
class Project;
}

namespace resonant::fpcm {

inline constexpr const char* kExtension = "fpcm";
inline constexpr const char* kFormat = "resonant.field-programmable-materials";
inline constexpr int kSchemaVersion = 1;

// What a change of state does to a property (Prompt 36, section 3). Never conflated.
enum class ChangeKind {
    Intrinsic,      // the material's own constitutive response changes (a stiffness tensor, a permittivity)
    Effective,      // the apparent response changes through coupling, constraint, prestress or a circuit
    Geometric,      // the structure's shape changes (field-induced strain that is not restrained)
    Configuration,  // connectivity or arrangement changes (src/core/programmable)
};
std::string_view toString(ChangeKind kind);
std::optional<ChangeKind> changeKindFromString(std::string_view text);

// A referenced material: never a copy.
struct MaterialReference {
    // library (a library material), architecture (a matter-architecture region), or
    // piezoelectric-catalog (the tabulated piezoelectric tensors of mechanics/PiezoelectricMaterials)
    std::string source = "library";
    std::string reference;           // the library material id, "<architecture>/<region>", or the catalog's name
    std::string revision;            // the source's revision when referenced ("" when unversioned)
    nlohmann::json toJson() const;
    static Result<MaterialReference> fromJson(const nlohmann::json& j);
};

// An external control input (Prompt 36, section 2.4).
struct ControlInput {
    std::string id;
    std::string kind;  // electric-potential, electric-field, magnetic-field, temperature, stress, current, shunt-impedance
    std::string unit;
    std::string description;
    nlohmann::json toJson() const;
};
const std::vector<std::string>& controlKinds();

// How the actual state follows the commanded one (section 11).
struct TransitionLaw {
    std::string kind = "instantaneous";  // instantaneous (quasi-static, labelled so), first-order, threshold, hysteresis
    std::map<std::string, matter::SourcedValue> parameters;  // first-order: tau (s); threshold: coercive value; hysteresis: the model's
    std::string hysteresisModel;         // hysteresis: the model that holds the loop (e.g. electromagnetics Preisach)
    bool reversible = true;
    std::string note;
    nlohmann::json toJson() const;
    static Result<TransitionLaw> fromJson(const nlohmann::json& j);
};
const std::vector<std::string>& transitionKinds();

// One limit of a controlled or resulting quantity (section 13).
struct Limit {
    std::string quantity;  // e.g. "electric-field", "voltage", "temperature", "stress", "strain", "switching-frequency"
    std::string unit;
    // The range the model was validated over, the documented (unvalidated) range, the hard
    // limit (breakdown, depolarization, yield). Unset bounds are open.
    std::optional<double> validatedMin, validatedMax, documentedMin, documentedMax, hardMin, hardMax;
    std::string source;
    nlohmann::json toJson() const;
    static Result<Limit> fromJson(const nlohmann::json& j);
};

enum class Envelope {
    Validated,              // within the validated operating range
    DocumentedUnvalidated,  // within a documented but unvalidated range
    OutsideKnown,           // beyond the documented range (but not beyond a hard limit)
    Unsupported,            // beyond a hard limit, or a quantity the material states no range for
};
std::string_view toString(Envelope e);

struct OperatingEnvelope {
    std::vector<Limit> limits;
    const Limit* limit(std::string_view quantity) const;
    // Where a value of a quantity lies. A quantity with no limit is Unsupported: nothing is
    // extrapolated silently.
    Envelope classify(std::string_view quantity, double value) const;
    nlohmann::json toJson() const;
    static Result<OperatingEnvelope> fromJson(const nlohmann::json& j);
};

// The calibration a material's parameters rest on (section 16).
struct CalibrationProfile {
    std::string calibration;            // the laboratory calibration record
    std::vector<std::string> datasets;  // the measurements it used
    std::string producedRevision;       // the material revision it created
    std::string status = "uncalibrated";  // uncalibrated, calibrated, validated
    nlohmann::json toJson() const;
};

// A field-responsive material: a referenced material with a mechanism, its state variables,
// control inputs, transition law, envelope, calibration and parameters.
struct FieldResponsiveMaterial {
    std::string id, name;
    MaterialReference material;
    std::string mechanism;  // the mechanisms catalogue's id
    std::vector<materialstate::StateVariable> state;
    std::vector<ControlInput> controls;
    std::map<std::string, matter::SourcedValue> parameters;  // the mechanism's parameters, with provenance and uncertainty
    TransitionLaw transition;
    OperatingEnvelope envelope;
    CalibrationProfile calibration;
    std::string provenance = "unstated";
    std::string note;

    // The content revision: a digest of the definition (not of any state or history), so a state
    // can say which definition it belongs to.
    std::string revision() const;
    Status validate() const;
    nlohmann::json toJson() const;
    static Result<FieldResponsiveMaterial> fromJson(const nlohmann::json& j);
};

// A rectangular electrode on a face of a region (in the region's frame, m), connected to a
// control channel; "ground" is the reference electrode.
struct Electrode {
    std::string id;
    std::string region;
    std::string face = "top";  // top, bottom (of the region's thickness), or a named surface
    double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;
    std::string channel;
    nlohmann::json toJson() const;
    static Result<Electrode> fromJson(const nlohmann::json& j);
};

// A control channel: what drives a set of electrodes, and its limits.
struct ControlChannel {
    std::string id;
    std::string input;  // the control input it drives (a material's ControlInput id)
    std::optional<double> minimum, maximum;  // in the input's unit
    std::optional<double> currentLimit;      // A, when modelled
    std::string note;
    nlohmann::json toJson() const;
    static Result<ControlChannel> fromJson(const nlohmann::json& j);
};

// A region of programmable material: its material, its addressable cells (a regular grid over
// the region's extent, or one cell) and its electrodes.
struct ProgrammableRegion {
    std::string id, name;
    std::string material;  // a FieldResponsiveMaterial id
    std::string object;    // the scene object, or a matter-architecture region ("<architecture>/<region>")
    double length = 0.0, width = 0.0, thickness = 0.0;  // m, the region's extent in its frame
    int cellsX = 1, cellsY = 1;                          // addressable cells
    std::vector<Electrode> electrodes;
    int cellCount() const { return cellsX * cellsY; }
    nlohmann::json toJson() const;
    static Result<ProgrammableRegion> fromJson(const nlohmann::json& j);
};

// The values of a region's state, one point per cell: commanded, actual or measured, for one
// material revision and model configuration.
struct StateSnapshot {
    std::string id;
    std::string region;
    std::string kind = "commanded";  // commanded, actual, measured
    std::string materialRevision;
    std::string modelConfiguration;  // the configuration (solver, fidelity, coupling) it belongs to
    double time = 0.0;               // s
    std::vector<materialstate::PointState> cells;
    std::map<std::string, double> controls;  // channel -> value (commanded snapshots)
    std::string source;                      // what produced it (a run, a measurement, the user)
    nlohmann::json toJson() const;
    static Result<StateSnapshot> fromJson(const nlohmann::json& j);
};

struct Workspace {
    std::vector<FieldResponsiveMaterial> materials;
    std::vector<ControlChannel> channels;
    std::vector<ProgrammableRegion> regions;
    std::vector<StateSnapshot> history;
    const FieldResponsiveMaterial* material(std::string_view id) const;
    const ProgrammableRegion* region(std::string_view id) const;
    const ControlChannel* channel(std::string_view id) const;
    // Every reference resolves; cells and electrodes fit their regions; snapshots have one point
    // per cell and only the material's state variables; channels drive a control input of the
    // material and stay within its envelope's hard limits.
    Status validate() const;
    // Snapshots whose material revision is not the material's current one.
    std::vector<const StateSnapshot*> staleSnapshots() const;
    nlohmann::json toJson() const;
    static Result<Workspace> fromJson(const nlohmann::json& j);
};

Result<Workspace> workspaceOf(const Project& project);  // empty when the project has none
void storeWorkspace(Project& project, const Workspace& workspace);

}  // namespace resonant::fpcm
