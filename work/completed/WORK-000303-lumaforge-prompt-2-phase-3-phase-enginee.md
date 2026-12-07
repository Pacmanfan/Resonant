# WORK-000303: LumaForge Prompt 2 phase 3: phase engineering and beam shaping

**Test-Run:** 20261207T011725-1301561

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-phase-3-pha-req-chat-20261206-024.md
**Requirements:** RES-WOPT-009, RES-WOPT-011, RES-LUMA-034, RES-LUMA-027, RES-LUMA-037, RES-LUMA-038
**Decision:** ADR-000338
**Evidence:** VER-000309
**Test-Suites:** core, lumaforge, layering

## Scope

LumaForge Prompt 2 phase 3 (the prompt's Phase 3, sections 14, 29.5 and 29.6): vortices and
Laguerre-Gaussian beams, the inverse design of phase-only elements for one condition with an
independent validation, beam shaping, and demonstrations F (Vortex Beam) and H (Sculpted Light).

Decisions (within ADR-000338; no new ADR):
- The wave physics is in new engine files (`src/core/optics/WaveDesign`, `WaveFieldAnalysis`)
  and in this track's own phase 1 and 2 files (`WaveSources`, `WavePropagation`,
  `DiffractiveStructure`). No file of the engine's owner is changed. The analysis file is
  named `WaveFieldAnalysis`, not `WaveAnalysis`: `src/core/visualization/WaveAnalysis.cpp`
  exists, and qmake needs unique object basenames in one library.
- The spiral phase plate is the existing `radial-grating` primitive with l spokes, a blazed
  profile and a 2π depth (a negative l now allowed), not a new primitive.
- The inverse-design algorithms sit behind `WaveDesignAlgorithm`: Gerchberg-Saxton with
  mixed-region freedom, the adjoint-gradient L-BFGS with the analytic gradient, and `auto` (both
  in turn). Every reported metric comes from `validatePhase`/`validateTransmitted`: each cell a
  flat pixel of 3, 5 or 7 samples, the window padded an odd number of times, and the engine's
  own lens or Fresnel transform with its checks. The energy ledger accounts for every watt.
- A binary (2-level) spiral plate is refused: it sends equal light into l and −l and makes no
  single vortex. It was measured as charge 0 for l = −7.
- The vortex's reference profile is the sum over the staircase's charges l(1 + qL), weighted
  sinc²(q + 1/L) (q = −3..3), not the ideal plate's Hankel transform alone. With the ideal
  reference, 4 levels gave a profile error of 0.044 against the criterion's 0.05; with the sum
  it is 0.034. The Hankel transform is Simpson quadrature over 600 intervals.
- The engine's `radialProfile` fills a ring that holds no sample by interpolating the field on
  32 points of its circle. Empty bins read 0 before, and gave a profile error of 0.25.
- The beam shaper's phase is designed when the design is calculated, in the background, not
  when a condition changes. It is kept in the project as a `phase-map` with `designKey`, an
  FNV-1a fingerprint of the problem's JSON. A preview's design is never kept.
- The shaper's cells are flat pixels of 7 × 7 samples (5 × 5 above 160 cells). Feasibility tries
  7, 5 then 3 when the engine's sampling check refuses one: the share of light near the Nyquist
  angle does not fall steadily with the samples. Measured on the default ring: 0.22 %, 0.12 %,
  0.79 % and 0.56 % for 3, 5, 7 and 9 samples.
- An as-made relief whose steps reach the grid's limit is marked approximate (the engine's
  `acceptUnreliable`), and the feasibility states it, instead of refusing the propagation. The
  UV-laser template's as-made ring was refused before.
- A new shape in the workspace starts at a size the focal plane holds (`fittedBeamShape`:
  fractions of the window samples · λf/D).

## Implementation

- `src/core/optics/WaveSources.{h,cpp}`: `LaguerreGaussBeam`, `laguerreGaussBeam`,
  `laguerrePolynomial`.
- `src/core/optics/WaveFieldAnalysis.{h,cpp}` (new): `sampleField`, `phaseWinding`,
  `radialProfile` (empty rings interpolated), `azimuthalSpectrum` (P_m = Σ 2πrΔr|c_m|²,
  `share(m)`), `irradianceCentroid`.
- `src/core/optics/WaveDesign.{h,cpp}` (new):
  - the problem and geometries, `waveOutputGrid`, `BeamShape` and `beamShapeTarget`;
  - the algorithms, `waveDesignError` with the gradient, `quantizeDesignPhase`, `designPhase`;
  - `validatePhase`, `validateTransmitted` (with `acceptUnreliable`).
- `src/core/optics/WavePropagation.{h,cpp}`: `lensFourierTransform(..., acceptUnreliable)`.
- `src/core/optics/DiffractiveStructure.{h,cpp}`: a negative spoke count is allowed (a spiral
  plate turning the other way).
