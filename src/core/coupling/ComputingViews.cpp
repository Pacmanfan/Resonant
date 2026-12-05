// The views of physical computing results (REQ-CHAT-20261128-149, RES-PHC-037, ADR-000259).
#include "coupling/ComputingViews.h"

#include "acoustics/FieldEvaluator.h"
#include "acoustics/FieldGrid.h"
#include "coupling/ComputingBackends.h"
#include "coupling/VisualizationAdapters.h"
#include "visualization/DatasetJson.h"

#include <cmath>
#include <cstdio>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

std::complex<double> cx(const json& z)
{
    if (z.contains("re"))
        return {z["re"].get<double>(), z["im"].get<double>()};
    return std::polar(z.value("magnitude", 0.0), z.value("phase", 0.0));
}

// A phasor as a waveform over three periods of its frequency.
ViewCurve waveform(const std::string& label, std::complex<double> a, double f, const std::string& style = "line")
{
    ViewCurve c{label, {}, {}, style};
    for (int k = 0; k <= 180; ++k) {
        const double t = 3.0 * k / (180.0 * f);
        c.x.push_back(t);
        c.y.push_back(std::abs(a) * std::cos(2.0 * kPi * f * t + std::arg(a)));
    }
    return c;
}


// The material views of programmed configurations (REQ-CHAT-20261128-170, RES-PHC-075), from their
// programmed chains (format resonant.programmed-configuration): the material state of each cell, its
// constitutive property, and the element parameters - one curve per configuration.
void materialViews(const json& programmedByConfiguration, std::vector<AdaptiveView>& views)
{
    if (!programmedByConfiguration.is_object() || programmedByConfiguration.empty())
        return;
    AdaptiveView state{"material-state", "Material state of each cell", "cell", "#", "shunt capacitance", "nF", {}, {}, {}, false,
                       "the commanded material state of every cell of every programmable element, in the elements' order: a capacitive shunt's "
                       "capacitance (points), an open or short-circuited shunt or a resistive one as a labelled marker; channel voltages are in the "
                       "control-voltage view"};
    AdaptiveView volts{"control-voltage", "Channel voltage on each cell", "cell", "#", "voltage", "V", {}, {}, {}, false,
                       "the channel voltage each cell's setting commands (the cells of a shunted region have none)"};
    AdaptiveView modulus{"constitutive", "Constitutive property of each cell", "cell", "#", "effective modulus Y_eff", "GPa", {}, {}, {}, false,
                         "the real part of each cell's effective modulus computed by the material's mechanism from its state (coupling/FpcmMechanisms)"};
    AdaptiveView loss{"loss-factor", "Loss factor of each cell", "cell", "#", "loss factor", "1", {}, {}, {}, false,
                      "Im(Y_eff) / Re(Y_eff) of each cell: non-zero only with a resistive shunt, at the analysis frequency"};
    AdaptiveView elements{"elements", "Programmed element parameters", "element", "#", "stiffness", "N/m", {}, {}, {}, false,
                          "each programmable element's parameter computed from its cells (axial strips: k = sum Y_eff w t / L + passive), against "
                          "its stated passive part"};
    bool anyVolts = false, anyLoss = false;
    for (const auto& [configuration, p] : programmedByConfiguration.items()) {
        if (!p.is_object() || !p.contains("elements"))
            continue;
        ViewCurve cap{configuration, {}, {}, "points"}, v{configuration, {}, {}, "points"}, y{configuration, {}, {}, "points"},
            l{configuration, {}, {}, "points"}, k{configuration + ": programmed", {}, {}, "points"}, passive{configuration + ": passive part", {}, {}, "points"};
        double index = 0.0, element = 0.0;
        for (const json& e : p["elements"]) {
            element += 1.0;
            k.x.push_back(element);
            k.y.push_back(e["value"][0].get<double>());
            passive.x.push_back(element);
            passive.y.push_back(e.value("passive", 0.0));
            for (const json& c : e.value("chain", json::array())) {
                index += 1.0;
                const json st = c.value("state", json::object());
                if (st.contains("shunt")) {
                    const std::string kind = st["shunt"].value("kind", std::string());
                    if (kind == "capacitance") {
                        cap.x.push_back(index);
                        cap.y.push_back(1e9 * st["shunt"].value("capacitance", 0.0));
                    } else {
                        state.markers.push_back(index);
                        state.markerLabels.push_back(configuration + ": " + kind);
                    }
                }
                const json controls = st.value("controls", json::object());  // named: items() of a temporary would dangle
                for (const auto& [ignored, value] : controls.items()) {
                    v.x.push_back(index);
                    v.y.push_back(value.get<double>());
                    anyVolts = true;
                }
                if (c.contains("strip")) {
                    const json& m = c["strip"]["modulus"];
                    y.x.push_back(index);
                    y.y.push_back(1e-9 * m[0].get<double>());
                    l.x.push_back(index);
                    l.y.push_back(m[0].get<double>() != 0.0 ? m[1].get<double>() / m[0].get<double>() : 0.0);
                    anyLoss = anyLoss || m[1].get<double>() != 0.0;
                }
            }
        }
        state.curves.push_back(cap);
        volts.curves.push_back(v);
        modulus.curves.push_back(y);
        loss.curves.push_back(l);
        elements.curves.push_back(k);
        elements.curves.push_back(passive);
    }
    views.push_back(state);
    if (anyVolts)
        views.push_back(volts);
    views.push_back(modulus);
    if (anyLoss)
        views.push_back(loss);
    views.push_back(elements);
}

