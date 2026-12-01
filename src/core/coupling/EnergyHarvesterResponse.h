#pragma once

// The energy harvester's coupled response (Prompt 33 stage 2, REQ-CHAT-20261128-115; RES-REH-009..016):
// the incident sound through the collector into the cantilever, its transducer and its load, solved
// together in the frequency domain and in time, with every stage's balance and every join checked.
//
// Behind a baffle or a housing the device is the Electric Bell's chain (coupling/ElectricBellResponse),
// solved by the bell's own harmonic and transient solutions. Behind a Helmholtz resonator the neck's air,
// the cavity and every cantilever in the cavity's back wall are one linear system (two-way: each
// cantilever's swept volume loads the cavity, so cantilevers in one cavity are coupled through its air):
//
//   M X'' + (R_rad + R_visc) X' + p_c = p_b(t),          p_c = (X + sum_i a_i q_i) / C
//   m_i q_i'' + c_i q_i' + k_i q_i + theta_i V_i = -a_i p_c
//   E_i V_i' + A_i V_i = theta_i q_i'
//
// X the volume through the neck into the cavity, q_i the tip deflection of cantilever i into it, a_i its
// face's displaced volume per unit tip deflection, p_b the blocked pressure at the mouth (twice the
// incident in the rigid wall). These are the cavity chain's equations (coupling/HandBell
// solveCavityChain), with several cantilevers. In the frequency domain the resistances are taken at the
// solve's frequency (R_rad = rho c k^2 / 2 pi, the neck's boundary layer R_visc ~ sqrt(omega)), or at
// the resonator's own resonance as the transient takes them.
//
// Each power is computed from its own terms, so the balances are checks: the mouth's work against the
// re-radiated, viscous and cavity-to-cantilever powers; each cantilever's received work against its
// damping and the piezoelectric transfer; the transfer against the circuit's dissipation.

#include "coupling/ElectricBellResponse.h"
#include "coupling/EnergyHarvester.h"

#include <optional>

