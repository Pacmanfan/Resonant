#include "programmable/Scheduling.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

namespace resonant::programmable {

using nlohmann::json;

namespace {

bool holds(const Trigger& t, double x)
{
    if (t.comparison == ">")
        return x > t.threshold;
    if (t.comparison == "<")
        return x < t.threshold;
    if (t.comparison == "inside")
        return x >= t.threshold && x <= t.upper;
    if (t.comparison == "outside")
        return x < t.threshold || x > t.upper;
    return false;
}

std::string describe(const Trigger& t)
{
    switch (t.kind) {
    case TriggerKind::Time: return "time " + std::to_string(t.time) + " s";
    case TriggerKind::Command: return "command " + t.command;
    case TriggerKind::Signal:
        return "signal " + t.signal + " " + t.comparison + " "
               + (t.comparison == "inside" || t.comparison == "outside"
                      ? "[" + std::to_string(t.threshold) + ", " + std::to_string(t.upper) + "]"
                      : std::to_string(t.threshold));
    }
    return "";
}

}  // namespace

json ScheduleRun::toJson() const
{
    json e = json::array();
    for (const ScheduleEvent& x : events)
        e.push_back({{"time", x.time}, {"transition", x.transition}, {"from", x.from}, {"to", x.to}, {"trigger", x.trigger},
                     {"executed", x.executed}, {"duration", x.duration}, {"reason", x.reason}});
    json t = json::array();
    for (const auto& [time, configuration] : timeline)
        t.push_back({{"time", time}, {"configuration", configuration}});
    return {{"events", e}, {"timeline", t}};
}

ScheduleRun runSchedule(const Structure& structure, const std::string& start, const std::vector<ScheduledTransition>& transitions,
                        const SignalRecord& signals, const TransitionModel& model, const SchedulerSettings& settings)
{
    ScheduleRun run;
    std::set<double> instants(signals.time.begin(), signals.time.end());
    for (const ScheduledTransition& s : transitions)
        if (s.trigger.kind == TriggerKind::Time)
            instants.insert(s.trigger.time);
    for (const auto& [t, c] : signals.commands)
        instants.insert(t);
    for (const auto& [t, st] : signals.safety)
        instants.insert(t);
    if (instants.empty())
        instants.insert(0.0);

    std::string current = start, target;
    double movingUntil = -std::numeric_limits<double>::infinity(), arrived = *instants.begin();
    bool moving = false;
    run.timeline.push_back({arrived, current});
    std::vector<double> holdSince(transitions.size(), std::nan(""));
    std::vector<bool> done(transitions.size(), false);
    std::vector<std::string> lastRefusal(transitions.size());
    std::vector<bool> consumed(signals.commands.size(), false);
    std::string lastFallbackRefusal;

    auto valueAt = [&](const std::string& name, double t, double& out) {
        auto it = signals.values.find(name);
        if (it == signals.values.end() || signals.time.empty())
            return false;
        auto pos = std::upper_bound(signals.time.begin(), signals.time.end(), t);
        if (pos == signals.time.begin())
            return false;
        const std::size_t k = static_cast<std::size_t>(pos - signals.time.begin()) - 1;
        if (k >= it->second.size())
            return false;
        out = it->second[k];
        return std::isfinite(out);
    };
    auto safetyAt = [&](double t) {
        control::SafetyState state = control::SafetyState::Normal;
        for (const auto& [time, st] : signals.safety)
            if (time <= t)
                state = st;
        return state;
    };
    auto begin = [&](double t, const std::string& id, const std::string& to, const std::string& why, std::string& refusal) -> bool {
        ScheduleEvent e{t, id, current, to, why, false, 0.0, ""};
        if (!structure.configuration(to))
            e.reason = to + " is not a configuration of the structure";
        else if (t - arrived < settings.minimumDwell)
            e.reason = "the minimum dwell of " + std::to_string(settings.minimumDwell) + " s in " + current + " has not passed";
        else {
            auto duration = model(current, to);
            if (!duration)
                e.reason = duration.message();
            else {
                e.executed = true;
                e.duration = duration.value();
            }
        }
        if (!e.executed) {
            if (e.reason != refusal) {  // a refusal is recorded when it changes, not at every sample
                refusal = e.reason;
                run.events.push_back(e);
            }
            return false;
        }
        refusal.clear();
        run.events.push_back(e);
        moving = true;
        target = to;
        movingUntil = t + e.duration;
        run.timeline.push_back({t, ""});
        return true;
    };

    for (double t : instants) {
        if (moving && t >= movingUntil) {
            moving = false;
            current = target;
            arrived = movingUntil;
            run.timeline.push_back({movingUntil, current});
        }
        const control::SafetyState safety = safetyAt(t);
        const bool held = safety == control::SafetyState::Fault || safety == control::SafetyState::Shutdown;
        if (held) {
            if (!settings.fallback.empty() && current != settings.fallback && !moving)
                begin(t, "fallback", settings.fallback, std::string("safety monitor: ") + std::string(control::toString(safety)),
                      lastFallbackRefusal);
        }
        // Evaluate every trigger at this instant (signal triggers keep their hold timers).
        int chosen = -1;
        std::string why;
        for (std::size_t i = 0; i < transitions.size(); ++i) {
            const ScheduledTransition& s = transitions[i];
            bool fires = false;
            switch (s.trigger.kind) {
            case TriggerKind::Time: fires = !done[i] && t >= s.trigger.time; break;
            case TriggerKind::Command:
                for (std::size_t c = 0; c < signals.commands.size(); ++c)
                    if (!consumed[c] && signals.commands[c].first <= t && signals.commands[c].second == s.trigger.command
                        && (s.from.empty() || s.from == current)) {
                        consumed[c] = true;
                        fires = true;
                    }
                break;
            case TriggerKind::Signal: {
                double x = 0.0;
                if (valueAt(s.trigger.signal, t, x) && holds(s.trigger, x)) {
                    if (std::isnan(holdSince[i]))
                        holdSince[i] = t;
                    fires = t - holdSince[i] >= s.trigger.holdFor;
                } else {
                    holdSince[i] = std::nan("");
                }
                break;
            }
            }
            if (!fires || (!s.from.empty() && s.from != current) || s.to == current || (moving && s.to == target))
                continue;
            if (chosen < 0 || s.priority > transitions[chosen].priority) {
                chosen = static_cast<int>(i);
                why = describe(s.trigger);
            }
        }
        if (chosen < 0)
            continue;
        const ScheduledTransition& s = transitions[chosen];
        if (held) {
            ScheduleEvent e{t, s.id, current, s.to, why, false, 0.0,
                            std::string("held: the safety monitor is in ") + std::string(control::toString(safety))};
            if (e.reason != lastRefusal[chosen]) {
                lastRefusal[chosen] = e.reason;
                run.events.push_back(e);
            }
            continue;
        }
        if (moving) {
            const std::string reason = "a transition to " + target + " is in progress";
            if (reason != lastRefusal[chosen]) {
                lastRefusal[chosen] = reason;
                run.events.push_back({t, s.id, current, s.to, why, false, 0.0, reason});
            }
            continue;
        }
        if (begin(t, s.id, s.to, why, lastRefusal[chosen]) && s.trigger.kind == TriggerKind::Time)
            done[chosen] = true;
    }
    if (moving) {
        run.timeline.push_back({movingUntil, target});
    }
    return run;
}

}  // namespace resonant::programmable
