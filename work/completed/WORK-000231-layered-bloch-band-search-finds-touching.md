# WORK-000231: Layered Bloch band search finds touching and degenerate bands

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-04-the-layered-bloch-band-search--req-chat-20261204-006.md
**Requirements:** RES-META-018, RES-META-021
**Evidence:** VER-000233
**Test-Suites:** core

## Scope

Layered Bloch band search finds touching and degenerate bands.

Root cause: the band search of the layered model (`acoustic.bloch.layered-transfer-matrix` in
`coupling/EngineeredStructureAnalyses.cpp`, and `acoustics::layeredStopBands`) took a band edge to be a
sign change of `rhs(f) - cos(q a)` between two frequencies of its scan. Where a gap closes, `rhs` touches
+1 (or -1) and turns back without crossing: a double root with no sign change. For an exact quarter-wave
stack every zone-centre gap closes, so the search found only f = 0 at the zone centre and the analysis
failed with "the layered relation gave fewer than N bands" (confirmed by linking the new analysis test
against the old search). The same criterion also missed a gap narrower than the scan step (both edges
inside one step).

## Implementation

- `src/core/acoustics/LayeredAcoustics.h/.cpp`: `LayeredDispersion`, the relation of a lossless cell on
  [0, fmax]. A scan finds the extrema of rhs; each is refined to rounding by bisection on the closed-form
  derivative of the product of the layers' matrices; [0, fmax] is cut there into pieces on which rhs is
  monotone, so each value of cos(q a) has at most one root per piece. An extremum within the rounding of
  +-1 (1e-12 times the largest (Zi/Zj + Zj/Zi)/2) is a gap that closes: a double root, returned once for
  each of the two bands that meet, and not a stop band. A stop band lies around an extremum beyond +-1 and
  is found however narrow it is. `layeredStopBands` now delegates to it.
- `src/core/coupling/EngineeredStructureAnalyses.cpp`: the layered band search uses `LayeredDispersion`
  (one scan for the whole path instead of a scan per wavevector); the convergence basis says where bands meet.
- Requirements: RES-META-018 and RES-META-021 extended (`docs/requirements/metamaterials.md`, row in
  `requirements.txt`). No ADR: no architectural change.
- Documentation: `IMPLEMENTATION_STATUS.md` (the stated limitation removed from the starter-structure row;
  the new resolution limits stated on the layered-fluids row), `docs/physics/ENGINEERED_WAVE_STRUCTURE_VALIDATION.md`
  (a validation row with the closed forms).

## Tests

- `LayeredAcoustics.TheBandSearchFindsBandsThatMeetWhereAGapClosesAndGapsNarrowerThanItsScan`
  (`tests/core/test_structure_acoustics.cpp`): an exact quarter-wave stack against its closed-form bands at
  six values of cos(q a), the pairs that meet at 2, 4 and 6 f0, the four zone-edge stop bands in closed form
  and no stop band where a gap closes; a stack whose zone-edge gap closes (half and whole wavelengths, at
  5000 Hz) and whose zone-centre gap closes at 10000 Hz; a zone-centre gap of 2 Hz between scan
  frequencies 7.5 Hz apart, against Rytov's relation bisected in the test.
- `PeriodicBandsAnalysis.AnExactQuarterWaveCellHasItsClosedFormBandsAndTheyMeetWhereItsGapsClose`
  (`tests/core/test_periodic_bands_analysis.cpp`): the analysis on an exact quarter-wave cell: all six bands
  at 17 points of the path against the closed form (1e-9), equal frequencies of the bands that meet at the
  zone centre, three gaps with the closed-form edges, and the plane-wave expansion as a second model.
- Existing band-structure tests re-run: `LayeredAcoustics.*`, `AcousticBloch.*`, `PeriodicBandsAnalysis.*`,
  `BlochModes.*`, `Dispersion.*`, `WaveStructureLibrary.*` (23 PASS), and the core suite in t2.
- t2: PASS (core 1861 cases, GUI 265, demos 37, audits, layering).

- t2 on the tree merged with master (with the fix of REQ-CRASH-20261204-001): PASS (core 1886, GUI 266,
  demos 39). The earlier merged-tree run 20261204T075745-1959621 failed only on that intermittent crash
  in FpcmLaboratory (another request's code, since fixed) and a load timeout that passed alone.

**Test-Run:** 20261204T070241-1666579, 20261204T101126-2628506

## Regression impact and documentation

- Affects the layered model of `acoustic.periodic-bands` and `layeredStopBands` (used by tests only). The
  stop bands of the existing two-layer cells are unchanged (their tests pass with the same tolerances).
- The other gap searches (`mechanics::analyticalStopBands`, `electromagnetics::bandGaps`) look for stop
  bands, where a closed gap is correctly none; the plane-wave expansion is an eigenvalue method and finds
  degenerate bands by construction. They are unchanged.
- Stated limitations: the relation is taken without loss; a gap narrower than about one part in a million
  of its frequency is reported closed; two extrema closer than two scan steps are not resolved.

## Traceability

REQ-CHAT-20261204-006 -> RES-META-018, RES-META-021 -> WORK-000231 -> evidence (pending)

## Transitions

- 2026-12-04T11:37:51.832821+00:00 created in active by agent-dev-20261204063400-32c6a6
- 2026-12-04T12:22:21.764797+00:00 active -> completed by agent-dev-20261204063400-32c6a6
