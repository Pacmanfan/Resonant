#pragma once

// The network operator of a distributed physical system (Prompt 38 stage 2, REQ-CHAT-20261128-174;
// RES-DPS-009..012, ADR-000283; the physics in docs/physics/DISTRIBUTED_NETWORK.md).
//
// The relation y(w) = H(w) x(w) between the nodes' actuators x and their sensors (and any field
// points) y is assembled from the port models of the interfaces and the coupling models of the
// couplings, never from gains. Time convention e^{+jwt}, peak amplitudes (acoustics/Conventions.h).
//
// Acoustic part: modified nodal analysis over the apertures. Unknowns: the pressure p_i at every
// aperture and the volume flow U_i every radiating aperture sends into the medium. Equations:
//   flow conservation   U_i + sum_ducts Y_d p + Y_dev,i p_i = Q_i       (Q: the actuators' inflow)
//   radiation           p_i - sum_j Z_ij U_j = 0                         (radiating apertures)
// with Z_ij = j w rho G_ij / (4 pi), G the free-field Green's function of acoustics::FreeFieldModel,
// only for the pairs a free-field coupling joins (in its direction when it is one-way), and
// Z_ii = rho c k^2 / (4 pi) + j X_i, X_i the unflanged end reactance of the aperture's area (zero
// for a Helmholtz port, whose device carries its own end corrections). A duct coupling stamps its
// exact plane-wave admittance 1 / (j Z sin kL) [cos kL, -1; -1, cos kL], Z = rho w / (k S), with the
// wall-loss wavenumber of acoustics::ductWavenumber. Every passive aperture therefore re-radiates
// what reaches it, which reaches the others: the feedback between nodes is part of the solve.
//
// Orders of interaction: the same matrix split into its local part A0 and the mutual free-field
// terms A1 gives the independent responses x0 = A0^-1 b and single scattering x1 = -A0^-1 A1 x0.
// They are reported (paths, the error of adding independent responses), never used as the answer.
//
// Mechanical part: mechanical.lumped ports joined by mechanical.spring and mechanical.damper
// couplings form an oscillators::Network, solved by oscillators::drivenResponse.
//
// What this is not: a spatial simulation. Apertures are compact monopoles; nothing reflects from
// or transmits through structures between the nodes; no transduction joins a node's acoustic and
// mechanical interfaces. coupling/DistributedFullWave.h runs the fully coupled spatial reference.

#include "acoustics/Medium.h"
#include "coupling/FpcmMechanisms.h"
#include "distributed/DistributedSystem.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "foundation/Result.h"
#include "foundation/Types.h"

#include <Eigen/Core>
#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kDistributedNetworkModelVersion = "1";

// One input x_k: an actuator of a node (volume velocity at an acoustic interface, force at a
// mechanical one).
struct NetworkInput {
    std::string id;  // node/actuator
    std::string node, actuator, interface;
    distributed::Domain domain = distributed::Domain::Acoustic;
    std::string quantity, unit;  // volume-velocity m^3/s; force N
};

// One output y_i: a sensor of a node or a field point.
struct NetworkOutput {
    std::string id;  // node/sensor, or point:<n>
    std::string node, sensor, interface;  // empty for a field point
    distributed::Domain domain = distributed::Domain::Acoustic;
    std::string quantity, unit;  // pressure Pa; displacement m; velocity m/s; acceleration m/s^2
    Vec3 position = Vec3::Zero();
};

struct NetworkOptions {
    std::vector<Vec3> fieldPoints;   // m, system frame: extra outputs (pressure)
    bool includeAttenuation = true;  // the medium's e^(-alpha r)
    // Stage 4: the field-programmable materials the port models name (from the project's fpcm
    // workspace, coupling::networkMaterials), and the ACTUAL shunt of each material-controlled port
    // (node.interface; missing: open). The shunt is the material's internal state, never a gain.
    std::map<std::string, fpcm::FieldResponsiveMaterial> materials;
    std::map<std::string, FpcmShunt> shunts;
};

// An aperture or a mechanical coordinate of the solved network.
struct PortState {
    std::string id;  // node.interface
    std::string node, interface;
    distributed::Domain domain = distributed::Domain::Acoustic;
    std::string model;  // its port model (acoustic.rigid when none is stated)
    Vec3 position = Vec3::Zero();
    bool radiating = false;  // opens into the medium (acoustic)
    double ka = 0.0;         // k times the radius of its area (0: no area stated)
    Complex pressure{0.0, 0.0};      // Pa
    Complex radiatedFlow{0.0, 0.0};  // m^3/s, into the medium
    Complex deviceFlow{0.0, 0.0};    // m^3/s, into its device
    Complex inputFlow{0.0, 0.0};     // m^3/s, from its actuators
    Complex displacement{0.0, 0.0};  // m (mechanical)
    Complex force{0.0, 0.0};         // N, from its actuators (mechanical)
    double injected = 0.0;   // W, by its actuators
    double radiated = 0.0;   // W, into the medium
    double absorbed = 0.0;   // W, by its device (acoustic) or its own damper (mechanical)
    // Material-controlled ports (stage 4): the chain's last two links at this frequency.
    std::string material, shunt;   // the fpcm material and its actual shunt
    Complex modulus{0.0, 0.0};     // Pa, Y_eff of the layer (the constitutive response)
    double layerStiffness = 0.0;   // N/m, Re(Y_eff) w t / L
    double lossFactor = 0.0;       // Im / Re of the layer's modulus
    double shuntPower = 0.0;       // W, taken by the shunt (the layer's loss, delivered to the circuit)
    double layerVoltage = 0.0;     // V, amplitude across the electrodes
};

