# WORK-000125: Benchmarking physical computation: digital references, noise, robustness, capacity, cost inside a boundary

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-10-physical-computation-versus-req-chat-20261128-147.md
**Requirements:** RES-PHC-025, RES-PHC-026, RES-PHC-027, RES-PHC-028, RES-PHC-029, RES-PHC-030
**Decision:** ADR-000259
**Evidence:** VER-000131
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T025626-786683,20261130T023502-541219

## Scope

Prompt 36, stage 5 of 10: sections 10 (physical computation against its digital reference)
and 11 (noise, precision and information capacity).

## Implementation

- **`src/core/coupling/ComputingBenchmark.{h,cpp}`** (new): the benchmark of the design's
  operations on its configurations.
- `ComputingCatalog.cpp`: the implemented metrics, noise sources, uncertainty methods and
  boundary components.

## Tests

- `ComputingBenchmark.*` (3) in `tests/core/test_computing_benchmark.cpp`: repeatability through
  the readout against its prediction, Monte Carlo and linear tolerances and the environmental
  drift against their closed forms, distinguishable levels against seeded decisions, energy
  only inside a complete stated boundary.

## Regression impact and documentation

- **Regression impact.** New files.
- **Limitations:** the noisy readout applies to decoded-value operations; Gaussian white noise;
  every figure simulated or stated, none measured; digital figures only as stated.
- **Documentation.** `docs/computing/BENCHMARK_METHODOLOGY.md` (new); RES-PHC-025..030; the
  manifests.

## Traceability

REQ-CHAT-20261128-147 -> RES-PHC-025, RES-PHC-026, RES-PHC-027, RES-PHC-028, RES-PHC-029, RES-PHC-030 -> WORK-000125 -> evidence (pending)

## Transitions

- 2026-11-30T07:04:00.410348+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-30T07:58:17.030677+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
