#pragma once

// The electrical load across a transducer's terminals (REQ-CHAT-20261128-061,
// RES-BELL-010, ADR-000242): open circuit, short circuit, a resistor, a
// capacitor, a resistor and capacitor in parallel, and a diode bridge into a
// storage capacitor with a resistive load across it.
//
// The transducer is seen from the circuit as a current source i_s (for a
// piezoelectric transducer i_s = theta times the velocity) in parallel with its
// own capacitance C_p. The terminal voltage V obeys
//     (C_p + C_L) dV/dt + V / R_L = i_s                        (linear loads)
// and in the frequency domain I = Y V with the load admittance
//     Y = 0 (open), infinite (short), 1/R, j omega C, 1/R + j omega C.
//
// The rectifier is ideal apart from a constant forward drop V_d per diode (two
// conduct at a time). While the bridge is blocked the terminal floats,
//     C_p dV/dt = i_s,      C_s dV_s/dt = -V_s / R,
// and it conducts while |V| = V_s + 2 V_d with current flowing into the storage:
//     (C_p + C_s) dV_s/dt = sign i_s - V_s / R,   V = sign (V_s + 2 V_d).
// For a sinusoidal current of amplitude I_0, ideal diodes and a storage
// capacitor large enough to hold its voltage, the steady voltage is the
// classical V_s = I_0 R / (omega C_p R + pi / 2).
//
// Not modelled: diode capacitance, leakage and reverse recovery, an inductive
// load, the resistance of leads and electrodes.

#include "foundation/Result.h"

#include <complex>
#include <functional>
#include <string>
#include <vector>

namespace resonant::conversion {

struct LoadCircuit {
    enum class Kind { Open, Short, Resistive, Capacitive, ResistiveCapacitive, RectifierStorage };
    Kind kind = Kind::Resistive;
    double resistance = 0.0;          // ohm
    double capacitance = 0.0;         // F
    double storageCapacitance = 0.0;  // F
    double diodeDrop = 0.0;           // V per conducting diode
    Status validate() const;
    bool linear() const { return kind != Kind::RectifierStorage; }
    bool shorted() const { return kind == Kind::Short; }
    // The linear load as seen by the terminal node: G (S) and C (F). A short has no finite G.
    double conductance() const;
    double loadCapacitance() const;
    std::complex<double> admittance(double omega) const;  // linear, not shorted
};

std::string_view toString(LoadCircuit::Kind kind);
Result<LoadCircuit::Kind> loadKindFromString(const std::string& text);

// The harmonic state of a linear load at a terminal voltage amplitude V.
struct LoadPhasors {
    std::complex<double> voltage, current, charge;  // V, A (through the load), C (current / j omega)
    double averagePower = 0.0;        // W dissipated in the resistor: |V|^2 / (2 R)
    double peakPower = 0.0;           // W: the largest instantaneous power in the resistor, |V|^2 / R
    double reactivePower = 0.0;       // var exchanged with the load capacitor: omega C |V|^2 / 2
    double storedAverage = 0.0;       // J in the load capacitor, time-averaged: C |V|^2 / 4
    double storedPeak = 0.0;          // J: C |V|^2 / 2
};
LoadPhasors loadPhasors(const LoadCircuit& circuit, double omega, std::complex<double> voltage);

// The voltage a current source i_s of amplitude I (complex) with source capacitance C_p
// puts across a linear load: V = I / (j omega C_p + Y). A short gives 0.
std::complex<double> loadVoltage(const LoadCircuit& circuit, double omega, double sourceCapacitance, std::complex<double> sourceCurrent);

// --- time domain -----------------------------------------------------------------
struct PortState {
    double voltage = 0.0;  // V at the terminals
    double storage = 0.0;  // V on the storage capacitor (rectifier)
    int mode = 0;          // rectifier: 0 blocked, +1 / -1 conducting on the positive / negative half
};

struct PortRates {
    double dVoltage = 0.0, dStorage = 0.0;  // V/s
    double terminalCurrent = 0.0;  // A leaving the terminal node into the load (bridge current for the rectifier)
    double loadPower = 0.0;        // W in the resistor
    double diodePower = 0.0;       // W in the conducting diodes
};
// The rates for a source current into the terminal node. A short holds the voltage at zero.
PortRates portRates(const LoadCircuit& circuit, double sourceCapacitance, const PortState& state, double sourceCurrent);
// The rectifier's switching, applied between steps: blocked -> conducting when the
// terminal reaches the storage voltage plus two drops (the terminal is then held on
// it); conducting -> blocked when the bridge current would reverse. Returns whether
// the mode changed.
bool portSwitch(const LoadCircuit& circuit, double sourceCapacitance, PortState& state, double sourceCurrent);
// The energy stored in the load's capacitors (not the source's own), J.
double portStoredEnergy(const LoadCircuit& circuit, const PortState& state);

struct LoadTrace {
    std::vector<double> time, voltage, storage, current, loadPower;  // sampled every step
    double loadEnergy = 0.0, diodeEnergy = 0.0, sourceEnergy = 0.0;  // J over the run: resistor, diodes, delivered by the current source
    double storedEnergy = 0.0;  // J at the end, in C_p and the load's capacitors
    double residual = 0.0;      // J: source - load - diodes - stored (starting from rest)
    int switches = 0;
};
// A load driven by a prescribed current source with capacitance C_p, from rest (RK4).
Result<LoadTrace> simulateLoad(const LoadCircuit& circuit, double sourceCapacitance, const std::function<double(double)>& sourceCurrent,
                               double step, double duration);

}  // namespace resonant::conversion
