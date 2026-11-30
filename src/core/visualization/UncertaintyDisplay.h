#pragma once

// Uncertainty, sensitivity and residual visualization (REQ-CHAT-20261128-023, RES-VIS-057..060,
// ADR-000266).
//
// Uncertainty is read from what a dataset states (visualization::Metadata::uncertainty), by
// source: measurement, model, parameter, numerical. A display of one category never includes
// another; a combination is a separate, explicit request (root-sum-square of the categories
// named, assuming them uncorrelated, and said so). Nothing is shown for a dataset that states
// no uncertainty: the absence is reported.
//
// - The standard uncertainty of every sample (absolute + relative x |value| + per-sample, RSS)
//   as a dataset of the quantity's unit; the band value +- k u (lower and upper datasets) for a
//   coverage factor k; the relative uncertainty u / |value| (masked where the value is zero).
// - An opacity from the uncertainty: 1 where u / |value| = 0, falling to `floor` at `full`.
// - Sensitivities: the local sensitivity d(output)/d(parameter) by a central difference of two
//   datasets computed at parameter +- delta, normalized or not, and a ranking of parameters by
//   a scalar influence.
// - Residuals: measured minus predicted at the measurement's samples (the prediction read by its
//   own interpolation), relative to the measurement (masked where |measured| is below a stated
//   floor instead of dividing by zero) and normalized by the combined standard uncertainty when
//   both state one.

#include "foundation/Result.h"
#include "visualization/FieldDataset.h"

#include <optional>
#include <string>
#include <vector>

namespace resonant::visualization {

Result<FieldDataset> standardUncertainty(const FieldDataset& dataset, const std::vector<UncertaintyCategory>& categories);
struct UncertaintyBand {
    FieldDataset lower, upper;
};
Result<UncertaintyBand> uncertaintyBand(const FieldDataset& dataset, const std::vector<UncertaintyCategory>& categories, double coverage = 2.0);
Result<FieldDataset> relativeUncertainty(const FieldDataset& dataset, const std::vector<UncertaintyCategory>& categories);
// Per sample: an opacity in [floor, 1] from the relative uncertainty (1 at 0, floor from `full` on).
Result<std::vector<double>> uncertaintyOpacity(const FieldDataset& dataset, const std::vector<UncertaintyCategory>& categories, double full = 0.5,
                                               double floor = 0.15);

// d(output)/d(parameter) = (plus - minus) / (2 delta), in output unit per parameter unit;
// `normalized`: times parameter / output (dimensionless elasticity), masked where output is zero.
Result<FieldDataset> localSensitivity(const FieldDataset& minus, const FieldDataset& plus, const std::string& parameter, const std::string& parameterUnit,
                                      double value, double delta, bool normalized = false);
struct Influence {
    std::string parameter;
    double value = 0.0;  // the influence measure, as given
    std::string measure; // what the number is ("|normalized sensitivity| at the target", "Sobol total index")
};
// Parameters ordered by decreasing |value|; the measure is kept with each.
std::vector<Influence> rankInfluence(std::vector<Influence> influences);

struct ResidualSet {
    FieldDataset residual;    // measured - predicted
    FieldDataset relative;    // residual / |measured|
    std::optional<FieldDataset> normalized;  // residual / sqrt(u_m^2 + u_p^2)
    double rms = 0.0, largest = 0.0;
    std::size_t compared = 0, skipped = 0;
    std::vector<std::string> notes;
};
// `relativeFloor`: |measured| below it has no relative residual (masked).
Result<ResidualSet> residuals(const FieldDataset& measured, const FieldDataset& predicted, double relativeFloor);

}  // namespace resonant::visualization
