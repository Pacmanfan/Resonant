#pragma once

// Arrays of harvesters in one rigid wall (Prompt 33 stage 4, REQ-CHAT-20261128-117; RES-REH-027, -028): several
// devices whose apertures open in the same wall under one incident wave, coupled through the sound their apertures
// radiate. Each aperture is compact (a simple source in the wall); the pressure one radiates at another's mouth is
// the baffled half-space Green's function, so the radiation impedances between apertures i and j are
//
//   Z_ii = rho c k^2 / 2 pi (the self radiation resistance; the self reactance is each device's own),
//   Z_ij = j w rho e^{-j k d_ij} / (2 pi d_ij),  Re Z_ij = rho c k^2 sin(k d_ij) / (2 pi k d_ij),
//
// and the apertures' volume velocities solve sum_j (delta_ij Z_dev,i + Z_ij) U_j = p_b,i, with Z_dev,i the device's
// input impedance at its aperture (its collector, cantilevers and load, without the radiation) and p_b,i twice the
// incident wave at its mouth (with the wave's phase there). The array's sound re-radiated is the quadratic form
// 1/2 U^H Re(Z) U; what the devices absorb is 1/2 sum Re(Z_dev,i) |U_i|^2. Each device is then solved from the
// pressure at its own aperture. Without the mutual terms every device would be solved alone: the comparison of the
// two says how much the elements shadow each other or interfere.
//
// Not modelled: apertures that are not compact; scattering by the wall's edges; structural or electrical coupling
// between the devices (each drives its own load; their outputs are summed).

#include "coupling/EnergyHarvesterResponse.h"

#include <string>
#include <vector>

namespace resonant::coupling {

struct HarvesterArrayElement {
    std::string id;
    HarvesterDevice device;      // its source and medium are the array's
    Vec3 position = Vec3::Zero();  // the aperture's centre, in the wall
};

struct HarvesterArray {
    std::string id, name;
    std::string layout;  // linear, planar, custom: a label
    std::vector<HarvesterArrayElement> elements;
    Status validate() const;
};
// A linear (count along one axis) or planar (rows x columns) array of copies of a device, each tuned as the device;
// spacing in m, in the device's wall (the plane of its exposed face).
Result<HarvesterArray> regularHarvesterArray(const HarvesterDevice& device, int rows, int columns, double spacing);

struct HarvesterArrayElementResult {
    std::string id;
    Vec3 position = Vec3::Zero();
    Complex apertureVolumeVelocity, aperturePressure;
    double apertureWork = 0.0, absorbed = 0.0, mechanicalInput = 0.0, loadPower = 0.0;  // W
    double isolatedLoadPower = 0.0;  // W: the same device alone in the wall
};

struct HarvesterArrayResult {
    double frequency = 0.0;
    double intensity = 0.0;            // W/m^2
    double apertureWork = 0.0, reradiated = 0.0, absorbed = 0.0, mechanicalInput = 0.0, loadPower = 0.0;  // W, totals
    double isolatedLoadPower = 0.0;    // W: the sum of every element alone
    double interaction = 0.0;          // the array's load power over the isolated sum
    double availableSingle = 0.0;      // W: one compact aperture's available power, I lambda^2 / 2 pi
    double balance = 0.0;              // apertureWork - reradiated - absorbed (the array's own identity), W
    double minimumElement = 0.0, maximumElement = 0.0, meanElement = 0.0, spreadElement = 0.0;  // W, of the elements' load powers
    double mass = 0.0;                 // kg, the cantilevers
    std::vector<HarvesterArrayElementResult> elements;
    bool verified = false;             // every element's chain and the array's balance within tolerance
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson() const;
};
Result<HarvesterArrayResult> solveHarvesterArray(const HarvesterArray& array, double frequencyHz, const HarvesterSolveOptions& options = {});

}  // namespace resonant::coupling
