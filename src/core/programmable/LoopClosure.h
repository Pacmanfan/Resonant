// Geometric constraints of a programmable structure and the closure of its kinematic loops
// (REQ-CHAT-20261128-134, RES-PGM-010).
//
// A joint tree places every component from its joint coordinates. A closed loop - a
// four-bar linkage, a scissor lattice, a slider in a guide - is a constraint between two
// components that the tree alone does not satisfy. Each constraint is an equation in the
// world poses:
//
//   coincident      pA(q) - pB(q) = 0                       (3 equations: a pin closing a loop)
//   distance        |pA(q) - pB(q)| - d = 0                 (1: a rigid link)
//   point-on-line   (I - u u^T)(pA(q) - pB(q)) = 0          (2: a slider; u = axisB in the world)
//   angle           atan2(|uA x uB|, uA . uB) - theta = 0   (1; parallel axes, theta = 0: uA x uB = 0, 2)
//   contact         nB . (pA(q) - pB(q)) - gap >= 0         (an inequality: checked, never forced)
//
// The driven joints (those a mechanism drives) keep the configuration's coordinates; the
// passive joints are solved by a damped Gauss-Newton (Levenberg-Marquardt) iteration on the
// equations, within their limits. The result states whether the loops closed, the largest
// residual, the rank of the constraint Jacobian, the mobility (passive coordinates the
// constraints leave free) and the redundant equations. A loop that cannot close within the
// joint limits is reported, not forced.
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <Eigen/Core>

#include <string>
#include <vector>

namespace resonant::programmable {

struct ConstraintResidual {
    std::string id;
    double value = 0.0;          // the largest equation residual of the constraint
    std::string unit;            // "m" or "rad"
    bool satisfied = false;
};

struct Closure {
    ConfigurationState state;    // the passive joints as solved
    bool closed = false;
    double residual = 0.0;       // the largest residual of the equality constraints
    int iterations = 0;
    int unknowns = 0;            // passive joint coordinates
    int equations = 0;           // independent equations stated by the constraints
    int rank = 0;                // rank of the constraint Jacobian at the solution
    int mobility = 0;            // unknowns - rank: passive motions the constraints leave free
    int redundant = 0;           // equations - rank: equations implied by the others
    std::vector<ConstraintResidual> residuals;
    std::vector<std::string> violatedContacts;
    std::string message;
};

// The residuals of every constraint in a state (no solving).
Result<std::vector<ConstraintResidual>> constraintResiduals(const Structure& structure, const ConfigurationState& state,
                                                            double tolerance = 1e-9);

// The residual vector of the equality constraints in a state (joint limits not checked): the
// closure equations in the order of the constraints, for solvers that need their Jacobian.
Result<Eigen::VectorXd> closureEquations(const Structure& structure, const ConfigurationState& state);

// Solves the passive joints of the state (the state's passive values are the first guess).
Result<Closure> closeLoops(const Structure& structure, const ConfigurationState& guess, double tolerance = 1e-9);

}  // namespace resonant::programmable
