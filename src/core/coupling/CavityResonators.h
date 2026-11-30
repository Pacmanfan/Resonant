#pragma once

// A Helmholtz resonator with cantilevers in its cavity's back wall, steady at one frequency
// (REQ-CHAT-20261128-115, RES-REH-009, -011, -015): the neck's air, the cavity and every cantilever with
// its transducer and linear load as one linear system, two-way.
//
//   (-w^2 M + j w (R_rad + R_visc) + 1/C) X + sum_i (a_i / C) q_i = p_b
//   (a_i / C) X + sum_j (a_i a_j / C) q_j + (-w^2 m_i + j w c_i + k_i) q_i + theta_i V_i = 0
//   -j w theta_i q_i + (j w E_i + A_i) V_i = 0
//
// X the volume through the neck into the cavity, q_i the tip deflection of cantilever i into the cavity,
// a_i its face's displaced volume per unit tip deflection (3/8 of its area, the lumped model's static
// shape), p_b the blocked pressure at the mouth. With one cantilever these are the hand bell's cavity
// chain (coupling/HandBell cavityChainHarmonic, solveCavityChain); with several, the cantilevers are
// coupled to each other through the cavity's air. The cantilevers are the reduced-order lumped model of
// mechanics/PiezoelectricBeam (rigidly clamped), the loads the linear networks of conversion/LoadCircuit.

#include "coupling/ElectricBell.h"
#include "manipulators/Helmholtz.h"

#include <string>
#include <vector>

namespace resonant::coupling {

// One cantilever behind the cavity: its lumped constants and those of its circuit.
struct CavityCantilever {
    std::string id;
    double m = 0.0, k = 0.0, c = 0.0;   // kg, N/m, N s/m: the first mode, short-circuit stiffness
    double a = 0.0;                     // m^2: displaced volume per unit tip deflection
    bool voltage = false;               // false: shorted terminals (no electrical state)
    double theta = 0.0;                 // N/V
    double E = 0.0, Au = 0.0, Ao = 0.0; // F (transducer plus load capacitance); S (useful, other conductance)
    double Cp = 0.0;                    // F, the transducer's clamped capacitance
    double length = 0.0, outerFibre = 0.0, stiffest = 0.0;  // m, m, Pa: for the root strain and stress
    double shortCircuitHz = 0.0, openCircuitHz = 0.0;
    std::vector<std::string> assumptions;
};
// Refused for a rectifier (nonlinear) or a compliant support.
Result<CavityCantilever> cavityCantilever(const ElectricBellSystem& system);

// The steady state for a blocked mouth pressure p_b (peak phasor) at one frequency.
struct CavitySteadyState {
    double frequency = 0.0;
    double M = 0.0, C = 0.0;            // the neck's inertance, the cavity's compliance
    double Rr = 0.0, Rv = 0.0;          // the radiation and viscous resistances used
    Complex blockedPressure, X, U, cavityPressure;  // U = j w X
    std::vector<Complex> q, V, loadCurrent;         // per cantilever; loadCurrent into its load network
    double backwardError = 0.0;
};
// resistancesAtFrequency: R_rad = rho c k^2 / 2 pi and the neck's boundary-layer resistance at this frequency;
// false: both at the resonator's own (rigid-walled) resonance, as the transient takes them.
// radiation = false: the neck opens into a channel that is part of an acoustic network (the mouth's radiation is
// the network's, not the free field's); blockedPressure is then the pressure at the neck's mouth.
Result<CavitySteadyState> solveCavitySteadyState(const manipulators::HelmholtzSpec& spec, const std::vector<CavityCantilever>& cantilevers,
                                                 Complex blockedPressure, double frequencyHz, bool resistancesAtFrequency = true, bool radiation = true);

// The undamped natural frequencies of the neck's air and the cantilevers together, Hz ascending: the terminals
// shorted, or open (each cantilever stiffened by theta^2 / C_p).
Result<std::vector<double>> cavityNaturalFrequencies(const manipulators::HelmholtzSpec& spec, const std::vector<CavityCantilever>& cantilevers, bool open);

}  // namespace resonant::coupling
