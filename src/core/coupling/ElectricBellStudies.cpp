#include "coupling/ElectricBellStudies.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

namespace resonant::coupling {

using nlohmann::json;

namespace {

json quantity(double value, const char* unit)
{
    return {{"value", value}, {"unit", unit}};
}

// The maximum of f on [a, b] by golden-section search (f unimodal there).
template <typename F>
double maximize(F f, double a, double b)
{
    const double g = (std::sqrt(5.0) - 1.0) / 2.0;
    double x1 = b - g * (b - a), x2 = a + g * (b - a);
    double f1 = f(x1), f2 = f(x2);
    for (int i = 0; i < 80 && (b - a) > 1e-9 * (std::abs(a) + std::abs(b)); ++i) {
        if (f1 > f2) {
            b = x2;
            x2 = x1;
            f2 = f1;
            x1 = b - g * (b - a);
            f1 = f(x1);
        } else {
            a = x1;
            x1 = x2;
            f1 = f2;
            x2 = a + g * (b - a);
            f2 = f(x2);
        }
    }
    return 0.5 * (a + b);
}

// Where f crosses `level` between a (above) and b (below), by bisection.
template <typename F>
double crossing(F f, double level, double a, double b)
{
    for (int i = 0; i < 80; ++i) {
        const double mid = 0.5 * (a + b);
        if (f(mid) > level)
            a = mid;
        else
            b = mid;
    }
    return 0.5 * (a + b);
}

std::string text(double value)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.6g", value);
    return buffer;
}

}  // namespace

json BellMetrics::toJson() const
{
    return {{"frequency", quantity(frequency, "Hz")},
            {"tipDisplacement", quantity(tipDisplacement, "m")},
            {"voltage", quantity(voltage, "V")},
            {"current", quantity(current, "A")},
            {"loadPower", quantity(loadPower, "W")},
            {"inputPower", quantity(inputPower, "W")},
            {"conversionEfficiency", conversionEfficiency},
            {"captureRatio", captureRatio},
            {"maxStrain", maxStrain},
            {"maxStress", quantity(maxStress, "Pa")},
            {"shortCircuitFrequency", quantity(shortCircuitHz, "Hz")},
            {"openCircuitFrequency", quantity(openCircuitHz, "Hz")},
            {"couplingSquared", couplingSquared},
            {"mass", quantity(mass, "kg")},
            {"piezoVolume", quantity(piezoVolume, "m^3")},
            {"verified", verified},
            {"warnings", warnings}};
}

Result<BellMetrics> bellMetrics(const ElectricBellSystem& system, double frequencyHz, const BellSolveOptions& options)
{
    using R = Result<BellMetrics>;
    auto solved = solveBellHarmonic(system, frequencyHz, options);
    if (!solved.ok())
        return R::failure(solved.message());
    auto description = describeBell(system);
    if (!description.ok())
        return R::failure(description.message());
    const BellHarmonicResult& r = solved.value();
    const BellDescription& d = description.value();
    BellMetrics m;
    m.frequency = r.frequency;
    m.tipDisplacement = std::abs(r.tipDisplacement);
    m.voltage = std::abs(r.voltage);
    m.current = std::abs(r.current);
    m.loadPower = r.loadPower;
    m.inputPower = r.inputPower;
    for (const auto& ratio : r.ratios) {
        if (ratio.id == "conversion-efficiency")
            m.conversionEfficiency = ratio.value;
        if (ratio.id == "capture-ratio")
            m.captureRatio = ratio.value;
    }
    m.maxStrain = r.maxStrain;
    double stiffest = 0.0;
    for (const auto& layer : system.resonator.layers)
        stiffest = std::max(stiffest, layer.youngsModulus);
    m.maxStress = r.maxStrain * stiffest;
    m.shortCircuitHz = d.model.shortCircuitHz;
    m.openCircuitHz = d.model.openCircuitHz;
    m.couplingSquared = d.model.couplingSquared;
    m.mass = d.mass + system.resonator.tipMass;
    std::set<int> counted;
    for (const auto& t : system.transducers)
        if (counted.insert(t.layer).second)
            m.piezoVolume += system.resonator.layers[size_t(t.layer)].thickness * system.resonator.length * system.resonator.width;
    m.verified = r.verified;
    m.warnings = r.warnings;
    return m;
}

