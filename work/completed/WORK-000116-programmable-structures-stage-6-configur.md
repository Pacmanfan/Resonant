# WORK-000116: Programmable structures stage 6: configuration planning, supervision, gain scheduling, optimization

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-12-configuration-planning-and--req-chat-20261128-138.md
**Requirements:** RES-PGM-031, RES-PGM-032, RES-PGM-033, RES-PGM-034
**Decision:** ADR-000258
**Evidence:** VER-000119
**Test-Suites:** core, layering, audits
**Test-Run:** 20261130T021306-301209

## Scope

REQ-CHAT-20261128-138, stage 6 of 10 of Prompt 35: configuration planning and control
(sections 12, 13 and 14): sequences through intermediate configurations, a supervisor that
selects configurations from measured conditions with its uncertainty, gain scheduling checked
per configuration, and optimization over configurations.

## Implementation

- `src/core/programmable/ConfigurationPlanning.{h,cpp}`: transition estimates from an evaluator,
  the cheapest feasible sequence (Dijkstra over energy, time or steps) with every evaluated edge,
  performance maps, and the supervisor (robust gain over the estimate's uncertainty, latency,
  hysteresis, minimum dwell, energy budget, safety fallback), each decision with its reason.
- `src/core/coupling/ProgrammableControl.{h,cpp}`: the transition evaluator from the simulated
  transitions, wave performance maps of configurations, and the stability of a controller per
  configuration on the configuration's lumped network (control::pidLoopStability), with the
  schedule's fallback where a configuration's loop is unstable.
- `src/core/coupling/ProgrammableOptimization.{h,cpp}`: the optimization adapter "programmable"
  (choices of configuration evaluated on their computed responses), registered in
  `coupling/OptimizationRegistry.cpp`.
- `tests/core/ProgrammableFixture.h`: the shared waveguide fixture.

## Tests

- Core: `ProgrammablePlanning.*` (4 cases: an unreachable target reached through checked
  intermediate configurations; the supervisor selecting from the measured frequency with
  latency, budget, uncertainty and fault fallback; a controller stable in one configuration and
  unstable in another, from the sampled loop's delay phase; the optimizer choosing on computed
  responses).
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- New modules; the optimization registry gains one adapter.
- Documentation: RES-PGM-031..034, `docs/programmable/CONFIGURATION_CONTROL.md`,
  `docs/requirements/requirements.txt`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Decisions on precomputed maps of static configurations; the controller check is linear on the
  lumped network of each configuration (no check during the transition itself).

## Traceability

REQ-CHAT-20261128-138 -> RES-PGM-031, RES-PGM-032, RES-PGM-033, RES-PGM-034 -> WORK-000116 -> evidence (pending)

## Transitions

- 2026-11-30T06:24:43.954456+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-30T07:25:35.694620+00:00 active -> completed by agent-dev-20261129104852-c8369e
