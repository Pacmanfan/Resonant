#include "control/ClosedLoop.h"

#include "control/Estimators.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <map>

namespace resonant::control {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

bool sameTime(double a, double b)
{
    return std::abs(a - b) <= 1e-9 * std::max(std::abs(a), std::abs(b));
}

double limited(double v, double lo, double hi)
{
    return std::min(std::max(v, lo), hi);
}

// What the controller of a loop is told at a control instant, and what it answers.
enum class Mode { Run, Hold, Safe };
struct FreshReading {
    size_t sensor = 0;
    double value = 0.0;
};
struct Tick {
    double time = 0.0, setpoint = 0.0;
    double measurement = 0.0;              // the held reading of the primary sensor
    bool hasMeasurement = false, fresh = false;
    std::vector<FreshReading> readings;    // the valid readings that arrived at this instant, all sensors
    double lastCommand = 0.0, actuator = 0.0;
};
struct Decision {
    double command = 0.0;
    bool saturated = false;
    bool hasEstimate = false;
    double estimate = 0.0;
    std::vector<double> stateEstimate;
};
using Controller = std::function<Result<Decision>(const Tick&, Mode)>;

Status checkLoop(const dynamics::StateModel& plant, const std::vector<SensorModel>& sensors, const ActuatorModel& actuator, const LoopOptions& o)
{
    if (Status s = o.validate(); !s)
        return s;
    if (!plant.derivative || plant.states.empty())
        return Status::failure("the plant '" + plant.id + "' has no states or no derivative");
    if (!plant.output || plant.outputs.empty())
        return Status::failure("the plant '" + plant.id + "' has no outputs: there is nothing to measure or regulate");
    const int inputs = static_cast<int>(plant.inputs.size()), outputs = static_cast<int>(plant.outputs.size());
    if (o.x0.size() != plant.states.size())
        return Status::failure("the initial state has " + std::to_string(o.x0.size()) + " entries, the plant " + std::to_string(plant.states.size()) +
                               " states");
    if (o.controlInput >= inputs)
        return Status::failure("the plant has no input " + std::to_string(o.controlInput));
    if (o.controlledOutput >= outputs)
        return Status::failure("the plant has no output " + std::to_string(o.controlledOutput));
    if (sensors.empty())
        return Status::failure("a loop needs at least one sensor");
    for (const SensorModel& s : sensors) {
        if (Status v = s.validate(); !v)
            return v;
        if (s.output >= outputs)
            return Status::failure("sensor '" + s.name + "' observes output " + std::to_string(s.output) + ", the plant has " + std::to_string(outputs));
    }
    if (Status s = actuator.validate(); !s)
        return s;
    if (o.disturbance && o.disturbance(0.0).size() != plant.inputs.size())
        return Status::failure("the disturbance must give a value for each of the plant's " + std::to_string(inputs) + " inputs");
    return Status::success();
}

// The loop itself; the controller is the only part that differs between the PID and the
// state-feedback loop.
Result<LoopRecord> runLoop(const dynamics::StateModel& plant, const std::vector<SensorModel>& sensorModels, const ActuatorModel& actuatorModel,
                           const LoopOptions& o, SafetyMonitor* safety, bool hasEstimator, const Controller& controller)
{
    using R = Result<LoopRecord>;
    const double ts = o.controlSampleTime;
    const long intervals = static_cast<long>(std::floor(o.duration / ts + 1e-9));
    const size_t inputs = plant.inputs.size(), ci = static_cast<size_t>(o.controlInput), co = static_cast<size_t>(o.controlledOutput);

    std::vector<Sensor> sensors;
    for (const SensorModel& m : sensorModels) {
        auto s = Sensor::create(m);
        if (!s)
            return R::failure(s.message());
        sensors.push_back(s.take());
    }
    size_t primary = 0;
    for (size_t i = 0; i < sensorModels.size(); ++i)
        if (sensorModels[i].output == o.controlledOutput) {
            primary = i;
            break;
        }
    auto createdActuator = Actuator::create(actuatorModel);
    if (!createdActuator)
        return R::failure(createdActuator.message());
    Actuator actuator = createdActuator.take();

    if (safety) {
        std::vector<std::string> known{"setpoint", "output", "measurement", "error", "command", "actuator"};
        if (hasEstimator)
            known.push_back("estimate");
        for (const dynamics::Variable& v : plant.outputs)
            known.push_back(v.name);
        for (const Envelope& e : safety->envelopes())
            if (std::find(known.begin(), known.end(), e.signal) == known.end())
                return R::failure("the safety envelope names the signal '" + e.signal + "', which the loop does not provide");
    }

    dynamics::IntegrationOptions solver = o.solver;
    if (!(solver.step > 0.0))
        solver.step = ts / 10.0;
    if (Status s = solver.validate(); !s)
        return R::failure(s.message());
    const double subStep = std::min(solver.step, ts);
    dynamics::Integrator integrator(solver);

    LoopRecord rec;
    rec.actuatorLabel = actuatorModel.label();
    const long stride = std::max<long>(1, static_cast<long>(std::ceil(static_cast<double>(intervals + 1) / std::max(o.samples, 2))));

    dynamics::Vector x = o.x0, u(inputs, 0.0), y;
    const auto plantInput = [&](double t, double control) {
        if (o.disturbance)
            u = o.disturbance(t);
        else
            std::fill(u.begin(), u.end(), 0.0);
        if (u.size() != inputs)
            u.assign(inputs, kNaN);  // caught as a non-finite state
        u[ci] += control;
    };
    const auto trueOutputs = [&](double t) {
        plantInput(t, actuator.output());
        plant.output(t, x, u, y);
    };

    std::vector<std::deque<Reading>> pending(sensors.size());
    std::vector<double> held(sensors.size(), 0.0);
    std::vector<bool> hasHeld(sensors.size(), false);
    std::deque<std::pair<double, double>> commands;  // (the time it takes effect, the command)
    double lastCommand = actuatorModel.initial, activeCommand = actuatorModel.initial;
    double lastEstimate = kNaN;
    bool lastSaturated = false, safeMode = false;

    // The fine series of the true output, for the metrics.
    std::vector<double> fineTime, fineOutput, fineError;
    double stepTime = 0.0, stepFrom = 0.0, previousSetpoint = 0.0, finalSetpoint = 0.0;
    size_t stepIndex = 0;
    double iae = 0.0, ise = 0.0, effort = 0.0, saturationTime = 0.0;

    double t = 0.0;
    for (long k = 0; k <= intervals; ++k) {
        const double tk = static_cast<double>(k) * ts;
        t = tk;
        trueOutputs(tk);
        if (y.size() != plant.outputs.size())
            return R::failure("the plant '" + plant.id + "' does not return its outputs");
        for (double v : y)
            if (!std::isfinite(v))
                return R::failure("the simulated loop is not finite at t = " + std::to_string(tk) + " s (it has diverged, or the model is not defined there)");

        // 1. the sensors
        Tick tick;
        tick.time = tk;
        tick.setpoint = o.setpoint ? o.setpoint(tk) : 0.0;
        for (size_t i = 0; i < sensors.size(); ++i) {
            if (auto reading = sensors[i].sample(tk, y[static_cast<size_t>(sensorModels[i].output)], ts))
                pending[i].push_back(*reading);
            bool fresh = false;
            while (!pending[i].empty() && pending[i].front().availableAt <= tk + 1e-9 * ts) {
                if (pending[i].front().valid) {
                    held[i] = pending[i].front().value;
                    hasHeld[i] = true;
                    fresh = true;
                }
                pending[i].pop_front();
            }
            if (fresh)
                tick.readings.push_back({i, held[i]});
        }
        tick.measurement = held[primary];
        tick.hasMeasurement = hasHeld[primary];
        for (const FreshReading& r : tick.readings)
            tick.fresh = tick.fresh || r.sensor == primary;
        tick.lastCommand = lastCommand;
        tick.actuator = actuator.output();
        const double trueOutput = y[co];

        if (k == 0) {
            previousSetpoint = tick.setpoint;
            stepFrom = trueOutput;
            fineTime.push_back(0.0);
            fineOutput.push_back(trueOutput);
            fineError.push_back(tick.setpoint - trueOutput);
        } else if (tick.setpoint != previousSetpoint) {
            stepTime = tk;
            stepFrom = trueOutput;
            stepIndex = fineTime.size() - 1;
            previousSetpoint = tick.setpoint;
        }
        finalSetpoint = tick.setpoint;

        // 2. the monitor
        SafetyState state = SafetyState::Normal;
        if (safety) {
            std::map<std::string, double> values{
                {"setpoint", tick.setpoint}, {"output", trueOutput}, {"command", lastCommand}, {"actuator", actuator.output()}};
            if (tick.hasMeasurement) {
                values["measurement"] = tick.measurement;
                values["error"] = tick.setpoint - tick.measurement;
            }
            if (hasEstimator && std::isfinite(lastEstimate))
                values["estimate"] = lastEstimate;
            for (size_t i = 0; i < y.size(); ++i)
                values[plant.outputs[i].name] = y[i];
            state = safety->update(tk, values, !tick.readings.empty());
        }

        // 3. the controller
        const Mode mode = state == SafetyState::Normal ? Mode::Run : state == SafetyState::SensorInvalid ? Mode::Hold : Mode::Safe;
        auto decided = controller(tick, mode);
        if (!decided)
            return R::failure(decided.message());
        const Decision& decision = decided.value();
        if (!std::isfinite(decision.command))
            return R::failure("the controller's command is not finite at t = " + std::to_string(tk) + " s");
        if (mode == Mode::Safe) {
            if (!safeMode)
                actuator.disable(actuatorModel.initial);
            safeMode = true;
            commands.clear();
            activeCommand = actuatorModel.initial;
        } else {
            if (safeMode)
                actuator.enable();
            safeMode = false;
            if (mode == Mode::Run)
                commands.push_back({tk + o.computationDelay, decision.command});
        }
        lastCommand = decision.command;
        lastSaturated = decision.saturated;
        if (decision.hasEstimate)
            lastEstimate = decision.estimate;

        if (k % stride == 0 || k == intervals) {
            rec.time.push_back(tk);
            rec.setpoint.push_back(tick.setpoint);
            rec.output.push_back(trueOutput);
            rec.measured.push_back(tick.hasMeasurement ? tick.measurement : kNaN);
            if (hasEstimator)
                rec.estimated.push_back(decision.hasEstimate ? decision.estimate : kNaN);
            rec.command.push_back(decision.command);
            rec.actuator.push_back(actuator.output());
            rec.error.push_back(tick.setpoint - trueOutput);
            rec.saturated.push_back(decision.saturated || actuator.saturated() ? 1 : 0);
            rec.safetyState.push_back(static_cast<int>(state));
            if (!decision.stateEstimate.empty()) {
                rec.stateEstimate.resize(decision.stateEstimate.size());
                for (size_t i = 0; i < decision.stateEstimate.size(); ++i)
                    rec.stateEstimate[i].push_back(decision.stateEstimate[i]);
            }
        }
        if (k == intervals)
            break;

        // 4. the plant to the next control instant, in segments that end where a command takes effect.
        const double tNext = static_cast<double>(k + 1) * ts;
        double errorBefore = tick.setpoint - trueOutput;
        while (t < tNext - 1e-9 * ts) {
            while (!commands.empty() && commands.front().first <= t + 1e-9 * ts) {
                activeCommand = commands.front().second;
                commands.pop_front();
            }
            double segmentEnd = tNext;
            if (!commands.empty() && commands.front().first < tNext - 1e-9 * ts)
                segmentEnd = commands.front().first;
            const int steps = std::max(1, static_cast<int>(std::ceil((segmentEnd - t) / subStep - 1e-9)));
            const double h = (segmentEnd - t) / steps, segmentStart = t;
            for (int i = 0; i < steps; ++i) {
                actuator.step(activeCommand, h);
                const double control = actuator.lastMean();
                const dynamics::Rhs rhs = [&](double time, const dynamics::Vector& xs, dynamics::Vector& dx) {
                    plantInput(time, control);
                    plant.derivative(time, xs, u, dx);
                };
                const double end = i + 1 == steps ? segmentEnd : segmentStart + (i + 1) * h;
                if (Status s = integrator.advance(rhs, t, x, end); !s)
                    return R::failure("the plant could not be integrated at t = " + std::to_string(t) + " s: " + s.message());
                t = end;
                for (double v : x)
                    if (!std::isfinite(v))
                        return R::failure("the simulated loop is not finite at t = " + std::to_string(t) + " s (it has diverged)");
                trueOutputs(t);
                const double errorAfter = tick.setpoint - y[co];
                iae += 0.5 * (std::abs(errorBefore) + std::abs(errorAfter)) * h;
                ise += (errorBefore * errorBefore + errorBefore * errorAfter + errorAfter * errorAfter) / 3.0 * h;
                errorBefore = errorAfter;
                effort += actuator.lastMeanSquare() * h;
                if (actuator.saturated() || (lastSaturated && !safeMode))
                    saturationTime += h;
                fineTime.push_back(t);
                fineOutput.push_back(y[co]);
                fineError.push_back(errorAfter);
            }
        }
    }

    // The metrics.
    const double duration = fineTime.back();
    rec.integralAbsoluteError = iae;
    rec.integralSquaredError = ise;
    rec.rmsError = std::sqrt(ise / duration);
    rec.controlEffort = effort;
    rec.saturationTime = saturationTime;
    rec.controlEnergy = actuator.energy();
    rec.actuatorTravel = actuator.travel();
    double tail = 0.0;
    size_t tailCount = 0;
    for (size_t i = 0; i < fineTime.size(); ++i)
        if (fineTime[i] >= 0.95 * duration) {
            tail += fineError[i];
            ++tailCount;
        }
    rec.steadyStateError = tail / static_cast<double>(std::max<size_t>(tailCount, 1));

    const double step = finalSetpoint - stepFrom;
    if (std::abs(step) <= 1e-12 * std::max(1.0, std::abs(finalSetpoint)) || stepIndex + 1 >= fineTime.size()) {
        rec.stepMetricsValid = false;
        rec.metricsNote = "no step: the output was at the final setpoint when the setpoint last changed (a regulation run), or the setpoint changed "
                          "until the end; rise time, settling time and overshoot are undefined";
        rec.riseTime = rec.settlingTime = rec.overshoot = kNaN;
    } else {
        rec.stepMetricsValid = true;
        const double sign = step > 0.0 ? 1.0 : -1.0, size = std::abs(step), band = o.settlingBand * size;
        // The progress along the step, 0 at its start and 1 at the setpoint.
        const auto progress = [&](size_t i) { return sign * (fineOutput[i] - stepFrom) / size; };
        const auto crossing = [&](double level) {
            for (size_t i = stepIndex + 1; i < fineTime.size(); ++i)
                if (progress(i) >= level) {
                    const double a = progress(i - 1), b = progress(i);
                    return fineTime[i - 1] + (b > a ? (level - a) / (b - a) : 1.0) * (fineTime[i] - fineTime[i - 1]);
                }
            return -1.0;
        };
        const double t10 = crossing(0.1), t90 = crossing(0.9);
        rec.riseTime = t90 < 0.0 ? -1.0 : t90 - t10;
        double peak = 0.0;
        size_t lastOutside = stepIndex;
        bool anyOutside = false;
        for (size_t i = stepIndex; i < fineTime.size(); ++i) {
            peak = std::max(peak, progress(i) - 1.0);
            if (std::abs(fineOutput[i] - finalSetpoint) > band) {
                lastOutside = i;
                anyOutside = true;
            }
        }
        rec.overshoot = peak;
        if (!anyOutside)
            rec.settlingTime = 0.0;
        else if (lastOutside + 1 >= fineTime.size())
            rec.settlingTime = -1.0;
        else {
            // Between the last sample outside the band and the next one, linearly.
            const double a = std::abs(fineOutput[lastOutside] - finalSetpoint), b = std::abs(fineOutput[lastOutside + 1] - finalSetpoint);
            const double fraction = a > b ? (a - band) / (a - b) : 1.0;
            rec.settlingTime = fineTime[lastOutside] + fraction * (fineTime[lastOutside + 1] - fineTime[lastOutside]) - stepTime;
        }
        if (rec.settlingTime < 0.0)
            rec.metricsNote = "the output was not within the settling band at the end of the run";
    }
    if (safety)
        rec.events = safety->events();
    rec.finalState = x;
    rec.diagnostics = integrator.diagnostics();
    return rec;
}

}  // namespace

