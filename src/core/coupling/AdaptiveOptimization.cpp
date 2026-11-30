#include "coupling/AdaptiveOptimization.h"

#include "coupling/AdaptiveStudies.h"
#include "simulation/Job.h"

#include <chrono>
#include <cmath>
#include <limits>

namespace resonant::coupling {

namespace opt = optimization;
using nlohmann::json;

namespace {

struct Offered {
    const char* pointerSuffix;  // under a unit ("/mass") or under "/loop" ...
    const char* label;
    const char* unit;
    opt::VariableRole role;
    double lowerFactor, upperFactor;  // suggested bounds relative to the study's value
};

// What a study exposes, when it has the number.
const std::vector<Offered>& unitVariables()
{
    static const std::vector<Offered> v = {
        {"/mass", "mass", "kg", opt::VariableRole::MaterialParameter, 0.5, 2.0},
        {"/stiffness", "stiffness", "N/m", opt::VariableRole::MaterialParameter, 0.5, 2.0},
        {"/damping", "damping", "N s/m", opt::VariableRole::MaterialParameter, 0.25, 4.0},
        {"/cubic", "cubic stiffness", "N/m^3", opt::VariableRole::MaterialParameter, 0.0, 4.0},
        {"/load", "load resistance", "ohm", opt::VariableRole::Configuration, 0.1, 10.0},
        {"/coupling", "transducer coupling", "N/V", opt::VariableRole::MaterialParameter, 0.5, 2.0},
        {"/tuning/maximum", "tuning range", "N/m", opt::VariableRole::Configuration, 0.25, 2.0},
    };
    return v;
}
const std::vector<Offered>& loopVariables()
{
    static const std::vector<Offered> v = {
        {"/loop/controlPeriod", "control period", "s", opt::VariableRole::Delay, 0.25, 4.0},
        {"/loop/deadbandHz", "retuning dead band", "Hz", opt::VariableRole::Frequency, 0.1, 10.0},
        {"/loop/minimumConfidence", "confidence limit", "", opt::VariableRole::Configuration, 0.0, 1.0},
        {"/loop/tracker/windowSeconds", "tracker window", "s", opt::VariableRole::Delay, 0.5, 4.0},
        {"/loop/tracker/updateSeconds", "tracker update interval", "s", opt::VariableRole::Delay, 0.5, 4.0},
        {"/loop/actuator/rateLimit", "actuator rate limit", "", opt::VariableRole::Configuration, 0.1, 10.0},
        {"/loop/actuator/timeConstant", "actuator time constant", "s", opt::VariableRole::Delay, 0.1, 10.0},
        {"/loop/actuator/maximum", "actuator stroke", "", opt::VariableRole::Configuration, 0.25, 1.0},
        {"/loop/sensor/sampleRateHz", "sensor sample rate", "Hz", opt::VariableRole::Frequency, 0.5, 4.0},
    };
    return v;
}

struct Quantity {
    const char* key;
    const char* label;
    const char* unit;
    const char* definition;
    bool largerIsWorse;  // for the worst case over scenarios
};
const std::vector<Quantity>& quantities()
{
    static const std::vector<Quantity> q = {
        {"netEnergy", "Net useful energy", "J", "conditioned gross output minus the control consumption inside the study's boundary", false},
        {"netAveragePower", "Net average power", "W", "net energy over the duration", false},
        {"grossEnergy", "Gross electrical output", "J", "integral of V^2 / R over all loads", false},
        {"controlEnergy", "Control energy", "J", "sensor, electronics, standby, actuator and supplied parametric work inside the boundary", true},
        {"absorbedEnergy", "Absorbed energy", "J", "mechanical loss plus gross output: what the resonators took from the base motion", false},
        {"trackingErrorRmsHz", "Response error", "Hz", "RMS distance of the nearest resonance from the excitation's carrier", true},
        {"timeInBandFraction", "Operating bandwidth use", "", "share of the time the carrier lies within the nearest resonator's half-power band", false},
        {"peakDisplacement", "Peak displacement", "m", "the largest |x| of any resonator", true},
        {"actuatorTravel", "Actuator activity", "", "integral of |d output| of the tuning actuators, in the mechanism's unit", true},
        {"saturatedTime", "Saturation time", "s", "time with an actuator at a limit", true},
        {"retunes", "Adjustments", "", "number of retuning commands", true},
        {"retunesImprovedFraction", "Verified adjustments that improved", "", "improved over verified adjustments (1 when none was verified)", false},
        {"ledgerResidual", "Energy residual", "", "relative residual of the energy ledger of the run", true},
    };
    return q;
}

class AdaptiveAdapter final : public opt::DesignEvaluator {
public:
    AdaptiveAdapter(json study, json scenarios) : study_(std::move(study)), scenarios_(std::move(scenarios))
    {
        key_ = opt::contentKey(json{{"study", study_}, {"scenarios", scenarios_}});
        opt::Capabilities& c = capabilities_;
        c.adapterId = kAdaptiveAdapterId;
        c.domain = "adaptive";
        c.version = "1";
        c.threadSafe = true;
        const auto offer = [&](const std::string& pointer, const std::string& label, const Offered& o) {
            const json::json_pointer p(pointer);
            if (!study_.contains(p) || !study_.at(p).is_number())
                return;
            const double value = study_.at(p).get<double>();
            opt::DesignVariable v;
            v.id = pointer;
            v.binding = pointer;
            v.label = label;
            v.unit = o.unit;
            v.role = o.role;
            v.initial = value;
            const bool fraction = std::string(o.pointerSuffix) == "/loop/minimumConfidence";
            v.lower = fraction ? 0.0 : std::min(value * o.lowerFactor, value * o.upperFactor);
            v.upper = fraction ? 1.0 : std::max(value * o.lowerFactor, value * o.upperFactor);
            if (!(v.upper > v.lower))
                return;  // a zero value has no relative range: not offered (set a non-zero value in the study to expose it)
            c.variables.push_back(std::move(v));
        };
        const json units = study_.value("/plant/units"_json_pointer, json::array());
        for (size_t i = 0; i < units.size(); ++i)
            for (const Offered& o : unitVariables())
                offer("/plant/units/" + std::to_string(i) + o.pointerSuffix, units[i].value("name", std::string("resonator")) + ": " + o.label, o);
        for (const Offered& o : loopVariables())
            offer(o.pointerSuffix, std::string("loop: ") + o.label, o);
        const bool many = scenarios_.is_array() && !scenarios_.empty();
        for (const Quantity& q : quantities()) {
            c.quantities.push_back({q.key, q.label, q.unit, std::string(q.definition) + (many ? " (the mean over the scenarios)" : ""), "", {}, false});
            if (many) {
                c.quantities.push_back({std::string(q.key) + ".worst", std::string(q.label) + ", worst scenario", q.unit,
                                        std::string("the ") + (q.largerIsWorse ? "largest" : "smallest") + " value over the stated scenarios", "", {}, false});
                for (const json& s : scenarios_)
                    c.quantities.push_back({std::string(q.key) + "@" + s.value("name", std::string()), std::string(q.label) + " in " + s.value("name", std::string()),
                                            q.unit, q.definition, "", {}, false});
            }
        }
        c.models.push_back({"adaptive.closed-loop", "Closed-loop simulation of the adaptive study", "1", opt::Fidelity::Reduced,
                            {"lumped plant", "modelled sensor, tracker, actuator and mechanism", "the study's environment or the stated scenarios"}, true, "", 1.0});
        c.limitations = {"every candidate runs the complete closed-loop study: nothing is evaluated on a simplified model",
                         "scenarios are a stated finite set: their mean and worst case are not probabilities",
                         "variables are numbers of the study; structural choices (the mechanism, the tracking target, the number of resonators) are not design variables",
                         "a simulation: a candidate has not been built or measured"};
    }

