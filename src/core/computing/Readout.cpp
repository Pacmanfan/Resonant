// The readout chain (REQ-CHAT-20261128-144, RES-PHC-010..012, ADR-000259).
#include "computing/Readout.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "control/Sensors.h"
#include "dsp/SpectralEstimation.h"
#include "optimization/Random.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::computing {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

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

std::string unitOfQuantity(std::string_view quantity)
{
    if (const KindSpec* q = findKind(CatalogSection::ChannelQuantity, quantity))
        return q->extra.value("unit", std::string("1"));
    return "1";
}

// Linear interpolation of a record at time t (s from its start); 0 outside it.
double at(const std::vector<double>& x, double fs, double t)
{
    const double u = t * fs;
    if (u < 0.0 || x.empty())
        return 0.0;
    const size_t i = static_cast<size_t>(std::floor(u));
    if (i + 1 >= x.size())
        return i < x.size() ? x[i] : 0.0;
    const double f = u - static_cast<double>(i);
    return (1.0 - f) * x[i] + f * x[i + 1];
}

const CalibrationProfile* profileOf(const PhysicalComputingDesign& design, const Readout& readout)
{
    for (const auto& c : design.calibrations)
        if (c.id == readout.calibration)
            return &c;
    return nullptr;
}

double calibrationTerm(const CalibrationProfile* p, const std::string& sensor, const char* key, double fallback)
{
    if (!p || !p->channels.contains(sensor))
        return fallback;
    const json& c = p->channels[sensor];
    return c.contains(key) && c[key].is_number() ? c[key].get<double>() : fallback;
}

}  // namespace

const SensorRecord* Measurement::find(std::string_view sensor) const
{
    for (const auto& s : sensors)
        if (s.sensor == sensor)
            return &s;
    return nullptr;
}

SampledSignals Measurement::signals() const
{
    SampledSignals s;
    s.sampleRateHz = sampleRateHz;
    s.startTime = startTime;
    for (const auto& r : sensors) {
        ChannelSignal c{r.channel, r.quantity, r.unit, r.values};
        for (double& v : c.samples)
            if (std::isnan(v))
                v = 0.0;  // a dropout reads as nothing
        s.channels.push_back(std::move(c));
    }
    return s;
}

DecodeOptions Measurement::decodeOptions(const std::vector<std::string>& names) const
{
    DecodeOptions o;
    for (const auto& n : names) {
        const SensorRecord* r = find(n);
        if (!r)
            continue;
        o.noiseRms = std::max(o.noiseRms, r->noiseRms);
        o.quantizationStep = std::max(o.quantizationStep, r->quantizationStep);
        o.gainUncertainty = std::max(o.gainUncertainty, r->gainUncertainty);
        o.phaseUncertainty = std::max(o.phaseUncertainty, r->phaseUncertainty);
        o.timingJitter = std::max(o.timingJitter, r->timingJitter);
        o.channelGains.push_back(std::polar(1.0, r->calibrationPhase));
        o.readChannels.push_back(r->channel);
    }
    return o;
}

