#pragma once
// Distributed physical systems (RES-DPS, REQ-CHAT-20261128-173, ADR-000281): a collection of
// spatially separated physical nodes, the physical couplings through which they act on one
// another and the information channels through which their controllers exchange messages.
//
// This module is a description, as `programmable` and `fpcm` are: it holds no physics. What a
// node is made of is referenced by id (a scene object, a programmable structure, a
// field-programmable region, a matter architecture), never copied. A physical coupling names a
// model of the catalogue (`couplingModels()`), each of which states the existing solver that
// computes it; a coupling carries that model's physical parameters and nothing else, so a
// network transfer can only be built from physics, never from a free gain. An information channel
// is a separate relation: a digital channel touches no physical coupling, and a wave-mediated one
// names the couplings its signal travels through.
//
// Kept apart throughout: physical coupling and information exchange; the simulated (true),
// measured and estimated values of a node's state; what a node knows (its sensors and the
// channels into it) and what the network is.
#include "computing/PhysicalComputing.h"  // Quantity, Provenance, Identity (shared primitives)
#include "foundation/Result.h"
#include "foundation/Types.h"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant {
struct Project;
}

namespace resonant::distributed {

inline constexpr const char* kExtension = "distributed";
inline constexpr const char* kFormat = "resonant.distributed-physical-systems";
inline constexpr int kSchemaVersion = 1;

using computing::Identity;
using computing::Provenance;
using computing::Quantity;

// --- vocabulary --------------------------------------------------------------------------

// The physical domain of an interface or a node; Information is a controller's message port.
enum class Domain { Acoustic, Elastic, Mechanical, Thermal, Electrical, Electromagnetic, Information };
enum class NodeKind {
    AcousticStructure, ElasticProcessor, ResonatorAssembly, MaterialRegion, Metamaterial,
    SignalProcessor, SensorStation, ActuatorStation, Assembly
};
// How faithfully something is modelled. Descriptive: declared, no model computes it yet.
enum class Fidelity { Analytical, ReducedOrder, Lumped, FullWave, Measured, Descriptive };
enum class Mechanism {
    AcousticPropagation, AcousticWaveguide, ElasticTransmission, MechanicalConnection,
    SharedStructure, Electrical, Thermal, Electromagnetic, NearField
};
enum class MessageKind {
    Measurement, StateEstimate, Synchronization, ObjectiveUpdate, ControlProposal,
    ConfigurationUpdate, HealthStatus, FaultNotification, Acknowledgment
};
// How a channel's messages travel: as data (Digital) or as a signal in a physical wave field.
enum class Transport { Digital, Acoustic, Mechanical, Hybrid };
enum class OperatingMode { Off, Standby, Autonomous, Coordinated, Fallback, Failed };
// Where a state value comes from. Never mixed: a measurement is not the state, an estimate is
// neither.
enum class Origin { Simulated, Measured, Estimated };

std::string_view nameOf(Domain value);
std::string_view nameOf(NodeKind value);
std::string_view nameOf(Fidelity value);
std::string_view nameOf(Mechanism value);
std::string_view nameOf(MessageKind value);
std::string_view nameOf(Transport value);
std::string_view nameOf(OperatingMode value);
std::string_view nameOf(Origin value);

// --- the catalogues ----------------------------------------------------------------------

// A physical parameter a coupling model needs, with the unit of its dimension.
struct ParameterSpec {
    std::string name, unit, meaning;
};

// A model of physical coupling between two node interfaces: what computes it, in which
// domain, how faithfully and within which limits. "available": an existing solver computes it
// (the network calculation uses it from stage 2 on); "interface": declared, no solver yet.
struct CouplingModel {
    std::string id;
    Mechanism mechanism = Mechanism::AcousticPropagation;
    Domain domain = Domain::Acoustic;
    Fidelity fidelity = Fidelity::Analytical;
    std::string implementation;  // the existing code that computes it
    std::vector<ParameterSpec> parameters;
    std::string status;  // available, interface
    std::string limits;
};
const std::vector<CouplingModel>& couplingModels();
const CouplingModel* couplingModel(std::string_view id);

// A quantity an objective can be measured by, with its unit.
struct MetricSpec {
    std::string id, unit, meaning;
};
const std::vector<MetricSpec>& objectiveMetrics();

// The control laws the stage-3 executor runs (RES-DPS-018), each of one policy kind, with what it
// needs to know and through which channel. A law is a description here; coupling/DistributedCoordination
// executes it.
struct CoordinationLaw {
    std::string id, kind, description, measurements, communication;
};
const std::vector<CoordinationLaw>& coordinationLaws();

// What a node's models may be (by id, in the project's other extensions or its scene).
const std::vector<std::string>& modelReferenceKinds();

// --- a node ------------------------------------------------------------------------------

// Something a node is made of, kept where it lives and referenced here.
struct ModelReference {
    std::string kind;  // see modelReferenceKinds()
    std::string id;
    int revision = 0;  // 0: whatever revision is current
    std::string role;  // geometry, material, programmable-region, resonator, ...
};

// What an interface does when a wave or a force reaches it (RES-DPS-008, REQ-CHAT-20261128-174):
// a model of the port catalogue (`portModels()`) with exactly its physical parameters. An acoustic
// interface without one is a compact rigid aperture.
struct PortModel {
    std::string model;  // a port model's id
    std::map<std::string, Quantity> parameters;
    std::string material;  // a field-programmable material of the project (fpcm), for the models that need one (stage 4)
    std::string note;
};

// A model of what sits behind an interface, as the coupling models are: the existing code that
// computes it, its domain, its parameters with units, status and limits.
struct PortModelSpec {
    std::string id;
    Domain domain = Domain::Acoustic;
    std::string implementation;
    std::vector<ParameterSpec> parameters;
    std::string status;  // available, interface
    std::string limits;
    std::string material;  // the fpcm mechanism its material must have ("" when it needs none)
};
const std::vector<PortModelSpec>& portModels();
const PortModelSpec* portModelSpec(std::string_view id);

// A place where a node meets the world: an aperture, a mount, a terminal, a contact, or the
// controller's message port (Domain::Information).
struct Interface {
    std::string id, name;
    Domain domain = Domain::Acoustic;
    std::string kind;            // aperture, mount, terminal, contact, port
    Vec3 position{0, 0, 0};      // m, relative to the node's position
    Vec3 normal{0, 0, 1};
    std::optional<Quantity> area;  // apertures and contacts
    std::optional<PortModel> port;  // what is behind it (stage 2 on)
};

struct BoundaryCondition {
    std::string interface;  // empty: the node's outer boundary
    std::string kind;       // rigid, free, clamped, radiating, impedance, insulated, fixed-temperature, open-circuit, short-circuit
    std::optional<Quantity> value;
    std::string note;
};

struct StateValue {
    std::string quantity;  // pressure, particle-velocity, displacement, stress, temperature, ...
    Quantity value;
    Origin origin = Origin::Simulated;
    double time = 0.0;     // s, simulation time
    std::string source;    // the model, sensor or estimator that produced it
};

// How an instrument measures (RES-DPS-014, REQ-CHAT-20261128-175): the terms of
// control::SensorModel and those it lacks (drift, bandwidth, failure), in the sensor's unit.
struct SensorCharacteristics {
    double sampleRateHz = 0.0;     // 0: one reading per control update
    double bandwidthHz = 0.0;      // 0: not limited; else a first-order low-pass on the true value
    double noiseRms = 0.0;         // white, per reading
    double resolution = 0.0;       // the least significant step (0: none)
    double bias = 0.0;
    double gainError = 0.0;        // relative
    double driftPerSecond = 0.0;   // the bias's growth, unit/s
    double latency = 0.0;          // s
    std::optional<double> rangeMin, rangeMax;  // saturation
    double calibrationGain = 1.0, calibrationOffset = 0.0;
    std::vector<std::pair<double, double>> dropouts;  // [from, to) s without readings
    std::optional<double> failsAt;  // s: a permanent failure
    std::string failureMode = "dead";  // dead (no readings), stuck (the last reading repeats)
};

struct SensorDeclaration {
    std::string id, quantity, unit;
    std::string interface;  // where it measures
    std::string note;
    std::optional<SensorCharacteristics> characteristics;  // none: an ideal instrument (stated as such)
};

struct ActuatorDeclaration {
    std::string id, quantity, unit;
    std::string interface;  // where it acts
    std::optional<double> minimum, maximum;  // in `unit`
    bool idealized = false;  // a mathematical input with no physical mechanism modelled
    double responseTime = 0.0;  // s: a first-order lag between command and output (0: immediate)
};

// A local policy: what it reads, does, needs and promises (RES-DPS-005, -018).
struct PolicyDeclaration {
    std::string id;
    std::string kind;  // fixed-rule, state-dependent, cooperative-rule, model-predictive, optimization, learned
    std::vector<std::string> measurements;  // sensor ids it needs
    std::vector<std::string> actuators;     // actuator ids it drives
    std::vector<MessageKind> messages;      // what it needs to receive
    double updateRateHz = 0.0;
    std::string failureBehaviour;           // what it does when its inputs fail
    std::string status = "declared";        // declared, implemented, validated
    // Stage 3: the executable description.
    std::string controlLaw;                 // the law the executor runs (coordinationLaws()); empty: not executable
    std::string objective;                  // the objective function, in words and metric ids
    std::vector<std::string> estimates;     // the estimated state it needs
    std::vector<MessageKind> sends;         // what it sends
    std::vector<std::string> constraints;   // e.g. actuator limits, envelope bounds
    std::string calibration;                // training or calibration it needs ("none" for a model-based law)
    std::string envelope;                   // where it is valid
};

struct Decision {
    double time = 0.0;  // s
    std::string action, reason;
};

// A node's local clock (RES-DPS-016): local time = t + offset + drift t (+ jitter per reading).
struct ClockModel {
    double offset = 0.0;      // s at t = 0
    double driftPpm = 0.0;    // parts per million
    double jitterRms = 0.0;   // s per time stamp
};

struct LocalControl {
    std::vector<SensorDeclaration> sensors;
    std::vector<ActuatorDeclaration> actuators;
    std::vector<std::string> objectives;  // objective ids
    std::optional<PolicyDeclaration> policy;
    OperatingMode mode = OperatingMode::Standby;
    std::vector<Decision> history;
    ClockModel clock;  // the default is an ideal clock
};

struct Node {
    Identity identity;
    std::string name;
    NodeKind kind = NodeKind::AcousticStructure;
    Vec3 position{0, 0, 0};  // m, in the system's frame
    std::vector<ModelReference> models;
    std::vector<Interface> interfaces;
    std::vector<BoundaryCondition> boundaries;
    Fidelity fidelity = Fidelity::Descriptive;
    std::vector<std::string> solvers;  // the solvers its model depends on
    std::vector<StateValue> state;
    LocalControl control;
    Provenance provenance;

