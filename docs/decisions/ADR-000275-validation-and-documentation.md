# ADR-000275: Validation by known cases, benchmarks run on demand and recorded with their hardware

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-032 (Prompt 28, Parts XX and XXI)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-090..092.

**Builds on:** every visualization decision of Prompt 28 (ADR-000248 onwards).

## Context

Part XX asks that every visualization method be tested against known cases, that
visualization never alter results, for GUI coverage, and for benchmarks of increasing size
with the hardware documented - without claiming performance that was not measured. Part
XXI asks for the documentation and for screenshots generated from the application.

## Decision

1. **Known cases, mapped:** `docs/visualization/VALIDATION.md` maps each listed item to the
   test cases (closed forms, exact geometric cases, the solvers' own values, pixel checks on
   the real OpenGL pipeline); gaps are filled with new cases, not with prose.
2. **Benchmarks run on demand:** `VisualizationBenchmark.DatasetsOfIncreasingSize` is part of
   the GUI test binary but runs only with `RESONANT_VIS_BENCHMARK=1` (it is skipped in the t2
   tier, whose load it would distort); its JSON report is recorded in
   `docs/visualization/PERFORMANCE.md` with the renderer string and dataset dimensions. The
   numbers are never asserted against thresholds.
3. **Screenshots by the application:** the help's screenshot manifest captures the dock and
   the techniques through Demo Studio steps (the `layers` action), never drawn.

## Consequences

- Benchmarks on a virtual display measure the software renderer; that is stated with them.
