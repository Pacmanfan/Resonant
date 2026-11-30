// Information encoding and decoding (REQ-CHAT-20261128-144, RES-PHC-007..009, ADR-000259).
#include "computing/Encoding.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "dsp/SpectralEstimation.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <sstream>

namespace resonant::computing {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

std::string num(double v)
{
    std::ostringstream s;
    s.precision(6);
    s << v;
    return s.str();
}

// A normalized parameter's value (or a plain number), or the fallback.
double valueOf(const json& params, const char* name, double fallback)
{
    if (!params.contains(name))
        return fallback;
    const json& p = params[name];
    if (p.is_number())
        return p.get<double>();
    if (p.is_object() && p.contains("value") && p["value"].is_number())
        return p["value"].get<double>();
    return fallback;
}
std::vector<double> listOf(const json& params, const char* name)
{
    std::vector<double> out;
    if (!params.contains(name))
        return out;
    const json& p = params[name];
    const json& v = p.is_object() && p.contains("value") ? p["value"] : p;
    if (v.is_array())
        for (const json& x : v)
            if (x.is_number())
                out.push_back(x.get<double>());
    return out;
}
bool flagOf(const json& params, const char* name, bool fallback)
{
    return params.contains(name) && params[name].is_boolean() ? params[name].get<bool>() : fallback;
}

std::string unitOfQuantity(std::string_view quantity)
{
    if (const KindSpec* q = findKind(CatalogSection::ChannelQuantity, quantity))
        return q->extra.value("unit", std::string("1"));
    return "1";
}

const InputChannel* inputChannel(const PhysicalComputingDevice& d, std::string_view id)
{
    for (const auto& c : d.network.inputs)
        if (c.id == id)
            return &c;
    return nullptr;
}

// The declared limit of the device's support for this encoding kind (normalized), if stated.
std::optional<double> supportLimit(const PhysicalComputingDevice& d, std::string_view kind, std::string_view channel, const char* name)
{
    for (const auto& s : d.encodings) {
        if (s.kind != kind || std::find(s.channels.begin(), s.channels.end(), channel) == s.channels.end())
            continue;
        const double v = valueOf(s.limits, name, std::nan(""));
        if (!std::isnan(v))
            return v;
    }
    const InputChannel* c = inputChannel(d, channel);
    if (c) {
        const double v = valueOf(c->limits, name, std::nan(""));
        if (!std::isnan(v))
            return v;
    }
    return std::nullopt;
}

struct Context {
    const PhysicalComputingDesign& design;
    const InformationEncoding& encoding;
    const InformationRepresentation* representation = nullptr;
    const PhysicalComputingDevice* device = nullptr;
    std::string quantity, unit;
    json params;
};

Result<Context> contextOf(const PhysicalComputingDesign& design, const InformationEncoding& encoding)
{
    using R = Result<Context>;
    Context c{design, encoding, nullptr, nullptr, {}, {}, json::object()};
    c.representation = design.representation(encoding.representation);
    if (!c.representation)
        return R::failure("the encoding '" + encoding.id + "' names the representation '" + encoding.representation + "', which the task does not have");
    c.device = design.device(encoding.device);
    if (!c.device)
        return R::failure("the encoding '" + encoding.id + "' names the device '" + encoding.device + "', which the design does not have");
    if (encoding.channels.empty())
        return R::failure("the encoding '" + encoding.id + "' names no channel");
    for (const auto& ch : encoding.channels) {
        const InputChannel* in = inputChannel(*c.device, ch);
        if (!in)
            return R::failure("'" + ch + "' is not an input channel of " + c.device->identity.id);
        c.quantity = in->quantity;
    }
    c.unit = unitOfQuantity(c.quantity);
    // The design's own validation decides whether this encoding is one the device declares.
    for (const auto& issue : validateDesign(design))
        if (issue.path.rfind("encodings[", 0) == 0 || issue.path.rfind("devices[", 0) == 0 || issue.path.rfind("task", 0) == 0)
            return R::failure("the design does not allow this encoding: " + issue.path + ": " + issue.message);
    const KindSpec* kind = findKind(CatalogSection::Encoding, encoding.kind);
    if (!kind)
        return R::failure("unknown encoding kind '" + encoding.kind + "'");
    auto p = normalizeParameters(*kind, encoding.parameters, "encoding " + encoding.id, {{"@channel", c.unit}});
    if (!p)
        return R::failure(p.message());
    c.params = p.take();
    return c;
}

Status checkValues(const InformationRepresentation& r, const std::vector<double>& values)
{
    if (static_cast<int>(values.size()) != r.length)
        return Status::failure("the representation '" + r.id + "' has " + std::to_string(r.length) + " element(s); " + std::to_string(values.size()) +
                               " value(s) were given");
    for (double v : values) {
        if (!std::isfinite(v))
            return Status::failure("a value to encode is not finite");
        if (r.minimum && v < *r.minimum)
            return Status::failure("the value " + num(v) + " is below the representation's minimum " + num(*r.minimum));
        if (r.maximum && v > *r.maximum)
            return Status::failure("the value " + num(v) + " is above the representation's maximum " + num(*r.maximum));
        if (r.kind == "symbols" && (std::floor(v) != v || v < 0 || v >= r.alphabet))
            return Status::failure("a symbol is an integer index below the alphabet size " + std::to_string(r.alphabet) + ", not " + num(v));
    }
    return Status::success();
}

// Carrier waveform helpers.
size_t samplesFor(double duration, double fs) { return static_cast<size_t>(std::llround(duration * fs)); }

Status nyquist(double f, double fs, const std::string& what)
{
    if (!(fs > 2.0 * f))
        return Status::failure("the sample rate " + num(fs) + " Hz does not resolve the " + what + " at " + num(f) + " Hz (it needs more than twice the frequency)");
    return Status::success();
}

Status inBand(const Context& c, std::string_view channel, double f, const std::string& what)
{
    if (auto lo = supportLimit(*c.device, c.encoding.kind, channel, "lowFrequency"); lo && f < *lo)
        return Status::failure("the " + what + " at " + num(f) + " Hz is below the band the device declares for " + c.encoding.kind + " encoding on '" +
                               std::string(channel) + "' (" + num(*lo) + " Hz)");
    if (auto hi = supportLimit(*c.device, c.encoding.kind, channel, "highFrequency"); hi && f > *hi)
        return Status::failure("the " + what + " at " + num(f) + " Hz is above the band the device declares for " + c.encoding.kind + " encoding on '" +
                               std::string(channel) + "' (" + num(*hi) + " Hz)");
    return Status::success();
}

// The analysis window of a record: from start, as many whole carrier periods as fit.
struct Window {
    size_t first = 0, count = 0;
};
Result<Window> carrierWindow(const SampledSignals& s, const ChannelSignal& ch, double f, const DecodeOptions& o)
{
    const double fs = s.sampleRateHz;
    const size_t first = static_cast<size_t>(std::max(0.0, std::round((o.analysisStart + o.delay) * fs)));
    if (first >= ch.samples.size())
        return Result<Window>::failure("the record of '" + ch.channel + "' ends before the analysis starts");
    const double available = static_cast<double>(ch.samples.size() - first) / fs;
    const double periods = std::floor(available * f + 1e-9);
    if (periods < 1.0)
        return Result<Window>::failure("the record of '" + ch.channel + "' holds less than one period of the carrier after the analysis start");
    const size_t count = std::min(ch.samples.size() - first, static_cast<size_t>(std::llround(periods / f * fs)));
    return Window{first, count};
}

std::complex<double> toneIn(const ChannelSignal& ch, const Window& w, double fs, double f)
{
    std::vector<double> seg(ch.samples.begin() + static_cast<std::ptrdiff_t>(w.first),
                            ch.samples.begin() + static_cast<std::ptrdiff_t>(w.first + w.count));
    return dsp::toneAmplitude(seg, fs, f, dsp::WindowKind::Rectangular);
}

double noiseVariance(const DecodeOptions& o) { return o.noiseRms * o.noiseRms + o.quantizationStep * o.quantizationStep / 12.0; }

std::complex<double> gainOf(const DecodeOptions& o, size_t i)
{
    return i < o.channelGains.size() ? o.channelGains[i] : std::complex<double>(1.0, 0.0);
}

// Symbol decisions from detection statistics.
void decide(const std::vector<double>& stats, DecodedOutput& out)
{
    size_t best = 0;
    for (size_t k = 1; k < stats.size(); ++k)
        if (stats[k] > stats[best])
            best = k;
    double second = 0.0;
    for (size_t k = 0; k < stats.size(); ++k)
        if (k != best)
            second = std::max(second, stats[k]);
    out.values.push_back(static_cast<double>(best));
    out.standardUncertainty.push_back(0.0);
    out.margins.push_back(stats[best] + second > 0.0 ? (stats[best] - second) / (stats[best] + second) : 0.0);
}

// --- encoders --------------------------------------------------------------------------------

struct Amplitude {
    double reference = 0.0, carrier = 0.0, fullScale = 1.0, lo = 0.0;
    bool isSigned = false;
};
Result<Amplitude> amplitudeRule(const Context& c)
{
    using R = Result<Amplitude>;
    Amplitude a;
    a.reference = valueOf(c.params, "referenceAmplitude", 0.0);
    a.carrier = valueOf(c.params, "carrierFrequency", 0.0);
    a.isSigned = flagOf(c.params, "signed", false);
    const auto& r = *c.representation;
    if (!r.minimum || !r.maximum)
        return R::failure("amplitude encoding needs the representation's range (minimum and maximum)");
    if (*r.minimum < 0.0 && !a.isSigned)
        return R::failure("the representation reaches " + num(*r.minimum) + ": a negative value needs signed amplitude encoding (a phase of pi)");
    a.lo = *r.minimum;
    a.fullScale = a.isSigned ? std::max(std::abs(*r.minimum), std::abs(*r.maximum)) : (*r.maximum - *r.minimum);
    if (!(a.fullScale > 0.0) || !(a.reference > 0.0))
        return R::failure("amplitude encoding needs a positive reference amplitude and range");
    // The dynamic range: the smallest step the representation asks for must stay above the floor.
    std::optional<double> dr;
    if (c.params.contains("dynamicRange"))
        dr = valueOf(c.params, "dynamicRange", 0.0);
    for (const auto& ch : c.encoding.channels)
        if (auto d = supportLimit(*c.device, "amplitude", ch, "dynamicRange"); d)
            dr = dr ? std::min(*dr, *d) : *d;
    if (dr && r.resolution > 0.0) {
        const double floor = a.reference * std::pow(10.0, -*dr / 20.0);
        const double step = a.reference * r.resolution / a.fullScale;
        if (step < floor)
            return R::failure("the resolution " + num(r.resolution) + " asks for an amplitude step of " + num(step) + " " + c.unit + ", below the floor " +
                              num(floor) + " of a " + num(*dr) + " dB dynamic range");
    }
    return a;
}

std::complex<double> amplitudePhasor(const Amplitude& a, double v)
{
    if (a.isSigned)
        return std::polar(a.reference * std::abs(v) / a.fullScale, v < 0.0 ? kPi : 0.0);
    return {a.reference * (v - a.lo) / a.fullScale, 0.0};
}

struct Phase {
    double carrier = 0.0, phi0 = 0.0, range = kPi, amplitude = 0.0, lo = 0.0, span = 1.0;
};
Result<Phase> phaseRule(const Context& c)
{
    using R = Result<Phase>;
    Phase p;
    p.carrier = valueOf(c.params, "carrierFrequency", 0.0);
    p.phi0 = valueOf(c.params, "referencePhase", 0.0);
    p.range = valueOf(c.params, "phaseRange", kPi);
    p.amplitude = valueOf(c.params, "amplitude", 0.0);
    const auto& r = *c.representation;
    if (!r.minimum || !r.maximum)
        return R::failure("phase encoding needs the representation's range (minimum and maximum)");
    if (!(p.range > 0.0) || p.range >= 2.0 * kPi - 1e-12)
        return R::failure("a phase range of " + num(p.range) + " rad is not below 2 pi: the extremes of the range would read as the same phase");
    if (!(p.amplitude > 0.0))
        return R::failure("phase encoding needs the carrier's amplitude");
    for (const auto& ch : c.encoding.channels)
        if (auto stab = supportLimit(*c.device, "phase", ch, "phaseStability"); stab && r.resolution > 0.0) {
            const double step = p.range * r.resolution / (*r.maximum - *r.minimum);
            if (step < 2.0 * *stab)
                return R::failure("the resolution " + num(r.resolution) + " asks for a phase step of " + num(step) + " rad; the channel '" + ch +
                                  "' holds its phase only to " + num(*stab) + " rad (a step needs at least twice that)");
        }
    p.lo = *r.minimum;
    p.span = *r.maximum - *r.minimum;
    return p;
}

double carrierDuration(double requested, double f)
{
    const double periods = requested > 0.0 ? std::max(1.0, std::round(requested * f)) : 32.0;
    return periods / f;
}

void addTone(ChannelSignal& ch, double fs, size_t offset, size_t n, std::complex<double> phasor, double f, const std::vector<double>* window = nullptr)
{
    if (ch.samples.size() < offset + n)
        ch.samples.resize(offset + n, 0.0);
    for (size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        const double w = window ? (*window)[i] : 1.0;
        ch.samples[offset + i] += w * std::abs(phasor) * std::cos(2.0 * kPi * f * t + std::arg(phasor));
    }
}

SampledSignals emptySignals(const Context& c, double fs)
{
    SampledSignals s;
    s.sampleRateHz = fs;
    for (const auto& ch : c.encoding.channels)
        s.channels.push_back({ch, c.quantity, c.unit, {}});
    return s;
}

std::vector<double> hann(size_t n)
{
    std::vector<double> w(n);
    for (size_t i = 0; i < n; ++i)
        w[i] = n > 1 ? 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n - 1)) : 1.0;
    return w;
}

}  // namespace

