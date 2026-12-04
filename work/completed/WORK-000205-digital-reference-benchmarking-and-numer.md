# WORK-000205: Digital reference, benchmarking and numerical integrity of programmable physical computing (Prompt 37, stage 6)

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-13-digital-reference-and-physi-req-chat-20261128-168.md
**Requirements:** RES-PHC-025, RES-PHC-029, RES-PHC-030, RES-PHC-069, RES-PHC-070, RES-PHC-071
**Decision:** ADR-000302
**Evidence:** VER-000206
**Test-Run:** 20261203T220805-2438690

## Scope

Prompt 37 stage 6 (sections 13 digital reference and physical benchmarking, 14 noise, precision and
information capacity, 21 numerical integrity), extending the Prompt 36 benchmark (RES-PHC-025..030)
instead of building another. An audit of what exists mapped every item of sections 13 and 14 to
where it is computed (docs/computing/BENCHMARK_METHODOLOGY.md); the gaps filled here: the
references' provenance, comparisons between equivalent boundaries only (a passive network was
comparable with a whole digital system), programmed devices, numerical integrity, one fidelity label.

## Implementation

- `src/core/coupling/ComputingIntegrity.{h,cpp}` (new): the twelve checks of section 21 on a
  configuration's model with the existing solvers (RK4 tone at a step and half of it against the
  phasor of the same network, modes, power balance and ledger, k D of lumped acoustics, FDTD cells
  per wavelength and the Yee dispersion relation, settling, Nyquist, programmed strips against their
  longitudinal resonance) with statuses verified, failed, assumed, not applicable, not evaluated;
  the claims a record permits; `fidelityLabel`.
- `src/core/coupling/ComputingBenchmark.{h,cpp}`: `referenceProvenance` per row, the dynamic range,
  equivalent boundaries (the digital figures name their components; a passive network alone is
  never compared; ratios, never a verdict), optional integrity per configuration, and
  `runBenchmark(design, workspace, request)` for programmed devices.
- `src/core/coupling/ComputingRequests.{h,cpp}`: request kind `integrity`; the benchmark's
  `integrity` field. `src/app/PhysicalComputingPanel.cpp`: the integrity request's template.

## Tests

- `tests/core/test_computing_integrity.cpp` (new, 5 cases): convergence, stability, settling against
  decay c / 2m, resolution against decay / pi, energy and phase on the example's coupled resonators;
  failures for a coarse grid, a low sample rate, an undamped network, a refused negative coupling;
  the lumped acoustic network's k D at 200 Hz and 5 kHz; the free field assumed and the FDTD grid's
  dispersion against (k dx)^2 (1 - S^2) / 24 at 14 and 6 cells; a programmed configuration resolved
  through its materials.
- `tests/core/test_computing_benchmark.cpp`: provenance and dynamic range; equivalent boundaries
  (equal, wider digital figures, a passive network alone, unstated digital components); integrity on
  request; a programmed device benchmarked through its material states (the short-circuited strips
  give the lower centre).
- `tests/core/test_computing_requests.cpp`: the integrity request runs; ten request kinds.

## Regression impact and documentation

- A digital comparison now needs the digital figures' boundary; the one existing test that compared
  states it. Results gain fields; none is removed.
- Documentation: physical_computing.md (RES-PHC-069..071; 025, 029, 030 amended), ADR-000302,
  docs/computing/NUMERICAL_INTEGRITY.md (new), BENCHMARK_METHODOLOGY.md (equivalent boundaries,
  programmed devices, the section 13/14 coverage table), FIDELITY_AND_LIMITATIONS.md (one label, the
  vocabularies mapped), VALIDATION_PROCEDURES.md, API_AND_MCP.md, the programmable architecture
  doc, help concepts.physical-computing, IMPLEMENTATION_STATUS.md, docs/README.md.
- Limitations: checks at one tone and one grid; the FDTD's own balance and grid study stay with the
  full-wave check; programmed devices are benchmarked through the core function (the service carries
  no materials' workspace); no experimental reference exists for any operation and none is invented.

## Traceability

REQ-CHAT-20261128-168 -> RES-PHC-025, RES-PHC-029, RES-PHC-030, RES-PHC-069, RES-PHC-070, RES-PHC-071 -> WORK-000205 -> evidence (pending)

## Transitions

- 2026-12-04T03:07:38.379443+00:00 created in active by agent-dev-20261203205841-f0e8da
- 2026-12-04T03:25:27.451074+00:00 active -> completed by agent-dev-20261203205841-f0e8da