Result<Measurement> measure(const PhysicalComputingDesign& design, const Readout& readout, const SampledSignals& physical, DataLabel label,
                            std::uint64_t seed)
{
    using R = Result<Measurement>;
    const PhysicalComputingDevice* device = design.device(readout.device);
    if (!device)
        return R::failure("the readout '" + readout.id + "' names the device '" + readout.device + "', which the design does not have");
    if (label != DataLabel::Simulated && label != DataLabel::Synthetic)
        return R::failure("a model of a sensor measures simulated or synthetic signals; measured data are imported through the laboratory, not made here");
    if (!(physical.sampleRateHz > 0.0))
        return R::failure("the physical signals have no sample rate");
    const double fs = readout.sampling.contains("rate") ? readout.sampling["rate"].get<double>() : physical.sampleRateHz;
    const double duration = readout.sampling.contains("duration") ? readout.sampling["duration"].get<double>() : physical.duration();
    const double fRef = readout.sampling.contains("referenceFrequency") ? readout.sampling["referenceFrequency"].get<double>() : 0.0;
    const size_t n = static_cast<size_t>(std::floor(duration * fs + 1e-9));
    if (n < 2)
        return R::failure("the readout samples fewer than two readings");
    const CalibrationProfile* profile = profileOf(design, readout);
    if (!readout.calibration.empty() && !profile)
        return R::failure("the readout names the calibration '" + readout.calibration + "', which the design does not have");

    Measurement m;
    m.readout = readout.id;
    m.device = device->identity.id;
    m.label = label;
    m.sampleRateHz = fs;
    m.startTime = physical.startTime;
    for (size_t si = 0; si < readout.sensors.size(); ++si) {
        const Sensor& s = readout.sensors[si];
        const auto out = std::find_if(device->network.outputs.begin(), device->network.outputs.end(), [&](const OutputChannel& c) { return c.id == s.channel; });
        if (out == device->network.outputs.end())
            return R::failure("the sensor '" + s.id + "' reads '" + s.channel + "', which is not an output channel of " + device->identity.id);
        const ChannelSignal* truth = physical.find(s.channel);
        if (!truth)
            return R::failure("there is no physical signal of the channel '" + s.channel + "' for the sensor '" + s.id + "'");
        const KindSpec* kind = findKind(CatalogSection::Sensor, s.kind);
        if (!kind)
            return R::failure("unknown sensor kind '" + s.kind + "'");
        const std::string unit = unitOfQuantity(out->quantity);
        auto params = normalizeParameters(*kind, s.parameters, "sensor " + s.id, {{"@channel", unit}});
        if (!params)
            return R::failure(params.message());
        const json& p = params.value();
        SensorRecord rec;
        rec.sensor = s.id;
        rec.channel = s.channel;
        rec.quantity = out->quantity;
        rec.unit = unit;
        rec.kind = s.kind;
        const bool ideal = s.kind == "ideal";
        if (ideal)
            rec.stages.push_back("ideal sensor: the quantity is read without noise, bandwidth, quantization or delay (an idealization of a model study)");

        // Bandwidth: y[k] = a y[k-1] + (1 - a) x[k], a = exp(-2 pi fc / fs), the exact step response of a first-order low-pass.
        std::vector<double> filtered = truth->samples;
        const double fc = ideal ? 0.0 : valueOf(p, "bandwidth", 0.0);
        rec.bandwidthHz = fc;
        if (fc > 0.0) {
            const double a = std::exp(-2.0 * kPi * fc / physical.sampleRateHz);
            double y = 0.0;
            for (double& x : filtered) {
                y = a * y + (1.0 - a) * x;
                x = y;
            }
            rec.stages.push_back("first-order bandwidth " + std::to_string(fc) + " Hz");
            if (fc > fs / 2.0)
                m.notes.push_back(s.id + ": the bandwidth exceeds half the sample rate; content above " + std::to_string(fs / 2.0) +
                                  " Hz aliases (no anti-aliasing filter is modelled)");
        } else if (!ideal) {
            m.notes.push_back(s.id + ": no bandwidth stated; content above half the sample rate would alias (no anti-aliasing filter is modelled)");
        }
        // Sampling instants: nominal k / fs, jitter per reading, and the phase-reference error as one clock offset.
        optimization::Random random = optimization::Random::stream(seed, 2 * si + 1);
        const double jitter = ideal ? 0.0 : valueOf(p, "timingUncertainty", 0.0);
        const double phaseU = ideal ? 0.0 : valueOf(p, "phaseUncertainty", 0.0);
        double clockOffset = 0.0;
        if (phaseU > 0.0) {
            if (!(fRef > 0.0))
                return R::failure("the sensor '" + s.id + "' states a phase-reference uncertainty: the readout needs the frequency it refers to (sampling.referenceFrequency)");
            clockOffset = random.normal() * phaseU / (2.0 * kPi * fRef);
            rec.stages.push_back("phase-reference error drawn from N(0, " + std::to_string(phaseU) + " rad) at " + std::to_string(fRef) + " Hz");
        }
        if (jitter > 0.0)
            rec.stages.push_back("sampling jitter " + std::to_string(jitter) + " s rms");
        // The measurement model of control::Sensor.
        control::SensorModel model;
        model.name = s.id;
        model.quantity = out->quantity;
        model.unit = unit;
        model.sampleRateHz = fs;
        model.seed = seed * 7919 + si + 1;
        model.location = out->node;
        if (!ideal) {
            model.gainError = valueOf(p, "sensitivity", 1.0) - 1.0;
            model.bias = valueOf(p, "offset", 0.0);
            model.noiseRms = valueOf(p, "noiseRms", 0.0);
            model.latency = valueOf(p, "latency", 0.0);
            const double range = valueOf(p, "range", 0.0);
            if (range > 0.0) {
                model.rangeMin = -range;
                model.rangeMax = range;
            }
            if (p.contains("bits")) {
                if (!(range > 0.0))
                    return R::failure("the sensor '" + s.id + "' states a resolution in bits: it needs its range");
                model.quantization = 2.0 * range / std::pow(2.0, p["bits"].get<double>());
            }
        }
        const double gain = calibrationTerm(profile, s.id, "gain", 1.0);
        if (!(std::abs(gain) > 0.0))
            return R::failure("the calibration of '" + s.id + "' has a zero gain");
        model.calibrationGain = 1.0 / gain;
        model.calibrationOffset = -calibrationTerm(profile, s.id, "offset", 0.0) / gain;
        auto sensor = control::Sensor::create(model);
        if (!sensor)
            return R::failure("the sensor '" + s.id + "': " + sensor.message());
        rec.values.reserve(n);
        for (size_t k = 0; k < n; ++k) {
            const double t = static_cast<double>(k) / fs;
            const double instant = t + clockOffset + (jitter > 0.0 ? random.normal() * jitter : 0.0);
            auto reading = sensor.value().sample(t, at(filtered, physical.sampleRateHz, instant), 1.0 / fs);
            if (!reading) {
                rec.values.push_back(std::nan(""));
                rec.valid.push_back(false);
                continue;
            }
            rec.values.push_back(reading->valid ? reading->value : std::nan(""));
            rec.valid.push_back(reading->valid);
            rec.clipped += reading->clipped ? 1 : 0;
        }
        rec.latency = model.latency;
        rec.timingJitter = jitter;
        const double scale = std::abs(model.calibrationGain);
        rec.noiseRms = model.noiseRms * scale;
        rec.quantizationStep = model.quantization * scale;
        rec.gainUncertainty = calibrationTerm(profile, s.id, "gainUncertainty", 0.0) / std::abs(gain);
        rec.calibrationPhase = calibrationTerm(profile, s.id, "phase", 0.0);
        rec.phaseUncertainty = std::hypot(phaseU, calibrationTerm(profile, s.id, "phaseUncertainty", 0.0));
        if (!ideal) {
            rec.stages.push_back("measurement model: gain error " + std::to_string(model.gainError) + ", offset " + std::to_string(model.bias) + " " + unit +
                                 ", noise " + std::to_string(model.noiseRms) + " " + unit + " rms" +
                                 (model.quantization > 0.0 ? ", quantization step " + std::to_string(model.quantization) + " " + unit : std::string()) +
                                 (model.latency > 0.0 ? ", latency " + std::to_string(model.latency) + " s" : std::string()));
        }
        if (profile)
            rec.stages.push_back("calibration '" + profile->id + "' (" + profile->label + "): gain " + std::to_string(gain) + ", offset and phase taken out");
        if (rec.clipped > 0)
            m.notes.push_back(s.id + ": " + std::to_string(rec.clipped) + " reading(s) clipped to the range");
        m.sensors.push_back(std::move(rec));
    }
    return m;
}

