# ADR-000244: Adaptive resonant systems — a domain-independent dynamics module, nonlinear elements on the lumped networks, a control module on the state model, and studies run by one service

**Status:** ACCEPTED
**Date:** 2026-11-28
**Type:** architecture
**Requirements:** `docs/requirements/adaptive_systems.md` RES-ADS-001..006 (the parts REQ-CHAT-20261128-124..132 add to it)
**Request:** REQ-CHAT-20261128-123
**Builds on:** ADR-000222 (lumped oscillator networks), ADR-000226 (accounting studies), ADR-000216 (services), ADR-000214 (optimization), ADR-000240 (independent references)

## Context

The application integrates linear lumped networks with an energy ledger
(`oscillators::integrate`), has closed-form Duffing and Mathieu interfaces
(`oscillators/Nonlinear`), identifies resonances from signals (`dsp/Resonance`),
models harvesters (`mechanics/PiezoelectricBeam`, `Magnetostrictive`) and
optimizes through domain adapters. It has no general nonlinear dynamic model,
no description of a system as states, inputs and outputs, no adaptive-step
integrator, no controller, estimator, sensor or actuator model, and no
closed-loop simulation. The audit is in
`docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md`.

## Decisions

1. **A dynamics module without physics** (`src/core/dynamics`): the state
   model dx/dt = f(x, u, p, t), y = g(x, u, p, t) with named variables (unit,
   role), the integrators (Runge-Kutta 4 with a fixed step; Dormand-Prince
   5(4) with error control), their diagnostics and the step-convergence
   study. It includes no physics domain and no coupling; later parts add
   linearization, stability and continuation here.
2. **Nonlinear behaviour as elements of the existing networks.**
   `oscillators::NonlinearNetwork` is a `Network` plus nonlinear elements from
   a closed catalog (each with its definition, parameters and units, energy,
   range and limitations). There are no free-form expressions: an element is
   code with a stated law, so that dimensions and energy can be checked. The
   ledger of the linear networks is extended, not replaced; the linear
   integrator stays as it is (its element flows serve the accounting studies).
3. **Explicit methods only, chosen for the systems at hand.** Lumped
   resonators with moderate Q are non-stiff: RK4 with a fixed step (a fixed
   number of steps per drive period makes period-wise Fourier projections
   exact in phase) and an adaptive pair for transients. Implicit, Newmark,
   generalized-α and symplectic integrators are not added; a collapsing step
   is reported as stiffness.
4. **Control is a separate module on the state model** (`src/core/control`,
   added by REQ-CHAT-20261128-126..128): resonance tracking, controllers,
   estimators, sensor and actuator models, constraints and the closed-loop
   simulation act on a `dynamics::StateModel`, never on a hardware interface.
   The experiment framework's instruments (`src/hardware`, `experiments/Hardware`)
   are not reachable from it: `tools/check_layering.py` forbids the include.
5. **Studies and one service.** A study is a JSON document with a kind; the
   kinds are registered in `src/core/coupling/AdaptiveStudies` and run by
   `AdaptiveSystemsService` (two methods: describe, run), which the Python
   client and MCP use. Results repeat their whole configuration. New kinds
   need no contract change.
6. **Existing closed forms stay the references.** The Duffing harmonic-balance
   functions of ADR-000222 are kept and become the independent reference of
   the time-domain networks, with the exact elliptic-integral periods.

## Consequences

- Nonlinear lumped systems of any size with a closed energy balance; the
  pendulum element the resonant-pendulum scenario listed as needed exists.
- Distributed nonlinear structures (geometrically nonlinear beams, contact in
  the finite-element models) are not covered: the nonlinear elements act on
  lumped coordinates only.
- Hysteretic elements with internal state are not part of the catalog.

## Alternatives considered

- *An expression language for nonlinear forces:* rejected; expressions bypass
  dimensional and energy checks, which the request forbids.
- *Extending `oscillators::integrate` in place:* rejected; its element-flow
  bookkeeping is tied to linear springs and dampers and is used by the
  accounting studies; the nonlinear integrator shares the model, not the loop.
- *An implicit integrator now:* deferred until a stiff model exists to verify it.
