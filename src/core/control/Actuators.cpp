#include "control/Actuators.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace resonant::control {

Status ActuatorModel::validate() const
{
    const std::string who = "actuator '" + name + "': ";
    if (std::isnan(minimum) || std::isnan(maximum) || !(minimum < maximum))
        return Status::failure(who + "the range must satisfy minimum < maximum");
    if (!std::isfinite(rateLimit) || rateLimit < 0.0)
        return Status::failure(who + "the rate limit must be >= 0");
    if (!std::isfinite(timeConstant) || timeConstant < 0.0)
        return Status::failure(who + "the time constant must be >= 0");
    if (!std::isfinite(backlash) || backlash < 0.0)
        return Status::failure(who + "the backlash must be >= 0");
    const auto coefficient = [](double v) { return std::isfinite(v) && v >= 0.0; };
    if (!coefficient(holdingPower) || !coefficient(powerPerUnitRate) || !coefficient(energyPerUnitSquared))
        return Status::failure(who + "the power coefficients must be >= 0");
    if (!std::isfinite(initial) || initial < minimum || initial > maximum)
        return Status::failure(who + "the initial output must lie within the range");
    return Status::success();
}

std::string ActuatorModel::label() const
{
    std::string text = name;
    if (!unit.empty())
        text += " [" + unit + "]";
    if (idealized)
        text += " (idealized control input: no physical mechanism modelled)";
    return text;
}

Actuator::Actuator(const ActuatorModel& model)
    : m_(model), y_(model.initial), play_(model.initial), command_(model.initial), mean_(model.initial), meanSquare_(model.initial * model.initial),
      safe_(model.initial)
{
}

Result<Actuator> Actuator::create(const ActuatorModel& model)
{
    if (Status s = model.validate(); !s)
        return Result<Actuator>::failure(s.message());
    return Actuator(model);
}

void Actuator::disable(double safeValue)
{
    enabled_ = false;
    safe_ = std::min(std::max(std::isfinite(safeValue) ? safeValue : m_.initial, m_.minimum), m_.maximum);
    arrived_ = y_ == safe_;
}

void Actuator::enable()
{
    if (enabled_)
        return;
    enabled_ = true;
    arrived_ = false;
    play_ = y_;  // the play is centred on where the output stands
    command_ = y_;
}

double Actuator::step(double command, double dt)
{
    if (!(dt > 0.0) || !std::isfinite(dt))
        return y_;
    if (std::isfinite(command))
        command_ = command;
    double target = safe_;
    saturated_ = false;
    if (enabled_) {
        if (m_.backlash > 0.0) {
            if (command_ - play_ > 0.5 * m_.backlash)
                play_ = command_ - 0.5 * m_.backlash;
            else if (command_ - play_ < -0.5 * m_.backlash)
                play_ = command_ + 0.5 * m_.backlash;
        } else {
            play_ = command_;
        }
        target = std::min(std::max(play_, m_.minimum), m_.maximum);
        saturated_ = target != play_;
    }

    // From y0 towards the target: a ramp at the rate limit for t1, then the exponential (or
    // the hold at the target when there is no lag) for the rest of the step.
    const double y0 = y_, d = target - y0, sign = d < 0.0 ? -1.0 : 1.0, tau = m_.timeConstant, rate = m_.rateLimit;
    double t1 = 0.0;
    if (rate > 0.0) {
        if (tau > 0.0)
            t1 = std::abs(d) > rate * tau ? std::min(dt, (std::abs(d) - rate * tau) / rate) : 0.0;
        else
            t1 = std::min(dt, std::abs(d) / rate);
    }
    const double h = dt - t1;
    double y1 = y0 + sign * rate * t1;  // after the ramp
    if (tau <= 0.0 && (rate <= 0.0 || std::abs(d) <= rate * dt))
        y1 = target;                    // reached within the step (at once without a rate limit)
    double integral = 0.5 * (y0 + y1) * t1, square = t1 * (y0 * y0 + y0 * y1 + y1 * y1) / 3.0;
    double y2 = y1;
    if (h > 0.0) {
        if (tau > 0.0) {
            const double delta = y1 - target, e1 = -std::expm1(-h / tau), e2 = -std::expm1(-2.0 * h / tau);  // 1 - e^{-h/tau}, 1 - e^{-2h/tau}
            y2 = target + delta * std::exp(-h / tau);
            integral += target * h + delta * tau * e1;
            square += target * target * h + 2.0 * target * delta * tau * e1 + 0.5 * delta * delta * tau * e2;
        } else {
            integral += y1 * h;
            square += y1 * y1 * h;
        }
    }
    rateLimited_ = rate > 0.0 && t1 >= dt && (tau > 0.0 || std::abs(d) > rate * dt);

    double holdingTime = enabled_ ? dt : 0.0;
    if (!enabled_ && !arrived_) {
        // Charged until the safe value is reached: within the step when the approach is a ramp,
        // and when the exponential has closed to 1e-9 (of the larger of 1 and the value) it is
        // taken as there.
        holdingTime = dt;
        if (tau <= 0.0 && y2 == target) {
            holdingTime = rate > 0.0 ? t1 : 0.0;
            arrived_ = true;
        } else if (std::abs(y2 - target) <= 1e-9 * std::max(1.0, std::abs(target))) {
            y2 = target;
            arrived_ = true;
        }
    }
    const double moved = std::abs(y2 - y0);
    travel_ += moved;
    energy_ += m_.holdingPower * holdingTime + m_.powerPerUnitRate * moved + m_.energyPerUnitSquared * square;
    mean_ = integral / dt;
    meanSquare_ = square / dt;
    y_ = y2;
    return y_;
}

