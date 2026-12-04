// Physical computing experiments in the laboratory (REQ-CHAT-20261128-151, RES-PHC-043..047, ADR-000259).
#include "coupling/ComputingExperiment.h"

#include "coupling/ComputingProgrammable.h"
#include "coupling/FpcmMechanisms.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingBackends.h"
#include "dsp/Spectrum.h"
#include "experiments/MeasurementRecord.h"
#include "laboratory/ExperimentalResonance.h"
#include "laboratory/Laboratory.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <random>
#include <set>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;
namespace ex = experiments;
namespace lab = laboratory;

namespace {

double num(const json& p, const char* name, double fallback = 0.0)
{
    if (!p.is_object() || !p.contains(name))
        return fallback;
    const json& v = p[name];
    if (v.is_number())
        return v.get<double>();
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    return fallback;
}

std::vector<double> listOf(const json& p, const char* name)
{
    if (!p.is_object() || !p.contains(name))
        return {};
    const json& v = p[name];
    const json& x = v.is_object() ? v.value("value", json()) : v;
    if (x.is_number())
        return {x.get<double>()};
    std::vector<double> out;
    if (x.is_array())
        for (const json& e : x)
            if (e.is_number())
                out.push_back(e.get<double>());
    return out;
}

// A number, or a normalized quantity {value, unit}.
bool numeric(const json& v)
{
    return v.is_number() || (v.is_object() && v.contains("value") && v["value"].is_number());
}

std::string unitOf(const std::string& quantity)
{
    const auto* k = computing::findKind(computing::CatalogSection::ChannelQuantity, quantity);
    return k ? k->extra.value("unit", std::string()) : std::string();
}

std::string fmt(double v)
{
    char b[40];
    std::snprintf(b, sizeof b, "%.9g", v);
    return b;
}

// Seeded Gaussian noise, zero outside [low, high] Hz, scaled to `rms` over n samples.
std::vector<double> bandNoise(size_t n, double fs, double low, double high, double rms, std::uint64_t seed)
{
    size_t m = 1;
    while (m < n)
        m <<= 1;
    std::mt19937_64 gen(seed);
    std::normal_distribution<double> g(0.0, 1.0);
    std::vector<std::complex<double>> x(m);
    for (auto& v : x)
        v = g(gen);
    dsp::fft(x);
    for (size_t k = 0; k < m; ++k) {
        const size_t j = k <= m / 2 ? k : m - k;
        const double f = static_cast<double>(j) * fs / static_cast<double>(m);
        if (f < low || f > high)
            x[k] = 0.0;
    }
    for (auto& v : x)
        v = std::conj(v);
    dsp::fft(x);  // the inverse up to the conjugate and 1/m, which the scaling below takes out
    std::vector<double> out(n);
    double s = 0.0;
    for (size_t i = 0; i < n; ++i) {
        out[i] = x[i].real();
        s += out[i] * out[i];
    }
    const double now = std::sqrt(s / static_cast<double>(std::max<size_t>(n, 1)));
    if (now > 0.0)
        for (double& v : out)
            v *= rms / now;
    return out;
}

const computing::ComputationalNode* nodeOf(const computing::PhysicalComputingDevice& dev, const std::string& id)
{
    for (const auto& n : dev.network.nodes)
        if (n.id == id)
            return &n;
    return nullptr;
}

const computing::PhysicalCoupling* couplingOf(const computing::PhysicalComputingDevice& dev, const std::string& id)
{
    for (const auto& c : dev.network.couplings)
        if (c.id == id)
            return &c;
    return nullptr;
}

ex::Quantity experimentQuantity(const std::string& q)
{
    if (q == "force")
        return ex::Quantity::Force;
    if (q == "displacement")
        return ex::Quantity::Displacement;
    if (q == "velocity")
        return ex::Quantity::Velocity;
    return ex::Quantity::Pressure;
}

const computing::Readout* readoutFor(const computing::PhysicalComputingDesign& d, const std::string& id, const std::string& device)
{
    for (const auto& r : d.readouts)
        if ((!id.empty() && r.id == id) || (id.empty() && r.device == device))
            return &r;
    return nullptr;
}

}  // namespace

// --- excitations ------------------------------------------------------------------------------------

Result<computing::SampledSignals> excitationSignals(const computing::PhysicalComputingDesign& source, std::string_view id, double fs, double duration)
{
    using R = Result<computing::SampledSignals>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& d = normalized.value();
    const computing::ExcitationProtocol* e = nullptr;
    for (const auto& x : d.excitations)
        if (x.id == id)
            e = &x;
    if (!e)
        return R::failure("the design has no excitation '" + std::string(id) + "'");
    const auto* dev = d.device(e->device);
    if (!dev)
        return R::failure("the excitation's device '" + e->device + "' does not exist");
    if (!(fs > 0.0) || !(duration > 0.0))
        return R::failure("an excitation needs a positive sample rate and duration");
    const size_t n = static_cast<size_t>(std::llround(fs * duration));
    const json& p = e->parameters;
    computing::SampledSignals out;
    out.sampleRateHz = fs;
    for (size_t c = 0; c < e->channels.size(); ++c) {
        const computing::InputChannel* in = nullptr;
        for (const auto& x : dev->network.inputs)
            if (x.id == e->channels[c])
                in = &x;
        if (!in)
            return R::failure("the excitation's channel '" + e->channels[c] + "' is not an input of the device");
        computing::ChannelSignal s;
        s.channel = in->id;
        s.quantity = in->quantity;
        s.unit = unitOf(in->quantity);
        s.samples.assign(n, 0.0);
        const double twoPi = 2.0 * std::numbers::pi;
        if (e->kind == "harmonic") {
            const double f = num(p, "frequency");
            const auto amps = listOf(p, "amplitudes"), phases = listOf(p, "phases");
            if (amps.empty())
                return R::failure("the harmonic excitation '" + e->id + "' states no amplitudes");
            const double a = amps[std::min(c, amps.size() - 1)], ph = phases.empty() ? 0.0 : phases[std::min(c, phases.size() - 1)];
            for (size_t i = 0; i < n; ++i)
                s.samples[i] = a * std::cos(twoPi * f * static_cast<double>(i) / fs + ph);
        } else if (e->kind == "multitone") {
            const auto f = listOf(p, "frequencies"), amps = listOf(p, "amplitudes");
            if (f.empty() || amps.empty())
                return R::failure("the multitone excitation '" + e->id + "' needs its frequencies and amplitudes");
            const double K = static_cast<double>(f.size());
            for (size_t k = 0; k < f.size(); ++k) {
                const double a = amps[std::min(k, amps.size() - 1)];
                const double kk = static_cast<double>(k + 1), ph = -std::numbers::pi * kk * (kk - 1.0) / K;
                for (size_t i = 0; i < n; ++i)
                    s.samples[i] += a * std::cos(twoPi * f[k] * static_cast<double>(i) / fs + ph);
            }
        } else if (e->kind == "sweep") {
            const double f0 = num(p, "startFrequency"), f1 = num(p, "stopFrequency"), T = num(p, "duration"), a = num(p, "amplitude", -1.0);
            if (a < 0.0)
                return R::failure("the sweep '" + e->id + "' states no amplitude");
            for (size_t i = 0; i < n; ++i) {
                const double t = static_cast<double>(i) / fs;
                if (t <= T)
                    s.samples[i] = a * std::cos(twoPi * (f0 * t + (f1 - f0) * t * t / (2.0 * T)));
            }
        } else if (e->kind == "noise") {
            const double rms = num(p, "rms"), low = num(p, "lowFrequency", 0.0), high = num(p, "highFrequency", fs / 2.0);
            const auto seed = static_cast<std::uint64_t>(num(p, "seed", 1.0));
            s.samples = bandNoise(n, fs, low, high, rms, seed + 7919u * c);
        } else {
            return R::failure("the excitation kind '" + e->kind + "' carries information: its signals are made by the encodings");
        }
        out.channels.push_back(std::move(s));
    }
    return out;
}

