#include "coupling/AdaptiveViews.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

namespace {

std::vector<double> numbers(const json& v)
{
    std::vector<double> out;
    if (!v.is_array())
        return out;
    for (const json& x : v)
        out.push_back(x.is_number() ? x.get<double>() : x.is_boolean() ? (x.get<bool>() ? 1.0 : 0.0) : 0.0);
    return out;
}

AdaptiveView view(std::string id, std::string title, std::string xl, std::string xu, std::string yl, std::string yu, bool time, std::string note = {})
{
    AdaptiveView v;
    v.id = std::move(id);
    v.title = std::move(title);
    v.xLabel = std::move(xl);
    v.xUnit = std::move(xu);
    v.yLabel = std::move(yl);
    v.yUnit = std::move(yu);
    v.timeAxis = time;
    v.note = std::move(note);
    return v;
}

void add(AdaptiveView& v, std::string label, std::vector<double> x, std::vector<double> y, std::string style = "line")
{
    if (x.empty() || x.size() != y.size())
        return;
    v.curves.push_back({std::move(label), std::move(x), std::move(y), std::move(style)});
}

// One curve per member of an object of series ("displacement": {"x": [...], "y": [...]}).
void addEach(AdaptiveView& v, const json& object, const std::vector<double>& x, const std::string& prefix = {})
{
    if (!object.is_object())
        return;
    for (const auto& [name, series] : object.items())
        add(v, prefix + name, x, numbers(series));
}

void keep(std::vector<AdaptiveView>& out, AdaptiveView v)
{
    if (!v.curves.empty())
        out.push_back(std::move(v));
}

std::string unitOf(const json& result, const char* key, const char* fallback)
{
    return result.value("units", json::object()).value(key, std::string(fallback));
}

void transientViews(const json& r, std::vector<AdaptiveView>& out)
{
    const json& s = r.at("series");
    const std::vector<double> t = numbers(s.at("time"));
    const std::string xu = unitOf(r, "displacement", "m"), vu = unitOf(r, "velocity", "m/s");
    AdaptiveView d = view("displacement", "Displacement", "time", "s", "displacement", xu, true);
    addEach(d, s.value("displacement", json::object()), t);
    keep(out, d);
    AdaptiveView v = view("velocity", "Velocity", "time", "s", "velocity", vu, true);
    addEach(v, s.value("velocity", json::object()), t);
    keep(out, v);
    AdaptiveView p = view("phase-portrait", "Phase portrait", "displacement", xu, "velocity", vu, false,
                          "the computed trajectory in the (x, x') plane; no attractor or stability boundary is drawn that was not computed");
    const json displacement = s.value("displacement", json::object()), velocity = s.value("velocity", json::object());
    for (const auto& [name, series] : displacement.items())
        if (velocity.contains(name))
            add(p, name, numbers(series), numbers(velocity.at(name)));
    if (r.contains("poincare")) {
        const json section = r.at("poincare");
        const json sectionDisplacement = section.value("displacement", json::object());  // named: items() does not keep a temporary alive
        for (const auto& [name, points] : sectionDisplacement.items())
            add(p, name + " (Poincare section, one point per drive period)", numbers(points), numbers(section.at("velocity").at(name)), "points");
    }
    keep(out, p);
    AdaptiveView e = view("energy", "Energy", "time", "s", "energy", "J", true, "supplied = change of stored + dissipated, to the residual in the metrics");
    add(e, "kinetic", t, numbers(s.value("kinetic", json::array())));
    add(e, "potential", t, numbers(s.value("potential", json::array())));
    add(e, "supplied", t, numbers(s.value("supplied", json::array())));
    add(e, "dissipated", t, numbers(s.value("dissipated", json::array())));
    keep(out, e);
    AdaptiveView x = view("excitation", "Excitation", "time", "s", "force", unitOf(r, "excitation", "N"), true);
    add(x, "excitation", t, numbers(s.value("excitation", json::array())));
    keep(out, x);
}

void sweepViews(const json& r, std::vector<AdaptiveView>& out)
{
    const bool frequency = r.value("kind", std::string()) == "nonlinear-frequency-sweep";
    const char* axis = frequency ? "frequencyHz" : "force";
    const json& c = r.at("curves");
    AdaptiveView a = view("response", frequency ? "Amplitude over frequency" : "Amplitude over force", frequency ? "frequency" : "force",
                          frequency ? "Hz" : unitOf(r, "force", "N"), "amplitude", unitOf(r, "amplitude", "m"), false,
                          "sweeps reach stable responses in the order swept; the branch is dashed where its Floquet multipliers say unstable; markers are the "
                          "bifurcations listed in the result");
    if (c.contains("linear"))
        add(a, "linear prediction", numbers(c.at("linear").at(axis)), numbers(c.at("linear").at("amplitude")), "dashed");
    for (const char* name : {"up", "down"})
        if (c.contains(name))
            add(a, std::string("sweep ") + name, numbers(c.at(name).at(axis)), numbers(c.at(name).at("amplitude")), "points");
    if (c.contains("branch")) {
        // The branch in runs of equal stability: stable runs as lines, unstable ones dashed.
        const std::vector<double> x = numbers(c.at("branch").at(axis)), y = numbers(c.at("branch").at("amplitude")), stable = numbers(c.at("branch").at("stable"));
        size_t start = 0;
        for (size_t i = 1; i <= x.size(); ++i)
            if (i == x.size() || stable[i] != stable[start]) {
                // Each run shares its end point with the next, so that the drawn branch has no gaps.
                const size_t end = std::min(x.size(), i + 1);
                add(a, stable[start] > 0.5 ? "branch (stable)" : "branch (unstable)", {x.begin() + static_cast<long>(start), x.begin() + static_cast<long>(end)},
                    {y.begin() + static_cast<long>(start), y.begin() + static_cast<long>(end)}, stable[start] > 0.5 ? "line" : "dashed");
                start = i;
            }
    }
    for (const json& b : r.value("bifurcations", json::array())) {
        a.markers.push_back(b.value(axis, 0.0));
        a.markerLabels.push_back(b.value("kind", std::string()));
    }
    keep(out, a);
    AdaptiveView p = view("phase", "Phase over " + std::string(frequency ? "frequency" : "force"), frequency ? "frequency" : "force", frequency ? "Hz" : unitOf(r, "force", "N"),
                          "phase lag", "rad", false);
    for (const char* name : {"up", "down"})
        if (c.contains(name))
            add(p, std::string("sweep ") + name, numbers(c.at(name).at(axis)), numbers(c.at(name).at("phase")), "points");
    keep(out, p);
}

}  // namespace