// --- the monitor ---------------------------------------------------------------------------------

std::string_view toString(SafetyState state)
{
    switch (state) {
    case SafetyState::Normal: return "normal";
    case SafetyState::SensorInvalid: return "sensor-invalid";
    case SafetyState::Fault: return "fault";
    case SafetyState::Shutdown: return "shutdown";
    case SafetyState::Disabled: return "disabled";
    }
    return "unknown";
}

SafetyMonitor::SafetyMonitor(std::vector<Envelope> envelopes, double measurementTimeout, bool latchFaults)
    : envelopes_(std::move(envelopes)), since_(envelopes_.size(), std::numeric_limits<double>::quiet_NaN()),
      timeout_(std::isnan(measurementTimeout) ? std::numeric_limits<double>::infinity() : measurementTimeout), latch_(latchFaults)
{
}

void SafetyMonitor::enter(double t, SafetyState state, const std::string& reason)
{
    if (state == state_)
        return;
    state_ = state;
    events_.push_back({t, state, reason});
}

SafetyState SafetyMonitor::update(double t, const std::map<std::string, double>& values, bool measurementValid)
{
    if (std::isnan(lastValid_) || measurementValid)
        lastValid_ = t;  // the timeout runs from the first sample or the last valid reading
    bool violated = false;
    std::string reason;
    for (size_t i = 0; i < envelopes_.size(); ++i) {
        const Envelope& e = envelopes_[i];
        const auto it = values.find(e.signal);
        if (it == values.end())
            continue;
        const double v = it->second;
        if (v >= e.minimum && v <= e.maximum) {
            since_[i] = std::numeric_limits<double>::quiet_NaN();
            continue;
        }
        if (std::isnan(since_[i]))
            since_[i] = t;
        if (t - since_[i] >= e.holdoff - 1e-12 * std::max(1.0, std::abs(t)) && !violated) {
            violated = true;
            std::ostringstream text;
            text << "'" << e.signal << "' = " << v << " outside its envelope [" << e.minimum << ", " << e.maximum << "]";
            if (e.holdoff > 0.0)
                text << " for " << e.holdoff << " s";
            reason = text.str();
        }
    }
    if (violated && !faulted_)
        faultReason_ = reason;
    faulted_ = violated || (latch_ && faulted_);

    if (disabled_)
        enter(t, SafetyState::Disabled, "disabled");
    else if (shutdown_)
        enter(t, SafetyState::Shutdown, "shutdown requested");
    else if (faulted_)
        enter(t, SafetyState::Fault, faultReason_);
    else if (t - lastValid_ > timeout_) {
        std::ostringstream text;
        text << "no valid measurement for " << t - lastValid_ << " s (timeout " << timeout_ << " s)";
        enter(t, SafetyState::SensorInvalid, text.str());
    } else
        enter(t, SafetyState::Normal,
              state_ == SafetyState::SensorInvalid ? "a valid measurement has returned" : "the signals are back within their envelopes");
    return state_;
}

void SafetyMonitor::reset(double t)
{
    faulted_ = false;
    shutdown_ = false;
    faultReason_.clear();
    std::fill(since_.begin(), since_.end(), std::numeric_limits<double>::quiet_NaN());
    lastValid_ = t;
    if (!disabled_)
        enter(t, SafetyState::Normal, "reset");
}

void SafetyMonitor::shutdown(double t, const std::string& reason)
{
    shutdown_ = true;
    if (!disabled_)
        enter(t, SafetyState::Shutdown, reason.empty() ? "shutdown requested" : reason);
}

void SafetyMonitor::disable(double t)
{
    disabled_ = true;
    enter(t, SafetyState::Disabled, "disabled");
}

void SafetyMonitor::enable(double t)
{
    if (!disabled_)
        return;
    disabled_ = false;
    lastValid_ = t;
    if (shutdown_)
        enter(t, SafetyState::Shutdown, "enabled; the shutdown request stands");
    else if (faulted_)
        enter(t, SafetyState::Fault, "enabled; the latched fault stands: " + faultReason_);
    else
        enter(t, SafetyState::Normal, "enabled");
}

}  // namespace resonant::control