Result<double> bellPowerResonance(const ElectricBellSystem& system, const BellSolveOptions& options)
{
    auto description = describeBell(system);
    if (!description.ok())
        return Result<double>::failure(description.message());
    const auto& model = description.value().model;
    if (system.circuit.kind == "open")
        return model.openCircuitHz;
    if (system.circuit.kind != "resistive" && system.circuit.kind != "resistive-capacitive")
        return model.shortCircuitHz;
    auto power = [&](double f) {
        auto s = solveBellHarmonic(system, f, options);
        return s.ok() ? s.value().loadPower : 0.0;
    };
    // The loaded resonance lies between the short- and the open-circuit ones: scan, then refine.
    const double lo = 0.8 * model.shortCircuitHz, hi = 1.2 * model.openCircuitHz;
    const int n = 100;
    double best = 0.0, at = lo;
    for (int i = 0; i <= n; ++i) {
        const double f = lo + (hi - lo) * i / n;
        const double p = power(f);
        if (p > best) {
            best = p;
            at = f;
        }
    }
    const double step = (hi - lo) / n;
    return maximize(power, at - step, at + step);
}

json BellFrequencyResponse::toJson() const
{
    return {{"circuit", circuit},
            {"fidelity", std::string(toString(fidelity))},
            {"frequency", {{"unit", "Hz"}, {"values", frequency}}},
            {"tipDisplacement", {{"unit", "m"}, {"values", tipDisplacement}}},
            {"voltage", {{"unit", "V"}, {"values", voltage}}},
            {"loadPower", {{"unit", "W"}, {"values", loadPower}}},
            {"conversionEfficiency", {{"unit", ""}, {"values", conversionEfficiency}}},
            {"phase", {{"unit", "rad"}, {"values", phase}}},
            {"displacementResonance", quantity(displacementResonance, "Hz")},
            {"powerResonance", quantity(powerResonance, "Hz")},
            {"peakPower", quantity(peakPower, "W")},
            {"halfPowerBandwidth", quantity(halfPowerBandwidth, "Hz")},
            {"quality", quality}};
}

