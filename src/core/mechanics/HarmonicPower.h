#pragma once

// The time-averaged power and energies of a harmonic (steady-state) structural
// response (REQ-CHAT-20261129-004 stage 2, RES-VMF-006; ADR-000293): the power
// the forces put in, the power the damping dissipates (from the same dynamic
// stiffness the harmonic analysis factorizes), and the mean kinetic and strain
// energies. In a steady state the first two are equal; their difference is the
// solution's own balance residual.
//
// Phasors e^{+j omega t}, peak amplitudes: P_in = 1/2 omega sum Im(F_i conj(U_i)),
// P_d = 1/2 omega U^H Im(Z) U with Z = K - omega^2 M + j omega C + j K_eta,
// <T> = 1/4 omega^2 U^H M U, <V> = 1/4 U^H K U.

#include "foundation/Result.h"
#include "mechanics/Analyses.h"

namespace resonant::mechanics {

struct HarmonicPower {
    double input = 0.0;       // W, the forces' mean power into the structure
    double dissipated = 0.0;  // W, the damping's mean dissipation
    double kinetic = 0.0;     // J, time-averaged
    double strain = 0.0;      // J, time-averaged
    double residual() const { return input - dissipated; }
};

// `field`: full dofs (HarmonicSolution::fields[i]); the damping as in the analysis.
// Modal-ratio damping has no matrix and is refused.
Result<HarmonicPower> harmonicPower(const StructuralModel& model, const SystemMatrices& system, const Eigen::VectorXcd& field,
                                    const std::vector<ForceInput>& forces, double omega, const Damping& damping);

}  // namespace resonant::mechanics
