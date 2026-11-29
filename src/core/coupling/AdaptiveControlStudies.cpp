// The control study kinds (REQ-CHAT-20261128-127, RES-ADS-015..019):
//
//   {"kind": "closed-loop", "plant": {"model": {...}, "controlInput": "<coordinate>", "controlledOutput": "<coordinate>.position"},
//    "sensor": {"sampleRateHz", "noiseRms", "bias", "gainError", "quantization", "rangeMin", "rangeMax", "latency", "dropouts", "seed"},
//    "controller": {"kp", "ki", "kd", "outputMin", "outputMax", "derivativeFilterTime", "antiWindup": "clamp" | "back-calculation" | "none", "feedforwardGain"},
//    "actuator": {"minimum", "maximum", "rateLimit", "timeConstant", "backlash", "holdingPower", "powerPerUnitRate", "energyPerUnitSquared", "initial", "idealized"},
//    "setpoint": r | [[t, r], ...] (steps), "disturbance": {"coordinate", "force": F | [[t, F], ...]},
//    "envelopes": [{"signal", "minimum", "maximum", "holdoff"}], "measurementTimeout",
//    "computationDelay", "duration", "controlSampleTime", "samples"}
//       a PID loop around a lumped plant: the signals, the performance metrics, the stability
//       of the linearized loop with its scope, and the events of the operating constraints.
//
//   {"kind": "linear-analysis", "model": {...}, "state": [...], "input": [...]}
//       the plant linearized about an operating point: A, B, C, D, poles, controllability
//       and observability.
#include "coupling/AdaptiveStudySupport.h"

#include "control/ClosedLoop.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::coupling::adaptive {

using nlohmann::json;
using RJ = Result<json>;

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

double boundAt(const json& o, const char* key, double fallback)
{
    const auto it = o.find(key);
    return it == o.end() || it->is_null() ? fallback : numberAt(o, key, fallback);
}

json bound(double v)
{
    return std::isfinite(v) ? json(v) : json(nullptr);
}

// A piecewise-constant schedule: a number, or [[t, value], ...] where each value holds from its time on.
std::vector<std::pair<double, double>> steps(const json& v, const char* what)
{
    std::vector<std::pair<double, double>> out;
    if (v.is_number()) {
        out.emplace_back(0.0, v.get<double>());
        return out;
    }
    if (!v.is_array())
        throw std::runtime_error(std::string(what) + " is a number or a list of [time, value] steps");
    for (const json& p : v) {
        if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number())
            throw std::runtime_error(std::string(what) + " is a number or a list of [time, value] steps");
        if (!out.empty() && !(p[0].get<double>() > out.back().first))
            throw std::runtime_error(std::string("the times of ") + what + " must increase");
        out.emplace_back(p[0].get<double>(), p[1].get<double>());
    }
    return out;
}

double stepAt(const std::vector<std::pair<double, double>>& s, double t)
{
    double value = 0.0;
    for (const auto& p : s)
        if (t >= p.first - 1e-12)
            value = p.second;
    return value;
}

json stepsJson(const std::vector<std::pair<double, double>>& s)
{
    json out = json::array();
    for (const auto& p : s)
        out.push_back({p.first, p.second});
    return out;
}

struct LoopStudy {
    oscillators::NonlinearNetwork network;
    dynamics::StateModel plant;
    control::SensorModel sensor;
    control::PidOptions pid;
    control::ActuatorModel actuator;
    control::LoopOptions options;
    std::vector<std::pair<double, double>> setpoint, disturbance;
    int disturbanceInput = -1;
    std::vector<control::Envelope> envelopes;
    double measurementTimeout = 0.0;
    bool monitored = false;
    json normalized;
};

