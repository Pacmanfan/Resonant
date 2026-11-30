#include "visualization/UncertaintyDisplay.h"

#include "foundation/Dimensions.h"
#include "visualization/FieldSampling.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

std::string names(const std::vector<UncertaintyCategory>& c)
{
    std::string s;
    for (UncertaintyCategory k : c)
        s += (s.empty() ? "" : " + ") + std::string(toString(k));
    return s;
}

// A derived real scalar dataset on the source's geometry.
FieldDataset scalarLike(const FieldDataset& d, const QuantityInfo& q, std::vector<double> values, const std::string& operation,
                        const std::vector<std::uint8_t>* valid = nullptr, const std::string& reason = {})
{
    FieldDataset out;
    out.id = d.id + "/" + q.id;
    out.name = q.name;
    out.geometry = d.geometry;
    out.association = d.association;
    out.metadata = d.metadata;
    if (out.metadata.derivation.empty())
        out.metadata.derivation.push_back("source: " + std::string(toString(d.metadata.provenance)) + " dataset '" + d.name + "'");
    out.metadata.derivation.push_back(operation);
    out.metadata.provenance = Provenance::Derived;
    out.metadata.quantity = q;
    out.metadata.uncertainty.clear();
    out.metadata.declareUnknown("uncertainty", "a display of the source's stated uncertainty");
    if (out.metadata.time.kind == TimeKind::Harmonic)
        out.metadata.time = {TimeKind::Static, 0.0, "", "", "", "of the " + number(d.metadata.time.frequencyHz) + " Hz phasors' magnitude"};
    out.frames.push_back({0.0, {ValueView::own(std::move(values))}});
    std::vector<std::uint8_t> v = valid ? *valid : std::vector<std::uint8_t>(d.tupleCount(), 1);
    bool any = false;
    for (std::size_t t = 0; t < v.size(); ++t) {
        v[t] = v[t] && d.valid(t);
        any = any || !v[t];
    }
    if (any)
        out.mask = Mask{ValueView::own(std::move(v)), true, reason.empty() ? (d.mask ? d.mask->reason : std::string("no value")) : reason};
    return out;
}

Result<std::vector<double>> perSample(const FieldDataset& d, const std::vector<UncertaintyCategory>& categories)
{
    using R = Result<std::vector<double>>;
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    if (d.layout.rank != 0)
        return R::failure("the uncertainty display is per scalar value: take a component or the magnitude first");
    if (categories.empty())
        return R::failure("name the kinds of uncertainty to show");
    std::vector<const UncertaintyEntry*> used;
    for (const UncertaintyEntry& u : d.metadata.uncertainty)
        if (std::find(categories.begin(), categories.end(), u.category) != categories.end())
            used.push_back(&u);
    if (used.empty()) {
        std::string why;
        for (const Unknown& u : d.metadata.unknowns)
            if (u.fact == "uncertainty")
                why = " (" + u.reason + ")";
        return R::failure("the dataset states no " + names(categories) + " uncertainty" + why + ": nothing to show");
    }
    std::vector<double> u(d.tupleCount(), 0.0);
    for (std::size_t t = 0; t < u.size(); ++t) {
        const double v = std::abs(d.value(0, t));
        double sum = 0.0;
        for (const UncertaintyEntry* e : used) {
            sum += e->standard * e->standard + (e->relative * v) * (e->relative * v);
            if (e->perSample)
                sum += e->perSample->real(t) * e->perSample->real(t);
        }
        u[t] = std::sqrt(sum);
    }
    return u;
}

}  // namespace

Result<FieldDataset> standardUncertainty(const FieldDataset& d, const std::vector<UncertaintyCategory>& categories)
{
    auto u = perSample(d, categories);
    if (!u)
        return Result<FieldDataset>::failure(u.message());
    auto out = scalarLike(d, {d.metadata.quantity.id + ".standard_uncertainty", names(categories) + " standard uncertainty of " + d.metadata.quantity.name,
                              d.metadata.quantity.unit},
                          u.take(), "standard uncertainty of the " + names(categories) + " component(s)" + (categories.size() > 1 ? ", root-sum-square (assumed uncorrelated)" : ""));
    if (Status s = out.validate(); !s)
        return Result<FieldDataset>::failure(s.message());
    return out;
}

