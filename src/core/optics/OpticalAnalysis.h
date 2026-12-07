// Analysis of forward results: focal spots, beams, sensitivity and comparison
// (REQ-CHAT-20261206-005, RES-COPT-025, RES-COPT-028, RES-COPT-029).
//
// Everything here reads a forward trace (an IrradianceMap) and, where it compares, a target; it
// never reads a designer's internal model. Positions are in the target's own frame (metres from its
// centre, x to the right and y up as the target distribution defines them), and a map's cell (i, j)
// is centred at (-width/2 + (i + 0.5) width/nx, -height/2 + (j + 0.5) height/ny).
//
// Spots (F). A point target's spots are measured one by one: the power within the spot's radius
// (W, and as a fraction of the power on the target), the centroid and rms radius of the light
// within twice the radius, the centroid's distance from the spot, and the peak irradiance. A
// Gaussian spot holds 86.5 % of its power within its 1/e^2 radius, so a perfect spot of share s
// gives a fraction of about 0.865 s.
//
// Beams (H). On the target region (the distribution's mask, inset by whole cells so that the
// region's edge cells, partly lit by any real beam, do not decide the uniformity):
//   meanIrradiance  W/m^2 over the evaluated cells; minimum and maximum
//   uniformity      1 - sigma/mu of the irradiance over the evaluated cells (never below 0): the
//                   spread of the light itself, whatever the target's shape
//   minOverMax, minOverMean   the illumination engineer's ratios
//   rms/maxDeviation  of (E - T') / mean(T') over the evaluated cells, T' the target's shape scaled
//                   to the evaluated cells' power: how far the result is from the wanted shape
//   noise           the rms relative sampling error of the evaluated cells as if their rays were
//                   independent (1/sqrt(rays) a cell): an upper bound, since emission is a
//                   low-discrepancy sequence (Sampling.h) whose error is usually far smaller; a
//                   spread well above it is certainly the light's own
//   efficiency      the power on the whole region over the power emitted; outsideRegion the power
//                   on the target elsewhere; missedTarget what did not reach the target
//
// Sensitivity. A designed element is traced again with one parameter changed and everything else
// as designed:
//   "direction"       deg: the source turned about the element's up axis
//   "angular-extent"  rad: a sun's angular radius, a laser's divergence (a directional source
//                     becomes a sun of that angular radius)
//   "position"        m: the source moved along the element's up axis
//   "distance"        m: the target placed this far from the element along the line between them
//   "relief"          the freeform heights scaled by this factor (1: as designed)
//   "index"           the element's refractive index (refractive designs)
//   "wavelength"      m: monochromatic light of this wavelength
//   "rays"            the number of rays traced
// Each value gives the image metrics against the target, the beam metrics and the efficiency.
//
// Comparison. Results on the same grid are put on one scale: every picture divided by the largest
// cell of them all, so that equal brightness means equal irradiance; each has its peak, total and,
// with a target, its image metrics.
#pragma once
#include "foundation/Result.h"
#include "optics/CausticDesign.h"
#include "optics/ImageMetrics.h"
#include "optics/Irradiance.h"
#include "optics/TargetDistribution.h"
#include "optics/VectorRaster.h"

#include <Eigen/Core>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

namespace resonant::optics {

struct Spot {
    std::string id;
    Eigen::Vector2d position = Eigen::Vector2d::Zero();  // m, the target's frame
    double radius = 1e-3;                                 // m, 1/e^2
    double power = 1.0;                                   // relative
};
// The spots of a "points" or "grid" distribution specification (none for other kinds).
// `defaultRadius`: a point's radius when it gives none (the generator uses one cell).
std::vector<Spot> spotsOf(const nlohmann::json& distribution, double defaultRadius);

struct SpotMetrics {
    std::string id;
    Eigen::Vector2d position = Eigen::Vector2d::Zero();
    double radius = 0;
    double share = 0;      // the spot's share of the target's power (its relative power over the sum)
    double power = 0;      // W within the radius
    double fraction = 0;   // of the power on the target
    Eigen::Vector2d centroid = Eigen::Vector2d::Zero();
    double error = 0;      // m: |centroid - position|
    double rmsRadius = 0;  // m
    double peak = 0;       // W/m^2
    nlohmann::json toJson() const;
};
std::vector<SpotMetrics> analyseSpots(const IrradianceMap& map, const std::vector<Spot>& spots);

struct BeamMetrics {
    int regionCells = 0, evaluatedCells = 0, inset = 0;
    double meanIrradiance = 0, minIrradiance = 0, maxIrradiance = 0;  // W/m^2
    double uniformity = 0, minOverMax = 0, minOverMean = 0;
    double rmsDeviation = 0, maxDeviation = 0;
    double noise = 0;
    double emitted = 0, onTarget = 0, inRegion = 0, outsideRegion = 0, missedTarget = 0;  // W
    double efficiency = 0;
    nlohmann::json toJson() const;
};
// `target` on the map's grid (it is resampled when its grid differs); `emitted` the source's power.
BeamMetrics analyseBeam(const IrradianceMap& map, const TargetDistribution& target, double emitted, int inset = 1);

struct SensitivityPoint {
    double value = 0;
    ImageComparison metrics;
    BeamMetrics beam;
    double efficiency = 0;
    nlohmann::json toJson() const;
};
struct SensitivitySweep {
    std::string parameter, unit, meaning;
    std::vector<SensitivityPoint> points;
    nlohmann::json toJson() const;
};
// The parameters a sweep accepts, with their units.
std::vector<std::pair<std::string, std::string>> sensitivityParameters();
// `rays` (0: the design's final trace's) sets the number of rays of every point except a "rays" sweep.
Result<SensitivitySweep> sweepSensitivity(const DesignResult& design, const std::string& parameter, const std::vector<double>& values,
                                          std::uint64_t rays = 0, const TraceControl& control = {});

struct ComparedResult {
    std::string label;
    Raster raster;  // as given (power per cell)
    Raster scaled;  // divided by the common scale
    double peak = 0, total = 0;
    bool compared = false;
    ImageComparison metrics;  // against the target, when one is given
};
struct Comparison {
    double scale = 0;  // the largest cell of all the results
    std::vector<ComparedResult> results;
    nlohmann::json toJson() const;
};
Result<Comparison> compareOnOneScale(const std::vector<std::pair<std::string, Raster>>& results, const Raster* target = nullptr,
                                     const std::vector<unsigned char>& mask = {});
// One heat map per result, all on the comparison's scale (<label>.png), and comparison.json.
Status writeComparison(const Comparison& comparison, const std::string& folder);

}  // namespace resonant::optics
