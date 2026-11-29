// The resonance-tracking study kind (REQ-CHAT-20261128-126, RES-ADS-012..014).
//
//   {"kind": "resonance-tracking",
//    "tracker": {"method": "spectral-peak" | "phase" | "response-fit" | "ring-down", "windowSeconds", "updateSeconds",
//                "minHz", "maxHz", "minimumSnrDb", "minimumCycles", "processingSeconds", "dampingRatio", "quantity",
//                "lockToleranceHz", "lockCount"},
//    "signal": {"sampleRateHz", "response": [...], "excitation": [...]}            a supplied signal
//  | "simulate": {"model": {...}, "excitation": {...}, "initial": {...}, "duration", "sampleRateHz",
//                 "observe", "quantity": "displacement" | "velocity" | "acceleration", "noiseRms", "seed"}}
//
// A simulated signal is synthetic and is labelled so; for it the true value of the tracked
// quantity is known (the drive's carrier frequency, or the natural frequency of the
// linearized network) and the tracking error is reported. For a supplied signal no error
// can be stated.
#include "coupling/AdaptiveStudySupport.h"

#include "control/ResonanceTracker.h"
#include "optimization/Random.h"
#include "oscillators/EnergyTransfer.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling::adaptive {

using nlohmann::json;
using RJ = Result<json>;

