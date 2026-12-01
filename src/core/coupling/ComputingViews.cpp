// The views of physical computing results (REQ-CHAT-20261128-149, RES-PHC-037, ADR-000259).
#include "coupling/ComputingViews.h"

#include "acoustics/FieldEvaluator.h"
#include "acoustics/FieldGrid.h"
#include "coupling/ComputingBackends.h"
#include "coupling/VisualizationAdapters.h"
#include "visualization/DatasetJson.h"

#include <cmath>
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

}  // namespace

std::vector<AdaptiveView> computingViews(const json& r)
{
    std::vector<AdaptiveView> views;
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
    const std::string kind = r.contains("operation") ? r["operation"].value("kind", std::string()) : std::string();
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
        }
        views.push_back(mag);
        views.push_back(ph);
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
    stages.push_back({{"stage", "input"}, {"meaning", "the information encoded on the input channels"}, {"data", r.value("inputs", json::object())}});
    stages.push_back({{"stage", "field"}, {"meaning", "the physical wave field the backend computed (interferenceField for a free field)"}, {"views", ids({"output"})}});
    stages.push_back({{"stage", "network"}, {"meaning", "the network's state: its transfer, its states, its change of configuration"},
                      {"views", ids({"transfer", "phase", "states", "transition", "loop"})}});
    stages.push_back({{"stage", "measured"}, {"meaning", "the output channel as read"}, {"views", ids({"output", "convolution"})}});
    stages.push_back({{"stage", "decoded"}, {"meaning", "the result decoded from the output"}, {"views", ids({"decoded", "states"})}});
    stages.push_back({{"stage", "reference"}, {"meaning", "the digital reference of the operation"}, {"views", ids({"decoded", "transfer", "convolution", "states"})}});
    stages.push_back({{"stage", "error"}, {"meaning", "the difference between them"}, {"views", ids({"error", "weights"})}, {"comparison", r.value("comparison", json::object())}});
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
