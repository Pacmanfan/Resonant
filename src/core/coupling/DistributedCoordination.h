#pragma once

// Distributed control and cooperative decision-making (Prompt 38 stage 3, REQ-CHAT-20261128-175;
// RES-DPS-017..020, ADR-000286; the method in docs/physics/DISTRIBUTED_CONTROL.md).
//
// runCoordination executes a distributed system at one operating frequency in control epochs of
// length `epoch`. In every epoch:
//   1. actuators move towards their commands (a first-order lag of their response time) and
//      emit against their own clocks;
//   2. the field follows from the network operator, y = H x (coupling/DistributedNetwork.h),
//      quasi-statically: the epoch must be long against the propagation and settling times
//      (checked and warned);
//   3. every node's sensors read the field through its clock (coupling/DistributedSensing.h);
//      readings become available after their latency; every pressure sensor feeds a local Kalman
//      filter;
//   4. messages that arrived are delivered through the protocol (coupling/DistributedMessaging.h);
//   5. each node's law runs at its policy's update rate, with ONLY its own readings, its estimates,
//      the messages it received, and - for a model-predictive law - the network operator of the
//      system as described (labelled model knowledge, not measurement);
//   6. synchronization messages correct the clocks (a reference node, or consensus);
//   7. the true state, the measurements, the estimates, the commands, the messages and the
//      energies are recorded.
// Since stage 6 (RES-DPS-034, ADR-000303) the run is CoordinationEngine, stepped epoch by epoch; at
// the start of an epoch the faults, the operator's mode changes, the moves and the changes of the
// medium scheduled for it take effect (runCoordination steps the engine to its end).
//
// The four architectures are four information and control dependencies, not labels:
//   centralized    the central node runs phase-stepping (or model-phase) on every driven node,
//                  from the target's measurement messages, and sends configuration updates;
//   hierarchical   each group's first node runs phase-stepping on its group when the supervisory
//                  (central) node gives it the turn; the supervisor then steps the groups' common
//                  phases through their regional controllers;
//   decentralized  every driven node runs its own law from its own sensors (phase-conjugation:
//                  the target's pilot is a physical wave, no message needed) and its neighbours'
//                  messages;
//   hybrid         the decentralized laws run continuously; the central node supervises: when the
//                  target's reported objective falls below a fraction of its best it orders a new
//                  pilot, and it switches a node that reports a failed sensor to fallback.
//
// What it is not: a transient simulation of the wave field (each epoch is a steady state), or a
// learning system (a learned policy has no executable law: none is trained or validated here).

#include "coupling/DistributedMessaging.h"
#include "coupling/DistributedNetwork.h"
#include "coupling/DistributedSensing.h"
#include "distributed/DistributedSystem.h"

#include <Eigen/Core>

#include <complex>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace resonant::coupling {

