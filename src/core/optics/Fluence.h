// Energy in a volume: fluence rate and energy density on a voxel grid, and focal probes
// (REQ-CHAT-20261206-005, RES-COPT-026).
//
// A volume is an axis-aligned box in scene coordinates divided into nx x ny x nz voxels. The
// tracer adds to each voxel the power times the path length of every ray segment that crosses
// it (the track-length estimator). In an absorbing medium the power decays along the segment,
// and the voxel receives the integral P0 (exp(-a s0) - exp(-a s1)) / a over its part [s0, s1].
// A voxel of volume V then holds:
//   the fluence rate   Phi = sum(P L) / V             W/m^2  (the power crossing a small sphere,
//                                                           per cross-section: for a collimated
//                                                           beam, its irradiance)
//   the energy density u   = sum(P L n / c) / V       J/m^3  (the light's energy present there)
// Both are time-averaged quantities of incoherent light. Neither is the irradiance on a surface,
// the power crossing a unit area of that surface, which a target records. A concentration of
// rays in a volume is a concentration of energy, not a three-dimensional image (RES-COPT-003).
//
// A probe is a point with a radius. It receives the power of every ray branch that passes
// within the radius, once per branch, at the branch's power at its closest approach.
#pragma once
#include "foundation/Result.h"
#include "optics/OpticalSurface.h"
#include "optics/VectorRaster.h"

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace resonant::optics {

struct OpticalVolume {
    std::string id = "volume", name;
    Vec3 center = Vec3::Zero();
    Vec3 size = Vec3(0.1, 0.1, 0.1);  // m
    int nx = 32, ny = 32, nz = 32;

    Vec3 lower() const { return center - 0.5 * size; }
    Vec3 upper() const { return center + 0.5 * size; }
    Vec3 cellSize() const { return Vec3(size.x() / nx, size.y() / ny, size.z() / nz); }
    nlohmann::json toJson() const;
    // {"id", "center": [x, y, z], "size": [sx, sy, sz] (m), "cells": [nx, ny, nz] or n}
    static Result<OpticalVolume> fromJson(const nlohmann::json& j);
};

struct OpticalProbe {
    std::string id = "probe";
    Vec3 position = Vec3::Zero();
    double radius = 1e-3;  // m

    nlohmann::json toJson() const;
    // {"id", "position": [x, y, z], "radius": m}
    static Result<OpticalProbe> fromJson(const nlohmann::json& j);
};

// What a trace accumulated in one volume.
struct FluenceGrid {
    std::string volume;
    int nx = 0, ny = 0, nz = 0;
    Vec3 lower = Vec3::Zero(), cell = Vec3::Ones();
    std::vector<double> track;         // W m: the sum of power x path length
    std::vector<double> trackSquared;  // the sum of the squares of the segments' contributions
    std::vector<double> energy;        // J: the sum of P L n / c

    void reset(const OpticalVolume& v);
    void add(const FluenceGrid& other);
    std::size_t cells() const { return track.size(); }
    std::size_t index(int i, int j, int k) const { return (std::size_t(k) * ny + j) * nx + i; }
    double cellVolume() const { return cell.x() * cell.y() * cell.z(); }
    Vec3 cellCentre(int i, int j, int k) const;
    double fluenceRate(std::size_t c) const;    // W/m^2
    double energyDensity(std::size_t c) const;  // J/m^3
    double relativeError(std::size_t c) const;  // of the fluence rate (1 where nothing passed)
    double totalEnergy() const;                 // J held in the volume
    // The voxel of greatest energy density, among those whose centres lie within `radius` of
    // `near` (radius <= 0: all of them). -1 when the volume holds no energy there.
    long peak(const Vec3& near = Vec3::Zero(), double radius = 0) const;
    // A slice of energy density (or fluence rate) across an axis ('x', 'y' or 'z') at a voxel
    // index. Its raster's i and j run along the other two axes in order (x: y then z; y: x then z;
    // z: x then y).
    Raster slice(char axis, int index, bool energyDensity = true) const;
    // The maximum along an axis, with the same raster axes as `slice`.
    Raster projection(char axis, bool energyDensity = true) const;
    // The mean along one axis, at each voxel index along it: a profile (e.g. along a focal line).
    std::vector<double> profile(char axis, bool energyDensity = true) const;
    nlohmann::json summary() const;
};

struct ProbeResult {
    std::string id;
    Vec3 position = Vec3::Zero();
    double radius = 0;
    double power = 0;   // W that passed within the radius
    std::uint64_t branches = 0;
    nlohmann::json toJson() const;
};

// Adds a ray segment's contribution to a volume: from `origin` along unit `direction` over
// [0, length] (length may be infinite), starting with `power`, in a medium of refractive index
// `n` and absorption coefficient `alpha` (1/m).
void accumulateSegment(FluenceGrid& grid, const Vec3& origin, const Vec3& direction, double length, double power, double n,
                       double alpha);

// Whether, and where, a segment passes within a probe's radius: the distance along it of the
// closest approach, or a negative value when it does not pass close enough.
double probeApproach(const OpticalProbe& probe, const Vec3& origin, const Vec3& direction, double length);

}  // namespace resonant::optics