Result<BellFrequencyResponse> bellFrequencyResponse(const ElectricBellSystem& system, double startHz, double endHz, int points, const BellSolveOptions& options)
{
    using R = Result<BellFrequencyResponse>;
    if (!(startHz > 0.0) || !(endHz > startHz) || !std::isfinite(endHz))
        return R::failure("the frequency range needs 0 < start < end");
    if (points < 3 || points > 200000)
        return R::failure("between 3 and 200000 frequencies can be computed");
    BellFrequencyResponse out;
    out.circuit = system.circuit.kind;
    out.fidelity = options.fidelity;
    int bestTip = 0, bestPower = 0;
    for (int i = 0; i < points; ++i) {
        const double f = startHz + (endHz - startHz) * i / (points - 1);
        auto s = solveBellHarmonic(system, f, options);
        if (!s.ok())
            return R::failure(s.message());
        const BellHarmonicResult& r = s.value();
        out.frequency.push_back(f);
        out.tipDisplacement.push_back(std::abs(r.tipDisplacement));
        out.voltage.push_back(std::abs(r.voltage));
        out.loadPower.push_back(r.loadPower);
        out.conversionEfficiency.push_back(r.inputPower > 0.0 ? r.loadPower / r.inputPower : 0.0);
        out.phase.push_back(std::arg(r.tipDisplacement / r.forces[0]));
        if (out.tipDisplacement.back() > out.tipDisplacement[size_t(bestTip)])
            bestTip = i;
        if (out.loadPower.back() > out.loadPower[size_t(bestPower)])
            bestPower = i;
    }
    auto tip = [&](double f) {
        auto s = solveBellHarmonic(system, f, options);
        return s.ok() ? std::abs(s.value().tipDisplacement) : 0.0;
    };
    auto power = [&](double f) {
        auto s = solveBellHarmonic(system, f, options);
        return s.ok() ? s.value().loadPower : 0.0;
    };
    const double step = (endHz - startHz) / (points - 1);
    auto refine = [&](auto f, int index) {
        // A peak at the edge of the range is not a resonance inside it: report the edge.
        if (index == 0 || index == points - 1)
            return out.frequency[size_t(index)];
        return maximize(f, out.frequency[size_t(index)] - step, out.frequency[size_t(index)] + step);
    };
    out.displacementResonance = refine(tip, bestTip);
    const bool takesPower = out.loadPower[size_t(bestPower)] > 0.0;
    if (takesPower) {
        out.powerResonance = refine(power, bestPower);
        out.peakPower = power(out.powerResonance);
    }
    // Half-power points: of the load power, or of the squared deflection when no power is taken.
    const double centre = takesPower ? out.powerResonance : out.displacementResonance;
    auto measure = [&](double f) {
        if (takesPower)
            return power(f);
        const double a = tip(f);
        return a * a;
    };
    const double peak = measure(centre);
    if (peak > 0.0 && measure(startHz) < 0.5 * peak && measure(endHz) < 0.5 * peak && centre > startHz && centre < endHz) {
        const double lower = crossing(measure, 0.5 * peak, centre, startHz);
        const double upper = crossing(measure, 0.5 * peak, centre, endHz);
        out.halfPowerBandwidth = upper - lower;
        out.quality = out.halfPowerBandwidth > 0.0 ? centre / out.halfPowerBandwidth : 0.0;
    }
    return out;
}

json BellResonanceExploration::toJson() const
{
    return {{"open", open.toJson()}, {"short", shorted.toJson()}, {"loaded", loaded.toJson()}, {"shift", quantity(shift, "Hz")}};
}

Result<BellResonanceExploration> bellResonanceExploration(const ElectricBellSystem& system, double startHz, double endHz, int points,
                                                          const BellSolveOptions& options)
{
    using R = Result<BellResonanceExploration>;
    if (system.circuit.kind == "rectifier-storage")
        return R::failure("a rectifier has no frequency response: explore the linear loads, then solve the transient");
    ElectricBellSystem open = system, shorted = system;
    open.circuit.kind = "open";
    shorted.circuit.kind = "short";
    auto o = bellFrequencyResponse(open, startHz, endHz, points, options);
    auto s = bellFrequencyResponse(shorted, startHz, endHz, points, options);
    auto l = bellFrequencyResponse(system, startHz, endHz, points, options);
    for (const auto* r : {&o, &s, &l})
        if (!r->ok())
            return R::failure(r->message());
    BellResonanceExploration out;
    out.open = o.take();
    out.shorted = s.take();
    out.loaded = l.take();
    out.shift = out.open.displacementResonance - out.shorted.displacementResonance;
    return out;
}

json BellSweep::toJson() const
{
    json rows = json::array();
    for (const auto& p : points) {
        json row = {{"value", p.value}, {"label", p.label}, {"valid", p.valid}};
        if (p.valid)
            row["metrics"] = p.metrics.toJson();
        else
            row["failure"] = p.failure;
        rows.push_back(std::move(row));
    }
    return {{"parameter", parameter}, {"unit", unit}, {"retuned", retuned}, {"points", rows}, {"best", best}, {"mostEfficient", mostEfficient}};
}

