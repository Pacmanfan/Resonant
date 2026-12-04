// Physical computation against its digital reference, and its reliability
// (REQ-CHAT-20261128-147, RES-PHC-025..030, ADR-000259; REQ-CHAT-20261128-168, RES-PHC-069..071,
// ADR-000302: the references' provenance, equivalent system boundaries, the dynamic range, the
// numerical integrity and programmed devices).
#include "coupling/ComputingBenchmark.h"

#include "coupling/ComputingIntegrity.h"
#include "coupling/ComputingProgrammable.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "computing/References.h"
#include "computing/Readout.h"
#include "coupling/ComputingTopology.h"
#include "dsp/SpectralEstimation.h"
#include "foundation/Dimensions.h"
#include "optimization/Random.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace resonant::coupling {

using nlohmann::json;
using computing::Complex;

namespace {

constexpr double kPi = std::numbers::pi;

double q(double x) { return 0.5 * std::erfc(x / std::sqrt(2.0)); }

double meanOf(const std::vector<double>& v)
{
    double s = 0.0;
    for (double x : v)
        s += x;
    return v.empty() ? 0.0 : s / static_cast<double>(v.size());
}
double deviationOf(const std::vector<double>& v)
{
    if (v.size() < 2)
        return 0.0;
    const double m = meanOf(v);
    double s = 0.0;
    for (double x : v)
        s += (x - m) * (x - m);
    return std::sqrt(s / static_cast<double>(v.size() - 1));
}
double quantile(std::vector<double> v, double p)
{
    if (v.empty())
        return 0.0;
    std::sort(v.begin(), v.end());
    const double pos = p * static_cast<double>(v.size() - 1);
    const size_t i = static_cast<size_t>(std::floor(pos));
    const double f = pos - static_cast<double>(i);
    return i + 1 < v.size() ? (1.0 - f) * v[i] + f * v[i + 1] : v[i];
}

bool combinationKind(const std::string& k) { return k == "weighted-combination" || k == "interference-combination" || k == "cancellation"; }

// The parameter a path names, in a configuration copy: node:<id>.<name>, coupling:<id>.<name>.
struct Path {
    bool node = true;
    std::string id, name;
};
std::optional<Path> parsePath(const std::string& p)
{
    const auto colon = p.find(':'), dot = p.rfind('.');
    if (colon == std::string::npos || dot == std::string::npos || dot < colon)
        return std::nullopt;
    const std::string what = p.substr(0, colon);
    if (what != "node" && what != "coupling")
        return std::nullopt;
    return Path{what == "node", p.substr(colon + 1, dot - colon - 1), p.substr(dot + 1)};
}

// Scales a parameter of the configuration (on a copy of the design) by `factor`.
Status scaleParameter(computing::PhysicalComputingDesign& d, const std::string& configuration, const Path& path, double factor)
{
    computing::Configuration* c = nullptr;
    for (auto& x : d.configurations)
        if (x.identity.id == configuration)
            c = &x;
    if (!c)
        return Status::failure("no configuration " + configuration);
    const computing::PhysicalComputingDevice* dev = d.device(c->device);
    const json current = path.node ? computing::effectiveNodeParameters(*dev, *c, path.id) : computing::effectiveCouplingParameters(*dev, *c, path.id);
    if (!current.contains(path.name))
        return Status::failure("'" + path.id + "' has no parameter '" + path.name + "'");
    json v = current[path.name];
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        v["value"] = v["value"].get<double>() * factor;
    else if (v.is_number())
        v = v.get<double>() * factor;
    else
        return Status::failure("'" + path.id + "." + path.name + "' is not a number");
    json& table = path.node ? c->nodeParameters : c->couplingParameters;
    table[path.id][path.name] = v;
    return Status::success();
}

const computing::Readout* readoutOf(const computing::PhysicalComputingDesign& d, const std::string& device, const std::string& channel, std::string* sensor)
{
    for (const auto& r : d.readouts) {
        if (r.device != device)
            continue;
        for (const auto& s : r.sensors)
            if (s.channel == channel) {
                *sensor = s.id;
                return &r;
            }
    }
    return nullptr;
}

double settlingOf(const ComputingModel& m, double tolerance)
{
    auto modes = computingModes(m);
    double tau = 0.0;
    if (modes)
        for (const auto& md : modes.value())
            tau = std::max(tau, md.decayRate > 0.0 ? 1.0 / md.decayRate : 0.0);
    return tau * std::log(1.0 / std::max(tolerance, 1e-12));
}

}  // namespace

DistinguishableLevels distinguishableLevels(double range, double sigma, double target)
{
    DistinguishableLevels best;
    if (!(range > 0.0) || !(sigma > 0.0))
        return best;
    for (int L = 2; L <= 1 << 20; ++L) {
        const double spacing = range / (L - 1);
        const double pe = 2.0 * (1.0 - 1.0 / L) * q(spacing / (2.0 * sigma));
        if (pe > target)
            break;
        best = {L, spacing, pe, std::log2(static_cast<double>(L))};
    }
    return best;
}