struct CoordinationOptions {
    double frequencyHz = 0.0;    // the operating tone
    double duration = 0.0;       // s
    double epoch = 0.0;          // s, the control epoch
    std::uint64_t seed = 1;
    // Phase conjugation: a pilot slot of `pilotEpochs` epochs every `pilotPeriod` s, starting at 0.
    double pilotPeriod = 0.0;
    int pilotEpochs = 2;
    // The initial commands (node/actuator -> phasor against the node's clock); missing: zero.
    std::map<std::string, Complex> initialCommands;
    // Ideal global time: every clock's offset set to zero. Never assumed unless asked for.
    bool idealClocks = false;
    // Synchronization: none, reference (one-way from `referenceClock` over the channels carrying
    // synchronization messages, correction += gain x measured offset), consensus (each node
    // moves its correction towards the mean of what its neighbours report: step `consensusStep`).
    std::string synchronization = "none";
    double synchronizationPeriod = 0.0;  // s
    std::string referenceClock;
    double synchronizationGain = 1.0;
    double consensusStep = 0.3;
    // Phase-stepping: how many epochs a step waits for the target's report after a command.
    int settleEpochs = 0;  // 0: from the channels' latencies
    int passes = 2;        // phase-stepping passes over the commanded nodes
    // Supervision (hybrid): a report below `degradation` x the best reported value, `patience`
    // reports in a row, triggers an intervention.
    double degradation = 0.7;
    int patience = 2;
    double walkVariance = 0.0;  // the phasor filters' random-walk variance per epoch (Pa^2); 0: 1e-2 of the measurement variance
    // A changing environment: at `time` the node moves to `position` (the true network changes; the
    // nodes learn of it only through what they measure).
    struct Move {
        double time = 0.0;
        std::string node;
        Vec3 position = Vec3::Zero();
    };
    std::vector<Move> moves;
    // Faults (stage 5, RES-DPS-026), each active over [time, until):
    //   sensor-failure (node)         its sensor gives no reading
    //   actuator-failure (node)       its actuator gives nothing, whatever the command
    //   node-shutdown (node)          silent, deaf and idle; it restarts at `until` (recovery)
    //   communication-loss (channel)  every message on it is lost
    //   delayed-information (channel) every message on it arrives `value` s late
    //   stale-measurements (channel)  the same, labelled: the receiver's age check flags them
    //   reduced-authority (node)      its actuator's maximum times `value`
    //   controller-instability (node) its synchronization gain becomes `value`
    //   coupling-degradation (coupling id in `node`)  the coupling is gone from the physics (a screen)
    //   material-failure (port node.interface)        its shunt sticks open
    struct Fault {
        double time = 0.0;
        double until = std::numeric_limits<double>::infinity();
        std::string kind, node, channel;
        double value = 0.0;
    };
    std::vector<Fault> faults;
    // Stage 6 (RES-DPS-034): changes an operator makes while the network runs.
    //   A change of the medium at `time`: the named environment properties (density, sound-speed,
    //   attenuation, temperature) take the new values in the true physics from that epoch on. The
    //   nodes are not told; model-phase keeps the system as described, and wave-mediated channels
    //   keep the transfer of the medium the run started in.
    struct EnvironmentChange {
        double time = 0.0;
        std::map<std::string, computing::Quantity> properties;
        std::string note;
    };
    std::vector<EnvironmentChange> environmentChanges;
    //   A node's operating mode set at `time` (a reconfiguration by the operator): off, standby and
    //   fallback are silent, failed is silent and deaf; the others drive by their law.
    struct ModeChange {
        double time = 0.0;
        std::string node;
        distributed::OperatingMode mode = distributed::OperatingMode::Autonomous;
        std::string reason;
    };
    std::vector<ModeChange> modeChanges;
    // Health supervision: a node that sends health status and is not heard for this many of its
    // periods is declared failed and isolated (centralized stepping and supervision only).
    double silenceFactor = 3.0;
    // The network's materials and their initial shunts (stage 4), for systems with material ports.
    NetworkOptions network;
    double maximumAge = 0.0;    // s, messages older than this are stale (0: never)
};

struct NodeTrace {
    std::string node;
    std::vector<Complex> truePressure;      // Pa, at its pressure sensor (true time reference)
    std::vector<Complex> measured;          // against its clock; NaN when no fresh valid reading
    std::vector<Complex> estimated;         // its Kalman filter, against its clock
    std::vector<Complex> command, applied;  // its actuator, against its clock
    std::vector<double> clockOffset;        // s, true offset of its local time
    std::vector<int> mode;                  // OperatingMode as an integer
};

struct CoordinationRecord {
    std::string system, architecture;
    double frequency = 0.0, epoch = 0.0;
    std::vector<double> time;
    std::vector<double> targetTrue;          // |p| at the target's sensor, true
    std::vector<double> targetReported;      // what the target last reported (NaN before any report)
    std::vector<double> optimum;             // |p| with every driven node at its largest amplitude and the ideal phases (true network, per epoch)
    double targetOptimum = 0.0;              // the last epoch's optimum
    // Epochs in which a pilot node emits (the target hears its own pilot, the conjugating emitters listen):
    // the objective is not measured there, and they are left out of the efficiencies.
    std::vector<bool> pilot;
    double finalEfficiency = 0.0;            // mean (targetTrue / optimum)^2 over the last 10 % of the epochs without a pilot
    double meanEfficiency = 0.0;             // over every epoch without a pilot
    std::vector<NodeTrace> nodes;
    std::map<std::string, ChannelStatistics> channels;
    std::map<std::string, long> messageFlow; // "from -> to: kind" -> count delivered
    double controlEnergy = 0.0;              // J, acoustic power injected by the actuators (pilot included)
    double ductLossEnergy = 0.0;             // J, lost in the ducts' walls (RES-DPS-042)
    double radiatedEnergy = 0.0;             // J, sent into the medium beyond every port (the far field)
    std::map<std::string, double> absorbedEnergy;  // J per port (node.interface), taken by its device
    double communicationEnergy = 0.0;        // J
    double estimationError = 0.0;            // rms |estimate - true (local clock)| over sensors and epochs, Pa
    double measurementError = 0.0;           // rms |measured - true (local clock)|, Pa
    std::vector<std::string> decisions;      // time, node: action (reason)
    struct Detection {
        double time = 0.0;          // s, when the controller concluded
        std::string node, diagnosis;
        double latency = 0.0;       // s after the fault began (NaN when no fault of that node was injected)
    };
    std::vector<Detection> detections;
    std::vector<std::string> faultLog;       // time: fault begins / ends
    std::vector<std::string> assumptions, warnings, notExecuted;
    // The run's numerical integrity (RES-DPS-042, coupling/DistributedIntegrity.h): the time scales the
    // epoch is checked against, and the worst of every epoch's network solve.
    double longestDelay = 0.0;               // s, the longest propagation delay of a coupling (at the start)
    double slowestDecay = 0.0;               // s, the longest amplitude decay time of a resonant port (at the start)
    std::string slowestDecayPort;
    double largestEnergyResidual = 0.0;      // max over the epochs of |injected - radiated - absorbed - duct loss| / injected
    double largestSolveResidual = 0.0;       // max over the epochs of the linear solve's relative residual
    double smallestReciprocalCondition = 1.0;  // min over the epochs of the LU's reciprocal condition estimate
    long epochsSimulated = 0;
    nlohmann::json toJson() const;
};

