# WORK-000141: Nonlinear physical computing: bistable thresholds, memory, characterization and chaos

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-8-nonlinear-physical-computing-req-chat-20261128-148.md
**Requirements:** RES-PHC-031, RES-PHC-032, RES-PHC-033, RES-PHC-034, RES-PHC-035
**Decision:** ADR-000259
**Evidence:** VER-000136
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T033309-1159331

## Scope

Prompt 36, stage 6 of 10: section 8 (nonlinear physical computing), on Prompt 34's nonlinear
networks, integrators and stability analysis.

## Implementation

- **`src/core/coupling/ComputingNonlinear.{h,cpp}`** (new): the nonlinear backend, threshold and
  hysteretic memory, the characterization and the largest Lyapunov exponent.
- `ComputingCatalog.cpp`: the polynomial spring, the backend and its operations;
  `ComputingOperations.cpp`: the dispatch to the nonlinear backend.

## Tests

- `ComputingNonlinear.*` (3) in `tests/core/test_computing_nonlinear.cpp`: the wells, barrier,
  eigenvalues and static switching force against their closed forms, the loop, sensitivities,
  noise tolerance and basins, threshold and memory against digital references, and the
  Duffing-Holmes oscillator chaotic and periodic.

## Regression impact and documentation

- **Regression impact.** New files; the operations dispatch one more backend.
- **Limitations:** one switching coordinate; Hann pulses; force noise held over a fiftieth of the
  pulse; only the largest Lyapunov exponent.
- **Documentation.** `docs/computing/NONLINEAR_COMPUTING.md` (new); RES-PHC-031..035; the manifests.

## Traceability

REQ-CHAT-20261128-148 -> RES-PHC-031, RES-PHC-032, RES-PHC-033, RES-PHC-034, RES-PHC-035 -> WORK-000141 -> evidence (pending)

## Transitions

- 2026-11-30T07:59:37.795524+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-30T08:41:48.009778+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