Result<UncertaintyBand> uncertaintyBand(const FieldDataset& d, const std::vector<UncertaintyCategory>& categories, double k)
{
    if (!(k > 0.0))
        return Result<UncertaintyBand>::failure("a positive coverage factor");
    if (d.complex)
        return Result<UncertaintyBand>::failure("a band is drawn about a real value: take the magnitude or a part first");
    auto u = perSample(d, categories);
    if (!u)
        return Result<UncertaintyBand>::failure(u.message());
    std::vector<double> lo, hi;
    for (std::size_t t = 0; t < u.value().size(); ++t) {
        lo.push_back(d.real(0, t) - k * u.value()[t]);
        hi.push_back(d.real(0, t) + k * u.value()[t]);
    }
    const std::string what = names(categories) + " uncertainty band, k = " + number(k);
    UncertaintyBand band{scalarLike(d, {d.metadata.quantity.id + ".lower", "lower bound (" + what + ")", d.metadata.quantity.unit}, lo, "value - k u, " + what),
                         scalarLike(d, {d.metadata.quantity.id + ".upper", "upper bound (" + what + ")", d.metadata.quantity.unit}, hi, "value + k u, " + what)};
    return band;
}

Result<FieldDataset> relativeUncertainty(const FieldDataset& d, const std::vector<UncertaintyCategory>& categories)
{
    auto u = perSample(d, categories);
    if (!u)
        return Result<FieldDataset>::failure(u.message());
    std::vector<double> r(u.value().size(), 0.0);
    std::vector<std::uint8_t> valid(r.size(), 1);
    for (std::size_t t = 0; t < r.size(); ++t) {
        const double v = std::abs(d.value(0, t));
        if (!(v > 0.0))
            valid[t] = 0;
        else
            r[t] = u.value()[t] / v;
    }
    auto out = scalarLike(d, {d.metadata.quantity.id + ".relative_uncertainty", "relative " + names(categories) + " uncertainty of " + d.metadata.quantity.name, "1"},
                          r, "u / |value|", &valid, "a zero value has no relative uncertainty");
    if (Status s = out.validate(); !s)
        return Result<FieldDataset>::failure(s.message());
    return out;
}

Result<std::vector<double>> uncertaintyOpacity(const FieldDataset& d, const std::vector<UncertaintyCategory>& categories, double full, double floor)
{
    if (!(full > 0.0) || !(floor >= 0.0 && floor < 1.0))
        return Result<std::vector<double>>::failure("a positive full-scale relative uncertainty and a floor in [0, 1)");
    auto r = relativeUncertainty(d, categories);
    if (!r)
        return Result<std::vector<double>>::failure(r.message());
    std::vector<double> a(r.value().tupleCount(), floor);
    for (std::size_t t = 0; t < a.size(); ++t)
        if (r.value().valid(t))
            a[t] = 1.0 - (1.0 - floor) * std::min(1.0, r.value().real(0, t) / full);
    return a;
}