Result<LoopStudy> parseLoop(const json& study)
{
    using R = Result<LoopStudy>;
    try {
        onlyKeys(study, {"kind", "name", "id", "plant", "sensor", "controller", "actuator", "setpoint", "disturbance", "envelopes", "measurementTimeout",
                         "computationDelay", "duration", "controlSampleTime", "samples"},
                 "a closed-loop study");
        LoopStudy s;
        if (!study.contains("plant") || !study.at("plant").is_object() || !study.at("plant").contains("model"))
            return R::failure("a closed-loop study needs a plant with a model");
        const json plant = study.at("plant");
        onlyKeys(plant, {"model", "controlInput", "controlledOutput", "initial"}, "the plant");
        auto net = nonlinearNetworkFromJson(plant.at("model"));
        if (!net)
            return R::failure(net.message());
        s.network = net.take();
        auto model = oscillators::stateModel(s.network);
        if (!model)
            return R::failure(model.message());
        s.plant = model.take();
        const int n = s.network.linear.size();
        const int coordinate = plant.contains("controlInput") ? coordinateIndex(s.network, plant.at("controlInput"), "the control input") : 0;
        if (coordinate < 0)
            return R::failure("the control input is the force on a coordinate of the plant");
        s.options.controlInput = coordinate;
        const std::string controlled = plant.value("controlledOutput", s.network.linear.names[static_cast<size_t>(coordinate)] + ".position");
        s.options.controlledOutput = s.plant.find(s.plant.outputs, controlled);
        if (s.options.controlledOutput < 0 || s.plant.outputs[static_cast<size_t>(s.options.controlledOutput)].role != dynamics::Role::Measured)
            return R::failure("the controlled output '" + controlled + "' is not a measurable output of the plant (<coordinate>.position, .speed or .acceleration)");
        const json initial = plant.value("initial", json::object());
        onlyKeys(initial, {"displacement", "velocity"}, "the plant's initial state");
        const std::vector<double> x0 = initial.value("displacement", std::vector<double>(static_cast<size_t>(n), 0.0));
        const std::vector<double> v0 = initial.value("velocity", std::vector<double>(static_cast<size_t>(n), 0.0));
        if (static_cast<int>(x0.size()) != n || static_cast<int>(v0.size()) != n)
            return R::failure("the plant's initial state needs one displacement and one velocity per coordinate");
        s.options.x0 = x0;
        s.options.x0.insert(s.options.x0.end(), v0.begin(), v0.end());

        const json sj = study.value("sensor", json::object());
        onlyKeys(sj, {"name", "output", "sampleRateHz", "gainError", "bias", "noiseRms", "quantization", "rangeMin", "rangeMax", "latency", "location", "calibrationGain",
                      "calibrationOffset", "dropouts", "seed"},
                 "the sensor");
        const std::string sensed = sj.value("output", controlled);
        s.sensor.output = s.plant.find(s.plant.outputs, sensed);
        if (s.sensor.output < 0 || s.plant.outputs[static_cast<size_t>(s.sensor.output)].role != dynamics::Role::Measured)
            return R::failure("the sensor's output '" + sensed + "' is not a measurable output of the plant");
        s.sensor.name = sj.value("name", std::string("sensor"));
        s.sensor.quantity = sensed;
        s.sensor.unit = s.plant.outputs[static_cast<size_t>(s.sensor.output)].unit;
        s.options.controlSampleTime = required(study, "controlSampleTime", "a closed-loop study");
        s.sensor.sampleRateHz = numberAt(sj, "sampleRateHz", s.options.controlSampleTime > 0.0 ? 1.0 / s.options.controlSampleTime : 0.0);
        s.sensor.gainError = numberAt(sj, "gainError", 0.0);
        s.sensor.bias = numberAt(sj, "bias", 0.0);
        s.sensor.noiseRms = numberAt(sj, "noiseRms", 0.0);
        s.sensor.quantization = numberAt(sj, "quantization", 0.0);
        s.sensor.rangeMin = boundAt(sj, "rangeMin", -kInf);
        s.sensor.rangeMax = boundAt(sj, "rangeMax", kInf);
        s.sensor.latency = numberAt(sj, "latency", 0.0);
        s.sensor.location = sj.value("location", std::string());
        s.sensor.calibrationGain = numberAt(sj, "calibrationGain", 1.0);
        s.sensor.calibrationOffset = numberAt(sj, "calibrationOffset", 0.0);
        s.sensor.seed = sj.value("seed", static_cast<std::uint64_t>(1));
        const json dropouts = sj.value("dropouts", json::array());
        for (const json& d : dropouts) {
            if (!d.is_array() || d.size() != 2 || !d[0].is_number() || !d[1].is_number())
                return R::failure("a sensor dropout is a pair [from, to] of times");
            s.sensor.dropouts.emplace_back(d[0].get<double>(), d[1].get<double>());
        }
        if (Status v = s.sensor.validate(); !v)
            return R::failure(v.message());

        const json cj = study.value("controller", json::object());
        onlyKeys(cj, {"type", "kp", "ki", "kd", "outputMin", "outputMax", "derivativeFilterTime", "antiWindup", "trackingTime", "feedforwardGain"}, "the controller");
        if (cj.value("type", std::string("pid")) != "pid")
            return R::failure("the closed-loop study runs a PID controller (state feedback, observers and Kalman filters are available in the control module, not as a study)");
        s.pid.gains = {numberAt(cj, "kp", 0.0), numberAt(cj, "ki", 0.0), numberAt(cj, "kd", 0.0)};
        s.pid.sampleTime = s.options.controlSampleTime;
        s.pid.outputMin = boundAt(cj, "outputMin", -kInf);
        s.pid.outputMax = boundAt(cj, "outputMax", kInf);
        s.pid.derivativeFilterTime = numberAt(cj, "derivativeFilterTime", 0.0);
        s.pid.trackingTime = numberAt(cj, "trackingTime", 0.0);
        s.pid.feedforwardGain = numberAt(cj, "feedforwardGain", 0.0);
        const std::string windup = cj.value("antiWindup", std::string("clamp"));
        if (windup == "clamp")
            s.pid.antiWindup = control::PidOptions::AntiWindup::Clamp;
        else if (windup == "back-calculation")
            s.pid.antiWindup = control::PidOptions::AntiWindup::BackCalculation;
        else if (windup == "none")
            s.pid.antiWindup = control::PidOptions::AntiWindup::None;
        else
            return R::failure("the anti-windup is clamp, back-calculation or none");
        if (Status v = s.pid.validate(); !v)
            return R::failure(v.message());

        const json aj = study.value("actuator", json::object());
        onlyKeys(aj, {"name", "minimum", "maximum", "rateLimit", "timeConstant", "backlash", "holdingPower", "powerPerUnitRate", "energyPerUnitSquared", "initial", "idealized"},
                 "the actuator");
        s.actuator.name = aj.value("name", std::string("force actuator"));
        s.actuator.unit = s.network.forceUnit;
        s.actuator.minimum = boundAt(aj, "minimum", -kInf);
        s.actuator.maximum = boundAt(aj, "maximum", kInf);
        s.actuator.rateLimit = numberAt(aj, "rateLimit", 0.0);
        s.actuator.timeConstant = numberAt(aj, "timeConstant", 0.0);
        s.actuator.backlash = numberAt(aj, "backlash", 0.0);
        s.actuator.holdingPower = numberAt(aj, "holdingPower", 0.0);
        s.actuator.powerPerUnitRate = numberAt(aj, "powerPerUnitRate", 0.0);
        s.actuator.energyPerUnitSquared = numberAt(aj, "energyPerUnitSquared", 0.0);
        s.actuator.initial = numberAt(aj, "initial", 0.0);
        // A force with no limits, no lag and no energy is a mathematical input, and is labelled so unless the study says otherwise.
        const bool bare = !std::isfinite(s.actuator.minimum) && !std::isfinite(s.actuator.maximum) && s.actuator.rateLimit == 0.0 && s.actuator.timeConstant == 0.0;
        s.actuator.idealized = aj.value("idealized", bare);
        if (Status v = s.actuator.validate(); !v)
            return R::failure(v.message());

        s.setpoint = steps(study.value("setpoint", json(0.0)), "the setpoint");
        if (study.contains("disturbance")) {
            const json dj = study.at("disturbance");
            onlyKeys(dj, {"coordinate", "force"}, "the disturbance");
            s.disturbanceInput = dj.contains("coordinate") ? coordinateIndex(s.network, dj.at("coordinate"), "the disturbance") : coordinate;
            if (s.disturbanceInput < 0)
                return R::failure("the disturbance is a force on a coordinate of the plant");
            s.disturbance = steps(dj.value("force", json(0.0)), "the disturbance force");
        }
        s.options.duration = required(study, "duration", "a closed-loop study");
        s.options.computationDelay = numberAt(study, "computationDelay", 0.0);
        s.options.samples = integerAt(study, "samples", 1000);
        if (s.options.samples < 2 || s.options.samples > 20000)
            return R::failure("the stored samples are 2 to 20000");
        if (study.contains("envelopes") || study.contains("measurementTimeout")) {
            s.monitored = true;
            const json envelopes = study.value("envelopes", json::array());
            for (const json& e : envelopes) {
                onlyKeys(e, {"signal", "minimum", "maximum", "holdoff"}, "an envelope");
                control::Envelope env;
                env.signal = e.value("signal", std::string());
                env.minimum = boundAt(e, "minimum", -kInf);
                env.maximum = boundAt(e, "maximum", kInf);
                env.holdoff = numberAt(e, "holdoff", 0.0);
                if (env.signal.empty() || !(env.maximum >= env.minimum) || env.holdoff < 0.0)
                    return R::failure("an envelope names a signal and has minimum <= maximum and a non-negative hold-off");
                s.envelopes.push_back(env);
            }
            s.measurementTimeout = numberAt(study, "measurementTimeout", 5.0 * s.options.controlSampleTime);
            if (!(s.measurementTimeout > 0.0))
                return R::failure("the measurement timeout must be positive");
        }
        const auto setpoint = s.setpoint;
        s.options.setpoint = [setpoint](double t) { return stepAt(setpoint, t); };
        if (s.disturbanceInput >= 0) {
            const auto disturbance = s.disturbance;
            const int input = s.disturbanceInput;
            const size_t inputs = s.plant.inputs.size();
            s.options.disturbance = [disturbance, input, inputs](double t) {
                dynamics::Vector u(inputs, 0.0);
                u[static_cast<size_t>(input)] = stepAt(disturbance, t);
                return u;
            };
        }
        if (Status v = s.options.validate(); !v)
            return R::failure(v.message());
        json dropoutsJson = json::array();
        for (const auto& d : s.sensor.dropouts)
            dropoutsJson.push_back({d.first, d.second});
        json envelopesJson = json::array();
        for (const auto& e : s.envelopes)
            envelopesJson.push_back({{"signal", e.signal}, {"minimum", bound(e.minimum)}, {"maximum", bound(e.maximum)}, {"holdoff", e.holdoff}});
        s.normalized = {{"kind", "closed-loop"},
                        {"name", study.value("name", std::string("Closed loop"))},
                        {"plant", {{"model", toJson(s.network)}, {"controlInput", coordinateName(s.network, coordinate)}, {"controlledOutput", controlled},
                                   {"initial", {{"displacement", x0}, {"velocity", v0}}}}},
                        {"sensor", {{"name", s.sensor.name}, {"output", sensed}, {"sampleRateHz", s.sensor.sampleRateHz}, {"gainError", s.sensor.gainError},
                                    {"bias", s.sensor.bias}, {"noiseRms", s.sensor.noiseRms}, {"quantization", s.sensor.quantization}, {"rangeMin", bound(s.sensor.rangeMin)},
                                    {"rangeMax", bound(s.sensor.rangeMax)}, {"latency", s.sensor.latency}, {"location", s.sensor.location},
                                    {"calibrationGain", s.sensor.calibrationGain}, {"calibrationOffset", s.sensor.calibrationOffset}, {"dropouts", dropoutsJson},
                                    {"seed", s.sensor.seed}}},
                        {"controller", {{"type", "pid"}, {"kp", s.pid.gains.kp}, {"ki", s.pid.gains.ki}, {"kd", s.pid.gains.kd}, {"outputMin", bound(s.pid.outputMin)},
                                        {"outputMax", bound(s.pid.outputMax)}, {"derivativeFilterTime", s.pid.derivativeFilterTime}, {"antiWindup", windup},
                                        {"trackingTime", s.pid.trackingTime}, {"feedforwardGain", s.pid.feedforwardGain}}},
                        {"actuator", {{"name", s.actuator.name}, {"minimum", bound(s.actuator.minimum)}, {"maximum", bound(s.actuator.maximum)},
                                      {"rateLimit", s.actuator.rateLimit}, {"timeConstant", s.actuator.timeConstant}, {"backlash", s.actuator.backlash},
                                      {"holdingPower", s.actuator.holdingPower}, {"powerPerUnitRate", s.actuator.powerPerUnitRate},
                                      {"energyPerUnitSquared", s.actuator.energyPerUnitSquared}, {"initial", s.actuator.initial}, {"idealized", s.actuator.idealized}}},
                        {"setpoint", stepsJson(s.setpoint)},
                        {"computationDelay", s.options.computationDelay},
                        {"duration", s.options.duration},
                        {"controlSampleTime", s.options.controlSampleTime},
                        {"samples", s.options.samples}};
        if (s.disturbanceInput >= 0)
            s.normalized["disturbance"] = {{"coordinate", coordinateName(s.network, s.disturbanceInput)}, {"force", stepsJson(s.disturbance)}};
        if (s.monitored) {
            s.normalized["envelopes"] = envelopesJson;
            s.normalized["measurementTimeout"] = s.measurementTimeout;
        }
        if (study.contains("id"))
            s.normalized["id"] = study.at("id");
        return s;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

json complexList(const std::vector<std::complex<double>>& values)
{
    json out = json::array();
    for (const auto& v : values)
        out.push_back({{"real", v.real()}, {"imaginary", v.imag()}, {"magnitude", std::abs(v)}});
    return out;
}

RJ runLoop(const json& study, JobContext*)
{
    auto parsed = parseLoop(study);
    if (!parsed)
        return RJ::failure(parsed.message());
    LoopStudy s = parsed.take();
    control::SafetyMonitor monitor(s.envelopes, s.monitored ? s.measurementTimeout : 1.0);
    auto run = control::simulatePidLoop(s.plant, s.sensor, s.pid, s.actuator, s.options, s.monitored ? &monitor : nullptr);
    if (!run)
        return RJ::failure(run.message());
    const control::LoopRecord& r = run.value();
    json warnings = r.diagnostics.warnings;
    json events = json::array();
    for (const auto& e : r.events)
        events.push_back({{"time", e.time}, {"state", std::string(control::toString(e.state))}, {"reason", e.reason}});
    json metrics = {{"steadyStateError", r.steadyStateError}, {"integralAbsoluteError", r.integralAbsoluteError}, {"integralSquaredError", r.integralSquaredError},
                    {"rmsError", r.rmsError}, {"controlEffort", r.controlEffort}, {"saturationTime", r.saturationTime}, {"controlEnergy", r.controlEnergy},
                    {"actuatorTravel", r.actuatorTravel}, {"stepMetricsValid", r.stepMetricsValid}, {"riseTime", number(r.riseTime)},
                    {"settlingTime", number(r.settlingTime)}, {"overshoot", number(r.overshoot)}};
    json out = {{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "closed-loop"},
                {"study", s.normalized},
                {"provenance", "computed (simulation of a lumped plant with models of the sensor, the controller and the actuator; no measurement, no hardware)"},
                {"units", {{"time", "s"}, {"output", s.plant.outputs[static_cast<size_t>(s.options.controlledOutput)].unit}, {"command", s.actuator.unit},
                           {"controlEnergy", "J"}}},
                {"series", {{"time", r.time}, {"setpoint", r.setpoint}, {"output", r.output}, {"measured", r.measured}, {"estimated", r.estimated},
                            {"command", r.command}, {"actuator", r.actuator}, {"error", r.error}, {"saturated", r.saturated}, {"safetyState", r.safetyState}}},
                {"metrics", metrics},
                {"metricsNote", r.metricsNote},
                {"events", events},
                {"actuator", r.actuatorLabel},
                {"diagnostics", toJson(r.diagnostics)}};
    // The linearized loop about the plant's initial state at rest.
    const dynamics::Vector u0(s.plant.inputs.size(), 0.0);
    auto stability = control::pidLoopStability(s.plant, s.options.x0, u0, s.sensor, s.pid, s.actuator, s.options);
    if (stability) {
        const auto& st = stability.value();
        out["stability"] = {{"stable", st.stable},
                            {"spectralRadius", st.spectralRadius},
                            {"closedLoopPoles", complexList(st.closedLoopPoles)},
                            {"gainMargin", st.margins.hasPhaseCrossover ? json(st.margins.gainMargin) : json("infinite (no phase crossover found)")},
                            {"gainMarginDb", st.margins.hasPhaseCrossover ? json(st.margins.gainMarginDb) : json(nullptr)},
                            {"phaseMarginDeg", st.margins.hasGainCrossover ? json(st.margins.phaseMarginDeg) : json("infinite (no gain crossover found)")},
                            {"delayMargin", st.margins.hasGainCrossover ? json(st.margins.delayMargin) : json(nullptr)},
                            {"loopDelay", st.loopDelay},
                            {"operatingPointIsEquilibrium", st.equilibrium},
                            {"scope", st.scope}};
        if (!st.equilibrium)
            warnings.push_back("the plant's initial state is not an equilibrium: the linear stability analysis is about a point the plant does not rest at");
        if (!st.stable)
            warnings.push_back("the linearized loop is unstable (a closed-loop pole lies outside the unit circle)");
    } else {
        out["stability"] = nullptr;
        warnings.push_back("no linear stability analysis: " + stability.message());
    }
    if (s.actuator.idealized)
        warnings.push_back("the actuator is an idealized control input: no physical mechanism is modelled behind it");
    out["warnings"] = warnings;
    out["notes"] = json::array({"'output' is the plant's true value, 'measured' the held sensor reading, 'estimated' an estimator's output when one is used",
                                "the stability analysis is of the loop linearized about the operating point: saturation, rate limits and the plant's nonlinearity are "
                                "not in it, and it claims no global stability",
                                "the constraints and safety states are model-level operating constraints of a simulation, not a hardware safety function; no hardware "
                                "output is driven"});
    return out;
}

// --- linear-analysis -----------------------------------------------------------------------------

RJ normalizeLinear(const json& study, dynamics::StateModel* model, dynamics::Vector* x0, dynamics::Vector* u0)
{
    try {
        onlyKeys(study, {"kind", "name", "id", "model", "state", "input"}, "a linear-analysis study");
        if (!study.contains("model"))
            return RJ::failure("a linear-analysis study needs a model");
        auto net = nonlinearNetworkFromJson(study.at("model"));
        if (!net)
            return RJ::failure(net.message());
        auto built = oscillators::stateModel(net.value());
        if (!built)
            return RJ::failure(built.message());
        const size_t order = static_cast<size_t>(built.value().order()), inputs = built.value().inputs.size();
        const dynamics::Vector x = study.value("state", dynamics::Vector(order, 0.0)), u = study.value("input", dynamics::Vector(inputs, 0.0));
        if (x.size() != order || u.size() != inputs)
            return RJ::failure("the operating point needs " + std::to_string(order) + " states (displacements, then velocities) and " + std::to_string(inputs) + " inputs (forces)");
        if (model)
            *model = built.take();
        if (x0)
            *x0 = x;
        if (u0)
            *u0 = u;
        json normalized = {{"kind", "linear-analysis"}, {"name", study.value("name", std::string("Linearization"))}, {"model", toJson(net.value())}, {"state", x}, {"input", u}};
        if (study.contains("id"))
            normalized["id"] = study.at("id");
        return normalized;
    } catch (const std::exception& e) {
        return RJ::failure(e.what());
    }
}

json matrixJson(const Eigen::MatrixXd& m)
{
    json out = json::array();
    for (Eigen::Index i = 0; i < m.rows(); ++i) {
        json row = json::array();
        for (Eigen::Index j = 0; j < m.cols(); ++j)
            row.push_back(m(i, j));
        out.push_back(row);
    }
    return out;
}

RJ runLinear(const json& study, JobContext*)
{
    dynamics::StateModel model;
    dynamics::Vector x0, u0;
    auto normalized = normalizeLinear(study, &model, &x0, &u0);
    if (!normalized)
        return RJ::failure(normalized.message());
    auto lin = control::linearize(model, x0, u0);
    if (!lin)
        return RJ::failure(lin.message());
    const control::LinearSystem& sys = lin.value().system;
    const control::RankTest reach = control::controllability(sys), observe = control::observability(sys);
    json warnings = json::array();
    if (!lin.value().equilibrium)
        warnings.push_back("the operating point is not an equilibrium (residual " + std::to_string(lin.value().residual) + "): the linear model describes deviations from a moving state");
    return json{{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "linear-analysis"},
                {"study", normalized.value()},
                {"provenance", "computed (central differences of a lumped model)"},
                {"system", {{"A", matrixJson(sys.A)}, {"B", matrixJson(sys.B)}, {"C", matrixJson(sys.C)}, {"D", matrixJson(sys.D)}, {"states", sys.stateNames},
                            {"inputs", sys.inputNames}, {"outputs", sys.outputNames}}},
                {"poles", complexList(control::poles(sys))},
                {"stable", control::stable(sys)},
                {"controllability", {{"rank", reach.rank}, {"order", reach.order}, {"full", reach.full}, {"conditionNumber", number(reach.conditionNumber)}}},
                {"observability", {{"rank", observe.rank}, {"order", observe.order}, {"full", observe.full}, {"conditionNumber", number(observe.conditionNumber)}}},
                {"equilibrium", lin.value().equilibrium},
                {"residual", lin.value().residual},
                {"scope", lin.value().scope},
                {"metrics", {{"order", reach.order}, {"controllableRank", reach.rank}, {"observableRank", observe.rank}}},
                {"warnings", warnings}};
}

}  // namespace

void registerControlStudyKinds(std::vector<AdaptiveStudyKind>& kinds)
{
    kinds.push_back({"closed-loop", "Closed-loop control of a lumped plant",
                     "A PID controller around a lumped plant with a sensor model and an actuator model: setpoint, true output, measurement, command and "
                     "actuator state over time, the performance metrics, the stability of the linearized loop with its margins and its scope, and the "
                     "events of the model-level operating constraints. No hardware is driven.",
                     {{"plant", "model, controlInput (a coordinate: the force on it), controlledOutput (<coordinate>.position, .speed, .acceleration), initial"},
                      {"sensor", "output, sampleRateHz, noiseRms, bias, gainError, quantization, rangeMin, rangeMax, latency, calibration, dropouts, seed"},
                      {"controller", "kp, ki, kd, outputMin, outputMax, derivativeFilterTime, antiWindup, feedforwardGain"},
                      {"actuator", "minimum, maximum, rateLimit, timeConstant, backlash, holdingPower, powerPerUnitRate, energyPerUnitSquared, initial"},
                      {"setpoint", "a number or steps [[t, r], ...]"},
                      {"disturbance", "coordinate and force (a number or steps)"},
                      {"envelopes", "signal, minimum, maximum, holdoff: leaving one is a fault"},
                      {"measurementTimeout", "s without a valid reading before the sensor-invalid state"},
                      {"computationDelay", "s"},
                      {"duration", "s"},
                      {"controlSampleTime", "s"}},
                     "the exactly sampled linear loop; the closed-form steady-state error of a proportional loop; the delay and gain margins against the simulation",
                     [](const json& study) -> RJ {
                         auto s = parseLoop(study);
                         return s ? RJ(s.value().normalized) : RJ::failure(s.message());
                     },
                     runLoop});
    kinds.push_back({"linear-analysis", "Linearization, controllability and observability",
                     "A lumped plant linearized about an operating point: the state-space matrices, the poles, and the controllability and observability "
                     "ranks. Local to that operating point.",
                     {{"model", "duffing, pendulum or network"}, {"state", "displacements then velocities (default zero)"}, {"input", "forces (default zero)"}},
                     "the analytic Jacobian of the Duffing oscillator about a displaced equilibrium",
                     [](const json& study) { return normalizeLinear(study, nullptr, nullptr, nullptr); }, runLinear});
}

}  // namespace resonant::coupling::adaptive