namespace {

struct TrackingStudy {
    control::TrackerOptions tracker;
    bool simulated = false;
    std::vector<double> response, excitation;  // supplied
    // simulated
    oscillators::NonlinearNetwork network;
    oscillators::NonlinearOptions options;
    dynamics::Excitation drive;
    int driven = 0, observe = 0;
    std::string quantity = "displacement";
    double noiseRms = 0.0;
    std::uint64_t seed = 1;
    json normalized;
};

Result<TrackingStudy> parseTracking(const json& study)
{
    using R = Result<TrackingStudy>;
    try {
        onlyKeys(study, {"kind", "name", "id", "tracker", "signal", "simulate"}, "a resonance-tracking study");
        TrackingStudy s;
        if (!study.contains("tracker"))
            return R::failure("a resonance-tracking study needs a tracker");
        const json t = study.at("tracker");
        onlyKeys(t, {"method", "windowSeconds", "updateSeconds", "minHz", "maxHz", "minimumSnrDb", "minimumCycles", "processingSeconds", "dampingRatio", "quantity",
                     "lockToleranceHz", "lockCount"},
                 "the tracker");
        auto method = control::trackingMethodFromString(t.value("method", std::string("spectral-peak")));
        if (!method)
            return R::failure(method.message());
        control::TrackerOptions& o = s.tracker;
        o.method = method.value();
        o.windowSeconds = required(t, "windowSeconds", "the tracker");
        o.updateSeconds = numberAt(t, "updateSeconds", 0.5 * o.windowSeconds);
        o.minHz = required(t, "minHz", "the tracker");
        o.maxHz = required(t, "maxHz", "the tracker");
        o.minimumSnrDb = numberAt(t, "minimumSnrDb", o.minimumSnrDb);
        o.minimumCycles = numberAt(t, "minimumCycles", o.minimumCycles);
        o.processingSeconds = numberAt(t, "processingSeconds", 0.0);
        o.dampingRatio = numberAt(t, "dampingRatio", 0.0);
        o.lockToleranceHz = numberAt(t, "lockToleranceHz", 0.0);
        o.lockCount = integerAt(t, "lockCount", o.lockCount);
        if (study.contains("signal") == study.contains("simulate"))
            return R::failure("a resonance-tracking study has either a supplied 'signal' or a 'simulate' block");
        json source;
        if (study.contains("signal")) {
            const json sig = study.at("signal");
            onlyKeys(sig, {"sampleRateHz", "response", "excitation", "quantity"}, "the signal");
            o.sampleRateHz = required(sig, "sampleRateHz", "the signal");
            if (!sig.contains("response") || !sig.at("response").is_array())
                return R::failure("the signal needs a 'response' list of samples");
            s.response = sig.at("response").get<std::vector<double>>();
            if (sig.contains("excitation"))
                s.excitation = sig.at("excitation").get<std::vector<double>>();
            if (s.response.size() > 2000000)
                return R::failure("at most 2 000 000 samples per study");
            s.quantity = sig.value("quantity", std::string("displacement"));
            source = {{"sampleRateHz", o.sampleRateHz}, {"response", s.response}, {"quantity", s.quantity}};
            if (!s.excitation.empty())
                source["excitation"] = s.excitation;
        } else {
            s.simulated = true;
            const json sim = study.at("simulate");
            onlyKeys(sim, {"model", "excitation", "initial", "duration", "sampleRateHz", "observe", "quantity", "noiseRms", "seed", "solver"}, "the simulation");
            // The transient setup, with the sample rate setting the stored samples.
            json transient = {{"kind", "resonance-tracking"}, {"model", sim.value("model", json(nullptr))}, {"duration", sim.value("duration", json(nullptr))}};
            for (const char* key : {"excitation", "initial", "solver"})
                if (sim.contains(key))
                    transient[key] = sim.at(key);
            if (transient.at("model").is_null())
                return R::failure("the simulation needs a model");
            if (!transient.at("duration").is_number())
                return R::failure("the simulation needs the number 'duration'");
            o.sampleRateHz = required(sim, "sampleRateHz", "the simulation");
            const double samples = transient.at("duration").get<double>() * o.sampleRateHz;
            if (!(samples >= 32.0) || samples > 2000000.0)
                return R::failure("the simulation's duration times its sample rate must give 32 to 2 000 000 samples");
            transient["samples"] = 1;  // set below: the transient's own limit does not apply to a sampled signal
            auto setup = parseTransientSetup(transient, "resonance-tracking", "Resonance tracking", {});
            if (!setup)
                return R::failure(setup.message());
            s.network = setup.value().network;
            s.options = setup.value().options;
            s.options.samples = static_cast<int>(std::llround(samples));
            s.drive = setup.value().excitation;
            s.driven = setup.value().coordinate;
            s.observe = sim.contains("observe") ? coordinateIndex(s.network, sim.at("observe"), "the observation") : s.driven;
            if (s.observe < 0)
                return R::failure("the observed coordinate is a coordinate of the network");
            s.quantity = sim.value("quantity", std::string("displacement"));
            s.noiseRms = numberAt(sim, "noiseRms", 0.0);
            s.seed = sim.value("seed", static_cast<std::uint64_t>(1));
            if (s.noiseRms < 0.0)
                return R::failure("the noise must not be negative");
            source = setup.value().normalized;
            source.erase("kind");
            source.erase("name");
            source.erase("samples");
            source.erase("escapeDisplacement");
            source["sampleRateHz"] = o.sampleRateHz;
            source["observe"] = coordinateName(s.network, s.observe);
            source["quantity"] = s.quantity;
            source["noiseRms"] = s.noiseRms;
            source["seed"] = s.seed;
        }
        if (s.quantity != "displacement" && s.quantity != "velocity" && s.quantity != "acceleration")
            return R::failure("the response quantity is displacement, velocity or acceleration");
        o.quantity = s.quantity == "velocity" ? control::ResponseQuantity::Velocity
                     : s.quantity == "acceleration" ? control::ResponseQuantity::Acceleration : control::ResponseQuantity::Displacement;
        if (Status v = o.validate(); !v)
            return R::failure(v.message());
        const bool needsExcitation = o.method == control::TrackingMethod::Phase || o.method == control::TrackingMethod::ResponseFit;
        if (!s.simulated && needsExcitation && s.excitation.size() != s.response.size())
            return R::failure("the " + std::string(control::toString(o.method)) + " method needs an excitation of the response's length");
        if (!s.simulated && !s.excitation.empty() && s.excitation.size() != s.response.size())
            return R::failure("the excitation must have as many samples as the response");
        if (s.simulated && needsExcitation && s.drive.empty())
            return R::failure("the " + std::string(control::toString(o.method)) + " method needs an excitation in the simulation");
        s.normalized = {{"kind", "resonance-tracking"},
                        {"name", study.value("name", std::string("Resonance tracking"))},
                        {"tracker",
                         {{"method", std::string(control::toString(o.method))}, {"windowSeconds", o.windowSeconds}, {"updateSeconds", o.updateSeconds},
                          {"minHz", o.minHz}, {"maxHz", o.maxHz}, {"minimumSnrDb", o.minimumSnrDb}, {"minimumCycles", o.minimumCycles},
                          {"processingSeconds", o.processingSeconds}, {"dampingRatio", o.dampingRatio}, {"lockToleranceHz", o.lockToleranceHz},
                          {"lockCount", o.lockCount}}},
                        {s.simulated ? "simulate" : "signal", source}};
        if (study.contains("id"))
            s.normalized["id"] = study.at("id");
        return s;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

RJ runTracking(const json& study, JobContext* context)
{
    auto parsed = parseTracking(study);
    if (!parsed)
        return RJ::failure(parsed.message());
    TrackingStudy s = parsed.take();
    json warnings = json::array();
    std::function<double(double)> truth;
    json truthInfo = nullptr;
    std::string provenance = "estimated from a supplied signal: the application does not know whether it was measured or generated";
    if (s.simulated) {
        provenance = "estimated from a simulated signal (synthetic: a lumped model with seeded noise; not a measurement)";
        const int n = s.network.linear.size();
        const dynamics::Excitation& ex = s.drive;
        const int driven = s.driven;
        if (!ex.empty())
            s.options.force = [&ex, driven, n](double time) {
                std::vector<double> f(static_cast<size_t>(n), 0.0);
                f[static_cast<size_t>(driven)] = ex.value(time);
                return f;
            };
        auto run = oscillators::integrate(s.network, s.options, context);
        if (!run)
            return RJ::failure(run.message());
        const auto& r = run.value();
        const size_t obs = static_cast<size_t>(s.observe);
        const double fs = s.tracker.sampleRateHz;
        optimization::Random random(s.seed);
        // One sample per interval (the record has samples + 1 points: the last is left out).
        const size_t count = r.time.size() - 1;
        for (size_t i = 0; i < count; ++i) {
            double value = 0.0;
            if (s.quantity == "displacement")
                value = r.displacement[obs][i];
            else if (s.quantity == "velocity")
                value = r.velocity[obs][i];
            else  // the derivative of the velocity record (central difference; one-sided at the first sample)
                value = i == 0 ? (r.velocity[obs][1] - r.velocity[obs][0]) * fs : 0.5 * (r.velocity[obs][i + 1] - r.velocity[obs][i - 1]) * fs;
            s.response.push_back(value + (s.noiseRms > 0.0 ? s.noiseRms * random.normal() : 0.0));
            if (!ex.empty())
                s.excitation.push_back(ex.value(r.time[i]));
        }
        // What is true in the model, for the quantity the method tracks.
        if (s.tracker.method == control::TrackingMethod::SpectralPeak) {
            if (!ex.frequencyHz.empty()) {
                truth = [ex](double t) { return ex.carrierFrequencyHz(t); };
                truthInfo = {{"quantity", "response frequency"}, {"source", "the excitation's carrier frequency (a linear system's steady response oscillates at it)"}};
            }
        } else {
            auto linear = oscillators::linearized(s.network);
            if (linear) {
                auto modes = oscillators::naturalModes(linear.value());
                if (modes)
                    for (const auto& m : modes.value())
                        if (m.frequencyHz >= s.tracker.minHz && m.frequencyHz <= s.tracker.maxHz) {
                            // The fit of |H|^2 of a displacement peaks at f0 sqrt(1 - 2 zeta^2); a ring-down oscillates at the damped frequency.
                            const double zeta = m.quality > 0.0 && std::isfinite(m.quality) ? 0.5 / m.quality : 0.0;
                            const double f = s.tracker.method == control::TrackingMethod::RingDown ? m.frequencyHz
                                             : s.tracker.method == control::TrackingMethod::ResponseFit ? m.undampedHz * std::sqrt(std::max(0.0, 1.0 - 2.0 * zeta * zeta))
                                             : m.undampedHz;
                            truth = [f](double) { return f; };
                            truthInfo = {{"quantity", "natural frequency"},
                                         {"source", "the mode of the network linearized about rest that lies in the band (constant: a moving resonance is not modelled in this kind)"},
                                         {"frequencyHz", f}};
                            break;
                        }
            }
        }
        if (s.tracker.method != control::TrackingMethod::RingDown && s.excitation.empty())
            warnings.push_back("the simulation has no excitation: only the free response is tracked");
    }
    auto estimates = control::trackRecord(s.tracker, s.response, s.excitation);
    if (!estimates)
        return RJ::failure(estimates.message());
    const auto& list = estimates.value();
    const control::TrackingSummary summary = control::summarize(list, truth);
    std::vector<double> time, observed, frequency, uncertainty, confidence, snr, drift, secondary, error;
    std::vector<bool> valid;
    std::vector<std::string> state, reason;
    std::string quantity;
    for (const auto& e : list) {
        time.push_back(e.time);
        observed.push_back(e.observedTime);
        valid.push_back(e.valid);
        frequency.push_back(e.valid ? e.frequencyHz : 0.0);
        uncertainty.push_back(e.valid ? e.uncertaintyHz : 0.0);
        confidence.push_back(e.confidence);
        snr.push_back(std::isfinite(e.snrDb) ? e.snrDb : 0.0);
        drift.push_back(e.driftHzPerSecond);
        secondary.push_back(e.secondaryHz);
        state.push_back(std::string(control::toString(e.state)));
        reason.push_back(e.reason);
        if (truth)
            error.push_back(e.valid ? e.frequencyHz - truth(e.observedTime) : 0.0);
        if (!e.quantity.empty())
            quantity = e.quantity;
    }
    if (summary.valid == 0)
        warnings.push_back("no estimate is valid: see the reasons per update");
    json estimatesJson = {{"time", time}, {"observedTime", observed}, {"valid", valid}, {"frequencyHz", frequency}, {"uncertaintyHz", uncertainty},
                          {"confidence", confidence}, {"snrDb", snr}, {"driftHzPerSecond", drift}, {"secondaryHz", secondary}, {"state", state}, {"reason", reason}};
    if (truth)
        estimatesJson["errorHz"] = error;
    json metrics = {{"updates", summary.updates}, {"valid", summary.valid}, {"locked", summary.locked}, {"updateRateHz", summary.updateRateHz},
                    {"meanLatency", summary.meanLatency}, {"timeToLock", summary.timeToLock}, {"lossOfLockEvents", summary.lossOfLockEvents},
                    {"meanUncertaintyHz", summary.meanUncertaintyHz}, {"rmsErrorHz", number(summary.rmsErrorHz)},
                    {"maximumErrorHz", number(summary.maximumErrorHz)}, {"coverage", number(summary.coverage)}};
    return json{{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "resonance-tracking"},
                {"study", s.normalized},
                {"provenance", provenance},
                {"trackedQuantity", quantity},
                {"truth", truthInfo},
                {"units", {{"time", "s"}, {"frequencyHz", "Hz"}, {"uncertaintyHz", "Hz (one standard deviation)"}, {"snrDb", "dB"}, {"confidence", "1"}}},
                {"estimates", estimatesJson},
                {"metrics", metrics},
                {"warnings", warnings},
                {"notes", json::array({"an estimate refers to the centre of its window (observedTime) and is available at its end plus the processing time (time)",
                                       "spectral-peak reports the frequency the response oscillates at: under a tone drive that is the excitation frequency, not the "
                                       "system's resonance; phase, response-fit and ring-down report the natural frequency",
                                       "the confidence is an indicator, not a probability; the uncertainty is the quantitative statement",
                                       "a frequency estimate does not by itself retune anything: retuning is decided by a controller with its own limits"})}};
}

}  // namespace

void registerTrackingStudyKinds(std::vector<AdaptiveStudyKind>& kinds)
{
    kinds.push_back({"resonance-tracking", "Resonance tracking",
                     "Tracks a frequency in a sampled signal window by window: the estimate with its uncertainty, signal quality, latency, drift and lock "
                     "state per update. The signal is supplied, or simulated from a lumped model with seeded noise (synthetic, labelled), in which case "
                     "the tracking error against the model's truth is reported.",
                     {{"tracker", "method (spectral-peak, phase, response-fit, ring-down), windowSeconds, updateSeconds, minHz, maxHz, minimumSnrDb, minimumCycles, "
                                  "processingSeconds, dampingRatio (phase), lockToleranceHz, lockCount"},
                      {"signal", "sampleRateHz, response, excitation (phase and response-fit), quantity"},
                      {"simulate", "model, excitation, initial, duration, sampleRateHz, observe, quantity, noiseRms, seed"}},
                     "the Cramer-Rao bound of a tone's frequency in white noise; a single mode's phase and Lorentzian response",
                     [](const json& study) -> RJ {
                         auto s = parseTracking(study);
                         return s ? RJ(s.value().normalized) : RJ::failure(s.message());
                     },
                     runTracking});
}

}  // namespace resonant::coupling::adaptive
