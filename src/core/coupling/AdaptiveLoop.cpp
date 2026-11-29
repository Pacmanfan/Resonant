#include "coupling/AdaptiveLoop.h"

#include "mechanics/TuningMechanisms.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <optional>

namespace resonant::coupling {

namespace {

constexpr double kPi = 3.14159265358979323846;

double scheduleAt(const std::vector<dynamics::SchedulePoint>& s, double t)
{
    if (s.empty())
        return 0.0;
    if (t <= s.front().time)
        return s.front().value;
    if (t >= s.back().time)
        return s.back().value;
    const auto hi = std::upper_bound(s.begin(), s.end(), t, [](double v, const dynamics::SchedulePoint& p) { return v < p.time; });
    const auto lo = hi - 1;
    return lo->value + (hi->value - lo->value) * (t - lo->time) / (hi->time - lo->time);
}

// The resonance the loop places on the estimate, for a tuning stiffness.
double targetHz(const ResonatorUnit& u, double tuning, const std::string& target)
{
    if (target == "open-circuit")
        return openCircuitHz(u, tuning);
    if (target == "mid")
        return 0.5 * (shortCircuitHz(u, tuning) + openCircuitHz(u, tuning));
    return shortCircuitHz(u, tuning);
}

// The tuning stiffness that puts that resonance at f (not limited to the range; may be negative).
double tuningFor(const ResonatorUnit& u, double f, const std::string& target)
{
    const double w2 = std::pow(2.0 * kPi * f, 2);
    const double electrical = u.coupling != 0.0 && u.capacitance > 0.0 ? u.coupling * u.coupling / u.capacitance : 0.0;
    if (target == "open-circuit")
        return u.mass * w2 - u.stiffness - electrical;
    if (target == "mid") {
        // Between the two closed forms; the mid frequency rises with the tuning stiffness: bisection.
        double lo = u.mass * w2 - u.stiffness - electrical, hi = u.mass * w2 - u.stiffness;
        for (int i = 0; i < 80; ++i) {
            const double mid = 0.5 * (lo + hi);
            const double fm = 0.5 * (std::sqrt(std::max(0.0, u.stiffness + mid) / u.mass) + std::sqrt(std::max(0.0, u.stiffness + mid + electrical) / u.mass)) / (2.0 * kPi);
            (fm < f ? lo : hi) = mid;
        }
        return 0.5 * (lo + hi);
    }
    return u.mass * w2 - u.stiffness;
}

}  // namespace

Status TuningMechanism::validate() const
{
    if (kind == "idealized")
        return Status::success();
    if (kind == "preload")
        return baseStiffness > 0.0 && eulerLoad > 0.0 ? Status::success()
                                                      : Status::failure("a preload mechanism needs the mode's base stiffness and the Euler load (both positive)");
    if (kind == "shunt")
        return coupling != 0.0 && capacitance > 0.0 ? Status::success()
                                                    : Status::failure("a shunt mechanism needs the tuning transducer's coupling and capacitance");
    return Status::failure("unknown tuning mechanism '" + kind + "' (idealized, preload, shunt)");
}

// The laws are those of mechanics/TuningMechanisms.h. The resonator's own spring carries the
// mode's stiffness without tuning (k0, or the short-circuit stiffness), so the tuning spring
// holds what the mechanism adds: k0 T / P_E for a tension T, theta^2 / (C_p + C_s) for a shunt C_s.
double TuningMechanism::stiffness(double p) const
{
    if (kind == "preload") {
        mechanics::PreloadTuning beam;
        beam.baseStiffness = baseStiffness;
        beam.eulerLoad = eulerLoad;
        return beam.stiffness(p) - baseStiffness;
    }
    if (kind == "shunt") {
        mechanics::ShuntTuning shunt;  // a short-circuit stiffness of zero: only the electrodes' part
        shunt.coupling = coupling;
        shunt.capacitance = capacitance;
        return shunt.stiffness(p);
    }
    return p;
}

double TuningMechanism::outputFor(double k) const
{
    if (kind == "preload")
        return k * eulerLoad / baseStiffness;
    if (kind == "shunt")
        return k > 0.0 ? coupling * coupling / k - capacitance : std::numeric_limits<double>::infinity();
    return k;
}

std::string TuningMechanism::outputUnit() const
{
    return kind == "preload" ? "N" : kind == "shunt" ? "F" : "N/m";
}

std::string TuningMechanism::label() const
{
    if (kind == "preload")
        return "axial preload of a pinned beam (stiffness k0 T / P_E added by the tension T)";
    if (kind == "shunt")
        return "capacitive shunt of a tuning transducer (stiffness theta^2 / (C + C_s) added)";
    return "idealized control input (no physical mechanism modelled)";
}

Status TuningLoop::validate(const AdaptivePlant& plant) const
{
    if (!enabled)
        return Status::success();
    if (Status s = mechanism.validate(); !s)
        return s;
    if (Status s = sensor.validate(); !s)
        return s;
    if (Status s = actuator.validate(); !s)
        return s;
    control::TrackerOptions t = tracker;
    t.sampleRateHz = sensor.sampleRateHz;
    if (Status s = t.validate(); !s)
        return s;
    if (t.method != control::TrackingMethod::SpectralPeak)
        return Status::failure("the retuning loop tracks the excitation frequency with the spectral-peak method: the other methods estimate the plant's own frequency, "
                               "which this loop sets itself");
    if (!(controlPeriod > 0.0) || deadbandHz < 0.0 || minimumConfidence < 0.0 || minimumConfidence > 1.0 || holdTimeout < 0.0 || verifySeconds < 0.0 ||
        sensorPower < 0.0 || electronicsPower < 0.0 || standbyPower < 0.0)
        return Status::failure("the loop needs a positive control period, a non-negative dead band and powers, and a confidence limit in [0, 1]");
    if (target != "short-circuit" && target != "open-circuit" && target != "mid")
        return Status::failure("the target resonance is short-circuit, open-circuit or mid");
    const int n = static_cast<int>(plant.units.size());
    if (unit >= n)
        return Status::failure("the loop names a resonator that does not exist");
    bool any = false;
    for (int i = 0; i < n; ++i) {
        const ResonatorUnit& u = plant.units[static_cast<size_t>(i)];
        if (!u.tunable || (unit >= 0 && unit != i))
            continue;
        any = true;
        // The actuator's range, through the mechanism, must lie inside the tuning spring's range, and the initial states must agree.
        if (!std::isfinite(actuator.minimum) || !std::isfinite(actuator.maximum))
            return Status::failure("the tuning actuator needs a finite range: no mechanism has an unlimited stroke");
        // The mechanism's own model bounds the stroke: a beam buckles at -P_E, and a shunt capacitance is not negative.
        if (mechanism.kind == "preload" && !(actuator.minimum > -mechanism.eulerLoad))
            return Status::failure("the preload actuator's range reaches the buckling load -P_E = " + std::to_string(-mechanism.eulerLoad) + " N, where the model no longer holds");
        if (mechanism.kind == "shunt" && actuator.minimum < 0.0)
            return Status::failure("a shunt capacitance cannot be negative: a negative capacitance is an active circuit, which is not modelled");
        const double a = mechanism.stiffness(actuator.minimum), b = mechanism.stiffness(actuator.maximum);
        const double lo = std::min(a, b), hi = std::max(a, b), tolerance = 1e-9 * (1.0 + u.tuningMaximum);
        if (lo < u.tuningMinimum - tolerance || hi > u.tuningMaximum + tolerance)
            return Status::failure("the actuator's range gives the tuning spring of '" + u.name + "' a stiffness outside its range [" + std::to_string(u.tuningMinimum) +
                                   ", " + std::to_string(u.tuningMaximum) + "] N/m");
        if (std::abs(mechanism.stiffness(actuator.initial) - u.tuningBase) > tolerance)
            return Status::failure("the tuning spring of '" + u.name + "' starts at " + std::to_string(u.tuningBase) + " N/m but the actuator's initial output gives " +
                                   std::to_string(mechanism.stiffness(actuator.initial)) + " N/m");
    }
    if (!any)
        return Status::failure("the loop is enabled but no resonator it may retune is tunable");
    return Status::success();
}

Result<AdaptiveRecord> runAdaptive(const AdaptivePlant& plant, const TuningLoop& loop, const AdaptiveRunOptions& o, JobContext* context)
{
    using R = Result<AdaptiveRecord>;
    auto built = stateModel(plant);
    if (!built)
        return R::failure(built.message());
    const PlantModel& pm = built.value();
    const PlantLayout& l = pm.layout;
    const int n = l.units;
    if (Status s = loop.validate(plant); !s)
        return R::failure(s.message());
    if (!(o.duration > 0.0) || o.samples < 1 || o.samples > 100000)
        return R::failure("an adaptive run needs a positive duration and 1 to 100000 stored intervals");
    dynamics::Excitation excitation = o.baseAcceleration;
    if (Status s = excitation.prepare(); !s)
        return R::failure(s.message());
    for (size_t i = 1; i < o.stiffnessDrift.size(); ++i)
        if (!(o.stiffnessDrift[i].time > o.stiffnessDrift[i - 1].time))
            return R::failure("the times of the stiffness drift must increase");

    // The highest frequency involved sets the step.
    double fMax = 0.0;
    for (const auto& p : excitation.frequencyHz)
        fMax = std::max(fMax, p.value);
    for (const auto& t : excitation.tones)
        fMax = std::max(fMax, t.frequencyHz);
    fMax = std::max(fMax, excitation.noiseRms > 0.0 ? excitation.noiseHighHz : 0.0);
    for (const auto& u : plant.units)
        fMax = std::max(fMax, openCircuitHz(u, u.tunable ? u.tuningMaximum : 0.0));
    const double tick = loop.enabled ? 1.0 / loop.sensor.sampleRateHz : 1.0 / (20.0 * fMax);
    const int stepsPerTick = o.stepsPerTick > 0 ? o.stepsPerTick : std::max(1, static_cast<int>(std::ceil(tick * 60.0 * fMax)));
    const long ticks = static_cast<long>(std::ceil(o.duration / tick - 1e-9));
    if (ticks > 50000000L)
        return R::failure("the run needs more than 50 million sensor ticks: shorten it or lower the sample rate");
    const long ticksPerControl = loop.enabled ? std::max(1L, std::lround(loop.controlPeriod / tick)) : 0;
    const long ticksPerStore = std::max(1L, ticks / o.samples);

    // The sensed signal.
    int sensedOutput = -1;  // -1: the base acceleration
    if (loop.enabled && loop.sensed != "base-acceleration") {
        sensedOutput = pm.model.find(pm.model.outputs, loop.sensed);
        if (sensedOutput < 0 || pm.model.outputs[static_cast<size_t>(sensedOutput)].role != dynamics::Role::Measured)
            return R::failure("the sensed signal '" + loop.sensed + "' is not a measurable output of the plant (base-acceleration, <unit>.position, .speed, .acceleration, .load-voltage)");
    }

    std::vector<control::Actuator> actuators;   // one per tunable unit the loop may retune
    std::vector<int> actuatorOfUnit(static_cast<size_t>(n), -1);
    std::vector<double> command;                // per actuator, in the mechanism's unit
    std::optional<control::Sensor> sensor;
    std::optional<control::ResonanceTracker> tracker;
    control::TrackerOptions trackerOptions = loop.tracker;
    if (loop.enabled) {
        for (int i = 0; i < n; ++i)
            if (plant.units[static_cast<size_t>(i)].tunable && (loop.unit < 0 || loop.unit == i)) {
                auto a = control::Actuator::create(loop.actuator);
                if (!a)
                    return R::failure(a.message());
                actuatorOfUnit[static_cast<size_t>(i)] = static_cast<int>(actuators.size());
                actuators.push_back(a.take());
                command.push_back(loop.actuator.initial);
            }
        auto s = control::Sensor::create(loop.sensor);
        if (!s)
            return R::failure(s.message());
        sensor = s.take();
        trackerOptions.sampleRateHz = loop.sensor.sampleRateHz;
        auto t = control::ResonanceTracker::create(trackerOptions);
        if (!t)
            return R::failure(t.message());
        tracker = t.take();
    }
    const double holdTimeout = loop.holdTimeout > 0.0 ? loop.holdTimeout : 5.0 * loop.controlPeriod;
    const double verifySeconds = loop.verifySeconds > 0.0 ? loop.verifySeconds : 20.0 * loop.controlPeriod;

    AdaptiveRecord out;
    out.resonanceHz.assign(static_cast<size_t>(n), {});
    out.loadPower.assign(static_cast<size_t>(n), {});
    out.peakDisplacement.assign(static_cast<size_t>(n), {});
    out.tuningStiffness.assign(static_cast<size_t>(n), {});
    bool nonlinear = false;
    for (const auto& u : plant.units)
        nonlinear = nonlinear || u.cubic != 0.0;
    out.adaptation = loop.enabled ? "active: " + loop.mechanism.label() + (nonlinear ? "; with passive nonlinear stiffness" : "")
                                  : nonlinear ? "passive (nonlinear stiffness; no sensor, no actuator)" : "none (fixed parameters)";

    dynamics::IntegrationOptions io;
    io.step = tick / stepsPerTick;
    io.maximumSteps = (ticks + 1) * static_cast<long>(stepsPerTick) + 8;
    dynamics::Integrator integrator(io);
    dynamics::Vector x(static_cast<size_t>(l.order), 0.0), inputs(static_cast<size_t>(l.inputs), 0.0);
    std::vector<double> tuning(static_cast<size_t>(n), 0.0);  // each unit's tuning stiffness now (0 for a unit without a tuning spring)
    bool driftLimited = false;
    const auto setControls = [&](double t) {
        const double drift = scheduleAt(o.stiffnessDrift, t);
        for (int i = 0; i < n; ++i) {
            const ResonatorUnit& u = plant.units[static_cast<size_t>(i)];
            const int k = l.tunableOfUnit[static_cast<size_t>(i)];
            if (k < 0)
                continue;
            const int a = actuatorOfUnit[static_cast<size_t>(i)];
            double value = (a >= 0 ? loop.mechanism.stiffness(actuators[static_cast<size_t>(a)].output()) : u.tuningBase) + drift;
            if (value < u.tuningMinimum || value > u.tuningMaximum) {
                if (!driftLimited)
                    out.log.push_back("t = " + std::to_string(t) + " s: the drift took the tuning spring of '" + u.name + "' to the end of its range; it is held there");
                driftLimited = true;
                value = std::clamp(value, u.tuningMinimum, u.tuningMaximum);
            }
            tuning[static_cast<size_t>(i)] = value;
            inputs[static_cast<size_t>(l.firstControl + k)] = value - u.tuningBase;
        }
    };
    double tickStart = 0.0;
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& s, dynamics::Vector& ds) {
        inputs[0] = excitation.value(t);
        pm.model.derivative(t, s, inputs, ds);
    };

