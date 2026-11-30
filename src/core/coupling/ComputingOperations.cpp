// Computational operations performed by physical networks (REQ-CHAT-20261128-145,
// RES-PHC-017..020, ADR-000259).
#include "coupling/ComputingOperations.h"

#include "coupling/ComputingNonlinear.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "computing/Encoding.h"
#include "computing/References.h"
#include "dsp/SpectralEstimation.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;
using computing::Complex;
using computing::ComputationClass;
using computing::DataLabel;

namespace {

constexpr double kPi = std::numbers::pi;

json cx(Complex z) { return {{"re", z.real()}, {"im", z.imag()}, {"magnitude", std::abs(z)}, {"phase", std::arg(z)}}; }

json metricsJson(const computing::ErrorMetrics& m)
{
    return {{"absoluteError", m.absoluteError}, {"relativeError", m.relativeError}, {"rmsError", m.rmsError}, {"relativeRms", m.relativeRms},
            {"amplitudeError", m.amplitudeError}, {"phaseError", m.phaseError}, {"correlation", m.correlation}, {"count", m.count}};
}

computing::ComputationRecord digitalRecord(const std::string& what)
{
    computing::ComputationRecord r;
    r.computation = ComputationClass::Digital;
    r.label = DataLabel::Reference;
    r.producedBy = "computing::References (" + what + ")";
    r.producedByVersion = computing::kReferencesVersion;
    r.assumptions = {"double-precision arithmetic on the encoded inputs; it predicts what the operation should give and performs no physical computation"};
    return r;
}

const computing::InformationEncoding* encodingFor(const computing::PhysicalComputingDesign& d, const std::string& representation, const std::string& device)
{
    for (const auto& e : d.encodings)
        if (e.representation == representation && e.device == device)
            return &e;
    return nullptr;
}

double paramValue(const json& p, const char* name, double fallback)
{
    if (!p.contains(name))
        return fallback;
    const json& v = p[name];
    if (v.is_number())
        return v.get<double>();
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    return fallback;
}
std::vector<double> paramList(const json& p, const char* name)
{
    std::vector<double> out;
    if (!p.contains(name))
        return out;
    const json& v = p[name].is_object() && p[name].contains("value") ? p[name]["value"] : p[name];
    if (v.is_array())
        for (const json& x : v)
            out.push_back(x.get<double>());
    return out;
}

size_t outputIndex(const ComputingModel& m, const std::string& requested)
{
    if (requested.empty())
        return 0;
    const auto it = std::find(m.outputs.begin(), m.outputs.end(), requested);
    return it == m.outputs.end() ? m.outputs.size() : static_cast<size_t>(it - m.outputs.begin());
}

std::vector<double> logGrid(double lo, double hi, int n)
{
    std::vector<double> f;
    for (int i = 0; i < n; ++i)
        f.push_back(lo * std::pow(hi / lo, static_cast<double>(i) / (n - 1)));
    return f;
}

// The band of a magnitude response around its largest value: the peak (parabolic in log f) and
// the -3 dB edges (linear interpolation of |H|^2); edges outside the grid are reported as missing.
struct Band {
    double peakHz = 0.0, peakGain = 0.0, lowerHz = 0.0, upperHz = 0.0;
    bool lowerFound = false, upperFound = false;
};
Band bandOf(const std::vector<double>& f, const std::vector<double>& mag)
{
    Band b;
    size_t k = static_cast<size_t>(std::max_element(mag.begin(), mag.end()) - mag.begin());
    b.peakHz = f[k];
    b.peakGain = mag[k];
    if (k > 0 && k + 1 < f.size()) {
        const double x0 = std::log(f[k - 1]), x1 = std::log(f[k]);
        const double y0 = mag[k - 1], y1 = mag[k], y2 = mag[k + 1];
        const double d = (y0 - 2.0 * y1 + y2);
        if (d < 0.0) {
            const double h = x1 - x0;
            const double off = 0.5 * h * (y0 - y2) / d;
            b.peakHz = std::exp(x1 + off);
            b.peakGain = y1 - 0.25 * (y0 - y2) * off / h;
        }
    }
    const double half = b.peakGain * b.peakGain / 2.0;
    for (size_t i = k; i > 0; --i)
        if (mag[i - 1] * mag[i - 1] <= half) {
            const double a = mag[i - 1] * mag[i - 1], c = mag[i] * mag[i];
            b.lowerHz = f[i - 1] + (f[i] - f[i - 1]) * (half - a) / (c - a);
            b.lowerFound = true;
            break;
        }
    for (size_t i = k; i + 1 < f.size(); ++i)
        if (mag[i + 1] * mag[i + 1] <= half) {
            const double a = mag[i] * mag[i], c = mag[i + 1] * mag[i + 1];
            b.upperHz = f[i] + (f[i + 1] - f[i]) * (a - half) / (a - c);
            b.upperFound = true;
            break;
        }
    return b;
}

// The band refined on the model itself: the peak by golden-section search between the grid
// points around the coarse peak, the -3 dB edges by bisection between the grid points that
// bracket them, so that the result does not depend on the grid's spacing.
Band refineBand(const ComputingModel& m, size_t row, const std::vector<double>& f, const Band& coarse, JobContext* job)
{
    auto gain = [&](double x) {
        auto t = computingTransfer(m, {x}, job);
        return t ? std::abs(t.value().H[0](static_cast<long>(row), 0)) : 0.0;
    };
    Band b = coarse;
    const size_t k = static_cast<size_t>(std::min_element(f.begin(), f.end(), [&](double a, double c) { return std::abs(a - coarse.peakHz) < std::abs(c - coarse.peakHz); }) - f.begin());
    double lo = f[k > 0 ? k - 1 : k], hi = f[std::min(k + 1, f.size() - 1)];
    const double g = (std::sqrt(5.0) - 1.0) / 2.0;
    double x1 = hi - g * (hi - lo), x2 = lo + g * (hi - lo), g1 = gain(x1), g2 = gain(x2);
    for (int it = 0; it < 80 && hi - lo > 1e-12 * hi; ++it) {
        if (g1 < g2) {
            lo = x1;
            x1 = x2;
            g1 = g2;
            x2 = lo + g * (hi - lo);
            g2 = gain(x2);
        } else {
            hi = x2;
            x2 = x1;
            g2 = g1;
            x1 = hi - g * (hi - lo);
            g1 = gain(x1);
        }
    }
    b.peakHz = 0.5 * (lo + hi);
    b.peakGain = gain(b.peakHz);
    const double half = b.peakGain / std::sqrt(2.0);
    auto edge = [&](double inside, double outside) {
        for (int it = 0; it < 80 && std::abs(outside - inside) > 1e-12 * inside; ++it) {
            const double mid = 0.5 * (inside + outside);
            (gain(mid) > half ? inside : outside) = mid;
        }
        return 0.5 * (inside + outside);
    };
    if (coarse.lowerFound) {
        double outside = coarse.lowerHz;
        while (outside > f.front() && gain(outside) > half)
            outside -= (b.peakHz - outside);
        b.lowerHz = edge(b.peakHz, std::max(outside, f.front()));
    }
    if (coarse.upperFound) {
        double outside = coarse.upperHz;
        while (outside < f.back() && gain(outside) > half)
            outside += (outside - b.peakHz);
        b.upperHz = edge(b.peakHz, std::min(outside, f.back()));
    }
    return b;
}

// The slowest decay of a lumped model's modes, for the settling time of time-domain runs.
double settlingTime(const ComputingModel& m)
{
    auto modes = computingModes(m);
    double tau = 0.0;
    if (modes)
        for (const auto& md : modes.value())
            if (md.decayRate > 0.0)
                tau = std::max(tau, 1.0 / md.decayRate);
    return tau;
}

std::vector<Complex> outputColumn(const TransferResult& t, size_t row, size_t col)
{
    std::vector<Complex> v;
    for (const auto& H : t.H)
        v.push_back(H(static_cast<long>(row), static_cast<long>(col)));
    return v;
}

// The longest window of at most `available` samples that holds a whole number of periods of
// every tone (so that the tones do not leak into each other's estimates); 0 when none is found.
size_t commonWindow(const std::vector<double>& tones, double fs, size_t available)
{
    for (size_t n = available; n > 0 && available - n < 200000; --n) {
        bool whole = true;
        for (double f : tones) {
            const double periods = f * static_cast<double>(n) / fs;
            whole = whole && std::abs(periods - std::round(periods)) < 1e-6 && periods >= 1.0;
        }
        if (whole)
            return n;
    }
    return 0;
}

// A tone measured over samples [first, first + count) of a record, its phase relative to t = 0.
Complex toneOf(const std::vector<double>& x, double fs, double f, size_t first, size_t count)
{
    first = std::min(first, x.size());
    count = std::min(count, x.size() - first);
    std::vector<double> seg(x.begin() + static_cast<std::ptrdiff_t>(first), x.begin() + static_cast<std::ptrdiff_t>(first + count));
    const Complex a = dsp::toneAmplitude(seg, fs, f, dsp::WindowKind::Rectangular);
    return a * std::polar(1.0, -2.0 * kPi * f * static_cast<double>(first) / fs);
}

computing::SampledSignals tonesOn(const std::string& channel, const std::string& quantity, const std::string& unit, const std::vector<double>& freqs,
                                  double amplitude, double fs, double duration)
{
    computing::SampledSignals s;
    s.sampleRateHz = fs;
    computing::ChannelSignal c{channel, quantity, unit, std::vector<double>(static_cast<size_t>(std::llround(duration * fs)), 0.0)};
    for (size_t n = 0; n < c.samples.size(); ++n)
        for (double f : freqs)
            c.samples[n] += amplitude * std::cos(2.0 * kPi * f * static_cast<double>(n) / fs);
    s.channels.push_back(std::move(c));
    return s;
}

// --- the operations ---------------------------------------------------------------------------

struct Context {
    const computing::PhysicalComputingDesign& design;
    const computing::ComputationalOperation& op;
    const OperationRequest& request;
    const ComputingModel& model;
    json params;  // the operation's normalized parameters
    JobContext* job = nullptr;
};

Result<json> combination(const Context& c)
{
    using R = Result<json>;
    const auto& d = c.design;
    const auto& m = c.model;
    const size_t out = outputIndex(m, c.request.outputChannel);
    if (out >= m.outputs.size())
        return R::failure("the configuration has no output '" + c.request.outputChannel + "'");
    std::vector<Complex> weights;
    if (c.op.kind == "cancellation") {
        weights = {1.0, -1.0};
    } else if (c.op.kind == "interference-combination") {
        weights.assign(c.op.inputs.size(), 1.0);
    } else {
        const auto re = paramList(c.params, "weights"), wr = paramList(c.params, "weightsReal"), wi = paramList(c.params, "weightsImaginary");
        for (size_t i = 0; i < c.op.inputs.size(); ++i) {
            if (!re.empty())
                weights.push_back(i < re.size() ? re[i] : 0.0);
            else
                weights.push_back(Complex(i < wr.size() ? wr[i] : 0.0, i < wi.size() ? wi[i] : 0.0));
        }
        if (re.empty() && wr.empty())
            return R::failure("a weighted combination states its weights");
    }
    // Encode every input on its channels (a common carrier).
    double carrier = 0.0;
    std::vector<computing::HarmonicSet> parts;
    std::vector<double> values;
    for (const auto& rep : c.op.inputs) {
        const computing::InformationEncoding* enc = encodingFor(d, rep, m.device);
        if (!enc)
            return R::failure("the input '" + rep + "' has no encoding on the device " + m.device);
        const auto it = c.request.inputs.find(rep);
        if (it == c.request.inputs.end() || it->second.empty())
            return R::failure("the request gives no value of the input '" + rep + "'");
        auto e = computing::encode(d, *enc, it->second, {c.request.sampleRateHz, 0.0});
        if (!e)
            return R::failure("input '" + rep + "': " + e.message());
        if (!e.value().steady)
            return R::failure("a combination needs steady carriers: '" + rep + "' is " + enc->kind + "-encoded");
        if (carrier > 0.0 && std::abs(e.value().harmonic.frequencyHz - carrier) > 1e-9 * carrier)
            return R::failure("the inputs of a coherent combination share one carrier frequency");
        carrier = e.value().harmonic.frequencyHz;
        parts.push_back(e.value().harmonic);
        values.push_back(it->second[0]);
        if (enc->kind != "amplitude")
            return R::failure("a combination decodes values on an amplitude scale: '" + rep + "' is " + enc->kind + "-encoded");
    }
    if (c.op.kind != "weighted-combination") {
        const double f = paramValue(c.params, "frequency", carrier);
        if (std::abs(f - carrier) > 1e-9 * f)
            return R::failure("the operation's frequency " + std::to_string(f) + " Hz is not the inputs' carrier " + std::to_string(carrier) + " Hz");
    }
    computing::HarmonicSet all;
    all.frequencyHz = carrier;
    for (const auto& p : parts)
        for (const auto& ch : p.channels) {
            auto it = std::find_if(all.channels.begin(), all.channels.end(), [&](const auto& x) { return x.channel == ch.channel; });
            if (it == all.channels.end())
                all.channels.push_back(ch);
            else
                it->amplitude += ch.amplitude;
        }
    auto combined = computingHarmonic(m, all, c.job);
    if (!combined)
        return R::failure(combined.message());
    // Each input alone: the field it makes at the output, and the physical weight it gets.
    std::vector<Complex> alone;
    for (const auto& p : parts) {
        auto h = computingHarmonic(m, p, c.job);
        if (!h)
            return R::failure(h.message());
        alone.push_back(h.value().outputs[out]);
    }
    const Complex y = combined.value().outputs[out];
    const computing::Superposition sup = computing::superpose(alone);
    // Decoded on the first input's scale: H_1 per unit value of input 1, so that a configuration
    // realizing the requested weights gives sum w_i v_i.
    const Complex unit1 = std::abs(values[0]) > 0.0 ? alone[0] / values[0] : Complex(0.0);
    json result;
    std::vector<Complex> realized;
    for (size_t i = 0; i < alone.size(); ++i) {
        const Complex per = std::abs(values[i]) > 0.0 ? alone[i] / values[i] : Complex(0.0);
        realized.push_back(std::abs(unit1) > 0.0 ? weights[0] * per / unit1 : Complex(0.0));
    }
    std::vector<Complex> v(values.begin(), values.end());
    const Complex reference = computing::weightedSum(weights, v);
    const Complex decoded = std::abs(unit1) > 0.0 ? weights[0] * y / unit1 : Complex(0.0);
    json weightsJson = json::array();
    for (size_t i = 0; i < weights.size(); ++i)
        weightsJson.push_back({{"input", c.op.inputs[i]}, {"requested", cx(weights[i])}, {"realized", cx(realized[i])}});
    result["weights"] = weightsJson;
    result["physical"] = {{"output", cx(y)},
                          {"outputChannel", m.outputs[out]},
                          {"outputUnit", m.outputUnits[out]},
                          {"decoded", cx(decoded)},
                          {"record", computing::toJson(m.record)}};
    result["intensity"] = {{"combinedFieldSquared", sup.combinedSquare},
                           {"sumOfPartsSquared", sup.sumOfSquares},
                           {"interferenceTerm", sup.interferenceTerm},
                           {"combinedRunSquared", std::norm(y)},
                           {"linearity", std::abs(y - sup.combined) / std::max(std::abs(y), 1e-300)},
                           {"note", "the intensity is that of the combined field |sum p_i|^2, never sum |p_i|^2; the combined run is checked against the sum of the single-input runs (linearity)"}};
    result["reference"] = {{"value", cx(reference)}, {"record", computing::toJson(digitalRecord("weightedSum"))}};
    const auto metrics = computing::compare(std::vector<Complex>{decoded}, std::vector<Complex>{reference});
    result["comparison"] = metricsJson(metrics);
    if (c.op.kind == "cancellation") {
        const double suppression = std::abs(alone[0]) > 0.0 ? 20.0 * std::log10(std::max(std::abs(y), 1e-300) / std::abs(alone[0])) : 0.0;
        result["suppressionDb"] = suppression;
        result["comparison"]["note"] = "a cancellation's reference is the anti-phase sum v1 - v2; the suppression is the combined output against the first input alone";
    }
    result["energy"] = {{"suppliedPower", combined.value().suppliedPower},
                        {"dissipated", combined.value().dissipated},
                        {"kineticEnergy", combined.value().kineticEnergy},
                        {"potentialEnergy", combined.value().potentialEnergy},
                        {"balanceResidual", combined.value().balanceResidual}};
    result["headline"] = std::abs(decoded);
    for (const auto& w : combined.value().warnings)
        result["warnings"].push_back(w);
    return result;
}

Result<json> filter(const Context& c, bool separation)
{
    using R = Result<json>;
    const auto& m = c.model;
    if (m.inputs.empty())
        return R::failure("the configuration has no input in use");
    std::vector<double> centres;
    double bandwidth = paramValue(c.params, "bandwidth", 0.0);
    if (separation) {
        centres = paramList(c.params, "bandCenters");
    } else {
        centres = {paramValue(c.params, "centerFrequency", 0.0)};
        const std::string type = c.params.value("filterType", std::string("band-pass"));
        if (type != "band-pass")
            return R::failure("the frequency-selective filter is executed as a band-pass here; '" + type + "' is not (its reference is the second-order band-pass)");
    }
    if (centres.empty() || !(centres.front() > 0.0))
        return R::failure("the operation states its centre frequency (or band centres)");
    const double lo = *std::min_element(centres.begin(), centres.end()), hi = *std::max_element(centres.begin(), centres.end());
    std::vector<double> grid = c.request.frequenciesHz.empty() ? logGrid(lo / 4.0, hi * 4.0, 801) : c.request.frequenciesHz;
    auto t = computingTransfer(m, grid, c.job);
    if (!t)
        return R::failure(t.message());
    json result;
    json outputs = json::array();
    std::vector<size_t> rows;
    if (separation)
        for (size_t r = 0; r < m.outputs.size(); ++r)
            rows.push_back(r);
    else {
        const size_t out = outputIndex(m, c.request.outputChannel);
        if (out >= m.outputs.size())
            return R::failure("the configuration has no output '" + c.request.outputChannel + "'");
        rows = {out};
    }
    std::vector<Band> bands;
    for (size_t r : rows) {
        const auto H = outputColumn(t.value(), r, 0);
        std::vector<double> mag;
        json samples = json::array();
        for (size_t i = 0; i < H.size(); ++i) {
            mag.push_back(std::abs(H[i]));
            samples.push_back({grid[i], H[i].real(), H[i].imag()});
        }
        const Band b = refineBand(m, r, grid, bandOf(grid, mag), c.job);
        bands.push_back(b);
        json o = {{"channel", m.outputs[r]},
                  {"unit", m.outputUnits[r] + " per " + m.inputUnits[0]},
                  {"peakHz", b.peakHz},
                  {"peakGain", b.peakGain},
                  {"lowerEdgeHz", b.lowerFound ? json(b.lowerHz) : json()},
                  {"upperEdgeHz", b.upperFound ? json(b.upperHz) : json()},
                  {"bandwidthHz", b.lowerFound && b.upperFound ? json(b.upperHz - b.lowerHz) : json()},
                  {"transfer", samples}};
        outputs.push_back(o);
    }
    result["physical"] = {{"outputs", outputs}, {"record", computing::toJson(m.record)}, {"frequencies", "Hz; transfer samples are [f, Re H, Im H]"}};
    const double tau = settlingTime(m);
    const double fs = c.request.sampleRateHz;
    if (!(fs > 2.5 * hi * 2.0))
        return R::failure("the sample rate " + std::to_string(fs) + " Hz is too low for tones up to " + std::to_string(2.0 * hi) + " Hz");
    if (!separation) {
        const double f0 = centres[0];
        const Band& b = bands[0];
        // The analytical reference over the same grid, against the normalized physical response.
        std::vector<Complex> phys, ref;
        const auto H = outputColumn(t.value(), rows[0], 0);
        const Complex atPeak = H[static_cast<size_t>(std::min_element(grid.begin(), grid.end(), [&](double a, double x) { return std::abs(a - b.peakHz) < std::abs(x - b.peakHz); }) - grid.begin())];
        for (size_t i = 0; i < grid.size(); ++i) {
            phys.push_back(std::abs(H[i]) / b.peakGain);
            ref.push_back(std::abs(computing::secondOrderBandPass(grid[i], f0, bandwidth > 0.0 ? bandwidth : f0 / 10.0)));
        }
        const auto metrics = computing::compare(phys, ref);
        result["reference"] = {{"kind", "second-order band-pass"},
                               {"centerHz", f0},
                               {"bandwidthHz", bandwidth},
                               {"record", computing::toJson(digitalRecord("secondOrderBandPass"))}};
        result["comparison"] = {{"centerErrorHz", b.peakHz - f0},
                                {"bandwidthErrorHz", b.lowerFound && b.upperFound ? json(b.upperHz - b.lowerHz - bandwidth) : json()},
                                {"magnitude", metricsJson(metrics)},
                                {"phaseAtPeak", std::arg(atPeak)}};
        // Stop-band attenuation at f0/2 and 2 f0 (from a dedicated evaluation).
        auto stop = computingTransfer(m, {f0 / 2.0, f0, 2.0 * f0}, c.job);
        if (stop) {
            const double g0 = std::abs(stop.value().H[1](static_cast<long>(rows[0]), 0));
            result["comparison"]["stopBand"] = {{"halfCenterDb", 20.0 * std::log10(std::abs(stop.value().H[0](static_cast<long>(rows[0]), 0)) / g0)},
                                                {"doubleCenterDb", 20.0 * std::log10(std::abs(stop.value().H[2](static_cast<long>(rows[0]), 0)) / g0)},
                                                {"referenceHalfCenterDb", 20.0 * std::log10(std::abs(computing::secondOrderBandPass(f0 / 2.0, f0, bandwidth)))},
                                                {"referenceDoubleCenterDb", 20.0 * std::log10(std::abs(computing::secondOrderBandPass(2.0 * f0, f0, bandwidth)))}};
        }
        result["headline"] = b.peakHz;
    }
    if (!c.request.timeDomain)
        return result;
    // The signal test: tones at the centres (and an octave either side for a filter) through the
    // network in time; the output tones read past the settling against the harmonic prediction
    // (the transient integrator against the phasor solution) and the band reference.
    std::vector<double> tones = centres;
    if (!separation)
        tones = {centres[0] / 2.0, centres[0], 2.0 * centres[0]};
    const double amplitude = 1.0;
    // Past 14 time constants the start-up transient is below 1e-6 of itself: the window reads the steady tones.
    const double duration = c.request.duration > 0.0 ? c.request.duration : 14.0 * tau + std::max(0.25, 40.0 / lo);
    const size_t first = static_cast<size_t>(std::llround(std::min(14.0 * tau, duration / 2.0) * fs));
    auto in = tonesOn(m.inputs[0], m.inputQuantities[0], m.inputUnits[0], tones, amplitude, fs, duration);
    auto tr = computingTransient(m, in, duration, c.job);
    if (!tr)
        return R::failure(tr.message());
    // The phasor prediction of the same model the integrator runs: a network whose resistances
    // depend on the frequency has them frozen at its reference frequency in the time domain.
    ComputingModel same = m;
    same.spec.damping = nullptr;
    auto predicted = computingTransfer(same, tones, c.job);
    if (!predicted)
        return R::failure(predicted.message());
    json signal = json::array();
    double worst = 0.0;
    const size_t samples = tr.value().outputs.channels.empty() ? 0 : tr.value().outputs.channels[0].samples.size();
    const size_t window = commonWindow(tones, fs, samples > first ? samples - first : 0);
    if (window == 0)
        return R::failure("the test tones have no common whole-period window in the record; choose band centres with a common divisor");
    for (size_t r : rows) {
        json per = json::array();
        double scaleOfOutput = 0.0;  // the output's largest tone: the errors are relative to it
        for (size_t k = 0; k < tones.size(); ++k)
            scaleOfOutput = std::max(scaleOfOutput, std::abs(predicted.value().H[k](static_cast<long>(r), 0)) * amplitude);
        for (size_t k = 0; k < tones.size(); ++k) {
            const Complex measured = toneOf(tr.value().outputs.channels[r].samples, fs, tones[k], first, window);
            const Complex expected = predicted.value().H[k](static_cast<long>(r), 0) * amplitude;
            worst = std::max(worst, std::abs(measured - expected) / std::max(scaleOfOutput, 1e-300));
            per.push_back({{"toneHz", tones[k]}, {"measured", cx(measured)}, {"harmonicPrediction", cx(expected)}});
        }
        signal.push_back({{"channel", m.outputs[r]}, {"tones", per}});
    }
    result["signalTest"] = {{"input", "synthetic test tones of amplitude 1 " + m.inputUnits[0] + " each (a generated signal)"},
                            {"sampleRateHz", fs},
                            {"duration", duration},
                            {"settlingSkipped", static_cast<double>(first) / fs},
                            {"analysisWindow", static_cast<double>(window) / fs},
                            {"interpolation", "the sampled tones drive the integrator linearly interpolated: their amplitude is low by about (pi f / fs)^2 / 3"},
                            {"outputs", signal},
                            {"transientAgainstHarmonic", worst},
                            {"transientAgainstHarmonicMeaning", "the largest difference of a measured tone from the phasor prediction of the same model (resistances frozen as in the time domain), relative to the output's largest tone"},
                            {"energy", {{"supplied", tr.value().supplied}, {"dissipated", tr.value().dissipated}, {"storedAtEnd", tr.value().stored},
                                        {"ledgerResidual", tr.value().residual}, {"byMechanism", tr.value().dissipatedByMechanism}}}};
    if (separation) {
        // The separation matrix: output r's power response at band k, normalized by its largest.
        json matrix = json::array();
        double crosstalk = -1e300;
        for (size_t r = 0; r < rows.size(); ++r) {
            json row = json::array();
            double best = 0.0;
            std::vector<double> p;
            for (size_t k = 0; k < tones.size(); ++k) {
                p.push_back(std::norm(predicted.value().H[k](static_cast<long>(r), 0)));
                best = std::max(best, p.back());
            }
            for (size_t k = 0; k < tones.size(); ++k)
                row.push_back(p[k] / best);
            matrix.push_back(row);
            // Crosstalk: the strongest other band against the output's own band (the diagonal when outputs follow the bands).
            if (r < tones.size())
                for (size_t k = 0; k < tones.size(); ++k)
                    if (k != r)
                        crosstalk = std::max(crosstalk, 10.0 * std::log10(p[k] / std::max(p[r], 1e-300)));
        }
        result["separation"] = {{"matrix", matrix}, {"crosstalkDb", crosstalk}, {"bands", centres},
                                {"note", "row r: output r's power response at each band centre, normalized to its largest; crosstalk compares output r's band r with the other bands"}};
        result["reference"] = {{"kind", "ideal band separation (identity matrix)"}, {"record", computing::toJson(digitalRecord("band energies"))}};
        result["headline"] = crosstalk;
    }
    return result;
}

Result<json> linearTransform(const Context& c)
{
    using R = Result<json>;
    const auto& m = c.model;
    std::vector<double> freqs = paramList(c.params, "frequencies");
    if (freqs.empty())
        return R::failure("a linear transform states its frequencies");
    auto t = computingTransfer(m, freqs, c.job);
    if (!t)
        return R::failure(t.message());
    json mats = json::array();
    for (size_t k = 0; k < freqs.size(); ++k) {
        json rows = json::array();
        for (long r = 0; r < t.value().H[k].rows(); ++r) {
            json row = json::array();
            for (long col = 0; col < t.value().H[k].cols(); ++col)
                row.push_back(cx(t.value().H[k](r, col)));
            rows.push_back(row);
        }
        mats.push_back({{"frequencyHz", freqs[k]}, {"H", rows}});
    }
    // The inputs (unit phasors when not given) through the physical model, and the same matrix applied numerically.
    Eigen::VectorXcd u = Eigen::VectorXcd::Ones(static_cast<long>(m.inputs.size()));
    computing::HarmonicSet set;
    set.frequencyHz = freqs[0];
    for (size_t i = 0; i < m.inputs.size(); ++i)
        set.channels.push_back({m.inputs[i], u(static_cast<long>(i))});
    auto h = computingHarmonic(m, set, c.job);
    if (!h)
        return R::failure(h.message());
    const Eigen::VectorXcd numeric = t.value().H[0] * u;
    std::vector<Complex> phys(h.value().outputs.begin(), h.value().outputs.end()), dig;
    for (long i = 0; i < numeric.size(); ++i)
        dig.push_back(numeric(i));
    json result;
    result["physical"] = {{"realizedMatrices", mats},
                          {"outputsForUnitInputs", json::array()},
                          {"record", computing::toJson(m.record)},
                          {"note", "the matrix the network realizes, computed by the backend's solver"}};
    for (const auto& z : phys)
        result["physical"]["outputsForUnitInputs"].push_back(cx(z));
    computing::ComputationRecord applied = digitalRecord("the realized matrix applied numerically to the inputs");
    result["reference"] = {{"outputs", json::array()}, {"record", computing::toJson(applied)},
                           {"note", "a numerically applied matrix: digital arithmetic, not propagation"}};
    for (const auto& z : dig)
        result["reference"]["outputs"].push_back(cx(z));
    result["comparison"] = metricsJson(computing::compare(phys, dig));
    result["energy"] = {{"suppliedPower", h.value().suppliedPower}, {"dissipated", h.value().dissipated}, {"balanceResidual", h.value().balanceResidual}};
    result["headline"] = std::abs(phys.empty() ? Complex(0.0) : phys[0]);
    return result;
}

Result<json> delayOrPhase(const Context& c)
{
    using R = Result<json>;
    const auto& m = c.model;
    const size_t out = outputIndex(m, c.request.outputChannel);
    if (out >= m.outputs.size() || m.inputs.empty())
        return R::failure("the operation needs an input and an output in use");
    json result;
    if (c.op.kind == "phase-shift") {
        const double f = paramValue(c.params, "frequency", 0.0), want = paramValue(c.params, "phase", 0.0);
        auto t = computingTransfer(m, {f}, c.job);
        if (!t)
            return R::failure(t.message());
        const Complex H = t.value().H[0](static_cast<long>(out), 0);
        result["physical"] = {{"phase", std::arg(H)}, {"gain", std::abs(H)}, {"record", computing::toJson(m.record)}};
        result["reference"] = {{"phase", want}, {"record", computing::toJson(digitalRecord("phase shift"))}};
        result["comparison"] = {{"phaseError", std::remainder(std::arg(H) - want, 2.0 * kPi)}};
        result["headline"] = std::arg(H);
        return result;
    }
    // Delay: the group delay -d phi / d w of the realized transfer, by a central difference, at the
    // frequency given (the request's first, or the device's band centre).
    const double want = paramValue(c.params, "delay", 0.0);
    const double f = c.request.frequenciesHz.empty() ? 1000.0 : c.request.frequenciesHz.front();
    const double df = f * 1e-3;
    auto t = computingTransfer(m, {f - df, f + df}, c.job);
    if (!t)
        return R::failure(t.message());
    const double dphi = std::remainder(std::arg(t.value().H[1](static_cast<long>(out), 0)) - std::arg(t.value().H[0](static_cast<long>(out), 0)), 2.0 * kPi);
    const double group = -dphi / (2.0 * kPi * 2.0 * df);
    result["physical"] = {{"groupDelay", group}, {"atHz", f}, {"record", computing::toJson(m.record)}};
    result["reference"] = {{"delay", want}, {"record", computing::toJson(digitalRecord("delay"))}};
    result["comparison"] = {{"delayError", group - want}, {"relativeError", want != 0.0 ? (group - want) / want : 0.0}};
    result["headline"] = group;
    return result;
}

// The impulse response of a lumped model to a unit impulse on the first input: the free response
// from the initial velocity M^-1 B e_0.
Result<computing::SampledSignals> impulseResponse(const ComputingModel& m, double fs, double duration, JobContext* job)
{
    using R = Result<computing::SampledSignals>;
    oscillators::TransientOptions o;
    o.duration = duration;
    o.samples = static_cast<int>(std::llround(duration * fs)) + 1;
    const Eigen::VectorXd v0 = m.network.M().ldlt().solve(m.spec.B.col(0));
    o.v0.assign(v0.data(), v0.data() + v0.size());
    auto modes = oscillators::naturalModes(m.network);
    double fmax = fs / 2.0;
    if (modes)
        for (const auto& md : modes.value())
            fmax = std::max(fmax, md.undampedHz);
    o.dt = std::min(1.0 / (40.0 * fmax), 1.0 / (8.0 * fs));
    auto rec = oscillators::integrate(m.network, o, job);
    if (!rec)
        return R::failure(rec.message());
    computing::SampledSignals h;
    h.sampleRateHz = fs;
    const size_t n = static_cast<size_t>(std::llround(duration * fs));
    for (size_t r = 0; r < m.outputs.size(); ++r) {
        computing::ChannelSignal ch{m.outputs[r], m.outputQuantities[r], m.outputUnits[r] + " per (" + m.inputUnits[0] + " s)", std::vector<double>(n, 0.0)};
        for (size_t k = 0; k < n; ++k) {
            const double tk = static_cast<double>(k) / fs;
            const auto& time = rec.value().time;
            const auto it = std::lower_bound(time.begin(), time.end(), tk);
            const size_t hi = std::min(static_cast<size_t>(it - time.begin()), time.size() - 1), lo = hi > 0 ? hi - 1 : 0;
            const double span = time[hi] - time[lo], fr = span > 0.0 ? (tk - time[lo]) / span : 0.0;
            double y = 0.0;
            for (long col = 0; col < m.spec.Cy.cols(); ++col)
                y += m.spec.Cy(static_cast<long>(r), col) *
                     ((1.0 - fr) * rec.value().displacement[static_cast<size_t>(col)][lo] + fr * rec.value().displacement[static_cast<size_t>(col)][hi]);
            ch.samples[k] = y;
        }
        h.channels.push_back(std::move(ch));
    }
    return h;
}

Result<json> convolution(const Context& c)
{
    using R = Result<json>;
    const auto& m = c.model;
    if (m.backend != "mechanical.lumped-network" && m.backend != "acoustic.helmholtz-network")
        return R::failure("a physical convolution is computed here for the lumped networks (their impulse response is the kernel)");
    const size_t out = outputIndex(m, c.request.outputChannel);
    if (out >= m.outputs.size() || m.inputs.empty())
        return R::failure("the operation needs an input and an output in use");
    if (m.spec.derivative[out] != 0)
        return R::failure("the convolution is formed for displacement or pressure outputs (a velocity's kernel contains the impulse itself)");
    const double fs = c.request.sampleRateHz;
    const auto it = c.request.inputs.find(c.op.inputs.empty() ? std::string() : c.op.inputs[0]);
    std::vector<double> x;
    if (it != c.request.inputs.end())
        x = it->second;
    const double tau = settlingTime(m);
    if (x.empty()) {
        // A synthetic test signal: a Hann-windowed two-tone burst, stated as generated.
        const size_t n = static_cast<size_t>(std::llround(std::max(0.05, 3.0 * tau) * fs));
        auto modes = computingModes(m);
        const double f1 = modes && !modes.value().empty() ? modes.value().front().frequencyHz : 100.0;
        for (size_t k = 0; k < n; ++k) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(k) / static_cast<double>(n - 1));
            x.push_back(w * (std::cos(2.0 * kPi * f1 * k / fs) + 0.5 * std::cos(2.0 * kPi * 1.7 * f1 * k / fs)));
        }
    }
    const double duration = static_cast<double>(x.size()) / fs + 6.0 * tau;
    x.resize(static_cast<size_t>(std::llround(duration * fs)), 0.0);
    computing::SampledSignals in;
    in.sampleRateHz = fs;
    in.channels.push_back({m.inputs[0], m.inputQuantities[0], m.inputUnits[0], x});
    auto tr = computingTransient(m, in, duration, c.job);
    if (!tr)
        return R::failure(tr.message());
    auto h = impulseResponse(m, fs, duration, c.job);
    if (!h)
        return R::failure(h.message());
    std::vector<double> y = computing::convolve(x, h.value().channels[out].samples, fs, true);
    y.resize(x.size());
    const std::vector<double>& phys = tr.value().outputs.channels[out].samples;
    const auto metrics = computing::compare(phys, y);
    json result;
    result["physical"] = {{"output", phys}, {"record", computing::toJson(m.record)}, {"sampleRateHz", fs}};
    result["kernel"] = {{"impulseResponse", h.value().channels[out].samples},
                        {"unit", h.value().channels[out].unit},
                        {"note", "the network's own impulse response, computed by the same model; the kernel is the network's, not one chosen at will"}};
    result["reference"] = {{"output", y}, {"record", computing::toJson(digitalRecord("convolve: the input with the network's impulse response"))}};
    result["comparison"] = metricsJson(metrics);
    result["validity"] = {"linear response (the network is linear)", "zero initial state", "the sample rate resolves the network's band",
                          "a rectangular-rule convolution integral: its error falls with 1/fs"};
    result["energy"] = {{"supplied", tr.value().supplied}, {"dissipated", tr.value().dissipated}, {"ledgerResidual", tr.value().residual}};
    result["headline"] = metrics.relativeRms;
    return result;
}