const ChannelSignal* SampledSignals::find(std::string_view channel) const
{
    for (const auto& c : channels)
        if (c.channel == channel)
            return &c;
    return nullptr;
}

double SampledSignals::duration() const
{
    size_t n = 0;
    for (const auto& c : channels)
        n = std::max(n, c.samples.size());
    return sampleRateHz > 0.0 ? static_cast<double>(n) / sampleRateHz : 0.0;
}

double noncoherentOrthogonalErrorProbability(int alphabet, double esOverN0)
{
    if (alphabet < 2)
        return 0.0;
    double p = 0.0, binomial = 1.0;  // C(M-1, n)
    const int m = alphabet - 1;
    for (int n = 1; n <= m; ++n) {
        binomial = binomial * (m - n + 1) / n;
        p += ((n % 2) ? 1.0 : -1.0) * binomial / (n + 1) * std::exp(-static_cast<double>(n) / (n + 1) * esOverN0);
    }
    return std::clamp(p, 0.0, 1.0);
}

Result<EncodedInput> encode(const PhysicalComputingDesign& design, const InformationEncoding& encoding, const std::vector<double>& values,
                            const EncodingTiming& timing)
{
    using R = Result<EncodedInput>;
    auto ctx = contextOf(design, encoding);
    if (!ctx)
        return R::failure(ctx.message());
    const Context& c = ctx.value();
    if (Status s = checkValues(*c.representation, values); !s)
        return R::failure(s.message());
    const double fs = timing.sampleRateHz;
    if (!(fs > 0.0))
        return R::failure("an encoding needs the sample rate of its waveforms");
    EncodedInput out;
    out.encoding = encoding.id;
    out.kind = encoding.kind;
    out.values = values;
    out.waveforms = emptySignals(c, fs);
    const std::string& kind = encoding.kind;

    if (kind == "amplitude" || kind == "phase") {
        if (values.size() > encoding.channels.size())
            return R::failure(kind + " encoding carries one value per channel: " + std::to_string(values.size()) + " values, " +
                              std::to_string(encoding.channels.size()) + " channel(s)");
        double carrier = 0.0;
        std::vector<std::complex<double>> phasors;
        if (kind == "amplitude") {
            auto a = amplitudeRule(c);
            if (!a)
                return R::failure(a.message());
            carrier = a.value().carrier;
            if (!(carrier > 0.0))
                return R::failure("an amplitude encoding needs its carrier frequency to make a waveform");
            for (double v : values)
                phasors.push_back(amplitudePhasor(a.value(), v));
        } else {
            auto p = phaseRule(c);
            if (!p)
                return R::failure(p.message());
            carrier = p.value().carrier;
            for (double v : values)
                phasors.push_back(std::polar(p.value().amplitude, p.value().phi0 + (v - p.value().lo) / p.value().span * p.value().range));
        }
        if (Status s = nyquist(carrier, fs, "carrier"); !s)
            return R::failure(s.message());
        for (const auto& ch : encoding.channels)
            if (Status s = inBand(c, ch, carrier, "carrier"); !s)
                return R::failure(s.message());
        const double duration = carrierDuration(timing.duration, carrier);
        const size_t n = samplesFor(duration, fs);
        out.steady = true;
        out.harmonic.frequencyHz = carrier;
        out.symbolDuration = duration;
        for (size_t i = 0; i < phasors.size(); ++i) {
            addTone(out.waveforms.channels[i], fs, 0, n, phasors[i], carrier);
            out.harmonic.channels.push_back({encoding.channels[i], phasors[i]});
        }
        for (size_t i = phasors.size(); i < encoding.channels.size(); ++i)
            out.waveforms.channels[i].samples.assign(n, 0.0);
        out.notes.push_back(std::to_string(static_cast<long long>(std::llround(duration * carrier))) + " carrier periods of " + num(carrier) + " Hz");
        return out;
    }

    if (kind == "frequency") {
        if (c.representation->kind != "symbols")
            return R::failure("frequency encoding carries symbols: the representation '" + c.representation->id + "' is " + c.representation->kind);
        if (encoding.channels.size() != 1)
            return R::failure("frequency encoding sends its tones on one channel");
        const std::vector<double> f = listOf(c.params, "frequencies");
        const double T = valueOf(c.params, "toneDuration", 0.0);
        const double amplitude = valueOf(c.params, "amplitude", 0.0);
        if (static_cast<int>(f.size()) != c.representation->alphabet)
            return R::failure("frequency encoding needs one frequency per symbol: " + std::to_string(f.size()) + " for an alphabet of " +
                              std::to_string(c.representation->alphabet));
        if (!(T > 0.0) || !(amplitude > 0.0))
            return R::failure("frequency encoding needs the tone duration and the tones' amplitude");
        std::vector<double> sorted = f;
        std::sort(sorted.begin(), sorted.end());
        double spacing = std::numeric_limits<double>::infinity();
        for (size_t i = 1; i < sorted.size(); ++i)
            spacing = std::min(spacing, sorted[i] - sorted[i - 1]);
        if (spacing < 1.0 / T - 1e-9)
            return R::failure("tones " + num(spacing) + " Hz apart cannot be told apart in " + num(T) + " s: a record of that length resolves " + num(1.0 / T) +
                              " Hz (lengthen the tones or spread them)");
        if (auto res = supportLimit(*c.device, "frequency", encoding.channels[0], "frequencyResolution"); res && spacing < *res)
            return R::failure("tones " + num(spacing) + " Hz apart are closer than the frequency resolution " + num(*res) + " Hz the device declares");
        for (double fk : f) {
            if (Status s = nyquist(fk, fs, "tone"); !s)
                return R::failure(s.message());
            if (Status s = inBand(c, encoding.channels[0], fk, "tone"); !s)
                return R::failure(s.message());
            const double cycles = fk * T;
            if (std::abs(cycles - std::round(cycles)) > 1e-6)
                out.notes.push_back("the tone at " + num(fk) + " Hz does not hold a whole number of periods in " + num(T) +
                                    " s: tones are not exactly orthogonal and leak into each other's statistics");
        }
        const size_t n = samplesFor(T, fs);
        for (size_t i = 0; i < values.size(); ++i)
            addTone(out.waveforms.channels[0], fs, i * n, n, {amplitude, 0.0}, f[static_cast<size_t>(values[i])]);
        out.symbolDuration = static_cast<double>(n) / fs;
        return out;
    }

    if (kind == "time") {
        if (c.representation->kind != "symbols")
            return R::failure("time-domain encoding carries symbols: the representation '" + c.representation->id + "' is " + c.representation->kind);
        if (encoding.channels.size() != 1)
            return R::failure("time-domain encoding sends its pulses on one channel");
        const double slot = valueOf(c.params, "slotDuration", 0.0), pulse = valueOf(c.params, "pulseDuration", 0.0);
        const double carrier = valueOf(c.params, "carrierFrequency", 0.0), amplitude = valueOf(c.params, "amplitude", 0.0);
        if (!(carrier > 0.0) || !(amplitude > 0.0))
            return R::failure("time-domain encoding needs the pulses' carrier frequency and amplitude");
        if (pulse > slot)
            return R::failure("a pulse of " + num(pulse) + " s does not fit its slot of " + num(slot) + " s: pulses would overlap");
        if (carrier * pulse < 1.0)
            return R::failure("a pulse of " + num(pulse) + " s holds less than one period of its " + num(carrier) + " Hz carrier");
        const double halfBand = 2.0 / pulse;  // the Hann pulse's main lobe
        if (Status s = nyquist(carrier + halfBand, fs, "pulse's band edge"); !s)
            return R::failure(s.message());
        if (Status s = inBand(c, encoding.channels[0], carrier - halfBand, "lower edge of the pulse's band"); !s)
            return R::failure(s.message());
        if (Status s = inBand(c, encoding.channels[0], carrier + halfBand, "upper edge of the pulse's band"); !s)
            return R::failure(s.message());
        if (auto res = supportLimit(*c.device, "time", encoding.channels[0], "timeResolution"); res && slot < *res)
            return R::failure("slots of " + num(slot) + " s are shorter than the time resolution " + num(*res) + " s the device declares");
        const size_t ns = samplesFor(slot, fs), np = samplesFor(pulse, fs);
        const int m = c.representation->alphabet;
        const std::vector<double> w = hann(np);
        for (size_t i = 0; i < values.size(); ++i) {
            const size_t frame = i * static_cast<size_t>(m) * ns;
            out.waveforms.channels[0].samples.resize(frame + static_cast<size_t>(m) * ns, 0.0);
            addTone(out.waveforms.channels[0], fs, frame + static_cast<size_t>(values[i]) * ns, np, {amplitude, 0.0}, carrier, &w);
        }
        out.symbolDuration = static_cast<double>(static_cast<size_t>(m) * ns) / fs;
        return out;
    }

    if (kind == "spatial") {
        if (c.representation->kind != "symbols" || c.representation->length != 1)
            return R::failure("spatial encoding carries one symbol: the channel that is excited");
        if (c.representation->alphabet != static_cast<int>(encoding.channels.size()))
            return R::failure("spatial encoding needs one channel per symbol: " + std::to_string(encoding.channels.size()) + " channels for an alphabet of " +
                              std::to_string(c.representation->alphabet));
        const double carrier = valueOf(c.params, "carrierFrequency", 0.0), amplitude = valueOf(c.params, "amplitude", 0.0);
        if (!(carrier > 0.0) || !(amplitude > 0.0))
            return R::failure("spatial encoding needs the carrier frequency and amplitude of the excitation");
        if (Status s = nyquist(carrier, fs, "carrier"); !s)
            return R::failure(s.message());
        const double duration = carrierDuration(timing.duration, carrier);
        const size_t n = samplesFor(duration, fs);
        out.steady = true;
        out.harmonic.frequencyHz = carrier;
        out.symbolDuration = duration;
        for (size_t i = 0; i < encoding.channels.size(); ++i) {
            const bool on = static_cast<size_t>(values[0]) == i;
            out.waveforms.channels[i].samples.assign(n, 0.0);
            if (on)
                addTone(out.waveforms.channels[i], fs, 0, n, {amplitude, 0.0}, carrier);
            out.harmonic.channels.push_back({encoding.channels[i], on ? std::complex<double>(amplitude, 0.0) : std::complex<double>()});
        }
        return out;
    }

    if (kind == "multichannel") {
        const json components = c.params.value("components", json::object());
        if (static_cast<int>(encoding.channels.size()) != c.representation->length)
            return R::failure("multi-channel encoding carries component i on channel i: " + std::to_string(encoding.channels.size()) + " channels for " +
                              std::to_string(c.representation->length) + " components");
        double duration = 0.0;
        for (size_t i = 0; i < encoding.channels.size(); ++i) {
            const std::string& ch = encoding.channels[i];
            if (!components.contains(ch) || !components[ch].is_string())
                return R::failure("multi-channel encoding names the component encoding of the channel '" + ch + "' (components)");
            const std::string id = components[ch].get<std::string>();
            const auto it = std::find_if(design.encodings.begin(), design.encodings.end(), [&](const InformationEncoding& e) { return e.id == id; });
            if (it == design.encodings.end() || (it->kind != "amplitude" && it->kind != "phase") || it->channels != std::vector<std::string>{ch})
                return R::failure("the component encoding '" + id + "' of '" + ch + "' is an amplitude or phase encoding of that channel alone");
            const InformationRepresentation* rep = design.representation(it->representation);
            if (!rep || rep->length != 1)
                return R::failure("the component encoding '" + id + "' encodes a scalar");
            auto part = encode(design, *it, {values[i]}, timing);
            if (!part)
                return R::failure("component " + std::to_string(i) + ": " + part.message());
            out.waveforms.channels[i].samples = part.value().waveforms.channels[0].samples;
            out.harmonic.channels.push_back(part.value().harmonic.channels[0]);
            if (i > 0 && part.value().harmonic.frequencyHz != out.harmonic.frequencyHz)
                out.notes.push_back("the components have different carriers: there is no single harmonic form");
            out.harmonic.frequencyHz = part.value().harmonic.frequencyHz;
            duration = std::max(duration, part.value().symbolDuration);
        }
        out.steady = std::none_of(out.notes.begin(), out.notes.end(), [](const std::string& n) { return n.find("different carriers") != std::string::npos; });
        out.symbolDuration = duration;
        return out;
    }
    return R::failure("the encoding kind '" + kind + "' has no encoder");
}

