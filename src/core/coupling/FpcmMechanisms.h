#pragma once

// The field-responsive mechanisms' physics (Prompt 36, REQ-CHAT-20261128-154, RES-FPCM-007..009):
// the constitutive relations of the implemented mechanisms of the catalogue (fpcm/Mechanisms),
// evaluated for one addressable cell of a programmable region from its control values. Each
// result names every property it changes, the kind of the change (intrinsic, effective,
// geometric), its relation, and where each control value lies in the material's envelope.
//
//   piezoelectric.induced-strain   a thin poled layer between face electrodes, the field across
//                                  its thickness. Reduced-order field: E3 = V / t, uniform (the
//                                  solved potential replaces it, REQ-CHAT-20261128-155).
//                                    free:        S1 = S2 = d31 E3, S3 = d33 E3      (geometric)
//                                    restrained:  T1 = T2 = -d31 E3 / (s11 + s12)    (in-plane, biaxial)
//                                                 T1 = -d31 E3 / s11                 (uniaxial, a strip)
//                                  The material's c^E is unchanged: the prestress is effective.
//   piezoelectric.shunt-stiffness  a layer in uniaxial in-plane stress (the 31 mode), its face
//                                  electrodes closed by a shunt of admittance Y_s. With the free
//                                  capacitance C^T = eps33^T A / t and the shunt's equivalent
//                                  capacitance C_s = Y_s / (j omega):
//                                    Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s))
//                                  from Y^E (short circuit) to Y^E / (1 - k31^2) (open circuit);
//                                  a resistive shunt makes it complex: the loss factor
//                                  k31^2 x / (1 + (1 - k31^2) x^2), x = omega R C^T, at most
//                                  k31^2 / (2 sqrt(1 - k31^2)). Effective: c^E is unchanged.
//
// The constants are the referenced tabulated material's (mechanics/PiezoelectricMaterials), each
// replaced by the field-responsive material's parameter of the same name when it states one
// (d31, d33, youngsModulus = 1 / s11^E, poissonRatio = -s12^E / s11^E, eps33T relative).

#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <complex>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

// A shunt across a cell's electrodes.
struct FpcmShunt {
    std::string kind = "open";  // open, short, capacitance, resistance, resistance-capacitance (in parallel)
    double capacitance = 0.0;   // F
    double resistance = 0.0;    // ohm
};

struct FpcmCellInput {
    std::map<std::string, double> controls;  // the material's control input ids -> values in their units
    double thickness = 0.0;                  // m, the layer between the electrodes
    double area = 0.0;                       // m^2, the cell's electrode area (shunts)
    double frequency = 0.0;                  // Hz (shunts; 0: static)
    std::optional<FpcmShunt> shunt;
};

struct FpcmPropertyValue {
    std::string property;  // mechanical.strain, mechanical.prestress, mechanical.stiffness, ...
    std::string kind;      // intrinsic, effective, geometric
    std::string unit;
    std::vector<double> values;               // the components (strain: S1, S2, S3; prestress: biaxial, uniaxial)
    std::complex<double> complexValue{0.0, 0.0};  // a complex modulus (shunts)
    std::string relation;
};

struct FpcmResponse {
    std::string mechanism, material, materialRevision;
    std::string fidelity;  // e.g. "material point, reduced-order field (uniform between full face electrodes)"
    double electricField = 0.0;  // V/m across the layer (induced strain)
    std::vector<FpcmPropertyValue> properties;
    std::map<std::string, std::string> envelope;  // control id -> its class in the operating envelope
    std::vector<std::string> assumptions, warnings;
    const FpcmPropertyValue* property(const std::string& id) const;
    nlohmann::json toJson() const;
};

// The mechanisms the catalogue marks implemented, and their evaluation for one cell.
const std::vector<std::string>& implementedMechanisms();
Result<FpcmResponse> evaluateMechanism(const fpcm::FieldResponsiveMaterial& material, const FpcmCellInput& input);

// The reduced 31-mode constants of a field-responsive material: the referenced catalog
// material's, replaced by the material's own parameters where it states them.
struct FpcmPiezoConstants {
    std::string material;
    double youngsModulus = 0.0, poissonRatio = 0.0, d31 = 0.0, d33 = 0.0, eps33T = 0.0;  // Pa, -, C/N, C/N, F/m
    double k31Squared = 0.0;
    std::vector<std::string> sources;  // where each value came from
};
Result<FpcmPiezoConstants> fpcmPiezoConstants(const fpcm::FieldResponsiveMaterial& material);

}  // namespace resonant::coupling
