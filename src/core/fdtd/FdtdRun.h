#pragma once

// Running a numerical problem and recording what was asked for.
//
// Nothing is recorded by default except what is cheap: a field is never
// stored at every time step unless snapshots are requested.
#include "fdtd/FdtdGrid.h"
#include "foundation/Id.h"
#include "foundation/Types.h"
#include "simulation/Job.h"

#include <array>
#include <complex>

namespace resonant::fdtd {

struct ProbeSpec {
    Id objectId;
    std::string label;
    Vec3 position = Vec3::Zero();  // world position of the cell centre used
    int i = 0, j = 0, k = 0;       // interior cell
};

struct Recording {
    // Snapshots of the pressure in the region of interest, evenly spaced
    // over the run, the last one at the end. 0 = none.
    int snapshotCount = 0;
    // Harmonic analysis: the complex amplitude at this frequency, from the
    // last `harmonicPeriods` periods of the run. 0 = none.
    double harmonicFrequencyHz = 0.0;
    double harmonicPeriods = 8.0;
    // Energy is sampled this many times over the run.
    int energySamples = 200;
    // Snapshots keep every `snapshotStride`-th cell in each direction (cells
    // 0, s, 2s, ...): a picture of the field for display at a fraction of the
    // memory. 1 = every cell. Probes, energy and field statistics always use
    // every cell; the calculation itself never changes.
    int snapshotStride = 1;
    // Per-cell statistics over the whole run, at full resolution: the largest
    // |p| each cell saw and the integral of p^2 dt (see RunOutput).
    bool fieldStatistics = false;
};

struct Problem {
    GridSpec grid;
    std::vector<GridSource> sources;
    std::vector<ProbeSpec> probes;
    std::vector<GridResonator> resonators;  // lumped resonators coupled to cells (CPU backend only)
    std::vector<EnergyBox> energyBoxes;     // boxes whose energy balance is audited (CPU backend only)
    std::vector<GridPiston> pistons;        // rigid pistons on suspensions (CPU and CUDA backends)
    long steps = 0;
    Recording recording;
};

struct ProbeTrace {
    Id objectId;
    std::string label;
    Vec3 position = Vec3::Zero();
    std::vector<double> pressure;  // Pa; sample n is the pressure at time (n + 1) dt
};

struct RunOutput {
    double dt = 0.0;
    long steps = 0;
    std::vector<ProbeTrace> probes;
    std::vector<double> snapshotTimes;         // s
    std::vector<std::vector<float>> snapshots; // each snapshotCells[0]*[1]*[2], Pa
    int snapshotStride = 1;                    // sample (a, b, c) of a snapshot is cell (a, b, c) * snapshotStride
    std::array<int, 3> snapshotCells{0, 0, 1}; // samples of a snapshot along x, y, z
    // Field statistics (Recording::fieldStatistics), nx*ny*nz each, every time step counted:
    std::vector<float> peakMap;       // Pa, the largest |p| of the cell during the run
    std::vector<float> exposure;               // Pa^2 s, the integral of p^2 dt of the cell over the run
    // Harmonic field, complex peak amplitude with the e^{+jwt} convention:
    // p(t) = Re{ P e^{jwt} } during the analysis window.
    std::vector<std::complex<double>> harmonic;
    double harmonicFrequencyHz = 0.0;
    double harmonicStart = 0.0, harmonicEnd = 0.0;  // s, the analysis window
    std::vector<double> energyTimes, energy;        // J (3D) or J/m (2D)
    // Lumped resonators, in the order of the problem: the volume velocity at each step (sample n at time
    // (n + 1/2) dt), and at the end the energy stored and the energy dissipated in the resistance.
    std::vector<std::vector<double>> resonatorFlow;
    std::vector<double> resonatorEnergy, resonatorDissipated;
    // Audited boxes, in the order of the problem: the energy stored in each at the energy sample times, the
    // cumulative terms at the end, and the largest |residual| seen at a sample time.
    struct BoxRecord {
        std::string label;
        std::vector<double> stored;
        EnergyAudit audit;
        double finalStored = 0.0;
        double largestResidual = 0.0;
    };
    std::vector<BoxRecord> energyBoxes;
    // Pistons, in the order of the problem: the velocity (sample n at time (n + 1/2) dt), the displacement
    // and the pressure's force (sample n at time (n + 1) dt, the force at time n dt) at each step, and at
    // the end the state with the piston's ledger.
    struct PistonRecord {
        std::string label;
        std::vector<double> velocity, displacement, force;
        PistonState final;
    };
    std::vector<PistonRecord> pistons;
    double peakPressure = 0.0;                      // largest |p| seen in the region at a sampled instant
    double elapsedSeconds = 0.0;
    double cellUpdatesPerSecond = 0.0;
    std::string backend;  // where it ran, with the precision
};

struct RunEnd {
    enum class Kind { Completed, Cancelled, Unstable, Invalid };
    Kind kind = Kind::Completed;
    std::string message;
};

// Runs the problem on the backend of problem.grid.compute (the CPU, or CUDA
// when chosen and usable; never switched silently). `context` may be null.
// On Unstable the output holds what was recorded up to the step at which the
// field stopped being finite.
RunEnd run(const Problem& problem, RunOutput& output, JobContext* context = nullptr);

}  // namespace resonant::fdtd
