# WORK-000058: The control module: controllers, sensors, estimators, actuators and closed loops on models

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-8-feedback-control-architectur-req-chat-20261128-127.md
**Requirements:** RES-ADS-015, RES-ADS-016, RES-ADS-017, RES-ADS-018, RES-ADS-019
**Decision:** ADR-000244
**Evidence:** VER-000059
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T044759-1592233

## Scope

Prompt 34, sections 8 (feedback control architecture, controllers,
performance, stability), 9 (sensors, state estimation, sensor fusion) and 18
(safety and operating constraints). Everything acts on models; no hardware
output is driven.

## Implementation

- **`src/core/control`** (the module of ADR-000244):
  - `LinearSystem.{h,cpp}`: state-space models, linearization of a state model,
    zero-order hold, controllability and observability, poles, frequency
    response, gain, phase and delay margins.
  - `Controllers.{h,cpp}`: PID with anti-windup, derivative on the measurement
    and feedforward; pole placement and observer gains for one input.
  - `Sensors.{h,cpp}`: measurement models with their uncertainty.
  - `Estimators.{h,cpp}`: Luenberger observer, Kalman filter with multi-rate
    fusion and its steady state, extended Kalman filter.
  - `Actuators.{h,cpp}`: actuator models and the monitor of model-level
    operating constraints.
  - `ClosedLoop.{h,cpp}`: the closed-loop simulation with its metrics and the
    stability of the linearized loop.
- **`src/core/coupling/AdaptiveControlStudies.cpp`** (new): the study kinds
  `closed-loop` (a PID loop around a lumped plant) and `linear-analysis`.
- `AdaptiveStudies.cpp`, `AdaptiveStudySupport.h`: the kinds' registration.

## Tests

- `LinearSystem.*` (7), `Controllers.*` (10), `Sensors.*` (7), `Estimators.*` (8),
  `Actuators.*` (9), `ClosedLoop.*` (10): closed forms and second methods, among
  them the exactly sampled linear loop, the delay and gain margins against
  decaying and growing simulations, the steady-state Kalman gain, the
  information-form fusion of two sensors, the extended filter against the
  linearized one on a pendulum.
- `AdaptiveControlStudies.*` (3): the study kinds, disturbances, saturation,
  an envelope fault, a sensor dropout, refusals.
- `ReferenceResults.*`: the entries `adaptive/closed-loop` and
  `adaptive/linear-analysis`.

## Regression impact and documentation

- **Regression impact.** A new module; nothing existing is changed.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the document.**
  One control input; no LQR, MPC, multi-input placement, gain scheduling or
  automatic tuning; no unscented or particle filter; a late reading is treated
  as current; state feedback and the estimators are in the module and its
  tests, the study kind runs PID; stability results are those of the
  linearized loop and say so; the constraints are model-level and are not a
  hardware safety function.
- **Documentation.** `docs/physics/FEEDBACK_CONTROL.md` (new);
  `adaptive_systems.md` RES-ADS-015..019; `REFERENCE_RESULTS.md`;
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`; `requirements.txt`.

## Traceability

REQ-CHAT-20261128-127 -> RES-ADS-015, RES-ADS-016, RES-ADS-017, RES-ADS-018, RES-ADS-019 -> WORK-000058 -> evidence (pending)

## Transitions

- 2026-11-29T09:07:49.247850+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T09:59:33.933874+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
