#pragma once

// Physical mechanisms that tune a resonator's stiffness (REQ-CHAT-20261128-128, RES-ADS-021,
// ADR-000244). Each maps a physical actuator variable to the stiffness of one mode, with the
// range in which the relation holds. Only mechanisms with a model are here:
//
//   axial preload     a pinned-pinned beam under an axial tension T. Its first bending mode
//                     keeps its sine shape, so the relation is exact for an Euler-Bernoulli
//                     beam: k(T) = k0 (1 + T / P_E), P_E = pi^2 E I / L^2 (the Euler load).
//                     Compression softens; at T = -P_E the beam buckles. The tension is
//                     bounded by the allowable stress.
//   capacitive shunt  a piezoelectric transducer of coupling theta (N/V) and clamped
//                     capacitance C_p with a capacitance C_s across its electrodes and no
//                     other load: (C_p + C_s) V = theta x, so the electrodes add the
//                     stiffness theta^2 / (C_p + C_s): from the open-circuit value (C_s = 0)
//                     down to the short-circuit one (C_s -> infinity).
//                     k(C_s) = k_sc + theta^2 / (C_p + C_s).
//
// A stiffness changed by neither is an IDEALIZED control input and is labelled so by its
// user (control::ActuatorModel::idealized).
//
// Not modelled: the beam's other boundary conditions under preload (clamped ends change
// the mode shape), losses of a switched capacitor bank (connecting a capacitor at non-zero
// voltage dissipates C_p C_s V^2 / (2 (C_p + C_s)) in the switch: the shunt here varies
// continuously), dielectric loss, a shunt in parallel with a resistive load, a moved mass,
// variable geometry, material-state tuning.

#include "foundation/Result.h"

#include <string>

namespace resonant::mechanics {

struct PreloadTuning {
    double baseStiffness = 0.0;    // k0: the mode's stiffness without preload, N/m
    double eulerLoad = 0.0;        // P_E, N
    double minimumTension = 0.0;   // N (negative: compression; above -P_E)
    double maximumTension = 0.0;   // N (the allowable stress times the section)
    Status validate() const;
    double stiffness(double tension) const;           // k0 (1 + T / P_E)
    Result<double> tensionFor(double stiffness) const;  // refused outside the range
    double minimumStiffness() const { return stiffness(minimumTension); }
    double maximumStiffness() const { return stiffness(maximumTension); }
};
// The first bending mode of a pinned-pinned beam (modal mass rho A L / 2 at midspan):
// k0 = pi^4 E I / (2 L^3), P_E = pi^2 E I / L^2, tension up to allowableStress * area, and
// compression down to -compressionFraction * P_E (default half the buckling load).
Result<PreloadTuning> pinnedBeamPreload(double youngsModulus, double secondMoment, double length, double area, double allowableStress, double compressionFraction = 0.5);

struct ShuntTuning {
    double shortCircuitStiffness = 0.0;  // k_sc, N/m
    double coupling = 0.0;               // theta, N/V
    double capacitance = 0.0;            // C_p, F
    double minimumShunt = 0.0;           // F (0: open circuit)
    double maximumShunt = 0.0;           // F
    Status validate() const;
    double stiffness(double shunt) const;           // k_sc + theta^2 / (C_p + C_s)
    Result<double> shuntFor(double stiffness) const;  // refused outside the range
    double minimumStiffness() const { return stiffness(maximumShunt); }  // the largest shunt gives the softest mode
    double maximumStiffness() const { return stiffness(minimumShunt); }
    double openCircuitStiffness() const { return shortCircuitStiffness + coupling * coupling / capacitance; }
    // The largest relative frequency change any shunt can give: sqrt(k_oc / k_sc) - 1.
    double frequencyRange() const;
};

}  // namespace resonant::mechanics