    const opt::Capabilities& capabilities() const override { return capabilities_; }
    const std::string& snapshotKey() const override { return key_; }

    opt::Evaluation evaluate(const std::map<std::string, double, std::less<>>& bindings, const std::string& modelId, JobContext* context) const override
    {
        const auto started = std::chrono::steady_clock::now();
        opt::Evaluation e;
        e.model.modelId = "adaptive.closed-loop";
        e.model.modelName = capabilities_.models.front().name;
        e.model.version = "1";
        e.model.fidelity = opt::Fidelity::Reduced;
        e.model.assumptions = capabilities_.models.front().assumptions;
        e.model.adapterId = kAdaptiveAdapterId;
        e.model.adapterVersion = capabilities_.version;
        e.model.snapshotKey = key_;
        if (!modelId.empty() && modelId != "adaptive.closed-loop") {
            e.status = opt::Evaluation::Status::Refused;
            e.message = "the adaptive adapter has one model, adaptive.closed-loop";
            return e;
        }
        json study = study_;
        for (const auto& [key, value] : bindings) {
            if (!capabilities_.variable(key)) {
                e.status = opt::Evaluation::Status::InvalidDesign;
                e.message = "'" + key + "' is not a variable of this study";
                return e;
            }
            study[json::json_pointer(key)] = value;
        }
        // One run per scenario (or the study's own environment).
        std::vector<std::pair<std::string, json>> runs;
        if (scenarios_.is_array() && !scenarios_.empty()) {
            for (const json& s : scenarios_) {
                json variant = study;
                if (s.contains("environment"))
                    variant["environment"] = s.at("environment");
                if (s.contains("plant"))
                    variant["plant"].merge_patch(s.at("plant"));
                if (s.contains("loop") && variant.contains("loop"))
                    variant["loop"].merge_patch(s.at("loop"));
                runs.emplace_back(s.value("name", std::string()), std::move(variant));
            }
        } else {
            runs.emplace_back("", study);
        }
        std::map<std::string, std::vector<double>> values;
        json perScenario = json::object();
        for (const auto& [name, variant] : runs) {
            if (context && context->cancelRequested()) {
                e.status = opt::Evaluation::Status::Cancelled;
                e.message = "cancelled";
                return e;
            }
            json one = variant;
            one["compareWithFixed"] = false;  // the optimizer compares candidates; the fixed comparison is the study's
            one["samples"] = 50;              // the totals do not depend on the stored series
            auto result = runAdaptiveStudy(one, context);
            if (!result) {
                // An invalid combination (an actuator range beyond the spring's, a window too short ...) is a design the model refuses.
                e.status = opt::Evaluation::Status::InvalidDesign;
                e.message = (name.empty() ? std::string() : "scenario '" + name + "': ") + result.message();
                return e;
            }
            const json& m = result.value().at("metrics");
            const double verified = m.value("retunesVerified", 0.0);
            const std::map<std::string, double> got = {
                {"netEnergy", m.value("netEnergy", 0.0)},
                {"netAveragePower", m.value("netAveragePower", 0.0)},
                {"grossEnergy", m.value("grossEnergy", 0.0)},
                {"controlEnergy", m.value("controlEnergy", 0.0)},
                {"absorbedEnergy", m.value("mechanicalLoss", 0.0) + m.value("grossEnergy", 0.0)},
                {"trackingErrorRmsHz", m.value("trackingErrorRmsHz", 0.0)},
                {"timeInBandFraction", m.value("timeInBandFraction", 0.0)},
                {"peakDisplacement", m.value("peakDisplacement", 0.0)},
                {"actuatorTravel", m.value("actuatorTravel", 0.0)},
                {"saturatedTime", m.value("saturatedTime", 0.0)},
                {"retunes", m.value("retunes", 0.0)},
                {"retunesImprovedFraction", verified > 0.0 ? m.value("retunesImproved", 0.0) / verified : 1.0},
                {"ledgerResidual", m.value("ledgerResidual", 0.0)},
            };
            for (const auto& [key, value] : got) {
                values[key].push_back(value);
                if (!name.empty())
                    e.quantities[key + "@" + name] = value;
            }
            perScenario[name.empty() ? "study" : name] = m;
            if (m.value("ledgerResidual", 0.0) > 1e-3)
                e.warnings.push_back("the energy ledger" + (name.empty() ? std::string() : " of scenario '" + name + "'") + " closes only to " +
                                     std::to_string(m.value("ledgerResidual", 0.0)));
        }
        for (const Quantity& q : quantities()) {
            const std::vector<double>& v = values[q.key];
            double sum = 0.0, worst = v.front();
            for (double x : v) {
                sum += x;
                worst = q.largerIsWorse ? std::max(worst, x) : std::min(worst, x);
            }
            e.quantities[q.key] = sum / static_cast<double>(v.size());
            if (runs.size() > 1 || !runs.front().first.empty())
                e.quantities[std::string(q.key) + ".worst"] = worst;
        }
        e.details = {{"scenarios", perScenario}};
        e.notes.push_back(runs.size() > 1 ? "evaluated in " + std::to_string(runs.size()) + " stated scenarios: the plain quantities are their mean, '.worst' their worst case"
                                          : "evaluated in the study's own environment");
        e.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        return e;
    }

