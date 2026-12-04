#pragma once

// CAN-1, the Cooperative Acoustic Network (Prompt 38 stage 7, REQ-CHAT-20261128-179, RES-DPS-038..041):
// a reusable, parameterized reference study of spatially separated acoustic nodes cooperating on a
// shared field objective. It runs on any stored distributed system whose nodes carry actuators and
// sensors (examples/distributed/can-1.resonant is the reference network: four nodes, each a driver and
// microphone at its mouth, a piston on a shunted piezoelectric strip - its resonant structure and
// field-programmable region - a local policy and a radio; a target microphone, a quiet-zone monitor and
// a coordinator). Nothing here computes physics of its own: every number comes from the existing
// distributed models (the network operator, the coordination engine, the optimization comparison, the
// material chain, the resilience analysis, the energy statement) on copies of the system the study
// changes for each experiment (architecture, policies, channels, clocks, faults).
//
//   A  independent operation     every cooperating actuator at its maximum, its own phase, no information
//   B  centralized coordination  a coordinator steps the phases from the target's reports (and the
//                                optimization framework's centralized search)
//   C  decentralized cooperation each node conjugates the target's pilot locally (and the SPSA comparison
//                                with broadcasts); its sensitivity to latency and to message loss
//   D  material-state cooperation the nodes' membrane shunts chosen independently and jointly against
//                                fixed (open) shunts, at B's drive; the chain from shunt to stiffness to field
//   E  fault and recovery        a node shut down for a while under centralized coordination: detection,
//                                degradation, reconfiguration, recovery, the additional control effort
//   F  synchronization           clock offsets, drift and delay against the decentralized conjugation,
//                                with the coherence the offsets predict
//
// Every experiment reports measured outcomes: the target's pressure, the focal spot and its sidelobes on
// a map around the target, the target region's concentration, the quiet zone's exposure, a frequency
// response, the energy injected, radiated and dissipated with the residual, the control and
// communication overhead, latency, synchronization error, convergence and recovery. An experiment the
// models cannot carry is marked deferred with the reason, never filled in.

#include "coupling/DistributedNetwork.h"
#include "coupling/FpcmMechanisms.h"
#include "distributed/DistributedSystem.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant {
class JobContext;
class Project;
}  // namespace resonant

namespace resonant::coupling {

inline constexpr const char* kCan1StudyFormat = "resonant.distributed-can-1";

struct Can1Options {
    std::string system = "can-1";
    double frequencyHz = 1000.0;
    std::string target = "T/mic";      // the target's sensor (the coordination's target node is its node)
    std::string unwanted = "Q/mic";    // the quiet zone's sensor ("" : none)
    std::string targetRegion = "target", quietRegion = "quiet";
    std::string coordinator = "C";
    double duration = 20.0, epoch = 0.05;  // s, each coordination run
    std::vector<double> latencies{0.002, 0.02, 0.05, 0.1};  // s, experiment C
    std::vector<double> losses{0.0, 0.2, 0.5};              // message loss probability, experiment C
    std::vector<double> clockOffsets{0.0, 50e-6, 100e-6, 200e-6};  // s, experiment F (the nodes' offsets scale with it)
    double driftPpm = 20.0;                                  // experiment F
    std::string faultNode;  // experiment E ("" : the node the resilience analysis finds most critical)
    double faultStart = 4.0, faultEnd = 8.0;  // s
    std::vector<double> sweep{800.0, 900.0, 1000.0, 1100.0, 1200.0};  // Hz, the frequency response
    double mapHalfSize = 0.6;  // m, the field map around the target (plane of the target)
    int mapPoints = 25;
    std::vector<FpcmShunt> shunts;  // experiment D's candidates (empty: open, short and four resistances)
    nlohmann::json toJson() const;
};
Result<Can1Options> can1OptionsFromJson(const nlohmann::json& j);

// The field a drive makes, measured as the study measures every experiment's.
struct Can1Field {
    double targetPressure = 0.0;    // Pa, |p| at the target sensor
    double unwantedPressure = 0.0;  // Pa, |p| at the quiet-zone sensor
    double targetMeanSquare = 0.0, quietMeanSquare = 0.0;  // Pa^2, over the regions
    double concentration = 0.0;     // the target region's analysis
    double peakX = 0.0, peakY = 0.0;  // m, the map's largest |p|^2
    double spotWidthX = 0.0, spotWidthY = 0.0;  // m, its width at half the peak
    bool spotBounded = false;
    double sidelobeDb = 0.0;         // the largest |p|^2 outside the main lobe against the peak, dB
    double injected = 0.0, radiated = 0.0, dissipated = 0.0, residual = 0.0;  // W
    std::vector<double> sweep;       // Pa, |p| at the target over the options' sweep (the same drive)
    nlohmann::json toJson() const;
};

struct Can1Experiment {
    std::string id, title;
    std::string status = "computed";  // computed, deferred
    nlohmann::json results = nlohmann::json::object();
    std::vector<std::string> findings, notes;
    nlohmann::json toJson() const;
};

struct Can1Study {
    std::string system;
    Can1Options options;
    std::vector<std::string> cooperating;  // the actuators the study drives
    std::vector<Can1Experiment> experiments;
    nlohmann::json table = nlohmann::json::array();  // one row per experiment: the outcomes side by side
    std::vector<std::string> conclusions, limitations;
    nlohmann::json toJson() const;
};

Result<Can1Field> measureCan1Field(const distributed::System& system, const Can1Options& options, const std::map<std::string, Complex>& drive,
                                   const NetworkOptions& network);
Result<Can1Study> runCan1(const Project& project, const Can1Options& options, JobContext* context = nullptr);

}  // namespace resonant::coupling