- `src/lumaforge/model/DiffractiveDesign.{h,cpp}`:
  - the design: the vortex and beam-shape goals; `charge`, `shape`, `algorithm`, `samples`,
    `designKey`; their JSON and validation;
  - the structure: the recommendation of each; `beamShapeKey`, `beamShapeDesigned`,
    `beamShapeProblem`, `designBeamShaper`, `beamShapeWindow`, `fittedBeamShape`;
  - the vortex figure: the focal plane, the winding, the radial profile with the staircase
    reference, purity from the azimuthal spectrum;
  - the shaper figure: the independent validation, metrics, energy, results and views;
  - feasibility of both, with the pixel fallback and the approximate as-made mark.
- `src/lumaforge/model/DemoStudio.{h,cpp}`, `examples/lumaforge-demos/vortex-beam` and
  `sculpted-light`: demonstrations F and H computed, with their criteria, values and
  feasibility; `difference` views written as diverging PNGs.
- `src/lumaforge/model/DiffractiveOperations.cpp`, `LumaForgeService.cpp`:
  `diffractive.algorithms`, `diffractive.design` (designs and keeps the phase in the project).
- `src/lumaforge/model/CapabilityMatrix.cpp`: diffraction and inverse design name the vortex
  plates and beam shapers.
- `src/lumaforge/app/DiffractiveWorkspace.{cpp}`, `forms/DiffractiveWorkspace.ui`:
  - the conditions: the charge for a vortex; the shape, its sizes and the spot count for a
    shaped beam, with the algorithm and the element's cells under the advanced conditions;
  - each goal's own controls and texts, shown even before its conditions are valid;
  - the shaper's designed phase stored after the full calculation, and the result lines in
    the summary.
- `src/lumaforge/app/DemoViewWidget.cpp`: the `difference` kind (blue-white-red, symmetric).

## Tests

- `tests/core/test_wave_vortex.cpp` (new, `WaveVortices`, 5 cases):
  - the Laguerre recurrence;
  - LG beams' power, winding, dark axis, ring radius and spiral spectrum;
  - LG_0^2 propagated one Rayleigh range against the closed form with the Gouy phase;
  - a Gaussian through spiral plates of l = 1, 3, −2 against a Hankel quadrature;
  - an 8-level plate keeping its charge, and a fine staircase's spectrum against sinc²(q + 1/L).
- `tests/core/test_wave_design.cpp` (new, `WaveDesign`, 7 cases):
  - the targets and the output grid;
  - the adjoint gradient against finite differences;
  - each algorithm improving the independently propagated result;
  - every shape made with its energy accounted for;
  - levels and their cost;
  - the Fresnel geometry;
  - the same problem giving the same phase across thread pools.
- `tests/lumaforge/test_lumaforge_diffractive.cpp`: `AVortexPlateMakesALightThatWindsAroundItsAxis`,
  `ABeamShaperIsDesignedValidatedAndKept`; the goals of phase 3 available; the service test
  extended with `diffractive.algorithms` and `diffractive.design`.
- `tests/lumaforge/test_lumaforge_demos.cpp`:
  - `VortexBeamWindsTheChargeItWasGiven`: charges 2, −3 continuous, 1 on 4 levels; 0 refused;
  - `SculptedLightMakesTheRequestedShapes`: ring; top hat on 8 levels; spots by Gerchberg-Saxton;
    an unknown shape and odd cells refused;
  - the catalogue with F and H computed.
- `tests/lumaforge/test_lumaforge_diffractive_gui.cpp`:
  `AVortexAndABeamShaperAreDesignedThroughTheSteps` (each goal's controls, the measured charge,
  the shaper's designed phase kept in the project, the difference view, the feasibility).
- t2 run 20261207T011725-1301561: PASS (28 jobs, no FLAKY; core/unit 2234 cases, app/gui 333,
  app/gui-demos 54, lumaforge model 74, diffractive 13, demos 12, gui 39, examples 8; the
  audits and layering rules).
- The new cases fall in the registered groups (`core/unit`, `LumaDiffractive/*`,
  `LumaDemoStudio/*`, `LumaForgeDiffractiveGui/*`): `scripts/test_manifest.json` is unchanged.

## Regression impact and documentation

- The engine's changes add functions and defaulted parameters. `radialProfile` differs only
  where a ring held no sample before; `lensFourierTransform` and `validateTransmitted` keep
  refusing by default. The radial grating accepts a negative count that it refused before.
- Documentation:
  - `docs/optics/WAVE_OPTICS.md`: sources, the spiral plate, "Vortices", "Inverse design",
    validation and limitations;
  - LumaForge's guide: `docs/lumaforge/DEMO_STUDIO.md` (F, H), `DIFFRACTIVE_DESIGNER.md`,
    `API.md`, `PROJECT_FORMAT.md`, `CAPABILITIES.md`, `README.md`;
  - the requirements: `docs/requirements/wave_optics.md`, `lumaforge.md` (delivered notes);
  - `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (§4.5, §8, §9.1);
  - `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CHAT-20261206-024 -> RES-WOPT-009, RES-WOPT-011, RES-LUMA-034, RES-LUMA-027, RES-LUMA-037, RES-LUMA-038 -> WORK-000303 -> evidence (pending)

## Transitions

- 2026-12-07T05:32:02.080834+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T06:35:55.131411+00:00 active -> completed by agent-dev-20261206131719-ff86ad