namespace {

void evaluatePoint(const Result<ElectricBellSystem>& design, bool retune, const BellSolveOptions& options, BellSweepPoint& point)
{
    if (!design.ok()) {
        point.failure = design.message();
        return;
    }
    double frequency = 0.0;
    if (retune) {
        auto tuned = bellPowerResonance(design.value(), options);
        if (!tuned.ok()) {
            point.failure = tuned.message();
            return;
        }
        frequency = tuned.value();
    }
    auto metrics = bellMetrics(design.value(), frequency, options);
    if (!metrics.ok()) {
        point.failure = metrics.message();
        return;
    }
    point.valid = true;
    point.metrics = metrics.take();
}

void rank(BellSweep& sweep)
{
    for (size_t i = 0; i < sweep.points.size(); ++i) {
        const auto& p = sweep.points[i];
        if (!p.valid)
            continue;
        if (sweep.best < 0 || p.metrics.loadPower > sweep.points[size_t(sweep.best)].metrics.loadPower)
            sweep.best = int(i);
        if (sweep.mostEfficient < 0 || p.metrics.conversionEfficiency > sweep.points[size_t(sweep.mostEfficient)].metrics.conversionEfficiency)
            sweep.mostEfficient = int(i);
    }
}

}  // namespace

Result<BellSweep> bellSweep(const ElectricBellSystem& system, const std::string& parameter, const std::vector<double>& values, bool retune,
                            const BellSolveOptions& options)
{
    using R = Result<BellSweep>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    if (values.empty() || values.size() > 100000)
        return R::failure("a sweep needs between 1 and 100000 values");
    if (system.circuit.kind == "rectifier-storage")
        return R::failure("a rectifier has no harmonic solution to sweep: solve transients");
    BellSweep out;
    out.parameter = parameter;
    const bool frequency = parameter == "frequency";
    if (frequency) {
        if (retune)
            return R::failure("a frequency sweep cannot also re-tune the drive");
        out.unit = "Hz";
    } else {
        auto current = bellParameter(system, parameter);
        if (!current.ok())
            return R::failure(current.message());
        for (const auto& p : bellParameters(system))
            if (p.path == parameter)
                out.unit = p.unit;
    }
    out.retuned = retune;
    for (double value : values) {
        BellSweepPoint point;
        point.value = value;
        point.label = text(value) + (out.unit.empty() ? "" : " " + out.unit);
        if (frequency) {
            if (!(value > 0.0)) {
                point.failure = "a drive frequency must be positive";
            } else {
                auto metrics = bellMetrics(system, value, options);
                if (metrics.ok()) {
                    point.valid = true;
                    point.metrics = metrics.take();
                } else {
                    point.failure = metrics.message();
                }
            }
        } else {
            evaluatePoint(withBellParameter(system, parameter, value), retune, options, point);
        }
        out.points.push_back(std::move(point));
    }
    rank(out);
    return out;
}

Result<BellSweep> bellMaterialSweep(const ElectricBellSystem& system, int transducer, const std::vector<std::string>& materials, bool retune,
                                    const BellSolveOptions& options)
{
    using R = Result<BellSweep>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    if (materials.empty())
        return R::failure("a material sweep needs at least one material");
    BellSweep out;
    out.parameter = "material";
    out.retuned = retune;
    for (size_t i = 0; i < materials.size(); ++i) {
        BellSweepPoint point;
        point.value = double(i);
        point.label = materials[i];
        evaluatePoint(withTransducerMaterial(system, transducer, materials[i]), retune, options, point);
        out.points.push_back(std::move(point));
    }
    rank(out);
    return out;
}

json BellRevision::toJson() const
{
    return {{"format", "resonant.electric-bell-revision"}, {"version", 1}, {"id", id},
            {"label", label}, {"parent", parent}, {"provenance", provenance},
            {"system", system.toJson()}, {"options", options.toJson()}, {"metrics", metrics.toJson()}};
}

