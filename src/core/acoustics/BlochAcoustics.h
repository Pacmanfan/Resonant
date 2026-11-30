#pragma once

// Bloch waves of a periodic fluid (RES-META-019): the eigenfrequencies of the
// heterogeneous acoustic equation in an infinitely repeated unit cell.
//
// Equation. In a fluid whose density rho(x) and bulk modulus K(x) vary in
// space (no flow, no loss) the harmonic pressure obeys
//
//     div( (1/rho) grad p ) + (w^2 / K) p = 0 .
//
// It is not the homogeneous Helmholtz equation with a local wavenumber: the
// density stands inside the divergence, which is what makes the pressure and
// the normal velocity (1/rho) dp/dn continuous at an interface.
//
// Bloch-Floquet. For a wavevector k the solutions are p(x) = exp(i k.x) u(x)
// with u periodic on the lattice, so p(x + a) = p(x) exp(i k.a). Expanding u
// in plane waves of the reciprocal lattice, p = sum_G p_G exp(i (k+G).x),
// gives the Hermitian generalized eigenproblem
//
//     sum_G' s(G - G') (k+G).(k+G') p_G' = w^2 sum_G' e(G - G') p_G' ,
//
// s and e the Fourier coefficients of 1/rho and 1/K over the cell. The sum is
// truncated to |m_i| <= N harmonics per translation.
//
// Discretization and its error (stated with every result):
//   * Two and three dimensions: s is the coefficient matrix of 1/rho. This is
//     the Galerkin method on the plane waves, so every frequency is an upper
//     bound that falls toward the exact value as N grows; for discontinuous
//     properties the error falls as 1/N. It is small for heavy inclusions in a
//     light fluid and largest for light inclusions in a heavy fluid.
//   * One dimension: s is the inverse of the coefficient matrix of rho. In
//     one dimension (1/rho) dp/dx is continuous while 1/rho and dp/dx jump
//     together, and this form converges far faster than the direct one
//     (errors of 1e-5 with N = 10 for moderate contrast).
//   * The Fourier coefficients are computed from the cell's description by
//     sampling (samplesPerAxis points per translation).
//   The result carries the largest relative change of its frequencies against
//   a coarser truncation.
//
// Fidelity: modal. Limits: fluids only (a solid is a fluid with its density
// and longitudinal speed: no shear waves); lossless (attenuation is ignored
// and said so); non-dispersive constituents; rigid and pressure-release
// regions and embedded lumped resonators are refused, not approximated.
#include "acoustics/StructureMaterials.h"
#include "metastructure/Dispersion.h"
#include "metastructure/UnitCell.h"

#include <array>

namespace resonant::acoustics {

inline constexpr const char* kBlochModelId = "acoustic.bloch.plane-wave";

struct BlochOptions {
    int harmonics = 7;        // N: plane waves -N..N along each translation
    int bands = 8;
    int samplesPerAxis = 0;   // 0: 4096 (1D), 256 (2D), 48 (3D)
    bool convergence = true;  // compare with a coarser truncation at the path's nodes
    // N along each translation when it differs from `harmonics` (0: `harmonics`): a supercell several cells
    // long along one translation needs as many more harmonics along it (Waveguides.h).
    std::array<int, 3> harmonicsAlong{0, 0, 0};
    // The truncation along translation `axis` (0, 1, 2).
    int harmonicsOn(int axis) const { return harmonicsAlong[static_cast<size_t>(axis)] > 0 ? harmonicsAlong[static_cast<size_t>(axis)] : harmonics; }
    Status validate(int dimensions) const;
};

// The cell prepared for a truncation: Fourier coefficients of 1/rho (or rho in 1D) and 1/K.
class BlochCell {
public:
    static Result<BlochCell> create(const metastructure::UnitCell& cell, const StructureMaterials& materials, const BlochOptions& options);

    const metastructure::Lattice& lattice() const { return lattice_; }
    int harmonics() const { return harmonics_; }
    size_t basisSize() const { return basis_.size(); }
    const std::vector<std::array<int, 3>>& basis() const { return basis_; }
    const std::vector<std::string>& notes() const { return notes_; }
    // Frequencies (Hz, ascending) of the lowest `bands` Bloch waves at wavevector k (1/m).
    std::vector<double> frequencies(const Vec3& k, int bands) const;
    // The same with the plane-wave amplitudes of each mode (columns), normalized to unit mean of |p|^2 / K over the cell.
    std::vector<double> modes(const Vec3& k, int bands, Eigen::MatrixXcd& amplitudes) const;
    // Pressure of a mode at a point (m, from the cell's origin): sum_G p_G exp(i (k+G).x).
    Complex pressureAt(const Vec3& k, const Eigen::VectorXcd& amplitudes, const Vec3& point) const;
    // Mean density and mean compressibility of the cell (the zeroth coefficients), for long-wave checks.
    double meanInverseDensity() const { return meanInverseDensity_; }
    double meanCompressibility() const { return meanCompressibility_; }

private:
    void assemble(const Vec3& k, Eigen::MatrixXcd& a) const;
    metastructure::Lattice lattice_;
    int harmonics_ = 0;
    std::vector<std::array<int, 3>> basis_;
    std::vector<Vec3> g_;                 // reciprocal vectors of the basis
    Eigen::MatrixXcd inverseDensity_;     // s(G - G'), or the inverse of the density matrix in 1D
    Eigen::MatrixXcd compressibility_;    // e(G - G')
    double meanInverseDensity_ = 0.0, meanCompressibility_ = 0.0;
    std::vector<std::string> notes_;
};

// The band structure along a path (the usual high-symmetry path when `path` has no nodes).
Result<metastructure::BandStructure> acousticBandStructure(const metastructure::UnitCell& cell, const StructureMaterials& materials,
                                                           const metastructure::ReciprocalPath& path, const BlochOptions& options = {});

// Speed of long waves along a direction: w / |k| of the lowest band at a small wavevector.
Result<double> longWaveSpeed(const metastructure::UnitCell& cell, const StructureMaterials& materials, const Vec3& direction,
                             const BlochOptions& options = {});

}  // namespace resonant::acoustics