// One coupling as the solve used it.
struct CouplingState {
    std::string id, model, mechanism;
    std::string from, to;  // node.interface
    std::string computedBy;  // network operator; full-wave run only; no solver (interface model)
    bool computed = false;
    bool oneWay = false;
    std::string fidelity;
    double length = 0.0;       // m: the straight line (free field), the duct's length
    double delay = 0.0;        // s: length / c (free field), length / phase speed (duct)
    double phase = 0.0;        // rad: -k length (free field), the duct's own phase
    double attenuation = 1.0;  // e^(-alpha length) of the medium, or of the duct's losses
    Complex transfer{0.0, 0.0};  // free field: Z_to,from (Pa per m^3/s); duct: p_to / p_from; spring/damper: N/m
    bool inBand = true;        // the solved frequency is inside the coupling's band
    double power = 0.0;        // W delivered at `to` by `from` through this coupling
    double powerReverse = 0.0; // W delivered at `from` by `to`
    double dissipated = 0.0;   // W lost inside the coupling (duct walls, a damper)
    std::vector<std::string> notes;
};

// An output with what it is made of.
struct OutputState {
    NetworkOutput output;
    Complex value{0.0, 0.0};
    std::vector<Complex> byInput;  // H(i, k) x_k: what each input contributes, through the whole network
    std::vector<Complex> byPort;   // acoustic field points: the radiation of each radiating port (same order as `ports`)
    Complex direct{0.0, 0.0}, singleScattering{0.0, 0.0}, multipleScattering{0.0, 0.0};  // acoustic outputs, by order
};

struct NetworkEnergy {
    double injected = 0.0;     // W, by every acoustic actuator
    double radiated = 0.0;     // W, into the medium by every radiating aperture
    double absorbed = 0.0;     // W, by the acoustic devices
    double ductLoss = 0.0;     // W, in the duct walls
    double residual = 0.0;     // injected - radiated - absorbed - ductLoss
    double mechanicalSupplied = 0.0, mechanicalDissipated = 0.0, mechanicalResidual = 0.0;  // W
    // The radiated power can be compared with a far-field integral: every pair of radiating apertures
    // coupled, every coupling reciprocal, no attenuation.
    bool farFieldComparable = false;
};

struct NetworkSolution {
    std::string system;
    double frequency = 0.0;  // Hz
    acoustics::Medium medium;
    double wavenumber = 0.0;  // rad/m
    std::vector<NetworkInput> inputs;
    std::vector<NetworkOutput> outputs;
    Eigen::MatrixXcd H;    // outputs x inputs
    Eigen::VectorXcd x, y;
    std::vector<PortState> ports;
    std::vector<CouplingState> couplings;
    std::vector<OutputState> detail;  // one per output
    NetworkEnergy energy;
    std::vector<double> inputPower;       // W per input, in the combined drive
    std::vector<double> inputPowerAlone;  // W per input, acting alone
    // How wrong it would be to add the nodes' independent responses (order 0), or to stop at single
    // scattering: || y_acoustic - approximation || / || y_acoustic ||.
    double independentResponseError = 0.0, singleScatteringError = 0.0;
    bool reciprocal = true;   // no one-way coupling
    // The acoustic linear solve (RES-DPS-042): || A T - B || / || B || of the factorized system and the
    // LU's reciprocal condition estimate (1: perfectly conditioned; near 0: the result is not to be trusted).
    double solveResidual = 0.0;
    double reciprocalCondition = 1.0;
    bool complete = true;     // every pair of radiating apertures joined by a free-field coupling
    std::string fidelity;
    std::vector<std::string> assumptions, warnings, notComputed;
    // The radiating apertures and their flows: what the field anywhere is made of.
    std::vector<Vec3> sourcePositions;
    std::vector<Complex> sourceFlows;     // m^3/s, the solution
    Eigen::MatrixXcd sourceTransfer;      // radiating apertures x inputs: flow per unit input
    bool attenuation = true;
    nlohmann::json toJson() const;
};