std::vector<AdaptiveView> adaptiveViews(const json& r)
{
    std::vector<AdaptiveView> out;
    if (!r.is_object())
        return out;
    const std::string kind = r.value("kind", std::string());
    try {
        if (kind == "nonlinear-transient") {
            transientViews(r, out);
        } else if (kind == "nonlinear-frequency-sweep" || kind == "nonlinear-amplitude-sweep") {
            sweepViews(r, out);
        } else if (kind == "stability") {
            AdaptiveView v = view("equilibria", "Equilibria", "displacement of the first coordinate", unitOf(r, "displacement", "m"), "stored energy", "J", false,
                                  "stable equilibria as one curve of points, the others as another; the classification is local");
            std::vector<double> xs, ys, xu, yu;
            for (const json& e : r.at("equilibria")) {
                const double x = e.at("displacement")[0].get<double>(), y = e.value("potentialEnergy", 0.0);
                (e.value("stable", false) ? xs : xu).push_back(x);
                (e.value("stable", false) ? ys : yu).push_back(y);
            }
            add(v, "stable", xs, ys, "points");
            add(v, "not stable", xu, yu, "points");
            keep(out, v);
        } else if (kind == "coupled-resonators") {
            const json& s = r.at("series");
            const std::vector<double> t = numbers(s.at("time"));
            AdaptiveView e = view("energy-exchange", "Energy exchange", "time", "s", "energy", "J", true,
                                  "each resonator's energy, the coupling's (counted once), the total stored, the external work and the dissipation");
            addEach(e, s.value("resonatorEnergy", json::object()), t, "resonator ");
            add(e, "coupling", t, numbers(s.at("couplingEnergy")));
            add(e, "total stored", t, numbers(s.at("storedEnergy")));
            add(e, "external work", t, numbers(s.at("externalWork")));
            add(e, "dissipated", t, numbers(s.at("dissipated")));
            keep(out, e);
            AdaptiveView d = view("displacement", "Displacement", "time", "s", "displacement", unitOf(r, "displacement", "m"), true);
            addEach(d, s.value("displacement", json::object()), t);
            keep(out, d);
        } else if (kind == "resonance-tracking") {
            const json& e = r.at("estimates");
            // Valid estimates only: an invalid update carries no number and draws none.
            const std::vector<double> t = numbers(e.at("observedTime")), f = numbers(e.at("frequencyHz")), u = numbers(e.at("uncertaintyHz")), valid = numbers(e.at("valid"));
            std::vector<double> tv, fv, upper, lower, truth;
            const std::vector<double> error = e.contains("errorHz") ? numbers(e.at("errorHz")) : std::vector<double>();
            for (size_t i = 0; i < t.size(); ++i)
                if (valid[i] > 0.5) {
                    tv.push_back(t[i]);
                    fv.push_back(f[i]);
                    upper.push_back(f[i] + 2.0 * u[i]);
                    lower.push_back(f[i] - 2.0 * u[i]);
                    if (!error.empty())
                        truth.push_back(f[i] - error[i]);
                }
            AdaptiveView v = view("frequency", "Tracked frequency (" + r.value("trackedQuantity", std::string()) + ")", "time", "s", "frequency", "Hz", true,
                                  "valid estimates at the centre of their windows, with two standard deviations; invalid updates draw nothing");
            add(v, "estimate", tv, fv, "points");
            add(v, "estimate + 2 sigma", tv, upper, "dashed");
            add(v, "estimate - 2 sigma", tv, lower, "dashed");
            add(v, "truth of the model", tv, truth);
            keep(out, v);
            AdaptiveView q = view("quality", "Signal quality", "time", "s", "confidence (0 to 1); SNR / 100 dB", "1", true);
            add(q, "confidence", t, numbers(e.at("confidence")));
            std::vector<double> snr = numbers(e.at("snrDb"));
            for (double& x : snr)
                x /= 100.0;
            add(q, "SNR / 100 dB", t, snr);
            add(q, "valid", t, valid, "points");
            keep(out, q);
        } else if (kind == "closed-loop") {
            const json& s = r.at("series");
            const std::vector<double> t = numbers(s.at("time"));
            AdaptiveView a = view("tracking", "Setpoint and output", "time", "s", "controlled output", unitOf(r, "output", ""), true,
                                  "the plant's true output, the held sensor reading and the setpoint are different signals");
            add(a, "setpoint", t, numbers(s.at("setpoint")), "dashed");
            add(a, "output (true)", t, numbers(s.at("output")));
            add(a, "measured", t, numbers(s.at("measured")), "points");
            keep(out, a);
            AdaptiveView c = view("control", "Controller output and actuator", "time", "s", "command", unitOf(r, "command", ""), true);
            add(c, "controller output", t, numbers(s.at("command")));
            add(c, "actuator state", t, numbers(s.at("actuator")));
            keep(out, c);
            AdaptiveView e = view("error", "Tracking error and saturation", "time", "s", "error", unitOf(r, "output", ""), true);
            add(e, "error", t, numbers(s.at("error")));
            add(e, "saturated (0 or 1)", t, numbers(s.at("saturated")), "points");
            for (const json& event : r.value("events", json::array())) {
                e.markers.push_back(event.value("time", 0.0));
                e.markerLabels.push_back(event.value("state", std::string()));
            }
            keep(out, e);
        } else if (kind == "adaptive-resonator") {
            const json& s = r.at("series");
            const std::vector<double> t = numbers(s.at("time"));
            AdaptiveView f = view("frequencies", "Excitation, estimate and resonance", "time", "s", "frequency", "Hz", true,
                                  "the environment's frequency, the tracker's estimate of it and the resonance the plant has; markers are the adjustments");
            add(f, "excitation", t, numbers(s.at("excitationHz")), "dashed");
            {
                const std::vector<double> estimate = numbers(s.at("estimateHz")), valid = numbers(s.at("estimateValid"));
                std::vector<double> tv, fv;
                for (size_t i = 0; i < t.size(); ++i)
                    if (valid[i] > 0.5) {
                        tv.push_back(t[i]);
                        fv.push_back(estimate[i]);
                    }
                add(f, "estimate", tv, fv, "points");
            }
            addEach(f, s.value("resonanceHz", json::object()), t, "resonance of ");
            for (const json& event : r.value("events", json::array())) {
                f.markers.push_back(event.value("time", 0.0));
                f.markerLabels.push_back(event.value("improved", false) ? "adjustment (improved)" : "adjustment");
            }
            keep(out, f);
            AdaptiveView a = view("tuning", "Command and actuator", "time", "s", "tuning command", unitOf(r, "command", "N/m"), true);
            add(a, "command", t, numbers(s.at("command")));
            add(a, "actuator state", t, numbers(s.at("actuatorOutput")));
            keep(out, a);
            AdaptiveView p = view("power", "Output power", "time", "s", "power", "W", true, "the mean load power over each stored interval");
            addEach(p, s.value("loadPower", json::object()), t);
            keep(out, p);
            AdaptiveView e = view("energy", "Gross output, control consumption and net energy", "time", "s", "energy", "J", true,
                                  "net = conditioned gross - control, inside the boundary stated in the result");
            add(e, "gross output", t, numbers(s.at("grossEnergy")));
            add(e, "control consumption", t, numbers(s.at("controlEnergy")));
            add(e, "net", t, numbers(s.at("netEnergy")));
            keep(out, e);
        } else if (kind == "adaptive-harvester" || kind == "ars-1") {
            // The reference study has the same shape: its cases (A to D) are operating modes under one environment.
            const bool reference = kind == "ars-1";
            AdaptiveView n = view("net-energy", reference ? "Net energy by case" : "Net energy by mode", "time", "s", "net energy", "J", true,
                                  reference ? "one curve per case (A fixed, B passive nonlinear, C actively tuned, D adaptive array), under the same environment"
                                            : "one curve per operating mode, under the same environment");
            AdaptiveView f = view("resonance", reference ? "Excitation and resonances by case" : "Excitation and resonances by mode", "time", "s", "frequency", "Hz", true);
            bool excitation = false;
            for (const auto& [mode, c] : r.at("cases").items()) {
                const json& s = c.at("series");
                const std::vector<double> t = numbers(s.at("time"));
                add(n, mode, t, numbers(s.at("netEnergy")));
                if (!excitation)
                    add(f, "excitation", t, numbers(s.at("excitationHz")), "dashed");
                excitation = true;
                addEach(f, s.value("resonanceHz", json::object()), t, mode + ": ");
            }
            keep(out, n);
            keep(out, f);
            AdaptiveView b = view("balance", reference ? "Gross, control and net energy by case" : "Gross, control and net energy by mode",
                                  reference ? "case (1 = A ... 4 = D)" : "mode (in the order of the table)", "", "energy", "J", false,
                                  "points over the index in the result's table");
            std::vector<double> index, gross, control, net;
            for (const json& row : r.at("table")) {
                index.push_back(static_cast<double>(index.size() + 1));
                gross.push_back(row.value(reference ? "usefulEnergy" : "grossEnergy", 0.0));
                control.push_back(row.value("controlEnergy", 0.0));
                net.push_back(row.value("netEnergy", 0.0));
            }
            add(b, "gross", index, gross, "points");
            add(b, "control", index, control, "points");
            add(b, "net", index, net, "points");
            keep(out, b);
        } else if (kind == "tunable-bandgap") {
            const json& c = r.at("curves");
            const std::vector<double> k = numbers(c.at("resonatorStiffness"));
            AdaptiveView g = view("gap", "Band gap over the resonator stiffness", "resonator stiffness", "N/m", "frequency", "Hz", false,
                                  "a static parameter variation: each stiffness is a separate steady configuration");
            add(g, "gap, lower edge", k, numbers(c.at("gapLowerHz")));
            add(g, "gap, upper edge", k, numbers(c.at("gapUpperHz")));
            add(g, "local resonance", k, numbers(c.at("localResonanceHz")), "dashed");
            keep(out, g);
            AdaptiveView t = view("transmission", "Transmission of the finite chain at the probe frequency", "resonator stiffness", "N/m", "transmission", "1", false);
            add(t, "transmission", k, numbers(c.at("transmission")), "points");
            keep(out, t);
        } else if (kind == "linear-analysis") {
            AdaptiveView p = view("poles", "Poles of the linearized plant", "real part", "1/s", "imaginary part", "rad/s", false, "local to the operating point");
            std::vector<double> re, im;
            for (const json& pole : r.at("poles")) {
                re.push_back(pole.value("real", 0.0));
                im.push_back(pole.value("imaginary", 0.0));
            }
            add(p, "poles", re, im, "points");
            keep(out, p);
        }
    } catch (const std::exception&) {
        // A result that lacks what a view needs offers the views built so far, and no invented one.
    }
    return out;
}