    Status apply(const std::map<std::string, double, std::less<>>&, Project&) const override
    {
        return Status::failure("an adaptive study is not part of the scene: take the candidate's values into the study (the result of the optimization lists them)");
    }

private:
    json study_, scenarios_;
    opt::Capabilities capabilities_;
    std::string key_;
};

}  // namespace

Result<std::shared_ptr<const opt::DesignEvaluator>> bindAdaptiveAdapter(const json&, const json& configuration)
{
    using R = Result<std::shared_ptr<const opt::DesignEvaluator>>;
    if (!configuration.is_object() || !configuration.contains("study"))
        return R::failure("the adaptive adapter needs a configuration {\"study\": <an adaptive-resonator study>}");
    const json study = configuration.at("study");
    if (study.value("kind", std::string()) != "adaptive-resonator")
        return R::failure("the adaptive adapter optimizes an adaptive-resonator study (a plant, a loop and an environment)");
    // The normalized study: every number the variables may address is written out.
    const AdaptiveStudyKind* kind = findAdaptiveStudyKind("adaptive-resonator");
    if (!kind)
        return R::failure("the adaptive-resonator study kind is not available");
    auto normalized = kind->normalize(study);
    if (!normalized)
        return R::failure(normalized.message());
    const json scenarios = configuration.value("scenarios", json::array());
    if (!scenarios.is_array())
        return R::failure("'scenarios' is a list");
    for (const json& s : scenarios) {
        if (!s.is_object() || s.value("name", std::string()).empty())
            return R::failure("every scenario needs a name");
        for (const auto& [key, value] : s.items())
            if (key != "name" && key != "environment" && key != "plant" && key != "loop")
                return R::failure("a scenario has no field '" + key + "' (name, environment, plant, loop)");
        json variant = normalized.value();
        if (s.contains("environment"))
            variant["environment"] = s.at("environment");
        if (s.contains("plant"))
            variant["plant"].merge_patch(s.at("plant"));
        if (s.contains("loop") && variant.contains("loop"))
            variant["loop"].merge_patch(s.at("loop"));
        if (Status v = validateAdaptiveStudy(variant); !v)
            return R::failure("scenario '" + s.value("name", std::string()) + "': " + v.message());
    }
    for (size_t a = 0; a < scenarios.size(); ++a)
        for (size_t b = a + 1; b < scenarios.size(); ++b)
            if (scenarios[a].value("name", std::string()) == scenarios[b].value("name", std::string()))
                return R::failure("the scenario name '" + scenarios[a].value("name", std::string()) + "' is used twice");
    return std::shared_ptr<const opt::DesignEvaluator>(std::make_shared<AdaptiveAdapter>(normalized.take(), scenarios));
}

void registerAdaptiveOptimization(opt::AdapterRegistry& registry)
{
    registry.add(kAdaptiveAdapterId, "Adaptive systems (plant and control, closed-loop simulation)", bindAdaptiveAdapter);
}

}  // namespace resonant::coupling