namespace resonant::coupling {

struct HarvesterSolveOptions {
    BellSolveOptions bell;               // behind a baffle or a housing: the bell's fidelity, modes and quadrature
    bool resistancesAtFrequency = true;  // the Helmholtz collector's resistances at the solve's frequency (false: at its own resonance)
    accounting::Tolerances tolerances;   // of the stage balances and joins
    nlohmann::json toJson() const;
};

// One cantilever of the device at one frequency (peak phasors; powers time-averaged).
struct HarvesterResonatorResponse {
    std::string id;
    Complex tipDisplacement, tipVelocity;  // m, m/s
    double tipAcceleration = 0.0;          // m/s^2, amplitude
    Complex voltage, current;              // at its load
    double mechanicalInput = 0.0;          // W: the pressure's work on its face
    double structuralLoss = 0.0, transferred = 0.0, loadPower = 0.0, otherElectricalLoss = 0.0;  // W
    double kinetic = 0.0, elastic = 0.0, electrical = 0.0;  // J, time-averaged
    double maxStrain = 0.0;                // at the root's outer fibre
    double maxStress = 0.0;                // Pa: that strain times the stiffest layer's modulus
    double shortCircuitHz = 0.0, openCircuitHz = 0.0;  // its own lumped resonances
    nlohmann::json toJson() const;
};

struct HarvesterHarmonicResult {
    double frequency = 0.0;  // Hz
    std::string collector;
    HarvesterFidelity fidelity = HarvesterFidelity::PartiallyCoupled;
    // The incident wave and the references of the boundary.
    double incidentPressure = 0.0;     // Pa, peak, at the aperture's centre (the device absent)
    double intensity = 0.0;            // W/m^2, active, into the aperture
    double availablePower = 0.0;       // W: I lambda^2 / 2 pi (wall) or / 4 pi (housing); 0 when not known
    bool availableKnown = false;
    double incidentPowerOnAperture = 0.0;  // W: I times the physical aperture
    // The collector (Helmholtz: the neck and the cavity).
    Complex blockedPressure;           // Pa, at the aperture
    Complex apertureVolumeVelocity;    // m^3/s, into the device through its aperture (the neck's mouth, or the face: -j omega q S)
    Complex cavityPressure;            // Pa (Helmholtz)
    double cavityGain = 0.0;           // |p_c| over the incident pressure (Helmholtz)
    double radiationResistance = 0.0, viscousResistance = 0.0;  // Pa s/m^3, as used (Helmholtz)
    // Time-averaged powers, W.
    double apertureWork = 0.0;         // the incident sound's work at the aperture: the device's input
    double reradiated = 0.0;           // sound the aperture radiates back
    double viscousLoss = 0.0;          // in the neck's boundary layer
    double structureLoss = 0.0;        // in the acoustic structure (its side branches)
    double absorbed = 0.0;             // apertureWork - reradiated
    double mechanicalInput = 0.0;      // into the cantilevers (the work of the pressure on their faces)
    double structuralLoss = 0.0, transferred = 0.0, loadPower = 0.0, otherElectricalLoss = 0.0;
    double acousticStored = 0.0;       // J, time-averaged, in the neck's air and the cavity
    // Behind an acoustic structure: the state at its end (the collector's input), from which the states along it follow
    // (structureStations).
    bool throughStructure = false;
    Complex structureEndPressure, structureEndVolumeVelocity;
    std::vector<HarvesterResonatorResponse> resonators;  // the device's cantilever first
    std::vector<BellRatio> ratios;     // capture, conversion, delivery, overall; effective area
    conversion::ConversionChain chain;
    conversion::ChainReport report;
    bool verified = false;             // every stage balance and join within tolerance
    std::optional<BellHarmonicResult> bell;  // behind a baffle or a housing: the bell's own solution
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson() const;
};
// frequencyHz = 0: the source's frequency. A rectifier has no harmonic solution and is refused.
Result<HarvesterHarmonicResult> solveHarvesterHarmonic(const HarvesterDevice& device, double frequencyHz = 0.0, const HarvesterSolveOptions& options = {});

// --- resonance characterization (RES-REH-011) -------------------------------------------------

// The undamped natural frequencies of the coupled device: behind a Helmholtz resonator the neck's air
// and every cantilever together (the eigenproblem K x = w^2 M x with the cavity's stiffness coupling
// them), with the terminals shorted and open; behind a baffle or a housing the cantilever's lumped
// short- and open-circuit resonances. The uncoupled resonances beside them: the Helmholtz resonance
// (the cavity rigid) and each cantilever's own.
struct HarvesterNaturalFrequencies {
    std::vector<double> shorted, open;    // Hz, ascending
    double helmholtz = 0.0;               // Hz, the resonator with rigid walls (0: none)
    std::vector<double> cantileverShorted, cantileverOpen;  // Hz, each cantilever alone
    nlohmann::json toJson() const;
};
Result<HarvesterNaturalFrequencies> harvesterNaturalFrequencies(const HarvesterDevice& device);

struct HarvesterFrequencyResponse {
    std::vector<double> frequency;  // Hz
    std::vector<double> apertureWork, mechanicalInput, loadPower, tipDisplacement, voltage, current, cavityGain, captureEfficiency;
    // The local maxima of the load power, refined between the grid points (ascending), and the largest.
    std::vector<double> powerPeaks;   // Hz
    double powerResonance = 0.0;      // Hz, the largest load power
    double peakPower = 0.0;           // W
    double displacementResonance = 0.0;  // Hz, the largest tip deflection (on the grid, refined)
    HarvesterNaturalFrequencies natural;
    nlohmann::json toJson() const;
};
Result<HarvesterFrequencyResponse> harvesterFrequencyResponse(const HarvesterDevice& device, double startHz, double endHz, int points,
                                                              const HarvesterSolveOptions& options = {});

// --- load matching (RES-REH-013) ------------------------------------------------------------------

struct HarvesterLoadPoint {
    double resistance = 0.0, capacitance = 0.0;  // ohm, F
    double loadPower = 0.0, mechanicalInput = 0.0, apertureWork = 0.0;  // W
    double voltage = 0.0;                        // V, amplitude
    double conversionEfficiency = 0.0;           // load power over the mechanical input
};
struct HarvesterLoadSweep {
    double frequency = 0.0;
    std::vector<HarvesterLoadPoint> points;
    int best = -1, mostEfficient = -1;
    double optimalResistance = 0.0;   // ohm, refined: the resistor of the most load power at this frequency
    double optimalPower = 0.0;        // W
    double matchedResistance = 0.0;   // ohm, 1 / (omega C_p): the weak-coupling estimate, for comparison
    std::string validity;             // the conditions under which the optimum holds
    nlohmann::json toJson() const;
};
// A resistive load (with the load capacitance kept) over the given resistances at one frequency (0: the
// source's), and the optimum refined between them. Refused for a rectifier.
Result<HarvesterLoadSweep> harvesterLoadSweep(const HarvesterDevice& device, double frequencyHz, const std::vector<double>& resistances,
                                              const HarvesterSolveOptions& options = {});

// --- excitation spectra (RES-REH-010) -------------------------------------------------------------

// A band of plane-wave noise: a flat pressure spectral density between two frequencies whose total RMS
// pressure is given. Linear: the average power is the spectrum-weighted sum of the steady responses.
struct HarvesterBand {
    double startHz = 0.0, endHz = 0.0;
    double pressureRms = 0.0;  // Pa, over the band
    int points = 201;          // frequencies of the trapezoid rule
};
struct HarvesterBandResponse {
    HarvesterBand band;
    double intensity = 0.0;        // W/m^2, the band's incident intensity
    double availablePower = 0.0;   // W, the spectrum-weighted available power (0: not known)
    double apertureWork = 0.0, mechanicalInput = 0.0, loadPower = 0.0;  // W, averages
    double captureEfficiency = 0.0, overallEfficiency = 0.0;            // against the available power (0: not known)
    std::vector<double> frequency, loadPowerDensity;  // Hz, W/Hz
    nlohmann::json toJson() const;
};
Result<HarvesterBandResponse> harvesterBandResponse(const HarvesterDevice& device, const HarvesterBand& band, const HarvesterSolveOptions& options = {});

// --- in time (RES-REH-014) --------------------------------------------------------------------------

struct HarvesterTransientOptions {
    double duration = 0.0;          // s
    double stepsPerPeriod = 200.0;  // of the fastest coupled mode
    int samples = 2000;             // kept
    BellSolveOptions bell;          // behind a baffle or a housing
};
struct HarvesterTransientResult {
    std::string collector;
    std::vector<double> time, incidentPressure, cavityPressure, tipDisplacement, voltage, loadPower;  // s, Pa, Pa, m, V, W
    // Over the run, J.
    double apertureWork = 0.0, reradiated = 0.0, viscousLoss = 0.0, mechanicalInput = 0.0, structuralLoss = 0.0;
    double useful = 0.0, otherElectricalLoss = 0.0, storedAtEnd = 0.0, residual = 0.0;
    double averageLoadPower = 0.0, peakLoadPower = 0.0;  // W
    conversion::ConversionChain chain;
    conversion::ChainReport report;
    bool verified = false;
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson(bool withSeries = false) const;
};
// From rest, the source's waveform (harmonic from t = 0, tone burst, sweep). Behind a Helmholtz resonator one
// cantilever and a linear load (coupling/HandBell solveCavityChain); behind a baffle or a housing every load,
// the rectifier into storage included (coupling/ElectricBellResponse solveBellTransient).
Result<HarvesterTransientResult> solveHarvesterTransient(const HarvesterDevice& device, const HarvesterTransientOptions& options);

}  // namespace resonant::coupling
