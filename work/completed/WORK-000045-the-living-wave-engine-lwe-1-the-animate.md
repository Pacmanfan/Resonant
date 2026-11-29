# WORK-000045: The Living Wave Engine: LWE-1, the animated wave experiment and Demo V

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-39-the-living-wave-engi-req-chat-20261128-182.md
**Requirements:** RES-LWE-001, RES-LWE-002, RES-LWE-003, RES-LWE-004, RES-LWE-005, RES-LWE-006, RES-LWE-007, RES-LWE-008, RES-LWE-009, RES-LWE-010, RES-LWE-011, RES-LWE-012, RES-LWE-013, RES-FULLWAVE-019
**Decision:** ADR-000245
**Evidence:** VER-000057
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T042651-1414021, 20261129T051435-1801295

## Scope

Prompt 39: the flagship animated demonstration "The Living Wave Engine". The
audit of what exists; the LWE-1 reference study; the solver's recording for
display and measurement; the measurements and the comparison; the animated
volume display with the material; playback, camera moves, overlay and stale
marking; Demo V with its launch entry; the solver's three-dimensional
reference; documentation.

Chosen from the audit (`docs/demos/LIVING_WAVE_ENGINE.md`): acoustic,
three-dimensional, transient, a graded lens of ten concentric layers against
a uniform sphere of the same mass, both solved by the existing FDTD solver on
one grid. No elastic solver exists, so none was imitated.

## Implementation

- `src/core/fdtd/FdtdRun.{h,cpp}`, `FdtdSetup.{h,cpp}`: snapshot stride,
  per-cell field statistics (CPU in the solver's threads, CUDA through one
  transfer per step), a fixed cell size; the three settings are written to a
  project only when used, so existing projects are unchanged.
- `src/core/fdtd/TransientMetrics.{h,cpp}` (new): the measurements of a
  transient run and the comparison.
- `src/core/fdtd/WaveExperiment.{h,cpp}` (new): the experiment as project
  data, configurations, shared numerical conditions, frequency scale, backend
  request, synchronous runs.
- `src/render/VolumeLayer.{h,cpp}`, `CameraPath.{h,cpp}` (new),
  `Renderer.{h,cpp}`: two volume layers and overlay lines appended after the
  existing layers; the frame sets its own GL state.
- `src/app/WaveAnimationController.{h,cpp}`, `WaveAnimationPanel.{h,cpp}`,
  `forms/WaveAnimationPanel.ui` (new); `ViewportWidget.{h,cpp}` (scene
  visibility, presentation lines, painted overlay, frame timing, projection);
  `MainWindow.{h,cpp}` (the dock, the Tools entry, `startLivingWaveEngine`);
  `DemoController.{h,cpp}` and `src/core/demo/Demo.cpp` (the `animate`
  action, in separate blocks agreed with their owner); `src/main/main.cpp`
  (`--living-wave-engine`).
- `examples/living_wave_engine/lwe-1.resonant`; `demos/profiles`,
  `sequences`, `presenter_notes` for `demo-v-living-wave-engine`;
  `demos/manifest.json`.

## Tests

- `tests/core/test_living_wave_engine.cpp` (7 cases): the recording, the
  settings, the measurements on analytic fields, the 3D reference against the
  exact layered-sphere series, the study's definition, comparable and
  reproducible runs, the physical baselines.
- `tests/app/test_living_wave_engine_ui.cpp` (7 cases): camera paths, the
  launch entry, calculation and display and playback and comparison, segment
  determinism, stale results, the demonstration from the interface, stopping.
- The suites run the experiment at a fifth of its frequency; the
  full-resolution run is recorded as evidence.

## Regression impact and documentation

- Existing render layers, their order and interfaces are unchanged; the
  renderer now resets scissor, stencil, blend, colour mask and depth mask at
  the start of every frame.
- FDTD defaults are unchanged; a project not using the new settings is
  written as before (the eight advanced-acoustics examples are untouched).
- Demo Studio gains one action; every existing demonstration is unaffected.
- Documentation: `docs/requirements/living_wave_engine.md`,
  `full_wave_acoustics.md` (RES-FULLWAVE-019), ADR-000245,
  `docs/demos/LIVING_WAVE_ENGINE.md`, `DEMO_CATALOG.md`,
  `DEMO_SEQUENCE_FORMAT.md`, `VIDEO_PRODUCTION_GUIDE.md`,
  `docs/verification/REFERENCE_RESULTS.md`, `IMPLEMENTATION_STATUS.md`,
  `DECISIONS.md`, `docs/README.md`, `examples/README.md`, the help page
  `help/src/acoustics/living-wave-engine.md`.

## Limitations left open

Stated in `docs/demos/LIVING_WAVE_ENGINE.md`: idealized effective fluids, no
elastic waves or losses, a staircase sphere, the reference at a smaller size
than the demonstration, no separated reflected and transmitted energy, the
volume blended over the frame, video assembled outside the application, the
statistics transferred from the device every step on CUDA.

## Traceability

REQ-CHAT-20261128-182 -> RES-LWE-001, RES-LWE-002, RES-LWE-003, RES-LWE-004, RES-LWE-005, RES-LWE-006, RES-LWE-007, RES-LWE-008, RES-LWE-009, RES-LWE-010, RES-LWE-011, RES-LWE-012, RES-LWE-013, RES-FULLWAVE-019 -> WORK-000045 -> evidence (pending)

## Transitions

- 2026-11-29T05:06:32.373961+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-29T09:37:48.628066+00:00 active -> completed by agent-dev-20261128230417-d19bcd
