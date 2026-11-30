#pragma once

// The physical consistency of an architecture's fields and anisotropy
// (REQ-CHAT-20261128-098, RES-FAM-040, -041): every finding states the numerical
// fact and the physical reason; nothing is repaired.
//
//   fields       each property field valid on its own (kind, bounds of its property,
//                continuity where required), its unit of the property's dimension
//   orientation  finite Euler angles; an orientation field ("orientation.angle", rad)
//   sets         in-plane orthotropic constants that give a positive-definite stiffness;
//                principal conductivities that are positive
//
// and a report of the anisotropy of a region: its orientation, the principal
// values and directions of its tensors in the stack's frame, the symmetry they
// have, and each tensor field evaluated at given points.

#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::matter {

inline constexpr const char* kOrientationAngle = "orientation.angle";  // rad, the in-plane turn of the material axes about the stack axis
inline constexpr const char* kPorosity = "microstructure.porosity";    // the pore volume fraction

// Called by validate().
void validateFieldConsistency(const Architecture& architecture, std::vector<Issue>& out);

// The in-plane turn (rad) an orientation field adds at the position s of a region; 0 without one.
double orientationAngleAt(const Architecture& architecture, const std::string& region, double s);

// {"regions": [{region, orientation, sets: {...}, fields: [...]}]}: `options` may name one
// "region" and give "points" ([[x, y, z], ...] in the object's frame, default the origin)
// at which the tensor fields are evaluated.
nlohmann::json anisotropyReport(const Architecture& architecture, const nlohmann::json& options);

}  // namespace resonant::matter