    // Cumulative gross output (load energy; for a plant without any load, the mechanical loss:
    // the power the resonators absorb) for the before/after comparison of an adjustment.
    bool anyLoad = false;
    for (const auto& u : plant.units)
        anyLoad = anyLoad || u.coupling != 0.0;
    const auto gross = [&](const dynamics::Vector& s) {
        if (!anyLoad)
            return s[static_cast<size_t>(l.mechanicalLoss)];
        double g = 0.0;
        for (int i = 0; i < n; ++i)
            g += s[static_cast<size_t>(l.firstLoadEnergy + i)];
        return g;
    };
    std::deque<std::pair<double, double>> history;  // (time, cumulative gross) per control period
    struct Pending {
        size_t event;
        double measureFrom;
        double grossFrom = -1.0;
    };
    std::vector<Pending> pending;
    std::deque<control::TrackerEstimate> arriving;  // estimates not yet available (sensor latency)
    control::TrackerEstimate latest;
    bool haveLatest = false, holding = false;
    bool trackerEmpty = true;
    double trackerOrigin = 0.0;
    double lastValid = 0.0;
    std::vector<control::TrackerEstimate> all;

    std::vector<double> peak(static_cast<size_t>(n), 0.0), loadAtStore(static_cast<size_t>(n), 0.0);
    double errorSquared = 0.0, inBand = 0.0, carrierTime = 0.0, lastStore = 0.0;
    double parametricSupplied = 0.0, saturatedTime = 0.0;
    dynamics::Vector stateAtControl = x, inputsAtControl = inputs;
    setControls(0.0);
    inputs[0] = excitation.value(0.0);
    inputsAtControl = inputs;
    const dynamics::Vector start = x, inputsStart = inputs;
    double t = 0.0;

