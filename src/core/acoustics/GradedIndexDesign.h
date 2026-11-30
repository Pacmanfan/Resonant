#pragma once

// Design relations for focusing by a graded structure (RES-META-024). They
// give a starting geometry from ray and effective-medium arguments; they do
// not say what the wave does. The field of the designed structure is always
// computed by the full-wave solver (fdtd/FocusExperiment.h), and the result
// is compared with these estimates, never replaced by them.
//
// Long waves across rigid rods of fill fraction f on a square lattice. The
// compressibility is that of the fluid left, K_eff = K0 / (1 - f). The density
// follows from Rayleigh's solution for a square array of cylinders (Rayleigh,
// Phil. Mag. 34, 481, 1892; Perrins, McKenzie and McPhedran, Proc. R. Soc. A
// 369, 207, 1979), in which 1 / rho plays the part of a conductivity and a
// rigid rod that of an insulator:
//
//     rho0 / rho_eff = 1 - 2 f / (1 + f - 0.305827 f^4 - 0.013362 f^8) ,
//     n(f) = c0 / c_eff = sqrt( (1 - f) rho_eff / rho0 ) .
//
// For small f this is the mixing rule n = sqrt(1 + f); at f = 0.64 the mixing
// rule is 6 % low and Rayleigh's form agrees with the plane-wave Bloch
// analysis of dense rods within 1 %. Valid while the wavelength is long
// against the lattice constant; the Bloch analysis shows where that stops.
//
// Graded index (hyperbolic secant): n(y) = n0 sech(alpha y). Paraxial rays
// through a slab of thickness d follow y(x) = y0 cos(alpha x); a parallel
// beam is focused at the back focal distance
//
//     b = 1 / (n0 alpha tan(alpha d))        (alpha d < pi / 2; beyond it the focus lies inside the slab).
//
// Phase gradient (flat lens): a slab of thickness t delays the wave at height
// y by k0 n(y) t; equal arrival at a focus at distance F behind it needs
//
//     n(y) = n0 - (sqrt(F^2 + y^2) - F) / t .
//
// Both are ray arguments: a lens only a few wavelengths wide focuses closer
// than they say and to a spot no smaller than about a wavelength.
#include "foundation/Result.h"
#include "metastructure/CellAssembly.h"

namespace resonant::acoustics {

double rigidRodIndex(double fillFraction);        // Rayleigh's form above; f in [0, pi / 4)
double rigidRodFillForIndex(double index);        // its inverse, by bisection
double sechGradient(double centreIndex, double edgeIndex, double halfHeight);        // alpha, 1/m
double sechBackFocalDistance(double centreIndex, double alpha, double thickness);    // m; infinite when alpha is zero, negative when the focus lies inside

struct RodLensDesign {
    std::string kind;              // "graded-index (sech)" or "phase-gradient (flat lens)"
    double latticeConstant = 0.0;  // m
    int rows = 0, columns = 0;
    std::vector<double> rowHeights;  // m, row centres from the lens axis
    std::vector<double> indices;     // design index of each row
    std::vector<double> radii;       // m, rod radius of each row
    double centreIndex = 0.0, edgeIndex = 0.0;
    double alpha = 0.0;              // 1/m (graded-index)
    double thickness = 0.0;          // m
    double designFocalDistance = 0.0;  // m behind the lens's rear face, from the ray relation
    double longWaveLimitHz = 0.0;    // c0 / (4 a): above it the effective index is not a valid description
    std::vector<std::string> notes;
    // The lens as an assembly: a square lattice of `columns` x `rows` cells, rod radii graded by a table across the rows.
    metastructure::Assembly assembly(const std::string& backgroundMaterial, const std::string& rodMaterial, bool rigidRods) const;
    nlohmann::json toJson() const;
};

// A graded-index lens of rods on a square lattice: the largest rods on the axis, the smallest at the edge
// rows; the index follows n0 sech(alpha y). Fails when the radii are not buildable in the cell.
Result<RodLensDesign> designSechRodLens(double latticeConstant, int rows, int columns, double maxRadius, double minRadius, double soundSpeed);
// A flat lens for a focus at `focalDistance` behind its rear face: the index of each row from the phase
// relation. Fails, saying by how much, when the rods cannot provide the index range the focus needs.
Result<RodLensDesign> designFlatRodLens(double latticeConstant, int rows, int columns, double maxRadius, double minRadius, double focalDistance,
                                        double soundSpeed);

}  // namespace resonant::acoustics
