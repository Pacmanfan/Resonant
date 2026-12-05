#include "visualization/DataMetadata.h"

#include "foundation/Dimensions.h"

#include <array>
#include <cmath>
#include <utility>

namespace resonant::visualization {

namespace {

template <typename E, std::size_t N>
std::string_view nameOf(const std::array<std::pair<E, std::string_view>, N>& table, E value)
{
    for (const auto& [e, name] : table)
        if (e == value)
            return name;
    return table.front().second;
}

template <typename E, std::size_t N>
std::optional<E> valueOf(const std::array<std::pair<E, std::string_view>, N>& table, std::string_view text)
{
    for (const auto& [e, name] : table)
        if (name == text)
            return e;
    return std::nullopt;
}

constexpr std::array<std::pair<Provenance, std::string_view>, 5> kProvenance{{{Provenance::Computed, "computed"},
                                                                             {Provenance::Measured, "measured"},
                                                                             {Provenance::Synthetic, "synthetic"},
                                                                             {Provenance::Derived, "derived"},
                                                                             {Provenance::Imported, "imported"}}};
constexpr std::array<std::pair<TimeKind, std::string_view>, 3> kTime{
    {{TimeKind::Static, "static"}, {TimeKind::Series, "series"}, {TimeKind::Harmonic, "harmonic"}}};
constexpr std::array<std::pair<Interpolation, std::string_view>, 5> kInterpolation{{{Interpolation::None, "none"},
                                                                                   {Interpolation::Nearest, "nearest"},
                                                                                   {Interpolation::Linear, "linear"},
                                                                                   {Interpolation::CellConstant, "cell-constant"},
                                                                                   {Interpolation::ElementShape, "element-shape"}}};
constexpr std::array<std::pair<UncertaintyCategory, std::string_view>, 4> kUncertainty{{{UncertaintyCategory::Measurement, "measurement"},
                                                                                       {UncertaintyCategory::Model, "model"},
                                                                                       {UncertaintyCategory::Parameter, "parameter"},
                                                                                       {UncertaintyCategory::Numerical, "numerical"}}};

}  // namespace

std::string_view toString(Provenance value) { return nameOf(kProvenance, value); }
std::string_view toString(TimeKind value) { return nameOf(kTime, value); }
std::string_view toString(Interpolation value) { return nameOf(kInterpolation, value); }
std::string_view toString(UncertaintyCategory value) { return nameOf(kUncertainty, value); }
std::optional<Provenance> provenanceFromString(std::string_view text) { return valueOf(kProvenance, text); }
std::optional<TimeKind> timeKindFromString(std::string_view text) { return valueOf(kTime, text); }
std::optional<Interpolation> interpolationFromString(std::string_view text) { return valueOf(kInterpolation, text); }
std::optional<UncertaintyCategory> uncertaintyCategoryFromString(std::string_view text) { return valueOf(kUncertainty, text); }

bool unitIsValid(std::string_view unit)
{
    if (unit == "dB" || unit == "FS")
        return true;
    return !unit.empty() && parseUnit(unit).ok();
}

bool Metadata::declaredUnknown(std::string_view fact) const
{
    for (const Unknown& u : unknowns)
        if (u.fact == fact)
            return true;
    return false;
}

void Metadata::declareUnknown(std::string fact, std::string reason)
{
    for (Unknown& u : unknowns)
        if (u.fact == fact) {
            u.reason = std::move(reason);
            return;
        }
    unknowns.push_back({std::move(fact), std::move(reason)});
}

std::vector<std::string> Metadata::undeclaredFacts() const
{
    std::vector<std::string> missing;
    const auto check = [&](std::string_view fact, bool stated) {
        if (!stated && !declaredUnknown(fact))
            missing.emplace_back(fact);
    };
    check("source-solver", !sourceSolver.empty());
    check("source-result", !sourceResult.empty());
    check("uncertainty", !uncertainty.empty());
    check("resolution", spacing > 0.0 || !resolution.empty());
    check("computed-precision", !computedPrecision.empty());
    return missing;
}

Status Metadata::validate() const
{
    if (quantity.id.empty() || quantity.name.empty())
        return Status::failure("the dataset names no quantity (an id and a name)");
    if (!unitIsValid(quantity.unit))
        return Status::failure("the unit '" + quantity.unit + "' of " + quantity.name + " is not a unit expression");
    if (frame.empty())
        return Status::failure("the dataset names no coordinate frame");
    if (!(spacing >= 0.0) || !std::isfinite(spacing))
        return Status::failure("the sample spacing must be a non-negative number");
    switch (time.kind) {
    case TimeKind::Harmonic:
        if (!(time.frequencyHz > 0.0) || !std::isfinite(time.frequencyHz))
            return Status::failure("a harmonic dataset needs its frequency (Hz, > 0)");
        if (time.phaseConvention.empty())
            return Status::failure("a harmonic dataset needs its phase convention (e^{+j omega t} or e^{-i omega t})");
        if (time.amplitude != "peak" && time.amplitude != "rms")
            return Status::failure("a harmonic dataset must state whether its magnitude is the peak or the RMS amplitude");
        break;
    case TimeKind::Series:
        if (time.origin.empty())
            return Status::failure("a time series must state what its times count from");
        break;
    case TimeKind::Static: break;
    }
    for (const Unknown& u : unknowns) {
        bool known = false;
        for (std::string_view f : kDeclarableFacts)
            known = known || f == u.fact;
        if (!known)
            return Status::failure("'" + u.fact + "' is not a fact a dataset may declare unknown");
        if (u.reason.empty())
            return Status::failure("the unknown fact '" + u.fact + "' needs the reason it is unknown");
    }
    if (const auto missing = undeclaredFacts(); !missing.empty())
        return Status::failure("the fact '" + missing.front() + "' is neither stated nor declared unknown");
    if (!representation.empty() && representation != "resolved" && representation != "homogenized")
        return Status::failure("the representation '" + representation + "' is neither 'resolved' nor 'homogenized'");
    if (!scale.empty() && scale != "component" && scale != "representative" && scale != "cell" && scale != "local")
        return Status::failure("the scale '" + scale + "' is not one of component, representative, cell, local");
    for (const UncertaintyEntry& u : uncertainty) {
        if (u.description.empty())
            return Status::failure("every uncertainty needs a description of what it is");
        if (!(u.standard >= 0.0) || !(u.relative >= 0.0))
            return Status::failure("an uncertainty cannot be negative");
        if (u.standard == 0.0 && u.relative == 0.0 && !u.perSample)
            return Status::failure("the uncertainty '" + u.description + "' states no value");
        if (u.perSample && u.perSample->complex())
            return Status::failure("a per-sample uncertainty is a real standard uncertainty");
    }
    return Status::success();
}

}  // namespace resonant::visualization