void transferViews(const json& t, std::vector<AdaptiveView>& views)
{
    AdaptiveView mag{"transfer", "Transfer function magnitude", "frequency", "Hz", "|H|", t.value("unit", std::string()), {}, {}, {}, false,
                     "H(omega; q, c) from " + t.value("input", std::string()) + " to " + t.value("output", std::string()) + " of configuration " +
                         t.value("configuration", std::string()) + ", computed by its model"};
    AdaptiveView ph{"phase", "Transfer function phase", "frequency", "Hz", "arg H", "rad", {}, {}, {}, false, "the phase of the same transfer"};
    ViewCurve m{t.value("configuration", std::string()), {}, {}, "line"}, p{t.value("configuration", std::string()), {}, {}, "line"};
    const auto f = t.value("frequenciesHz", std::vector<double>()), re = t.value("real", std::vector<double>()), im = t.value("imaginary", std::vector<double>());
    for (size_t k = 0; k < f.size() && k < re.size() && k < im.size(); ++k) {
        m.x.push_back(f[k]);
        m.y.push_back(std::hypot(re[k], im[k]));
        p.x.push_back(f[k]);
        p.y.push_back(std::atan2(im[k], re[k]));
    }
    mag.curves.push_back(m);
    ph.curves.push_back(p);
    views.push_back(mag);
    views.push_back(ph);
}
}  // namespace

