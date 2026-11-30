# WORK-000097: Focusing, redirection and guiding: design relations, the computed field, directions and guided modes

**Test-Run:** 20261129T211440-1295334
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-5-2-focusing-implement-physica-req-chat-20261128-082.md
**Requirements:** RES-META-024
**Decision:** ADR-000241
**Evidence:** VER-000094
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part V sections 5.2, 5.4 and 5.5. Focusing (5.2): graded-index and phase-gradient structures, with the source, target, operating frequency, target region, focus size and working distance stated by the engineer and the resulting field computed; geometric focusing is that of the wave-manipulator models; resonant focusing is stated as not offered. Redirection (5.4): incident, reflected and transmitted directions, angular distribution and local energy flow measured on the computed field, and the wavefront direction told apart from the energy-flow direction where the medium makes them differ (Bloch waves of anisotropic crystals). Waveguiding (5.5): guided modes along line defects with their dispersion and the coupling of adjacent guides; leakage and propagation loss are stated as not modelled.

## Implementation

- `src/core/acoustics/GradedIndexDesign.{h,cpp}` (new): the index of long waves across rigid rods on a square lattice (Rayleigh's closed form), a hyperbolic-secant graded-index rod lens with its paraxial back focal distance, a flat phase-gradient lens (refused with the numbers when the rods cannot provide the index range), each as an assembly with a table grading.
- `src/core/fdtd/FocusExperiment.{h,cpp}` (new): `focusingResponse`: the steady field at the operating frequency in the full-wave solver, with and without the structure, the energy-density maps and focusing measures of both, the gain, a steadiness measure; `focusingSweep` over frequencies with the operating range.
- `src/core/acoustics/FocusMetrics.{h,cpp}` (new): energy density and intensity of a harmonic field, measuring regions, the focusing measures and the operating range (their definitions and the analysis that exposes them are REQ-CHAT-20261128-084; they are needed here by the experiment and arrive with their tests).
- `src/core/fdtd/FocusExperiment.{h,cpp}` also: `incidenceAngle` (the line's sources delayed by (y - y0) sin(angle) / c) and `redirection` (incident, reflected and transmitted angular spectra and directions from the two runs).
- `src/core/acoustics/WaveDirections.{h,cpp}` (new): `angularSpectrum` (plane-wave decomposition of a field along a line: power per radian, dominant direction from the peak of |A(k_t)|^2, mean, spread, evanescent share, resolution), `energyFlow` (mean intensity, direction and coherence over a region), `blochDirection` (wavevector, phase speed, group velocity and energy-flow direction of a Bloch wave of given wavefront direction, with the energy velocity of the mode's field).
- `src/core/acoustics/Waveguides.{h,cpp}` (new): `lineDefectSupercell`, `guidedModes` (the host's complete gap narrowed by the crystal's own supercell, guided bands with dispersion, group velocity, channel share, cladding decay, parity and the splitting that is the coupling of adjacent guides, the truncation's convergence).
- `src/core/acoustics/BlochAcoustics.{h,cpp}`: `BlochOptions::harmonicsAlong`, a truncation per translation (a supercell needs more harmonics across it); the default sampling keeps 8 samples per harmonic of the longest truncation; existing results unchanged.
- `docs/requirements/metamaterials.md` RES-META-024 (focusing, redirection, guiding); `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Focusing; Where waves go; Guided waves); status rows, with leakage, propagation loss and bent guides as Missing and the oblique-incidence row of RES-META-023 updated.

## Tests

- `tests/core/test_structure_focusing.cpp` (new, 3 tests): `GradedIndexDesign.RelationsAgreeWithTheBlochAnalysisAndTheirDefinitions` (Rayleigh's form against the plane-wave Bloch analysis within 1 % up to nearly touching rods), `StructureFocusing.AGradedRodLensConcentratesAPlaneWaveWhereTheFieldSaysNotWhereTheRaysSay` (focus on the axis, short of the ray focus, about a wavelength across; gain above 2 at the computed focus; an empty structure gives gain 1), `.FrequencySensitivityAndRefusals`.
- `tests/core/test_focus_metrics.cpp` (new, 3 tests): plane and standing waves' energy density and intensity, a Gaussian spot's peak, position, widths, integral and mean in closed form, regions and the operating range of a Lorentzian.
- `tests/core/test_wave_directions.cpp` (new, 5 tests): `WaveDirections.TheAngularSpectrumOfAPlaneWaveGivesItsDirectionAndItsPower` (direction within 0.05 degrees, power within 1 % of |P|^2 L cos(theta) / (2 rho c), two waves' powers apart), `.AnEvanescentFieldCarriesNoPowerAwayAndBadLinesAreRefused`, `.TheEnergyOfALineSourceFlowsRadiallyAndHasNoNetFlowAroundIt` (the exact intensity 1 / (pi w rho r) of H0), `.InAUniformFluidWavefrontsAndEnergyTravelTogether`, `.InAnAnisotropicCrystalTheEnergyLeavesTheWavefrontNormal` (against the crystal's long-wave ellipse, the difference falling as f^2; group and energy velocity within 0.5 %).
- `tests/core/test_wave_redirection.cpp` (new, 3 tests): `WaveRedirection.ARigidWallReflectsAnObliqueWaveAtTheMirrorAngle` (law of reflection within 0.3 degrees, measured 0.08), `.AFasterSlabBendsTheWaveBySnellsLawAndPassesItOnInItsFirstDirection`, `.WhatCannotBeMeasuredIsRefused`.
- `tests/core/test_waveguides.cpp` (new, 2 tests): `Waveguides.ALineDefectGuidesInsideTheGapAndAdjacentGuidesCoupleLessThroughMoreCladding` (guided band inside the gap, concentrated in the channel, decaying into the cladding, converged to 2e-4; coupling falling by a constant factor of about 4.5 for every two rows), `.WhatDoesNotGuideOrCannotBeModelledIsRefused`.
- Existing `AcousticBloch.*`, `Dispersion.*`, `PeriodicBandsAnalysis.*` and `StructurePropagation.*` pass unchanged with the per-translation truncation.

## Regression impact and documentation

- New files, and an additive option of `BlochOptions` (appended member; every user of BlochAcoustics.h recompiles).
- A design study during the work (recorded in the test's comment): rods larger than about 0.35 a reflect more than they delay, and the focus weakens; the mixing rule sqrt(1 + f) is 6 % low at f = 0.64, so Rayleigh's form is used.
- Limits stated: 2D; square lattices of rods; the ray relations are estimates.
- A full-wave check of the guided band (transmission of a slab of supercells) was tried and not kept: every frequency of the gap lies above the duct's cross-mode cut-off, and the staircased crystal tunnels near the gap's edge; the guided-mode tests rest on convergence, confinement and the exponential coupling law instead.

## Traceability

REQ-CHAT-20261128-082 -> RES-META-024 -> WORK-000097 -> evidence (pending)

## Transitions

- 2026-11-30T00:42:09.157208+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-30T02:37:51.678826+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
