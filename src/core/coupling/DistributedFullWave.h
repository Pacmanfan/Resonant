#pragma once

// The full-wave reference of a distributed network (Prompt 38 stage 2, REQ-CHAT-20261128-174;
// RES-DPS-013, ADR-000283).
//
// The network operator (coupling/DistributedNetwork.h) is a reduced-order model. This check runs
// the same acoustic network as one fully coupled spatial simulation with fdtd::run: a 3-D grid of
// the system's medium around the apertures with absorbing layers on every face, the driven
// apertures as volume-velocity point sources (a continuous wave switched on with a ramp), the
// Helmholtz ports as lumped resonators coupled to their cells (fdtd::GridResonator). After the
// field has settled, the harmonic pressure at the field points and the volume velocity into each
// resonator are compared with the operator solved at the same (grid-snapped) positions.
//
// What differs by construction and is stated with the result: the grid adds its own cell reactance
// (about that of a sphere of the cell's volume, rho / (4 pi 0.62 dx)) to each resonator's neck
// inertance rho L_eff / S; the grid has numerical dispersion; every pair of apertures acts on every
// other in the grid, whatever couplings the system declares.
//
// Refused: ducts and lumped-impedance ports (no grid element represents them here) and systems
// whose grid would exceed the cell limit.

#include "coupling/DistributedNetwork.h"

#include <array>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

struct FullWaveOptions {
    double cellsPerWavelength = 12.0;
    double margin = 0.0;            // m around the apertures and points; 0: half a wavelength
    int pmlCells = 12;
    double windowPeriods = 6.0;     // periods of the harmonic analysis at the end of the run
    double settlePeriods = 0.0;     // extra periods before the window; 0: from the crossing time and the resonators' Q
    long cellLimit = 4000000;       // refuse larger grids
    int threads = 4;                // CPU threads (0: all)
    std::vector<Vec3> fieldPoints;  // m: where the pressure is compared
};

struct FullWavePoint {
    Vec3 requested = Vec3::Zero(), position = Vec3::Zero();  // as asked, and the cell centre used
    Complex network{0.0, 0.0}, fullWave{0.0, 0.0};          // Pa
    double magnitudeRatio = 0.0;    // |full wave| / |network|
    double phaseDifference = 0.0;   // rad, arg(full wave / network)
};

struct FullWaveResonator {
    std::string port;  // node.interface
    Complex network{0.0, 0.0}, fullWave{0.0, 0.0};  // m^3/s into the resonator
    double magnitudeRatio = 0.0, phaseDifference = 0.0;
};

struct FullWaveCheck {
    double frequency = 0.0;
    double dx = 0.0, dt = 0.0;
    std::array<int, 3> cells{0, 0, 0};  // interior
    long steps = 0;
    double simulatedTime = 0.0;  // s
    double elapsedSeconds = 0.0;
    double largestSnap = 0.0;    // m: the farthest an aperture or point moved to its cell centre
    std::vector<FullWavePoint> points;
    std::vector<FullWaveResonator> resonators;
    double largestMagnitudeError = 0.0;  // max | ratio - 1 | over points and resonators
    double largestPhaseError = 0.0;      // rad
    NetworkSolution network;             // the operator at the snapped positions
    std::string backend;
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};

Result<FullWaveCheck> fullWaveCheck(const distributed::System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                    const FullWaveOptions& options = {}, JobContext* context = nullptr);

}  // namespace resonant::coupling