std::vector<AdaptiveView> computingViews(const json& r)
{
    std::vector<AdaptiveView> views;
    const std::string format = r.value("format", std::string());
    // The Studio's kinds (REQ-CHAT-20261128-170, RES-PHC-075).
    if (format == "resonant.computing-program") {
        materialViews(json{{r.value("configuration", std::string("configuration")), r}}, views);
        return views;
    }
    if (format == "resonant.transfer-relationship") {
        transferViews(r, views);
        if (r.contains("materialState") && r["materialState"].contains("programmed"))
            materialViews(json{{r.value("configuration", std::string("configuration")), r["materialState"]["programmed"]}}, views);
        return views;
    }
    if (format == "resonant.computing-encoding") {
        const json w = r.value("waveforms", json::object());
        const double fs = w.value("sampleRateHz", 1.0), t0 = w.value("startTime", 0.0);
        AdaptiveView v{"waveforms", r.contains("excitation") ? "Excitation signals" : "Encoded input waveforms", "time", "s", "drive", "", {}, {}, {}, true,
                       r.contains("excitation") ? "the excitation's formula sampled on each of its channels (a drive, not a measurement)"
                                                : "the waveform the encoding makes of the values on each channel, in the channel's quantity and unit"};
        for (const json& c : w.value("channels", json::array())) {
            ViewCurve curve{c.value("channel", std::string()) + (c.value("unit", std::string()).empty() ? "" : " (" + c.value("unit", std::string()) + ")"),
                            {}, {}, "line"};
            const auto samples = c.value("samples", std::vector<double>());
            const size_t stride = std::max<size_t>(1, samples.size() / 4000);
            for (size_t k = 0; k < samples.size(); k += stride) {
                curve.x.push_back(t0 + static_cast<double>(k) / fs);
                curve.y.push_back(samples[k]);
            }
            v.curves.push_back(curve);
        }
        views.push_back(v);
        if (r.value("steady", false) && r.contains("harmonic")) {
            AdaptiveView h{"phasors", "Amplitude and phase on each channel", "channel", "#", "value", "", {}, {}, {}, false,
                           "the steady carrier's complex amplitude on each channel: its magnitude and its phase (rad)"};
            ViewCurve mag{"amplitude", {}, {}, "points"}, ph{"phase (rad)", {}, {}, "points"};
            double k = 0.0;
            for (const json& c : r["harmonic"].value("channels", json::array())) {
                k += 1.0;
                mag.x.push_back(k);
                mag.y.push_back(c["amplitude"].value("magnitude", 0.0));
                ph.x.push_back(k);
                ph.y.push_back(c["amplitude"].value("phase", 0.0));
            }
            h.curves = {mag, ph};
            views.push_back(h);
        }
        return views;
    }
    if (format == "resonant.material-state-round-trip") {
        AdaptiveView v{"round-trip", "Values carried by a material state and decoded", "value", "", "decoded value", "", {}, {}, {}, false,
                       "each value mapped onto the control, quantized, followed by the actual state, read through the constitutive property and "
                       "decoded; the dashed curves are the decoded value plus and minus twice its standard uncertainty"};
        AdaptiveView p{"encoded-property", "The constitutive property each value gives", "value", "", "property", "", {}, {}, {}, false,
                       "the property of the actual state the readout measures, computed by the material's mechanism"};
        ViewCurve ideal{"value itself", {}, {}, "dashed"}, dec{"decoded", {}, {}, "points"}, up{"+2 u", {}, {}, "dashed"}, down{"-2 u", {}, {}, "dashed"},
            prop{"property", {}, {}, "points"};
        for (const json& row : r.value("values", json::array())) {
            const double x = row.value("value", 0.0), u = row.value("uncertainty", 0.0);
            ideal.x.push_back(x);
            ideal.y.push_back(x);
            dec.x.push_back(x);
            dec.y.push_back(row.value("decoded", 0.0));
            up.x.push_back(x);
            up.y.push_back(row.value("decoded", 0.0) + 2.0 * u);
            down.x.push_back(x);
            down.y.push_back(row.value("decoded", 0.0) - 2.0 * u);
            prop.x.push_back(x);
            prop.y.push_back(row.value("property", 0.0));
        }
        v.curves = {ideal, dec, up, down};
        p.curves = {prop};
        views.push_back(v);
        views.push_back(p);
        return views;
    }
    if (format == "resonant.computing-reference") {
        const json ref = r.value("reference", json::object());
        if (ref.contains("bands")) {
            AdaptiveView mag{"reference", "Digital reference: second-order band-pass", "frequency", "Hz", "|H|", "1", {}, {}, {}, false,
                             "H(f) = j f B / (f0^2 - f^2 + j f B) computed digitally from the operation's centre and bandwidth: what the filter "
                             "should do, not what a network does"};
            AdaptiveView ph{"reference-phase", "Digital reference: phase", "frequency", "Hz", "arg H", "rad", {}, {}, {}, false,
                            "the phase of the same reference"};
            for (const json& b : ref["bands"]) {
                ViewCurve m{"f0 = " + b["centerHz"].dump() + " Hz", {}, {}, "line"}, p{m.label, {}, {}, "line"};
                for (const json& s : b["transfer"]) {
                    const std::complex<double> h(s[1].get<double>(), s[2].get<double>());
                    m.x.push_back(s[0].get<double>());
                    m.y.push_back(std::abs(h));
                    p.x.push_back(s[0].get<double>());
                    p.y.push_back(std::arg(h));
                }
                mag.curves.push_back(m);
                ph.curves.push_back(p);
                mag.markers.push_back(b["centerHz"].get<double>());
                mag.markerLabels.push_back("centre");
            }
            views.push_back(mag);
            views.push_back(ph);
        }
        return views;
    }
    if (format == "resonant.computing-decoded") {
        AdaptiveView v{"decoded-values", "Decoded values", "value", "#", "decoded", "", {}, {}, {}, false,
                       "each decoded value with twice its standard uncertainty (dashed), labelled " + r.value("label", std::string())};
        ViewCurve dec{"decoded", {}, {}, "points"}, up{"+2 u", {}, {}, "dashed"}, down{"-2 u", {}, {}, "dashed"};
        const auto values = r.value("values", std::vector<double>()), u = r.value("standardUncertainty", std::vector<double>());
        for (size_t k = 0; k < values.size(); ++k) {
            const double x = static_cast<double>(k + 1), uk = k < u.size() ? u[k] : 0.0;
            dec.x.push_back(x);
            dec.y.push_back(values[k]);
            up.x.push_back(x);
            up.y.push_back(values[k] + 2.0 * uk);
            down.x.push_back(x);
            down.y.push_back(values[k] - 2.0 * uk);
        }
        v.curves = {dec, up, down};
        views.push_back(v);
        return views;
    }
    // A full-wave run (REQ-CHAT-20261128-152): each cavity's pressure from the FDTD solver and from the lumped network.
    if (r.value("format", std::string()) == "resonant.physical-computing-full-wave") {
        for (const json& p : r.value("probes", json::array())) {
            AdaptiveView v{"cavity-" + p.value("node", std::string()), "Cavity " + p.value("node", std::string()) + ": full wave and lumped network",
                           "time", "ms", "pressure", "Pa", {}, {}, {}, true,
                           "the pressure at the cavity's centre in the FDTD run of the network's geometry, and the lumped network driven by the "
                           "blocked pressure of the same source (" + std::string(r["lumped"].value("viscous", false) ? "with" : "without") +
                               " viscous losses, as the solver)"};
            std::vector<double> t;
            for (const json& x : p["times"])
                t.push_back(1e3 * x.get<double>());
            v.curves.push_back({"full wave (FDTD)", t, p["fdtd"].get<std::vector<double>>(), "line"});
            if (p.contains("lumped"))
                v.curves.push_back({"lumped network", t, p["lumped"].get<std::vector<double>>(), "dashed"});
            views.push_back(std::move(v));
        }
        // Each piston's motion (REQ-CHAT-20261130-008): where a material state shows most directly.
        for (const json& q : r.value("pistons", json::array())) {
            if (!q.contains("times"))
                continue;
            const std::string id = q.value("coupling", std::string());
            char suspension[96];
            std::snprintf(suspension, sizeof suspension, "stiffness %.0f N/m, natural frequency %.1f Hz", q.value("stiffness", 0.0),
                          q.value("naturalFrequencyHz", 0.0));
            AdaptiveView v{"piston-" + id, "Piston " + id + ": displacement in the full wave", "time", "ms", "displacement", "um", {}, {}, {}, true,
                           "the piston's displacement along its axis in the FDTD run: a rigid disk on its suspension (" + std::string(suspension) +
                               ", as its material state sets it)"};
            std::vector<double> t, x;
            for (const json& s : q["times"])
                t.push_back(1e3 * s.get<double>());
            for (const json& s : q["displacement"])
                x.push_back(1e6 * s.get<double>());
            v.curves.push_back({"full wave (FDTD)", t, x, "line"});
            views.push_back(std::move(v));
        }
        return views;
    }
    // A benchmark (REQ-CHAT-20261128-152): each repeat's decoded value through the readout, against the digital reference.
    if (r.value("format", std::string()) == "resonant.computing-benchmark") {
        for (const json& row : r.value("results", json::array())) {
            const json noise = row.value("noise", json::object());
            if (!noise.value("computed", false) || !noise.contains("values"))
                continue;
            const std::string id = row.value("operation", std::string()) + "-" + row.value("configuration", std::string());
            AdaptiveView v{"repeats-" + id, "Measured repeats of " + row.value("operation", std::string()) + " in " + row.value("configuration", std::string()),
                           "repeat", "#", "decoded value", "", {}, {}, {}, false,
                           "each repeat's output measured through the readout's sensor model (independent noise) and decoded, the digital "
                           "reference, and the mean with twice its repeatability"};
            std::vector<double> x, y = noise["values"].get<std::vector<double>>();
            for (size_t k = 0; k < y.size(); ++k)
                x.push_back(static_cast<double>(k + 1));
            const double ref = noise.value("reference", 0.0), mean = noise.value("mean", 0.0), sigma = noise.value("repeatability", 0.0);
            v.curves.push_back({"decoded (measured)", x, y, "points"});
            if (!x.empty()) {
                const std::vector<double> ends = {x.front(), x.back()};
                v.curves.push_back({"digital reference", ends, {ref, ref}, "line"});
                v.curves.push_back({"mean + 2 sigma", ends, {mean + 2.0 * sigma, mean + 2.0 * sigma}, "dashed"});
                v.curves.push_back({"mean - 2 sigma", ends, {mean - 2.0 * sigma, mean - 2.0 * sigma}, "dashed"});
            }
            views.push_back(std::move(v));
        }
        return views;
    }
    // A comparison of configurations (its "operation" is the operation's id): each configuration's headline and its
    // precision metric against the tolerance (REQ-CHAT-20261128-172).
    if (r.contains("configurations") && r["configurations"].is_array() && r.contains("operation") && r["operation"].is_string()) {
        AdaptiveView h{"configurations", "One operation on each configuration", "configuration", "#", "headline", "", {}, {}, {}, false,
                       "each configuration's headline result of " + r.value("operation", std::string()) + " (for a filter, its peak frequency in Hz), "
                       "each from a complete run; a configuration that did not run is left out and its reason is in the result"};
        AdaptiveView m{"precision", "The precision metric against the tolerance", "configuration", "#", "metric", "", {}, {}, {}, false,
                       "each configuration's precision metric (points) against the operation's tolerance (dashed): below it, the configuration "
                       "realizes the operation"};
        ViewCurve headline{"headline", {}, {}, "points"}, metric{"metric", {}, {}, "points"}, tolerance{"tolerance", {}, {}, "dashed"};
        double k = 0.0;
        for (const json& row : r["configurations"]) {
            k += 1.0;
            if (!row.value("ran", false))
                continue;
            headline.x.push_back(k);
            headline.y.push_back(row.value("headline", 0.0));
            h.markers.push_back(k);
            h.markerLabels.push_back(row.value("configuration", std::string()));
            const json mt = row.value("metric", json::object());
            if (mt.contains("value") && mt.contains("tolerance")) {
                metric.x.push_back(k);
                metric.y.push_back(mt["value"].get<double>());
                tolerance.x.push_back(k);
                tolerance.y.push_back(mt["tolerance"].get<double>());
            }
        }
        h.curves = {headline};
        views.push_back(h);
        if (!metric.x.empty()) {
            m.curves = {metric, tolerance};
            m.markers = h.markers;
            m.markerLabels = h.markerLabels;
            views.push_back(m);
        }
        if (r.contains("materialStates") && r["materialStates"].is_object())
            materialViews(r["materialStates"], views);
        return views;
    }
    const std::string kind = r.contains("operation") && r["operation"].is_object() ? r["operation"].value("kind", std::string()) : std::string();
    if (kind == "weighted-combination" || kind == "interference-combination" || kind == "cancellation") {
        const double f = r["operation"]["parameters"].contains("frequency") ? r["operation"]["parameters"]["frequency"].value("value", 0.0) : 0.0;
        const double freq = f > 0.0 ? f : 1.0;
        const std::string unit = r["physical"].value("outputUnit", std::string());
        AdaptiveView out{"output", "The combined output and the parts", "time", "s", "output", unit, {}, {}, {}, true,
                         "the field each input makes alone at the output (dashed) and the field of all together (solid): the physics superposes them"};
        // The parts: realized weight x value on the first input's scale, back in the output's unit.
        const std::complex<double> y = cx(r["physical"]["output"]), decoded = cx(r["physical"]["decoded"]);
        const std::complex<double> unit1 = std::abs(decoded) > 0.0 ? y / decoded : std::complex<double>(1.0, 0.0);
        const json inputs = r.value("inputs", json::object());
        for (size_t i = 0; i < r["weights"].size(); ++i) {
            const std::string id = r["weights"][i]["input"];
            const double v = inputs.contains(id) && !inputs[id].empty() ? inputs[id][0].get<double>() : 0.0;
            out.curves.push_back(waveform("input " + id + " alone", unit1 * cx(r["weights"][i]["realized"]) * v, freq, "dashed"));
        }
        out.curves.push_back(waveform("all inputs together", y, freq));
        views.push_back(out);
        AdaptiveView dec{"decoded", "Decoded against the digital reference", "time", "s", "value", "1", {}, {}, {}, true,
                         "the output decoded on the first input's scale, and sum w_i v_i computed digitally"};
        dec.curves.push_back(waveform("decoded (physical)", decoded, freq));
        dec.curves.push_back(waveform("digital reference", cx(r["reference"]["value"]), freq, "dashed"));
        views.push_back(dec);
        AdaptiveView w{"weights", "Requested and realized weights", "input", "#", "weight", "1", {}, {}, {}, false,
                       "what the task asks for and what the configuration's physics gives"};
        ViewCurve req{"requested", {}, {}, "points"}, got{"realized", {}, {}, "points"};
        for (size_t i = 0; i < r["weights"].size(); ++i) {
            req.x.push_back(static_cast<double>(i + 1));
            req.y.push_back(cx(r["weights"][i]["requested"]).real());
            got.x.push_back(static_cast<double>(i + 1));
            got.y.push_back(cx(r["weights"][i]["realized"]).real());
        }
        w.curves = {req, got};
        views.push_back(w);
        AdaptiveView err{"error", "The error of the physical result", "quantity", "#", "error", "1", {}, {}, {}, false,
                         "1: absolute error, 2: amplitude error, 3: phase error (rad)"};
        const json& c = r["comparison"];
        err.curves.push_back({"error", {1.0, 2.0, 3.0}, {c.value("absoluteError", 0.0), c.value("amplitudeError", 0.0), c.value("phaseError", 0.0)}, "points"});
        views.push_back(err);
    }
    if (kind == "frequency-selective-filter" || kind == "band-separation" || kind == "feature-extraction") {
        const json outputs = r["physical"].value("outputs", json::array());
        AdaptiveView mag{"transfer", "Transfer function magnitude", "frequency", "Hz", "|H|", "", {}, {}, {}, false,
                         "the realized transfer computed by the backend's solver, sample by sample"};
        AdaptiveView ph{"phase", "Transfer function phase", "frequency", "Hz", "arg H", "rad", {}, {}, {}, false, "the realized transfer's phase"};
        for (const auto& o : outputs) {
            ViewCurve m{o.value("channel", std::string()), {}, {}, "line"}, p{o.value("channel", std::string()), {}, {}, "line"};
            for (const auto& s : o.value("transfer", json::array())) {
                const std::complex<double> h(s[1].get<double>(), s[2].get<double>());
                m.x.push_back(s[0].get<double>());
                m.y.push_back(std::abs(h));
                p.x.push_back(s[0].get<double>());
                p.y.push_back(std::arg(h));
            }
            mag.curves.push_back(m);
            ph.curves.push_back(p);
            for (const auto& pk : o.value("peaks", json::array())) {
                mag.markers.push_back(pk["frequencyHz"].get<double>());
                mag.markerLabels.push_back("peak");
            }
            if (o.contains("peakHz")) {
                mag.markers.push_back(o["peakHz"].get<double>());
                mag.markerLabels.push_back("peak " + o.value("channel", std::string()));
            }
        }
        if (kind == "frequency-selective-filter" && r.contains("reference") && !mag.curves.empty() && !outputs.empty()) {
            // The second-order reference scaled to the physical peak.
            const double f0 = r["reference"].value("centerHz", 0.0), b = r["reference"].value("bandwidthHz", 0.0), peak = outputs[0].value("peakGain", 1.0);
            ViewCurve ref{"second-order reference", {}, {}, "dashed"};
            for (double fx : mag.curves[0].x) {
                const std::complex<double> jfb(0.0, fx * b);
                ref.x.push_back(fx);
                ref.y.push_back(peak * std::abs(jfb / (std::complex<double>(f0 * f0 - fx * fx, 0.0) + jfb)));
            }
            mag.curves.push_back(ref);
            // The error across the band (REQ-CHAT-20261128-170): the normalized realized magnitude less the reference's.
            AdaptiveView err{"error", "The filter's error against its reference", "frequency", "Hz", "|H| / peak - |H_ref|", "1", {}, {}, {}, false,
                             "the realized magnitude normalized to its peak, less the second-order band-pass of the requested centre and bandwidth, "
                             "at each frequency the backend computed"};
            ViewCurve e{"error", {}, {}, "line"};
            for (size_t k = 0; k < mag.curves[0].x.size() && k < ref.y.size(); ++k) {
                e.x.push_back(mag.curves[0].x[k]);
                e.y.push_back(peak > 0.0 ? (mag.curves[0].y[k] - ref.y[k]) / peak : 0.0);
            }
            err.curves.push_back(e);
            err.markers = {f0 - 0.5 * b, f0, f0 + 0.5 * b};
            err.markerLabels = {"lower edge", "centre", "upper edge"};
            views.push_back(mag);
            views.push_back(ph);
            views.push_back(err);
            // The signal test (REQ-CHAT-20261128-172): test tones sent through the network in time, each read from the
            // output record past the settling, against the phasor prediction and the digital band-pass reference.
            if (r.contains("signalTest") && !r["signalTest"].value("outputs", json::array()).empty()) {
                const json& st = r["signalTest"];
                const json& first = st["outputs"][0];
                AdaptiveView tones{"tones", "Test tones measured at the output", "frequency", "Hz", "tone amplitude (per unit input)", "",
                                   {}, {}, {}, false,
                                   "tones of amplitude 1 at the input integrated through the network in time and read from the output record (" +
                                       first.value("channel", std::string()) + ") past the settling, the phasor prediction of the same model, "
                                       "and the second-order band-pass of the requested centre and bandwidth scaled to the peak (the digital reference)"};
                ViewCurve measured{"measured in time (network)", {}, {}, "points"}, predicted{"phasor prediction", {}, {}, "points"},
                    digital{"digital band-pass reference", {}, {}, "points"};
                for (const json& t : first.value("tones", json::array())) {
                    const double fx = t.value("toneHz", 0.0);
                    measured.x.push_back(fx);
                    measured.y.push_back(std::abs(cx(t["measured"])));
                    predicted.x.push_back(fx);
                    predicted.y.push_back(std::abs(cx(t["harmonicPrediction"])));
                    const std::complex<double> jfb(0.0, fx * b);
                    digital.x.push_back(fx);
                    digital.y.push_back(peak * std::abs(jfb / (std::complex<double>(f0 * f0 - fx * fx, 0.0) + jfb)));
                }
                tones.curves = {measured, predicted, digital};
                views.push_back(tones);
            }
        } else {
            views.push_back(mag);
            views.push_back(ph);
        }
    }
    if (kind == "convolution") {
        const double fs = r["physical"].value("sampleRateHz", 1.0);
        AdaptiveView v{"convolution", "The network's response and the digital convolution", "time", "s", "output", "", {}, {}, {}, true,
                       "the response computed in time by the network, and the input convolved digitally with the network's impulse response"};
        ViewCurve a{"network (physical)", {}, {}, "line"}, b{"digital convolution", {}, {}, "dashed"};
        const auto& phys = r["physical"]["output"];
        const auto& ref = r["reference"]["output"];
        for (size_t k = 0; k < phys.size(); k += std::max<size_t>(1, phys.size() / 2000)) {
            a.x.push_back(static_cast<double>(k) / fs);
            a.y.push_back(phys[k].get<double>());
            b.x.push_back(static_cast<double>(k) / fs);
            b.y.push_back(k < ref.size() ? ref[k].get<double>() : 0.0);
        }
        v.curves = {a, b};
        views.push_back(v);
    }
    if (kind == "threshold" || kind == "hysteretic-memory") {
        AdaptiveView v{"states", "Pulses and the states they leave", "pulse", "#", "state", "", {}, {}, {}, false,
                       "the state the network settles in after each pulse, and the digital reference's"};
        ViewCurve a{"network (physical)", {}, {}, "points"}, b{"digital reference", {}, {}, "points"}, p{"pulse amplitude (scaled)", {}, {}, "dashed"};
        double largest = 0.0;
        for (const auto& t : r["physical"]["trials"])
            largest = std::max(largest, std::abs(t["pulse"].get<double>()));
        size_t k = 0;
        for (const auto& t : r["physical"]["trials"]) {
            a.x.push_back(static_cast<double>(k + 1));
            a.y.push_back(t["state"].get<double>());
            b.x.push_back(static_cast<double>(k + 1));
            b.y.push_back(t["reference"].get<double>());
            p.x.push_back(static_cast<double>(k + 1));
            p.y.push_back(largest > 0.0 ? t["pulse"].get<double>() / largest : 0.0);
            ++k;
        }
        v.curves = {a, b, p};
        views.push_back(v);
    }
    if (r.contains("envelope")) {
        AdaptiveView v{"transition", "The response through a configuration change", "time", "s", "amplitude", r["steady"].value("unit", std::string()), {}, {}, {}, true,
                       "the per-period amplitude of the integrated motion; the markers are the change and the settling"};
        v.curves.push_back({"amplitude", r["envelope"]["time"].get<std::vector<double>>(), r["envelope"]["amplitude"].get<std::vector<double>>(), "line"});
        const double target = r["steady"]["after"].value("predicted", 0.0);
        v.curves.push_back({"target (phasor solution)", {r["envelope"]["time"].front().get<double>(), r["envelope"]["time"].back().get<double>()}, {target, target}, "dashed"});
        v.markers = {r["timeline"]["changeStarts"].get<double>(), r["timeline"]["changeEnds"].get<double>()};
        v.markerLabels = {"change starts", "change ends"};
        if (!r["timeline"]["settled"].is_null()) {
            v.markers.push_back(r["timeline"]["settled"].get<double>());
            v.markerLabels.push_back("settled");
        }
        views.push_back(v);
    }
    if (r.contains("loop")) {
        AdaptiveView v{"loop", "The quasi-static loop", "force", "N", "displacement", "m", {}, {}, {}, false,
                       "a slow force ramp up, down and back: the hysteresis of the bistable element"};
        v.curves.push_back({"displacement", r["loop"]["force"].get<std::vector<double>>(), r["loop"]["displacement"].get<std::vector<double>>(), "line"});
        v.markers = {r["loop"].value("switchUp", 0.0), r["loop"].value("switchDown", 0.0)};
        v.markerLabels = {"switch up", "switch down"};
        views.push_back(v);
    }
    // A programmed configuration's material state (an operation on a programmed device, or a
    // request run on the network its materials resolve).
    if (r.contains("materialState") && r["materialState"].is_object() && r["materialState"].contains("programmed"))
        materialViews(json{{r["materialState"].value("configuration", std::string("configuration")), r["materialState"]["programmed"]}}, views);
    else if (r.contains("materialStates") && r["materialStates"].is_object())
        materialViews(r["materialStates"], views);
    return views;
}

