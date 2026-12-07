// Spatial targets: light concentrated at places in three dimensions (REQ-CHAT-20261206-005,
// RES-COPT-027).
//
// A spatial design (JSON form "resonant.spatial-design", version 1) has a caustic design's source,
// element, media and settings (CausticDesign.h), and in place of one target plane a list of parts:
//   {"kind": "point", "id", "position": [x, y, z], "weight": 1}
//   {"kind": "line",  "id", "from": [x, y, z], "to": [x, y, z], "weight": 1}      (a focal line)
//   {"kind": "curve", "id", "curve": "arc" | "helix", "center": [x, y, z], "radius": m,
//                     "axis": [x, y, z] (default the element's normal), "from": deg, "to": deg
//                     (arc), "turns", "pitch": m per turn (helix), "count": n, "weight": 1}
//                     (n points; the weight is shared among them)
//   {"kind": "plane", "id", "target": an optical target (a plane; it is made a detector, so light
//                     passes through it to the parts beyond), "distribution": a target
//                     distribution (TargetDistribution.h), "weight": 1}
// with "probeRadius" (m, default 2 mm: the probes' radius at points and along lines) and "volume"
// (an OpticalVolume; default the box around the parts, a fifth larger on every side).
//
// The element's aperture is shared among the parts in tiles whose areas are in proportion to the
// weights: rows of tiles, the parts ordered by where they lie across the element, so that each
// tile serves the part on its own side. Each tile is designed toward its part alone:
//   point  every node of the tile sends its ray to the point (a lens zone)
//   line   the tile's nodes along its longer side send their rays to successive points of the line,
//          so equal lengths of the line receive equal areas of the tile (a focal line, the
//          geometric-optics counterpart of an axicon's)
//   plane  a caustic design of the tile for that plane and its distribution, with its own
//          forward-validated corrections (runDesign)
// The rows of tiles are as many as keep the tiles closest to square. The tiles' height fields are
// joined on one node grid (twice as fine as one design's) with constant offsets that best match them
// across every seam (least squares); the steps that remain are reported. The joined element is then
// traced in three dimensions: the planes as detectors, probes at each point (and a quarter of its
// throw before and after it along its beam, for its depth) and along each line, and the volume's
// fluence rate and energy density (Fluence.h). A point's energy-density peak is sought across the
// beam, in the point's own depth slice: a slowly converging beam fills one voxel over a long
// stretch of its axis, so the voxels resolve it across the beam far better than along it.
//
// What it means: a part receives a concentration of rays, measured as power through its probe and
// energy density near it. Several concentrations at several depths are not a three-dimensional
// image: between them, and beyond them, the same light is spread out (RES-COPT-003).
#pragma once
#include "foundation/Result.h"
#include "optics/CausticDesign.h"
#include "optics/Fluence.h"
#include "optics/ImageMetrics.h"
#include "optics/TargetDistribution.h"
#include "optics/Tracer.h"

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace resonant::optics {

struct SpatialPart {
    std::string id, kind;  // "point" | "line" | "plane" (a curve becomes points)
    double weight = 1.0;
    Vec3 position = Vec3::Zero();         // point
    Vec3 from = Vec3::Zero(), to = Vec3::Zero();  // line
    OpticalTarget plane;                  // plane
    nlohmann::json distribution;          // plane
    std::string curve;                    // the curve a point was made from, if any
    Vec3 centre() const;                  // where the part is (a line's or plane's centre)
};

struct SpatialSpec {
    DesignSpec base;  // source, element, media, settings (its target and distribution are not used)
    std::vector<SpatialPart> parts;
    double probeRadius = 2e-3;
    std::optional<OpticalVolume> volume;
    nlohmann::json raw;

    nlohmann::json toJson() const;
    static Result<SpatialSpec> fromJson(const nlohmann::json& j, const std::string& baseDirectory = {});
};

struct SpatialTile {
    double cu = 0, cv = 0, width = 0, height = 0;  // m: the tile's centre and size in the element's frame
    nlohmann::json toJson() const;
};

struct SpatialPartResult {
    SpatialPart part;
    SpatialTile tile;
    double share = 0;           // the tile's share of the aperture
    HeightField field;          // the tile's own relief, over the tile
    nlohmann::json design;      // how the tile was designed (its surface; a plane's design report)
    nlohmann::json metrics;     // what the forward simulation measured for the part
    TargetDistribution target;  // a plane's distribution on its detector's grid
    Raster result;              // a plane's irradiance (power per cell)
};

struct SpatialResult {
    SpatialSpec spec;
    HeightField field;  // the joined relief over the whole element
    double seamRms = 0, seamMax = 0;  // m: the height steps left at the seams
    OpticalScene scene;               // the evaluation scene
    TraceResult trace;                // the forward simulation in three dimensions
    OpticalVolume volume;
    std::vector<SpatialPartResult> parts;
    nlohmann::json report;
};

Result<SpatialResult> runSpatialDesign(const SpatialSpec& spec, const TraceControl& control = {});
// relief.png; for each plane its target and result (heat map); for each point and line the volume's
// energy density across it (slices); the maximum projections along x, y and z; energy-density.vtk
// (the volume, legacy VTK structured points, for volume rendering elsewhere); rays.obj (the recorded
// ray paths as polylines); report.json.
Status writeSpatialOutputs(const SpatialResult& result, const std::string& folder);

}  // namespace resonant::optics