// The network's inputs and outputs, in the order of H.
std::vector<NetworkInput> networkInputs(const distributed::System& system);
std::vector<NetworkOutput> networkOutputs(const distributed::System& system, const std::vector<Vec3>& fieldPoints = {});

// The medium of the system's environment: density and sound speed (and attenuation, 1/m), or the
// temperature for dry air. Fails without either.
Result<acoustics::Medium> networkMedium(const distributed::System& system);

// Solves the network at one frequency for the inputs given by id (node/actuator; missing: zero).
Result<NetworkSolution> solveNetwork(const distributed::System& system, double frequencyHz,
                                     const std::map<std::string, Complex>& drive, const NetworkOptions& options = {});
Result<std::vector<NetworkSolution>> sweepNetwork(const distributed::System& system, const std::vector<double>& frequenciesHz,
                                                  const std::map<std::string, Complex>& drive, const NetworkOptions& options = {});

// How long each resonant port rings after a change (RES-DPS-042): its amplitude decay time at the
// frequency, from its own parameters - a Helmholtz port 2 M / (R_viscous + R_radiation), a piezo membrane
// 2 m / (c + R_radiation S^2), a mechanical.lumped or piezo-shunted port 2 m / c with its own damper (infinite without
// one). Ports without a resonance (rigid, impedance) have none. The radiation resistance is the free
// monopole's rho c k^2 / (4 pi). With a solution of the network at the frequency, a material port's shunt
// adds its loss, Im(k_layer) / w = lossFactor k_layer / w, to the damping; without one it is left out, as
// coupling dampers are (both shorten the decay, so the estimate errs long).
struct PortDecay {
    std::string port;   // node.interface
    std::string model;
    double time = 0.0;  // s
    std::string basis;
};
std::vector<PortDecay> portDecayTimes(const distributed::System& system, double frequencyHz, const NetworkSolution* solved = nullptr);

// The pressure the solved network radiates at a point (the sum of every radiating aperture's
// monopole field), and the contribution of each input to it.
Complex fieldAt(const NetworkSolution& solution, const Vec3& point);
std::vector<Complex> fieldByInput(const NetworkSolution& solution, const Vec3& point);

// The radiated power from the field itself: |p|^2 / (2 rho c) integrated over a sphere of the given
// radius around the radiating apertures (Gauss-Legendre in cos theta, uniform in phi).
double farFieldPower(const NetworkSolution& solution, double radius, int polar = 48, int azimuthal = 96);

// How a port's state reaches the others: every output with the port as it is and with the port made
// inert (acoustic: rigid, its device removed; mechanical: its coordinate held). One entry per
// non-rigid acoustic port and per mechanical port.
struct PortInfluence {
    std::string port;  // node.interface
    std::string change;  // what was changed
    std::vector<std::string> outputs;
    std::vector<double> with, without;  // |y|
    std::vector<double> changeDb;       // 20 log10(|with| / |without|)
    double injectedWith = 0.0, injectedWithout = 0.0;  // W
};
Result<std::vector<PortInfluence>> portInfluence(const distributed::System& system, double frequencyHz,
                                                 const std::map<std::string, Complex>& drive, const NetworkOptions& options = {});

// The field in a region (an axis-aligned box of the system) sampled on n x n x n points, and what it
// is made of: the contribution of each input, interference (coherent over incoherent), the paths
// (direct, single and multiple scattering) and whether the configuration concentrates energy there
// or only radiates more of it.
struct RegionAnalysis {
    std::string region;
    int samples = 0;
    double meanSquarePressure = 0.0;  // Pa^2, mean |p|^2 over the samples
    double meanIntensity = 0.0;       // W/m^2, mean |p|^2 / (2 rho c)
    double peakPressure = 0.0;        // Pa
    std::vector<std::string> inputs;
    std::vector<double> inputMeanSquare;  // Pa^2: each input's contribution alone (through the network)
    std::vector<double> inputPhase;       // rad: of its contribution at the region's centre, relative to the total
    double incoherentMeanSquare = 0.0;    // Pa^2, sum of the inputs' mean squares
    double interferenceGain = 0.0;        // meanSquare / incoherent
    double directShare = 0.0, singleShare = 0.0, multipleShare = 0.0;  // of the mean |p|^2 by order (|.|^2 of each part)
    double injected = 0.0;                // W, all inputs together
    double injectedIncoherent = 0.0;      // W, the sum of each input alone
    double powerGain = 0.0;               // injected / injectedIncoherent
    double concentration = 0.0;           // interferenceGain / powerGain: above 1, the region gains more than the total
    nlohmann::json toJson() const;
};
Result<RegionAnalysis> analyzeRegion(const distributed::System& system, std::string_view region, double frequencyHz,
                                     const std::map<std::string, Complex>& drive, int samplesPerAxis = 3,
                                     const NetworkOptions& options = {});

}  // namespace resonant::coupling
