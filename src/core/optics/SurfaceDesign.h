// The surface that realizes a transport map (REQ-CHAT-20261206-003, RES-COPT-017).
//
// Each node of a height field over the element's aperture sends its ray to the target point the
// map assigns it. The normal that does so follows from the vector form of Snell's law,
// N ~ n_in d_in - n_out d_out, for a refracting surface, or from the law of reflection,
// N ~ d_out - d_in, for a mirror. A height field z = h(x, y) has the normal (-h_x, -h_y, 1), so
// the normals give the slopes, and the heights are their least-squares integral (a Neumann
// Poisson solve over the nodes, optionally smoothed). The rays leave from the surface's actual
// height, so normals and integration alternate until the heights settle. The normal field of a
// map is integrable only approximately; the residual slope mismatch is reported, and forward
// validation measures what the surface actually does.
//
// The map's axes are aligned with the target's as the light sees them: a flat surface's own
// image of the aperture on the target (its Jacobian, from three rays) decides whether the target's
// axes are swapped or reversed relative to the aperture's, so that the map never sends the light
// across itself when it need not.
#pragma once
#include "foundation/Result.h"
#include "optics/OpticalSurface.h"
#include "optics/TransportMap.h"
#include "optics/VectorRaster.h"

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace resonant::optics {

struct SurfaceGeometry {
    bool reflective = false;
    // The surface's base plane (its frame, width and height): the height field's z = 0.
    OpticalSurface base = OpticalSurface::plane(Vec3::Zero(), Vec3::UnitZ(), Vec3::UnitY(), 0.1, 0.1);
    double nIn = 1.49, nOut = 1.0;  // refractive: the medium the light reaches the surface in, and leaves into
    bool collimated = true;
    Vec3 direction = Vec3::UnitZ();  // collimated: the light's direction where it reaches the surface
    Vec3 point = Vec3::Zero();       // otherwise: the point the light comes from (in the same medium)
    OpticalSurface target = OpticalSurface::plane(Vec3(0, 0, 0.5), -Vec3::UnitZ(), Vec3::UnitY(), 0.3, 0.3);

    Vec3 incoming(const Vec3& at) const { return collimated ? direction.normalized() : Vec3((at - point).normalized()); }
};

// How the target's normalized axes relate to the aperture's: aligned (a, b) from target (s, t):
// (p, q) = swap ? (t, s) : (s, t); a = flipA ? 1 - p : p; b = flipB ? 1 - q : q.
struct AxisAlignment {
    bool swap = false, flipA = false, flipB = false;
    Eigen::Vector2d toTarget(const Eigen::Vector2d& aligned) const;
    Raster alignTarget(const Raster& target) const;  // the target's raster in aligned axes
    nlohmann::json toJson() const;
};
AxisAlignment alignAxes(const SurfaceGeometry& g);

struct SurfaceSettings {
    int nodesX = 129, nodesY = 129;
    int iterations = 10;          // alternations of normals and integration
    double tolerance = 1e-7;      // m: stop when no height changes more
    double smoothing = 0.0;       // the |L h|^2 weight, in units of the node spacing squared
    double maxSlope = 0.0;        // slopes are limited to this (0: no limit)
};

struct SurfaceIteration {
    int iteration = 0;
    double maxChange = 0;      // m
    double slopeResidual = 0;  // rms of (surface slope - wanted slope)
    int invalid = 0;           // nodes whose wanted normal faces away (no refraction can do it)
};

struct SurfaceResult {
    HeightField field;
    std::vector<SurfaceIteration> history;
    double maxSlope = 0, sag = 0, slopeResidual = 0;
    int limitedSlopes = 0, invalidNodes = 0;
    nlohmann::json summary() const;
};

// `initial`: heights to start from (same node grid), e.g. the previous design.
Result<SurfaceResult> constructSurface(const TransportMap& map, const AxisAlignment& alignment, const SurfaceGeometry& g,
                                       const SurfaceSettings& s, const HeightField* initial = nullptr);

// The same construction from a point for every node (j * nodesX + i, in the base plane's frame from
// -width/2, -height/2), anywhere in space: a node's ray is sent to its own point, which need not lie
// on a target plane (RES-COPT-027: focal points at several depths, focal lines).
Result<SurfaceResult> constructSurfaceToPoints(const std::vector<Vec3>& targets, const SurfaceGeometry& g, const SurfaceSettings& s,
                                               const HeightField* initial = nullptr);
// Snell's law, vector form: the direction refracted from n1 into n2 at a surface whose normal faces
// the incoming side, or nothing (total internal reflection).
std::optional<Vec3> refractDirection(const Vec3& d, const Vec3& normalTowardsIncoming, double n1, double n2);

}  // namespace resonant::optics
