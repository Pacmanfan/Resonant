#pragma once

// Faults, resilience and network-level energy accounting of a distributed system (Prompt 38
// stage 5, REQ-CHAT-20261128-177; RES-DPS-026..031, ADR-000289; docs/physics/DISTRIBUTED_RESILIENCE.md).
//
// Resilience is answered by recalculating the network with its actual physical and control
// models, never by removing a node from a graph:
//   - a failed driven node is silent AND its aperture stays in the field as a rigid body (or, for
//     a passive resonator, its device is gone): the network operator is solved again without it;
//   - what the others can do is bounded by their actuators' authority (the declared maximum);
//   - the synchronization that would have to recover is analysed on the information graph
//     without the node (a disconnected graph has no agreement).
// It is a simulation of fault tolerance under the stated models, not verified physical reliability.
//
// The network ledger (accounting::Ledger, the existing accounting framework) books a solved
// network's powers between entities - every node, the medium, the far field beyond the modelled
// boundary, the actuators' supplies, the devices' and dampers' heat, the shunts' circuits - so that
// a transfer between nodes is one exchange inside the network's control volume and is never
// counted twice. Control and coordination energy (communication, the material switching bound) is
// added as its own supply and sink, outside the physical balance, so that a configuration which
// delivers more to its target by spending more on control is not called more efficient.

#include "accounting/AccountingLedger.h"
#include "accounting/Conservation.h"
#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedNetwork.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace resonant::coupling {

// --- resilience ----------------------------------------------------------------------------------

struct NodeCriticality {
    std::string node;
    double contribution = 0.0;     // |p| at the target this node adds at the optimum (Pa)
    double optimumWith = 0.0, optimumWithout = 0.0;  // |p|, every remaining driven node at full authority, ideal phases
    double lossFraction = 0.0;     // 1 - (without / with)^2: the intensity lost
    double compensationFactor = 0.0;  // amplitude factor the others need to restore the objective
    bool compensable = false;      // within their declared authority
    double powerWith = 0.0, powerCompensated = 0.0;  // W injected at the optimum, and when the others compensate
    double additionalControlPower = 0.0;              // W
    bool critical = false;         // the objective cannot be restored without it
    bool synchronizationConnected = true;  // the information graph for synchronization stays connected without it
    std::string note;
};

struct ResilienceReport {
    std::string target;  // the output the objective is measured at
    double operatingFraction = 0.0;
    double optimum = 0.0;
    std::vector<NodeCriticality> nodes;
    std::vector<std::string> critical;   // nodes whose failure the others cannot compensate
    std::vector<std::string> assumptions;
    nlohmann::json toJson() const;
};
// For every driven node: the objective without it (recalculated), whether the others can restore it
// within their authority, at what additional control power, and whether synchronization would still
// reach agreement. `targetOutput`: node/sensor (pressure).
// The network runs at `operatingFraction` of every actuator's declared maximum, the rest being the
// reserve the others can use to compensate.
Result<ResilienceReport> analyzeResilience(const distributed::System& system, double frequencyHz, const std::string& targetOutput,
                                           double operatingFraction = 0.5, const NetworkOptions& options = {});

// --- the network ledger -----------------------------------------------------------------------------

struct NetworkLedgerOptions {
    std::set<std::string> useful;      // ports (node.interface) whose absorbed or shunt power is useful (a target, a harvester)
    double communicationPower = 0.0;   // W of coordination (sensing, messaging, computing) inside the boundary
    std::string communicationNote;
};
// The rate ledger of a solved network (W): entities, exchanges, sinks. Its control volume is the
// network (the nodes and the medium); the supplies, sinks, circuits and the far field are outside.
accounting::Ledger networkLedger(const NetworkSolution& solution, const NetworkLedgerOptions& options = {});

struct EnergyStatement {
    std::string basis;                  // "rate (W)" or "interval (J)"
    double entering = 0.0;              // into the network from the actuators
    double usefulGross = 0.0;           // absorbed or harvested by the useful ports
    double controlOverhead = 0.0;       // communication and coordination
    double netUseful = 0.0;             // usefulGross - controlOverhead (the boundary includes the control)
    double losses = 0.0;                // dissipated in devices, dampers, ducts and the not-useful shunts
    double radiatedOut = 0.0;           // beyond the modelled boundary
    double transferredBetweenNodes = 0.0;  // the sum of the exchanges between nodes (counted once)
    double storedChange = 0.0;          // a steady state stores nothing on average
    double residual = 0.0;              // entering - useful - losses - radiated - stored
    double efficiency = 0.0;            // usefulGross / (entering + controlOverhead)
    std::string boundary;
    accounting::CheckStatus balance = accounting::CheckStatus::NotEvaluated;
    nlohmann::json toJson() const;
};
EnergyStatement energyStatement(const NetworkSolution& solution, const NetworkLedgerOptions& options = {});
// The same over a coordination run (J), from the energies the run booked at every epoch: the
// actuators' acoustic energy, what each port absorbed, what was radiated, and the communication energy.
EnergyStatement runEnergyStatement(const CoordinationRecord& record, const std::set<std::string>& useful);

}  // namespace resonant::coupling
