#pragma once

// CAD exchange of closed triangulated solids (REQ-CHAT-20261128-008, RES-FAM-026,
// ADR-000237), in metres:
// - STEP (ISO 10303-21, AP214 "automotive design"): one product per solid, each a
//   FACETED_BREP whose faces are planar triangles (FACE_SURFACE on a PLANE,
//   bounded by a POLY_LOOP), as the faceted B-rep shape representation requires;
// - ASCII STL: one "solid <name>" block per solid.
// A solid's name survives in both, and so does the boundary between two solids
// (their own surfaces). Nothing else does: no materials, properties, colours,
// fields, interfaces' models or exact curved surfaces (the facets approximate
// them).

#include "foundation/Result.h"
#include "foundation/Types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace resonant::geometry {

struct NamedSolid {
    std::string name, description;
    std::vector<Vec3> positions;
    std::vector<std::array<std::uint32_t, 3>> triangles;  // outward
};

struct StepHeader {
    std::string fileName = "resonant.stp";
    std::string description = "Resonant solids";
    std::string timestamp = "2000-01-01T00:00:00";  // ISO 8601
    std::string author, organization;
    std::string system = "Resonant";
};

// Refused when a solid has no triangle, a degenerate one, or an index out of range.
Result<std::string> writeStepSolids(const std::vector<NamedSolid>& solids, const StepHeader& header);
Result<std::string> writeStlSolids(const std::vector<NamedSolid>& solids);

// Whether the surface is closed and consistently oriented: every edge is used by
// exactly two triangles, once in each direction (by position, within a tolerance).
bool isClosedSurface(const NamedSolid& solid, std::string* why = nullptr);
// The enclosed volume (positive for an outward surface).
double enclosedVolume(const NamedSolid& solid);

}  // namespace resonant::geometry
