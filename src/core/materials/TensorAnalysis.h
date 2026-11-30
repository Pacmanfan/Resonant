#pragma once

// Anisotropy of material tensors (REQ-CHAT-20261128-098, RES-FAM-040, -041):
// principal values and directions, the symmetry a tensor has, and the reason a
// tensor is not a physical one. Pure algebra on the tensors of
// materials/MaterialField (the 6x6 stiffness in its Voigt order xx yy zz xy yz zx
// with engineering shear); no physics domain.
//
// The symmetry of a stiffness is classified in the tensor's own basis: the
// symmetry elements tested are the mirror planes normal to the basis axes and
// the rotations about them. A material whose symmetry axes are turned away from
// the basis is reported with the symmetry it shows in that basis, and the result
// says so: its axes are not searched for.

#include "foundation/Result.h"

#include <Eigen/Core>

#include <string>
#include <vector>

namespace resonant::materials {

// The principal values (ascending) and directions (columns, a right-handed
// frame) of a symmetric second-order tensor. `distinct` counts the different
// values to the tolerance: 1 isotropic, 2 transversely isotropic, 3 orthotropic.
struct Principal {
    Eigen::Vector3d values = Eigen::Vector3d::Zero();
    Eigen::Matrix3d directions = Eigen::Matrix3d::Identity();
    int distinct = 3;
    std::string symmetry;  // isotropic, transversely-isotropic, orthotropic
    int axis = -1;         // transversely isotropic: the index of the direction of the unequal value
};
Result<Principal> principalDirections(const Eigen::Matrix3d& tensor, double tolerance = 1e-9);

// A tensor turned by a rotation whose columns are the new axes in the old ones.
Eigen::Matrix3d rotateSymmetric(const Eigen::Matrix3d& tensor, const Eigen::Matrix3d& q);
Eigen::Matrix<double, 6, 6> rotateStiffness(const Eigen::Matrix<double, 6, 6>& c, const Eigen::Matrix3d& q);

// The symmetry class of a stiffness in its own basis.
struct StiffnessSymmetry {
    std::string symmetry;  // isotropic, cubic, transversely-isotropic, tetragonal, orthotropic, monoclinic, triclinic
    int axis = -1;         // the distinguished axis (0, 1, 2) of a transversely isotropic, tetragonal or monoclinic tensor
    std::vector<std::string> elements;  // the symmetry elements found ("mirror x", "rotation 90 about z", ...)
    int independent = 21;  // the number of independent constants of the class
    std::string note;
};
StiffnessSymmetry classifyStiffness(const Eigen::Matrix<double, 6, 6>& c, double tolerance = 1e-6);

// Whether a tensor is a physical one, and if not, the numerical finding and its
// physical meaning. Nothing is repaired.
struct TensorCheck {
    bool valid = true;
    std::string numerical;  // what was found (the asymmetry, the offending eigenvalue and its direction)
    std::string physical;   // what it would mean
    std::string message() const { return valid ? std::string() : numerical + ": " + physical; }
};
// `what` names the tensor in the messages: "thermal conductivity", "permittivity" ...
TensorCheck checkSymmetricTensor(const Eigen::Matrix3d& tensor, const std::string& what, double tolerance = 1e-9);
TensorCheck checkStiffness(const Eigen::Matrix<double, 6, 6>& c, double tolerance = 1e-9);
// The in-plane orthotropic constants E1, E2, G12, nu12: positive moduli and
// |nu12| < sqrt(E1 / E2) (a positive-definite plane-stress stiffness).
TensorCheck checkInPlaneConstants(double E1, double E2, double G12, double nu12);

}  // namespace resonant::materials
