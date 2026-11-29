# WORK-000052: Bloch-Floquet analysis of periodic fluids and band gaps

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-iv-dispersion-and-band-st-req-chat-20261128-078.md
**Requirements:** RES-META-019, RES-META-020
**Decision:** ADR-000241
**Evidence:** VER-000051
**Test-Run:** 20261129T023539-549172
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part IV sections 4.1 (Bloch-Floquet formulation), 4.3 (band gaps) and 4.6 (numerical validation), steps 4 to 6 of its implementation order. Dispersion curves as an analysis, band display data and mode analysis (4.2, 4.4, 4.5) are REQ-CHAT-20261128-079.

## Implementation

- `src/core/metastructure/Dispersion.{h,cpp}` (new): reciprocal paths (the high-symmetry path of each lattice kind, custom paths, JSON), band structures as data with method, fidelity and convergence, band gaps of the whole path and directional gaps with edges, widths and where they lie, whether a path bounds the irreducible zone, a zone grid.
- `src/core/acoustics/BlochAcoustics.{h,cpp}` (new): the plane-wave expansion of `div((1/rho) grad p) + (w^2/K) p = 0` for any lattice (Hermitian generalized eigenproblem; Galerkin in 2D / 3D, inverse rule in 1D; Fourier coefficients by sampling the cell), bands along a path, modes, long-wave speed, convergence against a coarser truncation; refusals for rigid regions, lumped resonators and non-continuous interfaces.
- `docs/requirements/metamaterials.md` RES-META-019, -020; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Bloch waves of a periodic fluid); status rows.

## Tests

- `tests/core/test_acoustic_bloch.cpp` (new, 7 tests): `Dispersion.HighSymmetryPathsOfTheLatticeKindsAndCustomPaths`, `.GapsOfLumpedLatticesFollowTheirClosedForms` (monatomic and diatomic chains); `AcousticBloch.HomogeneousCellGivesTheEmptyLatticeExactlyAndNoGap`, `.LayeredCellFollowsTheClosedFormDispersionRelation`, `.CylindersInAirConvergeFromAboveAndTheirLongWavesFollowTheMixingRule` (upper-bound convergence, reference frequencies from another program, the quasi-static mixing rule, anisotropy of a rectangular lattice), `.CompleteAndDirectionalGapsAreToldApartAndHoldOverTheWholeZone`, `.WhatTheModelDoesNotHoldIsRefusedOrSaid`.

## Regression impact and documentation

- New files only. The choice of the plane-wave expansion over Bloch-periodic FDTD faces is ADR-000241; the convergence behaviour (1/N for discontinuous properties in 2D, slow for light inclusions) was measured in prototypes and is stated in the code, the document and the result.
- Limits stated: fluids only, lossless, non-dispersive; 3D runs the same formulation but is validated on the empty lattice only.

## Traceability

REQ-CHAT-20261128-078 -> RES-META-019, RES-META-020 -> WORK-000052 -> evidence (pending)

## Transitions

- 2026-11-29T06:40:28.114165+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-29T07:51:14.554600+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