Status LoopOptions::validate() const
{
    if (!std::isfinite(controlSampleTime) || controlSampleTime <= 0.0)
        return Status::failure("the control sample time must be > 0");
    if (!std::isfinite(duration) || duration < controlSampleTime)
        return Status::failure("the duration must be at least one control sample");
    if (controlInput < 0 || controlledOutput < 0)
        return Status::failure("the control input and the controlled output must be indices >= 0");
    if (!std::isfinite(computationDelay) || computationDelay < 0.0)
        return Status::failure("the computation delay must be >= 0");
    if (!std::isfinite(settlingBand) || settlingBand <= 0.0 || settlingBand >= 1.0)
        return Status::failure("the settling band must be a fraction between 0 and 1");
    if (samples < 2)
        return Status::failure("the record needs at least two samples");
    if (!std::isfinite(estimatorVariance) || estimatorVariance < 0.0)
        return Status::failure("the estimator's initial variance must be >= 0");
    for (double v : x0)
        if (!std::isfinite(v))
            return Status::failure("the initial state must be finite");
    return Status::success();
}

Result<LoopRecord> simulatePidLoop(const dynamics::StateModel& plant, const SensorModel& sensor, const PidOptions& pid, const ActuatorModel& actuator,
                                   const LoopOptions& options, SafetyMonitor* safety)
{
    using R = Result<LoopRecord>;
    if (Status s = checkLoop(plant, {sensor}, actuator, options); !s)
        return R::failure(s.message());
    auto created = PidController::create(pid);
    if (!created)
        return R::failure(created.message());
    if (!sameTime(pid.sampleTime, options.controlSampleTime))
        return R::failure("the PID's sample time must equal the loop's control sample time (its integral and derivative are scaled by it)");
    const bool hasEstimator = static_cast<bool>(options.estimator);
    if (options.feedback == Feedback::Estimate && !hasEstimator)
        return R::failure("feedback from an estimate needs an estimator hook");
    PidController controller = created.take();
    double lastCommand = actuator.initial;
    bool lastSaturated = false;
    const Controller decide = [&](const Tick& tick, Mode mode) -> Result<Decision> {
        Decision d;
        if (hasEstimator) {
            EstimatorInput in;
            in.time = tick.time;
            in.measurement = tick.measurement;
            in.hasMeasurement = tick.hasMeasurement;
            in.fresh = tick.fresh;
            in.command = tick.lastCommand;
            in.actuator = tick.actuator;
            in.setpoint = tick.setpoint;
            d.estimate = options.estimator(in);
            d.hasEstimate = std::isfinite(d.estimate);
        }
        if (mode == Mode::Safe) {
            controller.reset();
            lastCommand = actuator.initial;
            lastSaturated = false;
        } else if (mode == Mode::Run) {
            const bool usable = options.feedback == Feedback::Estimate ? d.hasEstimate : tick.hasMeasurement;
            if (usable) {
                const double fedBack = options.feedback == Feedback::Estimate ? d.estimate : tick.measurement;
                const PidController::Output out = controller.update(tick.setpoint, fedBack, options.feedforward ? options.feedforward(tick.time) : 0.0);
                lastCommand = out.value;
                lastSaturated = out.saturated;
            }
        }
        d.command = lastCommand;  // Hold: the last one
        d.saturated = lastSaturated;
        return d;
    };
    return runLoop(plant, {sensor}, actuator, options, safety, hasEstimator, decide);
}