json computingPipeline(const json& r, const std::vector<AdaptiveView>& views)
{
    auto have = [&](const char* id) {
        for (const auto& v : views)
            if (v.id == id)
                return true;
        return false;
    };
    auto ids = [&](std::initializer_list<const char*> list) {
        json a = json::array();
        for (const char* id : list)
            if (have(id))
                a.push_back(id);
        return a;
    };
    json stages = json::array();
    stages.push_back({{"stage", "input"}, {"meaning", "the information encoded on the input channels"}, {"data", r.value("inputs", json::object())},
                      {"views", ids({"waveforms", "phasors"})}});
    // A programmed configuration: its control, material state and constitutive response come before the network (RES-PHC-075).
    if (have("material-state") || have("constitutive")) {
        stages.push_back({{"stage", "control"}, {"meaning", "the electrical control of each cell: the shunt across its electrodes or its channel voltage"},
                          {"views", ids({"material-state", "control-voltage"})}});
        stages.push_back({{"stage", "material"}, {"meaning", "the material state each control leaves in each cell"}, {"views", ids({"material-state"})}});
        stages.push_back({{"stage", "constitutive"}, {"meaning", "the constitutive response of each cell and the element parameters it gives"},
                          {"views", ids({"constitutive", "loss-factor", "elements"})}});
    }
    stages.push_back({{"stage", "field"}, {"meaning", "the physical wave field the backend computed (interferenceField for a free field)"}, {"views", ids({"output"})}});
    stages.push_back({{"stage", "network"}, {"meaning", "the network's state: its transfer, its states, its change of configuration"},
                      {"views", ids({"transfer", "phase", "states", "transition", "loop", "configurations"})}});
    stages.push_back({{"stage", "measured"}, {"meaning", "the output channel as read"}, {"views", ids({"output", "convolution", "tones"})}});
    stages.push_back({{"stage", "decoded"}, {"meaning", "the result decoded from the output"}, {"views", ids({"decoded", "states", "decoded-values", "round-trip"})}});
    stages.push_back({{"stage", "reference"}, {"meaning", "the digital reference of the operation"},
                      {"views", ids({"decoded", "transfer", "convolution", "states", "reference", "reference-phase"})}});
    stages.push_back({{"stage", "error"}, {"meaning", "the difference between them"}, {"views", ids({"error", "weights", "precision"})}, {"comparison", r.value("comparison", json::object())}});
    return stages;
}

