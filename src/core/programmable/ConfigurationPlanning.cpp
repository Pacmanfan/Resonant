#include "programmable/ConfigurationPlanning.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <set>
#include <sstream>

namespace resonant::programmable {

using nlohmann::json;

namespace {

std::string number(double value)
{
    std::ostringstream out;
    out.precision(4);
    out << value;
    return out.str();
}

json estimateJson(const SequenceEdge& e)
{
    return {{"from", e.from}, {"to", e.to}, {"feasible", e.estimate.feasible}, {"energy", e.estimate.energy},
            {"duration", e.estimate.duration}, {"reason", e.estimate.reason}};
}

}  // namespace

json SequencePlan::toJson() const
{
    json s = json::array(), e = json::array();
    for (const SequenceEdge& x : steps)
        s.push_back(estimateJson(x));
    for (const SequenceEdge& x : evaluated)
        e.push_back(estimateJson(x));
    return {{"feasible", feasible}, {"path", path}, {"energy", energy}, {"duration", duration}, {"criterion", criterion},
            {"steps", s}, {"evaluated", e}, {"direct", direct}};
}

Result<SequencePlan> planSequence(const Structure& s, const std::string& from, const std::string& to, const TransitionEvaluator& evaluator,
                                  const std::string& criterion)
{
    using R = Result<SequencePlan>;
    if (!s.configuration(from) || !s.configuration(to))
        return R::failure("plan refused: " + (s.configuration(from) ? to : from) + " is not a configuration");
    if (criterion != "energy" && criterion != "time" && criterion != "steps")
        return R::failure("the criterion is energy, time or steps");
    SequencePlan out;
    out.criterion = criterion;
    if (from == to) {
        out.feasible = true;
        out.path = {from};
        out.direct = "already there";
        return out;
    }
    std::vector<std::string> nodes;
    for (const Configuration& c : s.configurations)
        nodes.push_back(c.id);
    std::map<std::pair<std::string, std::string>, TransitionEstimate> memo;
    auto edge = [&](const std::string& a, const std::string& b) -> const TransitionEstimate& {
        auto key = std::make_pair(a, b);
        auto it = memo.find(key);
        if (it == memo.end()) {
            it = memo.emplace(key, evaluator(a, b)).first;
            out.evaluated.push_back({a, b, it->second});
        }
        return it->second;
    };
    auto cost = [&](const TransitionEstimate& e) {
        return criterion == "energy" ? e.energy : (criterion == "time" ? e.duration : 1.0);
    };
    const TransitionEstimate& direct = edge(from, to);
    out.direct = direct.feasible ? "feasible: " + number(direct.energy) + " J, " + number(direct.duration) + " s" : "infeasible: " + direct.reason;
    std::map<std::string, double> best;
    std::map<std::string, std::string> via;
    for (const std::string& n : nodes)
        best[n] = std::numeric_limits<double>::infinity();
    best[from] = 0.0;
    using Item = std::pair<double, std::string>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> queue;
    queue.push({0.0, from});
    std::set<std::string> done;
    while (!queue.empty()) {
        const auto [d, n] = queue.top();
        queue.pop();
        if (done.count(n))
            continue;
        done.insert(n);
        if (n == to)
            break;
        for (const std::string& m : nodes) {
            if (m == n || done.count(m))
                continue;
            const TransitionEstimate& e = edge(n, m);
            if (!e.feasible)
                continue;
            const double next = d + cost(e);
            if (next < best[m]) {
                best[m] = next;
                via[m] = n;
                queue.push({next, m});
            }
        }
    }
    if (!std::isfinite(best[to])) {
        out.feasible = false;
        return out;
    }
    for (std::string at = to; at != from; at = via.at(at))
        out.path.push_back(at);
    out.path.push_back(from);
    std::reverse(out.path.begin(), out.path.end());
    for (std::size_t i = 0; i + 1 < out.path.size(); ++i) {
        const TransitionEstimate& e = memo.at({out.path[i], out.path[i + 1]});
        out.steps.push_back({out.path[i], out.path[i + 1], e});
        out.energy += e.energy;
        out.duration += e.duration;
    }
    out.feasible = true;
    return out;
}

double PerformanceMap::at(std::size_t c, double x) const
{
    const std::vector<double>& v = values.at(c);
    if (conditions.size() == 1 || x <= conditions.front())
        return v.front();
    if (x >= conditions.back())
        return v.back();
    const auto it = std::upper_bound(conditions.begin(), conditions.end(), x);
    const std::size_t k = static_cast<std::size_t>(it - conditions.begin());
    const double w = (x - conditions[k - 1]) / (conditions[k] - conditions[k - 1]);
    return (1 - w) * v[k - 1] + w * v[k];
}

Status PerformanceMap::validate() const
{
    if (configurations.empty() || conditions.empty())
        return Status::failure("a performance map needs configurations and conditions");
    if (values.size() != configurations.size())
        return Status::failure("a performance map needs values for every configuration");
    for (const auto& v : values)
        if (v.size() != conditions.size())
            return Status::failure("a performance map needs a value for every condition");
    for (std::size_t k = 1; k < conditions.size(); ++k)
        if (!(conditions[k] > conditions[k - 1]))
            return Status::failure("the conditions of a performance map increase");
    return Status::success();
}

json SupervisorRun::toJson() const
{
    json d = json::array(), t = json::array();
    for (const SupervisorDecision& x : decisions)
        d.push_back({{"time", x.time}, {"estimate", x.estimate}, {"from", x.from}, {"to", x.to}, {"switched", x.switched},
                     {"gain", x.gain}, {"energy", x.energy}, {"duration", x.duration}, {"reason", x.reason}});
    for (const auto& [time, c] : timeline)
        t.push_back({{"time", time}, {"configuration", c}});
    return {{"decisions", d}, {"timeline", t}};
}

SupervisorRun runSupervisor(const PerformanceMap& map, const std::string& start, const std::vector<double>& time,
                            const std::vector<double>& estimate, const std::vector<std::pair<double, control::SafetyState>>& safety,
                            const TransitionEvaluator& evaluator, const SupervisorSettings& settings)
{
    SupervisorRun run;
    if (!map.validate() || time.empty() || time.size() != estimate.size())
        return run;
    auto index = [&](const std::string& id) -> int {
        for (std::size_t i = 0; i < map.configurations.size(); ++i)
            if (map.configurations[i] == id)
                return static_cast<int>(i);
        return -1;
    };
    std::vector<std::size_t> candidates;
    for (std::size_t i = 0; i < map.configurations.size(); ++i)
        if (settings.available.empty()
            || std::find(settings.available.begin(), settings.available.end(), map.configurations[i]) != settings.available.end())
            candidates.push_back(i);
    // The robust value: the worst over the uncertainty interval (sampled finely).
    auto robust = [&](std::size_t c, double x) {
        const double half = settings.coverage * settings.uncertainty;
        double worst = map.at(c, x);
        for (int k = -20; k <= 20 && half > 0; ++k)
            worst = std::min(worst, map.at(c, x + half * k / 20.0));
        return worst;
    };
    auto seen = [&](double t) {
        const double at = t - settings.latency;
        auto it = std::upper_bound(time.begin(), time.end(), at);
        if (it == time.begin())
            return std::nan("");
        return estimate[static_cast<std::size_t>(it - time.begin()) - 1];
    };
    auto safetyAt = [&](double t) {
        control::SafetyState st = control::SafetyState::Normal;
        for (const auto& [when, s] : safety)
            if (when <= t)
                st = s;
        return st;
    };
    std::string current = start, target;
    bool moving = false;
    double until = 0.0, arrived = time.front();
    run.timeline.push_back({time.front(), current});
    std::string lastRefusal;
    for (double t : time) {
        if (moving && t >= until) {
            moving = false;
            current = target;
            arrived = until;
            run.timeline.push_back({until, current});
        }
        if (moving)
            continue;
        const control::SafetyState st = safetyAt(t);
        if (st == control::SafetyState::Fault || st == control::SafetyState::Shutdown) {
            if (!settings.fallback.empty() && current != settings.fallback) {
                const TransitionEstimate e = evaluator(current, settings.fallback);
                SupervisorDecision d{t, std::nan(""), current, settings.fallback, e.feasible, 0.0, e.energy, e.duration,
                                     std::string("safety monitor: ") + std::string(control::toString(st))};
                if (!e.feasible)
                    d.reason += "; the fallback transition is infeasible: " + e.reason;
                if (d.reason != lastRefusal || d.switched)
                    run.decisions.push_back(d);
                lastRefusal = d.switched ? "" : d.reason;
                if (e.feasible) {
                    moving = true;
                    target = settings.fallback;
                    until = t + e.duration;
                    run.timeline.push_back({t, ""});
                }
            }
            continue;
        }
        const double x = seen(t);
        if (!std::isfinite(x))
            continue;
        const int now = index(current);
        if (now < 0)
            continue;
        std::size_t bestC = static_cast<std::size_t>(now);
        double bestV = robust(static_cast<std::size_t>(now), x);
        const double present = bestV;
        for (std::size_t c : candidates) {
            const double v = robust(c, x);
            if (v > bestV) {
                bestV = v;
                bestC = c;
            }
        }
        if (bestC == static_cast<std::size_t>(now) || bestV - present <= settings.hysteresis)
            continue;
        SupervisorDecision d{t, x, current, map.configurations[bestC], false, bestV - present, 0.0, 0.0, ""};
        if (t - arrived < settings.minimumDwell)
            d.reason = "the minimum dwell has not passed";
        else {
            const TransitionEstimate e = evaluator(current, d.to);
            d.energy = e.energy;
            d.duration = e.duration;
            if (!e.feasible)
                d.reason = "the transition is infeasible: " + e.reason;
            else if (settings.energyBudget >= 0 && e.energy > settings.energyBudget)
                d.reason = "the transition needs " + number(e.energy) + " J, over the budget of " + number(settings.energyBudget) + " J";
            else {
                d.switched = true;
                d.reason = "robust gain " + number(d.gain) + " " + map.objectiveUnit + " over " + map.condition + " " + number(x)
                           + " +- " + number(settings.coverage * settings.uncertainty) + " " + map.conditionUnit;
            }
        }
        if (d.switched) {
            run.decisions.push_back(d);
            lastRefusal.clear();
            moving = true;
            target = d.to;
            until = t + d.duration;
            run.timeline.push_back({t, ""});
        } else if (d.reason != lastRefusal) {
            run.decisions.push_back(d);
            lastRefusal = d.reason;
        }
    }
    if (moving)
        run.timeline.push_back({until, target});
    return run;
}

}  // namespace resonant::programmable