json toJson(const std::vector<AdaptiveView>& views)
{
    json out = json::array();
    for (const auto& v : views) {
        json curves = json::array();
        for (const auto& c : v.curves)
            curves.push_back({{"label", c.label}, {"x", c.x}, {"y", c.y}, {"style", c.style}});
        out.push_back({{"id", v.id}, {"title", v.title}, {"xLabel", v.xLabel}, {"xUnit", v.xUnit}, {"yLabel", v.yLabel}, {"yUnit", v.yUnit}, {"curves", curves},
                       {"markers", v.markers}, {"markerLabels", v.markerLabels}, {"timeAxis", v.timeAxis}, {"note", v.note}});
    }
    return out;
}

std::pair<double, double> timeRange(const std::vector<AdaptiveView>& views)
{
    bool any = false;
    double lo = 0.0, hi = 0.0;
    for (const auto& v : views)
        if (v.timeAxis)
            for (const auto& c : v.curves)
                if (!c.x.empty()) {
                    lo = any ? std::min(lo, c.x.front()) : c.x.front();
                    hi = any ? std::max(hi, c.x.back()) : c.x.back();
                    any = true;
                }
    return {lo, hi};
}

json valuesAt(const std::vector<AdaptiveView>& views, double time)
{
    json values = json::array();
    for (const auto& v : views) {
        if (!v.timeAxis)
            continue;
        for (const auto& c : v.curves) {
            if (c.x.empty() || time < c.x.front() || time > c.x.back())
                continue;  // no value outside the samples: nothing is extrapolated
            const auto hi = std::lower_bound(c.x.begin(), c.x.end(), time);
            const size_t i = static_cast<size_t>(hi - c.x.begin());
            double value = c.y[std::min(i, c.y.size() - 1)];
            if (i > 0 && i < c.x.size() && c.x[i] > c.x[i - 1] && c.style != "points")
                value = c.y[i - 1] + (c.y[i] - c.y[i - 1]) * (time - c.x[i - 1]) / (c.x[i] - c.x[i - 1]);
            else if (c.style == "points" && i > 0 && (i == c.x.size() || time - c.x[i - 1] < c.x[i] - time))
                value = c.y[i - 1];  // a sampled quantity: the nearest sample, not an interpolation
            values.push_back({{"view", v.id}, {"curve", c.label}, {"value", value}, {"unit", v.yUnit}});
        }
    }
    return {{"time", time}, {"values", values}};
}

}  // namespace resonant::coupling