// --- parameters -------------------------------------------------------------------------------------

// The programmable elements' targets: "<element>.<parameter>" that a material state determines.
std::set<std::string> programmedTargets(const computing::PhysicalComputingDevice& dev)
{
    std::set<std::string> out;
    for (const auto& e : dev.programmableElements)
        out.insert(e.target + "." + e.parameter);
    return out;
}

Result<computing::PhysicalComputingDesign> withParameters(const computing::PhysicalComputingDesign& source, std::string_view configuration,
                                                          const std::map<std::string, double>& values)
{
    using R = Result<computing::PhysicalComputingDesign>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    computing::PhysicalComputingDesign d = normalized.take();
    computing::Configuration* cfg = nullptr;
    for (auto& c : d.configurations)
        if (c.identity.id == configuration)
            cfg = &c;
    if (!cfg)
        return R::failure("the design has no configuration '" + std::string(configuration) + "'");
    const auto* dev = d.device(cfg->device);
    if (!dev)
        return R::failure("the configuration's device does not exist");
    for (const auto& [key, value] : values) {
        const auto dot = key.find('.');
        if (dot == std::string::npos)
            return R::failure("a network parameter is '<element>.<parameter>': '" + key + "'");
        const std::string element = key.substr(0, dot), name = key.substr(dot + 1);
        if (programmedTargets(*dev).count(key))
            return R::failure("'" + key + "' is determined by the material state of a programmable element: its material parameters are estimated instead");
        // The value in the form of the one it replaces (a normalized parameter is {value, unit} in SI).
        const auto as = [&](const json& current) { return current.is_object() ? json{{"value", value}, {"unit", current.value("unit", std::string("1"))}} : json(value); };
        if (const auto* n = nodeOf(*dev, element)) {
            const json now = computing::effectiveNodeParameters(*dev, *cfg, n->id);
            if (!now.contains(name) || !numeric(now[name]))
                return R::failure("the node '" + element + "' has no numeric parameter '" + name + "'");
            cfg->nodeParameters[element][name] = as(now[name]);
        } else if (const auto* c = couplingOf(*dev, element)) {
            const json now = computing::effectiveCouplingParameters(*dev, *cfg, c->id);
            if (!now.contains(name) || !numeric(now[name]))
                return R::failure("the coupling '" + element + "' has no numeric parameter '" + name + "'");
            cfg->couplingParameters[element][name] = as(now[name]);
        } else {
            return R::failure("the device has no node or coupling '" + element + "'");
        }
    }
    return d;
}

const std::vector<std::string>& materialParameterNames()
{
    static const std::vector<std::string> names = {"youngsModulus", "d31", "eps33T"};
    return names;
}

Result<ParameterizedNetwork> parameterizedNetwork(const computing::PhysicalComputingDesign& source, std::string_view configuration,
                                                  const std::map<std::string, double>& values, const fpcm::Workspace* materials)
{
    using R = Result<ParameterizedNetwork>;
    std::map<std::string, double> network, material;
    for (const auto& [k, v] : values)
        (k.rfind("material:", 0) == 0 ? material : network)[k] = v;
    auto d = withParameters(source, configuration, network);
    if (!d)
        return R::failure(d.message());
    ParameterizedNetwork out;
    out.design = d.take();
    out.programmed = computing::hasMaterialConfiguration(out.design);
    if (!out.programmed) {
        if (!material.empty())
            return R::failure("the design has no material configuration: '" + material.begin()->first + "' is not one of its parameters");
        return out;
    }
    if (!materials)
        return R::failure("the design is programmed: it is computed with the project's field-programmable materials");
    fpcm::Workspace w = *materials;
    for (const auto& [k, v] : material) {
        const std::string rest = k.substr(9);
        const auto dot = rest.rfind('.');
        const std::string id = dot == std::string::npos ? rest : rest.substr(0, dot), name = dot == std::string::npos ? std::string() : rest.substr(dot + 1);
        fpcm::FieldResponsiveMaterial* m = nullptr;
        for (auto& x : w.materials)
            if (x.id == id)
                m = &x;
        if (!m)
            return R::failure("the project has no field-programmable material '" + id + "'");
        if (std::find(materialParameterNames().begin(), materialParameterNames().end(), name) == materialParameterNames().end())
            return R::failure("'" + name + "' is not a material parameter the laboratory estimates (youngsModulus, d31, eps33T)");
        matter::SourcedValue sv = m->parameters.count(name) ? m->parameters.at(name) : matter::SourcedValue{};
        sv.value = v;
        sv.unit = name == "youngsModulus" ? "Pa" : name == "d31" ? "C/N" : "1";
        sv.provenance = "assumed";
        sv.source = "a trial value of the laboratory's prediction";
        m->parameters[name] = sv;
    }
    out.materials = w;
    return out;
}

namespace {

// The network a model is built on: the design itself, or the network its materials resolve for a
// frequency-independent state.
Result<computing::PhysicalComputingDesign> networkOf(const ParameterizedNetwork& p, std::string_view configuration)
{
    using R = Result<computing::PhysicalComputingDesign>;
    if (!p.programmed)
        return p.design;
    auto resolved = resolveMaterialConfiguration(p.design, *p.materials, 0.0);
    if (!resolved)
        return R::failure(resolved.message());
    const std::string id(configuration);
    if (resolved.value().unresolved.contains(id))
        return R::failure("the configuration " + id + " has no frequency-independent network (" + resolved.value().unresolved[id].get<std::string>() + ")");
    return resolved.value().design;
}

}  // namespace

// --- synthetic acquisition ------------------------------------------------------------------------