Result<json> correlation(const Context& c)
{
    using R = Result<json>;
    const auto& m = c.model;
    if (m.outputs.size() < 2)
        return R::failure("a correlation of physical measurements reads two outputs");
    const double fs = c.request.sampleRateHz;
    const double tau = settlingTime(m);
    const double duration = c.request.duration > 0.0 ? c.request.duration : std::max(0.2, 10.0 * tau);
    auto modes = computingModes(m);
    std::vector<double> tones;
    if (modes)
        for (const auto& md : modes.value())
            tones.push_back(md.frequencyHz);
    if (tones.empty())
        tones = {100.0};
    auto in = tonesOn(m.inputs[0], m.inputQuantities[0], m.inputUnits[0], tones, 1.0, fs, duration);
    auto tr = computingTransient(m, in, duration, c.job);
    if (!tr)
        return R::failure(tr.message());
    const double lag = paramValue(c.params, "maximumLag", 0.01);
    const auto r = computing::correlate(tr.value().outputs.channels[0].samples, tr.value().outputs.channels[1].samples, fs, lag);
    computing::ComputationRecord rec = m.record;
    rec.computation = ComputationClass::Hybrid;
    rec.hybridSplit = "the network's outputs are simulated physical responses; their correlation is computed digitally (digital analysis of physical measurements)";
    json result;
    result["physical"] = {{"outputs", {m.outputs[0], m.outputs[1]}}, {"record", computing::toJson(m.record)}};
    result["hybrid"] = {{"peakLag", r.peakLag}, {"lags", r.lags}, {"values", r.values}, {"record", computing::toJson(rec)}};
    result["note"] = "no physical correlator is claimed: the correlation is digital analysis of the physical outputs";
    result["headline"] = r.peakLag;
    return result;
}

