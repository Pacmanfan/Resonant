#pragma once

// Linear buckling of frame models (REQ-CHAT-20261128-136, RES-PGM-022): the load factors at
// which a static load case makes the frame unstable, from the geometric stiffness of its
// elements' axial forces.
//
//   (K + lambda K_g(N)) phi = 0
//
// K_g of an Euler-Bernoulli frame element with axial force N (tension positive) is the
// consistent geometric stiffness of the two bending planes (N / 30 L [36, 3L, -36, 3L; ...]);
// torsional and axial-torsional terms are neglected (stated). The eigenproblem is solved densely
// through the Cholesky factor of K (free dofs), so the model must be stable: supported
// against rigid-body motion. lambda is a factor on the whole load case; lambda < 1 means the
// load case buckles the frame. Linear (bifurcation) buckling only: imperfections, plasticity
// and post-buckling are not modelled.

#include "foundation/Result.h"
#include "mechanics/StructuralModel.h"

#include <Eigen/Dense>

#include <string>
#include <vector>

namespace resonant::mechanics {

struct BucklingMode {
    double loadFactor = 0.0;        // lambda: the load case times lambda buckles the frame
    Eigen::VectorXd shape;          // full dofs, the largest translation 1
};

struct BucklingSolution {
    std::vector<BucklingMode> modes;  // ascending positive load factors
    std::vector<double> axialForce;   // per element, N (tension positive), of the load case
    std::string method = "linear buckling: consistent geometric stiffness of the bending planes, dense eigenproblem";
};

// The geometric stiffness of a frame element in its local dofs.
Eigen::Matrix<double, 12, 12> frameGeometricStiffness(double axialForce, double length);

Result<BucklingSolution> solveBuckling(const StructuralModel& model, const SystemMatrices& system, const Eigen::VectorXd& displacement,
                                       int count = 3);

}  // namespace resonant::mechanics