Result<Acquisition> syntheticAcquisition(const computing::PhysicalComputingDesign& source, const AcquisitionSpec& spec, JobContext* job,
                                         const fpcm::Workspace* materials)
{
    using R = Result<Acquisition>;
    auto truth = parameterizedNetwork(source, spec.configuration, spec.truth, materials);
    if (!truth)
        return R::failure(truth.message());
    auto network = networkOf(truth.value(), spec.configuration);
    if (!network)
        return R::failure(network.message());
    const auto& d = network.value();
    const auto* cfg = d.configuration(spec.configuration);
    const auto* readout = readoutFor(d, spec.readout, cfg->device);
    if (!readout)
        return R::failure(spec.readout.empty() ? "the design has no readout of the device" : "the design has no readout '" + spec.readout + "'");
    const double fs = spec.sampleRateHz > 0.0 ? spec.sampleRateHz : num(readout->sampling, "rate");
    const double T = spec.duration > 0.0 ? spec.duration : num(readout->sampling, "duration");
    if (!(fs > 0.0) || !(T > 0.0))
        return R::failure("the acquisition needs a sample rate and a duration (from the request or the readout)");
    const double settle = std::max(0.0, spec.settle);
    auto model = buildComputingModel(d, spec.configuration);
    if (!model)
        return R::failure(model.message());
    const std::string backend = model.value().backend;
    const bool lumped = backend == "mechanical.lumped-network" || backend == "acoustic.helmholtz-network";
    if (spec.method == "transient" && !lumped)
        return R::failure("a transient acquisition integrates a lumped network in time (the " + backend + " backend is harmonic)");
    if (!lumped && backend != "acoustic.free-field")
        return R::failure("a synthetic acquisition needs the response at every line of the drive: the " + backend + " backend is too costly for it");
    const size_t n = static_cast<size_t>(std::llround(T * fs));
    Acquisition a;
    computing::SampledSignals physical;
    json balance;
    if (spec.method == "periodic") {
        if (n < 2 || (n & (n - 1)) != 0) {
            size_t m = 1;
            while (m < n)
                m <<= 1;
            return R::failure("a periodic acquisition is one period of a steady state: its length is a power of two samples (" + std::to_string(n) +
                              " is not; at " + fmt(fs) + " Hz " + fmt(static_cast<double>(m) / fs) + " s is)");
        }
        auto drive = excitationSignals(d, spec.excitation, fs, T);
        if (!drive)
            return R::failure(drive.message());
        const auto& m = model.value();
        std::vector<long> column;
        std::vector<std::vector<std::complex<double>>> X;
        double peak = 0.0;
        for (const auto& c : drive.value().channels) {
            const auto it = std::find(m.inputs.begin(), m.inputs.end(), c.channel);
            if (it == m.inputs.end())
                return R::failure("the drive's channel '" + c.channel + "' is not an active input of the configuration");
            column.push_back(it - m.inputs.begin());
            X.emplace_back(c.samples.begin(), c.samples.end());
            dsp::fft(X.back());
            for (const auto& v : X.back())
                peak = std::max(peak, std::abs(v));
        }
        for (const auto& x : X)
            if (std::abs(x[0]) > 1e-9 * peak)
                return R::failure("the drive has a static part, which the network's frequency response does not resolve");
        std::vector<size_t> bins;
        std::vector<double> freqs;
        for (size_t k = 1; k <= n / 2; ++k)
            for (const auto& x : X)
                if (std::abs(x[k]) > 1e-12 * peak) {
                    bins.push_back(k);
                    freqs.push_back(static_cast<double>(k) * fs / static_cast<double>(n));
                    break;
                }
        auto t = computingTransfer(m, freqs, job);
        if (!t)
            return R::failure(t.message());
        physical.sampleRateHz = fs;
        for (size_t o = 0; o < m.outputs.size(); ++o) {
            std::vector<std::complex<double>> Y(n, 0.0);
            for (size_t i = 0; i < bins.size(); ++i) {
                std::complex<double> y = 0.0;
                for (size_t c = 0; c < X.size(); ++c)
                    y += t.value().H[i](static_cast<long>(o), column[c]) * X[c][bins[i]];
                const size_t k = bins[i];
                if (k == n / 2) {
                    Y[k] = y.real();
                } else {
                    Y[k] = y;
                    Y[n - k] = std::conj(y);
                }
            }
            for (auto& v : Y)
                v = std::conj(v);
            dsp::fft(Y);  // the inverse: conjugate in, conjugate out, divided by n
            computing::ChannelSignal s;
            s.channel = m.outputs[o];
            s.quantity = m.outputQuantities[o];
            s.unit = m.outputUnits[o];
            for (const auto& v : Y)
                s.samples.push_back(v.real() / static_cast<double>(n));
            physical.channels.push_back(std::move(s));
        }
        // The power balance of the network at the drive's strongest lines: supplied = dissipated.
        std::vector<size_t> order(bins.size());
        for (size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::sort(order.begin(), order.end(), [&](size_t p, size_t q) { return std::abs(X[0][bins[p]]) > std::abs(X[0][bins[q]]); });
        double worst = 0.0;
        for (size_t j = 0; j < std::min<size_t>(16, order.size()); ++j) {
            computing::HarmonicSet hs;
            hs.frequencyHz = freqs[order[j]];
            for (size_t c = 0; c < X.size(); ++c)
                hs.channels.push_back({drive.value().channels[c].channel, 2.0 * X[c][bins[order[j]]] / static_cast<double>(n)});
            auto h = computingHarmonic(m, hs, job);
            if (!h)
                return R::failure(h.message());
            worst = std::max(worst, h.value().balanceResidual);
        }
        balance = {{"powerBalanceResidual", worst}, {"lines", std::min<size_t>(16, order.size())},
                   {"meaning", "the largest |supplied - dissipated| / supplied of the network at the drive's strongest lines"}};
        a.drive = drive.take();
    } else if (spec.method == "transient") {
        auto drive = excitationSignals(d, spec.excitation, fs, settle + T);
        if (!drive)
            return R::failure(drive.message());
        auto run = computingTransient(model.value(), drive.value(), settle + T, job);
        if (!run)
            return R::failure(run.message());
        const size_t skip = static_cast<size_t>(std::llround(settle * fs));
        auto crop = [&](computing::SampledSignals s) {
            for (auto& c : s.channels) {
                if (c.samples.size() < skip + n)
                    c.samples.resize(skip + n, 0.0);
                c.samples = std::vector<double>(c.samples.begin() + static_cast<long>(skip), c.samples.begin() + static_cast<long>(skip + n));
            }
            s.startTime = 0.0;
            return s;
        };
        a.drive = crop(drive.value());
        physical = crop(run.value().outputs);
        balance = {{"energyResidual", run.value().residual}, {"meaning", "the integrator's ledger: supplied = stored + dissipated, relative"}};
    } else {
        return R::failure("an acquisition is periodic or transient, not '" + spec.method + "'");
    }
    computing::Readout ro = *readout;  // the readout's sensors over this acquisition's rate and length
    ro.sampling["rate"] = fs;
    ro.sampling["duration"] = T;
    auto m = computing::measure(d, ro, physical, computing::DataLabel::Synthetic, spec.seed);
    if (!m)
        return R::failure(m.message());
    a.measurement = m.take();
    // The import file.
    std::set<std::string> quantities;
    for (const auto& c : a.drive.channels)
        quantities.insert(c.quantity);
    for (const auto& s : a.measurement.sensors)
        quantities.insert(s.quantity);
    std::string truthText;
    for (const auto& [k, v] : spec.truth)
        truthText += (truthText.empty() ? "" : ", ") + k + " = " + fmt(v);
    std::string kinds;
    for (const auto& s : readout->sensors)
        if (kinds.find(s.kind) == std::string::npos)
            kinds += (kinds.empty() ? "" : ", ") + s.kind;
    std::ostringstream csv;
    csv << "# provenance: synthetic\n";
    csv << "# note: generated by the application's " << model.value().backend << " model of design " << d.identity.id << ", configuration "
        << spec.configuration << ", driven by excitation " << spec.excitation << " and read through the sensor models of readout " << readout->id
        << " (" << spec.method << " response) - not a physical measurement\n";
    csv << "# generator: " << (truthText.empty() ? std::string("the design's nominal parameters") : "the design's parameters except " + truthText)
        << "; sensor noise seed " << spec.seed
        << (spec.method == "transient" ? "; " + fmt(settle) + " s driven before the record" : std::string("; one period of the steady state")) << "\n";
    if (quantities.size() == 1)
        csv << "# quantity: " << ex::toString(experimentQuantity(*quantities.begin())) << "\n";
    csv << "# instrument: modelled sensors (" << kinds << "); the drive columns are the excitation as applied\n";
    csv << "# excitation: " << spec.excitation << "\n";
    csv << "# design: " << d.identity.id << " (" << computing::contentKey(source) << "), configuration " << spec.configuration << "\n";
    if (truth.value().programmed)
        csv << "# materials: the network the configuration's material state programs, through the project's field-programmable materials\n";
    csv << "time [s]";
    for (const auto& c : a.drive.channels)
        csv << ", " << c.channel << " [" << c.unit << "]";
    for (const auto& s : a.measurement.sensors)
        csv << ", " << s.sensor << " [" << s.unit << "]";
    csv << "\n";
    for (size_t i = 0; i < n; ++i) {
        csv << fmt(static_cast<double>(i) / fs);
        for (const auto& c : a.drive.channels)
            csv << ", " << fmt(c.samples[i]);
        for (const auto& s : a.measurement.sensors)
            csv << ", " << fmt(i < s.values.size() ? s.values[i] : std::nan(""));
        csv << "\n";
    }
    a.csv = csv.str();
    a.record = {{"label", computing::toString(computing::DataLabel::Synthetic)},
                {"design", d.identity.id},
                {"designKey", computing::contentKey(source)},
                {"configuration", spec.configuration},
                {"excitation", spec.excitation},
                {"readout", readout->id},
                {"sampleRate", fs},
                {"duration", T},
                {"settle", settle},
                {"truth", spec.truth},
                {"seed", spec.seed},
                {"backend", model.value().backend},
                {"method", spec.method},
                {"balance", balance},
                {"fileName", spec.fileName},
                {"statement", "synthetic: generated with the stated parameters to exercise the workflow; not a measurement"}};
    if (truth.value().programmed) {
        json revisions = json::object();
        for (const auto& mat : truth.value().materials->materials)
            revisions[mat.id] = mat.revision();
        a.record["materials"] = {{"programmed", true}, {"revisions", revisions}};
    }
    return a;
}

// --- the laboratory model ---------------------------------------------------------------------------

Result<computing::PhysicalComputingDesign> storedDesign(const Project& project, const std::string& id)
{
    using R = Result<computing::PhysicalComputingDesign>;
    const json w = project.extensions.value("physical-computing", json::object());
    for (const json& d : w.value("designs", json::array()))
        if (d.value("id", std::string()) == id)
            return computing::designFromJson(d);
    return R::failure("the project has no physical computing design '" + id + "'");
}

LabModel computingLaboratoryModel()
{
    LabModel m;
    m.id = kComputingLabModel;
    m.title = "Physical computing network: transfer between two channels";
    m.domain = "general";
    m.observable = "the output channel per unit input (complex), e.g. cavity pressure per mouth pressure";
    m.axis = "frequency (Hz)";
    m.assumptions = "the design's backend model of the configuration (a lumped acoustic or mechanical network, or point sources in a free field); linear";
    m.complex = true;
    m.configuration = {"design", "configuration", "input", "output"};
    return m;
}

Result<std::vector<LabModelParameter>> computingNetworkParameters(const json& cfg, const Project& project)
{
    using R = Result<std::vector<LabModelParameter>>;
    auto stored = storedDesign(project, cfg.value("design", std::string()));
    if (!stored)
        return R::failure(stored.message());
    auto normalized = computing::normalizeDesign(stored.value());
    if (!normalized)
        return R::failure(normalized.message());
    const auto& d = normalized.value();
    const auto* c = d.configuration(cfg.value("configuration", std::string()));
    if (!c)
        return R::failure("the design has no configuration '" + cfg.value("configuration", std::string()) + "'");
    const auto* dev = d.device(c->device);
    std::vector<LabModelParameter> out;
    auto add = [&](const std::string& element, const std::string& kind, computing::CatalogSection section, const json& params, const std::string& what) {
        const auto* spec = computing::findKind(section, kind);
        for (const auto& [name, v] : params.items()) {
            if (!numeric(v))
                continue;
            std::string unit = "1", meaning;
            if (spec)
                for (const auto& ps : spec->parameters)
                    if (ps.name == name) {
                        unit = ps.unit;
                        meaning = ps.meaning;
                    }
            const double x = v.is_number() ? v.get<double>() : v["value"].get<double>();
            LabModelParameter p;
            p.id = element + "." + name;
            p.label = what + " " + element + ": " + name;
            p.unit = unit;
            p.meaning = meaning.empty() ? "a parameter of the " + kind : meaning;
            p.value = x;
            p.lower = x > 0.0 ? x / 10.0 : (x < 0.0 ? 10.0 * x : -1.0);
            p.upper = x > 0.0 ? 10.0 * x : (x < 0.0 ? x / 10.0 : 1.0);
            out.push_back(p);
        }
    };
    for (const auto& n : dev->network.nodes)
        add(n.id, n.kind, computing::CatalogSection::Node, computing::effectiveNodeParameters(*dev, *c, n.id), "node");
    for (const auto& k : dev->network.couplings)
        if (computing::couplingActive(*c, k.id))
            add(k.id, k.kind, computing::CatalogSection::Coupling, computing::effectiveCouplingParameters(*dev, *c, k.id), "coupling");
    // A programmed device (REQ-CHAT-20261128-172): its programmed parameters are the material state's,
    // never estimated; the material parameters of the mechanism that programs it are.
    if (!dev->programmableElements.empty()) {
        const auto targets = programmedTargets(*dev);
        std::erase_if(out, [&](const LabModelParameter& p) { return targets.count(p.id) > 0; });
        auto w = fpcm::workspaceOf(project);
        if (!w)
            return R::failure("the project's field-programmable materials cannot be read: " + w.message());
        std::set<std::string> seen;
        for (const auto& e : dev->programmableElements) {
            const fpcm::ProgrammableRegion* region = w.value().region(e.region);
            const fpcm::FieldResponsiveMaterial* m = region ? w.value().material(region->material) : nullptr;
            if (!m || !seen.insert(m->id).second)
                continue;
            auto k = fpcmPiezoConstants(*m);
            if (!k)
                return R::failure(k.message());
            const std::map<std::string, std::tuple<double, std::string, std::string>> values = {
                {"youngsModulus", {k.value().youngsModulus, "Pa", "the layer's Young's modulus at constant field, Y^E = 1 / s11^E"}},
                {"d31", {k.value().d31, "C/N", "the transverse piezoelectric coefficient d31"}},
                {"eps33T", {k.value().eps33T / 8.8541878128e-12, "1", "the relative permittivity at constant stress, eps33^T / eps0"}}};
            for (const auto& name : materialParameterNames()) {
                const auto& [x, unit, meaning] = values.at(name);
                LabModelParameter p;
                p.id = "material:" + m->id + "." + name;
                p.label = "material " + m->id + ": " + name;
                p.unit = unit;
                p.meaning = meaning + " of the field-programmable material " + m->id + " (it programs " + e.id + " through its material state)";
                p.value = x;
                p.lower = x > 0.0 ? 0.5 * x : 1.5 * x;
                p.upper = x > 0.0 ? 1.5 * x : 0.5 * x;
                out.push_back(p);
            }
        }
    }
    return out;
}

Result<Prediction> predictComputingNetwork(const json& cfg, const std::map<std::string, double>& parameters, const std::vector<double>& f,
                                           const Project& project, JobContext* job)
{
    using R = Result<Prediction>;
    auto stored = storedDesign(project, cfg.value("design", std::string()));
    if (!stored)
        return R::failure(stored.message());
    const std::string config = cfg.value("configuration", std::string());
    std::optional<fpcm::Workspace> materials;
    if (computing::hasMaterialConfiguration(stored.value())) {
        auto w = fpcm::workspaceOf(project);
        if (!w)
            return R::failure("the project's field-programmable materials cannot be read: " + w.message());
        materials = w.take();
    }
    auto pn = parameterizedNetwork(stored.value(), config, parameters, materials ? &*materials : nullptr);
    if (!pn)
        return R::failure(pn.message());
    const ParameterizedNetwork& net = pn.value();
    const computing::PhysicalComputingDesign* d = &net.design;
    // A programmed network: its channels from the network its materials resolve (at the first
    // frequency for a state that depends on it); its transfer through programmedTransfer.
    computing::PhysicalComputingDesign resolvedDesign;
    if (net.programmed) {
        auto resolved = resolveMaterialConfiguration(net.design, *net.materials, f.empty() ? 0.0 : f.front());
        if (!resolved)
            return R::failure(resolved.message());
        resolvedDesign = resolved.value().design;
        d = &resolvedDesign;
    }
    auto model = buildComputingModel(*d, config);
    if (!model)
        return R::failure(model.message());
    const auto& m = model.value();
    const auto in = std::find(m.inputs.begin(), m.inputs.end(), cfg.value("input", std::string()));
    const auto out = std::find(m.outputs.begin(), m.outputs.end(), cfg.value("output", std::string()));
    if (in == m.inputs.end())
        return R::failure("the configuration has no active input '" + cfg.value("input", std::string()) + "'");
    if (out == m.outputs.end())
        return R::failure("the configuration has no active output '" + cfg.value("output", std::string()) + "'");
    const long i = in - m.inputs.begin(), o = out - m.outputs.begin();
    if (m.inputQuantities[i] == "volume-velocity" || m.outputQuantities[o] == "volume-velocity")
        return R::failure("a volume velocity has no quantity of the experiment framework: compare pressures, forces or motions");
    std::vector<std::complex<double>> H;
    computing::ComputationRecord record;
    std::vector<std::string> warnings;
    if (net.programmed) {
        auto t = programmedTransfer(net.design, *net.materials, config, m.inputs[i], m.outputs[o], f, {}, job);
        if (!t)
            return R::failure(t.message());
        H = t.value().values;
        record = t.value().record;
    } else {
        auto t = computingTransfer(m, f, job);
        if (!t)
            return R::failure(t.message());
        for (const auto& h : t.value().H)
            H.push_back(h(o, i));
        record = t.value().record;
        warnings = t.value().warnings;
    }
    Prediction p;
    p.axis = f;
    p.complex = true;
    p.model = kComputingLabModel;
    p.solver = m.backend + " (" + m.record.modelFidelity + ")";
    p.axisQuantity = "frequency";
    p.axisUnit = "Hz";
    p.statesQuantity = true;
    p.quantity.quantity = experimentQuantity(m.outputQuantities[o]);
    p.quantity.per = experimentQuantity(m.inputQuantities[i]);
    p.unit = p.quantity.unit();
    p.values = H;
    p.details = {{"design", net.design.identity.id},
                 {"designKey", computing::contentKey(stored.value())},
                 {"configuration", config},
                 {"configurationKey", m.configurationKey},
                 {"input", m.inputs[i]},
                 {"output", m.outputs[o]},
                 {"record", computing::toJson(record)},
                 {"warnings", warnings},
                 {"assumptions", m.record.assumptions},
                 {"omits", m.record.omittedEffects}};
    if (net.programmed) {
        json revisions = json::object();
        for (const auto& mat : net.materials->materials)
            revisions[mat.id] = mat.revision();
        p.details["materials"] = {{"programmed", true}, {"revisions", revisions},
                                  {"note", "computed through the configuration's material state and the project's field-programmable materials"}};
    }
    return p;
}

// --- labels -----------------------------------------------------------------------------------------

computing::DataLabel datasetLabel(const ex::MeasurementRecord& r, const std::vector<ex::MeasurementRecord>& records)
{
    if (!r.history.empty() && !r.sourceIds.empty())
        for (const auto& s : records)
            if (s.id == r.sourceIds.front())
                return datasetLabel(s, records);
    if (r.acquisition.value("provenance", std::string()) == "synthetic")
        return computing::DataLabel::Synthetic;
    if (r.simulatedDevice)
        return computing::DataLabel::Simulated;
    if (r.acquisition.contains("source") && r.acquisition["source"].contains("file"))
        return computing::DataLabel::ImportedExperimental;
    return computing::DataLabel::LiveExperimental;
}

// --- the workflow -----------------------------------------------------------------------------------

Result<json> computingExperiment(const Project& project, const lab::Workspace& ws, const std::string& studyId, const std::vector<ex::MeasurementRecord>& records,
                                 const DatasetLoader& load, JobContext* job)
{
    using R = Result<json>;
    const lab::Study* study = ws.study(studyId);
    if (!study)
        return R::failure("there is no study '" + studyId + "'");
    const lab::ModelLink* link = nullptr;
    for (const auto& l : study->models)
        if (l.kind == "physical-computing-design")
            link = &l;
    if (!link)
        return R::failure("the study '" + studyId + "' links no physical computing design (model link kind physical-computing-design)");
    auto stored = storedDesign(project, link->id);
    if (!stored)
        return R::failure(stored.message());
    auto normalized = computing::normalizeDesign(stored.value());
    if (!normalized)
        return R::failure(normalized.message());
    const auto& d = normalized.value();
    const std::string config = study->conditions.value("configuration", d.configurations.empty() ? std::string() : d.configurations.front().identity.id);
    const auto* cfg = d.configuration(config);
    if (!cfg)
        return R::failure("the design has no configuration '" + config + "'");
    const auto* dev = d.device(cfg->device);
    auto recordOf = [&](const std::string& id) -> const ex::MeasurementRecord* {
        for (const auto& r : records)
            if (r.id == id)
                return &r;
        return nullptr;
    };
    auto label = [&](const ex::MeasurementRecord& r) { return std::string(computing::toString(datasetLabel(r, records))); };
    // The study's datasets and every dataset processed from them.
    std::vector<std::string> mine;
    for (const auto& u : study->datasets)
        mine.push_back(u.measurementId);
    for (bool grew = true; grew;) {
        grew = false;
        for (const auto& r : records)
            if (std::find(mine.begin(), mine.end(), r.id) == mine.end())
                for (const auto& s : r.sourceIds)
                    if (std::find(mine.begin(), mine.end(), s) != mine.end()) {
                        mine.push_back(r.id);
                        grew = true;
                        break;
                    }
    }
    auto roleOf = [&](const std::string& id) {
        for (const auto& u : study->datasets)
            if (u.measurementId == id)
                return std::string(lab::toString(u.role));
        return std::string("derived");
    };
    json steps = json::array();
    auto step = [&](const std::string& id, const std::string& title, bool done, json records_, const std::string& note) {
        steps.push_back({{"step", id}, {"title", title}, {"status", done ? "done" : "not done"}, {"records", std::move(records_)}, {"note", note}});
    };
    // 1. The network: the design at its linked revision, the model's modes in the configuration.
    const std::string now = currentRevision(project, *link);
    // A programmed configuration's modes are those of the network its materials resolve (REQ-CHAT-20261128-172).
    computing::PhysicalComputingDesign network = d;
    json materialState = json();
    if (!dev->programmableElements.empty()) {
        auto w = fpcm::workspaceOf(project);
        if (w)
            if (auto resolved = resolveMaterialConfiguration(d, w.value(), 0.0); resolved && !resolved.value().unresolved.contains(config)) {
                network = resolved.value().design;
                materialState = resolved.value().materials.value(config, json());
            }
    }
    auto model = buildComputingModel(network, config);
    json modes = json::array();
    std::vector<double> modeHz;
    if (model)
        if (auto ms = computingModes(model.value()))
            for (const auto& md : ms.value()) {
                modes.push_back({{"frequencyHz", md.frequencyHz}, {"quality", md.quality}});
                modeHz.push_back(md.frequencyHz);
            }
    json identified = json::array();
    std::vector<std::string> transfers;
    for (const auto& id : mine)
        if (const auto* r = recordOf(id); r && r->kind == ex::MeasurementKind::TransferFunction)
            transfers.push_back(id);
    for (const auto& id : transfers) {
        auto item = load(id);
        if (!item || !item.value().data.isComplex())
            continue;
        // Only where the estimate means something: the span where the coherence is at least 0.9.
        const auto& data = item.value().data;
        size_t lo = 0, hi = data.axis.size();
        if (data.auxiliary.size() == data.axis.size()) {
            lo = data.axis.size();
            hi = 0;
            for (size_t k = 0; k < data.axis.size(); ++k)
                if (data.auxiliary[k] >= 0.9) {
                    lo = std::min(lo, k);
                    hi = k + 1;
                }
            if (hi <= lo + 4) {
                identified.push_back({{"dataset", id}, {"label", label(*recordOf(id))}, {"reason", "the coherence is below 0.9 almost everywhere"}});
                continue;
            }
        }
        const std::vector<double> axis(data.axis.begin() + static_cast<long>(lo), data.axis.begin() + static_cast<long>(hi));
        const std::vector<std::complex<double>> values(data.complex.begin() + static_cast<long>(lo), data.complex.begin() + static_cast<long>(hi));
        lab::ResonanceOptions o;
        o.predictedHz = modeHz;
        o.mainsHz = 0.0;
        auto peaks = lab::resonancesFromResponse(axis, values, item.value().record.acquisition.value("phaseMeasured", true), o);
        if (!peaks) {
            identified.push_back({{"dataset", id}, {"label", label(*recordOf(id))}, {"band", {axis.front(), axis.back()}}, {"reason", peaks.message()}});
            continue;
        }
        json list = json::array();
        for (const auto& c : peaks.value()) {
            json e = {{"frequencyHz", c.frequencyHz}, {"frequencyUncertainty", c.frequencyUncertainty}, {"quality", c.quality}, {"classification", c.classification}};
            if (c.predictedIndex >= 0)
                e["model"] = {{"frequencyHz", c.predictedHz}, {"relativeDifference", (c.frequencyHz - c.predictedHz) / c.predictedHz}};
            list.push_back(e);
        }
        identified.push_back({{"dataset", id}, {"label", label(*recordOf(id))}, {"band", {axis.front(), axis.back()}}, {"resonances", list}});
    }
    step("network-identification", "Physical network identification", !identified.empty(),
         {{{"design", d.identity.id},
           {"linkedRevision", link->revision},
           {"currentRevision", now},
           {"stale", !link->revision.empty() && now != link->revision},
           {"configuration", config},
           {"backend", dev->backend},
           {"nodes", dev->network.nodes.size()},
           {"couplings", dev->network.couplings.size()},
           {"modelModes", modes},
           {"identified", identified},
           {"materialState", materialState}}},
         dev->programmableElements.empty() ? "the resonances found in each estimated transfer, matched to the model's modes"
                                           : "the resonances found in each estimated transfer, matched to the modes of the network the configuration's material "
                                             "state programs");
    // 2. Excitation, 3. sensors, 4. sensor calibration: the design's.
    json excitations = json::array();
    for (const auto& e : d.excitations)
        if (e.device == dev->identity.id)
            excitations.push_back({{"id", e.id}, {"kind", e.kind}, {"channels", e.channels}, {"parameters", e.parameters}});
    std::set<std::string> used;
    for (const auto& id : mine)
        if (const auto* r = recordOf(id))
            if (const json meta = r->acquisition.value("metadata", json::object()); meta.contains("excitation"))
                used.insert(meta["excitation"].get<std::string>());
    step("excitation", "Excitation signal definition", !excitations.empty(), {{{"excitations", excitations}, {"used", used}}},
         "the design's excitation protocols, and those the acquisitions name");
    json sensors = json::array();
    for (const auto& r : d.readouts)
        if (r.device == dev->identity.id)
            for (const auto& s : r.sensors)
                sensors.push_back({{"readout", r.id}, {"sensor", s.id}, {"channel", s.channel}, {"kind", s.kind}, {"parameters", s.parameters}});
    step("sensors", "Sensor configuration", !sensors.empty(), sensors, "the readouts' sensors and their models");
    json profiles = json::array();
    for (const auto& c : d.calibrations)
        profiles.push_back({{"id", c.id}, {"readout", c.readout}, {"channels", c.channels}});
    step("calibration", "Calibration", !profiles.empty(), profiles,
         profiles.empty() ? "no calibration profile: the readings are as calibrated as the sensor models make them" : "the readouts' calibration profiles");
    // 5. Acquisition: the datasets, their labels and their preserved sources.
    json acquired = json::array();
    for (const auto& u : study->datasets) {
        const auto* r = recordOf(u.measurementId);
        if (!r)
            continue;
        json e = {{"dataset", r->id}, {"role", std::string(lab::toString(u.role))}, {"label", label(*r)}, {"quantity", r->quantity.describe()}};
        if (r->acquisition.contains("source")) {
            const std::string sha = r->acquisition["source"].value("sha256", std::string());
            bool kept = false;
            for (const json& s : ws.sources)
                kept = kept || s.value("sha256", std::string()) == sha;
            e["source"] = {{"file", r->acquisition["source"].value("file", std::string())}, {"sha256", sha}, {"preserved", kept}};
        }
        acquired.push_back(e);
    }
    step("acquisition", "Measurement acquisition", !acquired.empty(), acquired,
         "imported files are kept with their checksum; a synthetic file says so in its header and is labelled synthetic");
    // 6. Transfer estimation.
    json tfs = json::array();
    for (const auto& id : transfers) {
        const auto* r = recordOf(id);
        tfs.push_back({{"dataset", id}, {"label", label(*r)}, {"sources", r->sourceIds}, {"quantity", r->quantity.describe()},
                       {"method", r->history.empty() ? std::string() : r->history.back().description}});
    }
    step("transfer-function-estimation", "Transfer-function estimation", !tfs.empty(), tfs, "H1 with its coherence from a response and its reference");
    // 7. Input-output comparison.
    json comparisons = json::array();
    for (const json& c : ws.comparisons)
        if (c.value("study", std::string()) == studyId)
            comparisons.push_back({{"id", c.value("id", std::string())}, {"kind", c.value("kind", std::string())}, {"verdict", c.value("verdict", json())},
                                   {"label", "comparison of " + std::string(computing::toString(computing::DataLabel::Simulated)) + " with measured"}});
    step("input-output-comparison", "Input/output comparison", !comparisons.empty(), comparisons, "the laboratory's comparisons of the study");
    // 8. Repeatability: repeated estimates of the same transfer.
    json repeat = json::array();
    for (size_t a = 0; a < transfers.size(); ++a)
        for (size_t b = a + 1; b < transfers.size(); ++b) {
            auto x = load(transfers[a]), y = load(transfers[b]);
            if (!x || !y || x.value().data.axis != y.value().data.axis || !(x.value().record.quantity == y.value().record.quantity))
                continue;
            double num2 = 0.0, den = 0.0, worst = 0.0;
            for (size_t k = 0; k < x.value().data.complex.size(); ++k) {
                const double coh = std::min(k < x.value().data.auxiliary.size() ? x.value().data.auxiliary[k] : 1.0,
                                            k < y.value().data.auxiliary.size() ? y.value().data.auxiliary[k] : 1.0);
                if (coh < 0.9)
                    continue;
                const auto diff = x.value().data.complex[k] - y.value().data.complex[k];
                num2 += std::norm(diff);
                den += 0.5 * (std::norm(x.value().data.complex[k]) + std::norm(y.value().data.complex[k]));
                worst = std::max(worst, std::abs(diff) / std::max(1e-300, 0.5 * (std::abs(x.value().data.complex[k]) + std::abs(y.value().data.complex[k]))));
            }
            if (den > 0.0)
                repeat.push_back({{"datasets", {transfers[a], transfers[b]}}, {"relativeRmsDifference", std::sqrt(num2 / den)}, {"worstRelativeDifference", worst},
                                  {"note", "on the frequencies where both coherences are at least 0.9"}});
        }
    step("repeatability", "Repeatability assessment", !repeat.empty(), repeat, "repeated estimates of one transfer compared with each other");
    // 9. Uncertainty, 10. model calibration, 11. independent validation.
    json uncertainty = json::array(), calibrations = json::array(), validations = json::array();
    std::set<std::string> calibrationIds;
    for (const json& c : ws.calibrations) {
        if (c.value("study", std::string()) != studyId || c.value("model", std::string()) != kComputingLabModel)
            continue;
        calibrationIds.insert(c.value("id", std::string()));
        json params = json::array();
        const json fitted = c.contains("result") ? c["result"].value("parameters", json::array()) : c.value("parameters", json::array());
        for (const json& p : fitted)
            params.push_back({{"id", p.value("id", std::string())}, {"estimate", p.value("estimate", json())}, {"standardError", p.value("standardError", json())},
                              {"identifiability", p.value("identifiability", json())}});
        calibrations.push_back({{"id", c.value("id", std::string())}, {"status", c.value("status", json())}, {"datasets", c.value("datasets", json::array())},
                                {"parameters", params}, {"label", computing::toString(computing::DataLabel::CalibratedModel)}});
        uncertainty.push_back({{"calibration", c.value("id", std::string())}, {"parameters", params}});
    }
    for (const auto& id : mine)
        if (const auto* r = recordOf(id))
            if (!r->uncertainty.components.empty())
                uncertainty.push_back({{"dataset", id}, {"budget", ex::toJson(r->uncertainty)}});
    for (const json& v : ws.validations) {
        if (!calibrationIds.count(v.value("calibration", std::string())))
            continue;
        std::vector<std::string> fitted;
        for (const json& c : ws.calibrations)
            if (c.value("id", std::string()) == v.value("calibration", std::string()))
                fitted = c.value("datasets", std::vector<std::string>());
        bool independent = true;
        for (const json& x : v.value("datasets", json::array()))
            independent = independent && std::find(fitted.begin(), fitted.end(), x.get<std::string>()) == fitted.end();
        const std::string status = v.value("status", std::string());
        validations.push_back({{"id", v.value("id", std::string())}, {"calibration", v.value("calibration", std::string())}, {"status", status},
                               {"datasets", v.value("datasets", json::array())}, {"independent", independent},
                               {"label", independent && status.rfind("validated", 0) == 0 ? computing::toString(computing::DataLabel::IndependentlyValidated)
                                                                                           : computing::toString(computing::DataLabel::CalibratedModel)}});
    }
    step("uncertainty", "Uncertainty estimation", !uncertainty.empty(), uncertainty, "the datasets' budgets and the calibrated parameters' standard uncertainties");
    step("model-calibration", "Model calibration", !calibrations.empty(), calibrations,
         "the laboratory's calibrations of the network model; the datasets are never changed, the design only by an explicit revision");
    step("independent-validation", "Independent validation", !validations.empty(), validations,
         "validations on datasets the calibration did not consume (the laboratory refuses the others)");
    json labels = json::array();
    for (const auto& id : mine)
        if (const auto* r = recordOf(id))
            labels.push_back({{"dataset", id}, {"role", roleOf(id)}, {"label", label(*r)}});
    size_t done = 0;
    for (const json& s : steps)
        done += s["status"] == "done";
    (void)job;
    return json{{"study", studyId},
                {"design", d.identity.id},
                {"configuration", config},
                {"steps", steps},
                {"done", done},
                {"of", steps.size()},
                {"labels", labels},
                {"labelMeanings", [] {
                     json m = json::object();
                     for (auto l : {computing::DataLabel::Synthetic, computing::DataLabel::Simulated, computing::DataLabel::ImportedExperimental,
                                    computing::DataLabel::LiveExperimental, computing::DataLabel::CalibratedModel, computing::DataLabel::IndependentlyValidated})
                         m[std::string(computing::toString(l))] = computing::meaningOf(l);
                     return m;
                 }()}};
}

// --- a calibration applied: new revisions beside the originals (REQ-CHAT-20261128-172) ---------------

Result<json> calibratedComputingRevision(const Project& project, const json& cal, const std::string& suffix, const std::string& date)
{
    using R = Result<json>;
    const json cfgSpec = cal.value("configuration", json::object());
    auto stored = storedDesign(project, cfgSpec.value("design", std::string()));
    if (!stored)
        return R::failure(stored.message());
    auto normalized = computing::normalizeDesign(stored.value());
    if (!normalized)
        return R::failure(normalized.message());
    computing::PhysicalComputingDesign d = normalized.take();
    const std::string configId = cfgSpec.value("configuration", std::string());
    const computing::Configuration* cfg = d.configuration(configId);
    if (!cfg)
        return R::failure("the design has no configuration '" + configId + "'");
    const computing::PhysicalComputingDevice* dev = d.device(cfg->device);
    const std::string how = "the laboratory calibration " + cal.value("id", std::string()) + " to " + cal.value("datasets", json::array()).dump() + " (" +
                            cal.value("method", std::string()) + ")";
    std::map<std::string, std::pair<double, double>> network;                            // "<element>.<parameter>" -> estimate, standard error
    std::map<std::string, std::map<std::string, std::pair<double, double>>> materials;  // material -> name -> estimate, standard error
    for (const json& p : cal.value("result", json::object()).value("parameters", json::array())) {
        const std::string id = p.value("id", std::string());
        const std::pair<double, double> v = {p.value("estimate", 0.0), p.value("standardError", 0.0)};
        if (id.rfind("material:", 0) == 0) {
            const std::string rest = id.substr(9);
            const auto dot = rest.rfind('.');
            if (dot == std::string::npos)
                return R::failure("'" + id + "' is not material:<material>.<name>");
            materials[rest.substr(0, dot)][rest.substr(dot + 1)] = v;
        } else {
            network[id] = v;
        }
    }
    if (network.empty() && materials.empty())
        return R::failure("the calibration estimated no parameter");
    std::map<std::string, double> values;
    for (const auto& [k, v] : network)
        values[k] = v.first;
    // The calibrated configuration: the measured one's values with the estimates (withParameters
    // refuses a parameter a material state determines).
    auto withEstimates = withParameters(d, configId, values);
    if (!withEstimates)
        return R::failure(withEstimates.message());
    computing::Configuration calibrated = *withEstimates.value().configuration(configId);
    calibrated.identity = computing::Identity{};
    calibrated.identity.id = configId + "-" + suffix;
    calibrated.identity.revision = 1;
    calibrated.name = (cfg->name.empty() ? configId : cfg->name) + " (calibrated " + date + ")";
    calibrated.description = "calibrated by " + how + "; the configuration " + configId + " is unchanged";
    calibrated.provenance.origin = "derived";
    calibrated.provenance.author = "laboratory";
    calibrated.provenance.created = date;
    calibrated.provenance.derivedFrom = {computing::configurationKey(d, *cfg)};
    calibrated.provenance.note = how;
    json out = {{"configuration", calibrated.identity.id}, {"from", configId}, {"materials", nullptr}, {"materialCopies", json::object()},
                {"regions", json::object()}, {"device", cfg->device}};
    if (!materials.empty()) {
        if (dev->programmableElements.empty())
            return R::failure("material parameters were estimated for a device without programmable elements");
        auto ws = fpcm::workspaceOf(project);
        if (!ws)
            return R::failure("the project's field-programmable materials cannot be read: " + ws.message());
        fpcm::Workspace w = ws.take();
        std::map<std::string, std::string> materialCopy, regionCopy;
        for (const auto& [id, fitted] : materials) {
            const fpcm::FieldResponsiveMaterial* original = w.material(id);
            if (!original)
                return R::failure("the project has no field-programmable material '" + id + "'");
            fpcm::FieldResponsiveMaterial copy = *original;
            copy.id = id + "-" + suffix;
            copy.name = (original->name.empty() ? id : original->name) + " (calibrated " + date + ")";
            copy.note = "calibrated copy of " + id + " by " + how + "; the original material is unchanged";
            for (const auto& [name, v] : fitted) {
                matter::SourcedValue sv;
                sv.value = v.first;
                sv.unit = name == "youngsModulus" ? "Pa" : name == "d31" ? "C/N" : "1";
                sv.provenance = "fitted";
                sv.source = "fitted by " + how;
                sv.uncertainty = v.second;
                copy.parameters[name] = sv;
            }
            if (w.material(copy.id))
                return R::failure("the material '" + copy.id + "' exists already");
            w.materials.push_back(copy);
            materialCopy[id] = copy.id;
            out["materialCopies"][id] = {{"id", copy.id}, {"revision", copy.revision()}};
        }
        // A region of each calibrated material for every region the device's elements are made of.
        computing::PhysicalComputingDevice device = *dev;
        device.identity = computing::Identity{};
        device.identity.id = dev->identity.id + "-" + suffix;
        device.identity.revision = 1;
        device.name = (dev->name.empty() ? dev->identity.id : dev->name) + " (calibrated " + date + ")";
        device.provenance.origin = "derived";
        device.provenance.created = date;
        device.provenance.derivedFrom = {computing::contentKey(*dev)};
        device.provenance.note = how;
        for (auto& e : device.programmableElements) {
            const fpcm::ProgrammableRegion* region = w.region(e.region);
            if (!region)
                return R::failure("the region '" + e.region + "' is not defined");
            if (!regionCopy.count(e.region)) {
                fpcm::ProgrammableRegion r = *region;
                r.id = e.region + "-" + suffix;
                r.name = (region->name.empty() ? e.region : region->name) + " (calibrated " + date + ")";
                if (materialCopy.count(region->material))
                    r.material = materialCopy.at(region->material);
                for (auto& el : r.electrodes)
                    el.region = r.id;
                if (w.region(r.id))
                    return R::failure("the region '" + r.id + "' exists already");
                w.regions.push_back(r);
                regionCopy[e.region] = r.id;
                out["regions"][e.region] = r.id;
            }
            const std::string newRegion = regionCopy.at(e.region);
            e.region = newRegion;
            e.materialRevision = w.material(w.region(newRegion)->material)->revision();
        }
        for (auto& s : calibrated.materialStates) {
            if (!regionCopy.count(s.region))
                continue;
            s.region = regionCopy.at(s.region);
            s.materialRevision = w.material(w.region(s.region)->material)->revision();
            if (!s.snapshot.empty())
                return R::failure("the configuration's material state is a snapshot of region " + s.region + ": a calibrated copy takes controls or shunts");
        }
        calibrated.device = device.identity.id;
        if (d.device(device.identity.id))
            return R::failure("the design has a device '" + device.identity.id + "' already");
        d.devices.push_back(device);
        out["device"] = device.identity.id;
        if (Status v = w.validate(); !v)
            return R::failure("the calibrated materials are not valid: " + v.message());
        out["materials"] = w.toJson();
        out["workspace"] = true;
        // The checks of the revised design against the materials it will be stored with.
        d.configurations.push_back(calibrated);
        const std::string previous = computing::contentKey(stored.value());
        d.identity.revision = stored.value().identity.revision + 1;
        d.identity.parentKey = previous;
        if (const auto issues = computing::validateDesign(d); !issues.empty())
            return R::failure("the calibrated revision is not valid: " + issues.front().path + ": " + issues.front().message);
        const auto report = computing::checkMaterialReferences(d, w);
        if (!report.ok())
            return R::failure("the calibrated revision's materials are not valid: " + report.issues.front().path + ": " + report.issues.front().message);
        out["design"] = computing::toJson(d);
        return out;
    }
    if (d.configuration(calibrated.identity.id))
        return R::failure("the design has a configuration '" + calibrated.identity.id + "' already");
    d.configurations.push_back(calibrated);
    const std::string previous = computing::contentKey(stored.value());
    d.identity.revision = stored.value().identity.revision + 1;
    d.identity.parentKey = previous;
    if (const auto issues = computing::validateDesign(d); !issues.empty())
        return R::failure("the calibrated revision is not valid: " + issues.front().path + ": " + issues.front().message);
    out["design"] = computing::toJson(d);
    return out;
}

}  // namespace resonant::coupling