Result<CalibrationProfile> calibrateReadout(const PhysicalComputingDesign& design, const Readout& readout, const SampledSignals& known,
                                            const Measurement& measured, double f, const std::string& profileId, double analysisStart)
{
    using R = Result<CalibrationProfile>;
    if (!readout.calibration.empty())
        return R::failure("a calibration is made from a measurement taken without one: the readout '" + readout.id + "' applies '" + readout.calibration + "'");
    if (!(f > 0.0))
        return R::failure("a calibration needs the frequency of its reference signal");
    (void)design;
    CalibrationProfile profile;
    profile.id = profileId;
    profile.readout = readout.id;
    profile.label = std::string(toString(measured.label));
    profile.provenance.origin = "derived";
    profile.provenance.note = "calibrated against a known signal at " + std::to_string(f) + " Hz";
    profile.channels = json::object();
    for (const auto& rec : measured.sensors) {
        const ChannelSignal* truth = known.find(rec.channel);
        if (!truth)
            return R::failure("there is no known signal of '" + rec.channel + "' to calibrate '" + rec.sensor + "' against");
        // Whole periods of the reference in each record.
        auto whole = [&](const std::vector<double>& x, double fs) {
            const double periods = std::floor(static_cast<double>(x.size()) / fs * f + 1e-9);
            const size_t count = std::min(x.size(), static_cast<size_t>(std::llround(periods / f * fs)));
            return std::vector<double>(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(count));
        };
        std::vector<double> meas = rec.values;
        for (double& v : meas)
            if (std::isnan(v))
                v = 0.0;
        // The known signal on the measurement's sample instants.
        std::vector<double> ref(meas.size());
        for (size_t k = 0; k < meas.size(); ++k)
            ref[k] = at(truth->samples, known.sampleRateHz, static_cast<double>(k) / measured.sampleRateHz);
        // Past the settling time, in both records alike.
        const size_t skip = std::min(meas.size(), static_cast<size_t>(std::max(0.0, std::round(analysisStart * measured.sampleRateHz))));
        meas.erase(meas.begin(), meas.begin() + static_cast<std::ptrdiff_t>(skip));
        ref.erase(ref.begin(), ref.begin() + static_cast<std::ptrdiff_t>(skip));
        const std::vector<double> a = whole(meas, measured.sampleRateHz), b = whole(ref, measured.sampleRateHz);
        if (a.size() < 4)
            return R::failure("the record of '" + rec.sensor + "' holds less than one period of the reference");
        const std::complex<double> Am = dsp::toneAmplitude(a, measured.sampleRateHz, f, dsp::WindowKind::Rectangular);
        const std::complex<double> At = dsp::toneAmplitude(b, measured.sampleRateHz, f, dsp::WindowKind::Rectangular);
        if (std::abs(At) <= 0.0)
            return R::failure("the known signal of '" + rec.channel + "' has no component at " + std::to_string(f) + " Hz");
        const std::complex<double> g = Am / At;
        double meanM = 0.0, meanT = 0.0;
        for (size_t k = 0; k < a.size(); ++k) {
            meanM += a[k];
            meanT += b[k];
        }
        meanM /= static_cast<double>(a.size());
        meanT /= static_cast<double>(a.size());
        // The residual after the fitted tone: the record's noise, which sets the uncertainties.
        double residual = 0.0;
        for (size_t k = 0; k < a.size(); ++k) {
            const double t = static_cast<double>(k) / measured.sampleRateHz;
            const double model = meanM + std::abs(Am) * std::cos(2.0 * kPi * f * t + std::arg(Am));
            residual += (a[k] - model) * (a[k] - model);
        }
        const double sigma = std::sqrt(residual / std::max<double>(1.0, static_cast<double>(a.size()) - 3.0));
        const double sigmaA = std::sqrt(2.0 / static_cast<double>(a.size())) * sigma;
        const double gainU = sigmaA / std::abs(At);
        profile.channels[rec.sensor] = {{"gain", std::abs(g)},
                                        {"gainUncertainty", gainU},
                                        {"phase", std::arg(g)},
                                        {"phaseUncertainty", sigmaA / std::max(std::abs(Am), 1e-300)},
                                        {"offset", meanM - std::abs(g) * meanT},
                                        {"offsetUncertainty", sigma / std::sqrt(static_cast<double>(a.size()))}};
    }
    return profile;
}

