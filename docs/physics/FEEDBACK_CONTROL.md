# Feedback Control, Sensors and State Estimation

**Status:** current (REQ-CHAT-20261128-127, RES-ADS-015..019, ADR-000244). Code:
`src/core/control`. Study kind: `closed-loop`. Everything here acts on models; see
"Safety" for what that does and does not mean.

## Parts of a loop

    setpoint ─▶ controller ─▶ actuator ─▶ plant ─▶ output
                    ▲                        │
                    └── estimator ◀── sensors ┘

| Part | Type | What it is |
|---|---|---|
| Plant | `dynamics::StateModel` | dx/dt = f(x, u, t), y = g(x, u, t), continuous, integrated between control instants |
| Sensor | `control::SensorModel` | a measurement model of one plant output |
| Estimator | `KalmanFilter`, `LuenbergerObserver`, `ExtendedKalmanFilter` | reconstructs the state from readings |
| Controller | `PidController`, state feedback `u = −K x̂ + N r` | discrete, at its sample time |
| Actuator | `control::ActuatorModel` | range, rate limit, lag, backlash, energy |
| Constraints | `control::SafetyMonitor` | envelopes and states of the simulated loop |
| Record | `control::LoopRecord` | signals and metrics |

## Controllers

**PID** (discrete, sample time T):

    P = kp (r − y)        I[k] = I[k−1] + ki T (r − y)
    D[k] = Tf/(Tf + T) D[k−1] − kd/(Tf + T) (y[k] − y[k−1])        u = sat(P + I + D + kff · f)

The derivative acts on the measurement (no kick at a setpoint step) through a
first-order filter Tf. Anti-windup: `Clamp` (the integral is not advanced while the
output is saturated in the error's direction) or `BackCalculation` (the integral is
driven by (T/Tt)(u − v)). The limits are the controller's own: set them to the
actuator's range. Feedforward of a known disturbance removes its effect only when its
gain is right; with a wrong gain the residual error remains, and only feedback removes it
(`Controllers.FeedforwardRemovesAKnownDisturbanceOnlyWhenItsGainIsRight`).

**State space.** `linearize` gives (A, B, C, D) of a state model about (x0, u0) by central
differences and reports whether that point is an equilibrium. `discretize` is the
zero-order hold (matrix exponential by scaling and squaring). `controllability` and
`observability` are Kalman rank tests on a balanced pair. `placePoles` is Ackermann's
formula for one input, refused for an uncontrollable pair and checked against the poles
it was asked for; `placeObserverPoles` is its dual; `referenceGain` gives unit DC gain.

**Not provided:** LQR and LQG design, model predictive control, multi-input pole
placement, gain scheduling, automatic tuning, setpoint weighting.

## Sensors

reading = calibrationGain · quantize(clip((1 + gainError) · true + bias + noise)) + calibrationOffset

with a sample rate, a latency (the reading is available later than it was taken), a range
(a clipped reading is flagged), dropouts (intervals without a measurement) and a seed.
`standardUncertainty()` is the random part, `|calibrationGain| sqrt(noise² + LSB²/12)`;
bias and gain error are systematic and reported separately. No bandwidth, drift or 1/f
noise is modelled.

## State estimation

| Estimator | Model | Assumptions |
|---|---|---|
| Luenberger observer | linear, discrete | a known model; the error decays with the placed poles |
| Kalman filter | linear, discrete | white Gaussian process and measurement noise of the stated covariances; the covariance it reports is only as good as those |
| Extended Kalman filter | a nonlinear state model, sampled | nearly linear over one covariance; it can diverge otherwise |

The Kalman filter takes whichever measurements arrived at an instant, each with its
variance: sensors of different rates fuse, and with none the covariance grows. Its
normalized innovation is reported as a consistency check. A filter is not applied because
it exists: the EKF is for a plant whose nonlinearity matters over the estimate's
uncertainty (a pendulum at large angle: 0.017 rad error against 1.6 rad for a filter
built on the linearization at rest). **Not provided:** unscented and particle filters,
smoothers, out-of-sequence updates (a late reading is treated as current).

An estimated state is recorded as `estimated`, a sensor reading as `measured`, the plant's
true output as `output`.

## Performance

From a closed-loop record: rise time (10–90 %), settling time (into a relative band and
staying), overshoot, steady-state error, integrals of the absolute and squared error,
RMS error, control effort ∫u² dt, time in saturation, the actuator's energy and travel.
Step metrics are given only when the setpoint ends in a step and say so otherwise.

## Stability, and its scope

`pidLoopStability` linearizes the plant about an operating point and forms the loop
transfer function with the controller's discrete response, the actuator's lag, the
zero-order hold `(1 − e^{−jωT})/(jωT)`, the computation delay and the sensor's latency. It
returns the gain margin, the phase margin, the delay margin, and the closed-loop poles of
the exactly sampled linear loop.

These agree with the simulation: at 0.7 of the delay margin the simulated loop decays,
at 1.3 it grows, at the rates the poles predict; likewise for the gain margin
(`ClosedLoop.TheDelayMarginOfTheLinearLoopSeparatesStableFromGrowingSimulations`).

**Scope.** These are properties of the loop *linearized about that operating point*.
Saturation, rate limits, backlash and the plant's nonlinearity are not in them. A stable
linearization does not make a nonlinear loop stable for large disturbances, and nothing
here claims global stability. Every result carries this statement (`scope`).

## Safety

Three different things:

1. **Simulation safety**: the simulated loop does not run away silently. A diverging
   integration fails with the time; an envelope violation stops the controller.
2. **Model-level operating constraints**: actuator range and rate, envelopes on signals,
   the states `normal`, `sensor-invalid` (no valid reading for longer than a timeout: the
   command is held), `fault` (an envelope was left for longer than its hold-off: the
   actuator goes to its safe value and the controller is reset; latched), `shutdown`
   (requested) and `disabled`, with an event log.
3. **Hardware safety requirements**: interlocks, independent limiters, certified
   functions. **None of that is here.**

A simulated constraint is not sufficient for deployment on equipment. The control module
cannot include the instrument abstraction (`tools/check_layering.py`), no study starts an
output, and the existence of a simulated controller enables no hardware actuation.
Connecting a controller to an instrument would need its own interface, safety review and
request.

## Study

    {"kind": "closed-loop",
     "plant": {"model": {"type": "duffing", "mass": 1, "damping": 0.4, "stiffness": 20}},
     "sensor": {"output": "x.position", "sampleRateHz": 200, "noiseRms": 1e-4},
     "controller": {"type": "pid", "kp": 60, "ki": 120, "kd": 4, "outputMin": -50, "outputMax": 50},
     "actuator": {"minimum": -50, "maximum": 50, "timeConstant": 0.01},
     "setpoint": [[0, 0], [0.5, 0.1]], "duration": 5, "controlSampleTime": 0.005}

returns the signals, the metrics, the linear stability analysis with its scope, and the
safety events.

Tests: `tests/core/test_linear_system.cpp`, `test_controllers.cpp`, `test_sensors.cpp`,
`test_estimators.cpp`, `test_actuators.cpp`, `test_closed_loop.cpp`,
`test_adaptive_control_studies.cpp`.
