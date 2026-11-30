#pragma once

// What a voxel model of a microstructure resolves (REQ-CHAT-20261128-100,
// RES-MSC-018): the dimensions it holds, the size of its voxels, the thickness
// of each phase in voxels, the interfaces between phases, and whether each
// phase counts as resolved. A model whose features are thinner than the stated
// number of voxels is said to be under-resolved; it is never called resolved.
//
// The thickness of a phase is measured on the voxels themselves: through every
// voxel of the phase run three chords (along x, y and z) inside the phase; the
// shortest is the local thickness at that voxel. The mean over the phase's
// voxels is its thickness, and the share of voxels whose local thickness is
// below the requirement is its under-resolved share. A chord that runs through
// the whole cell (a phase that percolates along an axis) has no end: it does
// not limit the thickness.

#include "multiscale/Microstructure.h"

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <vector>

namespace resonant::multiscale {

struct PhaseResolution {
    std::string phase;
    double fraction = 0.0;
    double thickness = 0.0;          // m: the mean local thickness
    double thicknessVoxels = 0.0;    // the same in voxels (of the smallest voxel edge)
    double smallestThickness = 0.0;  // m: the smallest local thickness
    double underResolved = 0.0;      // the share of the phase's voxels thinner than the requirement
    bool resolved = false;
    bool present = false;
};

struct PhaseInterface {
    std::string a, b;
    double area = 0.0;  // m^2 of voxel faces between the two phases in the cell
};

struct ResolutionReport {
    std::array<int, 3> voxels{1, 1, 1};
    std::array<double, 3> size{1.0, 1.0, 1.0};   // m: the resolved dimensions
    std::array<double, 3> voxel{1.0, 1.0, 1.0};  // m: the mesh resolution
    int requiredVoxels = 4;
    std::vector<PhaseResolution> phases;
    std::vector<PhaseInterface> interfaces;
    double minimumFeature = 0.0;  // m: the smallest mean thickness among the phases present
    bool resolved = false;        // every phase present is resolved
    std::vector<std::string> limitations;
    nlohmann::json toJson() const;
};

// `requiredVoxels`: how many voxels a feature must span to count as resolved.
// Four is the default: trilinear elements need about that many across a member
// to carry a gradient or to bend without locking; the report states the number.
ResolutionReport resolutionOf(const VoxelRve& rve, int requiredVoxels = 4);

// Whether a nominal feature of a size is resolved by voxels of an edge.
bool resolves(double featureSize, double voxelEdge, int requiredVoxels = 4);

}  // namespace resonant::multiscale
