#pragma once

// Distributed physical systems in the Experimental Laboratory (Prompt 38 stage 7, REQ-CHAT-20261128-179,
// RES-DPS-038, -039): measurements from several physical nodes compared with the network models - no
// second laboratory. The laboratory's import keeps every file with its digest; this module adds what a
// network of separately clocked nodes needs:
//
//   association      a record names its node, interface and sensor; each is checked against the system
//   alignment        each node's clock offset from a shared acoustic event every node recorded (a pulse
//                    from a known position): the lag of the event in its record against the reference
//                    node's, less the difference of the propagation delays (distance / c), with its
//                    uncertainty (the sampling and the positions). The records are never merged: each
//                    keeps its source and its own times, and the alignment (method, offsets,
//                    uncertainties, reference) is a record beside them
//   node states      measured phasors at the nodes' sensors against the coupled network model and the
//                    isolated one (the direct paths alone): the normalized error of each, and which
//                    explains the measurement
//   field            measured pressures at field points against the network's field
//   channels         a message log against each channel's model: latency (with the senders' and
//                    receivers' offsets removed) and loss, each judged against its sampling spread
//   report           validation sections for node behaviour, physical coupling, communication and
//                    cooperative performance, each with its data labels; synthetic data verify the method
//   synthetic        a stand-in measurement campaign from a stated "built" network (node clock offsets,
//                    port parameters, noise, seed), labelled synthetic, for every analysis above
//
// The laboratory model `distributed.node-transfer` (H from a node's actuator to a sensor over frequency,
// from the network operator) calibrates node-specific parameters - a port's parameters
// ("<node>.<interface>.<parameter>") and the medium's sound speed - and a calibration applied makes a
// new revision of the system beside the original (`calibratedDistributedRevision`).

#include "coupling/DistributedNetwork.h"
#include "coupling/LaboratoryModels.h"
#include "distributed/DistributedSystem.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kDistributedLabModel = "distributed.node-transfer";
inline constexpr const char* kDistributedLabFormat = "resonant.distributed-laboratory";

// One node's record: its source and its own (local) clock.
struct NodeRecord {
    std::string id, node, interface, sensor;  // the record and what produced it
    std::string source;                       // the file or acquisition it came from
    std::string label = "imported";           // synthetic, imported-experimental, ...
    std::vector<double> time;                 // s, the node's own clock
    std::vector<double> values;               // in the sensor's unit
    double uncertainty = 0.0;                 // the values' standard uncertainty
    nlohmann::json toJson() const;
    static Result<NodeRecord> fromJson(const nlohmann::json& j);
};

// Association: does each record name a node, interface and sensor of the system?
nlohmann::json associateRecords(const distributed::System& system, const std::vector<NodeRecord>& records);

struct ClockAlignment {
    std::string reference;  // the node whose clock the others are referred to
    std::string method;
    struct Offset {
        std::string node, record;
        double lag = 0.0, propagationDifference = 0.0, offset = 0.0, uncertainty = 0.0;  // s
    };
    std::vector<Offset> offsets;
    double sourceX = 0.0, sourceY = 0.0, sourceZ = 0.0, soundSpeed = 0.0;
    nlohmann::json toJson() const;
};
// The event's source position (m) is stated; positionUncertainty (m) enters the offsets' uncertainty.
Result<ClockAlignment> alignNodeClocks(const distributed::System& system, const std::vector<NodeRecord>& records, const std::string& reference,
                                       const Vec3& eventSource, double positionUncertainty = 0.0);

// A measured phasor at a node's sensor (or a field point).
struct MeasuredPhasor {
    std::string output;  // "node/sensor" or a label for a field point
    Vec3 position = Vec3::Zero();  // field points
    Complex value{0.0, 0.0};
    double uncertainty = 0.0;      // Pa, standard, of each part
    std::string label = "imported";
};
// Node states: measured against the coupled and the isolated (direct paths) models; optional phase
// corrections from an alignment (each node's offset turns into 2 pi f offset of its phase).
Result<nlohmann::json> compareNodeStates(const distributed::System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                         const std::vector<MeasuredPhasor>& measured, const NetworkOptions& network,
                                         const ClockAlignment* alignment = nullptr);
Result<nlohmann::json> compareFieldPoints(const distributed::System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                          const std::vector<MeasuredPhasor>& measured, const NetworkOptions& network);

struct MessageObservation {
    std::string channel, from, to;
    double sent = 0.0, received = 0.0;  // s, the sender's and the receiver's clocks
    bool lost = false;
};
Result<nlohmann::json> evaluateChannels(const distributed::System& system, const std::vector<MessageObservation>& log,
                                        const ClockAlignment* alignment = nullptr);

// The validation report from the analyses' results (each optional): {"nodes", "field", "channels", "cooperative"}.
nlohmann::json distributedValidationReport(const distributed::System& system, const nlohmann::json& analyses);

// A synthetic campaign: {"truth": {"offsets": {node: s}, "parameters": {"<node>.<interface>.<parameter>": value},
// "soundSpeed"}, "drive", "frequencyHz", "noise" (Pa), "eventSource", "sampleRate", "latencyJitter" (s),
// "messages" (per channel), "seed"} -> {"records", "phasors", "messages", "label": "synthetic", "statement"}.
Result<nlohmann::json> distributedSyntheticCampaign(const distributed::System& system, const nlohmann::json& spec, const NetworkOptions& network);

// The laboratory model and the calibration applied.
LabModel distributedLaboratoryModel();
Result<std::vector<LabModelParameter>> distributedLabParameters(const nlohmann::json& configuration, const Project& project);
Result<Prediction> predictDistributedLab(const nlohmann::json& configuration, const std::map<std::string, double>& parameters,
                                         const std::vector<double>& axis, const Project& project);
// The system with node or medium parameters set ("<node>.<interface>.<parameter>", "sound-speed").
Result<distributed::System> withDistributedParameters(const distributed::System& system, const std::map<std::string, double>& parameters);
// A kept calibration of distributed.node-transfer applied: a revision "<system>-<suffix>" beside the original
// (identity revision + 1, its parent the original), fitted values with their standard errors in its provenance.
Result<nlohmann::json> calibratedDistributedRevision(const Project& project, const nlohmann::json& calibration, const std::string& suffix,
                                                     const std::string& date);

// The studio's laboratory operations: {"analysis": associate | align | nodes | field | channels | report | synthetic, ...}.
Result<nlohmann::json> distributedLaboratory(const nlohmann::json& request, const Project* project);

}  // namespace resonant::coupling
