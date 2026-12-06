#pragma once

// Distributed physical systems in the visualization engine (Prompt 38 stage 6, REQ-CHAT-20261128-178;
// RES-DPS-036, ADR-000303): the physical network, the wave field, the material state, the distributed
// control and the energy accounting as datasets of the visualization data model (RES-VIS), grouped by
// domain - no separate rendering architecture, and nothing shown that was not computed by the network
// operator (coupling/DistributedNetwork.h) or recorded by a run (coupling/DistributedCoordination.h).
//
//   network   the nodes at their positions (operating mode, kind), the physical couplings as lines from
//             interface to interface with their travel time and direction, the information channels as
//             lines from the source to each destination with their latency and transport. Couplings and
//             channels are separate datasets in separate units: a channel is never drawn as power, a
//             coupling never as a message.
//   wave      on a plane: the pressure phasor (harmonic, peak, e^{+j omega t}), the particle velocity
//             from the momentum equation of each compact monopole (v = (jk + alpha + 1/r) p r / (j omega
//             rho)), the time-averaged intensity 1/2 Re(p v*), the interference (|sum of the inputs'
//             fields|^2 over the sum of their |.|^2) and the field the passive apertures re-radiate
//             (scattering by the nodes; walls do not reflect: not modelled). Regions are outlined.
//   material  at the material ports: the layer's modulus, loss factor, stiffness and voltage, and a
//             switching history on its own time axis. A lumped strip has no orientation: no anisotropy
//             glyph is drawn.
//   control   series on the run's simulated-time axis (one axis for all, so they play back together):
//             the target's true, reported and optimal pressure, the efficiency, every node's command,
//             true / measured / estimated pressure, its clock's synchronization error and its operating
//             mode; the channels' measured mean latency.
//   energy    every node's injected, radiated and absorbed power, the power each coupling carries, and
//             the network's energy pathway (a Sankey diagram from the network ledger: entering, useful,
//             losses, radiated, residual, with the control overhead outside the physical balance).

#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedMaterials.h"
#include "coupling/DistributedNetwork.h"
#include "visualization/EnergyFlow.h"
#include "visualization/FieldDataset.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <set>
#include <string>
#include <vector>

namespace resonant::coupling {

struct FieldPlane {
    Vec3 origin = Vec3::Zero();
    Vec3 u = Vec3::UnitX(), v = Vec3::UnitY();  // the plane's edges (m): it spans origin + a u + b v, a, b in [0, 1]
    int nu = 41, nv = 41;
};
Result<FieldPlane> fieldPlaneFromJson(const nlohmann::json& j);
// The horizontal plane at the lowest node's height (every node on or above it) covering their positions with a margin.
FieldPlane automaticPlane(const distributed::System& system);

struct SwitchingView {
    std::string port;  // node.interface
    FpcmShunt from, to;
    double duration = 0.0;
    int samples = 40;
};

struct DistributedSceneOptions {
    double frequencyHz = 0.0;
    std::map<std::string, Complex> drive;
    std::string driveDescription;
    NetworkOptions network;
    const NetworkSolution* solution = nullptr;     // shown as it is (a run's last field); else solved here
    const distributed::System* physical = nullptr; // where the nodes are now (a run's moves); else the system
    const CoordinationRecord* record = nullptr;    // the control series
    std::optional<FieldPlane> plane;               // none: automaticPlane
    bool wave = true;
    std::optional<SwitchingView> switching;
    std::set<std::string> useful;                  // ports whose absorbed power is useful (the pathway)
    double communicationPower = 0.0;               // W of coordination overhead in the pathway
};

struct DistributedSceneItem {
    std::string domain;        // network, wave, material, control, energy
    std::string id, title;
    std::string presentation;  // points, lines, plane, vectors, plot
    std::vector<std::string> tuples;  // what each point or cell is (node, coupling, channel -> destination), for linked selection
    visualization::FieldDataset dataset;
    // A colour scale fixed by what the values mean, the same for every drive (0 to colorTop, in the dataset's unit), and
    // what its top is; without one a view scales to the values (REQ-AUTO-20261206-006).
    std::optional<double> colorTop;
    std::string colorTopMeaning;
};

struct DistributedScene {
    std::vector<DistributedSceneItem> items;
    visualization::EnergyPathway pathway;
    std::vector<std::string> notes;
    double time = 0.0;  // s: the run's time the network datasets show (0 without a run)
    const DistributedSceneItem* find(const std::string& id) const;
    nlohmann::json toJson(bool values = false) const;
};

Result<DistributedScene> distributedScene(const distributed::System& system, const DistributedSceneOptions& options);

// The particle velocity (m/s, complex, peak) of the solved network at a point, from each radiating
// aperture's monopole field through the linear inviscid momentum equation.
Eigen::Vector3cd particleVelocityAt(const NetworkSolution& solution, const Vec3& point);

}  // namespace resonant::coupling
