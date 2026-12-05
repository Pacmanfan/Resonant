#pragma once

// The fabrication record (REQ-CHAT-20261130-016, Prompt 40 stage 6; RES-VMF-007, RES-VMF-045, RES-VMF-046;
// the frame of field-programmable matter engineering, RES-FPM-007/011/013, ADR-000287;
// docs/physics/FABRICATION_RECORD.md).
//
// The frame's process description has four parts, the stable interface of every milestone that fabricates:
// - the feedstock: the particles and the carrier, with the coupling properties of each field used;
// - the field program: its steps, each with the operation it performs (O1-O10 of the frame) and its
//   computed results, each naming its model and validity, and the energy the sources put in;
// - the consolidation: the retaining mechanism, its conditions, energy and time - "none modelled", because
//   no consolidation mechanism has a model (photopolymer cure, sintering, binding, gelation,
//   polymerization and drying are research-only); a named mechanism is refused, never recorded as a label;
// - the final structure: the geometry, the material of each particle, the packing fraction where computed,
//   the provenance, and the label - temporary (held by the field) unless the arrangement stays without the
//   field - with its stability after the field is removed, calculated (coupling/FieldRemoval).
//
// The record's parts are physics-free: the family-specific content (the acoustic sources and the
// trajectories) is computed and kept by the coupling adapter that produces it (coupling/AcousticAssembly,
// fabricationRecord) and the record refers to it. Every value carries its evidence origin: stated (from a
// reference), simulated (a Resonant model) or measured; the three are never mixed.
// The process state goes to `materialstate` as a record whose arrangement is reversible.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "materialstate/StateModel.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kFabricationRecordFormat = "resonant.fabrication-record";
inline constexpr int kFabricationRecordVersion = 1;

enum class EvidenceOrigin { Stated, Simulated, Measured };
std::string toString(EvidenceOrigin origin);
Result<EvidenceOrigin> evidenceOriginFrom(std::string_view text);

// A value with its unit, uncertainty and origin.
struct RecordValue {
    std::string key, unit;
    double value = 0.0;
    double uncertainty = -1.0;  // standard uncertainty in the value's unit; negative: not stated
    EvidenceOrigin origin = EvidenceOrigin::Stated;
    std::string source;         // the reference, the model or the measurement it comes from
    nlohmann::json toJson() const;
};

struct Feedstock {
    std::string particleMaterial;
    std::string shape = "sphere";
    int count = 0;
    std::vector<RecordValue> particle;  // the particles' values and their coupling properties
    std::string carrier;
    std::vector<RecordValue> carrierValues;
    const RecordValue* value(std::string_view key) const;  // in either list
};

// One step of the field program. `operation` is one of the frame's operations ("O1 transport", ...), or
// "field removal" for the steps that take the field away.
struct FieldProgramStep {
    std::string name, operation;
    double start = 0.0, duration = 0.0;  // s
    double energy = 0.0;                 // J the sources radiate over the step (simulated)
    nlohmann::json results = nlohmann::json::object();
    std::string model, validity;
};

struct FieldProgramRecord {
    std::string family;   // "acoustic"
    std::string sources;  // what drives the field
    std::string adapter;  // the coupling adapter that computed the program and keeps its content
    nlohmann::json reference = nlohmann::json::object();  // the adapter's summary of its run
    std::vector<FieldProgramStep> steps;
    double energy() const;
};

struct Consolidation {
    std::string mechanism;  // "none modelled"
    std::string statement;
    nlohmann::json conditions = nlohmann::json::object();
    double energy = 0.0, time = 0.0;  // J, s
};

// The consolidation for `mechanism`: "none" gives the record's "none modelled"; every named mechanism is
// refused - the research-only ones with their name, anything else as unknown - because none has a model.
Result<Consolidation> consolidationFor(std::string_view mechanism);
const std::vector<std::string>& researchOnlyConsolidations();

// What happens to an arrangement when the field is removed (computed by coupling/FieldRemoval).
struct RemovalDecay {
    std::string mode;                   // "a fall in air", "sedimentation in a liquid", "a rise ...", "neutrally buoyant"
    std::string regime;                 // the particle dynamics' regime
    double computedTime = 0.0;          // s computed after the field is off
    double time = -1.0;                 // s: the first particle leaves its tolerance; -1: none within the computed time
    std::vector<double> particleTimes;  // s, each particle's; -1: stays
    double referenceTime = -1.0;        // s: the one-dimensional reference for the particle that leaves first
    double settlingSpeed = 0.0;         // m/s, Stokes's, along gravity (negative: rises)
    double terminalSpeed = 0.0;         // m/s, with the drag law of the dynamics
    double shapeDeviation = 0.0;        // m: the shape's deviation (after the best rigid alignment) when it leaves
    std::string label;                  // "temporary (held by the field)" or "stable for the computed time ..."
    std::string statement;
    nlohmann::json toJson() const;
    static Result<RemovalDecay> fromJson(const nlohmann::json& document);
};

struct FinalStructure {
    std::vector<Vec3> geometry;          // m, the particles' centres
    std::vector<std::string> materials;  // each particle's material
    std::vector<double> radii;           // m
    std::optional<double> packingFraction;
    std::string packingNote;             // why it is or is not computed
    std::string label;                   // "temporary arrangement held by the field" unless it stays
    RemovalDecay stability;
    EvidenceOrigin origin = EvidenceOrigin::Simulated;
    std::string provenance;
};

struct FabricationRecord {
    std::string id, name, created;
    Feedstock feedstock;
    FieldProgramRecord program;
    Consolidation consolidation;
    FinalStructure structure;
    std::vector<std::string> assumptions;

    // Refuses a record without feedstock, program steps or geometry; an operation outside the frame's; a
    // consolidation other than "none modelled"; a structure called anything but temporary when its
    // arrangement left its tolerance without the field; and a consolidated or permanent label.
    Status validate() const;
    nlohmann::json toJson() const;
    static Result<FabricationRecord> fromJson(const nlohmann::json& document);
};

// The frame's operations, O1 to O10 (FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md section 3), and "field removal".
const std::vector<std::string>& fabricationOperations();

// The process state as a `materialstate` record (kind "process"): the arrangement's positions as a
// reversible variable (held by the field), the stability, nothing committable (no consolidated material).
materialstate::StateRecord processStateRecord(const FabricationRecord& record);

}  // namespace resonant::coupling
