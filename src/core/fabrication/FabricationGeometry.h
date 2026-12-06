// Physical geometry derived from an optical design (REQ-CHAT-20261206-017, RES-LUMA-015,
// ADR-000337 decision 5).
//
// The input is an optic described without any optics: a plate (an outline, a thickness and two
// faces given as height functions with the design's sample grid). The optical design stays
// authoritative; every solid here is derived from those functions:
// - the optic: the positive solid, its faces through the design's samples;
// - workflow A, direct negative mold ("negative-mold"): an open, one-part casting mold. The
//   plate's shaped face is the cavity floor (turned to face down when it is the front); its flat
//   face is the resin's surface, levelled by a cover plate that rests on the rim at the fill
//   level, located by corner posts; two overflow channels through the rim let air and excess
//   resin out. A plate whose two faces are both shaped needs a two-part mold, which this
//   workflow does not make (it says so; use workflow B);
// - workflow B, positive master ("positive-master"): the master (the optic, its shaped face up,
//   optionally on a support base with registration keys), a mold box (a tray around it) for the
//   secondary mold, and for a plate with two shaped faces the parting plate that marks its
//   mid-plane.
// A shrinkage allowance scales the mold and the master (never the optic) by 1/(1 - s), listed as
// an intended change. Nothing else changes the optical surface.
//
// Traceability: for each solid that carries an optical surface the result records where the
// face is placed (a 4x4 matrix from the plate's frame) and measures the solid against the face:
// vertical probes through the solid's triangles at every design sample (the deviation there is
// zero up to rounding, since the samples are vertices) and between them (the facets' chord
// deviation, the mesh's geometric resolution, compared with a tolerance). Mesh validation
// (MeshValidation) reports each solid's closure, manifoldness and self-intersections. A valid
// mesh is not an optically adequate surface; the result says both, separately.
#pragma once

#include "fabrication/MeshValidation.h"
#include "fabrication/ReliefSolid.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace resonant::fabrication {

// One face of a plate: its height outward from the plate (positive: the plate is thicker there)
// over the plate's rectangle, in the plate's frame (x across, y up, z from the back face towards
// the front face). `nx` x `ny` is the design's sample grid, evenly spaced, edges included.
struct PlateFace {
    int nx = 2, ny = 2;
    HeightFunction height;  // m; empty: 0 everywhere
    bool flat = true;       // the caller says whether the face is shaped

    double at(double x, double y) const { return height ? height(x, y) : 0.0; }
};

struct PlateOptic {
    std::string name = "optic";
    double width = 0.1, height = 0.1;  // m, the outline: x in [-w/2, w/2], y in [-h/2, h/2]
    double thickness = 0.008;          // m, between the faces' zero planes
    PlateFace front, back;             // front at z = t/2 + front(x, y); back at z = -t/2 - back(x, y)
    nlohmann::json source = nlohmann::json::object();  // what it was derived from (copied into the report)

    double top(double x, double y) const { return 0.5 * thickness + front.at(x, y); }
    double bottom(double x, double y) const { return -0.5 * thickness - back.at(x, y); }
    Status validate() const;
};

struct FabricationOptions {
    std::string workflow = "negative-mold";  // negative-mold | positive-master
    int subdivisions = 2;      // mesh cells per design cell, each way (1 to 8)
    double shrinkage = 0.0;    // the cast material's linear shrinkage (0 to 0.1)

    // Workflow A: the mold.
    double moldBase = 0.004;   // m, under the cavity's deepest point
    double moldWall = 0.006;   // m, the rim around the cavity
    bool overflowChannels = true;
    double channelWidth = 0.004, channelDepth = 0.0015;  // m
    bool coverPosts = true;
    double postSize = 0.006, postHeight = 0.003;  // m: corner posts that locate the cover plate

    // Workflow B: the master and the mold box.
    bool supportBase = true;
    double supportMargin = 0.006, supportThickness = 0.003;  // m
    bool registrationKeys = false;
    double keySize = 0.003, keyHeight = 0.002;  // m
    bool moldBox = true;
    double boxClearance = 0.010, boxWall = 0.003, boxFloor = 0.003, boxCover = 0.008;  // m
    double partingThickness = 0.002;  // m (two shaped faces)

    // The checks.
    double minimumWall = 0.002;        // m
    double minimumFeature = 0.001;     // m
    double surfaceTolerance = 2e-6;    // m: the facets' largest deviation from the design surface
    double maxDemoldSlope = 1.2217304763960306;  // rad (70 degrees)
    std::size_t maxTriangles = 3000000;
    bool checkSelfIntersections = true;

    Status validate() const;
    nlohmann::json toJson() const;
    // Fields missing from `j` keep `base`'s values; unknown fields are refused.
    static Result<FabricationOptions> fromJson(const nlohmann::json& j, const FabricationOptions& base);
};

const std::vector<std::string>& fabricationWorkflowIds();

// Where a face of the plate is in a derived solid, and how far the solid is from it.
struct SurfaceTrace {
    std::string face;            // front | back
    std::string placement;       // in words
    double transform[4][4] = {};  // solid = M (x, y, z, 1) of the plate
    std::size_t nodes = 0, nodesFound = 0;
    double nodeDeviation = 0.0;  // m: the largest at the design's samples
    std::size_t samples = 0, samplesFound = 0;
    double samplingDeviation = 0.0;  // m: the largest between the samples (the facets' chord)
    double tolerance = 0.0;          // m

    bool withinTolerance() const;
    nlohmann::json toJson() const;
};

struct DerivedSolid {
    std::string role;   // optic | mold | master | mold-box | parting-plate
    std::string label;  // shown to people
    NamedSolid solid;
    MeshReport mesh;
    std::vector<SurfaceTrace> surfaces;  // the optical surfaces it carries
    nlohmann::json toJson() const;       // without the triangles
};

struct FabricationResult {
    std::string workflow;
    double scale = 1.0;  // the mold's and master's scale (shrinkage allowance)
    std::vector<DerivedSolid> solids;
    std::vector<std::string> steps;             // the workflow's steps as carried out
    std::vector<std::string> intendedChanges;   // deliberate differences from the optic
    std::vector<std::string> geometryWarnings;  // the meshes and the mold's features
    std::vector<std::string> surfaceWarnings;   // what to expect of the optical surface
    std::vector<std::string> notes;
    nlohmann::json figures = nlohmann::json::object();  // volumes, sizes (m, m^3)

    bool geometryValid() const;  // every solid's mesh is valid
    const DerivedSolid* find(const std::string& role) const;
    // The traceability report (format "resonant.fabrication-report", version 1).
    nlohmann::json report(const PlateOptic& optic, const FabricationOptions& options, const std::string& createdUtc) const;
};

// Refused: an invalid optic or options; a negative mold for a plate whose two faces are shaped;
// a solid that cannot be built (with the reason).
Result<FabricationResult> generateFabrication(const PlateOptic& optic, const FabricationOptions& options);

}  // namespace resonant::fabrication