Result<DecodedOutput> decode(const PhysicalComputingDesign& design, const InformationEncoding& encoding, const SampledSignals& measured,
                             const DecodeOptions& o)
{
    using R = Result<DecodedOutput>;
    auto ctx = contextOf(design, encoding);
    if (!ctx)
        return R::failure(ctx.message());
    const Context& c = ctx.value();
    const double fs = measured.sampleRateHz;
    if (!(fs > 0.0))
        return R::failure("the measurement has no sample rate");
    DecodedOutput out;
    out.encoding = encoding.id;
    out.kind = encoding.kind;
    const double variance = noiseVariance(o);
    auto readName = [&](size_t i) { return i < o.readChannels.size() ? o.readChannels[i] : (i < encoding.channels.size() ? encoding.channels[i] : std::string()); };
    auto channelAt = [&](size_t i) -> const ChannelSignal* { return measured.find(readName(i)); };
    const std::string& kind = encoding.kind;

    if (kind == "amplitude" || kind == "phase") {
        std::optional<Amplitude> a;
        std::optional<Phase> p;
        double carrier = 0.0;
        if (kind == "amplitude") {
            auto r = amplitudeRule(c);
            if (!r)
                return R::failure(r.message());
            a = r.value();
            carrier = a->carrier;
        } else {
            auto r = phaseRule(c);
            if (!r)
                return R::failure(r.message());
            p = r.value();
            carrier = p->carrier;
        }
        for (size_t i = 0; i < static_cast<size_t>(c.representation->length); ++i) {
            const ChannelSignal* ch = channelAt(i);
            if (!ch)
                return R::failure("the measurement has no record of the channel '" + readName(i) + "'");
            auto w = carrierWindow(measured, *ch, carrier, o);
            if (!w)
                return R::failure(w.message());
            // The phase relative to the excitation clock: a window starting at sample `first` of a
            // record delayed by `delay` reads the carrier's phase advanced by 2 pi f (first / fs - delay);
            // that advance and the record's reference-phase offset are taken out.
            const double start = static_cast<double>(w.value().first) / fs - o.delay;
            std::complex<double> A = toneIn(*ch, w.value(), fs, carrier) * std::polar(1.0, -2.0 * kPi * carrier * start - o.referencePhase);
            A /= gainOf(o, i);
            out.measuredAmplitudes.push_back(A);
            const double n = static_cast<double>(w.value().count);
            const double sigmaA = std::sqrt(2.0 * variance / n) / std::abs(gainOf(o, i));  // per quadrature, rectangular window
            // Sampling jitter: the error -A w delta sin(theta) of each reading projects onto the
            // amplitude with variance (A w sigma)^2 / 2N and onto the phase with 1.5 (w sigma)^2 / N.
            const double omegaJ = 2.0 * kPi * carrier * o.timingJitter;
            const double jitterA = std::abs(A) * omegaJ / std::sqrt(2.0 * n), jitterPhi = omegaJ * std::sqrt(1.5 / n);
            if (a) {
                const double sign = a->isSigned && std::cos(std::arg(A)) < 0.0 ? -1.0 : 1.0;
                const double magnitude = std::abs(A);
                const double v = a->isSigned ? sign * magnitude / a->reference * a->fullScale : a->lo + magnitude / a->reference * a->fullScale;
                const double u = std::hypot(std::hypot(sigmaA, jitterA) / a->reference * a->fullScale, (a->isSigned ? std::abs(v) : (v - a->lo)) * o.gainUncertainty);
                out.values.push_back(v);
                out.standardUncertainty.push_back(u);
                if (a->isSigned && magnitude < 3.0 * sigmaA)
                    out.notes.push_back("value " + std::to_string(i) + ": the amplitude is within three noise deviations of zero; its sign is not reliable");
            } else {
                // Unwrap into [phi0 - gap/2, phi0 + range + gap/2): the gap 2 pi - range centred on the extremes.
                const double gap = 2.0 * kPi - p->range;
                double phi = std::arg(A) - p->phi0;
                const double lo = -gap / 2.0;
                phi = lo + std::fmod(std::fmod(phi - lo, 2.0 * kPi) + 2.0 * kPi, 2.0 * kPi);
                const double v = p->lo + phi / p->range * p->span;
                const double sigmaPhi = std::hypot(std::hypot(sigmaA / std::max(std::abs(A), 1e-300), o.phaseUncertainty), jitterPhi);
                out.values.push_back(v);
                out.standardUncertainty.push_back(sigmaPhi / p->range * p->span);
                if (phi < 0.0 || phi > p->range)
                    out.notes.push_back("value " + std::to_string(i) + ": the phase read lies in the gap between the range's extremes; clamped to the nearer one");
                out.values.back() = std::clamp(v, p->lo, p->lo + p->span);
            }
        }
        return out;
    }

    if (kind == "frequency" || kind == "time") {
        const ChannelSignal* ch = channelAt(0);
        if (!ch)
            return R::failure("the measurement has no record of the channel '" + readName(0) + "'");
        const int m = c.representation->alphabet;
        const size_t offset = static_cast<size_t>(std::max(0.0, std::round((o.analysisStart + o.delay) * fs)));
        const double g = std::abs(gainOf(o, 0));
        if (kind == "frequency") {
            const std::vector<double> f = listOf(c.params, "frequencies");
            const size_t n = samplesFor(valueOf(c.params, "toneDuration", 0.0), fs);
            const double amplitude = valueOf(c.params, "amplitude", 0.0) * g;
            for (int i = 0; i < c.representation->length; ++i) {
                const size_t first = offset + static_cast<size_t>(i) * n;
                if (first + n > ch->samples.size())
                    return R::failure("the record ends inside tone " + std::to_string(i));
                std::vector<double> stats;
                for (double fk : f) {
                    const std::complex<double> t = toneIn(*ch, {first, n}, fs, fk);
                    stats.push_back(std::norm(t));
                }
                decide(stats, out);
                const double esN0 = variance > 0.0 ? amplitude * amplitude * static_cast<double>(n) / (4.0 * variance) : INFINITY;
                out.errorProbability.push_back(noncoherentOrthogonalErrorProbability(m, esN0));
            }
            return out;
        }
        const size_t ns = samplesFor(valueOf(c.params, "slotDuration", 0.0), fs), np = samplesFor(valueOf(c.params, "pulseDuration", 0.0), fs);
        const double carrier = valueOf(c.params, "carrierFrequency", 0.0);
        const double amplitude = valueOf(c.params, "amplitude", 0.0) * g;
        const std::vector<double> w = hann(np);
        double energy = 0.0;  // of the received pulse, sum of samples squared
        for (size_t i = 0; i < np; ++i) {
            const double s = amplitude * w[i] * std::cos(2.0 * kPi * carrier * static_cast<double>(i) / fs);
            energy += s * s;
        }
        for (int i = 0; i < c.representation->length; ++i) {
            std::vector<double> stats;
            for (int k = 0; k < m; ++k) {
                const size_t first = offset + (static_cast<size_t>(i) * static_cast<size_t>(m) + static_cast<size_t>(k)) * ns;
                if (first + np > ch->samples.size())
                    return R::failure("the record ends inside frame " + std::to_string(i));
                std::complex<double> acc = 0.0;
                for (size_t q = 0; q < np; ++q)
                    acc += ch->samples[first + q] * w[q] * std::polar(1.0, -2.0 * kPi * carrier * static_cast<double>(q) / fs);
                stats.push_back(std::norm(acc));
            }
            decide(stats, out);
            const double esN0 = variance > 0.0 ? energy / (2.0 * variance) : INFINITY;
            out.errorProbability.push_back(noncoherentOrthogonalErrorProbability(m, esN0));
        }
        return out;
    }

    if (kind == "spatial") {
        const double carrier = valueOf(c.params, "carrierFrequency", 0.0), amplitude = valueOf(c.params, "amplitude", 0.0);
        std::vector<double> stats;
        size_t n = 0;
        for (size_t i = 0; i < encoding.channels.size(); ++i) {
            const ChannelSignal* ch = channelAt(i);
            if (!ch)
                return R::failure("the measurement has no record of the channel '" + readName(i) + "'");
            auto w = carrierWindow(measured, *ch, carrier, o);
            if (!w)
                return R::failure(w.message());
            n = w.value().count;
            stats.push_back(std::norm(toneIn(*ch, w.value(), fs, carrier) / gainOf(o, i)));
        }
        decide(stats, out);
        const double esN0 = variance > 0.0 ? amplitude * amplitude * static_cast<double>(n) / (4.0 * variance) : INFINITY;
        out.errorProbability.push_back(noncoherentOrthogonalErrorProbability(static_cast<int>(encoding.channels.size()), esN0));
        return out;
    }

    if (kind == "multichannel") {
        const json components = c.params.value("components", json::object());
        for (size_t i = 0; i < encoding.channels.size(); ++i) {
            const std::string& ch = encoding.channels[i];
            const std::string id = components.value(ch, std::string());
            const auto it = std::find_if(design.encodings.begin(), design.encodings.end(), [&](const InformationEncoding& e) { return e.id == id; });
            if (it == design.encodings.end())
                return R::failure("the component encoding of '" + ch + "' is missing");
            DecodeOptions part = o;
            part.channelGains = {gainOf(o, i)};
            part.readChannels = {readName(i)};
            auto r = decode(design, *it, measured, part);
            if (!r)
                return R::failure("component " + std::to_string(i) + ": " + r.message());
            out.values.push_back(r.value().values[0]);
            out.standardUncertainty.push_back(r.value().standardUncertainty[0]);
            out.measuredAmplitudes.push_back(r.value().measuredAmplitudes[0]);
            for (const auto& note : r.value().notes)
                out.notes.push_back("component " + std::to_string(i) + ": " + note);
        }
        return out;
    }
    return R::failure("the encoding kind '" + kind + "' has no decoder");
}

}  // namespace resonant::computing