    const Interface* interface(std::string_view id) const;
    bool communicates() const;  // has a message port
    Vec3 interfacePosition(const Interface& i) const { return position + i.position; }
};

// --- relations ---------------------------------------------------------------------------

struct Endpoint {
    std::string node, interface;
};

struct PhysicalCoupling {
    Identity identity;
    std::string name;
    Mechanism mechanism = Mechanism::AcousticPropagation;
    Endpoint from, to;
    bool bidirectional = true;
    std::string model;  // a coupling model's id
    std::map<std::string, Quantity> parameters;  // exactly the model's parameters
    std::vector<Vec3> path;              // m, waypoints; empty: the straight line between the interfaces
    std::vector<std::string> through;    // nodes or structures the path passes through
    std::optional<Quantity> bandMin, bandMax;  // the band the coupling is used in
    Provenance provenance;
    std::string note;
};

// How a wave-mediated channel signals (RES-DPS-015): M-ary frequency-shift keying on the physical
// wave field, detected noncoherently, at the sender's actuator amplitude.
struct WaveSignalling {
    double carrierHz = 0.0;        // the lowest tone
    double symbolRateHz = 0.0;     // symbols per second; the tones are spaced by it
    int alphabet = 2;              // M
    double sourceAmplitude = 0.0;  // the sender's actuator amplitude (its unit)
};

struct InformationChannel {
    Identity identity;
    std::string name;
    std::string from;
    std::vector<std::string> to;  // several: a broadcast
    std::vector<MessageKind> carries;
    Transport transport = Transport::Digital;
    std::vector<std::string> couplings;  // a wave-mediated channel's physical paths; none for digital
    std::optional<Quantity> latency, bandwidth;
    double lossProbability = 0.0;
    std::optional<Quantity> energyPerBit;     // J, digital channels
    std::optional<WaveSignalling> signalling;  // acoustic and mechanical channels
    Provenance provenance;
    std::string note;
};

// --- objectives and the system ------------------------------------------------------------

struct Region {
    std::string id, name;
    Vec3 min{0, 0, 0}, max{0, 0, 0};  // m, an axis-aligned box in the system's frame
};

struct Objective {
    Identity identity;
    std::string name;
    std::string scope = "network";  // network, or the id of the node it belongs to
    std::string kind;   // focus, route, suppress, distribution, capture, decouple, response, reconfigure
    std::string region;  // a region id, when the objective is about a place
    std::vector<std::string> metrics;  // objectiveMetrics() ids it is measured by
    std::string sense = "maximize";    // maximize, minimize, target
    std::optional<Quantity> target;
    std::optional<Quantity> frequency;
};

// The medium the nodes sit in: density, sound-speed, attenuation, temperature, ...
struct Environment {
    std::map<std::string, Quantity> properties;
    std::string note;
};

// Who decides (RES-DPS-017): the coordination architecture executed by the stage-3 engine.
//   centralized    the central node observes through messages and commands every node
//   hierarchical   regional controllers (the first node of each group) command their group; the
//                  central (supervisory) node aligns the groups
//   decentralized  every node decides from its own sensors and the messages it receives
//   hybrid         local autonomy runs continuously; the central (supervisory) node sets objectives
//                  and intervenes when the objective degrades
struct Coordination {
    std::string architecture = "decentralized";
    std::string central;                          // the central or supervisory node
    std::vector<std::vector<std::string>> groups; // hierarchical: each group's regional controller first
    std::string target;                           // the node whose sensor measures the shared objective
    std::string note;
};
const std::vector<std::string>& coordinationArchitectures();

// How two nodes are related: the four cases are distinct and none implies another.
enum class Relation { Independent, PhysicalOnly, InformationOnly, Both };
std::string_view nameOf(Relation value);

struct System {
    Identity identity;
    std::string name, description;
    Environment environment;
    std::vector<Node> nodes;
    std::vector<PhysicalCoupling> couplings;
    std::vector<InformationChannel> channels;
    std::vector<Region> regions;
    std::vector<Objective> objectives;
    std::optional<Coordination> coordination;  // stage 3 on
    Provenance provenance;

