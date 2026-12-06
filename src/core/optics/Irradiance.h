// Irradiance on a target (REQ-CHAT-20261206-002, RES-COPT-006).
//
// A target's grid holds, per cell, the power that reached it (W), the sum of the squared ray
// powers (for the sampling error) and the count of rays. The irradiance is the power divided
// by the cell's area on the actual surface (W/m^2). With equal-power rays the relative
// standard error of a cell's power is about 1/sqrt(rays in it): sqrt(sum w^2) / sum w.
// Optional wavelength bands keep a spectral split of the same power.

#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace resonant::optics {

struct IrradianceMap {
    std::string target;
    std::string layout = "grid";  // "grid" (nx x ny over the target's rectangle) or "triangles" (a mesh target)
    int nx = 0, ny = 0;
    double width = 0, height = 0;  // m: the grid's extent in the target's local x and y
    std::vector<double> cellArea;   // m^2 on the surface
    std::vector<double> power;      // W
    std::vector<double> powerSquared;
    std::vector<std::uint32_t> hits;
    std::vector<std::pair<double, double>> bands;  // wavelength bands (m)
    std::vector<std::vector<double>> bandPower;    // per band, per cell (W)

    void reset(int cellsX, int cellsY);
    void add(const IrradianceMap& other);
    std::size_t cells() const { return power.size(); }
    std::size_t index(int i, int j) const { return std::size_t(j) * nx + i; }
    double irradiance(std::size_t cell) const;  // W/m^2
    std::vector<double> irradiance() const;
    double relativeError(std::size_t cell) const;
    double total() const;
    double peak() const;                    // W/m^2
    double mean() const;                    // W/m^2 over cells with area
    std::uint64_t rays() const;
    nlohmann::json summary() const;
};

}  // namespace resonant::optics
