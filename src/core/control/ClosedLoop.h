#pragma once

// The closed-loop simulation (REQ-CHAT-20261128-127, ADR-000244): a continuous plant
// (dynamics::StateModel) in a loop with sampled sensors, an optional estimator, a discrete
// controller and an actuator. Everything here acts on models; nothing drives hardware.
//
// The sequence at every control instant t_k = k Ts:
//   1. the plant's true outputs are evaluated; every sensor is polled (it delivers at its own
//      rate, see control/Sensors.h); a reading becomes available `latency` later and is used
//      at the first control instant at or after that. The controller sees the last available
//      valid reading, zero-order held.
//   2. the safety monitor, when given, is updated with the named signals
//          "setpoint", "output" (the TRUE controlled output: known in a simulation only),
//          "measurement" (the held reading), "error" (setpoint - measurement), "estimate"
//          (when there is an estimator), "command" (the last one issued), "actuator" (its
//          output) and every plant output under its own name (true values),
//      and with whether a valid reading arrived at this instant.
//   3. Normal: the controller computes a command, which takes effect `computationDelay` later.
//      SensorInvalid: the controller holds its last command (the documented behaviour on a
//      loss of measurement; without a monitor the controller simply keeps using the held
//      reading). Fault / Shutdown / Disabled: the actuator is disabled towards its `initial`
//      (safe) value and the controller is reset.
//   4. the plant is integrated to t_{k+1}, in sub-steps of the solver step (default Ts / 10)
//      that end where a delayed command takes effect. Over each sub-step the actuator is
//      advanced exactly (control/Actuators.h) and the plant input is held at the actuator's
//      exact mean over the sub-step: exact for an actuator whose output is piecewise constant,
//      second order in the sub-step when it has a lag or a rate limit.
//
// What is NOT in it: sensors are polled at the control instants only (a sensor faster than the
// controller delivers one reading per instant, a latency is effective in whole control
// periods); quantization of the command; controller arithmetic of finite word length; jitter
// of the sampling; more than one control input; anti-aliasing filters. The state-feedback
// loop takes its linear model in ABSOLUTE coordinates (operating point at the origin) and its
// Kalman filter treats a late reading as current and its own (range-limited) command as the
// applied input.
//
// pidLoopStability is a statement about the LINEARIZED loop only: margins from
//     L(jw) = S C(e^{jwTs}) A(jw) G(jw) H(jw) e^{-jw (computationDelay + latency)}
// (S the sensor's gain, C the PID, A the actuator's lag, G the plant's linearization, H the
// zero-order hold (1 - e^{-jwTs}) / (jwTs), whose phase is the half-sample delay; aliasing is
// neglected, so the margins are approximate near the Nyquist frequency), and the poles of the
// exactly sampled linear loop (any delay included). Saturation, rate limits, backlash,
// quantization, noise and the plant's nonlinearity are not in it.

#include "control/Actuators.h"
#include "control/Controllers.h"
#include "control/LinearSystem.h"
#include "control/Sensors.h"
#include "dynamics/Integrators.h"
#include "dynamics/SystemModel.h"
#include "foundation/Result.h"

#include <complex>
#include <functional>
#include <string>
#include <vector>