// Executes the run to its end: CoordinationEngine stepped through every epoch.
Result<CoordinationRecord> runCoordination(const distributed::System& system, const CoordinationOptions& options);

// The same execution one epoch at a time (stage 6, RES-DPS-034), so that a run can be paused,
// stepped, resumed and changed while it runs. Every epoch is computed exactly as runCoordination
// computes it: a run stepped to its end gives the record runCoordination gives. Changes
// (`schedule`) take effect at the first epoch at or after their time, which must not lie before
// the next epoch: what has been simulated is never rewritten.
class CoordinationEngine {
public:
    static Result<CoordinationEngine> create(const distributed::System& system, const CoordinationOptions& options);
    CoordinationEngine(CoordinationEngine&&) noexcept;
    CoordinationEngine& operator=(CoordinationEngine&&) noexcept;
    ~CoordinationEngine();

    // One control epoch. Fails at the end of the planned duration, or when the physics cannot be solved.
    Status step();
    long epoch() const;   // epochs simulated
    long epochs() const;  // epochs planned
    double time() const;  // s, the simulated time of the next epoch
    bool finished() const;
    // A longer (never shorter than what was simulated) planned duration.
    Status extend(double duration);

    Status schedule(const CoordinationOptions::Fault& fault);
    Status schedule(const CoordinationOptions::Move& move);
    Status schedule(const CoordinationOptions::EnvironmentChange& change);
    Status schedule(const CoordinationOptions::ModeChange& change);

    const CoordinationOptions& options() const;
    const distributed::System& system() const;           // as described (what model-phase knows)
    const distributed::System& physicalSystem() const;   // as it is now: moved nodes, the changed medium
    const NetworkSolution* lastField() const;            // the true field of the last epoch (none before the first)
    // The record so far, with its summary (efficiencies, errors, channel statistics) up to now.
    CoordinationRecord record() const;

private:
    struct Impl;
    explicit CoordinationEngine(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

// --- stability (RES-DPS-020) -------------------------------------------------------------------

struct StabilityResult {
    bool established = false;  // false: no statement could be made (see scope)
    bool stable = false;
    double spectralRadius = 0.0;
    std::vector<std::complex<double>> roots;
    std::string scope;         // what the statement covers
};
// A correction loop x <- x - g e[k - d] driven by its own delayed error (a synchronization or
// phase-tracking loop): the roots of z^{d+1} - z^d + g. Stable when all lie inside the unit circle
// (closed forms: d = 0, 0 < g < 2; d = 1, 0 < g < 1).
StabilityResult delayedCorrectionStability(double gain, int delaySteps);
// Consensus x <- (I - eps L) x over an information graph (L its Laplacian, symmetric): the
// disagreement decays when eps lambda_max(L) < 2; the agreement mode (eigenvalue 0) is neutral.
StabilityResult consensusStability(const Eigen::MatrixXd& laplacian, double step);
// The Laplacian of the system's information graph for messages of one kind (channels as
// undirected edges between their ends).
Eigen::MatrixXd informationLaplacian(const distributed::System& system, distributed::MessageKind kind, std::vector<std::string>* order = nullptr);
// Local stability of an iteration x <- F(x) at a fixed point: the spectral radius of its Jacobian
// (central differences). A statement about small perturbations only, never a global one.
StabilityResult iterationStability(const std::function<Eigen::VectorXd(const Eigen::VectorXd&)>& map, const Eigen::VectorXd& fixedPoint,
                                   double step = 1e-6);

}  // namespace resonant::coupling
