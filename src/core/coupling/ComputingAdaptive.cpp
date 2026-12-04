// Dynamic and adaptive physical computing (Prompt 37, section 12; REQ-CHAT-20261128-166, RES-PHC-087,
// ADR-000314): see the header.
#include "coupling/ComputingAdaptive.h"

#include "computing/ComputingDesign.h"
#include "control/ResonanceTracker.h"
#include "control/Sensors.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/ComputingReconfiguration.h"
#include "dynamics/Integrators.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>
#include <optional>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

// The drive's frequency and phase from a piecewise-linear schedule (held before the first and after
// the last point): phase(t) = 2 pi integral_0^t f.
struct Schedule {
    std::vector<double> t, f, phase;  // knots from 0, the phase at each knot
    double frequency(double x) const
    {
        if (x <= t.front())
            return f.front();
        if (x >= t.back())
            return f.back();
        const size_t i = static_cast<size_t>(std::upper_bound(t.begin(), t.end(), x) - t.begin());
        const double a = (x - t[i - 1]) / (t[i] - t[i - 1]);
        return f[i - 1] + a * (f[i] - f[i - 1]);
    }
    double phaseAt(double x) const
    {
        if (x >= t.back())
            return phase.back() + 2.0 * kPi * f.back() * (x - t.back());
        const size_t i = static_cast<size_t>(std::upper_bound(t.begin(), t.end(), x) - t.begin());
        const double d = x - t[i - 1], slope = (f[i] - f[i - 1]) / (t[i] - t[i - 1]);
        return phase[i - 1] + 2.0 * kPi * (f[i - 1] * d + 0.5 * slope * d * d);
    }
};

Result<Schedule> scheduleOf(const std::vector<std::pair<double, double>>& points)
{
    using R = Result<Schedule>;
    if (points.empty())
        return R::failure("the drive's schedule names at least one (time, frequency) point");
    Schedule s;
    for (size_t k = 0; k < points.size(); ++k) {
        const auto [t, f] = points[k];
        if (!(f > 0.0) || t < 0.0 || (k > 0 && !(t > points[k - 1].first)))
            return R::failure("the drive's schedule has increasing times from 0 and positive frequencies");
        if (k == 0 && t > 0.0) {
            s.t.push_back(0.0);
            s.f.push_back(f);
        }
        s.t.push_back(t);
        s.f.push_back(f);
    }
    if (s.t.size() == 1) {
        s.t.push_back(s.t.front() + 1.0);
        s.f.push_back(s.f.front());
    }
    s.phase.assign(s.t.size(), 0.0);
    for (size_t k = 1; k < s.t.size(); ++k)
        s.phase[k] = s.phase[k - 1] + 2.0 * kPi * 0.5 * (s.f[k - 1] + s.f[k]) * (s.t[k] - s.t[k - 1]);
    return s;
}

// One candidate: its matrices, its computed response peak and the phasor amplitude of its output.
struct Candidate {
    std::string id, key;
    ComputingModel model;
    Eigen::MatrixXd K, C;
    double peakHz = 0.0;
    double slowestDecay = 0.0;  // 1/s, the smallest modal decay rate
    json material;
};

struct Event {
    double time = 0.0;
    size_t from = 0, to = 0;
    double estimateHz = 0.0, uncertaintyHz = 0.0, driveHz = 0.0;
    std::vector<double> x, v;  // the state at the switch
    double parametricWork = 0.0, storedBefore = 0.0, storedAfter = 0.0;
};

struct Run {
    std::vector<double> time, output, sensed;
    std::vector<control::TrackerEstimate> estimates;
    std::vector<Event> events;
    json timeline = json::array();
    std::vector<size_t> selection;  // per control period
};

}  // namespace