Result<json> features(const Context& c)
{
    using R = Result<json>;
    const auto& m = c.model;
    auto modes = computingModes(m);
    if (!modes)
        return R::failure("feature extraction reads the response of a lumped network: " + modes.message());
    if (modes.value().empty())
        return R::failure("the network has no oscillating mode");
    const double fLo = modes.value().front().frequencyHz, fHi = modes.value().back().frequencyHz;
    const std::vector<double> grid = c.request.frequenciesHz.empty() ? logGrid(fLo / 3.0, fHi * 3.0, 2001) : c.request.frequenciesHz;
    auto t = computingTransfer(m, grid, c.job);
    if (!t)
        return R::failure(t.message());
    json result;
    json perOutput = json::array();
    std::vector<std::vector<size_t>> peaksOf(m.outputs.size());
    for (size_t r = 0; r < m.outputs.size(); ++r) {
        const auto H = outputColumn(t.value(), r, 0);
        json peaks = json::array();
        for (size_t i = 1; i + 1 < H.size(); ++i)
            if (std::abs(H[i]) > std::abs(H[i - 1]) && std::abs(H[i]) >= std::abs(H[i + 1])) {
                peaksOf[r].push_back(i);
                peaks.push_back({{"frequencyHz", grid[i]}, {"amplitude", std::abs(H[i])}, {"phase", std::arg(H[i])}});
            }
        // The spectral energy distribution of the impulse response: integral of |H|^2 df per band between the modes.
        json bands = json::array();
        std::vector<double> edges = {grid.front()};
        for (size_t k = 0; k + 1 < modes.value().size(); ++k)
            edges.push_back(std::sqrt(modes.value()[k].frequencyHz * modes.value()[k + 1].frequencyHz));
        edges.push_back(grid.back());
        double total = 0.0;
        std::vector<double> e(edges.size() - 1, 0.0);
        for (size_t i = 1; i < grid.size(); ++i) {
            const double p = 0.5 * (std::norm(H[i]) + std::norm(H[i - 1])) * (grid[i] - grid[i - 1]);
            total += p;
            for (size_t b = 0; b + 1 < edges.size(); ++b)
                if (grid[i] > edges[b] && grid[i] <= edges[b + 1])
                    e[b] += p;
        }
        for (size_t b = 0; b < e.size(); ++b)
            bands.push_back({{"fromHz", edges[b]}, {"toHz", edges[b + 1]}, {"fraction", total > 0.0 ? e[b] / total : 0.0}});
        json samples = json::array();
        for (size_t i = 0; i < H.size(); ++i)
            samples.push_back({grid[i], H[i].real(), H[i].imag()});
        perOutput.push_back({{"channel", m.outputs[r]}, {"peaks", peaks}, {"energyDistribution", bands}, {"transfer", samples}});
    }
    // Phase relations and channel ratios at each peak of the first output.
    json relations = json::array();
    if (m.outputs.size() > 1)
        for (size_t i : peaksOf[0]) {
            const Complex a = t.value().H[i](0, 0);
            json rel = {{"frequencyHz", grid[i]}};
            for (size_t r = 1; r < m.outputs.size(); ++r) {
                const Complex b = t.value().H[i](static_cast<long>(r), 0);
                rel[m.outputs[r]] = {{"ratio", std::abs(b) / std::max(std::abs(a), 1e-300)}, {"phase", std::arg(b / a)}};
            }
            relations.push_back(rel);
        }
    json modal = json::array();
    for (const auto& md : modes.value())
        modal.push_back({{"frequencyHz", md.frequencyHz}, {"decayRate", md.decayRate}, {"quality", md.quality}, {"participation", md.participation}});
    // The peaks found in the response against the model's eigenvalues (an independent method).
    double worst = 0.0;
    for (size_t i : peaksOf[0]) {
        double nearest = 1e300;
        for (const auto& md : modes.value())
            nearest = std::min(nearest, std::abs(grid[i] - md.undampedHz) / md.undampedHz);
        worst = std::max(worst, nearest);
    }
    result["physical"] = {{"outputs", perOutput}, {"relations", relations}, {"record", computing::toJson(m.record)},
                          {"note", "the transfer samples the features come from are kept with them"}};
    result["modes"] = modal;
    result["comparison"] = {{"peakAgainstEigenvalue", worst},
                            {"note", "each peak of the first output against the nearest undamped natural frequency of the model's eigenvalues (relative)"}};
    result["headline"] = peaksOf[0].empty() ? 0.0 : grid[peaksOf[0].front()];
    return result;
}

