// RAPN-1, the reference study of physical computing (REQ-CHAT-20261128-150, RES-PHC-040..042),
// and PAPN-1, the programmable acoustic processing network (REQ-CHAT-20261128-171, RES-PHC-094..097).
#include "coupling/ComputingReferenceStudy.h"

#include "computing/ComputingDesign.h"
#include "computing/Encoding.h"
#include "computing/Readout.h"
#include "computing/References.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingBenchmark.h"
#include "coupling/ComputingOperations.h"
#include "coupling/ComputingRequests.h"
#include "dsp/SpectralEstimation.h"
#include "manipulators/Helmholtz.h"

#include <cctype>
#include <cmath>
#include <complex>
#include <functional>
#include <algorithm>
#include <numbers>
#include <set>

namespace resonant::coupling {

using nlohmann::json;

namespace {

double num(const json& p, const char* name)
{
    if (!p.contains(name))
        return 0.0;
    const json& v = p[name];
    return v.is_object() ? v.value("value", 0.0) : (v.is_number() ? v.get<double>() : 0.0);
}

std::optional<double> metricOf(const json& comparison, const std::string& id)
{
    std::string key;
    bool up = false;
    for (char ch : id) {
        if (ch == '-') {
            up = true;
            continue;
        }
        key.push_back(up ? static_cast<char>(std::toupper(static_cast<unsigned char>(ch))) : ch);
        up = false;
    }
    std::function<std::optional<double>(const json&)> find = [&](const json& j) -> std::optional<double> {
        if (!j.is_object())
            return std::nullopt;
        if (j.contains(key) && j[key].is_number())
            return j[key].get<double>();
        for (const auto& [k, v] : j.items())
            if (auto r = find(v))
                return r;
        return std::nullopt;
    };
    return find(comparison);
}

}  // namespace

Result<json> runRapnStudy(const computing::PhysicalComputingDesign& source, JobContext* job)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& d = normalized.value();
    if (d.devices.size() != 1 || d.devices[0].backend != "acoustic.helmholtz-network")
        return R::failure("RAPN-1 is one Helmholtz-resonator network: the design has " + std::to_string(d.devices.size()) + " device(s)");
    const auto& dev = d.devices[0];
    std::vector<std::string> configs;
    for (const auto& c : d.configurations)
        configs.push_back(c.identity.id);
    if (configs.size() < 2)
        return R::failure("RAPN-1 compares at least two configurations");
    // The operations' inputs.
    std::map<std::string, std::vector<double>> inputs = {{"a", {0.5}}, {"b", {0.5}}};
    json table = json::array();
    std::map<std::string, std::map<std::string, json>> runs;
    for (const auto& op : d.task.operations)
        for (const auto& cfg : configs) {
            OperationRequest q;
            q.operation = op.id;
            q.configuration = cfg;
            q.inputs = inputs;
            q.sampleRateHz = 16000.0;  // the linear interpolation of the sampled tones stays below 0.1 % up to 500 Hz
            q.outputChannel = op.kind == "feature-extraction" ? "" : "p2";
            q.timeDomain = op.kind == "frequency-selective-filter";
            auto r = runComputingOperation(d, q, job);
            if (!r) {
                table.push_back({{"operation", op.id}, {"configuration", cfg}, {"ran", false}, {"reason", r.message()}});
                continue;
            }
            const json& run = r.value();
            runs[op.id][cfg] = run;
            const auto value = metricOf(run.value("comparison", json::object()), op.precision.metric);
            json row = {{"operation", op.id}, {"kind", op.kind}, {"configuration", cfg}, {"ran", true}, {"key", run["configuration"]["key"]},
                        {"headline", run.value("headline", 0.0)}};
            if (value && op.precision.tolerance > 0.0) {
                row["metric"] = {{"id", op.precision.metric}, {"value", *value}, {"tolerance", op.precision.tolerance}};
                row["realizes"] = std::abs(*value) <= op.precision.tolerance;
            }
            if (run.contains("suppressionDb"))
                row["suppressionDb"] = run["suppressionDb"];
            if (op.kind == "frequency-selective-filter") {
                row["peakHz"] = run["physical"]["outputs"][0]["peakHz"];
                row["bandwidthHz"] = run["physical"]["outputs"][0]["bandwidthHz"];
            }
            if (op.kind == "feature-extraction") {
                json peaks = json::array();
                for (const auto& o : run["physical"]["outputs"])
                    peaks.push_back({{"channel", o["channel"]}, {"peaks", o["peaks"].size()}});
                row["peaks"] = peaks;
            }
            table.push_back(row);
        }
    // What changing the configuration changes, relative to the first one.
    json effect = json::array();
    const std::string base = configs.front();
    for (const auto& [op, byConfig] : runs)
        for (const auto& [cfg, run] : byConfig) {
            if (cfg == base || !byConfig.count(base))
                continue;
            const double h0 = byConfig.at(base).value("headline", 0.0), h1 = run.value("headline", 0.0);
            effect.push_back({{"operation", op}, {"from", base}, {"to", cfg}, {"headline", {h0, h1}}, {"change", h1 - h0},
                              {"relativeChange", h0 != 0.0 ? (h1 - h0) / h0 : 0.0}});
        }
    // Checks: the lumped resonance of each open resonator alone against the plane-wave stepped duct.
    json checks = json::array();
    for (const auto& n : dev.network.nodes) {
        if (n.kind != "helmholtz-resonator" || n.parameters.value("opening", std::string("outside")) != "outside")
            continue;
        manipulators::HelmholtzSpec s;
        s.cavityRadius = num(n.parameters, "cavityRadius");
        s.cavityLength = num(n.parameters, "cavityLength");
        s.neckRadius = num(n.parameters, "neckRadius");
        s.neckLength = num(n.parameters, "neckLength");
        s.flanged = n.parameters.value("flanged", true);
        s.density = 1.204;
        s.soundSpeed = 343.2;
        s.innerCorrection = false;  // the plane-wave model has no inner end correction: compare like with like
        auto lumped = manipulators::analyzeHelmholtz(s);
        auto duct = manipulators::steppedDuctResonance(s);
        if (lumped && duct)
            checks.push_back({{"check", "open resonator alone: lumped against plane-wave stepped duct"},
                              {"resonator", n.id},
                              {"lumpedHz", lumped.value().frequencyHz},
                              {"planeWaveHz", duct.value().frequencyHz},
                              {"relativeDifference", (lumped.value().frequencyHz - duct.value().frequencyHz) / duct.value().frequencyHz},
                              {"note", "two independent models of one resonator (without the inner end correction, which the plane-wave model lacks)"}});
    }
    for (const auto& [op, byConfig] : runs)
        for (const auto& [cfg, run] : byConfig) {
            if (run.contains("signalTest"))
                checks.push_back({{"check", "time integration against the phasor solution"}, {"operation", op}, {"configuration", cfg},
                                  {"value", run["signalTest"]["transientAgainstHarmonic"]}});
            if (run.contains("energy") && run["energy"].contains("balanceResidual"))
                checks.push_back({{"check", "power balance: supplied against radiated and viscous dissipation"}, {"operation", op}, {"configuration", cfg},
                                  {"value", run["energy"]["balanceResidual"]}});
        }
    // The best cancellation frequency of each configuration: where the realized weight of input 4
    // against input 1 at cavity 2 is closest to -1 (|1 + H24 / H21| smallest), found on the transfer
    // between 100 Hz and 1 kHz; the cancellation run again there on a design whose operating
    // frequency is that one (stated: the operating point is chosen from the model).
    json cancellation = json::array();
    const computing::ComputationalOperation* cancelOp = nullptr;
    for (const auto& op : d.task.operations)
        if (op.kind == "cancellation")
            cancelOp = &op;
    if (cancelOp)
        for (const auto& cfg : configs) {
            auto model = buildComputingModel(d, cfg);
            if (!model)
                continue;
            const auto& m = model.value();
            const auto in1 = std::find(m.inputs.begin(), m.inputs.end(), "m1"), in4 = std::find(m.inputs.begin(), m.inputs.end(), "m4");
            const auto out2 = std::find(m.outputs.begin(), m.outputs.end(), "p2");
            if (in1 == m.inputs.end() || in4 == m.inputs.end() || out2 == m.outputs.end())
                continue;
            std::vector<double> f;
            for (double x = 100.0; x <= 1000.0; x += 0.5)
                f.push_back(x);
            auto t = computingTransfer(m, f, job);
            if (!t)
                continue;
            const long o = out2 - m.outputs.begin(), a = in1 - m.inputs.begin(), b = in4 - m.inputs.begin();
            double best = 1e300, bestF = 0.0;
            for (size_t k = 0; k < f.size(); ++k) {
                const double v = std::abs(1.0 + t.value().H[k](o, b) / t.value().H[k](o, a));
                if (v < best) {
                    best = v;
                    bestF = f[k];
                }
            }
            computing::PhysicalComputingDesign tuned = d;
            for (auto& op : tuned.task.operations)
                if (op.id == cancelOp->id)
                    op.parameters["frequency"] = {{"value", bestF}, {"unit", "Hz"}};
            for (auto& e : tuned.encodings)
                if (e.parameters.contains("carrierFrequency"))
                    e.parameters["carrierFrequency"] = {{"value", bestF}, {"unit", "Hz"}};
            OperationRequest q;
            q.operation = cancelOp->id;
            q.configuration = cfg;
            q.inputs = inputs;
            q.outputChannel = "p2";
            q.timeDomain = false;
            auto r = runComputingOperation(tuned, q, job);
            const double designDb = runs.count(cancelOp->id) && runs[cancelOp->id].count(cfg) ? runs[cancelOp->id][cfg].value("suppressionDb", 0.0) : 0.0;
            cancellation.push_back({{"configuration", cfg},
                                    {"designFrequencyHz", num(cancelOp->parameters, "frequency")},
                                    {"designSuppressionDb", designDb},
                                    {"bestFrequencyHz", bestF},
                                    {"bestSuppressionDb", r ? r.value().value("suppressionDb", 0.0) : 20.0 * std::log10(std::max(best, 1e-300))},
                                    {"realizedWeightAtBest", r ? r.value()["weights"][1]["realized"] : json()},
                                    {"note", "the operating frequency at which this configuration's two paths to cavity 2 come closest to cancelling, found from its transfer"}});
        }
    // Measurement through the microphones.
    json measurement;
    if (!d.benchmarks.empty()) {
        BenchmarkRequest b;
        b.benchmark = d.benchmarks.front().id;
        b.inputs = inputs;
        b.sampleRateHz = 16000.0;
        auto bench = runBenchmark(d, b, job);
        measurement = bench ? bench.value() : json{{"reason", bench.message()}};
    }
    // The answers, from the numbers.
    json answers = json::array();
    for (const auto& op : d.task.operations) {
        json realizing = json::array();
        for (const auto& row : table)
            if (row.value("operation", std::string()) == op.id && row.value("realizes", false))
                realizing.push_back(row["configuration"]);
        answers.push_back({{"question", "Which configurations realize '" + op.name + "' within its stated precision?"},
                           {"answer", realizing.empty() ? json("none of them") : realizing}});
    }
    double strongest = 0.0;
    std::string strongestAt;
    for (const auto& row : table)
        if (row.contains("suppressionDb") && row["suppressionDb"].get<double>() < strongest) {
            strongest = row["suppressionDb"].get<double>();
            strongestAt = row["configuration"];
        }
    answers.push_back({{"question", "How deep is the cancellation of input 4 against input 1 in cavity 2 at the design's frequency?"},
                       {"answer", strongestAt.empty() ? json("no configuration suppresses it there") : json(std::to_string(strongest) + " dB in configuration " + strongestAt)}});
    return json{{"study", "RAPN-1"},
                {"design", d.identity.id},
                {"designKey", computing::contentKey(d)},
                {"configurations", configs},
                {"table", table},
                {"effect", effect},
                {"cancellation", cancellation},
                {"checks", checks},
                {"measurement", measurement},
                {"answers", answers},
                {"statement", "every number is computed by the lumped Helmholtz-network model and the readout model; RAPN-1 has not been built or measured"},
                {"limitations", {"lumped acoustic model (no higher cavity modes, no mutual radiation, resistances frozen in time-domain runs)",
                                 "the loudspeakers and microphones are models; the dimensions are illustrative",
                                 "no full-wave model of the network's geometry is compared here"}}};
}