Result<FieldDataset> localSensitivity(const FieldDataset& minus, const FieldDataset& plus, const std::string& parameter, const std::string& parameterUnit,
                                      double value, double delta, bool normalized)
{
    using R = Result<FieldDataset>;
    if (Status s = minus.validate(); !s)
        return R::failure(s.message());
    if (Status s = plus.validate(); !s)
        return R::failure(s.message());
    if (minus.layout.rank != 0 || plus.layout.rank != 0 || minus.complex || plus.complex)
        return R::failure("a sensitivity map is of a real scalar output");
    if (minus.tupleCount() != plus.tupleCount() || minus.metadata.quantity.unit != plus.metadata.quantity.unit)
        return R::failure("the two runs must give the same output on the same samples");
    if (!(delta > 0.0) || !unitIsValid(parameterUnit))
        return R::failure("a positive parameter step and a parameter unit");
    std::vector<double> s(minus.tupleCount(), 0.0);
    std::vector<std::uint8_t> valid(s.size(), 1);
    for (std::size_t t = 0; t < s.size(); ++t) {
        const double a = minus.real(0, t), b = plus.real(0, t), derivative = (b - a) / (2.0 * delta);
        if (!plus.valid(t)) {
            valid[t] = 0;
            continue;
        }
        if (normalized) {
            const double centre = 0.5 * (a + b);
            if (!(std::abs(centre) > 0.0)) {
                valid[t] = 0;
                continue;
            }
            s[t] = derivative * value / centre;
        } else {
            s[t] = derivative;
        }
    }
    const std::string unit = normalized ? "1" : "(" + minus.metadata.quantity.unit + ")/(" + parameterUnit + ")";
    if (!unitIsValid(unit))
        return R::failure("the sensitivity's unit '" + unit + "' does not parse");
    auto out = scalarLike(minus, {minus.metadata.quantity.id + ".sensitivity_" + parameter,
                                  std::string(normalized ? "normalized sensitivity" : "sensitivity") + " of " + minus.metadata.quantity.name + " to " + parameter, unit},
                          s, "central difference (output(" + parameter + " + " + number(delta) + ") - output(" + parameter + " - " + number(delta) + ")) / " +
                                 number(2.0 * delta) + " at " + parameter + " = " + number(value) + " " + parameterUnit +
                                 (normalized ? ", times " + parameter + " / output (dimensionless)" : std::string()),
                          &valid, normalized ? "zero output: no normalized sensitivity" : "no value");
    if (Status st = out.validate(); !st)
        return R::failure(st.message());
    return out;
}

std::vector<Influence> rankInfluence(std::vector<Influence> influences)
{
    std::stable_sort(influences.begin(), influences.end(), [](const Influence& a, const Influence& b) { return std::abs(a.value) > std::abs(b.value); });
    return influences;
}

