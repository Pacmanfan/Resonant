# WORK-000139: Analytical views: phase portraits, spectrograms, scalograms and the MAC, drawn with their axes

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-x-advanced-analytical-vis-req-chat-20261128-022.md
**Requirements:** RES-VIS-052, RES-VIS-053, RES-VIS-054, RES-VIS-055, RES-VIS-056
**Decision:** ADR-000265
**Evidence:** VER-000129
**Test-Suites:** core, app
**Test-Run:** 20261130T025748-808425 20261130T024514-641544

## Scope

Prompt 28, Part X, sections 10.1-10.4 (step 11 of 21): phase-space trajectories,
phase portraits, Poincare sections, limit cycles, rest points (as estimates), spectrograms,
wavelet scalograms and modal comparison (MAC), drawn in the application with their axes
and units.

## Implementation

- `src/core/visualization/Analytical`: `phasePortrait`, `poincareSection`,
  `restPointEstimates`, `spectrogram` (the dsp module's window, frame and overlap),
  `scalogram` (Morlet, cone of influence masked), `modalAssurance`,
  `modalAssuranceDataset`.
- `src/app/FieldImageWidget`: a real scalar on a planar grid as an image (each pixel read by
  the data's interpolation), with the axes its frame names and their extents.

## Tests

- `tests/core/test_visualization_analytical.cpp` (4): a harmonic oscillator's portrait is a
  circle that returns every period; a spectrogram has the sinusoid's amplitude in its bin;
  a scalogram finds the cosine's amplitude at its scale and masks the edges; the MAC of
  orthogonal modes is the identity, invariant to scale and phase, and as a dataset.
- `tests/app/test_analytical_render.cpp` (2): the spectrogram's brightest row is the
  sinusoid's frequency and its axes are named; the MAC matrix and a phase portrait are drawn
  with their axes.

## Regression impact and documentation

- New files only (core, app, tests).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-052..056), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-022 -> RES-VIS-052, RES-VIS-053, RES-VIS-054, RES-VIS-055, RES-VIS-056 -> WORK-000139 -> evidence (pending)

## Transitions

- 2026-11-30T07:57:46.126469+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T07:58:00.799103+00:00 active -> completed by agent-dev-20261129101237-91b41e