Result<json> dispatch(const Context& c)
{
    const std::string& k = c.op.kind;
    if (k == "weighted-combination" || k == "interference-combination" || k == "cancellation")
        return combination(c);
    if (k == "frequency-selective-filter")
        return filter(c, false);
    if (k == "band-separation")
        return filter(c, true);
    if (k == "linear-transform")
        return linearTransform(c);
    if (k == "delay" || k == "phase-shift")
        return delayOrPhase(c);
    if (k == "convolution")
        return convolution(c);
    if (k == "correlation")
        return correlation(c);
    if (k == "feature-extraction")
        return features(c);
    return Result<json>::failure("the operation kind '" + k + "' is not executed (its catalog status says when it is)");
}

}  // namespace

const std::vector<std::string>& executedOperations(std::string_view backend)
{
    static const std::vector<std::string> lumped = {"weighted-combination", "frequency-selective-filter", "band-separation", "linear-transform",
                                                    "phase-shift", "convolution", "correlation", "feature-extraction", "cancellation"};
    static const std::vector<std::string> field = {"interference-combination", "cancellation", "weighted-combination", "linear-transform", "delay",
                                                   "phase-shift"};
    static const std::vector<std::string> nonlinear = {"threshold", "hysteretic-memory"};
    static const std::vector<std::string> none;
    if (backend == "mechanical.nonlinear-network")
        return nonlinear;
    if (backend == "mechanical.lumped-network" || backend == "acoustic.helmholtz-network")
        return lumped;
    if (backend == "acoustic.free-field" || backend == "acoustic.fdtd")
        return field;
    return none;
}