    for (long k = 0; k < ticks; ++k) {
        if (context && k % 4096 == 0) {
            if (context->cancelRequested())
                return R::failure("cancelled");
            context->reportProgress(static_cast<double>(k) / static_cast<double>(ticks));
        }
        tickStart = static_cast<double>(k) * tick;
        // 1-2. Sense and track.
        if (loop.enabled) {
            inputs[0] = excitation.value(tickStart);
            double value = inputs[0];
            if (sensedOutput >= 0) {
                dynamics::Vector y;
                pm.model.output(tickStart, x, inputs, y);
                value = y[static_cast<size_t>(sensedOutput)];
            }
            if (auto reading = sensor->sample(tickStart, value, tick)) {
                if (reading->valid) {
                    if (trackerEmpty)
                        trackerOrigin = reading->sampledAt;  // the tracker counts time from its first sample
                    trackerEmpty = false;
                    auto estimates = tracker->push({reading->value});
                    if (estimates)
                        for (control::TrackerEstimate e : estimates.value()) {
                            e.time += trackerOrigin + loop.sensor.latency;
                            e.observedTime += trackerOrigin;
                            e.latency += loop.sensor.latency;
                            arriving.push_back(e);
                        }
                } else {
                    // A gap in the measurement: the window is no longer contiguous. Start again.
                    if (!trackerEmpty)
                        out.log.push_back("t = " + std::to_string(tickStart) + " s: no measurement (sensor dropout); the tracker starts again");
                    auto fresh = control::ResonanceTracker::create(trackerOptions);
                    if (fresh)
                        tracker = fresh.take();
                    trackerEmpty = true;
                    arriving.clear();
                }
            }
            while (!arriving.empty() && arriving.front().time <= tickStart + 1e-12) {
                latest = arriving.front();
                haveLatest = true;
                all.push_back(latest);
                if (latest.state == control::LockState::Lost)
                    out.log.push_back("t = " + std::to_string(tickStart) + " s: " + latest.reason);
                arriving.pop_front();
            }
            // 3-5. Decide, every control period.
            if (k % ticksPerControl == 0) {
                // The parametric work the actuator supplied in the last period (work returned is not credited).
                const PlantLedger step = ledger(plant, pm, stateAtControl, inputsAtControl, x, inputs);
                parametricSupplied += std::max(0.0, step.parametricWork);
                stateAtControl = x;
                inputsAtControl = inputs;
                history.emplace_back(tickStart, gross(x));
                while (history.size() > 2 && history[1].first < tickStart - 2.0 * verifySeconds - 1.0)
                    history.pop_front();
                // An estimate older than two and a half tracker updates is stale: the tracker has
                // stopped delivering (a sensor dropout), and its last value is not acted on.
                const double updatePeriod = loop.tracker.updateSeconds > 0.0 ? loop.tracker.updateSeconds : 0.5 * loop.tracker.windowSeconds;
                const bool fresh = haveLatest && tickStart - latest.time <= 2.5 * updatePeriod;
                const bool usable = fresh && latest.valid && latest.confidence >= loop.minimumConfidence &&
                                    (!loop.requireLock || latest.state == control::LockState::Locked);
                if (usable) {
                    lastValid = tickStart;
                    if (holding)
                        out.log.push_back("t = " + std::to_string(tickStart) + " s: a valid estimate is back; the loop resumes");
                    holding = false;
                    double f = latest.frequencyHz;
                    if (loop.compensateLatency)
                        f += latest.driftHzPerSecond * (tickStart - latest.observedTime);
                    // The resonator to retune: the named one, or the tunable one whose range holds the target and whose resonance is nearest.
                    int chosen = loop.unit;
                    if (chosen < 0) {
                        double best = std::numeric_limits<double>::infinity();
                        for (int i = 0; i < n; ++i) {
                            const int a = actuatorOfUnit[static_cast<size_t>(i)];
                            if (a < 0)
                                continue;
                            const ResonatorUnit& u = plant.units[static_cast<size_t>(i)];
                            const double need = tuningFor(u, f, loop.target);
                            const double outside = std::max({0.0, u.tuningMinimum - need, need - u.tuningMaximum});
                            const double distance = std::abs(targetHz(u, loop.mechanism.stiffness(command[static_cast<size_t>(a)]), loop.target) - f);
                            // In-range candidates first (by distance); out-of-range ones by how far outside they are.
                            const double score = outside > 0.0 ? 1e6 * (1.0 + outside / u.stiffness) : distance;
                            if (score < best) {
                                best = score;
                                chosen = i;
                            }
                        }
                    }
                    const int a = actuatorOfUnit[static_cast<size_t>(chosen)];
                    const ResonatorUnit& u = plant.units[static_cast<size_t>(chosen)];
                    const double now = targetHz(u, loop.mechanism.stiffness(command[static_cast<size_t>(a)]), loop.target);
                    if (std::abs(now - f) > loop.deadbandHz) {
                        const double wanted = loop.mechanism.outputFor(tuningFor(u, f, loop.target));
                        const double limited = std::clamp(std::isfinite(wanted) ? wanted : loop.actuator.maximum, loop.actuator.minimum, loop.actuator.maximum);
                        const bool saturated = !(std::abs(limited - wanted) <= 1e-9 * (1.0 + std::abs(limited)));
                        if (std::abs(limited - command[static_cast<size_t>(a)]) > 1e-12 * (1.0 + std::abs(limited))) {
                            RetuneEvent e;
                            e.time = tickStart;
                            e.unit = chosen;
                            e.estimateHz = f;
                            e.uncertaintyHz = latest.uncertaintyHz;
                            e.fromHz = now;
                            e.toHz = targetHz(u, loop.mechanism.stiffness(limited), loop.target);
                            e.saturated = saturated;
                            // The mean output power over the verification time before the adjustment.
                            for (const auto& h : history)
                                if (h.first >= tickStart - verifySeconds - 1e-9) {
                                    if (tickStart - h.first >= 0.5 * verifySeconds)
                                        e.powerBefore = (gross(x) - h.second) / (tickStart - h.first);
                                    else
                                        e.powerBefore = -1.0;
                                    break;
                                }
                            // After: once the actuator has had time to arrive and the resonator to settle.
                            const double travel = std::abs(limited - command[static_cast<size_t>(a)]);
                            const double actuatorTime = 3.0 * loop.actuator.timeConstant + (loop.actuator.rateLimit > 0.0 ? travel / loop.actuator.rateLimit : 0.0);
                            const double settle = u.damping > 0.0 ? 3.0 * 2.0 * u.mass / u.damping : 0.0;
                            pending.push_back({out.events.size(), tickStart + actuatorTime + std::min(settle, verifySeconds)});
                            if (saturated)
                                out.log.push_back("t = " + std::to_string(tickStart) + " s: the target " + std::to_string(f) + " Hz is outside the tuning range of '" + u.name +
                                                  "'; the command is at its limit");
                            out.events.push_back(e);
                            command[static_cast<size_t>(a)] = limited;
                        }
                    }
                } else if (!holding && tickStart - lastValid > holdTimeout) {
                    holding = true;
                    out.log.push_back("t = " + std::to_string(tickStart) + " s: no usable estimate for " + std::to_string(holdTimeout) +
                                      " s (" + (!haveLatest ? std::string("none yet") : !fresh ? std::string("the tracker delivers none") : latest.valid ? std::string("not locked or below the confidence limit") : latest.reason) +
                                      "); the loop holds its last command");
                }
                // 8. Verify the adjustments whose time has come.
                for (Pending& p : pending) {
                    if (p.grossFrom < 0.0 && tickStart >= p.measureFrom) {
                        p.grossFrom = gross(x);
                        p.measureFrom = tickStart;
                    } else if (p.grossFrom >= 0.0 && tickStart >= p.measureFrom + verifySeconds) {
                        RetuneEvent& e = out.events[p.event];
                        e.powerAfter = (gross(x) - p.grossFrom) / (tickStart - p.measureFrom);
                        e.verified = e.powerBefore >= 0.0;
                        e.improved = e.verified && e.powerAfter > e.powerBefore;
                        if (e.powerBefore < 0.0)
                            e.powerBefore = 0.0;
                        p.measureFrom = std::numeric_limits<double>::infinity();
                    }
                }
            }
            // 6. The actuators move for one tick.
            bool anySaturated = false;
            for (size_t a = 0; a < actuators.size(); ++a) {
                actuators[a].step(command[a], tick);
                anySaturated = anySaturated || actuators[a].saturated();
            }
            saturatedTime += anySaturated ? tick : 0.0;
        }
        // 7. The plant responds.
        setControls(tickStart);
        const double tEnd = std::min(o.duration, static_cast<double>(k + 1) * tick);
        if (!(tEnd > t))
            break;
        if (Status s = integrator.advance(rhs, t, x, tEnd); !s)
            return R::failure(s.message());
        for (int i = 0; i < n; ++i)
            peak[static_cast<size_t>(i)] = std::max(peak[static_cast<size_t>(i)], std::abs(x[static_cast<size_t>(i)]));
        // The nearest resonance against the excitation's carrier.
        if (!excitation.frequencyHz.empty() && excitation.carrierAmplitude(t) > 0.0) {
            const double f = excitation.carrierFrequencyHz(t);
            double nearest = std::numeric_limits<double>::infinity(), band = 0.0;
            for (int i = 0; i < n; ++i) {
                const ResonatorUnit& u = plant.units[static_cast<size_t>(i)];
                const double d = std::abs(targetHz(u, tuning[static_cast<size_t>(i)], loop.enabled ? loop.target : std::string("short-circuit")) - f);
                if (d < nearest) {
                    nearest = d;
                    band = u.damping / (4.0 * kPi * u.mass);  // half of the half-power bandwidth c / (2 pi m)
                }
            }
            errorSquared += nearest * nearest * tick;
            inBand += nearest <= band ? tick : 0.0;
            carrierTime += tick;
        }
        // Store.
        // Store at the end of each interval; a remainder shorter than an interval joins the last
        // one (a mean over a fraction of a period would not be a mean power).
        if (((k + 1) % ticksPerStore == 0 && ticks - (k + 1) >= ticksPerStore) || k + 1 == ticks) {
            out.time.push_back(t);
            out.excitationHz.push_back(excitation.carrierFrequencyHz(t));
            out.estimateHz.push_back(haveLatest && latest.valid ? latest.frequencyHz : 0.0);
            out.estimateUncertaintyHz.push_back(haveLatest && latest.valid ? latest.uncertaintyHz : 0.0);
            out.estimateValid.push_back(haveLatest && latest.valid);
            out.locked.push_back(haveLatest && latest.state == control::LockState::Locked);
            out.command.push_back(command.empty() ? 0.0 : command.front());
            out.actuatorOutput.push_back(actuators.empty() ? 0.0 : actuators.front().output());
            double grossNow = 0.0;
            for (int i = 0; i < n; ++i) {
                const size_t ui = static_cast<size_t>(i);
                const double loadNow = x[static_cast<size_t>(l.firstLoadEnergy + i)];
                out.resonanceHz[ui].push_back(shortCircuitHz(plant.units[ui], tuning[ui]));
                out.tuningStiffness[ui].push_back(tuning[ui]);
                out.loadPower[ui].push_back(t > lastStore ? (loadNow - loadAtStore[ui]) / (t - lastStore) : 0.0);
                out.peakDisplacement[ui].push_back(peak[ui]);
                out.peakDisplacement_ = std::max(out.peakDisplacement_, peak[ui]);
                loadAtStore[ui] = loadNow;
                peak[ui] = 0.0;
                grossNow += loadNow;
            }
            double actuatorEnergy = 0.0;
            for (const auto& a : actuators)
                actuatorEnergy += a.energy();
            const EnergyBoundary& b = o.boundary;
            const double consumed = (loop.enabled ? (b.sensor ? loop.sensorPower * t : 0.0) + (b.electronics ? loop.electronicsPower * t : 0.0) +
                                                        (b.standby ? loop.standbyPower * t : 0.0) + (b.actuator ? actuatorEnergy : 0.0) +
                                                        (b.parametric ? parametricSupplied : 0.0)
                                                  : 0.0);
            out.grossEnergy.push_back(grossNow);
            out.controlEnergy.push_back(consumed);
            out.netEnergy.push_back(b.conditioningEfficiency * grossNow - consumed);
            lastStore = t;
        }
    }