// --- PAPN-1 -----------------------------------------------------------------------------------

namespace {

using Complex = std::complex<double>;

json cxJson(Complex z) { return {{"re", z.real()}, {"im", z.imag()}, {"magnitude", std::abs(z)}, {"phase", std::arg(z)}}; }
Complex cxOf(const json& j) { return j.is_object() ? Complex(j.value("re", 0.0), j.value("im", 0.0)) : Complex(0.0); }

// A value inside nested objects, or null when a step of the path is missing.
json pick(const json& j, std::initializer_list<const char*> path)
{
    const json* at = &j;
    for (const char* k : path) {
        if (!at->is_object() || !at->contains(k))
            return json();
        at = &(*at)[k];
    }
    return *at;
}

double meanOf(const std::vector<double>& x)
{
    double s = 0.0;
    for (double v : x)
        s += v;
    return x.empty() ? 0.0 : s / static_cast<double>(x.size());
}

double deviationOf(const std::vector<double>& x)
{
    if (x.size() < 2)
        return 0.0;
    const double m = meanOf(x);
    double s = 0.0;
    for (double v : x)
        s += (v - m) * (v - m);
    return std::sqrt(s / static_cast<double>(x.size() - 1));
}

// A request through the request funnel, which resolves the material states (RES-PHC-073).
Result<json> ask(const computing::PhysicalComputingDesign& d, const fpcm::Workspace* materials, const json& request, JobContext* job)
{
    auto r = runComputingRequest(d, request, job, materials);
    if (!r)
        return Result<json>::failure(r.message());
    return r.value()["result"];
}

struct Readings {
    std::string readout, sensor;
    std::vector<Complex> values;  // the tone read in each repeat
    double noiseRms = 0.0, quantizationStep = 0.0;
};

// A steady tone at an output channel measured through the design's readout of that channel (its
// sensor model: noise, quantization, band limit, calibration) with independent seeds, and read as
// the tone's complex amplitude over a whole number of its periods.
Result<Readings> readTone(const computing::PhysicalComputingDesign& d, const std::string& device, const std::string& channel, const std::string& quantity,
                          const std::string& unit, Complex phasor, double frequencyHz, std::uint64_t seed, int repeats)
{
    using R = Result<Readings>;
    const computing::Readout* readout = nullptr;
    std::string sensor;
    for (const auto& r : d.readouts)
        if (r.device == device && !readout)
            for (const auto& s : r.sensors)
                if (s.channel == channel && !readout) {
                    readout = &r;
                    sensor = s.id;
                }
    if (!readout)
        return R::failure("the design has no readout of the output channel '" + channel + "'");
    if (!(frequencyHz > 0.0))
        return R::failure("a tone is read at a positive frequency");
    computing::Readout ro = *readout;
    ro.sensors.erase(std::remove_if(ro.sensors.begin(), ro.sensors.end(), [&](const computing::Sensor& x) { return x.id != sensor; }), ro.sensors.end());
    ro.sampling["referenceFrequency"] = frequencyHz;
    const double fs = num(ro.sampling, "rate") > 0.0 ? num(ro.sampling, "rate") : 16000.0;
    const double duration = num(ro.sampling, "duration") > 0.0 ? num(ro.sampling, "duration") : 64.0 / frequencyHz;
    computing::SampledSignals physical;
    physical.sampleRateHz = fs;
    computing::ChannelSignal ch{channel, quantity, unit, {}};
    const auto n = static_cast<size_t>(std::llround(duration * fs));
    for (size_t k = 0; k < n; ++k)
        ch.samples.push_back(std::abs(phasor) * std::cos(2.0 * std::numbers::pi * frequencyHz * static_cast<double>(k) / fs + std::arg(phasor)));
    physical.channels.push_back(ch);
    Readings out;
    out.readout = ro.id;
    out.sensor = sensor;
    for (int k = 0; k < repeats; ++k) {
        auto meas = computing::measure(d, ro, physical, computing::DataLabel::Simulated, seed * 1000003ull + static_cast<std::uint64_t>(k));
        if (!meas)
            return R::failure("the readout failed: " + meas.message());
        const computing::SensorRecord* s = meas.value().find(sensor);
        if (!s)
            return R::failure("the readout gave no record of the sensor '" + sensor + "'");
        std::vector<double> x = s->values;
        for (double& v : x)
            if (std::isnan(v))
                v = 0.0;
        const double periods = std::floor(static_cast<double>(x.size()) / fs * frequencyHz + 1e-9);
        x.resize(std::min(x.size(), static_cast<size_t>(std::llround(periods / frequencyHz * fs))));
        out.values.push_back(dsp::toneAmplitude(x, fs, frequencyHz, dsp::WindowKind::Rectangular) * std::polar(1.0, -s->calibrationPhase));
        out.noiseRms = s->noiseRms;
        out.quantizationStep = s->quantizationStep;
    }
    return out;
}

std::vector<double> magnitudes(const std::vector<Complex>& v)
{
    std::vector<double> m;
    for (const auto& z : v)
        m.push_back(std::abs(z));
    return m;
}

json materialJson(const computing::Configuration& c)
{
    json states = json::array();
    for (const auto& m : c.materialStates)
        states.push_back({{"region", m.region},
                          {"cells", m.cells.empty() ? json("every cell") : json(m.cells)},
                          {"shunt", m.shunt ? json(m.shunt->kind) : json()},
                          {"controls", m.controls},
                          {"snapshot", m.snapshot},
                          {"materialRevision", m.materialRevision}});
    return states;
}

json boundaryJson(const computing::Configuration& c)
{
    return {{"nodeParameters", c.nodeParameters}, {"couplingParameters", c.couplingParameters}, {"disabledCouplings", c.disabledCouplings}};
}

bool sameNetwork(const computing::Configuration& a, const computing::Configuration& b)
{
    return a.nodeParameters == b.nodeParameters && a.couplingParameters == b.couplingParameters && a.disabledCouplings == b.disabledCouplings &&
           a.activeInputs == b.activeInputs && a.activeOutputs == b.activeOutputs;
}

// The control-field chain of a configuration from its `program` request: per element and cell,
// the control input, the material state, the constitutive response and the element's value.
json controlChain(const json& programmed, const computing::PhysicalComputingDevice& dev)
{
    json elements = json::array();
    for (const auto& e : programmed.value("elements", json::array())) {
        std::string parameter;
        for (const auto& pe : dev.programmableElements)
            if (pe.id == e.value("id", std::string()))
                parameter = pe.parameter;
        json cells = json::array();
        for (const auto& link : e.value("chain", json::array())) {
            const json property = pick(link, {"constitutive", "properties"}).is_array() && !link["constitutive"]["properties"].empty()
                                      ? link["constitutive"]["properties"][0]
                                      : json();
            cells.push_back({{"cell", link.value("cell", json())},
                             {"region", pick(link, {"state", "region"})},
                             {"control", pick(link, {"state", "shunt", "kind"}).is_null() ? pick(link, {"state", "controls"}) : json("shunt " + pick(link, {"state", "shunt", "kind"}).get<std::string>())},
                             {"electricField", pick(link, {"constitutive", "electricField"})},
                             {"mechanism", pick(link, {"constitutive", "mechanism"})},
                             {"constitutive", property.is_null() ? json() : json({{"property", property.value("property", std::string())},
                                                                                  {"value", property.value("values", json())},
                                                                                  {"unit", property.value("unit", std::string())},
                                                                                  {"relation", property.value("relation", std::string())}})},
                             {"geometry", link.contains("strip") ? json({{"relation", pick(link, {"strip", "relation"})},
                                                                         {"stiffness", pick(link, {"strip", "stiffness"})},
                                                                         {"lengthM", pick(link, {"strip", "length"})},
                                                                         {"widthM", pick(link, {"strip", "width"})},
                                                                         {"thicknessM", pick(link, {"strip", "thickness"})}})
                                                                 : json()}});
        }
        elements.push_back({{"element", e.value("id", std::string())},
                            {"target", e.value("target", std::string())},
                            {"parameter", parameter},
                            {"value", e.value("value", json())},
                            {"unit", e.value("unit", std::string())},
                            {"cells", cells}});
    }
    return {{"stages", programmed.value("stages", json::array())},
            {"control", programmed.value("mapping", json::array())},
            {"frequencyDependent", programmed.value("frequencyDependent", false)},
            {"configurationKey", programmed.value("configurationKey", std::string())},
            {"elements", elements}};
}

bool combination(const std::string& kind) { return kind == "cancellation" || kind == "interference-combination" || kind == "weighted-combination"; }

}  // namespace