    const Node* node(std::string_view id) const;
    const PhysicalCoupling* coupling(std::string_view id) const;
    const InformationChannel* channel(std::string_view id) const;
    const Region* region(std::string_view id) const;
    const Objective* objective(std::string_view id) const;

    // Unique ids; every reference resolves; interfaces fit the coupling models' domains; a
    // coupling has exactly its model's parameters, in units of the right dimension; a digital
    // channel touches no coupling, a wave-mediated one travels only through couplings of its
    // transport that join its ends; objectives are measured by catalogue metrics.
    Status validate() const;
    nlohmann::json toJson() const;
    static Result<System> fromJson(const nlohmann::json& j);
};

// The physical and the information relation of two nodes, from the couplings and channels.
Relation relation(const System& system, std::string_view a, std::string_view b);
// Nodes a node acts on physically (either direction for a bidirectional coupling).
std::vector<std::string> physicalNeighbours(const System& system, std::string_view node);
// Nodes a node can receive messages from.
std::vector<std::string> informationSources(const System& system, std::string_view node);
// Every model reference that does not resolve in the project (scene objects, programmable
// structures and components, field-programmable regions and materials, matter architectures);
// kinds whose store is not in the project are listed as unresolvable rather than checked.
std::vector<std::string> unresolvedReferences(const System& system, const Project& project);

struct Workspace {
    std::vector<System> systems;
    const System* system(std::string_view id) const;
    Status validate() const;
    nlohmann::json toJson() const;
    static Result<Workspace> fromJson(const nlohmann::json& j);
};

Result<Workspace> workspaceOf(const Project& project);  // empty when the project has none
// Refuses a workspace that does not validate; an empty one removes the extension.
Status storeWorkspace(Project& project, const Workspace& workspace);

}  // namespace resonant::distributed
