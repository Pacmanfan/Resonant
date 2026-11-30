# WORK-000085: Joint physical and control optimization of adaptive systems

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-12-joint-physical-and-control--req-chat-20261128-130.md
**Requirements:** RES-ADS-026, RES-ADS-027
**Decision:** ADR-000244
**Evidence:** VER-000083
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T155857-2682843

## Scope

Prompt 34, section 12 (joint physical and control optimization: design
variables, objectives, constraints, robust adaptive design).

## Implementation

- **`src/core/coupling/AdaptiveOptimization.{h,cpp}`** (new): the adapter
  `adaptive` of the optimization framework. Every candidate runs the complete
  `adaptive-resonator` study; physical and control numbers of the study are
  the design variables; the run's results are the quantities; a list of
  stated scenarios gives per-scenario, mean and worst-case quantities.
- **`src/core/coupling/OptimizationRegistry.cpp`**: the adapter's registration.

## Tests

- `AdaptiveOptimization.*` (3): the adapter's quantities are the study's own
  results; a control and a physical variable optimized together under a
  constraint on a model output, and the case in which no candidate is
  feasible; scenario mean and worst case, and what they are called.

## Regression impact and documentation

- **Regression impact.** One more adapter in the registry; the optimization
  framework itself is unchanged.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the document.**
  Quantities of the lumped loop only: no peak stress, strain, control voltage,
  stability-margin or manufacturing constraint; structural choices are not
  variables; scenarios are a stated finite list, not a distribution;
  probabilistic evaluation is the framework's robust setting; one closed-loop
  simulation per candidate and scenario.
- **Documentation.** `docs/optimization/ADAPTIVE_SYSTEM_OPTIMIZATION.md` (new);
  `adaptive_systems.md` RES-ADS-026, -027; `IMPLEMENTATION_STATUS.md`;
  `docs/README.md`; `requirements.txt`.

## Traceability

REQ-CHAT-20261128-130 -> RES-ADS-026, RES-ADS-027 -> WORK-000085 -> evidence (pending)

## Transitions

- 2026-11-29T20:18:09.422324+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T21:14:32.961850+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
