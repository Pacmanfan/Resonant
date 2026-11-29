#pragma once

// The plant of the adaptive-system studies (REQ-CHAT-20261128-128, -129, RES-ADS-020,
// RES-ADS-023, ADR-000244): one or more lumped resonators on a common moving base, each
// optionally nonlinear, tunable and connected to a piezoelectric transducer with a
// resistive load,
//
//   m_i x_i'' + c_i x_i' + (k_i + u_i) x_i + alpha_i x_i^3 + theta_i V_i + sum_j kc_ij (x_i - x_j) = -mf_i a(t) + F_i(t)
//   C_i V_i' + V_i / R_i = theta_i x_i'
//
// x_i relative to the base, a(t) the base acceleration, u_i the tuning input (a stiffness,
// N/m), V_i the voltage across the load. theta_i = 0 gives a purely mechanical resonator.
// These are the equations of the single-mode harvester of mechanics/PiezoelectricBeam.h
// (which solves them for a steady harmonic base motion) written in the time domain, with
// the cubic stiffness, the tuning input and the coupling springs added.
//
// Energy, integrated with the motion:
//   input work       integral (-mf a + F) x' dt              (what the environment supplies)
//   load energy      integral V^2 / R dt                     (the gross electrical output)
//   mechanical loss  integral c x'^2 dt
//   parametric work  from each tuning spring (oscillators/TunableNetwork.h)
//   stored           kinetic, elastic (linear, cubic, tuning, coupling), electrical C V^2 / 2
// input + parametric = change of stored + mechanical loss + load energy.
//
// Not modelled: more than one mode per resonator, a rectified or switched load (the load is
// a resistor), dielectric and piezoelectric nonlinearity, the acoustic field that moves the
// base (the base motion or the force is given), electrical connection between resonators.

#include "oscillators/TunableNetwork.h"

namespace resonant::coupling {

struct ResonatorUnit {
    std::string name;
    double mass = 0.0;           // m, kg (modal)
    double forcingMass = 0.0;    // mf, kg: the base acceleration acts through it (0: the mass)
    double damping = 0.0;        // c, N s/m
    double stiffness = 0.0;      // k, N/m (short-circuit stiffness when a transducer is attached)
    double cubic = 0.0;          // alpha, N/m^3 (0: linear)
    double coupling = 0.0;       // theta, N/V (0: no transducer)
    double capacitance = 0.0;    // C, F
    double load = 0.0;           // R, ohm
    bool tunable = false;        // has a tuning spring
    double tuningMinimum = 0.0;  // the smallest and largest stiffness the tuning spring adds, N/m (>= 0)
    double tuningMaximum = 0.0;
    double tuningBase = 0.0;     // its value at zero control
};

struct CouplingSpring {
    int a = 0, b = 1;
    double stiffness = 0.0;  // N/m
};

struct AdaptivePlant {
    std::vector<ResonatorUnit> units;
    std::vector<CouplingSpring> couplings;
    Status validate() const;
};

struct PlantLayout {
    int units = 0, tunables = 0;
    std::vector<int> tunableOfUnit;  // index among the tunables, or -1
    // states: x [0, n), v [n, 2n), V [2n, 3n), then the ledger:
    int inputWork = 0, mechanicalLoss = 0, firstLoadEnergy = 0, firstStructuralWork = 0;
    int order = 0;
    // inputs: base acceleration (0), forces [1, 1 + n), tuning controls [1 + n, 1 + n + T)
    int firstForce = 1, firstControl = 0, inputs = 0;
    // outputs: positions [0, n), speeds [n, 2n), accelerations (relative to the base) [2n, 3n), voltages [3n, 4n),
    // load powers [4n, 5n), then the stored energy and each unit's stiffness (k + tuning)
    int storedEnergy = 0, firstStiffness = 0, outputs = 0;
};

struct PlantModel {
    dynamics::StateModel model;
    PlantLayout layout;
};
Result<PlantModel> stateModel(const AdaptivePlant& plant);

struct PlantLedger {
    double inputWork = 0.0, mechanicalLoss = 0.0, parametricWork = 0.0;
    std::vector<double> loadEnergy;  // per unit
    double loadTotal = 0.0;
    double storedInitial = 0.0, storedFinal = 0.0;
    double residual = 0.0;  // of input + parametric = stored change + mechanical loss + load energy, relative to the largest term
};
PlantLedger ledger(const AdaptivePlant& plant, const PlantModel& model, const dynamics::Vector& stateStart, const dynamics::Vector& inputsStart,
                   const dynamics::Vector& stateEnd, const dynamics::Vector& inputsEnd);

// The undamped resonance of one unit alone with its tuning spring at the given control:
// short circuit sqrt((k + u) / m), and open circuit with theta^2 / C added (Hz).
double shortCircuitHz(const ResonatorUnit& unit, double tuningStiffness);
double openCircuitHz(const ResonatorUnit& unit, double tuningStiffness);

// The steady response of ONE linear unit (alpha = 0, no coupling springs) to a harmonic base
// acceleration of peak amplitude a at f: the phasor solution of the two equations above
// (peak displacement and voltage, mean load power, mean input power).
struct HarmonicPoint {
    double displacement = 0.0, voltage = 0.0, loadPower = 0.0, inputPower = 0.0, mechanicalLoss = 0.0;
};
HarmonicPoint harmonicResponse(const ResonatorUnit& unit, double tuningStiffness, double frequencyHz, double acceleration);

}  // namespace resonant::coupling
