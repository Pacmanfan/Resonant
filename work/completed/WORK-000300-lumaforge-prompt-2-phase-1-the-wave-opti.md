# WORK-000300: LumaForge Prompt 2 phase 1: the wave optics foundation and the Demo Studio

**Test-Run:** 20261206T225721-243559

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-phase-1-wav-req-chat-20261206-022.md
**Requirements:** RES-WOPT-001, RES-WOPT-002, RES-WOPT-003, RES-WOPT-004, RES-WOPT-005, RES-WOPT-007, RES-WOPT-008, RES-WOPT-009, RES-WOPT-014, RES-LUMA-025, RES-LUMA-034, RES-LUMA-037, RES-LUMA-038
**Decision:** ADR-000338
**Evidence:** VER-000305
**Test-Suites:** core, lumaforge, layering

## Scope

LumaForge Prompt 2 phase 1 (the prompt's Phase 1, sections 6, 7.2, 18 and 29.1-29.3): the wave
optics foundation in the shared optical engine (wave fields, the Fourier transform, Fresnel and
angular spectrum propagation, gratings, zone plates, numerical validation) and the working
demonstrations A (Rainbow Signature), B (Light Splitter) and C (Flat Lens).

Decisions (within ADR-000338; no new ADR):
- The wave optics is new, separately named files of `src/core/optics`; no existing engine file
  is changed (they belong to the engine's owner). LumaForge consumes it through
  `model/DemoStudio` and `model/WaveOperations` and computes no propagation of its own.
- The Fourier transform is the core's own (`src/core/dsp/FourierTransform`): any length, the
  2D transform deterministic whatever the number of threads; no new dependency.
- Every propagation checks its own result (input sampling, band limit, wrap-around, kernel,
  paraxial, far field, memory) and is refused with the reason, or marked unreliable when the
  caller accepts it; the demonstrations choose their grids so that none is refused.
- The axial scan and the cross-section sum the angular spectrum plane by plane with a phasor
  recursion; they are tested equal to full propagation at every plane (10^-9 of the peak).
- Demonstrations are data (`examples/lumaforge-demos/<id>/demo.json`: objective, explanation,
  parameters, acceptance criteria in RESONANT's `VerificationCriterion` form, limitations); the
  calculation is `runDemo`, the same for the window, `--run-demo` and `demos.run`. D-I are
  listed with the phase that delivers them and are not computed.
- The Demo Studio is LumaForge's own window (the prompt's phase reorganization in
  LUMAFORGE_OPTICAL_ENGINEERING.md section 9): the project schema 2 and the creation choices
  arrive in phase 2 with the diffractive designs.
- The scalar wave model stays unavailable in the project's light models: it is not used for a
  freeform design's picture yet; the capability matrix states diffraction and interference as
  modelled for diffractive elements. Honest wording over a "(used)" that would mislead.

## Implementation

- Engine (new files): `src/core/dsp/FourierTransform.{h,cpp}`; `src/core/optics/WaveField`,
  `WavePropagation`, `WaveSources`, `GratingOptics`, `ZonePlate` (`.h`, `.cpp`).
- LumaForge model: `DemoStudio.{h,cpp}` (catalogue, parameters validated against their ranges
  and choices, the three calculations with their views, measurements, criteria, model statements,
  limitations, feasibility notes and manufacturing status, the run writer: manifest.json,
  views.json, PNGs), `WaveOperations.{h,cpp}` (the six operations), `LumaForgeService`
  (`setDemosRoot`/`demosRoot`, derived beside the example library; the operations listed and
  dispatched; `wave.propagate`, `diffractive.zonePlate`, `demos.run` need execute access),
  `PropagationModels.cpp`, `CapabilityMatrix.cpp` (the statement and the matrix).
- LumaForge application: `DemoViewWidget` (intensity, phase, map, colour, plot and bar views with
  axes, colour bars, linear, log and phase scales, method and scale in the tooltip),
  `DemoStudioWindow` and `forms/DemoStudioWindow.ui` (gallery, objective, collapsible
  explanation, parameters with an Advanced section, run in a background job, verdict, views,
  criteria, measurements, details, export); `LumaPaths::demosDirectory`; `LumaMainWindow`
  (Help > Demo Studio, `showDemoStudio`), `HomeScreen` (Explore the Demo Studio);
  `forms/LumaMainWindow.ui` (the Ctrl+E and Ctrl+3 clashes resolved: Ctrl+Shift+E, Ctrl+Shift+D);
  `DocumentationWindow.cpp` (the new guide page in order); two -Wshadow warnings removed
  (`DesignWorkspace.cpp`, `StagePages.cpp`).
- `src/lumaforge/main/main.cpp`: `--run-demo <id|letter|all> [--demo-output] [--demo-parameters]`
  (headless; exit 0, 1 or 2), the smoke test reports the demonstrations' folder, `--serve` gives
  the service the folder.
- Demonstrations: `examples/lumaforge-demos/catalog.json` and nine `demo.json`; installed as
  `share/lumaforge/demos` (`src/lumaforge/CMakeLists.txt`); `tools/release/package.py`
  requires it in the bundle.
- Documentation: `docs/optics/WAVE_OPTICS.md` (new), `docs/lumaforge/DEMO_STUDIO.md` (new),
  `docs/lumaforge/README.md`, `CAPABILITIES.md`, `SCIENCE.md`, `ADVANCED.md`, `API.md`,
  `GETTING_STARTED.md`, `GUIDED_WORKFLOW.md`; `docs/requirements/lumaforge.md` (RES-LUMA-034
  delivered in part), `docs/requirements/wave_optics.md` (delivered), `requirements.txt`;
  `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (9.1 as delivered); `docs/README.md`;
  `IMPLEMENTATION_STATUS.md`.

## Tests

- `tests/core/test_fourier_transform.cpp` (FourierTransform: every length 1..130 and selected
  lengths to 1024 against the direct DFT, round trips, 2D, thread-count independence),
  `test_wave_propagation.cpp` (WavePropagation: Gaussian beam radius, Gouy phase and power,
  Fresnel against angular spectrum, a placed waist, the Airy pattern, Fresnel integrals of a
  slit, the far field, refusals, scans equal to propagation), `test_wave_gratings.cpp`
  (WaveGratings: the grating equation, the efficiencies of every profile against their formulas
  and the FFT of the profile, relief depth, crossed gratings, validity, a lit grating through a
  lens), `test_wave_zone_plates.cpp` (WaveZonePlates), `test_wave_sources.cpp` (WaveSources):
  core/unit, no manifest change.
- `tests/lumaforge/test_lumaforge_demos.cpp` (LumaDemoStudio, LumaWaveService; new manifest
  group lumaforge/demos, t1): the catalogue, A's orders, B's two, three and four beams against
  the light in the beams 8/π², 3/(1 + π²/4) and 64/π⁴, C binary and kinoform with the third-order focus only for the
  binary plate, refusals, the written run; the operations, their access, a propagation, an
  undersampled refusal, grating efficiencies, zone plate radii and simulation, demos through
  the service.
- `tests/lumaforge/test_lumaforge_demos_gui.cpp` (LumaForgeDemoStudioGui, gui group): the
  gallery, A run from the window with its views, criteria and export, B with four beams, E not
  runnable, C run, the home screen and the Help menu opening the window.
- `tests/lumaforge/test_lumaforge_launch.cpp`: `TheDemoStudioRunsWithoutAWindow`.
- `tests/lumaforge/test_lumaforge_model.cpp`: the capability matrix's diffraction and
  interference rows.
- `scripts/test_manifest.json`: the demos group, the GUI cases, `examples/lumaforge-demos/**`
  as an input.

Test run: `python3 scripts/run_tests.py --tier t2 --request <request> --jobs 6 --build`, run
20261206T225721-243559: PASS (FLAKY cases listed), 24 jobs, wall 1465 s under a load of 55 to 60
(other agents' work). The FLAKY cases are core/unit's
`OpticsSpectral.LateralColourFollowsTheAbbeNumberAndItsPrediction` and
`StructureEnergy.IncidentEnergyIsReflectedTransmittedAbs...`: both outside this change (neither
touches the new files), each passed when re-run alone. Every new group and case passed:
lumaforge/demos 10/10, lumaforge/gui 35/35, lumaforge/model 74/74, lumaforge/examples 8/8,
app/gui 321, app/gui-demos 46, layering/rules.

## Regression impact and documentation

- The service lists six more operations (the automation transport routes them by access with no
  contract change). The home screen gains a button; two shortcuts change (documented).
- No existing engine file changes; the new core files add to the core library and core/unit.
- Documentation as listed above. `docs/optics/OPTICAL_ENGINE.md` (the engine's guide) links
  `WAVE_OPTICS.md` in its status and limitations: its owner (MSG-5fadac4e9b) asked for the line
  to be added under this request, so the link and its target are committed together.

## Traceability

REQ-CHAT-20261206-022 -> RES-WOPT-001, RES-WOPT-002, RES-WOPT-003, RES-WOPT-004, RES-WOPT-005, RES-WOPT-007, RES-WOPT-008, RES-WOPT-009, RES-WOPT-014, RES-LUMA-025, RES-LUMA-034, RES-LUMA-037, RES-LUMA-038 -> WORK-000300 -> evidence (pending)

## Transitions

- 2026-12-07T03:50:41.525331+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T04:23:38.018366+00:00 active -> completed by agent-dev-20261206131719-ff86ad