Result<CrossChannel> crossChannel(const Measurement& m, std::string_view sensorA, std::string_view sensorB, double f, double analysisStart)
{
    using R = Result<CrossChannel>;
    const SensorRecord* a = m.find(sensorA);
    const SensorRecord* b = m.find(sensorB);
    if (!a || !b)
        return R::failure("both sensors of a cross-channel measurement must be in the measurement");
    if (!(f > 0.0))
        return R::failure("a cross-channel measurement needs its frequency");
    const size_t first = static_cast<size_t>(std::max(0.0, std::round(analysisStart * m.sampleRateHz)));
    auto segment = [&](const SensorRecord& r) {
        std::vector<double> x;
        for (size_t k = first; k < r.values.size(); ++k)
            x.push_back(std::isnan(r.values[k]) ? 0.0 : r.values[k]);
        const double periods = std::floor(static_cast<double>(x.size()) / m.sampleRateHz * f + 1e-9);
        x.resize(std::min(x.size(), static_cast<size_t>(std::llround(periods / f * m.sampleRateHz))));
        return x;
    };
    const auto xa = segment(*a), xb = segment(*b);
    if (xa.size() < 4 || xb.size() < 4)
        return R::failure("the records hold less than one period at " + std::to_string(f) + " Hz after the analysis start");
    const std::complex<double> A = dsp::toneAmplitude(xa, m.sampleRateHz, f, dsp::WindowKind::Rectangular) * std::polar(1.0, -a->calibrationPhase);
    const std::complex<double> B = dsp::toneAmplitude(xb, m.sampleRateHz, f, dsp::WindowKind::Rectangular) * std::polar(1.0, -b->calibrationPhase);
    if (std::abs(A) <= 0.0)
        return R::failure("the reference sensor reads nothing at " + std::to_string(f) + " Hz");
    CrossChannel c;
    c.a = std::string(sensorA);
    c.b = std::string(sensorB);
    c.frequencyHz = f;
    c.ratio = B / A;
    c.magnitude = std::abs(c.ratio);
    c.phase = std::arg(c.ratio);
    const double va = a->noiseRms * a->noiseRms + a->quantizationStep * a->quantizationStep / 12.0;
    const double vb = b->noiseRms * b->noiseRms + b->quantizationStep * b->quantizationStep / 12.0;
    const double sa = std::sqrt(2.0 * va / static_cast<double>(xa.size())) / std::abs(A);  // relative
    const double sb = std::sqrt(2.0 * vb / static_cast<double>(xb.size())) / std::max(std::abs(B), 1e-300);
    c.magnitudeUncertainty = c.magnitude * std::sqrt(sa * sa + sb * sb + a->gainUncertainty * a->gainUncertainty + b->gainUncertainty * b->gainUncertainty);
    c.phaseUncertainty = std::sqrt(sa * sa + sb * sb + a->phaseUncertainty * a->phaseUncertainty + b->phaseUncertainty * b->phaseUncertainty);
    return c;
}

}  // namespace resonant::computing
