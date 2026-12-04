#pragma once

// What the Distributed Physical Systems Studio shows (Prompt 38 stage 6, REQ-CHAT-20261128-178;
// RES-DPS-032, -033, -035, ADR-000303): the network filtered for a view, one node inspected in the
// context of the whole network, and the network-level analyses. Everything is read from the system's
// description, from a solved network operator (coupling/DistributedNetwork.h) and from a coordination
// record (coupling/DistributedCoordination.h); nothing here computes physics of its own, and nothing
// that was not computed is reported as a value.
//
// Physical couplings and information channels stay apart in every answer: a coupling carries power
// (W) and has a travel time; a channel carries messages and has a latency. Neither is ever expressed
// in the other's terms.

#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedNetwork.h"
#include "distributed/DistributedSystem.h"

#include <nlohmann/json.hpp>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace resonant {
class Project;
}

namespace resonant::coupling {

// --- the drive -------------------------------------------------------------------------------------

// What the actuators do in a steady state the studio shows:
//   "maximum" (default)  every actuator at its declared maximum, in phase;
//   "focused"            every actuator at its declared maximum with the phase that aligns its
//                        contribution at an output ({"focused": "node/sensor"}, or the coordination
//                        target's pressure sensor) - the coherent optimum of RES-DPS-019;
//   "none"               no input (the passive network);
//   {"node/actuator": value, ...}  explicit phasors (a number, [re, im] or {"magnitude", "phase"}).
struct DriveSpec {
    std::map<std::string, Complex> drive;
    std::string description;
};
Result<DriveSpec> networkDrive(const distributed::System& system, double frequencyHz, const nlohmann::json& spec,
                               const NetworkOptions& options = {});

// --- filtered views ----------------------------------------------------------------------------------

// What a view of the network shows (RES-DPS-032). Empty sets: everything of that kind.
struct NetworkFilter {
    bool physical = true;     // physical couplings
    bool information = true;  // information channels
    std::set<std::string> nodeKinds, modes, mechanisms, transports, messageKinds;
    std::string around;  // only this node and what lies within `depth` relations of it
    int depth = 1;
    std::string search;  // an id or name containing this text (case-insensitive)
};
Result<NetworkFilter> networkFilterFromJson(const nlohmann::json& j);

struct NetworkView {
    std::vector<std::string> nodes, couplings, channels;  // shown
    int hiddenNodes = 0, hiddenCouplings = 0, hiddenChannels = 0;
    nlohmann::json toJson() const;
};
// A coupling or a channel is shown when both its ends (every destination's source and at least one
// destination) are shown and it passes its own filter.
NetworkView filterNetwork(const distributed::System& system, const NetworkFilter& filter);

// --- inspection and analysis ---------------------------------------------------------------------

// What the studio knows besides the description. Every pointer is optional; what is missing is
// reported as not available, never guessed.
struct InspectionContext {
    const NetworkSolution* solution = nullptr;     // a solved steady state
    const CoordinationRecord* record = nullptr;    // a run (the operation session's or a batch run)
    const Project* project = nullptr;              // to resolve references and materials
    const NetworkOptions* network = nullptr;       // the materials and shunts the solution used
    const MessageNetwork* messaging = nullptr;     // nominal latencies (built from the system when missing)
    double synchronizationGain = 1.0;              // the run's reference-synchronization gain
    double consensusStep = 0.3;                    // the run's consensus step
};

// One node in the context of the network (RES-DPS-033): geometry, materials, internal state (by
// origin), constitutive configuration, sensors, actuators, the local controller, objectives,
// communication, physical couplings, the energy balance and the fidelity, with its neighbourhood.
Result<nlohmann::json> inspectNode(const distributed::System& system, const std::string& node, const InspectionContext& context);

struct AnalysisOptions {
    std::string target;           // node/sensor the objective is measured at (default: the coordination target's)
    bool resilience = true;       // the fault impact (solves the network once more per driven node)
    double operatingFraction = 0.5;
    std::set<std::string> useful; // ports whose absorbed power is useful (the ledger); default: the target's
    double communicationPower = 0.0;  // W of coordination overhead (default: a run's communication energy over its duration)
};

// The network-level views (RES-DPS-035): physical and information connectivity, coupling strength,
// signal paths, propagation delay, node health, synchronization, energy transfer, objective
// performance and fault impact, with the size of the problem.
Result<nlohmann::json> analyzeNetwork(const distributed::System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                      const InspectionContext& context, const AnalysisOptions& options = {});

// The output id of a node's first pressure sensor (node/sensor), or empty.
std::string pressureOutputOf(const distributed::System& system, const std::string& node);

}  // namespace resonant::coupling
