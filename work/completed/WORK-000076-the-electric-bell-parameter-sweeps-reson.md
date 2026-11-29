# WORK-000076: The Electric Bell: parameter sweeps, resonance exploration and design revisions

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vi-parameter-exploration--req-chat-20261128-066.md
**Requirements:** RES-BELL-020, RES-BELL-021, RES-BELL-022
**Evidence:** VER-000071
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T123438-901831

## Scope

Prompt 30 (the Electric Bell), step 10 of 17: Part VI.1 (parameter sweeps),
VI.2 (resonance exploration) and VI.4 (design comparison). Optimization
(VI.3) is REQ-CHAT-20261128-067.

## Implementation

- **`src/core/coupling/ElectricBellStudies.{h,cpp}`** (new).
  - `bellMetrics`: a design's figures of merit at one drive frequency.
  - `bellFrequencyResponse`, `bellResonanceExploration`: curves, the
    displacement and power resonances, half-power bandwidth and Q; open,
    shorted and loaded.
  - `bellSweep`, `bellMaterialSweep`: any parameter by path, the drive
    frequency, or the material, at a fixed or re-tuned drive; refused values
    become invalid points with their reason; the most powerful and the most
    efficient point are marked separately.
  - `BellRevision`, `makeRevision`, `compareRevisions`: a design with its
    solver settings, results, parent and provenance; the comparison lists
    parameters, settings and every result.
- **`src/core/coupling/ElectricBellWorkspace.{h,cpp}`:** the project also
  keeps revisions; a kept revision is never overwritten and its results are
  recomputed when read.

## Tests

- `tests/core/test_bell_studies.cpp` (new), six cases: the metrics; the
  frequency response (bandwidth 2 zeta f, Q, phase) and the exploration; a
  load sweep with different optima for power and efficiency and the limit
  |F|^2 / 8c; sweeps of geometry, damping, frequency and material with
  refused points; revisions and their comparison; the project's workspace
  through save and load.
- The t2 run is linked below.

## Regression impact and documentation

- New files; the workspace's stored form gains the revisions and still
  reads a project without them.
- `docs/physics/ELECTRIC_BELL.md` ("Parameter exploration"),
  `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- Studies use the reduced-order or modal solution; a rectifier has no
  harmonic figures of merit and is refused.
- Sweeps are one-dimensional; a map over two parameters is two nested
  sweeps by the caller.

## Traceability

REQ-CHAT-20261128-066 -> RES-BELL-020, RES-BELL-021, RES-BELL-022 -> WORK-000076 -> evidence (pending)

## Transitions

- 2026-11-29T17:17:58.727057+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T17:45:54.560769+00:00 active -> completed by agent-dev-20261128212938-380e63
