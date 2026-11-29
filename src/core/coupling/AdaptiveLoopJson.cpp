#include "coupling/AdaptiveLoopJson.h"

#include "coupling/AdaptiveStudySupport.h"

#include <cmath>
#include <limits>

namespace resonant::coupling {

using nlohmann::json;
using namespace adaptive;

namespace {

int unitIndex(const AdaptivePlant& plant, const json& ref, const char* what)
{
    if (ref.is_number_integer()) {
        const int i = ref.get<int>();
        if (i < 0 || i >= static_cast<int>(plant.units.size()))
            throw std::runtime_error(std::string(what) + " names the resonator " + std::to_string(i) + ", which does not exist");
        return i;
    }
    if (ref.is_string()) {
        for (size_t i = 0; i < plant.units.size(); ++i)
            if (plant.units[i].name == ref.get<std::string>())
                return static_cast<int>(i);
        throw std::runtime_error(std::string(what) + " names the resonator '" + ref.get<std::string>() + "', which does not exist");
    }
    throw std::runtime_error(std::string(what) + ": a resonator is given by its name or index");
}

json limit(double v)
{
    return std::isfinite(v) ? json(v) : json(nullptr);
}

double limitAt(const json& o, const char* key, double fallback)
{
    const auto it = o.find(key);
    return it == o.end() || it->is_null() ? fallback : numberAt(o, key, fallback);
}

}  // namespace

Result<AdaptivePlant> adaptivePlantFromJson(const json& j)
{
    using R = Result<AdaptivePlant>;
    try {
        onlyKeys(j, {"units", "couplings"}, "the plant");
        AdaptivePlant plant;
        if (!j.contains("units") || !j.at("units").is_array())
            return R::failure("the plant needs a list of 'units'");
        const json units = j.at("units");
        for (const json& u : units) {
            onlyKeys(u, {"name", "mass", "forcingMass", "damping", "stiffness", "cubic", "coupling", "capacitance", "load", "tuning"}, "a resonator");
            ResonatorUnit r;
            r.name = u.value("name", std::string("resonator ") + std::to_string(plant.units.size() + 1));
            r.mass = required(u, "mass", "a resonator");
            r.stiffness = required(u, "stiffness", "a resonator");
            r.forcingMass = numberAt(u, "forcingMass", 0.0);
            r.damping = numberAt(u, "damping", 0.0);
            r.cubic = numberAt(u, "cubic", 0.0);
            r.coupling = numberAt(u, "coupling", 0.0);
            r.capacitance = numberAt(u, "capacitance", 0.0);
            r.load = numberAt(u, "load", 0.0);
            if (u.contains("tuning") && !u.at("tuning").is_null()) {
                const json t = u.at("tuning");
                onlyKeys(t, {"minimum", "maximum", "base"}, "a tuning spring");
                r.tunable = true;
                r.tuningMinimum = numberAt(t, "minimum", 0.0);
                r.tuningMaximum = required(t, "maximum", "a tuning spring");
                r.tuningBase = numberAt(t, "base", r.tuningMinimum);
            }
            plant.units.push_back(std::move(r));
        }
        const json couplings = j.value("couplings", json::array());
        for (const json& c : couplings) {
            onlyKeys(c, {"from", "to", "stiffness"}, "a coupling spring");
            if (!c.contains("from") || !c.contains("to"))
                return R::failure("a coupling spring joins 'from' and 'to'");
            plant.couplings.push_back({unitIndex(plant, c.at("from"), "a coupling spring"), unitIndex(plant, c.at("to"), "a coupling spring"), required(c, "stiffness", "a coupling spring")});
        }
        if (Status s = plant.validate(); !s)
            return R::failure(s.message());
        return plant;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

json toJson(const AdaptivePlant& plant)
{
    json units = json::array(), couplings = json::array();
    for (const auto& u : plant.units) {
        json j = {{"name", u.name}, {"mass", u.mass}, {"forcingMass", u.forcingMass > 0.0 ? u.forcingMass : u.mass}, {"damping", u.damping}, {"stiffness", u.stiffness},
                  {"cubic", u.cubic}, {"coupling", u.coupling}, {"capacitance", u.capacitance}, {"load", u.load}};
        j["tuning"] = u.tunable ? json{{"minimum", u.tuningMinimum}, {"maximum", u.tuningMaximum}, {"base", u.tuningBase}} : json(nullptr);
        units.push_back(std::move(j));
    }
    for (const auto& c : plant.couplings)
        couplings.push_back({{"from", plant.units[static_cast<size_t>(c.a)].name}, {"to", plant.units[static_cast<size_t>(c.b)].name}, {"stiffness", c.stiffness}});
    return {{"units", units}, {"couplings", couplings}};
}

Result<TuningLoop> tuningLoopFromJson(const json& j, const AdaptivePlant& plant)
{
    using R = Result<TuningLoop>;
    try {
        TuningLoop loop;
        if (j.is_null())
            return loop;
        onlyKeys(j, {"enabled", "sensed", "sensor", "tracker", "actuator", "mechanism", "unit", "controlPeriod", "deadbandHz", "minimumConfidence", "requireLock",
                     "compensateLatency", "target", "holdTimeout", "verifySeconds", "sensorPower", "electronicsPower", "standbyPower"},
                 "the loop");
        loop.enabled = j.value("enabled", true);
        if (!loop.enabled)
            return loop;
        loop.sensed = j.value("sensed", std::string("base-acceleration"));
        const json s = j.value("sensor", json::object());
        onlyKeys(s, {"name", "sampleRateHz", "gainError", "bias", "noiseRms", "quantization", "rangeMin", "rangeMax", "latency", "location", "calibrationGain",
                     "calibrationOffset", "dropouts", "seed"},
                 "the sensor");
        control::SensorModel& sm = loop.sensor;
        sm.name = s.value("name", std::string("sensor"));
        sm.quantity = loop.sensed;
        sm.unit = loop.sensed == "base-acceleration" ? "m/s^2" : "";
        sm.sampleRateHz = required(s, "sampleRateHz", "the sensor");
        sm.gainError = numberAt(s, "gainError", 0.0);
        sm.bias = numberAt(s, "bias", 0.0);
        sm.noiseRms = numberAt(s, "noiseRms", 0.0);
        sm.quantization = numberAt(s, "quantization", 0.0);
        sm.rangeMin = limitAt(s, "rangeMin", -std::numeric_limits<double>::infinity());
        sm.rangeMax = limitAt(s, "rangeMax", std::numeric_limits<double>::infinity());
        sm.latency = numberAt(s, "latency", 0.0);
        sm.location = s.value("location", std::string());
        sm.calibrationGain = numberAt(s, "calibrationGain", 1.0);
        sm.calibrationOffset = numberAt(s, "calibrationOffset", 0.0);
        sm.seed = s.value("seed", static_cast<std::uint64_t>(1));
        const json dropouts = s.value("dropouts", json::array());
        for (const json& d : dropouts) {
            if (!d.is_array() || d.size() != 2 || !d[0].is_number() || !d[1].is_number())
                return R::failure("a sensor dropout is a pair [from, to] of times");
            sm.dropouts.emplace_back(d[0].get<double>(), d[1].get<double>());
        }
        const json t = j.value("tracker", json::object());
        onlyKeys(t, {"method", "windowSeconds", "updateSeconds", "minHz", "maxHz", "minimumSnrDb", "minimumCycles", "processingSeconds", "lockToleranceHz", "lockCount"},
                 "the tracker");
        if (t.value("method", std::string("spectral-peak")) != "spectral-peak")
            return R::failure("the retuning loop tracks the excitation with the spectral-peak method: the other methods estimate the plant's own frequency, which this loop sets itself");
        control::TrackerOptions& to = loop.tracker;
        to.method = control::TrackingMethod::SpectralPeak;
        to.sampleRateHz = sm.sampleRateHz;
        to.windowSeconds = required(t, "windowSeconds", "the tracker");
        to.updateSeconds = numberAt(t, "updateSeconds", 0.5 * to.windowSeconds);
        to.minHz = required(t, "minHz", "the tracker");
        to.maxHz = required(t, "maxHz", "the tracker");
        to.minimumSnrDb = numberAt(t, "minimumSnrDb", to.minimumSnrDb);
        to.minimumCycles = numberAt(t, "minimumCycles", to.minimumCycles);
        to.processingSeconds = numberAt(t, "processingSeconds", 0.0);
        to.lockToleranceHz = numberAt(t, "lockToleranceHz", 0.0);
        to.lockCount = integerAt(t, "lockCount", to.lockCount);
        const json m = j.value("mechanism", json::object());
        onlyKeys(m, {"kind", "label", "baseStiffness", "eulerLoad", "coupling", "capacitance"}, "the mechanism");  // label: written by toJson, derived from the kind
        loop.mechanism.kind = m.value("kind", std::string("idealized"));
        loop.mechanism.baseStiffness = numberAt(m, "baseStiffness", 0.0);
        loop.mechanism.eulerLoad = numberAt(m, "eulerLoad", 0.0);
        loop.mechanism.coupling = numberAt(m, "coupling", 0.0);
        loop.mechanism.capacitance = numberAt(m, "capacitance", 0.0);
        const json a = j.value("actuator", json::object());
        // unit and idealized are written by toJson and follow from the mechanism.
        onlyKeys(a, {"name", "unit", "idealized", "minimum", "maximum", "rateLimit", "timeConstant", "backlash", "holdingPower", "powerPerUnitRate", "energyPerUnitSquared",
                     "initial"},
                 "the actuator");
        control::ActuatorModel& am = loop.actuator;
        am.name = a.value("name", std::string("tuning actuator"));
        am.unit = loop.mechanism.outputUnit();
        am.minimum = required(a, "minimum", "the actuator");
        am.maximum = required(a, "maximum", "the actuator");
        am.rateLimit = numberAt(a, "rateLimit", 0.0);
        am.timeConstant = numberAt(a, "timeConstant", 0.0);
        am.backlash = numberAt(a, "backlash", 0.0);
        am.holdingPower = numberAt(a, "holdingPower", 0.0);
        am.powerPerUnitRate = numberAt(a, "powerPerUnitRate", 0.0);
        am.energyPerUnitSquared = numberAt(a, "energyPerUnitSquared", 0.0);
        am.initial = numberAt(a, "initial", am.minimum);
        am.idealized = loop.mechanism.kind == "idealized";
        loop.unit = j.contains("unit") && !j.at("unit").is_null() ? unitIndex(plant, j.at("unit"), "the loop") : -1;
        loop.controlPeriod = required(j, "controlPeriod", "the loop");
        loop.deadbandHz = numberAt(j, "deadbandHz", 0.0);
        loop.minimumConfidence = numberAt(j, "minimumConfidence", 0.0);
        loop.requireLock = j.value("requireLock", true);
        loop.compensateLatency = j.value("compensateLatency", false);
        loop.target = j.value("target", std::string("short-circuit"));
        loop.holdTimeout = numberAt(j, "holdTimeout", 0.0);
        loop.verifySeconds = numberAt(j, "verifySeconds", 0.0);
        loop.sensorPower = numberAt(j, "sensorPower", 0.0);
        loop.electronicsPower = numberAt(j, "electronicsPower", 0.0);
        loop.standbyPower = numberAt(j, "standbyPower", 0.0);
        if (Status v = loop.validate(plant); !v)
            return R::failure(v.message());
        return loop;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

json toJson(const TuningLoop& loop, const AdaptivePlant& plant)
{
    if (!loop.enabled)
        return {{"enabled", false}};
    json dropouts = json::array();
    for (const auto& d : loop.sensor.dropouts)
        dropouts.push_back({d.first, d.second});
    return {{"enabled", true},
            {"sensed", loop.sensed},
            {"sensor",
             {{"name", loop.sensor.name}, {"sampleRateHz", loop.sensor.sampleRateHz}, {"gainError", loop.sensor.gainError}, {"bias", loop.sensor.bias},
              {"noiseRms", loop.sensor.noiseRms}, {"quantization", loop.sensor.quantization}, {"rangeMin", limit(loop.sensor.rangeMin)},
              {"rangeMax", limit(loop.sensor.rangeMax)}, {"latency", loop.sensor.latency}, {"location", loop.sensor.location},
              {"calibrationGain", loop.sensor.calibrationGain}, {"calibrationOffset", loop.sensor.calibrationOffset}, {"dropouts", dropouts}, {"seed", loop.sensor.seed}}},
            {"tracker",
             {{"method", "spectral-peak"}, {"windowSeconds", loop.tracker.windowSeconds}, {"updateSeconds", loop.tracker.updateSeconds}, {"minHz", loop.tracker.minHz},
              {"maxHz", loop.tracker.maxHz}, {"minimumSnrDb", loop.tracker.minimumSnrDb}, {"minimumCycles", loop.tracker.minimumCycles},
              {"processingSeconds", loop.tracker.processingSeconds}, {"lockToleranceHz", loop.tracker.lockToleranceHz}, {"lockCount", loop.tracker.lockCount}}},
            {"mechanism",
             {{"kind", loop.mechanism.kind}, {"label", loop.mechanism.label()}, {"baseStiffness", loop.mechanism.baseStiffness}, {"eulerLoad", loop.mechanism.eulerLoad},
              {"coupling", loop.mechanism.coupling}, {"capacitance", loop.mechanism.capacitance}}},
            {"actuator",
             {{"name", loop.actuator.name}, {"unit", loop.actuator.unit}, {"minimum", loop.actuator.minimum}, {"maximum", loop.actuator.maximum},
              {"rateLimit", loop.actuator.rateLimit}, {"timeConstant", loop.actuator.timeConstant}, {"backlash", loop.actuator.backlash},
              {"holdingPower", loop.actuator.holdingPower}, {"powerPerUnitRate", loop.actuator.powerPerUnitRate},
              {"energyPerUnitSquared", loop.actuator.energyPerUnitSquared}, {"initial", loop.actuator.initial}, {"idealized", loop.actuator.idealized}}},
            {"unit", loop.unit >= 0 ? json(plant.units[static_cast<size_t>(loop.unit)].name) : json(nullptr)},
            {"controlPeriod", loop.controlPeriod},
            {"deadbandHz", loop.deadbandHz},
            {"minimumConfidence", loop.minimumConfidence},
            {"requireLock", loop.requireLock},
            {"compensateLatency", loop.compensateLatency},
            {"target", loop.target},
            {"holdTimeout", loop.holdTimeout},
            {"verifySeconds", loop.verifySeconds},
            {"sensorPower", loop.sensorPower},
            {"electronicsPower", loop.electronicsPower},
            {"standbyPower", loop.standbyPower}};
}

Result<AdaptiveRunOptions> adaptiveRunOptionsFromJson(const json& environment, const json& study)
{
    using R = Result<AdaptiveRunOptions>;
    try {
        onlyKeys(environment, {"baseAcceleration", "stiffnessDrift"}, "the environment");
        AdaptiveRunOptions o;
        if (!environment.contains("baseAcceleration"))
            return R::failure("the environment needs a 'baseAcceleration' excitation");
        auto ex = excitationFromJson(environment.at("baseAcceleration"));
        if (!ex)
            return R::failure(ex.message());
        o.baseAcceleration = ex.take();
        if (o.baseAcceleration.empty())
            return R::failure("the base acceleration is empty: give a carrier, tones or a broadband component");
        const json drift = environment.value("stiffnessDrift", json::array());
        for (const json& p : drift) {
            if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number())
                return R::failure("the stiffness drift is a list of [time, N/m] pairs");
            o.stiffnessDrift.push_back({p[0].get<double>(), p[1].get<double>()});
        }
        o.duration = required(study, "duration", "the study");
        o.samples = integerAt(study, "samples", 400);
        o.stepsPerTick = integerAt(study, "stepsPerTick", 0);
        if (!(o.duration > 0.0) || o.samples < 1 || o.samples > 20000 || o.stepsPerTick < 0 || o.stepsPerTick > 1000)
            return R::failure("the duration must be positive, the samples 1 to 20000 and the steps per tick 0 to 1000");
        const json b = study.value("boundary", json::object());
        onlyKeys(b, {"sensor", "electronics", "standby", "actuator", "parametric", "conditioningEfficiency"}, "the energy boundary");
        o.boundary.sensor = b.value("sensor", true);
        o.boundary.electronics = b.value("electronics", true);
        o.boundary.standby = b.value("standby", true);
        o.boundary.actuator = b.value("actuator", true);
        o.boundary.parametric = b.value("parametric", true);
        o.boundary.conditioningEfficiency = numberAt(b, "conditioningEfficiency", 1.0);
        if (!(o.boundary.conditioningEfficiency > 0.0) || o.boundary.conditioningEfficiency > 1.0)
            return R::failure("the conditioning efficiency lies in (0, 1]");
        return o;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

json toJson(const EnergyBoundary& b)
{
    return {{"sensor", b.sensor}, {"electronics", b.electronics}, {"standby", b.standby}, {"actuator", b.actuator}, {"parametric", b.parametric},
            {"conditioningEfficiency", b.conditioningEfficiency}};
}

json environmentToJson(const AdaptiveRunOptions& o)
{
    json drift = json::array();
    for (const auto& p : o.stiffnessDrift)
        drift.push_back({p.time, p.value});
    return {{"baseAcceleration", toJson(o.baseAcceleration)}, {"stiffnessDrift", drift}};
}

json toJson(const AdaptiveRecord& r, const AdaptivePlant& plant, const TuningLoop& loop, const AdaptiveRunOptions& options)
{
    json series = {{"time", r.time}, {"excitationHz", r.excitationHz}, {"estimateHz", r.estimateHz}, {"estimateUncertaintyHz", r.estimateUncertaintyHz},
                   {"estimateValid", r.estimateValid}, {"locked", r.locked}, {"command", r.command}, {"actuatorOutput", r.actuatorOutput},
                   {"grossEnergy", r.grossEnergy}, {"controlEnergy", r.controlEnergy}, {"netEnergy", r.netEnergy},
                   {"resonanceHz", json::object()}, {"loadPower", json::object()}, {"peakDisplacement", json::object()}, {"tuningStiffness", json::object()}};
    for (size_t i = 0; i < plant.units.size(); ++i) {
        series["resonanceHz"][plant.units[i].name] = r.resonanceHz[i];
        series["loadPower"][plant.units[i].name] = r.loadPower[i];
        series["peakDisplacement"][plant.units[i].name] = r.peakDisplacement[i];
        series["tuningStiffness"][plant.units[i].name] = r.tuningStiffness[i];
    }
    json events = json::array();
    int improved = 0, verified = 0;
    for (const auto& e : r.events) {
        events.push_back({{"time", e.time}, {"unit", plant.units[static_cast<size_t>(e.unit)].name}, {"estimateHz", e.estimateHz}, {"uncertaintyHz", e.uncertaintyHz},
                          {"fromHz", e.fromHz}, {"toHz", e.toHz}, {"saturated", e.saturated}, {"powerBefore", e.powerBefore}, {"powerAfter", e.powerAfter},
                          {"verified", e.verified}, {"improved", e.improved}});
        verified += e.verified;
        improved += e.improved;
    }
    const json energy = {{"gross", r.grossEnergy_},
                         {"sensor", r.sensorEnergy},
                         {"electronics", r.electronicsEnergy},
                         {"standby", r.standbyEnergy},
                         {"actuator", r.actuatorEnergy},
                         {"parametricSupplied", r.parametricSupplied},
                         {"control", r.controlEnergy_},
                         {"net", r.netEnergy_},
                         {"boundary", toJson(options.boundary)},
                         {"definition", "net = conditioningEfficiency * gross - control; control = the sensor, electronics, standby, actuator and supplied parametric "
                                        "terms the boundary includes; parametric work the actuator receives back is not credited"}};
    json metrics = {{"grossEnergy", r.grossEnergy_},
                    {"controlEnergy", r.controlEnergy_},
                    {"netEnergy", r.netEnergy_},
                    {"grossAveragePower", r.grossAveragePower},
                    {"netAveragePower", r.netAveragePower},
                    {"inputWork", r.inputWork},
                    {"mechanicalLoss", r.mechanicalLoss},
                    {"parametricWork", r.parametricWork},
                    {"ledgerResidual", r.ledgerResidual},
                    {"trackingErrorRmsHz", r.trackingErrorRmsHz},
                    {"timeInBandFraction", r.timeInBandFraction},
                    {"peakDisplacement", r.peakDisplacement_},
                    {"actuatorTravel", r.actuatorTravel},
                    {"saturatedTime", r.saturatedTime},
                    {"retunes", r.events.size()},
                    {"retunesVerified", verified},
                    {"retunesImproved", improved}};
    json tracking = nullptr;
    if (loop.enabled)
        tracking = {{"updates", r.tracking.updates}, {"valid", r.tracking.valid}, {"locked", r.tracking.locked}, {"updateRateHz", r.tracking.updateRateHz},
                    {"meanLatency", r.tracking.meanLatency}, {"timeToLock", r.tracking.timeToLock}, {"lossOfLockEvents", r.tracking.lossOfLockEvents},
                    {"meanUncertaintyHz", r.tracking.meanUncertaintyHz}, {"rmsErrorHz", number(r.tracking.rmsErrorHz)}, {"maximumErrorHz", number(r.tracking.maximumErrorHz)},
                    {"coverage", number(r.tracking.coverage)}};
    return {{"adaptation", r.adaptation}, {"series", series}, {"events", events}, {"log", r.log}, {"energy", energy}, {"metrics", metrics}, {"tracking", tracking},
            {"diagnostics", toJson(r.diagnostics)}};
}

}  // namespace resonant::coupling