Result<json> runBenchmark(const computing::PhysicalComputingDesign& source, const BenchmarkRequest& request, JobContext* job)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& design = normalized.value();
    const computing::BenchmarkDefinition* bench = nullptr;
    for (const auto& b : design.benchmarks)
        if (b.id == request.benchmark)
            bench = &b;
    if (!bench)
        return R::failure("the design has no benchmark '" + request.benchmark + "'");
    const int repeats = std::max(1, bench->repeats);
    const computing::UncertaintyModel* uncertainty = design.uncertaintyModels.empty() ? nullptr : &design.uncertaintyModels.front();
    if (bench->conditions.contains("uncertaintyModel")) {
        uncertainty = nullptr;
        for (const auto& u : design.uncertaintyModels)
            if (u.id == bench->conditions.value("uncertaintyModel", std::string()))
                uncertainty = &u;
    }
    json results = json::array();
    for (const auto& opId : bench->operations) {
        const computing::ComputationalOperation* op = design.operation(opId);
        for (const auto& configuration : bench->configurations) {
            json row = {{"operation", opId}, {"kind", op->kind}, {"configuration", configuration}};
            OperationRequest base;
            base.operation = opId;
            base.configuration = configuration;
            base.inputs = request.inputs;
            base.sampleRateHz = request.sampleRateHz;
            base.timeDomain = false;
            base.sensitivity = true;
            base.model = request.model;
            auto run = runComputingOperation(design, base, job);
            if (!run) {
                row["ran"] = false;
                row["reason"] = run.message();
                results.push_back(row);
                continue;
            }
            const json& r = run.value();
            row["ran"] = true;
            row["configurationKey"] = r["configuration"]["key"];
            row["backend"] = r["configuration"]["backend"];
            auto model = buildComputingModel(design, configuration, request.model);
            if (!model)
                return R::failure(model.message());
            const ComputingModel& m = model.value();
            // References: which of the four exist.
            const computing::KindSpec* kind = computing::findKind(computing::CatalogSection::Operation, op->kind);
            const json offered = kind ? kind->extra.value("references", json::array()) : json::array();
            auto has = [&](const char* id) { return std::find(offered.begin(), offered.end(), id) != offered.end(); };
            size_t measured = 0;
            for (const auto& v : design.validations)
                if (v.configuration == configuration)
                    for (const auto& ds : v.datasets)
                        measured += (ds.label == "imported-experimental" || ds.label == "live-experimental") ? 1 : 0;
            row["references"] = {
                {"analytical", has("analytical") ? json("available: a closed form of the operation") : json("none: the operation has no closed form here")},
                {"digital", has("digital") || has("analytical") ? json("available: computing::References") : json("none")},
                {"simulated", "available: " + std::string(computing::toString(m.record.computation)) + " by " + m.record.producedBy},
                {"experimental", measured > 0 ? json(std::to_string(measured) + " measured dataset(s) recorded for this configuration (compared in the laboratory)")
                                              : json("none: no measured data exist for this configuration")}};
            // Their provenance (REQ-CHAT-20261128-168): what computes or holds each reference, with its label.
            {
                json declared = json::array();
                for (const auto& ref : design.references)
                    if (ref.operation == opId)
                        declared.push_back({{"id", ref.id}, {"method", ref.method}, {"parameters", ref.parameters}});
                json datasets = json::array();
                for (const auto& v : design.validations)
                    if (v.configuration == configuration)
                        for (const auto& ds : v.datasets)
                            if (ds.label == "imported-experimental" || ds.label == "live-experimental")
                                datasets.push_back({{"validation", v.id}, {"dataset", ds.id}, {"label", ds.label}, {"sha256", ds.sha256}, {"source", ds.source}});
                const std::string implementation = std::string("computing::References (version ") + computing::kReferencesVersion + ")";
                json provenance = {
                    {"analytical", has("analytical") ? json({{"available", true}, {"method", "the operation's closed form"}, {"implementation", implementation},
                                                             {"label", "reference"}, {"catalog", kind ? kind->reference : std::string()}})
                                                     : json({{"available", false}, {"reason", "the operation has no closed form in the catalog"}})},
                    {"digital", has("digital") || has("analytical") ? json({{"available", true}, {"method", "a conventional numerical routine of the operation"},
                                                                            {"implementation", implementation}, {"label", "reference"}, {"declared", declared}})
                                                                    : json({{"available", false}, {"reason", "the catalog names no digital routine for this operation"}})},
                    {"simulated", {{"available", true}, {"backend", m.backend}, {"producedBy", m.record.producedBy}, {"fidelity", fidelityLabel(m.record)},
                                   {"configurationKey", m.configurationKey}}},
                    {"experimental", measured > 0 ? json({{"available", true}, {"datasets", datasets}, {"label", "measured data as recorded; their statement rests on their files"}})
                                                  : json({{"available", false},
                                                          {"reason", "no measured data exist for this configuration: no experimental reference is stated, and none is "
                                                                     "invented or synthesized in its place"}})}};
                row["referenceProvenance"] = provenance;
            }
            row["accuracy"] = r.value("comparison", json::object());
            row["headline"] = r.value("headline", 0.0);
            // --- noise: the output through the design's readout, repeated with seeds -------------
            json noise = {{"computed", false}};
            std::vector<double> decodedValues;
            if (combinationKind(op->kind)) {
                const std::string channel = r["physical"]["outputChannel"];
                std::string sensor;
                const computing::Readout* readout = readoutOf(design, m.device, channel, &sensor);
                if (!readout) {
                    noise["reason"] = "the design has no readout of the output channel '" + channel + "': repeatability and SNR are not computed";
                } else {
                    const Complex y(r["physical"]["output"]["re"].get<double>(), r["physical"]["output"]["im"].get<double>());
                    const Complex decoded(r["physical"]["decoded"]["re"].get<double>(), r["physical"]["decoded"]["im"].get<double>());
                    const Complex factor = std::abs(y) > 0.0 ? decoded / y : Complex(0.0);
                    const Complex reference(r["reference"]["value"]["re"].get<double>(), r["reference"]["value"]["im"].get<double>());
                    double carrier = 0.0;
                    for (const auto& e : design.encodings)
                        if (e.device == m.device && std::find(op->inputs.begin(), op->inputs.end(), e.representation) != op->inputs.end())
                            carrier = e.parameters.contains("carrierFrequency") ? e.parameters["carrierFrequency"].value("value", 0.0) : carrier;
                    const double fs = readout->sampling.value("rate", request.sampleRateHz);
                    const double duration = readout->sampling.value("duration", 64.0 / std::max(carrier, 1.0));
                    const size_t outIndex = static_cast<size_t>(std::find(m.outputs.begin(), m.outputs.end(), channel) - m.outputs.begin());
                    // The noise model adds to the readout's own terms (in quadrature; a quantizer replaces the sensor's).
                    computing::Readout ro = *readout;
                    // Only the sensor of the output channel: the other channels have no signal in this run.
                    ro.sensors.erase(std::remove_if(ro.sensors.begin(), ro.sensors.end(), [&](const computing::Sensor& x) { return x.id != sensor; }),
                                     ro.sensors.end());
                    json added = json::array();
                    for (const auto& nm : design.noiseModels)
                        for (const auto& src : nm.sources)
                            for (auto& sn : ro.sensors) {
                                if (src.target != sn.id)
                                    continue;
                                auto value = [](const json& p, const char* k) { return p.contains(k) ? p[k].value("value", 0.0) : 0.0; };
                                const double rms = value(src.parameters, "rms");
                                json& sp = sn.parameters;
                                auto quad = [&](const char* k, double extra, const std::string& unit) {
                                    sp[k] = {{"value", std::hypot(value(sp, k), extra)}, {"unit", unit}};
                                };
                                if (src.kind == "sensor")
                                    quad("noiseRms", rms, m.outputUnits[outIndex]);
                                else if (src.kind == "phase")
                                    quad("phaseUncertainty", rms, "rad");
                                else if (src.kind == "timing")
                                    quad("timingUncertainty", rms, "s");
                                else if (src.kind == "quantization") {
                                    sp["bits"] = src.parameters.value("bits", 16);
                                    sp["range"] = src.parameters.contains("range") ? src.parameters["range"] : json({{"value", 1.0}, {"unit", m.outputUnits[outIndex]}});
                                } else
                                    continue;
                                sn.kind = "linear";
                                added.push_back({{"noiseModel", nm.id}, {"kind", src.kind}, {"sensor", sn.id}});
                            }
                    if (!ro.sampling.contains("referenceFrequency"))
                        ro.sampling["referenceFrequency"] = carrier;
                    computing::SampledSignals physical;
                    physical.sampleRateHz = fs;
                    computing::ChannelSignal ch{channel, m.outputQuantities[outIndex], m.outputUnits[outIndex], {}};
                    for (size_t k = 0; k < static_cast<size_t>(std::llround(duration * fs)); ++k)
                        ch.samples.push_back(std::abs(y) * std::cos(2.0 * kPi * carrier * static_cast<double>(k) / fs + std::arg(y)));
                    physical.channels.push_back(ch);
                    std::vector<double> errors;
                    double predicted = 0.0;
                    for (int k = 0; k < std::max(repeats, 2); ++k) {
                        auto meas = computing::measure(design, ro, physical, computing::DataLabel::Simulated, bench->seed * 1000003ull + static_cast<std::uint64_t>(k));
                        if (!meas)
                            return R::failure("the readout of the benchmark failed: " + meas.message());
                        const computing::SensorRecord* s = meas.value().find(sensor);
                        std::vector<double> x = s->values;
                        for (double& v : x)
                            if (std::isnan(v))
                                v = 0.0;
                        const double periods = std::floor(static_cast<double>(x.size()) / fs * carrier + 1e-9);
                        x.resize(std::min(x.size(), static_cast<size_t>(std::llround(periods / carrier * fs))));
                        const Complex read = dsp::toneAmplitude(x, fs, carrier, dsp::WindowKind::Rectangular) * std::polar(1.0, -s->calibrationPhase);
                        const Complex value = factor * read;
                        decodedValues.push_back(value.real());
                        errors.push_back(std::abs(value - reference));
                        const double variance = s->noiseRms * s->noiseRms + s->quantizationStep * s->quantizationStep / 12.0;
                        predicted = std::abs(factor) * std::sqrt(2.0 * variance / static_cast<double>(x.size()));
                    }
                    const double sigma = deviationOf(decodedValues);
                    const double meanError = meanOf(errors);
                    // Excitation noise on the inputs: each input channel's SNR, and the deviation it adds
                    // to the decoded output through the realized transfer over the readout window.
                    json inputSnr = json::array();
                    double excitationVariance = 0.0;
                    auto transfer = computingTransfer(m, {carrier}, job);
                    const double windowSamples = std::floor(duration * fs);
                    for (const auto& nm : design.noiseModels)
                        for (const auto& src : nm.sources) {
                            if (src.kind != "excitation")
                                continue;
                            const auto at = std::find(m.inputs.begin(), m.inputs.end(), src.target);
                            if (at == m.inputs.end())
                                continue;
                            const size_t col = static_cast<size_t>(at - m.inputs.begin());
                            const double rms = src.parameters.contains("rms") ? src.parameters["rms"].value("value", 0.0) : 0.0;
                            double amplitude = 0.0;
                            for (const auto& e : design.encodings)
                                if (e.device == m.device && std::find(e.channels.begin(), e.channels.end(), src.target) != e.channels.end()) {
                                    const auto it = request.inputs.find(e.representation);
                                    if (it != request.inputs.end() && !it->second.empty()) {
                                        auto enc = computing::encode(design, e, it->second, {fs, 0.0});
                                        if (enc)
                                            for (const auto& ph : enc.value().harmonic.channels)
                                                if (ph.channel == src.target)
                                                    amplitude = std::abs(ph.amplitude);
                                    }
                                }
                            const double gain = transfer ? std::abs(transfer.value().H[0](static_cast<long>(outIndex), static_cast<long>(col))) : 0.0;
                            excitationVariance += gain * gain * rms * rms;
                            inputSnr.push_back({{"channel", src.target}, {"rms", rms}, {"amplitude", amplitude},
                                                {"snrDb", rms > 0.0 && amplitude > 0.0 ? json(20.0 * std::log10(amplitude / std::sqrt(2.0) / rms)) : json()}});
                        }
                    const double excitationDeviation = std::abs(factor) * std::sqrt(2.0 * excitationVariance / std::max(windowSamples, 1.0));
                    noise = {{"computed", true},
                             {"readout", readout->id},
                             {"sensor", sensor},
                             {"repeats", static_cast<int>(decodedValues.size())},
                             {"values", decodedValues},
                             {"reference", reference.real()},
                             {"mean", meanOf(decodedValues)},
                             {"repeatability", sigma},
                             {"predictedDeviation", predicted},
                             {"meanAbsoluteError", meanError},
                             {"normalizedError", sigma > 0.0 ? json(std::abs(meanOf(decodedValues) - reference.real()) / (2.0 * sigma)) : json()},
                             {"outputSnrDb", sigma > 0.0 ? json(20.0 * std::log10(std::abs(decoded) / sigma)) : json()},
                             {"noiseModelTerms", added},
                             {"inputSnr", inputSnr},
                             {"excitationDeviation", excitationDeviation},
                             {"note", "the physical output measured through the readout's sensor model (with the noise model's terms added) with independent seeds; "
                                      "the excitation noise's deviation is propagated through the realized transfer, not simulated; the normalized error uses U = 2 sigma"}};
                }
            } else {
                noise["reason"] = "repeatability through a readout is computed for operations with a decoded value (combinations); " + op->kind + " reports its accuracy against the reference";
            }
            row["noise"] = noise;
            // --- robustness: Monte Carlo over the uncertainty model, against the linear estimate ---
            json robust = {{"computed", false}};
            // The uncertainty model's parameters and the noise model's component tolerances.
            std::vector<computing::UncertainParameter> spread = uncertainty ? uncertainty->parameters : std::vector<computing::UncertainParameter>{};
            for (const auto& nm : design.noiseModels)
                for (const auto& src : nm.sources)
                    if (src.kind == "component")
                        spread.push_back({src.target, "normal", src.parameters.contains("relativeSpread") ? src.parameters["relativeSpread"].value("value", 0.0) : 0.0, true});
            if (!spread.empty()) {
                const int samples = request.monteCarloSamples > 0 ? request.monteCarloSamples : (uncertainty ? uncertainty->samples : 100);
                optimization::Random rng(uncertainty ? uncertainty->seed : bench->seed);
                std::vector<double> headlines;
                OperationRequest q = base;
                q.sensitivity = false;
                for (int k = 0; k < samples; ++k) {
                    if (job && job->cancelRequested())
                        return R::failure("cancelled");
                    computing::PhysicalComputingDesign perturbed = design;
                    bool ok = true;
                    for (const auto& p : spread) {
                        const auto path = parsePath(p.path);
                        const double draw = p.distribution == "uniform" ? rng.uniform(-1.0, 1.0) : rng.normal();
                        const double factor = p.relative ? 1.0 + p.spread * draw : 1.0;
                        if (!path || !scaleParameter(perturbed, configuration, *path, factor))
                            ok = false;
                    }
                    if (!ok)
                        continue;
                    auto again = runComputingOperation(perturbed, q, job);
                    if (again)
                        headlines.push_back(again.value().value("headline", 0.0));
                }
                // The linear estimate: sum over parameters of (normalized sensitivity x relative deviation)^2.
                double linear = 0.0;
                const double h = r.value("headline", 0.0);
                for (const auto& p : spread) {
                    const double rel = p.distribution == "uniform" ? p.spread / std::sqrt(3.0) : p.spread;
                    for (const auto& s : r["sensitivity"]["parameters"])
                        if (s["parameter"] == p.path)
                            linear += std::pow(s["normalized"].get<double>() * rel, 2);
                }
                robust = {{"computed", true},
                          {"uncertaintyModel", uncertainty ? json(uncertainty->id) : json()},
                          {"parameters", spread.size()},
                          {"samples", static_cast<int>(headlines.size())},
                          {"headlineMean", meanOf(headlines)},
                          {"headlineDeviation", deviationOf(headlines)},
                          {"headlineInterval95", {quantile(headlines, 0.025), quantile(headlines, 0.975)}},
                          {"headlineRange", headlines.empty() ? json() : json({*std::min_element(headlines.begin(), headlines.end()), *std::max_element(headlines.begin(), headlines.end())})},
                          {"linearDeviation", std::abs(h) * std::sqrt(linear)},
                          {"note", "component tolerances and coupling variation as the uncertainty model states them; the linear deviation is the sensitivities times the parameters' deviations"}};
            }
            row["robustness"] = robust;
            // --- environmental variation: the noise model's environment sources over the stated span ---
            json environment = json::array();
            const json env = bench->conditions.value("environment", json::object());
            for (const auto& nm : design.noiseModels)
                for (const auto& src : nm.sources) {
                    if (src.kind != "environment")
                        continue;
                    const auto path = parsePath(src.target);
                    const double rate = src.parameters.contains("rate") ? src.parameters["rate"].value("value", 0.0) : 0.0;
                    const double span = env.value("span", 0.0);
                    if (!path || !(span > 0.0)) {
                        environment.push_back({{"source", src.target}, {"reason", "needs a parameter path and the benchmark's conditions.environment.span"}});
                        continue;
                    }
                    double low = 0.0, high = 0.0;
                    for (int side = -1; side <= 1; side += 2) {
                        computing::PhysicalComputingDesign d2 = design;
                        if (!scaleParameter(d2, configuration, *path, 1.0 + side * rate * span / 2.0))
                            continue;
                        OperationRequest q = base;
                        q.sensitivity = false;
                        auto again = runComputingOperation(d2, q, job);
                        (side < 0 ? low : high) = again ? again.value().value("headline", 0.0) : 0.0;
                    }
                    environment.push_back({{"source", src.target},
                                           {"condition", env.value("name", std::string("condition"))},
                                           {"span", span},
                                           {"unit", env.value("unit", std::string())},
                                           {"rate", rate},
                                           {"headlineAtLow", low},
                                           {"headlineAtHigh", high},
                                           {"drift", high - low}});
                }
            row["environment"] = environment;
            // --- input perturbations --------------------------------------------------------------
            json inputSens = json::array();
            for (const auto& rep : op->inputs) {
                const auto it = request.inputs.find(rep);
                if (it == request.inputs.end() || it->second.empty())
                    continue;
                const computing::InformationRepresentation* info = design.representation(rep);
                const double delta = info && info->minimum && info->maximum ? 0.01 * (*info->maximum - *info->minimum) : 1e-3;
                OperationRequest q = base;
                q.sensitivity = false;
                q.inputs[rep][0] += delta;
                auto again = runComputingOperation(design, q, job);
                if (again)
                    inputSens.push_back({{"input", rep}, {"perturbation", delta}, {"headlineChange", again.value().value("headline", 0.0) - r.value("headline", 0.0)},
                                         {"derivative", (again.value().value("headline", 0.0) - r.value("headline", 0.0)) / delta}});
            }
            row["inputSensitivity"] = inputSens;
            // --- capacity: distinguishable levels from the measured repeatability -------------------
            if (noise.value("computed", false)) {
                double range = 0.0;
                const computing::InformationRepresentation* outRep = op->outputs.empty() ? nullptr : design.representation(op->outputs[0]);
                if (outRep && outRep->minimum && outRep->maximum)
                    range = *outRep->maximum - *outRep->minimum;
                else
                    for (size_t i = 0; i < op->inputs.size(); ++i) {
                        const auto* info = design.representation(op->inputs[i]);
                        const double w = i < r["weights"].size() ? r["weights"][i]["realized"]["magnitude"].get<double>() : 1.0;
                        if (info && info->minimum && info->maximum)
                            range += w * (*info->maximum - *info->minimum);
                    }
                const double sigma = noise["repeatability"].get<double>();
                const auto levels = distinguishableLevels(range, sigma, request.targetErrorProbability);
                row["capacity"] = {{"range", range},
                                   {"noiseModel", "Gaussian with the measured repeatability (standard deviation " + std::to_string(sigma) + ")"},
                                   {"decision", "nearest level, levels equally spaced over the range"},
                                   {"targetErrorProbability", request.targetErrorProbability},
                                   {"levels", levels.levels},
                                   {"spacing", levels.spacing},
                                   {"errorProbability", levels.errorProbability},
                                   {"bitsPerReading", levels.bitsPerReading},
                                   {"dynamicRangeDb", sigma > 0.0 && range > 0.0 ? json(20.0 * std::log10(range / sigma)) : json()},
                                   {"note", "a practical figure from the simulated readout's repeatability; not a Shannon channel capacity and not measured on hardware"}};
            } else {
                row["capacity"] = {{"computed", false}, {"reason", "no measured repeatability for this operation"}};
            }
            // --- cost inside the system boundary ----------------------------------------------------
            const double tolerance = op->precision.tolerance > 0.0 ? op->precision.tolerance : 1e-3;
            double settling = 0.0, propagation = 0.0;
            if (m.backend == "mechanical.lumped-network" || m.backend == "acoustic.helmholtz-network")
                settling = settlingOf(m, tolerance);
            for (const auto& s : m.sources)
                for (const auto& p : m.points)
                    propagation = std::max(propagation, (s.position - p.position).norm() / m.medium.soundSpeed);
            double window = 0.0, sensorLatency = 0.0;
            size_t sensors = 0;
            for (const auto& ro : design.readouts)
                if (ro.device == m.device) {
                    window = std::max(window, ro.sampling.value("duration", 0.0));
                    for (const auto& s : ro.sensors) {
                        ++sensors;
                        if (s.parameters.contains("latency"))
                            sensorLatency = std::max(sensorLatency, s.parameters["latency"].value("value", 0.0));
                    }
                }
            const double latency = settling + propagation + window + sensorLatency;
            const double supplied = r.contains("energy") && r["energy"].contains("suppliedPower") ? r["energy"]["suppliedPower"].get<double>() : 0.0;
            json counted = json::array(), missing = json::array();
            double energy = supplied * latency;
            counted.push_back({{"component", "the physical network (supplied power x operation time)"}, {"energy", supplied * latency}, {"source", "computed by the backend"}});
            for (const auto& component : bench->boundary.included) {
                if (!bench->boundary.figures.contains(component)) {
                    missing.push_back(component);
                    continue;
                }
                const json& fig = bench->boundary.figures[component];
                const std::string unit = fig.value("unit", std::string());
                const double value = fig.value("value", 0.0);
                double joules = 0.0;
                if (auto e = convertUnit(value, unit, "J"); e)
                    joules = e.value();
                else if (auto p = convertUnit(value, unit, "W"); p)
                    joules = p.value() * latency;
                energy += joules;
                counted.push_back({{"component", component}, {"energy", joules}, {"source", fig.value("source", std::string())}});
            }
            // A comparison with a digital system only between equivalent boundaries (REQ-CHAT-20261128-168): the digital
            // figures state which components they cover, and the physical boundary covers the same ones (the computing
            // element itself - the network, or the processor - on each side). A passive network alone is never compared.
            json digital = bench->conditions.value("digitalSystem", json());
            json comparison;
            std::set<std::string> physicalSide(bench->boundary.included.begin(), bench->boundary.included.end()), digitalSide;
            physicalSide.erase("computation");
            if (digital.is_object() && digital.contains("boundary") && digital["boundary"].is_array())
                for (const auto& c : digital["boundary"])
                    if (c.is_string() && c.get<std::string>() != "computation")
                        digitalSide.insert(c.get<std::string>());
            const auto listOf = [](const std::set<std::string>& s) {
                std::string out;
                for (const auto& x : s)
                    out += (out.empty() ? "" : ", ") + x;
                return out.empty() ? std::string("nothing") : out;
            };
            std::string why;
            if (!digital.is_object() || !digital.contains("source"))
                why = "no digital system's figures (latency, power, source) are stated: no speed or energy comparison is made";
            else if (!missing.empty())
                why = "the boundary includes components without a figure: no energy or speed comparison is made";
            else if (physicalSide.empty())
                why = "the physical boundary counts the passive network alone: its energy is never compared with a digital system, whose figure includes "
                      "what drives, senses and digitizes it";
            else if (!digital.contains("boundary"))
                why = "the digital figures do not state the components they cover: equivalent boundaries cannot be established, no comparison is made";
            else if (physicalSide != digitalSide)
                why = "the boundaries are not equivalent - the physical side counts " + listOf(physicalSide) + ", the digital figures cover " +
                      listOf(digitalSide) + ": no comparison is made";
            if (why.empty()) {
                const double dLatency = digital.value("latency", 0.0), dPower = digital.value("power", 0.0);
                comparison = {{"made", true}, {"digitalLatency", dLatency}, {"digitalEnergy", dPower * dLatency}, {"source", digital["source"]},
                              {"boundary", listOf(physicalSide)},
                              {"latencyRatio", dLatency > 0.0 ? json(latency / dLatency) : json()},
                              {"throughputRatio", latency > 0.0 && dLatency > 0.0 ? json(dLatency / latency) : json()},
                              {"energyRatio", dPower * dLatency > 0.0 ? json(energy / (dPower * dLatency)) : json()},
                              {"note", "both inside equivalent boundaries; the digital figures are the stated ones, not measured here; a ratio is a comparison of "
                                       "these figures, not a claim that either system is better"}};
            } else {
                comparison = {{"made", false}, {"reason", why}};
            }
            json size;
            if (!m.points.empty()) {
                double extent = 0.0;
                for (const auto& s : m.sources)
                    for (const auto& p : m.points)
                        extent = std::max(extent, (s.position - p.position).norm());
                size = {{"largestDimension", extent}, {"unit", "m"}, {"basis", "the largest source-to-point distance"}};
            } else if (m.backend == "acoustic.helmholtz-network") {
                double volume = 0.0;
                for (const auto& n : design.device(m.device)->network.nodes) {
                    const json p = n.parameters;
                    if (n.kind == "acoustic-cavity")
                        volume += p["volume"].value("value", 0.0);
                    else if (n.kind == "helmholtz-resonator")
                        volume += kPi * std::pow(p["cavityRadius"].value("value", 0.0), 2) * p["cavityLength"].value("value", 0.0);
                }
                size = {{"cavityVolume", volume}, {"unit", "m^3"}, {"basis", "the sum of the cavities' volumes (necks and walls left out)"}};
            } else {
                size = {{"stated", false}, {"reason", "the lumped mechanical model has no geometry"}};
            }
            const computing::PhysicalComputingDevice* dev = design.device(m.device);
            size_t calibrations = 0;
            for (const auto& c : design.calibrations)
                calibrations += c.channels.size();
            row["cost"] = {{"latency", latency},
                           {"latencyParts", {{"settling", settling}, {"propagation", propagation}, {"readoutWindow", window}, {"sensorLatency", sensorLatency}}},
                           {"throughput", latency > 0.0 ? json(1.0 / latency) : json()},
                           {"energyPerOperation", energy},
                           {"energyCounted", counted},
                           {"boundaryIncluded", bench->boundary.included},
                           {"boundaryMissingFigures", missing},
                           {"boundaryComplete", missing.empty()},
                           {"size", size},
                           {"hardwareComplexity", {{"nodes", dev->network.nodes.size()}, {"couplings", dev->network.couplings.size()},
                                                   {"inputs", m.inputs.size()}, {"outputs", m.outputs.size()}, {"sensors", sensors},
                                                   {"converters", m.inputs.size() + m.outputs.size()}}},
                           {"calibrationBurden", {{"profiles", design.calibrations.size()}, {"channelCalibrations", calibrations},
                                                  {"timePerCalibration", window}}},
                           {"readoutOverhead", {{"sensors", sensors}, {"window", window}}},
                           {"digitalComparison", comparison},
                           {"conditions", bench->conditions},
                           {"note", "latency is the settling to the operation's tolerance, the propagation, the readout window and the sensors' latency; decoding time is not counted"}};
            results.push_back(row);
        }
    }
    // Reconfiguration overhead between consecutive configurations of one mechanical device.
    json reconfiguration = json::array();
    for (size_t i = 0; i + 1 < bench->configurations.size(); ++i) {
        TransitionOptions t;
        auto tr = simulateTransition(design, bench->configurations[i], bench->configurations[i + 1], t, job);
        if (tr)
            reconfiguration.push_back({{"from", bench->configurations[i]}, {"to", bench->configurations[i + 1]}, {"cost", tr.value()["cost"]}});
        else
            reconfiguration.push_back({{"from", bench->configurations[i]}, {"to", bench->configurations[i + 1]}, {"reason", tr.message()}});
    }
    // The numerical integrity of each configuration's model (REQ-CHAT-20261128-168), when asked.
    json integrity = json::object();
    if (request.integrity)
        for (const auto& configuration : bench->configurations) {
            IntegrityOptions io;
            io.model = request.model;
            io.sampleRateHz = request.sampleRateHz;
            for (const auto& opId : bench->operations)
                if (const auto* op = design.operation(opId))
                    for (const char* key : {"frequency", "centerFrequency"})
                        if (op->parameters.contains(key) && op->parameters[key].is_number() && !(io.frequencyHz > 0.0))
                            io.frequencyHz = op->parameters[key].get<double>();
            auto ir = checkNumericalIntegrity(design, configuration, io, nullptr, job);
            if (!ir) {
                integrity[configuration] = {{"computed", false}, {"reason", ir.message()}};
                continue;
            }
            json failed = json::array();
            for (const auto& c : ir.value()["checks"])
                if (c["status"] == "failed")
                    failed.push_back(c["id"]);
            integrity[configuration] = {{"computed", true}, {"fidelity", ir.value()["fidelity"]}, {"summary", ir.value()["summary"]},
                                        {"failed", failed}, {"checks", ir.value()["checks"]}, {"claims", ir.value()["claims"]}};
        }
    return json{{"format", kBenchmarkFormat},
                {"benchmark", bench->id},
                {"integrity", integrity},
                {"designKey", computing::contentKey(design)},
                {"conditions", bench->conditions},
                {"metrics", bench->metrics},
                {"repeats", repeats},
                {"seed", bench->seed},
                {"results", results},
                {"reconfiguration", reconfiguration},
                {"statement", "every figure is computed by the application's models or taken from a stated source; no physical computation here was measured on hardware"}};
}