Result<BellRevision> BellRevision::fromJson(const json& j)
{
    using R = Result<BellRevision>;
    if (!j.is_object() || j.value("format", std::string()) != "resonant.electric-bell-revision")
        return R::failure("not an electric-bell revision");
    BellRevision r;
    try {
        r.id = j.value("id", std::string());
        r.label = j.value("label", std::string());
        r.parent = j.value("parent", std::string());
        r.provenance = j.value("provenance", std::string());
        auto system = ElectricBellSystem::fromJson(j.value("system", json::object()));
        if (!system.ok())
            return R::failure(system.message());
        r.system = system.take();
        const json o = j.value("options", json::object());
        const std::string fidelity = o.value("fidelity", std::string("reduced-order"));
        r.options.fidelity = fidelity == "modal" ? BellFidelity::Modal : BellFidelity::ReducedOrder;
        r.options.modes = o.value("modes", 3);
        r.options.radiation = o.value("radiation", true);
        r.options.pointsAlong = o.value("pointsAlong", 16);
        r.options.pointsAcross = o.value("pointsAcross", 4);
    } catch (const std::exception& e) {
        return R::failure(std::string("the revision cannot be read: ") + e.what());
    }
    if (r.id.empty())
        return R::failure("a revision needs an id");
    // The results are recomputed from the stored design and settings: a stored number is never trusted over the model.
    auto metrics = bellMetrics(r.system, 0.0, r.options);
    if (!metrics.ok())
        return R::failure(metrics.message());
    r.metrics = metrics.take();
    return r;
}

Result<BellRevision> makeRevision(const std::string& id, const std::string& label, const ElectricBellSystem& system, const std::string& parent,
                                  const std::string& provenance, const BellSolveOptions& options)
{
    using R = Result<BellRevision>;
    if (id.empty())
        return R::failure("a revision needs an id");
    if (provenance.empty())
        return R::failure("a revision states where it comes from (original, manual edit, sweep, optimization)");
    auto metrics = bellMetrics(system, 0.0, options);
    if (!metrics.ok())
        return R::failure(metrics.message());
    BellRevision r;
    r.id = id;
    r.label = label;
    r.parent = parent;
    r.provenance = provenance;
    r.system = system;
    r.options = options;
    r.metrics = metrics.take();
    return r;
}

json BellComparison::toJson() const
{
    auto rows = [](const std::vector<BellDifference>& list) {
        json out = json::array();
        for (const auto& d : list) {
            json row = {{"name", d.name}, {"unit", d.unit}, {"kind", d.kind}};
            if (!d.originalText.empty() || !d.modifiedText.empty()) {
                row["original"] = d.originalText;
                row["modified"] = d.modifiedText;
            } else {
                row["original"] = d.original;
                row["modified"] = d.modified;
                row["relativeChange"] = d.relativeChange;
            }
            out.push_back(std::move(row));
        }
        return out;
    };
    return {{"original", original}, {"modified", modified}, {"parameters", rows(parameters)}, {"settings", rows(settings)}, {"metrics", rows(metrics)}};
}

