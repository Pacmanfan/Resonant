#pragma once

// Bending modes of a uniform beam clamped (or elastically held) at its root, free at
// its tip, with an optional tip mass (REQ-CHAT-20261128-059, RES-BELL-007, ADR-000242).
//
// Rayleigh-Ritz on the Euler-Bernoulli energies
//     V = 1/2 integral EI w''^2 dx + 1/2 k_r w'(0)^2,
//     T = 1/2 integral m' w_t^2 dx + 1/2 M_tip w_t(L)^2,
// with the polynomial basis psi_i(s) = s^p P_i(2 s - 1) (shifted Legendre
// polynomials; p = 2 for a clamped root, which satisfies w = w' = 0 there, p = 1
// for a root held by a rotational spring). The integrals are exact (Gauss-Legendre)
// and the generalized eigenproblem K a = omega^2 M a gives upper bounds that
// converge from above. Each mode is scaled to unit tip deflection, so that its
// coordinate is the tip deflection and its modal mass, stiffness and generalized
// force are directly those of a lumped oscillator.
//
// Assumptions: Euler-Bernoulli bending (thin, no shear, no rotary inertia), a
// uniform section, small deflections, a point tip mass without rotary inertia.

#include "foundation/Result.h"

#include <vector>

namespace resonant::mechanics {

struct BeamModalSpec {
    double length = 0.0;            // m
    double bendingStiffness = 0.0;  // EI, N m^2
    double massPerLength = 0.0;     // kg/m
    double tipMass = 0.0;           // kg
    // N m/rad: the rotational stiffness of the support at the root. 0 means rigidly clamped.
    double rootStiffness = 0.0;
    int modes = 1;
    int basis = 0;                  // polynomial terms (0: modes + 8)
};

struct BeamMode {
    double frequency = 0.0;     // Hz
    double modalMass = 0.0;     // kg, with the tip deflection as the coordinate
    double stiffness = 0.0;     // N/m, omega^2 times the modal mass
    double shapeIntegral = 0.0; // integral of phi over s = 0..1 (times b L: the area the mode displaces)
    double rootSlope = 0.0;     // phi'(0) per unit length ratio (d phi / d s at s = 0; 0 when clamped)
    std::vector<double> coefficients;  // of the basis
    int power = 2;              // the basis' leading power p
    double value(double s) const;      // phi(s), with phi(1) = 1
    double slope(double s) const;      // d phi / d s
    double curvature(double s) const;  // d^2 phi / d s^2
};

struct BeamModes {
    std::vector<BeamMode> modes;
    int basis = 0;
    bool clamped = true;
    std::vector<std::string> assumptions;
};

Result<BeamModes> beamModes(const BeamModalSpec& spec);

}  // namespace resonant::mechanics