Result<json> interferenceField(const computing::PhysicalComputingDesign& design, std::string_view configuration, double f,
                               const std::map<std::string, std::complex<double>>& inputs, const FieldPlane& plane)
{
    using R = Result<json>;
    auto model = buildComputingModel(design, configuration);
    if (!model)
        return R::failure(model.message());
    const ComputingModel& m = model.value();
    if (m.backend != "acoustic.free-field" && m.backend != "acoustic.fdtd")
        return R::failure("a wave field is computed for free-field devices; " + m.backend + " has no field in space");
    std::vector<acoustics::PointSource> sources = m.sources;
    const double w = 2.0 * kPi * f;
    Vec3 lo = sources.front().position, hi = lo;
    for (size_t i = 0; i < sources.size(); ++i) {
        const auto it = inputs.find(m.inputs[i]);
        const std::complex<double> q = it == inputs.end() ? std::complex<double>() : it->second;
        sources[i].frequencyHz = f;
        // The strength (Pa at 1 m) of a monopole of volume velocity Q: j w rho Q / (4 pi).
        sources[i].amplitude = std::complex<double>(0.0, w * m.medium.density / (4.0 * kPi)) * q;
        sources[i].amplitudePa = std::abs(sources[i].amplitude);
        sources[i].phaseRad = std::arg(sources[i].amplitude);
        lo = lo.cwiseMin(sources[i].position);
        hi = hi.cwiseMax(sources[i].position);
    }
    for (const auto& p : m.points) {
        lo = lo.cwiseMin(p.position);
        hi = hi.cwiseMax(p.position);
    }
    lo -= Vec3::Constant(plane.margin);
    hi += Vec3::Constant(plane.margin);
    acoustics::GridFrame frame;
    frame.origin = Vec3(lo.x(), lo.y(), 0.5 * (lo.z() + hi.z()));
    frame.axisU = Vec3(hi.x() - lo.x(), 0.0, 0.0);
    frame.axisV = Vec3(0.0, hi.y() - lo.y(), 0.0);
    frame.nu = plane.samplesU;
    frame.nv = plane.samplesV;
    acoustics::PropagationOptions po;
    po.includeAttenuation = false;
    const acoustics::FieldEvaluator evaluator(sources, f, m.medium, std::make_shared<const acoustics::FreeFieldModel>(po));
    ResultMetadata meta;
    meta.solverId = evaluator.solverId();
    meta.solverVersion = evaluator.solverVersion();
    meta.assumptions = evaluator.assumptions();
    auto field = acoustics::computeField("physical computing field", evaluator, frame, meta);
    auto dataset = acousticFieldDataset(field);
    if (!dataset)
        return R::failure(dataset.message());
    json src = json::array(), pts = json::array();
    for (size_t i = 0; i < sources.size(); ++i)
        src.push_back({{"input", m.inputs[i]}, {"position", {sources[i].position.x(), sources[i].position.y(), sources[i].position.z()}}});
    for (size_t i = 0; i < m.points.size(); ++i)
        pts.push_back({{"output", m.outputs[i]}, {"position", {m.points[i].position.x(), m.points[i].position.y(), m.points[i].position.z()}}});
    return json{{"frequencyHz", f},
                {"dataset", visualization::toJson(dataset.value())},
                {"sources", src},
                {"points", pts},
                {"record", computing::toJson(m.record)},
                {"note", "the complex pressure of all sources together on a plane, computed by the free-field evaluator: the pattern is the solver's, not drawn"}};
}

}  // namespace resonant::coupling