    // Totals.
    setControls(t);
    inputs[0] = excitation.value(t);
    const PlantLedger total = ledger(plant, pm, start, inputsStart, x, inputs);
    out.inputWork = total.inputWork;
    out.mechanicalLoss = total.mechanicalLoss;
    out.parametricWork = total.parametricWork;
    out.ledgerResidual = total.residual;
    out.grossEnergy_ = total.loadTotal;
    const EnergyBoundary& b = o.boundary;
    if (loop.enabled) {
        if (ticksPerControl > 0) {
            const PlantLedger last = ledger(plant, pm, stateAtControl, inputsAtControl, x, inputs);
            parametricSupplied += std::max(0.0, last.parametricWork);
        }
        out.sensorEnergy = loop.sensorPower * t;
        out.electronicsEnergy = loop.electronicsPower * t;
        out.standbyEnergy = loop.standbyPower * t;
        for (const auto& a : actuators) {
            out.actuatorEnergy += a.energy();
            out.actuatorTravel += a.travel();
        }
        out.parametricSupplied = parametricSupplied;
        out.controlEnergy_ = (b.sensor ? out.sensorEnergy : 0.0) + (b.electronics ? out.electronicsEnergy : 0.0) + (b.standby ? out.standbyEnergy : 0.0) +
                             (b.actuator ? out.actuatorEnergy : 0.0) + (b.parametric ? out.parametricSupplied : 0.0);
    }
    out.netEnergy_ = b.conditioningEfficiency * out.grossEnergy_ - out.controlEnergy_;
    out.netAveragePower = out.netEnergy_ / t;
    out.grossAveragePower = out.grossEnergy_ / t;
    out.trackingErrorRmsHz = carrierTime > 0.0 ? std::sqrt(errorSquared / carrierTime) : 0.0;
    out.timeInBandFraction = carrierTime > 0.0 ? inBand / carrierTime : 0.0;
    out.saturatedTime = saturatedTime;
    const dynamics::Excitation carrier = excitation;
    out.tracking = control::summarize(all, carrier.frequencyHz.empty() ? std::function<double(double)>() : [carrier](double time) { return carrier.carrierFrequencyHz(time); });
    out.diagnostics = integrator.diagnostics();
    return out;
}

}  // namespace resonant::coupling
