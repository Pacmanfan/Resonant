#pragma once

// Tabulated piezoelectric ceramics and their reduction to a bending layer
// (REQ-CHAT-20261128-060, RES-BELL-009, ADR-000242).
//
// The catalog holds full tensors in the stress-charge form used by the
// piezoelectric continuum (mechanics/PiezoelectricSolid),
//     T = c^E S - e^T E,     D = e S + eps^S E,
// converted here from the strain-charge data (s^E, d, eps^T) in which the
// ceramics are tabulated. Materials differ: a soft PZT has more than twice the
// d31 of a hard one, and nothing here assumes a common coefficient.
//
// A thin layer of a narrow bending beam is in uniaxial stress along the beam
// (T1 only; T2 = T3 = 0) with the field across its thickness (E3 only). The
// strain-charge relations then reduce exactly to
//     S1 = s11^E T1 + d31 E3,        D3 = d31 T1 + eps33^T E3,
// or, solved for the stress,
//     T1 = Y S1 - e31* E3,           D3 = e31* S1 + eps33* E3,
// with Y = 1 / s11^E, e31* = d31 / s11^E and eps33* = eps33^T - d31^2 / s11^E.
// These are the constants of the lumped and modal cantilevers. They are not
// the tensor's c11^E, e31 and eps33^S, which hold for a laterally clamped
// material: using those in a beam overstates the stiffness by a factor of two.
// The material coupling factor of this mode is k31^2 = d31^2 / (s11^E eps33^T).

#include "mechanics/PiezoelectricSolid.h"

namespace resonant::mechanics {

// PZT-5A (soft), PZT-5H (soft, high d), PZT-4 (hard). Commonly tabulated values
// (Berlincourt et al.; Jaffe, Cook and Jaffe): batches differ by 10-20 %.
const std::vector<PiezoelectricConstants>& piezoelectricCatalog();
Result<PiezoelectricConstants> piezoelectricMaterial(const std::string& name);

struct BeamPiezoReduction {
    std::string material;
    double youngsModulus = 0.0;   // Pa, 1 / s11^E (along the beam, at constant field)
    double poissonRatio = 0.0;    // -s12^E / s11^E
    double density = 0.0;         // kg/m^3
    double d31 = 0.0, d33 = 0.0;  // C/N
    double e31Beam = 0.0;         // C/m^2, d31 / s11^E
    double eps33T = 0.0;          // relative, at constant stress
    double eps33Beam = 0.0;       // relative, at constant axial strain: eps33^T - d31^2 / s11^E
    double k31Squared = 0.0;      // d31^2 / (s11^E eps33^T)
    std::vector<std::string> assumptions;
};
// Refused when the material is not transversely isotropic about its poling axis (a
// beam cut along 1 would differ from one cut along 2, and the cut must then be stated).
Result<BeamPiezoReduction> beamReduction(const PiezoelectricConstants& constants);

}  // namespace resonant::mechanics
