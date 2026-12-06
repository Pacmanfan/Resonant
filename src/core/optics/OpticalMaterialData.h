// The reference catalogue of optical materials (REQ-CHAT-20261206-002, RES-COPT-007).
//
// Published dispersion data, each with its source, the conditions it was measured at and the
// wavelength range it holds for. The values come from the refractiveindex.info database
// (public domain, CC0), which reproduces the cited papers and data sheets; the formulas keep
// that database's conventions (wavelength in micrometres):
//   Sellmeier (formula 1): n^2 - 1 = C0 + sum_i B_i lambda^2 / (lambda^2 - C_i^2)
//   Sellmeier (formula 2): n^2 - 1 = C0 + sum_i B_i lambda^2 / (lambda^2 - C_i)
//   gases     (formula 6): n - 1   = C0 + sum_i B_i / (C_i - lambda^-2)
// Metals are tables of n and k. The catalogue writes a material's optical property set
// (tables over frequency) for the library; the tracer reads the library (OpticalMedium).
#pragma once

#include "foundation/Result.h"
#include "foundation/Types.h"

#include <array>
#include <complex>
#include <string>
#include <string_view>
#include <vector>

namespace resonant {
class Material;
}

namespace resonant::optics {

enum class DispersionKind { Constant, Sellmeier1, Sellmeier2, Gas6, TabulatedNK };

struct DispersionModel {
    DispersionKind kind = DispersionKind::Constant;
    std::vector<double> coefficients;           // C0, B1, C1, B2, C2, ...; Constant: {n, k}
    std::vector<std::array<double, 3>> nk;      // TabulatedNK: {lambda (um), n, k}, ascending
    std::vector<std::array<double, 2>> k;       // extinction beside a formula: {lambda (um), k}
    double minWavelength = 0.0;                 // m: the range the data hold for
    double maxWavelength = 0.0;

    // n + i k at a wavelength in vacuum (m). Outside the range the nearest end of a table
    // holds and a formula is evaluated as it stands; inRange() says which.
    std::complex<double> index(double wavelength) const;
    bool inRange(double wavelength) const { return wavelength >= minWavelength && wavelength <= maxWavelength; }
};

struct ReferenceOpticalMaterial {
    std::string id;          // "pmma"
    std::string name;        // "PMMA (poly(methyl methacrylate))"
    std::string category;    // "gas", "liquid", "glass", "polymer", "crystal", "metal"
    DispersionModel model;
    std::string source;      // the publication or data sheet
    std::string dataset;     // where the numbers were taken from
    std::string conditions;  // "20 degC"
};

// Air, water, fused silica, borosilicate glass (BOROFLOAT 33), an optical glass (N-BK7),
// PMMA, polycarbonate, sapphire (ordinary ray), aluminium, austenitic stainless steel, gold.
const std::vector<ReferenceOpticalMaterial>& referenceOpticalMaterials();
const ReferenceOpticalMaterial* findReferenceOpticalMaterial(std::string_view id);

// Writes the optical property set of `material` from a reference: refractiveIndex and
// extinctionCoefficient as tables over frequency (f = c / lambda) sampled every `step` from
// `minWavelength` to `maxWavelength` (clipped to the data's range), provenance Database with
// the source, and the validity range in frequency.
Status applyOpticalProperties(Material& material, const ReferenceOpticalMaterial& reference, double minWavelength = 360e-9,
                              double maxWavelength = 1100e-9, double step = 2e-9);

constexpr double kSpeedOfLight = 299792458.0;

}  // namespace resonant::optics