Result<json> runComputingOperation(const computing::PhysicalComputingDesign& source, const OperationRequest& request, JobContext* job)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& design = normalized.value();
    const computing::ComputationalOperation* op = design.operation(request.operation);
    if (!op)
        return R::failure("the task has no operation '" + request.operation + "'");
    // A nonlinear network runs its own operations (REQ-CHAT-20261128-148).
    if (const computing::Configuration* cfg = design.configuration(request.configuration))
        if (const computing::PhysicalComputingDevice* dev = design.device(cfg->device); dev && dev->backend == "mechanical.nonlinear-network")
            return runNonlinearOperation(design, request, job);
    auto model = buildComputingModel(design, request.configuration, request.model);
    if (!model)
        return R::failure(model.message());
    const auto& executed = executedOperations(model.value().backend);
    if (std::find(executed.begin(), executed.end(), op->kind) == executed.end())
        return R::failure("the backend " + model.value().backend + " does not execute " + op->kind + "; nothing is substituted for it");
    Context c{design, *op, request, model.value(), op->parameters, job};
    auto r = dispatch(c);
    if (!r)
        return r;
    json out = r.take();
    out["format"] = kComputingRunFormat;
    out["operation"] = {{"id", op->id}, {"kind", op->kind}, {"parameters", op->parameters}};
    out["configuration"] = {{"id", model.value().configuration}, {"device", model.value().device}, {"backend", model.value().backend},
                            {"key", model.value().configurationKey}, {"designKey", model.value().designKey}};
    out["inputs"] = request.inputs;
    out["channels"] = {{"inputs", model.value().inputs}, {"outputs", model.value().outputs}, {"inputUnits", model.value().inputUnits},
                       {"outputUnits", model.value().outputUnits}};
    if (request.sensitivity) {
        // The normalized sensitivity of the headline to each numeric parameter of the device (+1 %).
        const double base = out.value("headline", 0.0);
        json sens = json::array();
        const computing::PhysicalComputingDevice* dev = design.device(model.value().device);
        const computing::Configuration* cfg = design.configuration(request.configuration);
        auto perturb = [&](bool node, const std::string& id, const std::string& name, const json& value) {
            computing::PhysicalComputingDesign changed = design;
            computing::Configuration* cc = nullptr;
            for (auto& x : changed.configurations)
                if (x.identity.id == cfg->identity.id)
                    cc = &x;
            json& table = node ? cc->nodeParameters : cc->couplingParameters;
            json v = value;
            v["value"] = value["value"].get<double>() * 1.01;
            table[id][name] = v;
            OperationRequest q = request;
            q.sensitivity = false;
            q.timeDomain = false;
            auto again = runComputingOperation(changed, q, job);
            if (!again)
                return;
            const double h = again.value().value("headline", 0.0);
            sens.push_back({{"parameter", (node ? "node:" : "coupling:") + id + "." + name},
                            {"normalized", base != 0.0 ? (h - base) / base / 0.01 : 0.0},
                            {"headline", h}});
        };
        for (const auto& n : dev->network.nodes) {
            const json params = computing::effectiveNodeParameters(*dev, *cfg, n.id);  // named: items() of a temporary would dangle
            for (const auto& [name, v] : params.items())
                if (v.is_object() && v.contains("value") && v["value"].is_number() && v["value"].get<double>() != 0.0)
                    perturb(true, n.id, name, v);
        }
        for (const auto& k : dev->network.couplings) {
            if (!computing::couplingActive(*cfg, k.id))
                continue;
            const json params = computing::effectiveCouplingParameters(*dev, *cfg, k.id);
            for (const auto& [name, v] : params.items())
                if (v.is_object() && v.contains("value") && v["value"].is_number() && v["value"].get<double>() != 0.0)
                    perturb(false, k.id, name, v);
        }
        out["sensitivity"] = {{"of", "the headline result"}, {"headline", base}, {"perturbation", 0.01}, {"parameters", sens}};
    }
    return out;
}

}  // namespace resonant::coupling
