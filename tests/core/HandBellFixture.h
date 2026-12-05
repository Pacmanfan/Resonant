// A coarse mesh of the reference hand bell, for the tests that quote no number from the mesh
// (balances, classification, the chain's structure, the operations' light runs). The shipped
// reference mesh is converged and much slower (REQ-CHAT-20261130-020); its convergence is
// HandBellMesh.TheReferenceMeshIsWithinHalfAPercentOfAFinerOne.
#pragma once

#include "coupling/HandBell.h"

#include <nlohmann/json.hpp>

namespace hand_bell_test {

// The reference bell on the mesh it shipped with before REQ-CHAT-20261130-020: 10 uniform
// elements along the meridian, 24 around, 1 through the wall.
inline resonant::coupling::HandBell coarseBell()
{
    resonant::coupling::HandBell b = resonant::coupling::HandBell::reference();
    b.elementsAlong = 10;
    b.elementsAround = 24;
    b.elementsThrough = 1;
    b.gradingAlong = 1.0;
    return b;
}

inline nlohmann::json coarseBellJson()
{
    return coarseBell().toJson();
}

}  // namespace hand_bell_test