namespace resonant::control {

enum class Feedback { Measurement, Estimate };  // what the PID sees: the held sensor reading, or the estimator hook's output

// What the estimator hook of the PID loop is given at every control instant.
struct EstimatorInput {
    double time = 0.0;
    double measurement = 0.0;     // the held reading (meaningless until hasMeasurement)
    bool hasMeasurement = false;  // a valid reading has been available at some instant
    bool fresh = false;           // a valid reading arrived at this instant
    double command = 0.0;         // the last command issued
    double actuator = 0.0;        // the actuator's output now
    double setpoint = 0.0;
};

struct LoopOptions {
    double duration = 0.0, controlSampleTime = 0.0;  // s; the controller's period Ts
    dynamics::IntegrationOptions solver;             // for the plant between control instants (step 0: Ts / 10)
    dynamics::Vector x0;                             // plant initial state
    int controlInput = 0;                            // index of the plant input the actuator drives
    int controlledOutput = 0;                        // index of the plant output that is regulated (its TRUE value is used for the metrics)
    std::function<double(double t)> setpoint;        // r(t), sampled at the control instants; empty: zero
    // Values for ALL plant inputs (the control input's entry is added to the actuator output); empty: zero.
    std::function<dynamics::Vector(double t)> disturbance;
    double computationDelay = 0.0;                   // s between sampling and the new command taking effect
    double settlingBand = 0.02;                      // relative to the step, for the settling time
    int samples = 1000;                              // stored samples of the record (control instants, evenly thinned; the last is always stored)
    // The PID loop only:
    Feedback feedback = Feedback::Measurement;
    std::function<double(const EstimatorInput&)> estimator;  // returns the estimate of the measured quantity; called at every control instant
    std::function<double(double t)> feedforward;     // the signal the PID's feedforwardGain multiplies; empty: zero
    // The state-feedback loop only: the Kalman filter's initial estimate (empty: zero) and the
    // variance on the diagonal of its initial covariance.
    dynamics::Vector estimatorX0;
    double estimatorVariance = 1.0;
    Status validate() const;
};

struct LoopRecord {
    // At the stored control instants. `command` is the command decided at that instant,
    // `actuator` the applied output at it (before that command acts), `error` setpoint - output
    // (true). `measured` is the held reading (NaN until the first valid one is available).
    // `estimated` is empty when there is no estimator (NaN where the estimator gave none);
    // `stateEstimate` [state][sample] is filled by the state-feedback loop.
    std::vector<double> time, setpoint, output, measured, estimated, command, actuator, error;
    std::vector<int> saturated, safetyState;  // 0/1; the SafetyState as an integer (0 without a monitor)
    std::vector<std::vector<double>> stateEstimate;
    // Metrics of the true controlled output against the setpoint, evaluated at every solver
    // sub-step. The step metrics refer to the last change of the setpoint (t = 0 without one):
    // the step is from the output at that instant to the final setpoint.
    bool stepMetricsValid = false;        // false: there was no step (the three below are NaN); see metricsNote
    std::string metricsNote;
    double riseTime = 0.0;                // 10 % to 90 % of the step; -1: 90 % was not reached
    double settlingTime = 0.0;            // from the step until the output stays within settlingBand of it; -1: did not settle
    double overshoot = 0.0;               // fraction of the step
    double steadyStateError = 0.0;        // the mean of setpoint - output over the last 5 % of the run
    double integralAbsoluteError = 0.0, integralSquaredError = 0.0, rmsError = 0.0;  // over the whole run
    double controlEffort = 0.0;           // integral of (actuator output)^2 dt
    double saturationTime = 0.0;          // s with the controller's or the actuator's output at a limit
    double controlEnergy = 0.0;           // the actuator's energy account, J
    double actuatorTravel = 0.0;
    std::vector<SafetyEvent> events;
    dynamics::Vector finalState;          // of the plant
    dynamics::Diagnostics diagnostics;
    std::string actuatorLabel;            // says "idealized" when the actuator is
};

// One PID loop: sensor (required) -> [estimator hook] -> PID -> actuator -> plant. The PID's
// sampleTime must equal options.controlSampleTime. Until the first valid reading is available
// the command stays at the actuator's initial value.
Result<LoopRecord> simulatePidLoop(const dynamics::StateModel& plant, const SensorModel& sensor, const PidOptions& pid, const ActuatorModel& actuator,
                                   const LoopOptions& options, SafetyMonitor* safety = nullptr);

// State feedback with an estimator: u = -K xhat + N r, xhat from a KalmanFilter on
// `discreteModel` (sampleTime = options.controlSampleTime; its output rows are the plant's
// outputs, its input the control input alone or all plant inputs) fed by the sensors' valid
// readings with the variances their models imply (a sensor without noise and quantization
// has none: refused). Q is the filter's process noise covariance.
Result<LoopRecord> simulateStateFeedbackLoop(const dynamics::StateModel& plant, const std::vector<SensorModel>& sensors, const LinearSystem& discreteModel,
                                             const Eigen::RowVectorXd& K, double N, const Eigen::MatrixXd& Q, const ActuatorModel& actuator,
                                             const LoopOptions& options, SafetyMonitor* safety = nullptr);

struct LoopStability {
    Margins margins;                                   // approximate (see above)
    std::vector<std::complex<double>> closedLoopPoles; // of the exactly sampled linear loop, in the z plane
    bool stable = false;                               // every pole inside the unit circle
    double spectralRadius = 0.0;                       // the largest |z|: the loop's envelope changes by this factor per sample
    double loopDelay = 0.0;                            // s: computationDelay + the latency as it is effective (whole control periods)
    bool equilibrium = false;                          // the operating point is an equilibrium of the plant
    double residual = 0.0;                             // |f(x0, u0)|
    std::string scope;
};
// The stability of the PID loop linearized about the operating point (x0, u0) of the plant.
// Refused when the sensor is slower than the controller (a multi-rate loop is not analysed) or
// when the sensed output depends on the control input directly and the actuator has no lag.
Result<LoopStability> pidLoopStability(const dynamics::StateModel& plant, const dynamics::Vector& x0, const dynamics::Vector& u0, const SensorModel& sensor,
                                       const PidOptions& pid, const ActuatorModel& actuator, const LoopOptions& options);

}  // namespace resonant::control