Result<json> runPapnStudy(const computing::PhysicalComputingDesign& source, const fpcm::Workspace* materials, JobContext* job)
{
    using R = Result<json>;
    if (!materials)
        return R::failure("PAPN-1's programmable elements are a field-programmable material: the study is computed with the project's materials");
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& d = normalized.value();
    if (d.devices.size() != 1 || d.devices[0].backend != "acoustic.helmholtz-network")
        return R::failure("PAPN-1 is one acoustic Helmholtz network: the design has " + std::to_string(d.devices.size()) + " device(s)");
    const auto& dev = d.devices[0];
    if (dev.programmableElements.empty())
        return R::failure("PAPN-1 is programmed: its device has no programmable element (a region of a field-programmable material)");
    if (dev.network.inputs.size() < 2 || dev.network.outputs.size() < 2)
        return R::failure("PAPN-1 has several inputs and several outputs");
    std::vector<const computing::Configuration*> configs;
    for (const auto& c : d.configurations)
        if (c.device == dev.identity.id)
            configs.push_back(&c);
    if (configs.size() < 2)
        return R::failure("PAPN-1 compares at least two configurations of its network");
    const std::string primary = dev.network.outputs.front().id;  // the output an operation reads
    const int repeats = d.benchmarks.empty() ? 30 : std::max(2, d.benchmarks.front().repeats);
    const std::uint64_t seed = d.benchmarks.empty() ? 1u : static_cast<std::uint64_t>(d.benchmarks.front().seed);
    auto quantityOf = [&](const std::string& channel) {
        for (const auto& o : dev.network.outputs)
            if (o.id == channel)
                return o.quantity;
        return std::string("pressure");
    };
    // The operations' scalar inputs: one value for every scalar representation an operation takes.
    std::map<std::string, double> values;
    for (const auto& op : d.task.operations)
        if (combination(op.kind))
            for (const auto& rep : op.inputs)
                values[rep] = 0.5;
    json inputs = json::object();
    for (const auto& [k, v] : values)
        inputs[k] = v;

    // The network and its configurations, each with its control-field chain.
    const json designJson = computing::toJson(d);
    json network = designJson["devices"][0]["network"];
    network["programmableElements"] = designJson["devices"][0]["programmableElements"];
    json configurations = json::array();
    std::map<std::string, json> control;
    for (const auto* c : configs) {
        auto programmed = ask(source, materials, {{"kind", "program"}, {"configuration", c->identity.id}}, job);
        if (!programmed)
            return R::failure("configuration '" + c->identity.id + "': " + programmed.message());
        control[c->identity.id] = controlChain(programmed.value(), dev);
        configurations.push_back({{"id", c->identity.id},
                                  {"name", c->name},
                                  {"description", c->description},
                                  {"materialStates", materialJson(*c)},
                                  {"boundary", boundaryJson(*c)},
                                  {"configurationKey", control[c->identity.id]["configurationKey"]}});
    }

    // The benchmark: the readout's repeatability of decoded values and the Monte Carlo spread
    // over the uncertainty model (the material's spread enters as the elements' resolved values).
    std::map<std::pair<std::string, std::string>, json> benchRows;
    json benchmark = {{"computed", false}};
    if (!d.benchmarks.empty()) {
        auto b = ask(source, materials, {{"kind", "benchmark"}, {"benchmark", d.benchmarks.front().id}, {"sampleRate", 16000.0}, {"inputs", inputs}}, job);
        if (b) {
            for (const auto& row : b.value()["results"])
                benchRows[{row.value("operation", std::string()), row.value("configuration", std::string())}] = row;
            benchmark = {{"computed", true}, {"benchmark", d.benchmarks.front().id}, {"repeats", b.value().value("repeats", 0)},
                         {"statement", b.value().value("statement", json())}};
        } else {
            benchmark["reason"] = b.message();
        }
    }
    auto manufacturing = [&](const std::string& op, const std::string& cfg) -> json {
        const auto it = benchRows.find({op, cfg});
        if (it == benchRows.end())
            return {{"computed", false}, {"reason", "the design's benchmark does not run this operation on this configuration"}};
        const json& rb = it->second.value("robustness", json::object());
        if (!rb.value("computed", false))
            return {{"computed", false}, {"reason", rb.value("reason", std::string("no uncertainty model"))}};
        return {{"computed", true},
                {"uncertaintyModel", rb.value("uncertaintyModel", json())},
                {"samples", rb.value("samples", json())},
                {"headlineMean", rb.value("headlineMean", json())},
                {"headlineDeviation", rb.value("headlineDeviation", json())},
                {"headlineInterval95", rb.value("headlineInterval95", json())},
                {"linearDeviation", rb.value("linearDeviation", json())},
                {"note", "the headline over the uncertainty model's samples (Monte Carlo); the strips' stiffness spread stands for the material's"}};
    };

    // Every operation on every configuration, through the whole chain.
    json chains = json::array();
    json table = json::array();
    std::map<std::string, std::map<std::string, json>> rows;  // operation -> configuration -> table row
    json checks = json::array();
    for (const auto& op : d.task.operations) {
        for (const auto* c : configs) {
            const std::string cfg = c->identity.id;
            json q = {{"kind", "operation"}, {"operation", op.id}, {"configuration", cfg}, {"sampleRate", 16000.0}};
            if (op.kind != "feature-extraction")
                q["output"] = primary;
            if (combination(op.kind)) {
                json in = json::object();
                for (const auto& rep : op.inputs)
                    in[rep] = values[rep];
                q["inputs"] = in;
            }
            json chain = {{"operation", op.id}, {"configuration", cfg}};
            chain["task"] = {{"id", op.id}, {"name", op.name}, {"kind", op.kind}, {"inputs", op.inputs}, {"outputs", op.outputs}, {"parameters", op.parameters},
                             {"precision", {{"metric", op.precision.metric}, {"tolerance", op.precision.tolerance}}}};
            chain["materialConfiguration"] = materialJson(*c);
            chain["controlField"] = control[cfg];
            auto ran = ask(source, materials, q, job);
            if (!ran) {
                chain["ran"] = false;
                chain["reason"] = ran.message();
                chains.push_back(chain);
                table.push_back({{"operation", op.id}, {"configuration", cfg}, {"ran", false}, {"reason", ran.message()}});
                continue;
            }
            const json& run = ran.value();
            chain["ran"] = true;
            chain["network"] = {{"device", dev.identity.id}, {"configurationKey", pick(run, {"configuration", "key"})}, {"boundary", boundaryJson(*c)},
                                {"read", op.kind == "feature-extraction" ? json(run["channels"]["outputs"]) : json(primary)}};
            const std::string unit = run["channels"]["outputUnits"].empty() ? std::string("Pa") : run["channels"]["outputUnits"][0].get<std::string>();
            json row = {{"operation", op.id}, {"kind", op.kind}, {"configuration", cfg}, {"ran", true}, {"headline", run.value("headline", 0.0)},
                        {"key", pick(run, {"configuration", "key"})}};
            const auto metric = metricOf(run.value("comparison", json::object()), op.precision.metric);
            if (metric && op.precision.tolerance > 0.0) {
                row["metric"] = {{"id", op.precision.metric}, {"value", *metric}, {"tolerance", op.precision.tolerance}};
                row["realizes"] = std::abs(*metric) <= op.precision.tolerance;
            }
            if (op.kind == "frequency-selective-filter") {
                const json& out = run["physical"]["outputs"][0];
                const double f0 = num(op.parameters, "centerFrequency"), bw = num(op.parameters, "bandwidth");
                const double peakGain = out.value("peakGain", 0.0);
                chain["inputEncoding"] = {{"representation", op.inputs.empty() ? std::string() : op.inputs[0]},
                                          {"channel", run["channels"]["inputs"][0]},
                                          {"signal", pick(run, {"signalTest", "input"})},
                                          {"note", "the signal x drives the device's first input; its test tones sit at half, at and at twice the band centre"}};
                chain["physicalResponse"] = {{"peakHz", out["peakHz"]}, {"peakGain", peakGain}, {"bandwidthHz", out["bandwidthHz"]},
                                             {"lowerEdgeHz", out["lowerEdgeHz"]}, {"upperEdgeHz", out["upperEdgeHz"]}, {"unit", out["unit"]}};
                json tones = json::array();
                double worst = 0.0;
                for (const auto& tone : pick(run, {"signalTest", "outputs"}).is_array() ? run["signalTest"]["outputs"][0]["tones"] : json::array()) {
                    const double f = tone.value("toneHz", 0.0);
                    const Complex integrated = cxOf(tone["measured"]);
                    auto read = readTone(source, dev.identity.id, primary, quantityOf(primary), unit, integrated, f, seed, repeats);
                    const double reference = std::abs(computing::secondOrderBandPass(f, f0, bw > 0.0 ? bw : f0 / 10.0));
                    json t = {{"toneHz", f}, {"timeIntegrated", cxJson(integrated)}, {"reference", reference}};
                    if (read) {
                        const auto mags = magnitudes(read.value().values);
                        const double decoded = peakGain > 0.0 ? meanOf(mags) / peakGain : 0.0;
                        const double sigma = peakGain > 0.0 ? deviationOf(mags) / peakGain : 0.0;
                        t["measured"] = {{"readout", read.value().readout}, {"sensor", read.value().sensor}, {"repeats", mags.size()},
                                         {"meanAmplitude", meanOf(mags)}, {"deviation", deviationOf(mags)}, {"unit", unit}};
                        t["decoded"] = decoded;
                        t["error"] = decoded - reference;
                        t["uncertainty"] = 2.0 * sigma;
                        worst = std::max(worst, std::abs(decoded - reference));
                    } else {
                        t["measured"] = {{"computed", false}, {"reason", read.message()}};
                    }
                    tones.push_back(t);
                }
                chain["measured"] = {{"tones", tones},
                                     {"how", "each tone of the time-integrated output read through the readout's sensor model with independent seeds"}};
                chain["decoded"] = {{"how", "the measured tone amplitude over the response's peak gain (the operation's gain calibration)"}};
                chain["reference"] = {{"kind", "second-order band-pass (digital)"}, {"centerHz", f0}, {"bandwidthHz", bw}};
                chain["comparison"] = {{"centerErrorHz", pick(run, {"comparison", "centerErrorHz"})},
                                       {"bandwidthErrorHz", pick(run, {"comparison", "bandwidthErrorHz"})},
                                       {"magnitude", pick(run, {"comparison", "magnitude"})},
                                       {"metric", row.value("metric", json())},
                                       {"realizes", row.value("realizes", json())},
                                       {"largestToneError", worst}};
                chain["uncertainty"] = {{"readout", "per tone: U = 2 sigma of the decoded gain over the repeats"},
                                        {"manufacturing", manufacturing(op.id, cfg)}};
                row["peakHz"] = out["peakHz"];
                row["bandwidthHz"] = out["bandwidthHz"];
                if (run.contains("signalTest"))
                    checks.push_back({{"check", "time integration against the phasor solution"}, {"operation", op.id}, {"configuration", cfg},
                                      {"value", pick(run, {"signalTest", "transientAgainstHarmonic"})},
                                      {"energyLedgerResidual", pick(run, {"signalTest", "energy", "ledgerResidual"})},
                                      {"energySupplied", pick(run, {"signalTest", "energy", "supplied"})}});
            } else if (combination(op.kind)) {
                const double carrier = num(op.parameters, "frequency");
                json encodings = json::array();
                for (const auto& e : d.encodings) {
                    if (e.device != dev.identity.id || std::find(op.inputs.begin(), op.inputs.end(), e.representation) == op.inputs.end())
                        continue;
                    json enc = {{"encoding", e.id}, {"kind", e.kind}, {"representation", e.representation}, {"value", values[e.representation]},
                                {"channels", e.channels}, {"parameters", e.parameters}};
                    auto encoded = computing::encode(d, e, {values[e.representation]}, {16000.0, 0.0});
                    if (encoded)
                        for (const auto& h : encoded.value().harmonic.channels)
                            enc["drive"][h.channel] = cxJson(h.amplitude);
                    else
                        enc["drive"] = {{"computed", false}, {"reason", encoded.message()}};
                    encodings.push_back(enc);
                }
                chain["inputEncoding"] = encodings;
                const Complex y = cxOf(pick(run, {"physical", "output"}));
                const Complex decodedPhysical = cxOf(pick(run, {"physical", "decoded"}));
                const Complex factor = std::abs(y) > 0.0 ? decodedPhysical / y : Complex(0.0);
                const double reference = cxOf(pick(run, {"reference", "value"})).real();
                chain["physicalResponse"] = {{"output", pick(run, {"physical", "output"})}, {"unit", unit}, {"weights", run.value("weights", json())},
                                             {"interferenceTerm", pick(run, {"intensity", "interferenceTerm"})}, {"frequencyHz", carrier}};
                auto read = readTone(source, dev.identity.id, primary, quantityOf(primary), unit, y, carrier, seed, repeats);
                if (read) {
                    // The decoded value is complex: a residual in quadrature is an error like any other.
                    Complex mean(0.0);
                    for (const auto& z : read.value().values)
                        mean += factor * z;
                    mean /= static_cast<double>(read.value().values.size());
                    double spread = 0.0;
                    for (const auto& z : read.value().values)
                        spread += std::norm(factor * z - mean);
                    const double sigma = read.value().values.size() > 1 ? std::sqrt(spread / static_cast<double>(read.value().values.size() - 1)) : 0.0;
                    chain["measured"] = {{"readout", read.value().readout}, {"sensor", read.value().sensor}, {"repeats", read.value().values.size()},
                                         {"meanAmplitude", meanOf(magnitudes(read.value().values))}, {"unit", unit},
                                         {"how", "the steady output tone read through the readout's sensor model with independent seeds"}};
                    chain["decoded"] = {{"mean", cxJson(mean)}, {"deviation", sigma}, {"physicalModel", cxJson(decodedPhysical)},
                                        {"how", "on input 1's scale: the reading times the decoder's factor (the encoding's reference over input 1's path); "
                                                "the deviation is that of the complex value over the repeats"}};
                    chain["comparison"] = {{"reference", reference}, {"error", std::abs(mean - Complex(reference))}, {"suppressionDb", run.value("suppressionDb", json())},
                                           {"metric", row.value("metric", json())}, {"realizes", row.value("realizes", json())}};
                    chain["uncertainty"] = {{"readout", 2.0 * sigma}, {"readoutMeaning", "U = 2 sigma of the decoded value over the repeats"},
                                            {"manufacturing", manufacturing(op.id, cfg)}};
                } else {
                    chain["measured"] = {{"computed", false}, {"reason", read.message()}};
                    chain["comparison"] = {{"reference", reference}, {"metric", row.value("metric", json())}, {"realizes", row.value("realizes", json())}};
                    chain["uncertainty"] = {{"manufacturing", manufacturing(op.id, cfg)}};
                }
                chain["reference"] = {{"kind", "digital: the operation on the encoded values"}, {"value", reference}};
                row["suppressionDb"] = run.value("suppressionDb", json());
                if (run.contains("weights") && run["weights"].size() > 1)
                    row["realizedWeight"] = run["weights"][1]["realized"];
                if (pick(run, {"energy", "balanceResidual"}).is_number())
                    checks.push_back({{"check", "power balance: supplied against radiated, viscous and suspension dissipation"}, {"operation", op.id},
                                      {"configuration", cfg}, {"value", run["energy"]["balanceResidual"]}, {"supplied", run["energy"]["suppliedPower"]}});
            } else if (op.kind == "feature-extraction") {
                chain["inputEncoding"] = {{"channel", run["channels"]["inputs"][0]},
                                          {"signal", "a unit-amplitude tone at the device's first input over the modes' band (the frequency response)"}};
                json modes = run.value("modes", json::array());
                json channels = json::array();
                double worstRelative = 0.0;
                std::uint64_t k = 0;
                for (const auto& o : run["physical"]["outputs"]) {
                    const std::string channel = o.value("channel", std::string());
                    json peaks = json::array();
                    for (const auto& pk : o.value("peaks", json::array())) {
                        const double f = pk.value("frequencyHz", 0.0);
                        const Complex z = std::polar(pk.value("amplitude", 0.0), pk.value("phase", 0.0));
                        json entry = {{"frequencyHz", f}, {"amplitude", std::abs(z)}};
                        auto read = readTone(source, dev.identity.id, channel, quantityOf(channel), unit, z, f, seed + 7919u * ++k, repeats);
                        if (read) {
                            const auto mags = magnitudes(read.value().values);
                            entry["measured"] = {{"sensor", read.value().sensor}, {"meanAmplitude", meanOf(mags)}, {"deviation", deviationOf(mags)},
                                                 {"snrDb", deviationOf(mags) > 0.0 ? json(20.0 * std::log10(meanOf(mags) / deviationOf(mags))) : json()}};
                        } else {
                            entry["measured"] = {{"computed", false}, {"reason", read.message()}};
                        }
                        double nearest = 0.0, gap = 1e300;
                        for (const auto& m : modes)
                            if (std::abs(m.value("frequencyHz", 0.0) - f) < gap) {
                                gap = std::abs(m.value("frequencyHz", 0.0) - f);
                                nearest = m.value("frequencyHz", 0.0);
                            }
                        if (nearest > 0.0) {
                            entry["referenceModeHz"] = nearest;
                            entry["relativeDifference"] = (f - nearest) / nearest;
                            worstRelative = std::max(worstRelative, std::abs(f - nearest) / nearest);
                        }
                        peaks.push_back(entry);
                    }
                    channels.push_back({{"channel", channel}, {"peaks", peaks}, {"energyDistribution", o.value("energyDistribution", json())}});
                }
                chain["physicalResponse"] = {{"channels", run["channels"]["outputs"]}, {"relations", pick(run, {"physical", "relations"})}};
                chain["measured"] = {{"channels", channels}, {"how", "each peak's tone read through its channel's sensor model with independent seeds"}};
                chain["decoded"] = {{"features", "per channel: the peaks' frequencies (from the response on its grid) and their measured amplitudes"},
                                    {"note", "the peak frequencies are taken from the model's response on a 2001-point grid: an identification through the readout is not simulated"}};
                chain["reference"] = {{"kind", "digital: the damped natural frequencies of the model's eigenvalues"}, {"modes", modes}};
                chain["comparison"] = {{"largestRelativeDifference", worstRelative},
                                       {"peakAgainstEigenvalue", pick(run, {"comparison", "peakAgainstEigenvalue"})},
                                       {"note", "every peak of every channel against the nearest mode; a peak may sit between modes that interfere"}};
                chain["uncertainty"] = {{"readout", "per peak: the deviation of the measured amplitude over the repeats (its SNR)"},
                                        {"manufacturing", manufacturing(op.id, cfg)}};
                json counts = json::array();
                for (const auto& ch : channels)
                    counts.push_back({{"channel", ch["channel"]}, {"peaks", ch["peaks"].size()}});
                row["peaks"] = counts;
            }
            rows[op.id][cfg] = row;
            table.push_back(row);
            chains.push_back(chain);
        }
    }

    // What the material state changes: pairs that differ only in it.
    json materialEffect = json::array();
    json boundaryEffect = json::array();
    bool materialChangesAnOperation = false;
    for (size_t i = 0; i < configs.size(); ++i)
        for (size_t j = i + 1; j < configs.size(); ++j) {
            const auto& a = *configs[i];
            const auto& b = *configs[j];
            const bool network = sameNetwork(a, b), material = a.materialStates == b.materialStates;
            if (network == material)
                continue;  // the same configuration, or both differ
            json ops = json::array();
            for (const auto& op : d.task.operations) {
                if (!rows[op.id].count(a.identity.id) || !rows[op.id].count(b.identity.id))
                    continue;
                const json& ra = rows[op.id][a.identity.id];
                const json& rb = rows[op.id][b.identity.id];
                json e = {{"operation", op.id}, {"headline", {ra.value("headline", 0.0), rb.value("headline", 0.0)}},
                          {"change", rb.value("headline", 0.0) - ra.value("headline", 0.0)}};
                if (ra.contains("realizes") && rb.contains("realizes")) {
                    e["realizes"] = {ra["realizes"], rb["realizes"]};
                    e["operationChanges"] = ra["realizes"] != rb["realizes"];
                    if (network && ra["realizes"] != rb["realizes"])
                        materialChangesAnOperation = true;
                }
                ops.push_back(e);
            }
            json pair = {{"from", a.identity.id}, {"to", b.identity.id}, {"operations", ops}};
            if (network) {
                pair["materialStates"] = {materialJson(a), materialJson(b)};
                materialEffect.push_back(pair);
            } else {
                pair["boundary"] = {boundaryJson(a), boundaryJson(b)};
                boundaryEffect.push_back(pair);
            }
        }

    // The operations' profiles: an independent code path that must agree on which configurations realize them.
    json profiles = json::array();
    for (const auto& op : d.task.operations) {
        if (op.precision.tolerance <= 0.0)
            continue;
        auto p = ask(source, materials, {{"kind", "operation-profile"}, {"operation", op.id}, {"device", dev.identity.id}}, job);
        if (!p) {
            profiles.push_back({{"operation", op.id}, {"computed", false}, {"reason", p.message()}});
            continue;
        }
        json runs = json::array();
        bool agree = true;
        for (const auto& r : pick(p.value(), {"feasibility", "runs"}).is_array() ? p.value()["feasibility"]["runs"] : json::array()) {
            const std::string cfg = r.value("configuration", std::string());
            const json study = rows[op.id].count(cfg) ? rows[op.id][cfg].value("realizes", json()) : json();
            runs.push_back({{"configuration", cfg}, {"profile", r.value("realizes", json())}, {"study", study}});
            agree = agree && study == r.value("realizes", json());
        }
        profiles.push_back({{"operation", op.id}, {"computed", true}, {"runs", runs}, {"agree", agree}, {"mechanism", p.value().value("mechanism", json())}});
        checks.push_back({{"check", "operation profile against the study's chains: which configurations realize the operation"}, {"operation", op.id},
                          {"agree", agree}});
    }

    // Switching: every configuration in turn and back to the first.
    json switching = {{"computed", false}};
    {
        std::vector<std::string> sequence;
        for (const auto* c : configs) {
            sequence.push_back(c->identity.id);
            sequence.push_back(configs.front()->identity.id);
        }
        sequence.erase(sequence.begin() + 1);  // starts at the first: first, second, first, third, first, ...
        std::vector<double> frequencies;
        for (const auto& op : d.task.operations) {
            const double f = op.kind == "frequency-selective-filter" ? num(op.parameters, "centerFrequency") : num(op.parameters, "frequency");
            if (f > 0.0)
                frequencies.push_back(f);
        }
        auto s = ask(source, materials, {{"kind", "switching"}, {"sequence", sequence}, {"frequencies", frequencies}, {"transient", false}}, job);
        if (s) {
            json steps = json::array();
            for (const auto& st : s.value().value("steps", json::array()))
                steps.push_back({{"step", st.value("step", json())}, {"configuration", st.value("configuration", json())},
                                 {"configurationKey", st.value("configurationKey", json())}, {"elements", pick(st, {"materialState", "elements"})},
                                 {"switch", st.value("switch", json())}});
            switching = {{"computed", true}, {"sequence", sequence}, {"frequenciesHz", frequencies}, {"reproducible", s.value().value("reproducible", false)},
                         {"how", s.value().value("how", json())}, {"steps", steps}};
            checks.push_back({{"check", "a configuration visited again gives the same key, modes and transfer"}, {"value", switching["reproducible"]}});
        } else {
            switching["reason"] = s.message();
        }
    }

    // The open resonators alone: the lumped resonance against the plane-wave stepped duct. The
    // plane-wave model radiates through a baffled piston only, so the check is made with the baffle;
    // a configuration that removes it has no independent model of its mouth here, and says so.
    for (const auto& n : dev.network.nodes) {
        if (n.kind != "helmholtz-resonator" || n.parameters.value("opening", std::string("outside")) != "outside")
            continue;
        manipulators::HelmholtzSpec s;
        s.cavityRadius = num(n.parameters, "cavityRadius");
        s.cavityLength = num(n.parameters, "cavityLength");
        s.neckRadius = num(n.parameters, "neckRadius");
        s.neckLength = num(n.parameters, "neckLength");
        s.flanged = true;
        s.density = 1.204;
        s.soundSpeed = 343.2;
        s.innerCorrection = false;  // the plane-wave model has no inner end correction: compare like with like
        auto lumped = manipulators::analyzeHelmholtz(s);
        auto duct = manipulators::steppedDuctResonance(s);
        json unbaffled = json::array();
        for (const auto* c : configs)
            if (c->nodeParameters.contains(n.id) && c->nodeParameters[n.id].value("flanged", true) == false)
                unbaffled.push_back(c->identity.id);
        if (lumped && duct)
            checks.push_back({{"check", "open resonator alone, baffled mouth: lumped against plane-wave stepped duct"},
                              {"resonator", n.id},
                              {"lumpedHz", lumped.value().frequencyHz},
                              {"planeWaveHz", duct.value().frequencyHz},
                              {"relativeDifference", (lumped.value().frequencyHz - duct.value().frequencyHz) / duct.value().frequencyHz},
                              {"neckToCavityRadius", s.cavityRadius > 0.0 ? s.neckRadius / s.cavityRadius : 0.0},
                              {"neckLengthToRadius", s.neckRadius > 0.0 ? s.neckLength / s.neckRadius : 0.0},
                              {"unbaffledConfigurations", unbaffled},
                              {"note", "two independent models of one resonator; a short, wide neck makes the lumped model's end corrections dominate "
                                       "and the two differ more; the plane-wave model has only a baffled mouth, so the unbaffled configurations' "
                                       "mouths are not checked against it"}});
    }

    // The answers, from the numbers.
    json answers = json::array();
    for (const auto& op : d.task.operations) {
        if (op.precision.tolerance <= 0.0)
            continue;
        json realizing = json::array();
        for (const auto* c : configs)
            if (rows[op.id].count(c->identity.id) && rows[op.id][c->identity.id].value("realizes", false))
                realizing.push_back(c->identity.id);
        answers.push_back({{"question", "Which configurations realize '" + op.name + "' within its stated precision?"},
                           {"answer", realizing.empty() ? json("none of them") : realizing}});
    }
    json changed = json::array();
    for (const auto& pair : materialEffect)
        for (const auto& e : pair["operations"])
            if (e.value("operationChanges", false))
                changed.push_back(e["operation"].get<std::string>() + ": " + pair["from"].get<std::string>() + " -> " + pair["to"].get<std::string>());
    answers.push_back({{"question", "Does changing only the material configuration change the computational operation?"},
                       {"answer", materialChangesAnOperation ? json(changed) : json("no: no pair of configurations that differ only in their material state differs in what it realizes")}});
    for (const auto& chain : chains) {
        if (!chain.value("ran", false) || !pick(chain, {"comparison", "realizes"}).is_boolean() || !chain["comparison"]["realizes"].get<bool>())
            continue;
        const json mc = pick(chain, {"uncertainty", "manufacturing"});
        if (!mc.value("computed", false) || !mc["headlineInterval95"].is_array() || mc["headlineInterval95"].size() != 2)
            continue;
        const double lo = mc["headlineInterval95"][0].get<double>(), hi = mc["headlineInterval95"][1].get<double>();
        const std::string op = chain["operation"], cfg = chain["configuration"];
        if (chain["task"]["kind"] == "frequency-selective-filter") {
            const double bw = num(chain["task"]["parameters"], "bandwidth");
            answers.push_back({{"question", "Does the band of '" + op + "' in '" + cfg + "' survive the manufacturing tolerances?"},
                               {"answer", (hi - lo <= bw ? std::string("yes") : std::string("no")) + ": the 95 % interval of the band centre is " + std::to_string(hi - lo) +
                                              " Hz wide against a band " + std::to_string(bw) + " Hz wide" +
                                              (hi - lo <= bw ? std::string() : std::string("; the band must be tuned after manufacture (a material state or a calibration)"))}});
        } else if (combination(chain["task"]["kind"].get<std::string>())) {
            const double tol = pick(chain, {"task", "precision", "tolerance"}).get<double>();
            answers.push_back({{"question", "Does '" + op + "' in '" + cfg + "' survive the manufacturing tolerances?"},
                               {"answer", (hi <= tol ? std::string("yes") : std::string("no")) + ": the 95 % interval of its error reaches " + std::to_string(hi) +
                                              " against a tolerance of " + std::to_string(tol) +
                                              (hi <= tol ? std::string() : std::string("; the balance of the two paths must be trimmed after manufacture"))}});
        }
    }
    return json{{"study", "PAPN-1"},
                {"design", d.identity.id},
                {"designKey", computing::contentKey(d)},
                {"network", network},
                {"configurations", configurations},
                {"table", table},
                {"chains", chains},
                {"materialEffect", materialEffect},
                {"materialChangesAnOperation", materialChangesAnOperation},
                {"boundaryEffect", boundaryEffect},
                {"profiles", profiles},
                {"switching", switching},
                {"benchmark", benchmark},
                {"checks", checks},
                {"answers", answers},
                {"statement", "every number is computed by the material model, the lumped Helmholtz-network model and the readout model; "
                              "PAPN-1 has not been built or measured, and its dimensions, damping and material spread are illustrative"},
                {"limitations", {"the material and the network are coupled sequentially: the shunted strips' quasi-static stiffness is computed at a "
                                 "material point and set as the pistons' suspension stiffness; the network does not act back on the material",
                                 "lumped acoustic model: no higher cavity modes, no mutual radiation between the mouths, resistances frozen in time-domain runs",
                                 "the pistons are rigid; no full-wave model of the network's geometry is compared here",
                                 "the loudspeakers and microphones are models; the feature frequencies are not identified through the readout"}}};
}

}  // namespace resonant::coupling
