#pragma once

// Physical information processing (REQ-CHAT-20261128-143, RES-PHC-002..006, ADR-000259): the
// data model of a physical computing design. It holds no physics: the computational task is
// stated without a device, the physical network names the physical components and the
// relations between them, and a backend registered in src/core/coupling turns a configuration
// of the network into a model of an existing solver. Nothing here computes a physical
// response.
//
// The layers of the architecture and where each lives (Prompt 37 adds the material
// configuration, REQ-CHAT-20261128-163, RES-PHC-054):
//   1 information representation      InformationRepresentation
//   2 computational operation         ComputationalOperation, OperationSequence, ComputingTask
//   3 physical network architecture   PhysicalNetwork, ComputationalNode, PhysicalCoupling, channels
//   3b material configuration         ProgrammableElement (of a device), MaterialStateSetting (of a
//                                     configuration): references to field-programmable materials
//   4 physical model and simulation   PhysicalComputingDevice::backend (coupling/ computes it)
//   5 excitation and input encoding   InformationEncoding, ExcitationProtocol
//   6 wave propagation, interaction   the backend's solver (never this module)
//   7 readout and output decoding     Readout, Sensor
//   8 calibration and error           CalibrationProfile, NoiseModel, UncertaintyModel
//   9 digital reference               DigitalReference
//  10 comparative evaluation          BenchmarkDefinition, ValidationRecord, ComputationRecord,
//                                    TransferRelationship (a computed or measured H(omega; q, c))
//
// Every object has an id; quantities carry their unit (Quantity); the design, its devices and
// its configurations have a revision and a content key (the SHA-256 of their canonical JSON
// without identity and provenance), so a result names exactly the configuration it came from.

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::computing {

inline constexpr const char* kDesignFormat = "resonant.physical-computing";
inline constexpr int kDesignVersion = 1;
inline constexpr const char* kRecordFormat = "resonant.computation-record";

// The five kinds of computation the architecture keeps apart (RES-PHC-004).
enum class ComputationClass {
    Physical,      // an actual physical system performed the operation and was measured
    Simulated,     // a numerical simulation of the physical system by a solver of the application
    ReducedOrder,  // a reduced-order or analytical model of the physical system (it states what it omits)
    Digital,       // conventional digital computation of the operation: a reference or an emulation
    Hybrid         // physical dynamics perform part of the operation and digital computation the rest
};

// The labels of data (RES-PHC-004; the Experimental Laboratory's labels, section 17).
enum class DataLabel {
    Synthetic,               // generated: a test signal or synthetic data, neither physics nor measurement
    Simulated,               // computed by a solver or model of the application
    ImportedExperimental,    // measured elsewhere and read from a file (its statement rests on the file)
    LiveExperimental,        // acquired by an instrument in this session
    CalibratedModel,         // a model result after calibration against measured data
    IndependentlyValidated,  // a model result compared with measurements not used to calibrate it
    Reference                // computed by a digital reference implementation of the operation
};

// The layers (RES-PHC-002), for reports and the capability map.
enum class Layer {
    Representation,
    Operation,
    Network,
    Material,
    Model,
    Encoding,
    Propagation,
    Readout,
    Calibration,
    Reference,
    Evaluation
};

std::string_view toString(ComputationClass value);
std::string_view toString(DataLabel value);
std::string_view toString(Layer value);
std::optional<ComputationClass> computationClassFromString(std::string_view text);
std::optional<DataLabel> dataLabelFromString(std::string_view text);
std::optional<Layer> layerFromString(std::string_view text);
const std::vector<ComputationClass>& allComputationClasses();
const std::vector<DataLabel>& allDataLabels();
const std::vector<Layer>& allLayers();
// One sentence: what the class means and what a result of it may claim.
std::string_view meaningOf(ComputationClass value);
std::string_view meaningOf(DataLabel value);
std::string_view meaningOf(Layer value);

// A value with its unit. The value is in the unit as written; `si()` converts it.
struct Quantity {
    double value = 0.0;
    std::string unit = "1";
    Result<double> si() const;
    friend bool operator==(const Quantity&, const Quantity&) = default;
};

// Where an object came from (RES-PHC-003).
struct Provenance {
    std::string origin = "authored";  // authored, generated, derived, imported, measured
    std::string author;               // a person or a tool
    std::string tool;                 // the application and its version that wrote it
    std::string created;              // ISO 8601
    std::vector<std::string> derivedFrom;  // content keys of what it was made from
    std::string note;
    friend bool operator==(const Provenance&, const Provenance&) = default;
};

// A versioned object's identity (RES-PHC-005): the id never changes; the revision counts the
// changes; the parent key is the content key of the revision it was made from.
struct Identity {
    std::string id;
    int revision = 1;
    std::string parentKey;
    friend bool operator==(const Identity&, const Identity&) = default;
};

// --- 1, 2: the computational task, without a device --------------------------------------

struct InformationRepresentation {
    std::string id, name;
    std::string kind = "real-vector";  // see the catalog: real-scalar, real-vector, complex-vector, signal, symbols, spectrum
    int length = 1;                    // elements (a signal: samples; symbols: the sequence length)
    std::string unit = "1";            // the unit of the information (often dimensionless)
    std::optional<double> minimum, maximum;  // the range of a value, in `unit`
    double resolution = 0.0;           // the smallest difference that must be distinguished, in `unit`; 0 = not stated
    int alphabet = 0;                  // symbols: the number of distinct symbols
    friend bool operator==(const InformationRepresentation&, const InformationRepresentation&) = default;
};

struct Precision {
    std::string metric = "relative-rms";  // a metric of the catalog
    double tolerance = 0.0;               // 0 = not stated
    friend bool operator==(const Precision&, const Precision&) = default;
};

struct ComputationalOperation {
    std::string id, name;
    std::string kind;                     // an operation kind of the catalog
    std::vector<std::string> inputs;      // representation ids
    std::vector<std::string> outputs;     // representation ids
    nlohmann::json parameters = nlohmann::json::object();  // the kind's parameters, quantities with units
    Precision precision;
    std::vector<std::string> references;  // the comparisons asked for: analytical, digital, simulated, experimental
    friend bool operator==(const ComputationalOperation&, const ComputationalOperation&) = default;
};

// Operations in order; a binding maps an input of a later operation to an output of an earlier one.
struct SequenceStep {
    std::string operation;
    std::vector<std::pair<std::string, std::string>> bindings;  // (input representation, output representation of an earlier step)
    friend bool operator==(const SequenceStep&, const SequenceStep&) = default;
};
struct OperationSequence {
    std::string id, name;
    std::vector<SequenceStep> steps;
    friend bool operator==(const OperationSequence&, const OperationSequence&) = default;
};

struct ComputingTask {
    std::string id, name, description;
    std::vector<InformationRepresentation> representations;
    std::vector<ComputationalOperation> operations;
    std::vector<OperationSequence> sequences;
    friend bool operator==(const ComputingTask&, const ComputingTask&) = default;
};

// --- 3, 4: the physical network and the device ---------------------------------------------

// A physical component: a resonator, a cavity, a mass, a duct junction, a port.
struct ComputationalNode {
    std::string id, name;
    std::string kind;                 // a node kind of the catalog
    std::string domain;               // acoustic, mechanical
    nlohmann::json parameters = nlohmann::json::object();
    std::string physicalRef;          // the component it stands for (a scene object id, a model element), may be empty
    friend bool operator==(const ComputationalNode&, const ComputationalNode&) = default;
};

// A relation between two nodes. A physical coupling is a modelled element (a spring, a neck, a
// duct) with parameters; an abstract coupling is connectivity only and never carries a wave:
// no backend builds an element from it (RES-PHC-003).
struct PhysicalCoupling {
    std::string id, name;
    std::string kind;                 // a coupling kind of the catalog
    std::string from, to;             // node ids; `to` empty = to the ground or the surroundings
    nlohmann::json parameters = nlohmann::json::object();
    std::string physicalRef;          // the physical relationship it stands for (a programmable structure's connection), may be empty
    friend bool operator==(const PhysicalCoupling&, const PhysicalCoupling&) = default;
};

struct InputChannel {
    std::string id, name;
    std::string node;
    std::string quantity;             // force, volume-velocity, pressure, displacement (catalog)
    nlohmann::json limits = nlohmann::json::object();  // maximum amplitude, band, with units
    friend bool operator==(const InputChannel&, const InputChannel&) = default;
};

struct OutputChannel {
    std::string id, name;
    std::string node;
    std::string quantity;             // displacement, velocity, pressure, volume-velocity (catalog)
    nlohmann::json limits = nlohmann::json::object();
    friend bool operator==(const OutputChannel&, const OutputChannel&) = default;
};

struct PhysicalNetwork {
    std::vector<ComputationalNode> nodes;
    std::vector<PhysicalCoupling> couplings;
    std::vector<InputChannel> inputs;
    std::vector<OutputChannel> outputs;
    friend bool operator==(const PhysicalNetwork&, const PhysicalNetwork&) = default;
};

// An encoding the device can realize on some of its channels, with the limits its physics
// imposes (RES-PHC-003; section 3: not every encoding is available on every device).
struct EncodingSupport {
    std::string kind;                     // an encoding kind of the catalog
    std::vector<std::string> channels;    // input channel ids
    nlohmann::json limits = nlohmann::json::object();
    std::string note;
    friend bool operator==(const EncodingSupport&, const EncodingSupport&) = default;
};

// --- 3b: the material configuration (Prompt 37, REQ-CHAT-20261128-163, RES-PHC-054) ---------

// A programmable element: one parameter of a node or a coupling of the device's network bound to
// addressable cells of a programmable region of the project's field-programmable materials (the
// fpcm workspace), through the geometry that turns the cells' constitutive response into the
// parameter (a programmable-geometry kind of the catalog). The material is referenced, never
// copied: the element records the revision of the region's material it was bound to, and a
// changed material makes it stale. In every configuration the parameter is computed from the
// configuration's material state (coupling/, REQ-CHAT-20261128-165); no configuration sets it.
struct ProgrammableElement {
    std::string id, name;
    std::string target;               // a node or coupling id of the device's network
    std::string parameter;            // the parameter of the target's kind it determines
    std::string region;               // a programmable region id of the fpcm workspace
    std::vector<int> cells;           // the region's addressable cells it is made of (row-major; empty = all)
    std::string geometry;             // a programmable-geometry kind of the catalog
    nlohmann::json geometryParameters = nlohmann::json::object();
    std::string materialRevision;     // the revision of the region's material it was bound to
    friend bool operator==(const ProgrammableElement&, const ProgrammableElement&) = default;
};

// The material state a configuration commands in (some cells of) a programmable region: the
// values of the region's control channels in their inputs' units and, for a mechanism that takes
// one, the shunt across the cells' electrodes - or a commanded state snapshot of the workspace.
struct MaterialShunt {
    std::string kind = "open";        // open, short, capacitance, resistance, resistance-capacitance (in parallel)
    double capacitance = 0.0;         // F
    double resistance = 0.0;          // ohm
    friend bool operator==(const MaterialShunt&, const MaterialShunt&) = default;
};
struct MaterialStateSetting {
    std::string region;
    std::vector<int> cells;                  // empty = every cell of the region
    std::map<std::string, double> controls;  // control channel id -> value in its input's unit
    std::optional<MaterialShunt> shunt;
    std::string snapshot;                    // a commanded state snapshot id (instead of controls and shunt)
    std::string materialRevision;            // the material revision it was set for
    friend bool operator==(const MaterialStateSetting&, const MaterialStateSetting&) = default;
};
const std::vector<std::string>& shuntKinds();

struct PhysicalComputingDevice {
    Identity identity;
    std::string name, description;
    std::string backend;                  // a backend of the catalog: the solver that models it
    std::string modelFidelity;            // metastructure::Fidelity of the backend's model
    PhysicalNetwork network;
    std::vector<EncodingSupport> encodings;
    std::vector<ProgrammableElement> programmableElements;  // the material configuration (RES-PHC-054)
    std::vector<std::string> limitations;  // stated, not hidden
    Provenance provenance;
    friend bool operator==(const PhysicalComputingDevice&, const PhysicalComputingDevice&) = default;
};

// A configuration and topology of a device (RES-PHC-005): parameter values that differ from
// the device's, couplings switched off, the excitation and readout places in use.
struct Configuration {
    Identity identity;
    std::string name, description;
    std::string device;                   // device id
    nlohmann::json nodeParameters = nlohmann::json::object();      // node id -> {parameter: value}
    nlohmann::json couplingParameters = nlohmann::json::object();  // coupling id -> {parameter: value}
    std::vector<std::string> disabledCouplings;
    std::vector<std::string> activeInputs, activeOutputs;          // empty = all
    std::vector<MaterialStateSetting> materialStates;              // the material-state configuration (RES-PHC-054)
    Provenance provenance;
    friend bool operator==(const Configuration&, const Configuration&) = default;
};

// --- 5: encoding and excitation ---------------------------------------------------------------

struct InformationEncoding {
    std::string id, name;
    std::string kind;                     // amplitude, phase, frequency, time, spatial, multichannel
    std::string representation;           // the representation it encodes
    std::string device;                   // the device whose input channels carry it
    std::vector<std::string> channels;    // input channel ids
    nlohmann::json parameters = nlohmann::json::object();
    friend bool operator==(const InformationEncoding&, const InformationEncoding&) = default;
};

struct ExcitationProtocol {
    std::string id, name;
    std::string kind;                     // harmonic, multitone, pulse, sequence, sweep, noise (catalog)
    std::string device;
    std::vector<std::string> channels;    // input channel ids, all of one quantity
    nlohmann::json parameters = nlohmann::json::object();
    std::string phaseReference;           // the channel or clock phases refer to
    friend bool operator==(const ExcitationProtocol&, const ExcitationProtocol&) = default;
};

// --- 7, 8: readout, calibration, noise, uncertainty -----------------------------------------

// The readout chain: physical state -> sensor -> measurement model -> sampling -> calibration ->
// decoding -> output. A sensor's reading is never the physical state itself.
struct Sensor {
    std::string id, name;
    std::string channel;                  // output channel id
    std::string kind = "ideal";           // a sensor kind of the catalog
    nlohmann::json parameters = nlohmann::json::object();  // sensitivity, noise, bandwidth, range, bits, phase and timing uncertainty, latency
    friend bool operator==(const Sensor&, const Sensor&) = default;
};

struct Readout {
    std::string id, name;
    std::string device;
    std::vector<Sensor> sensors;
    nlohmann::json sampling = nlohmann::json::object();   // rate, duration
    std::string decoding;                                  // a decoding kind of the catalog
    nlohmann::json decodingParameters = nlohmann::json::object();
    std::string calibration;                               // calibration profile id, may be empty
    friend bool operator==(const Readout&, const Readout&) = default;
};

struct CalibrationProfile {
    std::string id, name;
    std::string readout;
    nlohmann::json channels = nlohmann::json::object();   // sensor id -> {gain, phase, offset, each with uncertainty}
    std::string label = "synthetic";                       // a data label: what the calibration was made from
    std::string validUntil;                                // ISO 8601, may be empty
    Provenance provenance;
    friend bool operator==(const CalibrationProfile&, const CalibrationProfile&) = default;
};

struct NoiseSource {
    std::string kind;                     // sensor, excitation, quantization, phase, timing, environment, component (catalog)
    std::string target;                   // the channel, sensor or parameter it acts on
    nlohmann::json parameters = nlohmann::json::object();
    friend bool operator==(const NoiseSource&, const NoiseSource&) = default;
};
struct NoiseModel {
    std::string id, name;
    std::vector<NoiseSource> sources;
    unsigned seed = 1;
    friend bool operator==(const NoiseModel&, const NoiseModel&) = default;
};

struct UncertainParameter {
    std::string path;                     // "node:<id>.<parameter>", "coupling:<id>.<parameter>", "sensor:<id>.<parameter>"
    std::string distribution = "normal";  // normal (spread = standard deviation), uniform (spread = half width)
    double spread = 0.0;
    bool relative = true;                 // spread as a fraction of the value
    friend bool operator==(const UncertainParameter&, const UncertainParameter&) = default;
};
struct UncertaintyModel {
    std::string id, name;
    std::string method = "monte-carlo";   // monte-carlo, linear (catalog)
    int samples = 200;
    unsigned seed = 1;
    std::vector<UncertainParameter> parameters;
    friend bool operator==(const UncertaintyModel&, const UncertaintyModel&) = default;
};

// --- 9, 10: reference, benchmark, validation ---------------------------------------------

struct DigitalReference {
    std::string id, name;
    std::string operation;                // operation id
    std::string method = "digital";       // analytical, digital
    nlohmann::json parameters = nlohmann::json::object();
    friend bool operator==(const DigitalReference&, const DigitalReference&) = default;
};

// What an energy or cost comparison counts (RES-PHC-003; section 10: the complete system).
struct SystemBoundary {
    std::vector<std::string> included;    // excitation, actuation, sensing, digitization, control, electronics, computation
    nlohmann::json figures = nlohmann::json::object();  // component -> {power or energy with unit, source}
    std::string note;
    friend bool operator==(const SystemBoundary&, const SystemBoundary&) = default;
};

struct BenchmarkDefinition {
    std::string id, name;
    std::vector<std::string> operations;      // operation ids
    std::vector<std::string> configurations;  // configuration ids compared
    std::vector<std::string> metrics;         // metric ids of the catalog
    nlohmann::json conditions = nlohmann::json::object();  // operating conditions, stated
    SystemBoundary boundary;
    int repeats = 1;
    unsigned seed = 1;
    friend bool operator==(const BenchmarkDefinition&, const BenchmarkDefinition&) = default;
};

struct ValidationDataset {
    std::string id;
    std::string role;                     // calibration (used for fitting) or validation (held out)
    std::string label;                    // a data label
    std::string sha256;                   // of the original file, for imported data
    std::string source;                   // where it is kept (a laboratory record id, a file name)
    friend bool operator==(const ValidationDataset&, const ValidationDataset&) = default;
};
struct ValidationRecord {
    std::string id, name;
    std::string configuration;            // configuration id
    std::vector<ValidationDataset> datasets;
    nlohmann::json results = nlohmann::json::object();
    Provenance provenance;
    friend bool operator==(const ValidationRecord&, const ValidationRecord&) = default;
};

// A sampled physical state: harmonic phasors at one frequency, or values at one instant.
struct StateValue {
    std::string coordinate;               // node id or channel id
    double real = 0.0, imaginary = 0.0;
    std::string unit = "1";
    friend bool operator==(const StateValue&, const StateValue&) = default;
};
struct PhysicalState {
    std::string configuration;            // configuration id
    std::string configurationKey;         // its content key
    std::string kind = "harmonic";        // harmonic (at frequencyHz) or instant (at time)
    double frequencyHz = 0.0, time = 0.0;
    std::vector<StateValue> values;
    friend bool operator==(const PhysicalState&, const PhysicalState&) = default;
};

// --- the design ------------------------------------------------------------------------------

struct PhysicalComputingDesign {
    Identity identity;
    std::string name, description;
    Provenance provenance;
    ComputingTask task;
    std::vector<PhysicalComputingDevice> devices;
    std::vector<Configuration> configurations;
    std::vector<InformationEncoding> encodings;
    std::vector<ExcitationProtocol> excitations;
    std::vector<Readout> readouts;
    std::vector<CalibrationProfile> calibrations;
    std::vector<NoiseModel> noiseModels;
    std::vector<UncertaintyModel> uncertaintyModels;
    std::vector<DigitalReference> references;
    std::vector<BenchmarkDefinition> benchmarks;
    std::vector<ValidationRecord> validations;
    friend bool operator==(const PhysicalComputingDesign&, const PhysicalComputingDesign&) = default;

    const PhysicalComputingDevice* device(std::string_view id) const;
    const Configuration* configuration(std::string_view id) const;
    const ComputationalOperation* operation(std::string_view id) const;
    const InformationRepresentation* representation(std::string_view id) const;
};

// --- the record every computed or measured output carries (RES-PHC-004) -----------------------

struct ComputationRecord {
    ComputationClass computation = ComputationClass::Simulated;
    DataLabel label = DataLabel::Simulated;
    std::string producedBy;               // a backend, solver, reference implementation or instrument / dataset id
    std::string producedByVersion;
    std::string modelFidelity;            // metastructure::Fidelity of the model, when one computed it
    std::string designKey, configurationKey;
    std::vector<std::string> assumptions;
    std::vector<std::string> omittedEffects;  // what a reduced-order or analytical model leaves out
    std::string hybridSplit;              // a hybrid: which part is physical and which digital
    std::vector<std::string> datasets;    // measured data it rests on (physical, calibrated, validated)
    friend bool operator==(const ComputationRecord&, const ComputationRecord&) = default;
};

// The rules that keep the five classes and the labels apart: a physical computation rests on
// measured data and names it; a simulated one names its solver and is labelled simulated; a
// reduced-order one states what it omits; a digital one is a reference; a hybrid one states its
// split; a calibrated or validated label needs the measurements it rests on.
Status validate(const ComputationRecord& record);
nlohmann::json toJson(const ComputationRecord& record);
Result<ComputationRecord> computationRecordFromJson(const nlohmann::json& value);

// A physical transfer relationship (Prompt 37, REQ-CHAT-20261128-163, RES-PHC-056): H(omega; q, c),
// the response at one output channel per unit excitation at one input channel of a device in one
// configuration (whose content key covers its material state), at a list of frequencies. It is
// computed by a backend or obtained from measurements - never written by the user - and its
// record says which: a computed one is never labelled measured.
inline constexpr const char* kTransferFormat = "resonant.transfer-relationship";
struct TransferRelationship {
    std::string device, configuration, configurationKey;
    std::string input, output;              // channel ids
    std::string unit;                       // output unit per input unit, e.g. "m/N", "Pa s/m^3"
    std::vector<double> frequenciesHz;      // positive, increasing
    std::vector<std::complex<double>> values;
    ComputationRecord record;
    friend bool operator==(const TransferRelationship&, const TransferRelationship&) = default;
};
Status validate(const TransferRelationship& relationship);
nlohmann::json toJson(const TransferRelationship& relationship);
Result<TransferRelationship> transferRelationshipFromJson(const nlohmann::json& value);

}  // namespace resonant::computing