Result<json> runBenchmark(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace, const BenchmarkRequest& request,
                          JobContext* job)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::BenchmarkDefinition* bench = nullptr;
    for (const auto& b : normalized.value().benchmarks)
        if (b.id == request.benchmark)
            bench = &b;
    if (!bench)
        return R::failure("the design has no benchmark '" + request.benchmark + "'");
    // A frequency-dependent material state is resolved at the benchmark's stated frequency only.
    const double frequencyHz = bench->conditions.value("frequencyHz", 0.0);
    auto resolved = resolveMaterialConfiguration(normalized.value(), workspace, frequencyHz);
    if (!resolved)
        return R::failure(resolved.message());
    BenchmarkRequest plain = request;
    plain.integrity = false;
    auto out = runBenchmark(resolved.value().design, plain, job);
    if (!out)
        return out;
    json r = out.take();
    const json& unresolved = resolved.value().unresolved;
    for (auto& row : r["results"]) {
        const std::string configuration = row.value("configuration", std::string());
        if (unresolved.contains(configuration)) {
            row["ran"] = false;
            row["reason"] = "its material state has no network here: " + unresolved[configuration].get<std::string>();
        } else if (resolved.value().materials.contains(configuration)) {
            row["materialState"] = resolved.value().materials[configuration];
        }
    }
    r["materialStates"] = resolved.value().materials;
    r["unresolved"] = unresolved;
    if (request.integrity) {
        json integrity = json::object();
        for (const auto& configuration : bench->configurations) {
            IntegrityOptions io;
            io.model = request.model;
            io.sampleRateHz = request.sampleRateHz;
            io.frequencyHz = frequencyHz;
            auto ir = checkNumericalIntegrity(normalized.value(), configuration, io, &workspace, job);
            integrity[configuration] = ir ? json({{"computed", true}, {"fidelity", ir.value()["fidelity"]}, {"summary", ir.value()["summary"]},
                                                  {"checks", ir.value()["checks"]}, {"claims", ir.value()["claims"]}})
                                          : json({{"computed", false}, {"reason", ir.message()}});
        }
        r["integrity"] = integrity;
    }
    return r;
}

}  // namespace resonant::coupling