Result<json> runAdaptiveComputing(const computing::PhysicalComputingDesign& source, const fpcm::Workspace* w, const AdaptiveComputingOptions& o,
                                  JobContext* context)
{
    using R = Result<json>;
    if (o.controller != "nearest" && o.controller != "none")
        return R::failure("the controller is 'nearest' (select the configuration whose computed peak is nearest the estimate) or 'none'");
    if (o.sensing != "input" && o.sensing != "output")
        return R::failure("the controller senses the 'input' or the 'output'");
    if (o.configurations.empty() || (o.controller == "nearest" && o.configurations.size() < 2))
        return R::failure("an adaptive run names its candidate configurations (two or more for a controller)");
    if (!(o.amplitude > 0.0) || !(o.settlingTolerance > 0.0) || o.noiseRms < 0.0 || o.hysteresisHz < 0.0 || o.dwell < 0.0 || o.switchEnergyPerCell < 0.0)
        return R::failure("the drive amplitude and the settling tolerance are positive; the noise, hysteresis, dwell and switch energy are not negative");
    auto schedule = scheduleOf(o.schedule);
    if (!schedule)
        return R::failure(schedule.message());
    const Schedule& sch = schedule.value();
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& design = normalized.value();
    // The candidates: configurations of one programmed mechanical device that differ only in their material states.
    const computing::Configuration* first = design.configuration(o.configurations.front());
    if (!first)
        return R::failure("the design has no configuration '" + o.configurations.front() + "'");
    const computing::PhysicalComputingDevice* dev = design.device(first->device);
    if (!dev || dev->backend != "mechanical.lumped-network")
        return R::failure("adaptive runs are computed for mechanical lumped networks (the network is integrated in time through each switch)");
    if (dev->programmableElements.empty())
        return R::failure("the device " + dev->identity.id + " has no programmable element: its configurations change no material state, so nothing adapts physically");
    for (const auto& id : o.configurations) {
        const computing::Configuration* c = design.configuration(id);
        if (!c)
            return R::failure("the design has no configuration '" + id + "'");
        if (c->device != dev->identity.id)
            return R::failure("the candidates are configurations of one device: '" + id + "' is of " + c->device);
        if (c->nodeParameters != first->nodeParameters || c->couplingParameters != first->couplingParameters ||
            c->disabledCouplings != first->disabledCouplings || c->activeInputs != first->activeInputs || c->activeOutputs != first->activeOutputs)
            return R::failure("the candidate '" + id + "' differs from '" + first->identity.id +
                              "' in more than its material state: only a change the materials make is an adaptation of this network");
    }
    if (!w)
        return R::failure("the device is programmed: an adaptive run is computed with the project's field-programmable materials");
    auto resolved = resolveMaterialConfiguration(design, *w, 0.0);
    if (!resolved)
        return R::failure(resolved.message());
    std::vector<Candidate> cands;
    for (const auto& id : o.configurations) {
        if (resolved.value().unresolved.contains(id))
            return R::failure("the candidate " + id + " has a resistive shunt: its network depends on the frequency and is not integrated in time");
        auto m = buildComputingModel(resolved.value().design, id);
        if (!m)
            return R::failure(id + ": " + m.message());
        Candidate c;
        c.id = id;
        c.model = m.take();
        c.K = c.model.network.K();
        c.C = c.model.network.C();
        c.material = resolved.value().materials.value(id, json());
        c.key = c.material.value("configurationKey", c.model.configurationKey);  // the configuration's own key, its material state included
        auto modes = computingModes(c.model);
        if (!modes || modes.value().empty())
            return R::failure(id + ": no oscillating mode");
        c.slowestDecay = std::numeric_limits<double>::infinity();
        for (const auto& md : modes.value())
            c.slowestDecay = std::min(c.slowestDecay, md.decayRate);
        if (!(c.slowestDecay > 0.0))
            return R::failure(id + ": an undamped mode never settles");
        cands.push_back(std::move(c));
    }
    const ComputingModel& m0 = cands.front().model;
    const size_t in = o.input.empty() ? 0 : static_cast<size_t>(std::find(m0.inputs.begin(), m0.inputs.end(), o.input) - m0.inputs.begin());
    const size_t out = o.output.empty() ? 0 : static_cast<size_t>(std::find(m0.outputs.begin(), m0.outputs.end(), o.output) - m0.outputs.begin());
    if (in >= m0.inputs.size() || out >= m0.outputs.size())
        return R::failure("the drive's input or the output read is not a channel in use");
    for (auto& c : cands) {
        if (c.model.network.names != m0.network.names || c.model.network.masses != m0.network.masses)
            return R::failure("the candidates' networks differ in their nodes or masses");
        auto p = largestResponse(c.model, out, in);
        if (!p)
            return R::failure(c.id + ": " + p.message());
        c.peakHz = p.value().frequencyHz;
    }
    const int n = static_cast<int>(m0.network.names.size());
    const Eigen::MatrixXd M = m0.network.M();
    const Eigen::MatrixXd Minv = M.inverse();
    const Eigen::VectorXd B = m0.spec.B.col(static_cast<long>(in));
    const Eigen::VectorXd Cy = m0.spec.Cy.row(static_cast<long>(out)).transpose();
    const bool velocityOut = m0.spec.derivative[out] == 1;
    if (m0.spec.derivative[out] > 1)
        return R::failure("an acceleration output is not read by an adaptive run");
    // Rates, windows and periods.
    double fLow = std::numeric_limits<double>::infinity(), fHigh = 0.0;
    for (const auto& c : cands) {
        fLow = std::min(fLow, c.peakHz);
        fHigh = std::max(fHigh, c.peakHz);
    }
    for (double f : sch.f) {
        fLow = std::min(fLow, f);
        fHigh = std::max(fHigh, f);
    }
    const double fs = o.sampleRateHz > 0.0 ? o.sampleRateHz : 20.0 * fHigh;
    if (fs < 2.5 * fHigh)
        return R::failure("the sensor's sample rate is below 2.5 times the highest frequency of the run");
    const double Ts = 1.0 / fs;
    const double window = o.windowSeconds > 0.0 ? o.windowSeconds : 24.0 / fLow;
    const double period = o.controlPeriod > 0.0 ? o.controlPeriod : window / 2.0;
    const long perChunk = std::max(1L, std::lround(period / Ts));
    const double duration = o.duration > 0.0 ? o.duration : sch.t.back();
    if (!(duration > window))
        return R::failure("the run is shorter than the tracker's window");
    const long totalSamples = std::lround(duration / Ts);
    const int substeps = static_cast<int>(std::ceil(Ts * fHigh * 50.0));
    control::TrackerOptions to;
    to.method = control::TrackingMethod::SpectralPeak;
    to.sampleRateHz = fs;
    to.windowSeconds = window;
    to.updateSeconds = period;
    to.minHz = 0.5 * fLow;
    to.maxHz = std::min(0.45 * fs, 2.0 * fHigh);
    control::SensorModel sm;
    sm.name = o.sensing == "input" ? "drive sensor" : "output sensor";
    sm.quantity = o.sensing == "input" ? m0.inputQuantities[in] : m0.outputQuantities[out];
    sm.unit = o.sensing == "input" ? m0.inputUnits[in] : m0.outputUnits[out];
    sm.sampleRateHz = fs;
    sm.noiseRms = o.noiseRms;
    sm.seed = o.seed;
    sm.location = o.sensing == "input" ? m0.inputs[in] : m0.outputs[out];

    // The simulation: `adapt` false holds the configuration `start` throughout.
    auto simulate = [&](bool adapt, size_t start) -> Result<Run> {
        using RR = Result<Run>;
        auto tracker = control::ResonanceTracker::create(to);
        if (!tracker)
            return RR::failure(tracker.message());
        auto sensor = control::Sensor::create(sm);
        if (!sensor)
            return RR::failure(sensor.message());
        Run run;
        size_t current = start;
        double lastSwitch = -std::numeric_limits<double>::infinity();
        dynamics::Vector x(static_cast<size_t>(2 * n), 0.0);
        dynamics::IntegrationOptions io;
        io.method = dynamics::Method::RungeKutta4;
        io.step = Ts / substeps;
        auto yOf = [&](const dynamics::Vector& s) {
            double y = 0.0;
            for (int i = 0; i < n; ++i)
                y += Cy(i) * s[static_cast<size_t>(velocityOut ? n + i : i)];
            return y;
        };
        run.time.push_back(0.0);
        run.output.push_back(0.0);
        for (long k0 = 0; k0 < totalSamples; k0 += perChunk) {
            const long k1 = std::min(totalSamples, k0 + perChunk);
            std::vector<double> times;
            for (long k = k0; k <= k1; ++k)
                times.push_back(static_cast<double>(k) * Ts);
            const Candidate& c = cands[current];
            dynamics::Rhs rhs = [&](double t, const dynamics::Vector& s, dynamics::Vector& ds) {
                Eigen::Map<const Eigen::VectorXd> q(s.data(), n), v(s.data() + n, n);
                const Eigen::VectorXd a = Minv * (B * (o.amplitude * std::cos(sch.phaseAt(t))) - c.C * v - c.K * q);
                for (int i = 0; i < n; ++i) {
                    ds[static_cast<size_t>(i)] = v(i);
                    ds[static_cast<size_t>(n + i)] = a(i);
                }
            };
            auto traj = dynamics::integrate(rhs, x, times, io, context);
            if (!traj)
                return RR::failure("the run did not integrate: " + traj.message());
            std::vector<double> batch;
            for (size_t q = 1; q < traj.value().time.size(); ++q) {
                const double t = traj.value().time[q];
                const double y = yOf(traj.value().state[q]);
                run.time.push_back(t);
                run.output.push_back(y);
                const double truth = o.sensing == "input" ? o.amplitude * std::cos(sch.phaseAt(t)) : y;
                if (auto r = sensor.value().sample(t, truth, Ts); r && r->valid) {
                    batch.push_back(r->value);
                    run.sensed.push_back(r->value);
                }
            }
            x = traj.value().state.back();
            const double tNow = times.back();
            auto estimates = tracker.value().push(batch);
            if (!estimates)
                return RR::failure("the tracker failed: " + estimates.message());
            std::optional<control::TrackerEstimate> last;
            for (const auto& e : estimates.value()) {
                run.estimates.push_back(e);
                last = e;
            }
            // The decision.
            json entry = {{"time", tNow}, {"driveHz", sch.frequency(tNow)}, {"configuration", cands[current].id}, {"peakHz", cands[current].peakHz}};
            if (last) {
                entry["estimateHz"] = last->valid ? json(last->frequencyHz) : json();
                entry["uncertaintyHz"] = last->valid ? json(last->uncertaintyHz) : json();
                entry["lock"] = std::string(control::toString(last->state));
            }
            if (adapt && last && last->valid && (!o.requireLock || last->state == control::LockState::Locked)) {
                size_t target = current;
                for (size_t i = 0; i < cands.size(); ++i)
                    if (std::abs(cands[i].peakHz - last->frequencyHz) < std::abs(cands[target].peakHz - last->frequencyHz))
                        target = i;
                const double gain = std::abs(cands[current].peakHz - last->frequencyHz) - std::abs(cands[target].peakHz - last->frequencyHz);
                if (target != current && gain > o.hysteresisHz && tNow - lastSwitch >= o.dwell) {
                    Event ev;
                    ev.time = tNow;
                    ev.from = current;
                    ev.to = target;
                    ev.estimateHz = last->frequencyHz;
                    ev.uncertaintyHz = last->uncertaintyHz;
                    ev.driveHz = sch.frequency(tNow);
                    Eigen::Map<const Eigen::VectorXd> q(x.data(), n), v(x.data() + n, n);
                    ev.x.assign(x.begin(), x.begin() + n);
                    ev.v.assign(x.begin() + n, x.end());
                    const double kinetic = 0.5 * v.dot(M * v);
                    ev.storedBefore = kinetic + 0.5 * q.dot(cands[current].K * q);
                    ev.storedAfter = kinetic + 0.5 * q.dot(cands[target].K * q);
                    ev.parametricWork = ev.storedAfter - ev.storedBefore;
                    run.events.push_back(ev);
                    current = target;
                    lastSwitch = tNow;
                    entry["switchedTo"] = cands[current].id;
                }
            }
            entry["loopLocked"] = last && last->valid && last->state == control::LockState::Locked && [&] {
                size_t nearest = 0;
                for (size_t i = 0; i < cands.size(); ++i)
                    if (std::abs(cands[i].peakHz - last->frequencyHz) < std::abs(cands[nearest].peakHz - last->frequencyHz))
                        nearest = i;
                return nearest == current;
            }();
            run.selection.push_back(current);
            run.timeline.push_back(entry);
        }
        return run;
    };

    // The phasor amplitude of a candidate's output at a drive frequency.
    std::map<std::pair<size_t, long long>, double> cache;
    auto phasor = [&](size_t c, double f) -> double {
        const auto key = std::make_pair(c, std::llround(f * 1e6));
        if (const auto it = cache.find(key); it != cache.end())
            return it->second;
        auto t = computingTransfer(cands[c].model, {f});
        const double a = t ? std::abs(t.value().H[0](static_cast<long>(out), static_cast<long>(in))) * o.amplitude : 0.0;
        cache[key] = a;
        return a;
    };
    // The envelope: the peak |y| over consecutive periods of the drive from t0 to t1.
    auto envelope = [&](const Run& run, double t0, double t1) {
        std::vector<std::pair<double, double>> env;  // (window end, peak)
        size_t k = static_cast<size_t>(std::lower_bound(run.time.begin(), run.time.end(), t0) - run.time.begin());
        double start = t0;
        while (k < run.time.size()) {
            const double end = start + 1.0 / sch.frequency(start);
            if (end > t1 + 1e-12 || end > run.time.back())
                break;
            double peak = 0.0;
            while (k < run.time.size() && run.time[k] < end) {
                peak = std::max(peak, std::abs(run.output[k]));
                ++k;
            }
            env.push_back({end, peak});
            start = end;
        }
        return env;
    };

    const size_t startIndex = 0;
    auto adaptive = simulate(o.controller == "nearest", startIndex);
    if (!adaptive)
        return R::failure(adaptive.message());
    const Run& run = adaptive.value();

    // The fixed configurations against the drive (phasor), the oracle selection, and the best fixed run measured.
    const auto full = envelope(run, 0.0, duration);
    std::vector<double> fixedMean(cands.size(), 0.0);
    double oracleMean = 0.0, adaptiveMean = 0.0;
    for (const auto& [t, peak] : full) {
        const double f = sch.frequency(t);
        double best = 0.0;
        for (size_t c = 0; c < cands.size(); ++c) {
            const double a = phasor(c, f);
            fixedMean[c] += a;
            best = std::max(best, a);
        }
        oracleMean += best;
        adaptiveMean += peak;
    }
    const double windows = std::max<size_t>(1, full.size());
    for (auto& v : fixedMean)
        v /= windows;
    oracleMean /= windows;
    adaptiveMean /= windows;
    const size_t bestFixed = static_cast<size_t>(std::max_element(fixedMean.begin(), fixedMean.end()) - fixedMean.begin());
    double fixedMeasured = std::numeric_limits<double>::quiet_NaN();
    if (o.controller == "nearest") {
        auto fixedRun = simulate(false, bestFixed);
        if (!fixedRun)
            return R::failure(fixedRun.message());
        const auto fe = envelope(fixedRun.value(), 0.0, duration);
        double s = 0.0;
        for (const auto& [t, p] : fe)
            s += p;
        fixedMeasured = fe.empty() ? 0.0 : s / static_cast<double>(fe.size());
    }

    // Each switch: its cells, its cost, its transient and settling.
    const double settleBound = [&] {
        double slowest = std::numeric_limits<double>::infinity();
        for (const auto& c : cands)
            slowest = std::min(slowest, c.slowestDecay);
        return std::log(1.0 / o.settlingTolerance) / slowest;
    }();
    json events = json::array();
    double unavailable = 0.0, energy = 0.0;
    int reversals = 0, unsettled = 0;
    double maxUncertainty = 0.0;
    for (size_t e = 0; e < run.events.size(); ++e) {
        const Event& ev = run.events[e];
        double next = e + 1 < run.events.size() ? run.events[e + 1].time : duration;
        for (size_t k = 1; k < sch.t.size(); ++k)
            if (sch.f[k] != sch.f[k - 1] && sch.t[k - 1] >= ev.time) {
                next = std::min(next, sch.t[k - 1]);  // the drive's frequency starts to change: a new operating condition
                break;
            }
        const auto env = envelope(run, ev.time, next);
        std::optional<size_t> lastOutside;
        for (size_t k = 0; k < env.size(); ++k) {
            const double target = phasor(ev.to, sch.frequency(env[k].first));
            if (std::abs(env[k].second - target) > o.settlingTolerance * target)
                lastOutside = k;
        }
        json settling;
        if (env.empty()) {
            settling = {{"settled", false}, {"reason", "the next switch or the end came within one drive period"}};
            ++unsettled;
        } else if (!lastOutside) {
            settling = {{"settled", true}, {"time", 0.0}};
        } else if (*lastOutside + 1 < env.size()) {
            settling = {{"settled", true}, {"time", env[*lastOutside].first - ev.time}};
            unavailable += env[*lastOutside].first - ev.time;
        } else {
            settling = {{"settled", false}, {"reason", "the output had not settled when the next switch or the end came"}};
            unavailable += next - ev.time;
            ++unsettled;
        }
        int cells = 0;
        json cellMap = json::object();
        for (const auto& [region, list] : switchedCells(design, *w, cands[ev.from].id, cands[ev.to].id)) {
            cellMap[region] = list;
            cells += static_cast<int>(list.size());
        }
        energy += cells * o.switchEnergyPerCell;
        if (e > 0 && run.events[e - 1].from == ev.to && ev.time - run.events[e - 1].time < 2.0 * settleBound)
            ++reversals;
        maxUncertainty = std::max(maxUncertainty, ev.uncertaintyHz);
        events.push_back({{"time", ev.time},
                          {"from", cands[ev.from].id},
                          {"to", cands[ev.to].id},
                          {"estimateHz", ev.estimateHz},
                          {"uncertaintyHz", ev.uncertaintyHz},
                          {"driveHz", ev.driveHz},
                          {"selectedPeakHz", cands[ev.to].peakHz},
                          {"cellsSwitched", cellMap},
                          {"cellCount", cells},
                          {"controlEnergy", cells * o.switchEnergyPerCell},
                          {"state", {{"displacement", ev.x}, {"velocity", ev.v}}},
                          {"parametricWork", ev.parametricWork},
                          {"storedBefore", ev.storedBefore},
                          {"storedAfter", ev.storedAfter},
                          {"settling", settling},
                          {"steadyTarget", phasor(ev.to, sch.frequency(next))}});
    }
    // The tracker against the truth: for a linear network, the response oscillates at the drive's frequency.
    const auto summary = control::summarize(run.estimates, [&](double t) { return sch.frequency(t); });
    double firstLoopLock = -1.0;
    int loopLocked = 0;
    for (const auto& e : run.timeline)
        if (e.value("loopLocked", false)) {
            ++loopLocked;
            if (firstLoopLock < 0.0)
                firstLoopLock = e["time"].get<double>();
        }
    for (const auto& e : run.estimates)
        if (e.valid)
            maxUncertainty = std::max(maxUncertainty, e.uncertaintyHz);
    // The adaptation latency: from each change of the drive's frequency to the selection of the
    // candidate nearest the true frequency.
    json latencies = json::array();
    for (size_t k = 1; k < sch.t.size(); ++k) {
        if (sch.f[k] == sch.f[k - 1] || sch.t[k - 1] >= duration)
            continue;
        const double tc = sch.t[k - 1];
        const double fAfter = sch.f[k];
        size_t nearest = 0;
        for (size_t i = 0; i < cands.size(); ++i)
            if (std::abs(cands[i].peakHz - fAfter) < std::abs(cands[nearest].peakHz - fAfter))
                nearest = i;
        json row = {{"changeStarts", tc}, {"toHz", fAfter}, {"nearest", cands[nearest].id}};
        for (size_t p = 0; p < run.selection.size(); ++p) {
            const double tp = run.timeline[p]["time"].get<double>();
            if (tp >= tc && run.selection[p] == nearest) {
                bool held = true;
                for (size_t q = p; q < run.selection.size() && run.timeline[q]["time"].get<double>() <= std::min(duration, sch.t[k] + settleBound); ++q)
                    held = held && run.selection[q] == nearest;
                if (held) {
                    row["selectedAt"] = tp;
                    row["latency"] = tp - tc;
                    break;
                }
            }
        }
        latencies.push_back(row);
    }

    // The candidates.
    json candidates = json::array();
    for (size_t c = 0; c < cands.size(); ++c)
        candidates.push_back({{"configuration", cands[c].id},
                              {"configurationKey", cands[c].key},
                              {"peakHz", cands[c].peakHz},
                              {"slowestDecayRate", cands[c].slowestDecay},
                              {"meanPhasorAmplitude", fixedMean[c]},
                              {"materialState", cands[c].material}});
    // The records.
    computing::ComputationRecord physical = m0.record;
    physical.configurationKey.clear();
    physical.assumptions.push_back("the candidates' networks resolved through their material states; a switch changes the stiffnesses at once with a continuous state");
    physical.omittedEffects.push_back("the switch's electrical transient (an ideal switch)");
    computing::ComputationRecord digital;
    digital.computation = computing::ComputationClass::Digital;
    digital.label = computing::DataLabel::Synthetic;
    digital.producedBy = "control::Sensor, control::ResonanceTracker (spectral peak) and the nearest-peak selection of coupling/ComputingAdaptive";
    digital.producedByVersion = "1";
    digital.assumptions = {"the sensor's stated noise, seeded; the tracker's window and lock rule", "the selection acts at the end of each control period"};
    computing::ComputationRecord overall;
    const bool hybrid = o.controller == "nearest";
    overall.computation = hybrid ? computing::ComputationClass::Hybrid : physical.computation;
    overall.label = computing::DataLabel::Simulated;
    overall.producedBy = "coupling/ComputingAdaptive";
    overall.producedByVersion = "1";
    overall.modelFidelity = physical.modelFidelity;
    overall.omittedEffects = physical.omittedEffects;
    if (hybrid)
        overall.hybridSplit = "physical: the programmed network's response, simulated reduced-order; digital: the sensing, the tracking and the "
                              "selection of the configuration (a simulated controller acting on synthetic measurements)";
    if (auto st = computing::validate(overall); !st)
        return R::failure("the run's record is not valid: " + st.message());
    const bool dwellCovers = o.dwell >= settleBound;
    const bool hysteresisCovers = o.hysteresisHz >= 2.0 * maxUncertainty;
    json stability = {
        {"settlingBound", settleBound},
        {"settlingBoundHow", "ln(1 / tolerance) / the smallest modal decay rate of the candidates"},
        {"dwell", o.dwell},
        {"dwellCoversSettling", dwellCovers},
        {"hysteresisHz", o.hysteresisHz},
        {"largestEstimateUncertaintyHz", maxUncertainty},
        {"hysteresisCoversUncertainty", hysteresisCovers},
        {"reversals", reversals},
        {"unsettledSwitches", unsettled},
        {"verdict", reversals > 0 ? "reversals observed: the selection chattered"
                                  : (dwellCovers && hysteresisCovers && unsettled == 0 ? "stable by the stated criteria"
                                                                                       : "no reversal observed, but the stated criteria are not met")},
        {"note", "sufficient criteria stated, not a proof: a dwell of at least the settling bound lets each transient decay before the next "
                 "switch; a hysteresis of at least twice the estimates' uncertainty keeps their noise from toggling the selection"}};
    json timelineOut = run.timeline;
    json result = {
        {"format", "resonant.computing-adaptive"},
        {"device", dev->identity.id},
        {"controller", o.controller},
        {"sensing", o.sensing},
        {"drive", {{"channel", m0.inputs[in]}, {"amplitude", o.amplitude}, {"unit", m0.inputUnits[in]}, {"schedule", o.schedule}}},
        {"output", {{"channel", m0.outputs[out]}, {"unit", m0.outputUnits[out]}}},
        {"candidates", candidates},
        {"adaptation",
         {{"passive", {{"present", false}, {"why", "the implemented mechanisms (a shunted piezoelectric layer) respond linearly: the material does not change "
                                                    "with the stimulus by itself"}}},
          {"active", {{"present", hybrid && !run.events.empty()}, {"how", "the shunts across the cells' electrodes switched: the material state changed"}}},
          {"computational", {{"present", hybrid}, {"how", "the tracker's estimate and the selection of the configuration by a digital controller"}}}}},
        {"stateEstimation",
         {{"operatingCondition", "the drive frequency by the resonance tracker (spectral peak) from the " + o.sensing + " sensor, with its uncertainty"},
          {"materialState", "the commanded state: a shunt switches at once (RES-PHC-058); no material-state sensor is modelled"}}},
        {"tracking",
         {{"sampleRateHz", fs},
          {"windowSeconds", window},
          {"controlPeriod", static_cast<double>(perChunk) * Ts},
          {"updates", summary.updates},
          {"valid", summary.valid},
          {"locked", summary.locked},
          {"timeToLock", summary.timeToLock},
          {"lossOfLockEvents", summary.lossOfLockEvents},
          {"meanLatency", summary.meanLatency},
          {"rmsErrorHz", summary.rmsErrorHz},
          {"coverage", summary.coverage}}},
        {"lock", {{"loopLockedFirstAt", firstLoopLock >= 0.0 ? json(firstLoopLock) : json()},
                  {"loopLockedFraction", run.timeline.empty() ? 0.0 : static_cast<double>(loopLocked) / static_cast<double>(run.timeline.size())},
                  {"how", "the loop is locked when the tracker is locked and the configuration in place is the one nearest the estimate"}}},
        {"switches", events},
        {"adaptationLatency", latencies},
        {"overhead",
         {{"switches", run.events.size()},
          {"controlEnergy", energy},
          {"controlEnergyNote", "the stated switch energy per cell times the cells switched; the switch is not modelled"},
          {"settlingTime", unavailable},
          {"unavailableFraction", unavailable / duration},
          {"trackerLatency", summary.meanLatency}}},
        {"stability", stability},
        {"performance",
         {{"channel", m0.outputs[out]},
          {"unit", m0.outputUnits[out]},
          {"adaptiveMeanAmplitude", adaptiveMean},
          {"bestFixedConfiguration", cands[bestFixed].id},
          {"bestFixedMeanPhasorAmplitude", fixedMean[bestFixed]},
          {"bestFixedMeanMeasuredAmplitude", std::isnan(fixedMeasured) ? json() : json(fixedMeasured)},
          {"oracleMeanPhasorAmplitude", oracleMean},
          {"note", "the mean of the output's per-period peak over the run (both runs start at rest) against the best single configuration "
                   "held throughout, and the phasor amplitudes of the configuration nearest the drive at every moment (an oracle)"}}},
        {"timeline", timelineOut},
        {"records", {{"physical", computing::toJson(physical)}, {"digital", hybrid ? computing::toJson(digital) : json()}}},
        {"record", computing::toJson(overall)},
        {"limitations",
         {"mechanical lumped networks only: the network is integrated in time through each switch",
          "the candidates differ only in their material states (shunts): the controller changes nothing the materials cannot",
          "the switch is ideal (at once) and its energy a stated figure per cell",
          "stability is assessed by stated sufficient criteria and counted reversals, not proven",
          "no hardware: the sensor is a model and its measurements synthetic"}}};
    return result;
}

}  // namespace resonant::coupling
