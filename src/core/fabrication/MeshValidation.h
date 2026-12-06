// Mesh validation of a solid before it is made (REQ-CHAT-20261206-017, RES-LUMA-015).
//
// A solid's triangles are checked as a fabricated part needs them, after welding vertices that
// coincide within a tolerance:
// - closed: every edge shared by exactly two triangles (no hole, no non-manifold edge);
// - oriented: every shared edge is traversed once in each direction, and the enclosed volume is
//   positive (the triangles face outwards);
// - no degenerate (zero-area) triangle;
// - no self-intersection: no two triangles that do not share an edge cross each other (a
//   uniform grid of the triangles' bounds finds the candidate pairs; each pair's six edges are
//   tested against the other triangle, strictly inside both);
// - the number of shells (connected parts), the area, the volume, the bounds and the edge lengths.
// A valid mesh is a geometric statement only: it says nothing about whether a surface is
// smooth or accurate enough to be optical (FabricationGeometry reports that separately).
#pragma once

#include "geometry/StepWriter.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace resonant::fabrication {

struct MeshReport {
    std::size_t triangles = 0;
    std::size_t vertices = 0;  // after welding
    std::size_t degenerate = 0;
    std::size_t boundaryEdges = 0;     // edges of one triangle (holes)
    std::size_t nonManifoldEdges = 0;  // edges of more than two triangles
    std::size_t misorientedEdges = 0;  // shared edges traversed twice in the same direction
    std::size_t shells = 0;            // connected parts
    bool selfIntersectionsChecked = false;
    std::size_t selfIntersections = 0;  // crossing triangle pairs found (counting stops at `limit`)
    double area = 0.0;                 // m^2
    double volume = 0.0;               // m^3, signed: positive when the triangles face outwards
    Vec3 min = Vec3::Zero(), max = Vec3::Zero();
    double shortestEdge = 0.0, longestEdge = 0.0;  // m

    bool closed() const { return triangles > 0 && boundaryEdges == 0 && nonManifoldEdges == 0; }
    bool manifold() const { return nonManifoldEdges == 0 && misorientedEdges == 0; }
    // Closed, manifold, oriented outwards, no degenerate triangle and, when checked, no
    // self-intersection.
    bool valid() const;
    // What is wrong, in plain sentences (empty when valid).
    std::vector<std::string> problems() const;
    nlohmann::json toJson() const;
};

struct ValidationOptions {
    double weldTolerance = 1e-9;     // m
    bool selfIntersections = true;
    std::size_t selfIntersectionLimit = 100;  // stop counting after this many crossings
};

MeshReport validateSolid(const geometry::NamedSolid& solid, const ValidationOptions& options = {});

}  // namespace resonant::fabrication