Result<ResidualSet> residuals(const FieldDataset& m, const FieldDataset& p, double floor)
{
    using R = Result<ResidualSet>;
    if (Status s = m.validate(); !s)
        return R::failure(s.message());
    if (Status s = p.validate(); !s)
        return R::failure(s.message());
    if (m.layout.rank != 0 || p.layout.rank != 0)
        return R::failure("residuals are formed of scalars");
    if (m.complex != p.complex)
        return R::failure("a measured and a predicted value of different kinds (real and complex) cannot be compared");
    auto factor = convertUnit(1.0, p.metadata.quantity.unit, m.metadata.quantity.unit);
    if (!factor)
        return R::failure("the prediction is in '" + p.metadata.quantity.unit + "', the measurement in '" + m.metadata.quantity.unit + "': " + factor.message());
    if (!(floor >= 0.0))
        return R::failure("a non-negative floor for the relative residual");
    ResidualSet out;
    const std::size_t n = m.tupleCount();
    std::vector<double> r(n, 0.0), rel(n, 0.0);
    std::vector<std::uint8_t> valid(n, 1), relValid(n, 1);
    std::vector<double> predictedValues(n, 0.0);
    double sum = 0.0;
    const bool axis = m.geometry->kind == GeometryKind::Axis;
    if (axis && p.geometry->kind == GeometryKind::Axis) {
        auto ax = convertUnit(1.0, p.geometry->axis.quantity.unit, m.geometry->axis.quantity.unit);
        if (!ax)
            return R::failure("the two axes are not of one quantity");
    }
    for (std::size_t t = 0; t < n; ++t) {
        if (!m.valid(t)) {
            valid[t] = relValid[t] = 0;
            ++out.skipped;
            continue;
        }
        Result<FieldSample> s = axis ? sampleAxisAt(p, 0, m.geometry->axis.at(t)) : sampleAt(p, 0, m.geometry->position(t));
        if (!s || !s.value().valid) {
            valid[t] = relValid[t] = 0;
            ++out.skipped;
            continue;
        }
        const std::complex<double> predicted = s.value().values[0] * factor.value();
        const std::complex<double> diff = m.value(0, t) - predicted;
        r[t] = m.complex ? std::abs(diff) : diff.real();
        predictedValues[t] = std::abs(predicted);
        const double measured = std::abs(m.value(0, t));
        if (measured > floor)
            rel[t] = std::abs(diff) / measured;
        else
            relValid[t] = 0;
        sum += std::norm(diff);
        out.largest = std::max(out.largest, std::abs(diff));
        ++out.compared;
    }
    out.rms = out.compared > 0 ? std::sqrt(sum / static_cast<double>(out.compared)) : 0.0;
    const std::string unit = m.metadata.quantity.unit;
    out.residual = scalarLike(m, {m.metadata.quantity.id + ".residual", (m.complex ? "|measured - predicted| of " : "measured - predicted ") + m.metadata.quantity.name, unit},
                              r, "residual: measured - predicted (" + p.name + ", read at the measured samples by its " + std::string(toString(p.metadata.interpolation)) +
                                     " interpolation)",
                              &valid, "no prediction or no measurement there");
    out.relative = scalarLike(m, {m.metadata.quantity.id + ".relative_residual", "relative residual of " + m.metadata.quantity.name, "1"}, rel,
                              "|measured - predicted| / |measured|", &relValid,
                              "|measured| at or below " + number(floor) + " " + unit + ": no relative residual (not divided by a near-zero value)");
    // Normalized residuals need a standard uncertainty for both: the measurement's at its samples,
    // the prediction's stated absolute and relative parts at the value read (its per-sample part
    // belongs to its own samples and is used only when they are the measurement's).
    const auto stated = [](const Metadata& md, double value, std::optional<std::size_t> sample) -> std::optional<double> {
        if (md.uncertainty.empty())
            return std::nullopt;
        double squares = 0.0;
        for (const UncertaintyEntry& e : md.uncertainty) {
            squares += e.standard * e.standard + (e.relative * value) * (e.relative * value);
            if (e.perSample) {
                if (!sample)
                    return std::nullopt;
                squares += e.perSample->real(*sample) * e.perSample->real(*sample);
            }
        }
        return std::sqrt(squares);
    };
    const bool sameSamples = p.geometry == m.geometry;
    bool normalizable = !m.metadata.uncertainty.empty() && !p.metadata.uncertainty.empty();
    std::vector<double> z(n, 0.0);
    std::vector<std::uint8_t> zv = valid;
    for (std::size_t t = 0; t < n && normalizable; ++t) {
        if (!zv[t])
            continue;
        const auto um = stated(m.metadata, std::abs(m.value(0, t)), t);
        const auto up = stated(p.metadata, predictedValues[t] / std::max(std::abs(factor.value()), 1e-300), sameSamples ? std::optional<std::size_t>(t) : std::nullopt);
        if (!um || !up) {
            normalizable = false;
            break;
        }
        const double u = std::hypot(*um, *up * factor.value());
        if (!(u > 0.0))
            zv[t] = 0;
        else
            z[t] = r[t] / u;
    }
    if (normalizable)
        out.normalized = scalarLike(m, {m.metadata.quantity.id + ".normalized_residual", "normalized residual of " + m.metadata.quantity.name, "1"}, z,
                                    "residual / sqrt(u_measured^2 + u_predicted^2) (every stated category of each, assumed uncorrelated)", &zv,
                                    "no stated uncertainty there");
    else
        out.notes.push_back("no normalized residual: the measurement and the prediction must both state their uncertainty at the compared samples");
    if (out.skipped > 0)
        out.notes.push_back(std::to_string(out.skipped) + " measured sample(s) without a prediction or masked: not compared");
    return out;
}

}  // namespace resonant::visualization
