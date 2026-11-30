#pragma once

// Spatial property fields (RES-FAM-007): a property of a region that varies
// along one axis of a frame - constant, linear, power-law, exponential or
// tabulated - with its unit and bounds, marked idealized (a mathematical
// distribution) or realizable (measured or produced by a named process).
// Positions are normalized to the region's extent along the axis (0 at the
// start, 1 at the end), so a field follows its layer when the layer changes
// thickness.
//
// Further grading functions (REQ-CHAT-20261128-098, RES-FAM-039):
//   polynomial  sum of coefficients[k] s^k
//   steps       layered grading: piecewise constant, table[i] = (start, value)
//   expression  a user-defined function of s (the expression language of
//               optimization/Expression: + - * / ^, sqrt, exp, log, sin, cos, min, max, pi)
//   combined    the sum or the product of several fields (terms), each of any kind
// and a geometry-driven measure: with measure "distance", s is replaced by the
// normalized distance from the nearest end of the axis (0 at both surfaces, 1 at
// the middle), so a profile follows the region's boundary. A field may require
// continuity: a jump is then refused, with where it is.

#include "foundation/Result.h"
#include "optimization/Expression.h"

#include <nlohmann/json.hpp>

#include <string>
#include <utility>
#include <vector>

namespace resonant::matter {

struct PropertyField {
    std::string id;
    std::string region;
    // "domain.key" (thermal.thermalConductivity), or "fraction:<constituent>" for a
    // graded composition.
    std::string property;
    std::string axis = "stack";  // stack (through the thickness), x, y, z of the object frame
    std::string kind = "linear"; // one of fieldKinds()
    double from = 0.0, to = 0.0; // the values at s = 0 and s = 1
    double exponent = 1.0;       // power-law: from + (to - from) s^exponent
    std::vector<std::pair<double, double>> table;  // (s, value), s increasing in [0, 1]; steps: (start, value), the first at 0
    std::vector<double> coefficients;              // polynomial: c0 + c1 s + c2 s^2 + ...
    std::string expression;                        // expression: a function of s, in the field's unit
    std::string combination;                       // combined: sum or product
    std::vector<PropertyField> terms;              // combined: the fields combined (their region and property are this field's)
    std::string measure = "position";              // position (s along the axis) or distance (from the nearest end of the axis)
    bool continuous = false;                       // continuity is required: a jump is refused
    std::string unit;
    bool realizable = false;     // false: an idealized distribution
    std::string process;         // realizable: the process that produces it
    std::string provenance = "unstated";
    std::string note;

    // The value at s in [0, 1].
    double at(double s) const;
    double minimum() const;
    double maximum() const;
    // Integrals over s in [0, 1]: the mean (parallel combination) and the harmonic mean
    // (series combination, 1 / mean of 1/v), by adaptive Simpson to 1e-12 relative.
    double mean() const;
    double harmonicMean() const;
    // n sublayers of equal thickness, each with the value at its midpoint.
    std::vector<double> discretize(int n) const;
    // The relative change in the series (harmonic) combination between n and 2n midpoint
    // sublayers: an estimate of the discretization error with n.
    double discretizationError(int n) const;

    // The positions (in s) where the field jumps: the starts of unequal steps, of this
    // field and of its terms; mirrored about the middle for the distance measure.
    std::vector<double> discontinuities() const;
    Status validate() const;
    nlohmann::json toJson() const;
    static Result<PropertyField> fromJson(const nlohmann::json& j);
    // The kind's function of the measured coordinate (at() applies the measure first).
    double value(double measured) const;
    // The parsed expression, kept between evaluations (not part of the field's content).
    mutable optimization::Expression parsed_{};
    mutable std::string parsedText_{};
};

const std::vector<std::string>& fieldKinds();

// The physical range of a property a field may take ("domain.key", "fraction:<c>",
// "microstructure.porosity", "orientation.angle"), with the reason for each bound.
// Unbounded properties have neither.
struct PropertyBounds {
    bool hasLower = false, hasUpper = false;
    double lower = 0.0, upper = 0.0;
    bool lowerInclusive = false, upperInclusive = false;
    std::string reason;
};
PropertyBounds propertyBounds(const std::string& property);

}  // namespace resonant::matter