Result<LoopRecord> simulateStateFeedbackLoop(const dynamics::StateModel& plant, const std::vector<SensorModel>& sensors, const LinearSystem& discreteModel,
                                             const Eigen::RowVectorXd& K, double N, const Eigen::MatrixXd& Q, const ActuatorModel& actuator,
                                             const LoopOptions& options, SafetyMonitor* safety)
{
    using R = Result<LoopRecord>;
    if (Status s = checkLoop(plant, sensors, actuator, options); !s)
        return R::failure(s.message());
    if (Status s = discreteModel.validate(); !s)
        return R::failure(s.message());
    if (!discreteModel.discrete() || !sameTime(discreteModel.sampleTime, options.controlSampleTime))
        return R::failure("the estimator's model must be discrete with the loop's control sample time");
    const int n = discreteModel.order(), inputs = discreteModel.inputs();
    if (K.size() != n || !K.allFinite() || !std::isfinite(N))
        return R::failure("the feedback gain must have one finite entry per state of the model, and the reference gain must be finite");
    if (inputs != 1 && inputs != static_cast<int>(plant.inputs.size()))
        return R::failure("the estimator's model must have the control input alone or all of the plant's inputs");
    const int column = inputs == 1 ? 0 : options.controlInput;
    if (options.controlledOutput >= discreteModel.outputs())
        return R::failure("the estimator's model has no output " + std::to_string(options.controlledOutput));
    std::vector<double> variances;
    for (const SensorModel& s : sensors) {
        if (s.output >= discreteModel.outputs())
            return R::failure("sensor '" + s.name + "' observes output " + std::to_string(s.output) + ", which the estimator's model does not have");
        const double sigma = s.standardUncertainty();
        if (!(sigma > 0.0))
            return R::failure("sensor '" + s.name + "' has no noise and no quantization: the Kalman filter needs a measurement variance > 0");
        variances.push_back(sigma * sigma);
    }
    if (!options.estimatorX0.empty() && static_cast<int>(options.estimatorX0.size()) != n)
        return R::failure("the estimator's initial state must have " + std::to_string(n) + " entries");
    Eigen::VectorXd xhat0 = Eigen::VectorXd::Zero(n);
    for (size_t i = 0; i < options.estimatorX0.size(); ++i)
        xhat0(static_cast<Eigen::Index>(i)) = options.estimatorX0[i];
    auto created = KalmanFilter::create(discreteModel, Q, xhat0, Eigen::MatrixXd::Identity(n, n) * options.estimatorVariance);
    if (!created)
        return R::failure(created.message());
    KalmanFilter filter = created.take();
    double lastCommand = actuator.initial;
    bool lastSaturated = false;
    const auto inputVector = [&](double value) {
        Eigen::VectorXd u = Eigen::VectorXd::Zero(inputs);
        u(column) = limited(value, actuator.minimum, actuator.maximum);
        return u;
    };
    const Controller decide = [&](const Tick& tick, Mode mode) -> Result<Decision> {
        std::vector<KalmanFilter::Measurement> z;
        for (const FreshReading& r : tick.readings)
            z.push_back({sensors[r.sensor].output, r.value, variances[r.sensor]});
        // The input of this instant, as far as the estimator knows it: its last command.
        if (Status s = filter.update(z, inputVector(tick.lastCommand)); !s)
            return Result<Decision>::failure("the Kalman filter's update failed at t = " + std::to_string(tick.time) + " s: " + s.message());
        Decision d;
        const Eigen::VectorXd& xhat = filter.state();
        d.stateEstimate.assign(xhat.data(), xhat.data() + xhat.size());
        d.hasEstimate = true;
        d.estimate = discreteModel.C.row(options.controlledOutput).dot(xhat) +
                     discreteModel.feedthrough(options.controlledOutput, column) * inputVector(tick.lastCommand)(column);
        if (mode == Mode::Run) {
            lastCommand = -(K * xhat)(0) + N * tick.setpoint;
            lastSaturated = lastCommand < actuator.minimum || lastCommand > actuator.maximum;
        } else if (mode == Mode::Safe) {
            lastCommand = actuator.initial;
            lastSaturated = false;
        }
        d.command = lastCommand;
        d.saturated = lastSaturated;
        if (Status s = filter.predict(inputVector(lastCommand)); !s)
            return Result<Decision>::failure(s.message());
        return d;
    };
    return runLoop(plant, sensors, actuator, options, safety, true, decide);
}