BellComparison compareRevisions(const BellRevision& a, const BellRevision& b)
{
    BellComparison out;
    out.original = a.id;
    out.modified = b.id;
    auto number = [](std::vector<BellDifference>& list, const std::string& name, const std::string& unit, const char* kind, double x, double y, bool always) {
        if (x == y && !always)
            return;
        BellDifference d;
        d.name = name;
        d.unit = unit;
        d.kind = kind;
        d.original = x;
        d.modified = y;
        d.relativeChange = x != 0.0 ? (y - x) / std::abs(x) : 0.0;
        list.push_back(std::move(d));
    };
    auto words = [](std::vector<BellDifference>& list, const std::string& name, const char* kind, const std::string& x, const std::string& y) {
        if (x == y)
            return;
        BellDifference d;
        d.name = name;
        d.kind = kind;
        d.originalText = x;
        d.modifiedText = y;
        list.push_back(std::move(d));
    };
    // Numeric parameters by path: those both designs have, then those only one has.
    std::map<std::string, BellParameter> pa, pb;
    for (const auto& p : bellParameters(a.system))
        pa[p.path] = p;
    for (const auto& p : bellParameters(b.system))
        pb[p.path] = p;
    for (const auto& [path, p] : pa) {
        const auto other = pb.find(path);
        if (other != pb.end())
            number(out.parameters, path, p.unit, "parameter", p.value, other->second.value, false);
        else
            words(out.parameters, path, "parameter", text(p.value), "(absent)");
    }
    for (const auto& [path, p] : pb)
        if (!pa.count(path))
            words(out.parameters, path, "parameter", "(absent)", text(p.value));
    // What is not a number.
    words(out.parameters, "source.model", "parameter", a.system.source.model, b.system.source.model);
    words(out.parameters, "source.waveform", "parameter", a.system.source.waveform, b.system.source.waveform);
    words(out.parameters, "medium.name", "parameter", a.system.medium.name, b.system.medium.name);
    words(out.parameters, "resonator.mounting", "parameter", a.system.resonator.mounting, b.system.resonator.mounting);
    words(out.parameters, "connection", "parameter", a.system.connection, b.system.connection);
    words(out.parameters, "circuit.kind", "parameter", a.system.circuit.kind, b.system.circuit.kind);
    for (size_t i = 0; i < std::min(a.system.resonator.layers.size(), b.system.resonator.layers.size()); ++i)
        words(out.parameters, "resonator.layers." + std::to_string(i) + ".material", "parameter", a.system.resonator.layers[i].material,
              b.system.resonator.layers[i].material);
    for (size_t i = 0; i < std::min(a.system.transducers.size(), b.system.transducers.size()); ++i)
        words(out.parameters, "transducers." + std::to_string(i) + ".material", "parameter", a.system.transducers[i].material,
              b.system.transducers[i].material);
    // Solver settings.
    words(out.settings, "fidelity", "setting", std::string(toString(a.options.fidelity)), std::string(toString(b.options.fidelity)));
    number(out.settings, "modes", "", "setting", a.options.fidelity == BellFidelity::Modal ? a.options.modes : 1,
           b.options.fidelity == BellFidelity::Modal ? b.options.modes : 1, false);
    words(out.settings, "radiation", "setting", a.options.radiation ? "included" : "left out", b.options.radiation ? "included" : "left out");
    number(out.settings, "pointsAlong", "", "setting", a.options.pointsAlong, b.options.pointsAlong, false);
    number(out.settings, "pointsAcross", "", "setting", a.options.pointsAcross, b.options.pointsAcross, false);
    words(out.settings, "provenance", "setting", a.provenance, b.provenance);
    // Results: always listed, changed or not.
    const BellMetrics &x = a.metrics, &y = b.metrics;
    number(out.metrics, "frequency", "Hz", "metric", x.frequency, y.frequency, true);
    number(out.metrics, "loadPower", "W", "metric", x.loadPower, y.loadPower, true);
    number(out.metrics, "conversionEfficiency", "", "metric", x.conversionEfficiency, y.conversionEfficiency, true);
    number(out.metrics, "voltage", "V", "metric", x.voltage, y.voltage, true);
    number(out.metrics, "tipDisplacement", "m", "metric", x.tipDisplacement, y.tipDisplacement, true);
    number(out.metrics, "maxStrain", "", "metric", x.maxStrain, y.maxStrain, true);
    number(out.metrics, "shortCircuitFrequency", "Hz", "metric", x.shortCircuitHz, y.shortCircuitHz, true);
    number(out.metrics, "openCircuitFrequency", "Hz", "metric", x.openCircuitHz, y.openCircuitHz, true);
    number(out.metrics, "couplingSquared", "", "metric", x.couplingSquared, y.couplingSquared, true);
    number(out.metrics, "mass", "kg", "metric", x.mass, y.mass, true);
    number(out.metrics, "piezoVolume", "m^3", "metric", x.piezoVolume, y.piezoVolume, true);
    return out;
}

}  // namespace resonant::coupling
