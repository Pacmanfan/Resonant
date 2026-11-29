#pragma once

// A linear electromechanical transduction system and its solutions
// (REQ-CHAT-20261128-062, RES-BELL-011, ADR-000247): the reusable coupling
// between a resonant structure and an electrical circuit.
//
//     M q'' + D q' + K q + G e = f(t)        n mechanical (modal) coordinates q
//     E e' + A e = G^T q'                    m electrical states e
//
// A piezoelectric transducer has the terminal voltage as its electrical state
// (G = theta in N/V, E the capacitance at the terminals, A the load's
// conductance). An electromagnetic generator has the coil current (G = B l in
// N/A, E the inductance, A the coil's and the load's resistance). Both are the
// same equations, and both are solved here, two-way: the electrical state acts
// back on the structure through G e, so the load changes the resonance and the
// damping. A short-circuited piezoelectric transducer has no electrical state.
//
// Energy: with T = 1/2 q'^T M q', U = 1/2 q^T K q and W = 1/2 e^T E e,
//     d/dt (T + U) = f^T q' - q'^T D q' - q'^T G e
//     d/dt W       = e^T G^T q' - e^T A e
// so q'^T G e leaves the structure and enters the circuit as the same number.
// D splits into the structure's own damping and the radiation into the
// surrounding medium; A splits into the useful load and other electrical loss.
//
// Frequency domain: one complex linear solve, with its residual checked.
// Time domain: classical fourth-order Runge-Kutta at a fixed step, the energy
// integrals carried along by the same rule so that the balance T + U + W +
// losses - work is an independent check of the integration. An optional
// nonlinear port (conversion/LoadCircuit: the rectifier) replaces the linear
// electrical equation for a single voltage state.

#include "conversion/LoadCircuit.h"
#include "foundation/Result.h"

#include <Eigen/Dense>

#include <complex>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace resonant::conversion {

struct TransductionSystem {
    std::string mechanism;        // piezoelectric, electromagnetic, ...
    std::string electricalState;  // "voltage" (V) or "current" (A): what e is
    Eigen::VectorXd mass, stiffness;            // modal, n
    Eigen::VectorXd structuralDamping;          // N s/m, n: lost to heat in the structure
    Eigen::MatrixXd radiationDamping;           // n x n, symmetric: carried away by the medium (empty: none)
    Eigen::MatrixXd coupling;                   // G, n x m
    Eigen::MatrixXd storage;                    // E, m x m, symmetric positive definite
    Eigen::MatrixXd usefulLoss, otherLoss;      // A = useful + other, m x m, symmetric positive semidefinite
    int coordinates() const { return int(mass.size()); }
    int states() const { return int(coupling.cols()); }
    Eigen::MatrixXd damping() const;            // D = diag(structural) + radiation
    Eigen::MatrixXd loss() const { return usefulLoss + otherLoss; }
    Status validate() const;
};

// Time-averaged powers (W) and energies (J) of a steady harmonic state.
struct HarmonicEnergy {
    double input = 0.0;           // 1/2 Re(f^H v): the work of the applied forces
    double structuralLoss = 0.0;  // in the structure's damping
    double radiated = 0.0;        // carried away by the medium
    double transferred = 0.0;     // from the structure into the circuit: 1/2 Re(v^H G e)
    double useful = 0.0;          // in the load
    double otherLoss = 0.0;       // other electrical loss
    double kinetic = 0.0, elastic = 0.0, electrical = 0.0;  // J, time-averaged stored
    double mechanicalResidual = 0.0;  // input - structural - radiated - transferred
    double electricalResidual = 0.0;  // transferred - useful - other
};

struct HarmonicSolution {
    double frequency = 0.0;  // Hz
    Eigen::VectorXcd displacement, velocity;  // q, j omega q
    Eigen::VectorXcd electrical;              // e
    HarmonicEnergy energy;
    double residual = 0.0;   // the solved equations' relative residual (normwise backward error)
    bool converged = false;  // residual within the tolerance
};
// The steady response to forces f e^{j omega t}. Refused when the residual exceeds the tolerance.
Result<HarmonicSolution> solveHarmonic(const TransductionSystem& system, const Eigen::VectorXcd& force, double frequencyHz, double tolerance = 1e-9);