Result<LoopStability> pidLoopStability(const dynamics::StateModel& plant, const dynamics::Vector& x0, const dynamics::Vector& u0, const SensorModel& sensor,
                                       const PidOptions& pid, const ActuatorModel& actuator, const LoopOptions& options)
{
    using R = Result<LoopStability>;
    const double ts = options.controlSampleTime;
    if (!std::isfinite(ts) || ts <= 0.0)
        return R::failure("the control sample time must be > 0");
    if (!std::isfinite(options.computationDelay) || options.computationDelay < 0.0)
        return R::failure("the computation delay must be >= 0");
    if (Status s = sensor.validate(); !s)
        return R::failure(s.message());
    if (Status s = actuator.validate(); !s)
        return R::failure(s.message());
    auto created = PidController::create(pid);
    if (!created)
        return R::failure(created.message());
    if (!sameTime(pid.sampleTime, ts))
        return R::failure("the PID's sample time must equal the loop's control sample time");
    if (sensor.samplePeriod() > ts * (1.0 + 1e-9))
        return R::failure("the sensor is slower than the controller: a multi-rate loop is not covered by this linear analysis");
    auto lin = linearize(plant, x0, u0);
    if (!lin)
        return R::failure(lin.message());
    const LinearSystem& g = lin.value().system;
    const int ci = options.controlInput, so = sensor.output;
    if (ci < 0 || ci >= g.inputs() || so >= g.outputs())
        return R::failure("the plant has no input " + std::to_string(ci) + " or no output " + std::to_string(so));
    const double tau = actuator.timeConstant, direct = g.feedthrough(so, ci);
    if (!(tau > 0.0) && direct != 0.0)
        return R::failure("the sensed output depends on the control input directly and the actuator has no lag: the sampled loop is not covered by this "
                          "linear analysis");

    LoopStability out;
    out.equilibrium = lin.value().equilibrium;
    out.residual = lin.value().residual;
    const double sensorGain = (1.0 + sensor.gainError) * sensor.calibrationGain;
    const double latency = std::ceil(sensor.latency / ts - 1e-9) * ts;  // as the loop applies it: at the next control instant
    out.loopDelay = options.computationDelay + std::max(latency, 0.0);
    const PidController controller = created.take();
    const auto loop = [&](double w) {
        const std::complex<double> jw(0.0, w);
        const std::complex<double> hold = (1.0 - std::polar(1.0, -w * ts)) / (jw * ts);
        const std::complex<double> lag = tau > 0.0 ? 1.0 / (1.0 + jw * tau) : std::complex<double>(1.0, 0.0);
        return sensorGain * controller.frequencyResponse(w) * lag * frequencyResponse(g, w, ci, so) * hold * std::polar(1.0, -w * out.loopDelay);
    };
    out.margins = stabilityMargins(loop, 1e-6 * kPi / ts, kPi / ts, 20000);

    // The exactly sampled loop. Continuous part: the plant, and the actuator's lag as one more
    // state a (tau a' = v - a, the plant input is a); v is the held command.
    const int n = g.order(), na = n + (tau > 0.0 ? 1 : 0);
    Eigen::MatrixXd aa = Eigen::MatrixXd::Zero(na, na);
    Eigen::VectorXd ba = Eigen::VectorXd::Zero(na);
    Eigen::RowVectorXd ca = Eigen::RowVectorXd::Zero(na);
    aa.topLeftCorner(n, n) = g.A;
    ca.head(n) = g.C.row(so);
    if (tau > 0.0) {
        aa.block(0, n, n, 1) = g.B.col(ci);
        aa(n, n) = -1.0 / tau;
        ba(n) = 1.0 / tau;
        ca(n) = direct;
    } else {
        ba = g.B.col(ci);
    }
    ca *= sensorGain;
    // e^{[[A, B], [0, 0]] s} = [[Phi(s), Gamma(s)], [0, 1]].
    Eigen::MatrixXd augmented = Eigen::MatrixXd::Zero(na + 1, na + 1);
    augmented.topLeftCorner(na, na) = aa;
    augmented.block(0, na, na, 1) = ba;
    // The command of the instant k acts from t_k + delay = t_{k+q} + rest on: over a sample the
    // input is u[k-q-1] for `rest`, then u[k-q].
    int q = static_cast<int>(std::floor(out.loopDelay / ts + 1e-9));
    double rest = out.loopDelay - q * ts;
    if (rest < 1e-9 * ts)
        rest = 0.0;
    const Eigen::MatrixXd whole = matrixExponential(augmented * ts);
    const Eigen::MatrixXd phi = whole.topLeftCorner(na, na);
    Eigen::VectorXd gammaNew = whole.block(0, na, na, 1), gammaOld = Eigen::VectorXd::Zero(na);
    if (rest > 0.0) {
        const Eigen::MatrixXd late = matrixExponential(augmented * (ts - rest)), early = matrixExponential(augmented * rest);
        gammaNew = late.block(0, na, na, 1);
        gammaOld = late.topLeftCorner(na, na) * early.block(0, na, na, 1);
    }
    const int history = q + (rest > 0.0 ? 1 : 0);  // the stored past commands u[k-1] ... u[k-history]
    const bool integral = pid.gains.ki != 0.0, derivative = pid.gains.kd != 0.0;
    const int iI = na, iD = iI + (integral ? 1 : 0), iY = iD + (derivative ? 1 : 0), iH = iY + (derivative ? 1 : 0), total = iH + history;
    const double kiT = pid.gains.ki * ts, a = pid.derivativeFilterTime / (pid.derivativeFilterTime + ts), kdf = pid.gains.kd / (pid.derivativeFilterTime + ts);
    // u[k] as a row on the loop's state (setpoint zero; ym = ca x is the measurement):
    //     u = -(kp + ki T + kdf) ym + I_prev + a D_prev + kdf ym_prev.
    Eigen::RowVectorXd ku = Eigen::RowVectorXd::Zero(total);
    ku.head(na) = -(pid.gains.kp + kiT + kdf) * ca;
    if (integral)
        ku(iI) = 1.0;
    if (derivative) {
        ku(iD) = a;
        ku(iY) = kdf;
    }
    const auto commandRow = [&](int age) {  // u[k - age] as a row on the state
        if (age == 0)
            return ku;
        Eigen::RowVectorXd row = Eigen::RowVectorXd::Zero(total);
        row(iH + age - 1) = 1.0;
        return row;
    };
    Eigen::MatrixXd m = Eigen::MatrixXd::Zero(total, total);
    m.topLeftCorner(na, na) = phi;
    m.topRows(na) += gammaNew * commandRow(q);
    if (rest > 0.0)
        m.topRows(na) += gammaOld * commandRow(q + 1);
    if (integral) {
        m(iI, iI) = 1.0;
        m.block(iI, 0, 1, na) = -kiT * ca;
    }
    if (derivative) {
        m(iD, iD) = a;
        m.block(iD, 0, 1, na) = -kdf * ca;
        m(iD, iY) = kdf;
        m.block(iY, 0, 1, na) = ca;
    }
    for (int j = 0; j < history; ++j)
        m.row(iH + j) = commandRow(j);
    if (!m.allFinite())
        return R::failure("the sampled loop's matrices are not finite");
    const Eigen::EigenSolver<Eigen::MatrixXd> solver(m, false);
    out.stable = true;
    for (Eigen::Index i = 0; i < solver.eigenvalues().size(); ++i) {
        const std::complex<double> z = solver.eigenvalues()(i);
        out.closedLoopPoles.push_back(z);
        out.spectralRadius = std::max(out.spectralRadius, std::abs(z));
        out.stable = out.stable && std::abs(z) < 1.0;
    }
    out.scope = std::string("local: of the loop linearized about the given operating point (") + (out.equilibrium ? "an equilibrium" : "NOT an equilibrium") +
                " of '" + plant.id + "'), sampled every " + std::to_string(ts) +
                " s; saturation, rate limits, backlash, quantization, noise and the plant's nonlinearity are not in it";
    out.margins.scope = "margins of the loop linearized about the given operating point of '" + plant.id +
                        "', with the zero-order hold's frequency response and without aliasing; saturation, rate limits and the plant's nonlinearity "
                        "are not in them";
    return out;
}

}  // namespace resonant::control
