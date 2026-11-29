#pragma once

// Inspection of Bloch modes (RES-META-021): the pressure field of one mode
// on the cell, where its energy sits, how fast its energy travels, its
// symmetry where the cell and the wavevector allow one, and a classification
// that says only what these numbers support.
#include "acoustics/BlochAcoustics.h"

namespace resonant::acoustics {

struct BlochModeReport {
    int band = 0;
    Vec3 wavevector = Vec3::Zero();  // 1/m
    double frequencyHz = 0.0;
    // Share of the mode's potential energy (the integral of |p|^2 / K) in the background and in each region.
    double matrixEnergyFraction = 0.0;
    std::map<std::string, double> regionEnergyFraction;
    // The same shares of the cell's compressibility: what a uniform pressure would give.
    double matrixCompressibilityFraction = 0.0;
    std::map<std::string, double> regionCompressibilityFraction;
    // Share of the integral of |p|^2 in the background and in each region, next to the share of the cell they
    // occupy: a region holding much more pressure than area concentrates the mode.
    double matrixPressureFraction = 0.0, matrixAreaFraction = 0.0;
    std::map<std::string, double> regionPressureFraction, regionAreaFraction;
    // Where the pressure sits: the centroid of |p|^2 in fractional coordinates is not meaningful on a torus,
    // so the cell's point of largest |p| is given instead (fractional coordinates).
    Vec3 peakPosition = Vec3::Zero();
    // Participation ratio of |p|^2 over the cell, (mean |p|^2)^2 / mean |p|^4: 1 for a uniform magnitude,
    // small when the pressure is concentrated in a small part of the cell.
    double participation = 0.0;
    // Group velocity along the direction of the wavevector (or of `direction` at k = 0), m/s, by a centred
    // difference of the band; and the same over the long-wave speed.
    double groupVelocity = 0.0;
    double groupVelocityRatio = 0.0;
    // Parity under the mirror that keeps the wavevector, when the cell has that mirror: +1 symmetric,
    // -1 antisymmetric (not excited by a plane wave along the wavevector), 0 none or not applicable.
    int mirrorParity = 0;
    std::string mirror;          // which mirror was tested, or why none
    bool degenerate = false;     // another band lies within 1e-4 of this frequency at this wavevector
    // "extended" (participation above 0.5), "concentrated" (below 0.25; "concentrated in <region>" when one
    // region holds more than 60 % of |p|^2 and more than twice its share of the cell), "antisymmetric (deaf)",
    // "flat band", or "unclassified" when the numbers support none of these. Several may apply.
    std::vector<std::string> classification;
    std::vector<std::string> evidence;   // the numbers behind each statement
    // The pressure on an n x n grid of the cell (fractional coordinates; n points in 1D), normalized to a
    // largest magnitude of one: real part, imaginary part.
    int gridSize = 0;
    std::vector<double> real, imaginary;
    nlohmann::json toJson(bool withField = true) const;
};

// Mode `band` (0-based) at wavevector k. `direction` is used for the group velocity at k = 0.
Result<BlochModeReport> inspectBlochMode(const metastructure::UnitCell& cell, const StructureMaterials& materials, const Vec3& k, int band,
                                         const BlochOptions& options = {}, int gridSize = 48, const Vec3& direction = Vec3::UnitX());

}  // namespace resonant::acoustics
