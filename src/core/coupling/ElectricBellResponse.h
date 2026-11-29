#pragma once

// The Electric Bell's coupled response (REQ-CHAT-20261128-062, -063; RES-BELL-011..015;
// ADR-000247): the prescribed source's field on the resonator's face,
// the resonator's modes, the piezoelectric coupling and the load circuit solved
// together, in the frequency domain and in time, with every energy pathway in the
// existing conversion chain and ledger (conversion/ConversionStage).
//
// The equations are those of conversion/Transduction: the generalized forces come
// from coupling/AcousticLoading (the pressure integrated over the face with each
// mode's shape), the radiation of the moving face is a damping matrix
// R_rad s s^T / S_1^2 over the modes' displaced areas s, and the electrical state
// acts back on the structure. Two fidelities:
// - reduced-order: the lumped single mode of mechanics/PiezoelectricBeam;
// - modal: several Rayleigh-Ritz modes (mechanics/ModalHarvester).
//
// The accounting boundary is the resonator with its transducer and circuit. Its
// input is the work the blocked pressure does on the moving face. Leaving it: the
// sound the face radiates, the heat of the structural damping, the power in the
// load. The source's own power and the sound that passes by are outside the
// boundary and are reported as references, never as inputs.

#include "conversion/ConversionStage.h"
#include "conversion/Transduction.h"
#include "coupling/AcousticLoading.h"
#include "coupling/ElectricBell.h"

namespace resonant::coupling {

struct BellSolveOptions {
    BellFidelity fidelity = BellFidelity::ReducedOrder;  // ReducedOrder or Modal
    int modes = 3;             // Modal
    bool radiation = true;     // the face's radiation damping
    int pointsAlong = 16, pointsAcross = 4;
    accounting::Tolerances tolerances;  // of the stage balances and joins
    nlohmann::json toJson() const;
};

// An efficiency or ratio with what it is a ratio of (Part V.4).
struct BellRatio {
    std::string id, name, numerator, denominator, interval, boundary;
    double value = 0.0;
    bool efficiency = true;  // false: a ratio that is not bounded by one
    nlohmann::json toJson() const;
};

struct BellHarmonicResult {
    double frequency = 0.0;  // Hz
    BellFidelity fidelity = BellFidelity::ReducedOrder;
    int modes = 1;
    FaceLoad load;                      // the first mode's load, with the field's references
    std::vector<Complex> forces;        // N, per mode
    FaceRadiation radiation;
    conversion::HarmonicSolution solution;
    Complex tipDisplacement, tipVelocity;   // m, m/s (the sum of the modes)
    Complex voltage, current, charge;       // at the terminals; the current through the load
    conversion::LoadPhasors loadState;
    // Time-averaged powers, W.
    double inputPower = 0.0;        // the blocked pressure's work on the face
    double radiatedPower = 0.0;     // sound radiated by the moving face
    double absorbedPower = 0.0;     // input - radiated
    double structuralLoss = 0.0;
    double transferredPower = 0.0;  // structure -> circuit through the piezoelectric coupling
    double terminalPower = 0.0;     // 1/2 Re(V conj(I)) at the load
    double loadPower = 0.0;         // in the resistor (the useful output)
    double peakLoadPower = 0.0;     // the largest instantaneous power in the resistor
    // Time-averaged stored energies, J.
    double kineticEnergy = 0.0, elasticEnergy = 0.0, electricalEnergy = 0.0;
    // References outside the accounting boundary.
    double incidentIntensity = 0.0, incidentPowerOnFace = 0.0, sourcePower = 0.0;
    std::vector<BellRatio> ratios;
    double maxStrain = 0.0;         // the largest bending strain amplitude, at the root's outer fibre
    double linearity = 0.0;         // the blocked pressure amplitude over the ambient pressure
    conversion::ConversionChain chain;
    conversion::ChainReport report;
    bool verified = false;          // every stage balance and join within tolerance
    std::vector<std::string> assumptions, outsideBoundary, warnings;
    nlohmann::json toJson() const;
};

// frequencyHz = 0: the source's frequency. A nonlinear circuit (the rectifier) has no
// harmonic solution and is refused: use the transient.
Result<BellHarmonicResult> solveBellHarmonic(const ElectricBellSystem& system, double frequencyHz = 0.0, const BellSolveOptions& options = {});

struct BellTransientOptions {
    BellSolveOptions solve;
    double duration = 0.0;      // s
    double stepsPerPeriod = 200.0;  // of the fastest mode kept
    int samples = 2000;         // about this many kept
    double energyTolerance = 1e-6;
};

struct BellTransientSample {
    double time = 0.0;
    double pressure = 0.0;       // Pa, incident, at the middle of the face
    double force = 0.0;          // N, the first mode's generalized force
    double tipDisplacement = 0.0, tipVelocity = 0.0;
    double voltage = 0.0, storageVoltage = 0.0;
    double inputPower = 0.0, loadPower = 0.0;  // W, instantaneous
    // Cumulative energies since the start, J.
    double work = 0.0, radiated = 0.0, structuralLoss = 0.0, transferred = 0.0, useful = 0.0, circuitLoss = 0.0;
    double kinetic = 0.0, elastic = 0.0, electricalStored = 0.0;
    double residual = 0.0;
};

struct BellTransientResult {
    BellFidelity fidelity = BellFidelity::ReducedOrder;
    int modes = 1;
    double step = 0.0, duration = 0.0;
    double arrival = 0.0;  // s: when the sound first reaches the face
    std::vector<BellTransientSample> samples;
    // Over the whole run, J.
    double work = 0.0, radiated = 0.0, structuralLoss = 0.0, useful = 0.0, circuitLoss = 0.0;
    double storedMechanical = 0.0, storedElectrical = 0.0;  // at the end
    double peakLoadPower = 0.0, averageLoadPower = 0.0;     // W; the average over the run
    double maxResidual = 0.0, relativeResidual = 0.0, transferResidual = 0.0;
    bool balanced = false;
    int switches = 0;
    std::vector<BellRatio> ratios;
    conversion::ConversionChain chain;   // energies over the run (J)
    conversion::ChainReport report;
    bool verified = false;
    std::vector<std::string> assumptions, outsideBoundary, warnings;
    nlohmann::json toJson(bool withSamples = true) const;
};
Result<BellTransientResult> solveBellTransient(const ElectricBellSystem& system, const BellTransientOptions& options);

}  // namespace resonant::coupling
