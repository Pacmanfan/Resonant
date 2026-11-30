#include "coupling/ProgrammableControl.h"

#include "coupling/ProgrammableNetworks.h"
#include "oscillators/NonlinearNetwork.h"
#include "programmable/TransitionPlanning.h"

#include <cmath>

namespace resonant::coupling {

using namespace programmable;

TransitionEvaluator transitionEvaluator(const Structure& structure, const TransitionSettings& settings, const PlanSettings& planSettings)
{
    return [structure, settings, planSettings](const std::string& from, const std::string& to) {
        TransitionEstimate e;
        auto plan = planTransition(structure, from, to, planSettings);
        if (!plan) {
            e.reason = plan.message();
            return e;
        }
        auto result = simulateTransition(structure, plan.value(), settings);
        if (!result) {
            e.reason = result.message();
            return e;
        }
        const TransitionResult& r = result.value();
        e.feasible = r.feasible;
        e.energy = r.energy.electricalInput + r.energy.switchingEnergy;
        const double delay = std::isfinite(r.completionTime) ? std::max(0.0, r.completionTime - plan.value().motionEnd) : 0.0;
        e.duration = plan.value().duration + delay;
        if (!r.feasible)
            e.reason = r.reasons.empty() ? std::string("it does not complete") : r.reasons.front();
        return e;
    };
}

Result<PerformanceMap> wavePerformanceMap(const Structure& structure, const std::vector<std::string>& configurations, const WaveSettings& settings,
                                          const std::vector<double>& frequencies, const std::string& port, const std::string& objective)
{
    using R = Result<PerformanceMap>;
    if (objective != "transmission" && objective != "attenuation")
        return R::failure("the objective is transmission or attenuation");
    PerformanceMap map;
    map.condition = "frequency";
    map.conditionUnit = "Hz";
    map.objective = objective + " (" + port + ")";
    map.objectiveUnit = "";
    map.conditions = frequencies;
    for (const std::string& id : configurations) {
        const Configuration* c = structure.configuration(id);
        if (!c)
            return R::failure(id + " is not a configuration");
        auto r = waveResponse(structure, c->state, settings, frequencies);
        if (!r)
            return R::failure(id + ": " + r.message());
        auto it = r.value().transmission.find(port);
        if (it == r.value().transmission.end())
            return R::failure(port + " is not an output port of the analysis");
        std::vector<double> v = it->second;
        if (objective == "attenuation")
            for (double& x : v)
                x = 1.0 - x;
        map.configurations.push_back(id);
        map.values.push_back(std::move(v));
    }
    if (Status st = map.validate(); !st)
        return R::failure(st.message());
    return map;
}

Result<std::vector<LoopCheck>> checkGainSchedule(const Structure& structure, const std::vector<std::string>& configurations,
                                                 const ConfigurationLoop& loop, const control::PidGains& fixed,
                                                 const std::map<std::string, control::PidGains>& schedule)
{
    using R = Result<std::vector<LoopCheck>>;
    std::vector<LoopCheck> out;
    for (const std::string& id : configurations) {
        const Configuration* c = structure.configuration(id);
        if (!c)
            return R::failure(id + " is not a configuration");
        auto net = lumpedNetwork(structure, c->state, loop.direction);
        if (!net)
            return R::failure(id + ": " + net.message());
        auto coordinate = [&](const std::string& component) -> int {
            for (std::size_t i = 0; i < net.value().coordinates.size(); ++i)
                for (const std::string& x : net.value().coordinates[i])
                    if (x == component)
                        return static_cast<int>(i);
            return -1;
        };
        const int actuated = coordinate(loop.actuated), measured = coordinate(loop.measured);
        if (actuated < 0 || measured < 0)
            return R::failure(id + ": the actuated or measured component is not a coordinate of the network (grounded or absent)");
        oscillators::NonlinearNetwork nl;
        nl.linear = net.value().network;
        auto model = oscillators::stateModel(nl);
        if (!model)
            return R::failure(model.message());
        const int n = net.value().network.size();
        const dynamics::Vector x0(static_cast<std::size_t>(2 * n), 0.0), u0(static_cast<std::size_t>(n), 0.0);
        auto evaluate = [&](const control::PidGains& gains, bool scheduled) -> Result<LoopCheck> {
            LoopCheck check;
            check.configuration = id;
            check.gains = gains;
            check.scheduled = scheduled;
            check.passive = gains.kp == 0 && gains.ki == 0 && gains.kd == 0;
            if (check.passive) {
                // No feedback: the structure's own damping decides.
                auto modes = oscillators::naturalModes(net.value().network);
                check.stable = modes.ok();
                for (const auto& m : modes.value())
                    check.stable = check.stable && m.decayRate >= 0;
                check.note = "controller off (passive fallback): the structure's own modes";
                return check;
            }
            control::SensorModel sensor = loop.sensor;
            sensor.output = n + measured;  // the velocity of the measured coordinate
            control::PidOptions pid;
            pid.gains = gains;
            pid.sampleTime = loop.controlSampleTime;
            control::LoopOptions options;
            options.controlSampleTime = loop.controlSampleTime;
            options.duration = 10 * loop.controlSampleTime;
            options.controlInput = actuated;
            options.controlledOutput = n + measured;
            options.computationDelay = loop.computationDelay;
            auto st = control::pidLoopStability(model.value(), x0, u0, sensor, pid, loop.actuator, options);
            if (!st)
                return Result<LoopCheck>::failure(st.message());
            check.stable = st.value().stable;
            check.spectralRadius = st.value().spectralRadius;
            check.margins = st.value().margins;
            check.note = st.value().scope;
            return check;
        };
        auto withFixed = evaluate(fixed, false);
        if (!withFixed)
            return R::failure(id + ": " + withFixed.message());
        out.push_back(withFixed.take());
        if (auto it = schedule.find(id); it != schedule.end()) {
            auto withOwn = evaluate(it->second, true);
            if (!withOwn)
                return R::failure(id + ": " + withOwn.message());
            out.push_back(withOwn.take());
        }
    }
    return out;
}

}  // namespace resonant::coupling
