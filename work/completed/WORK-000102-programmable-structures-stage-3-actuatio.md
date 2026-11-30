# WORK-000102: Programmable structures stage 3: actuation, transition planning, mechanics and scheduling

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-9-physical-actuation-and-trans-req-chat-20261128-135.md
**Requirements:** RES-PGM-015, RES-PGM-016, RES-PGM-017, RES-PGM-018, RES-PGM-019, RES-PGM-020
**Decision:** ADR-000258
**Evidence:** VER-000105
**Test-Suites:** core, layering, audits
**Test-Run:** 20261129T234906-3005805

## Scope

REQ-CHAT-20261128-135, stage 3 of 10 of Prompt 35: physical actuation and transition mechanics
(sections 7 and 9): actuators with stated characteristics, transition planning from their
limits, the mechanics and energy of a transition, its feasibility, reconfiguration as a dynamic
process, and scheduling.

## Implementation

- `src/core/programmable/Actuation.{h,cpp}`: actuator characteristics (linear, rotary, switch:
  force, speed, acceleration, efficiency, regeneration, holding and standby power, continuous
  rating, lag, switch time and energy), refused when incomplete; the control::ActuatorModel of a
  drive (`commandModel`).
- `src/core/programmable/TransitionPlanning.{h,cpp}`: the plan between two states: releases before
  the motion, trapezoidal or triangular joint profiles from the limits (synchronized or
  sequential), engagements after; manual mechanisms idealized and said so; `TransitionPlan::at`.
- `src/core/programmable/Scheduling.{h,cpp}`: triggers on signals, commands and time with a minimum
  dwell, a safety fallback and refusals recorded once.
- `src/core/coupling/ProgrammableTransitions.{h,cpp}`: the simulated transition: rigid-body
  inverse dynamics (Lagrange's equations with numerical Jacobians, closed loops by constraint
  projection) along the commanded motion with gravity, joint friction and connection damping; the
  actuators' force, power, electrical energy, regeneration and holding; the energy balance with
  its residual; strain of held connections; switching effects; the command model's lag delaying
  completion; the mount transient of a compliant base (staged one-way); `performTransition`
  records the change with its fidelity.
- Description: joint friction and damping (schema 3, migration 2 -> 3); `closureEquations`.

## Tests

- Core: `ProgrammableTransitions.*` (11 cases): limits refused; plan timing d / v + v / a and
  2 sqrt(d / a), switches sequenced; m a + F_c and F_c d for a horizontal move, regeneration;
  lifting m g and a weak actuator refused; a rotary drive m g L + (I_c + m L^2) alpha; a four-bar
  transition's energy balance against the links' potential; a latched pair that cannot move; a
  lagging actuator; a mounted base ringing; the scheduler; the 2 -> 3 migration.
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- `src/core/programmable` and new coupling modules; existing behaviour unchanged.
- Documentation: RES-PGM-015..020, `docs/programmable/RECONFIGURATION_MECHANICS.md`,
  `docs/requirements/requirements.txt`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Rigid bodies along the commanded motion (inverse dynamics): no structural flexibility during
  a transition; the base's response is one-way.
- A switch is its stated time and energy; engaging a connection dissipates the relative kinetic
  energy (perfectly plastic), with no contact force history.

## Traceability

REQ-CHAT-20261128-135 -> RES-PGM-015, RES-PGM-016, RES-PGM-017, RES-PGM-018, RES-PGM-019, RES-PGM-020 -> WORK-000102 -> evidence (pending)

## Transitions

- 2026-11-30T03:04:45.789576+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-30T05:11:29.916348+00:00 active -> completed by agent-dev-20261129104852-c8369e