// The same harmonic problem by a partitioned (staggered) iteration: the structure is
// solved with the electrical state held, then the circuit with the motion held, until
// neither changes - an independent numerical formulation of the coupling, and the
// place where a coupled solution can fail to converge. The plain iteration diverges
// when the coupling is strong against the damping (near resonance: theta^2 / (|Y| c)
// above one); under-relaxation recovers it, at the cost of iterations. The history of
// the coupling residual is returned, and a solution that has not converged is refused.
struct PartitionedOptions {
    double relaxation = 1.0;   // 1: plain Gauss-Seidel; 0 < r < 1: under-relaxed
    bool aitken = false;       // Aitken's dynamic relaxation from the second iteration on
    int maxIterations = 200;
    double tolerance = 1e-10;  // relative change of the electrical state
};
struct PartitionedSolution {
    HarmonicSolution solution;
    std::vector<double> history;  // the coupling residual per iteration
    int iterations = 0;
    bool converged = false;
    double spectralRadius = 0.0;  // of the plain iteration (estimated): above one it diverges
};
// Unlike solveHarmonic, a run that does not converge returns its history with
// converged = false: the caller must look. `requireConvergence` turns that into a failure.
Result<PartitionedSolution> solveHarmonicPartitioned(const TransductionSystem& system, const Eigen::VectorXcd& force, double frequencyHz,
                                                     const PartitionedOptions& options = {}, bool requireConvergence = true);

struct TransientOptions {
    double step = 0.0;      // s
    double duration = 0.0;  // s
    int stride = 1;         // keep every stride-th step in the trace
    // The step must resolve the fastest mode and the fastest electrical time constant:
    // refused above 1 / (stepsPerPeriod f_max) and above E / A / stepsPerTimeConstant.
    double stepsPerPeriod = 20.0;
    // Relative energy-balance tolerance: |residual| against the larger of the work done and the energy stored.
    double energyTolerance = 1e-6;
};

struct TransientSample {
    double time = 0.0;
    Eigen::VectorXd displacement, velocity, electrical;
    double storage = 0.0;       // V on the rectifier's storage capacitor (0 otherwise)
    double force0 = 0.0;        // the first coordinate's force, N
    // Cumulative energies since the start, J.
    double work = 0.0, structuralLoss = 0.0, radiated = 0.0, transferred = 0.0, useful = 0.0, otherLoss = 0.0;
    double kinetic = 0.0, elastic = 0.0, electricalStored = 0.0;
    double inputPower = 0.0, usefulPower = 0.0;  // W, instantaneous
    double residual = 0.0;      // work - losses - stored, J
};

struct TransientSolution {
    std::vector<TransientSample> samples;
    double step = 0.0;
    double maxResidual = 0.0;       // J, the largest |residual| over the run
    double relativeResidual = 0.0;  // against the larger of the work done and the peak stored energy
    double transferResidual = 0.0;  // J: what left the structure through G minus what the circuit received (0 by construction for the linear circuit; the port's bookkeeping for a rectifier)
    bool balanced = false;          // relativeResidual within the tolerance
    int switches = 0;               // rectifier mode changes
    std::vector<std::string> notes;
};
// From rest. `force(t, f)` fills the n generalized forces. `port` replaces the linear
// electrical equation by a nonlinear load on the single voltage state (the system's E
// is then the source capacitance and its A is ignored).
Result<TransientSolution> solveTransient(const TransductionSystem& system, const std::function<void(double, Eigen::VectorXd&)>& force,
                                         const TransientOptions& options, const LoadCircuit* port = nullptr);

// A piezoelectric transducer with n modes on one pair of terminals and a linear load:
// e = V, G = theta, E = C_p + C_L, A = 1 / R (the load is the useful loss). A short
// circuit has no electrical state.
Result<TransductionSystem> piezoelectricTransduction(const Eigen::VectorXd& mass, const Eigen::VectorXd& stiffness, const Eigen::VectorXd& damping,
                                                     const Eigen::VectorXd& theta, double capacitance, const LoadCircuit& load);
// An electromagnetic (moving-coil) generator on one coordinate: e = i, G = B l, E = L,
// A = R_coil (other loss) + R_load (useful).
Result<TransductionSystem> electromagneticTransduction(double mass, double stiffness, double damping, double forceFactor, double inductance,
                                                       double coilResistance, double loadResistance);

}  // namespace resonant::conversion
