#pragma once

// Measures of focusing on a computed field (RES-META-026). Every measure is
// defined on a map of a non-negative density w (energy density, or |p|^2)
// sampled at the centres of square cells, and on regions the user can
// inspect. Nothing here assumes that a target receives energy: the map comes
// from a solver.
//
//   peak                 max of w over the search region (the whole map by default)
//   focal position       the peak's position, refined by a parabola through
//                        the peak cell and its two neighbours along x and y
//   target integral      sum of w over the cells whose centres lie in the target, times the cell area
//                        (J/m for an energy density in two dimensions)
//   target mean          target integral / (cells in the target * cell area)
//   reference mean       the same over the reference region
//   concentration ratio  target mean / reference mean
//   peak ratio           peak / reference mean
//   spot width (x, y)    full width at half maximum of w along the line through the peak cell, with
//                        linear interpolation between samples; "bounded" says whether w fell below half
//                        the peak on both sides inside the map
//
// Time-averaged energy density of a harmonic field p(x) e^{jwt} (peak amplitudes):
//
//     w = |p|^2 / (4 K) + rho |v|^2 / 4,      v = -grad p / (j w rho),      K = rho c^2,
//
// and the time-averaged intensity I = Re(p conj(v)) / 2. The gradient is taken by central differences
// between fluid cells (one-sided next to the map's edge or a cell that is not fluid).
#include "foundation/Result.h"
#include "foundation/Types.h"

#include <nlohmann/json.hpp>

#include <array>
#include <complex>
#include <string>
#include <vector>

namespace resonant::acoustics {

struct ScalarMap {
    int nx = 0, ny = 0;
    double dx = 0.0;              // m
    Vec3 origin = Vec3::Zero();   // world position of the corner of cell (0, 0)
    std::vector<double> values;   // nx * ny, row by row (index i + nx * j)
    std::string quantity;         // e.g. "energy density"
    std::string unit;             // e.g. "J/m^3"

    double at(int i, int j) const { return values[static_cast<size_t>(i) + static_cast<size_t>(nx) * static_cast<size_t>(j)]; }
    Vec3 centre(int i, int j) const { return origin + Vec3((i + 0.5) * dx, (j + 0.5) * dx, 0.0); }
    Status validate() const;
};

// The fluid of each cell of a field: density and bulk modulus; a density of zero marks a cell that is not fluid.
struct CellFluids {
    std::vector<double> density, bulkModulus;  // nx * ny
};

// w and I of a harmonic pressure field on a grid of cells (see the header comment).
Result<ScalarMap> energyDensityMap(int nx, int ny, double dx, const Vec3& origin, const std::vector<std::complex<double>>& pressure,
                                   const CellFluids& fluids, double frequencyHz);
struct IntensityMap {
    int nx = 0, ny = 0;
    double dx = 0.0;
    Vec3 origin = Vec3::Zero();
    std::vector<double> x, y;  // W/m^2
};
Result<IntensityMap> intensityMap(int nx, int ny, double dx, const Vec3& origin, const std::vector<std::complex<double>>& pressure,
                                  const CellFluids& fluids, double frequencyHz);

struct MeasureRegion {
    std::string label;
    std::string shape = "circle";  // "circle" (radius) or "rectangle" (halfSize)
    Vec3 centre = Vec3::Zero();
    double radius = 0.0;
    Vec3 halfSize = Vec3::Zero();

    bool contains(const Vec3& point) const;
    double area() const;
    Status validate() const;
    nlohmann::json toJson() const;
    static Result<MeasureRegion> fromJson(const nlohmann::json& value);
};

struct FocusMetrics {
    double peak = 0.0;
    Vec3 peakPosition = Vec3::Zero();       // refined
    Vec3 peakCellCentre = Vec3::Zero();
    double targetIntegral = 0.0, targetMean = 0.0, targetArea = 0.0;
    size_t targetCells = 0;
    double referenceMean = 0.0;
    size_t referenceCells = 0;
    double concentrationRatio = 0.0;        // target mean / reference mean
    double peakRatio = 0.0;                 // peak / reference mean
    double spotWidthX = 0.0, spotWidthY = 0.0;
    bool spotBoundedX = false, spotBoundedY = false;
    Vec3 focalOffset = Vec3::Zero();        // peak position - target centre
    nlohmann::json toJson() const;
};

// The measures of `map` for a target and a reference region; the peak is searched in `search` when given.
// Fails when a region holds no cell, or the reference mean is not positive.
Result<FocusMetrics> focusMetrics(const ScalarMap& map, const MeasureRegion& target, const MeasureRegion& reference,
                                  const MeasureRegion* search = nullptr);

// Where a measure taken at several frequencies stays at or above `fraction` of its largest value: the
// contiguous range around the best frequency, by linear interpolation between samples.
struct OperatingRange {
    double bestFrequencyHz = 0.0, bestValue = 0.0;
    double lowHz = 0.0, highHz = 0.0;
    bool boundedLow = false, boundedHigh = false;  // the measure fell below the fraction inside the sampled range
    double relativeBandwidth() const { return bestFrequencyHz > 0.0 ? (highHz - lowHz) / bestFrequencyHz : 0.0; }
};
Result<OperatingRange> operatingRange(const std::vector<double>& frequenciesHz, const std::vector<double>& values, double fraction = 0.5);

// The definitions above as text, for a result's notes and for the display.
std::vector<std::string> focusMetricDefinitions();

}  // namespace resonant::acoustics
