#pragma once

// Computational homogenization of linear elasticity on a periodic voxel cell
// (REQ-CHAT-20261128-101, RES-MECH-024):
//   div(C : (E + sym grad u)) = 0,   u periodic,
// for the six unit macroscopic strains E. The effective stiffness satisfies
// C_eff : E = <C : (E + sym grad u)>. Trilinear hexahedral finite elements on
// the voxel grid (2x2x2 Gauss points), conjugate gradients with an
// incomplete-Cholesky preconditioner; one rigid translation removed.
//
// The stiffness is in the Voigt order xx yy zz xy yz zx with engineering shear
// strains (the order of materials/MaterialField). The result is the full 6x6
// tensor: no symmetry is assumed or imposed, and none is reduced to scalars.
//
// A voxel model has its own resolution: struts and walls of a few voxels are
// too stiff in bending (trilinear elements lock) and a round strut is a
// staircase. The solver reports its unknowns and residuals; whether the
// geometry is resolved is the resolution report's question
// (multiscale/Resolution).
//
// An empty phase needs a small stiffness, not zero (the system would be
// singular): the caller states it, and the result depends on it only weakly
// while the solid is connected.

#include "foundation/Result.h"

#include <Eigen/Dense>

#include <array>
#include <functional>
#include <vector>

namespace resonant::mechanics {

using Stiffness6 = Eigen::Matrix<double, 6, 6>;

struct ElasticCell {
    std::array<int, 3> n{1, 1, 1};
    std::array<double, 3> size{1.0, 1.0, 1.0};  // m
    std::vector<Stiffness6> materials;          // the phases' stiffnesses, Pa
    std::vector<int> material;                  // per voxel (x fastest): an index into materials
    std::vector<double> density;                // per phase, kg/m^3 (optional: for the effective density)
};

struct ElasticHomogenized {
    Stiffness6 effective = Stiffness6::Zero();
    double hillMandel = 0.0;  // the largest |<eps : C : eps> - E : C_eff : E| / (E : C_eff : E) of the six cases
    double residual = 0.0;    // the largest relative residual of the iterations
    int iterations = 0;       // the largest iteration count
    int unknowns = 0;
    double asymmetry = 0.0;   // |C_eff - C_eff^T| / |C_eff| before the result is reported (a check; nothing is symmetrized)
};

Result<ElasticHomogenized> homogenizeElastic(const ElasticCell& cell, double tolerance = 1e-9, const std::function<bool()>& cancelled = {});

// The volume averages of the stiffness (Voigt: an upper bound on the energy of
// any macroscopic strain) and of the compliance, inverted (Reuss: a lower bound).
Stiffness6 voigtStiffness(const ElasticCell& cell);
Stiffness6 reussStiffness(const ElasticCell& cell);
std::vector<double> phaseFractions(const ElasticCell& cell);
// The volume average of the density (exact for any arrangement). Fails without densities.
Result<double> effectiveDensity(const ElasticCell& cell);

// An isotropic stiffness from Young's modulus and Poisson's ratio.
Stiffness6 isotropicStiffness(double youngs, double poisson);

// Long-wavelength plane waves in a homogeneous medium of stiffness C and density
// rho along a direction: the three phase speeds (ascending, m/s) and
// polarizations of the Christoffel tensor, and the impedances rho v. Valid only
// far below the first resonance of the cell and for wavelengths much longer
// than it (the scale-separation report says whether that holds).
struct PlaneWaves {
    Eigen::Vector3d speed = Eigen::Vector3d::Zero();
    Eigen::Matrix3d polarization = Eigen::Matrix3d::Identity();  // columns
    Eigen::Vector3d impedance = Eigen::Vector3d::Zero();         // Pa s/m
};
Result<PlaneWaves> planeWaves(const Stiffness6& stiffness, double density, const Eigen::Vector3d& direction);

// Engineering constants along the axes of the tensor's basis, from its
// compliance: E_i = 1 / S_ii, G_ij = 1 / S_kk (shear), nu_ij = -S_ij / S_ii.
struct EngineeringConstants {
    double E1 = 0.0, E2 = 0.0, E3 = 0.0, G12 = 0.0, G23 = 0.0, G31 = 0.0, nu12 = 0.0, nu23 = 0.0, nu31 = 0.0;
};
Result<EngineeringConstants> engineeringConstants(const Stiffness6& stiffness);

}  // namespace resonant::mechanics
