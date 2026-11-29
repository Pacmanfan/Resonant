#pragma once

// Parameter studies of the Electric Bell (REQ-CHAT-20261128-066, RES-BELL-020..022):
// one design's figures of merit, its frequency response, sweeps of any parameter,
// of the material and of the load, and the comparison of two revisions.
//
// Every number comes from the coupled solution (coupling/ElectricBellResponse): a
// study evaluates designs, it has no model of its own. A sweep either keeps the
// drive frequency fixed - then a design that detunes itself loses power, which is
// what would happen - or re-tunes the drive to each design's power resonance. The
// two are different questions and the sweep says which it answered.

#include "coupling/ElectricBellResponse.h"

namespace resonant::coupling {

// The figures of merit of one design at one drive frequency.
struct BellMetrics {
    double frequency = 0.0;            // Hz, the drive
    double tipDisplacement = 0.0;      // m, amplitude
    double voltage = 0.0, current = 0.0;  // V, A, amplitudes
    double loadPower = 0.0;            // W, time-averaged
    double inputPower = 0.0;           // W
    double conversionEfficiency = 0.0; // load power over the power the sound delivers to the face
    double captureRatio = 0.0;         // load power over intensity times face area (not bounded by one)
    double maxStrain = 0.0;            // at the root's outer fibre
    double maxStress = 0.0;            // Pa: that strain times the stiffest layer's modulus
    double shortCircuitHz = 0.0, openCircuitHz = 0.0;  // of the first mode
    double couplingSquared = 0.0;
    double mass = 0.0;                 // kg, the beam and its tip mass
    double piezoVolume = 0.0;          // m^3 of piezoelectric material
    bool verified = false;             // the energy accounting of the solution
    std::vector<std::string> warnings;
    nlohmann::json toJson() const;
};
// frequencyHz = 0: the system's source frequency.
Result<BellMetrics> bellMetrics(const ElectricBellSystem& system, double frequencyHz = 0.0, const BellSolveOptions& options = {});

struct BellFrequencyResponse {
    std::vector<double> frequency;                           // Hz
    std::vector<double> tipDisplacement, voltage, loadPower, conversionEfficiency, phase;  // phase of the tip against the force, rad
    // The response peaks, refined between the grid points.
    double displacementResonance = 0.0;   // Hz, the largest tip deflection
    double powerResonance = 0.0;          // Hz, the largest load power (0 when the circuit takes none)
    double peakPower = 0.0;               // W
    double halfPowerBandwidth = 0.0;      // Hz, between the half-power points of the load power (of the squared deflection when no power is taken)
    double quality = 0.0;                 // resonance over bandwidth
    std::string circuit;                  // the circuit kind it was computed for
    BellFidelity fidelity = BellFidelity::ReducedOrder;
    nlohmann::json toJson() const;
};
Result<BellFrequencyResponse> bellFrequencyResponse(const ElectricBellSystem& system, double startHz, double endHz, int points,
                                                    const BellSolveOptions& options = {});

// The response with the terminals open, shorted and loaded as defined: the two limits
// of the resonance and where the load puts it.
struct BellResonanceExploration {
    BellFrequencyResponse open, shorted, loaded;
    double shift = 0.0;  // Hz, open-circuit minus short-circuit displacement resonance
    nlohmann::json toJson() const;
};
Result<BellResonanceExploration> bellResonanceExploration(const ElectricBellSystem& system, double startHz, double endHz, int points,
                                                          const BellSolveOptions& options = {});

struct BellSweepPoint {
    double value = 0.0;       // the swept parameter (SI); the index for a material sweep
    std::string label;        // the material's name, or the value as text
    bool valid = false;
    std::string failure;      // why a point was refused
    BellMetrics metrics;
};

struct BellSweep {
    std::string parameter, unit;   // a path of bellParameters, "frequency" or "material"
    bool retuned = false;          // the drive followed each design's power resonance
    std::vector<BellSweepPoint> points;
    int best = -1;                 // the valid point of highest load power
    int mostEfficient = -1;        // the valid point of highest conversion efficiency
    nlohmann::json toJson() const;
};
// parameter: a path ("circuit.resistance", "resonator.layers.1.thickness", "resonator.dampingRatio", ...) or
// "frequency" (the drive). retune: move the drive to each design's power resonance (not for "frequency").
// A value the definition refuses becomes an invalid point with its reason; the sweep goes on.
Result<BellSweep> bellSweep(const ElectricBellSystem& system, const std::string& parameter, const std::vector<double>& values, bool retune = false,
                            const BellSolveOptions& options = {});
Result<BellSweep> bellMaterialSweep(const ElectricBellSystem& system, int transducer, const std::vector<std::string>& materials, bool retune = true,
                                    const BellSolveOptions& options = {});

// The drive frequency of the largest load power near the first resonance (between
// 0.8 f_sc and 1.2 f_oc); the short-circuit resonance when the circuit takes no power.
Result<double> bellPowerResonance(const ElectricBellSystem& system, const BellSolveOptions& options = {});

// A design revision: what was changed from what, how it was solved and what came out.
struct BellRevision {
    std::string id, label, parent;   // parent: the revision it was derived from ("" for an original)
    std::string provenance;          // "original", "manual edit", "sweep <parameter>", "optimization <run>"
    ElectricBellSystem system;
    BellSolveOptions options;
    BellMetrics metrics;
    nlohmann::json toJson() const;
    static Result<BellRevision> fromJson(const nlohmann::json& j);
};
// Evaluates the design and records it. The system is copied: a later change to the caller's leaves the revision as it was.
Result<BellRevision> makeRevision(const std::string& id, const std::string& label, const ElectricBellSystem& system, const std::string& parent,
                                  const std::string& provenance, const BellSolveOptions& options = {});

struct BellDifference {
    std::string name, unit;   // a parameter path, a setting or a metric
    std::string kind;         // parameter, setting, metric
    double original = 0.0, modified = 0.0;
    std::string originalText, modifiedText;  // for what is not a number (materials, circuit kind, mounting)
    double relativeChange = 0.0;             // (modified - original) / |original|, 0 when the original is 0
};
struct BellComparison {
    std::string original, modified;  // revision ids
    std::vector<BellDifference> parameters, settings, metrics;
    nlohmann::json toJson() const;
};
BellComparison compareRevisions(const BellRevision& original, const BellRevision& modified);

}  // namespace resonant::coupling
