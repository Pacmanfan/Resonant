#pragma once

// Actuator models and model-level operating constraints for a simulated loop
// (REQ-CHAT-20261128-127, ADR-000244).
//
// Actuator: what stands between a controller's command and the plant's input. In this order:
//
//     backlash     the play operator of width b: the driven value p follows the command only
//                  while |command - p| would exceed b / 2. After a reversal the command must
//                  move by b before the output moves; over a cycle the output traces a
//                  hysteresis loop of width b. (The play sits between the command and the
//                  drive; a load-side backlash with its own inertia is not modelled. From the
//                  centred initial state the first motion takes up b / 2.)
//     saturation   p is limited to [minimum, maximum] (flagged)
//     rate limit   |d output / dt| <= rateLimit
//     lag          tau d output / dt = target - output
//   The rate limit and the lag together are d output / dt = clamp((target - output) / tau,
//   +- rateLimit), advanced EXACTLY over a step for a command held constant over it: a ramp
//   at the limit while |target - output| > rateLimit tau, then the exponential. With tau = 0
//   the output moves to the target at the rate limit, or at once without one.
//
//   Energy [J]: the integral of  holdingPower (while enabled)
//                               + powerPerUnitRate |d output / dt|   (= powerPerUnitRate * travel)
//                               + energyPerUnitSquared output^2      (e.g. the resistive loss of a coil),
//   each integrated in closed form over the step. These are bookkeeping terms the user
//   supplies; no motor, amplifier or thermal model stands behind them.
//
//   disable(safeValue): the fault / shutdown behaviour. The command is ignored and the output
//   is driven to the safe value by the same dynamics (at the rate limit when there is one);
//   the holding power is charged until it arrives and not after.
//
//   idealized = true marks a mathematical control input with no physical mechanism modelled;
//   label() says so wherever the actuator is shown.
//
// SafetyMonitor. THIS IS NOT A HARDWARE SAFETY FUNCTION. Three things are kept apart:
//
//   simulation safety                     keeping a simulated run meaningful: stopping the
//                                         control action of a MODEL when a simulated signal
//                                         leaves the range the model is valid or wanted in.
//                                         This is all the monitor does.
//   model-level operating constraints     the envelopes themselves: limits on named signals of
//                                         the model (a displacement, a command, an estimate),
//                                         stated by the user for the simulated experiment.
//   hardware safety requirements          what protects people and equipment on a real rig:
//                                         interlocks, limit switches, watchdogs, emergency
//                                         stops, their integrity levels and their verification.
//                                         Nothing here implements, replaces or verifies any of
//                                         them, and a run in which this monitor stayed Normal
//                                         is no evidence that a real system would be safe.
//
//   States: Normal; SensorInvalid (no valid measurement for longer than the timeout; left
//   again when a valid one arrives); Fault (a signal outside its envelope for at least the
//   holdoff; latched until reset() unless latchFaults is false); Shutdown (requested through
//   shutdown(), until reset()); Disabled (through disable(); stays until enable(), a reset
//   does not leave it). When several apply the order is Disabled, Shutdown, Fault,
//   SensorInvalid. Every change of state is recorded with its time and reason.

#include "foundation/Result.h"

#include <limits>
#include <map>
#include <string>
#include <vector>

namespace resonant::control {

struct ActuatorModel {
    std::string name, unit;
    double minimum = -std::numeric_limits<double>::infinity(), maximum = std::numeric_limits<double>::infinity();  // saturation
    double rateLimit = 0.0;             // max |d output / dt| (0: none)
    double timeConstant = 0.0;          // s, first-order lag (0: none)
    double backlash = 0.0;              // dead band width, in the unit (0: none)
    double holdingPower = 0.0;          // W drawn whenever the actuator is enabled
    double powerPerUnitRate = 0.0;      // W per (unit/s)
    double energyPerUnitSquared = 0.0;  // W per unit^2: power = energyPerUnitSquared * output^2
    double initial = 0.0;               // the output at the start, within the range
    bool idealized = false;             // a mathematical control input, no physical mechanism modelled
    Status validate() const;
    // "name [unit]", with " (idealized control input: no physical mechanism modelled)" when idealized.
    std::string label() const;
};

class Actuator {
public:
    static Result<Actuator> create(const ActuatorModel& model);
    // Advances by dt (> 0) with the command held over the step; returns the output at its end.
    // A command that is not finite is taken as the previous one.
    double step(double command, double dt);
    double output() const { return y_; }
    double lastMean() const { return mean_; }       // the time average of the output over the last step (exact)
    double lastMeanSquare() const { return meanSquare_; }  // the time average of its square over the last step (exact)
    bool saturated() const { return saturated_; }   // the command (after the backlash) was outside the range in the last step
    bool rateLimited() const { return rateLimited_; }  // the output was still moving at the rate limit when the last step ended
    double energy() const { return energy_; }       // J consumed so far
    double travel() const { return travel_; }       // the integral of |d output|
    void disable(double safeValue);                 // limited to the range
    void enable();                                  // back to following the command, from where the output is
    bool enabled() const { return enabled_; }
    bool atSafeValue() const { return !enabled_ && arrived_; }
    const ActuatorModel& model() const { return m_; }

private:
    explicit Actuator(const ActuatorModel& model);
    ActuatorModel m_;
    double y_ = 0.0, play_ = 0.0, command_ = 0.0, mean_ = 0.0, meanSquare_ = 0.0, energy_ = 0.0, travel_ = 0.0, safe_ = 0.0;
    bool saturated_ = false, rateLimited_ = false, enabled_ = true, arrived_ = false;
};

// A model-level operating constraint: the named signal must stay within [minimum, maximum].
struct Envelope {
    std::string signal;
    double minimum = -std::numeric_limits<double>::infinity(), maximum = std::numeric_limits<double>::infinity();
    double holdoff = 0.0;  // s the violation must last before it is a fault
};
enum class SafetyState { Normal, SensorInvalid, Fault, Shutdown, Disabled };
std::string_view toString(SafetyState state);
struct SafetyEvent {
    double time = 0.0;
    SafetyState state = SafetyState::Normal;  // the state entered
    std::string reason;
};

class SafetyMonitor {
public:
    // measurementTimeout: s without a valid reading before SensorInvalid (infinite: never).
    explicit SafetyMonitor(std::vector<Envelope> envelopes, double measurementTimeout, bool latchFaults = true);
    // Called every controller sample, in increasing time, with the named signal values and
    // whether a valid measurement arrived at this sample. An envelope whose signal is not among
    // the values is not evaluated at this sample (the caller decides whether that is an error:
    // see envelopes()); a value that is not a number counts as outside.
    SafetyState update(double t, const std::map<std::string, double>& values, bool measurementValid);
    SafetyState state() const { return state_; }
    const std::vector<SafetyEvent>& events() const { return events_; }
    const std::vector<Envelope>& envelopes() const { return envelopes_; }
    void reset(double t);                               // clears a latched fault and a shutdown, restarts the timers
    void shutdown(double t, const std::string& reason); // a requested shutdown
    void disable(double t);
    void enable(double t);

private:
    void enter(double t, SafetyState state, const std::string& reason);
    std::vector<Envelope> envelopes_;
    std::vector<double> since_;  // per envelope: the time its current violation began (NaN: none)
    double timeout_ = 0.0, lastValid_ = std::numeric_limits<double>::quiet_NaN();
    bool latch_ = true, faulted_ = false, shutdown_ = false, disabled_ = false;
    std::string faultReason_;
    SafetyState state_ = SafetyState::Normal;
    std::vector<SafetyEvent> events_;
};

}  // namespace resonant::control
