#include "mechanics/TuningMechanisms.h"

#include <cmath>

namespace resonant::mechanics {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

Status PreloadTuning::validate() const
{
    if (!(baseStiffness > 0.0) || !(eulerLoad > 0.0) || !std::isfinite(baseStiffness + eulerLoad + minimumTension + maximumTension))
        return Status::failure("a preload tuning needs a positive base stiffness and Euler load");
    if (!(minimumTension > -eulerLoad))
        return Status::failure("the smallest tension must stay above the buckling load (-P_E): at it the stiffness vanishes and the beam buckles");
    if (!(maximumTension >= minimumTension))
        return Status::failure("the largest tension must not be below the smallest");
    return Status::success();
}

double PreloadTuning::stiffness(double tension) const
{
    return baseStiffness * (1.0 + tension / eulerLoad);
}

Result<double> PreloadTuning::tensionFor(double k) const
{
    const double tension = (k / baseStiffness - 1.0) * eulerLoad;
    if (!(tension >= minimumTension - 1e-12 * eulerLoad) || !(tension <= maximumTension + 1e-12 * eulerLoad))
        return Result<double>::failure("the stiffness " + std::to_string(k) + " N/m needs a tension of " + std::to_string(tension) +
                                       " N, outside the mechanism's range [" + std::to_string(minimumTension) + ", " + std::to_string(maximumTension) + "] N");
    return tension;
}

Result<PreloadTuning> pinnedBeamPreload(double E, double I, double L, double area, double allowableStress, double compressionFraction)
{
    using R = Result<PreloadTuning>;
    if (!(E > 0.0) || !(I > 0.0) || !(L > 0.0) || !(area > 0.0) || !(allowableStress > 0.0))
        return R::failure("a preloaded beam needs a positive modulus, second moment, length, area and allowable stress");
    if (!(compressionFraction >= 0.0) || !(compressionFraction < 1.0))
        return R::failure("the compression is a fraction of the buckling load in [0, 1)");
    PreloadTuning t;
    t.baseStiffness = std::pow(kPi, 4) * E * I / (2.0 * L * L * L);
    t.eulerLoad = kPi * kPi * E * I / (L * L);
    t.maximumTension = allowableStress * area;
    t.minimumTension = -std::min(compressionFraction * t.eulerLoad, allowableStress * area);
    if (Status s = t.validate(); !s)
        return R::failure(s.message());
    return t;
}

Status ShuntTuning::validate() const
{
    if (!(shortCircuitStiffness > 0.0) || !(coupling != 0.0) || !(capacitance > 0.0) || !std::isfinite(shortCircuitStiffness + coupling + capacitance))
        return Status::failure("a shunt tuning needs a positive short-circuit stiffness and capacitance and a coupling that is not zero");
    if (!(minimumShunt >= 0.0) || !(maximumShunt >= minimumShunt) || !std::isfinite(maximumShunt))
        return Status::failure("the shunt capacitance needs a range 0 <= minimum <= maximum (finite)");
    return Status::success();
}

double ShuntTuning::stiffness(double shunt) const
{
    return shortCircuitStiffness + coupling * coupling / (capacitance + shunt);
}

Result<double> ShuntTuning::shuntFor(double k) const
{
    if (!(k > shortCircuitStiffness))
        return Result<double>::failure("no shunt gives a stiffness at or below the short-circuit value");
    const double shunt = coupling * coupling / (k - shortCircuitStiffness) - capacitance;
    if (!(shunt >= minimumShunt - 1e-12 * capacitance) || !(shunt <= maximumShunt + 1e-12 * capacitance))
        return Result<double>::failure("the stiffness " + std::to_string(k) + " N/m needs a shunt of " + std::to_string(shunt) + " F, outside the mechanism's range");
    return std::max(shunt, 0.0);
}

double ShuntTuning::frequencyRange() const
{
    return std::sqrt(openCircuitStiffness() / shortCircuitStiffness) - 1.0;
}

}  // namespace resonant::mechanics
