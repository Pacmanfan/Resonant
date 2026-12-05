# Demo Studio evolution: audit and gap report (Prompt 29, step 1)

**Request:** REQ-CHAT-20261128-033 (Prompt 29, Demo Studio evolution, cinematic
presentation and scientific video production). **Requirement:** RES-DEMO-021.
**Decision:** ADR-000296. **Status:** current, audited on 2026-12-01 from the
sources and tests at master 76deeb6 (the visualization layer stack, presets and
GPU budgets included).

This is the gap report the milestone asks for before any change: what already
works, what needs modification, what can be reused, what is missing, which
visualization capabilities are available, and which demonstration concepts
depend on physics that does not exist yet. Steps 8-11 of the milestone (native
recording, the frame clock, video export, audio and narration;
REQ-CHAT-20261128-040..043) and step 16 (Demonstration I, the Electric Bell;
REQ-CHAT-20261128-048) were delivered before this audit and are described as
they are now.

## 1. What already works

| Area | Where | What it does | Tests |
|---|---|---|---|
| Formats | `src/core/demo/Demo` | profile (id, name, description, audience, domain, status, project, workspace, requirements, data, sequence, expected results, completion, limitations, the seven-question story), sequence of steps, run manifest, tours; validated on load; a broken file is reported | `tests/core/test_demo.cpp` |
| Step actions | `stepActions()`, `DemoController::runStep` | open-project, workspace, select, camera, visualization, show, help, capture, pause, python, workflow, promote, expect, presenter, project-action, experiment-data, export, animate, bell; `run` with what = acoustics.field, acoustics.focus, full-wave, mechanics.{modal, harmonic, transient, static}, em.{analyse, pattern, array}, optimization, experiment, computing.request, adaptive.study | `tests/app/test_demo_studio.cpp` |
| Execution | `DemoController` | interactive (step by step), presenter mode (`PresenterOverlay`, `--presenter`), unattended (`--run-demo`, `--run-tour`), recording (frames, video), tours, Back and replay; pacing none, wait-for-next or follow-narration | `test_demo_studio`, `test_demo_walkthrough` |
| Waiting | `DemoController` | event-based: jobs, the controller's completion signal, the workflow job, the Python worker, the presenter, the narration, the encoder, an animation; never a sleep | `test_demo_studio` |
| Start, stop, restart, pause | `DemoController` | validation and a timestamped run folder; Stop cancels jobs, interrupts Python, cancels animations, kills the encoder; Restart reruns; Pause after the running step | `test_demo_studio` |
| Time limits | `DemoStep::timeoutSeconds` | bounds failure of waiting steps; expiry cancels and fails the step | `test_demo_studio` |
| Failure handling | `FailureBehaviour` | a failed step stops the run (or continues, when the step says so); steps not reached are recorded as skipped | `test_demo_studio` (Stop only) |
| Checks | `expect` | object, minModes, minCandidates, acousticResults, consoleContains, patternContains, undoAvailable, revisions; the bell checks numbers stated in its narration | `test_demo_studio`, `test_electric_bell_demo` |
| Manifests and screenshots | `toJson(DemoRun)`, `capture` | `run-manifest.json` with steps, exports and their SHA-256, the reproduction record (camera per frame, visualization, seeds, datasets), the recording and the package; PNG captures of the window, viewport, a dock or a dialog with an annotated copy | `test_demo_studio`, `test_demo_walkthrough` |
| Narration, voice, subtitles | `Narration`, `NarrationOverlay`, `NarrationVoice` | one text shown and spoken per step; recorded, synthesized or none; placement, volume, fades; presenter notes in parts; `narration.srt` | `test_demo_narration`, `test_demo_walkthrough` |
| Recording | `Recording`, `DemoController` | compositions (workspace, presentation), callouts, the frame clock, two runs compared frame by frame, recording profiles, checked MP4, diagnostics, the presentation package | `test_demo_walkthrough`, `test_demo_narration` |
| Annotations | `StepAnnotation`, `AnnotationOverlay` | numbered callouts at a fraction of the window or the 3D viewport, drawn over the window | `test_demo_walkthrough` |
| Catalog | `demos/profiles` | A-H (G partial), I (the Electric Bell), P (adaptive resonator), R (computing with waves), V (the Living Wave Engine); three flagship scenarios with checked readiness | `EveryDemonstrationRunsFromACleanStateWithRealResults` |

## 2. What needs modification

- **No explicit run state.** The state is spread over flags (running, paused,
  attended, stop requested, tour), a private wait kind and the manifest's
  status string; there is no not-started, initializing, ready, waiting for
  presenter or recording state, and transitions are not checked. (034+035)
- **Profile fields parsed and never applied.** The profile's `camera` and
  `visualization` objects are read and validated but nothing applies them.
  (034+035)
- **Comments promise what the code does not do.** `Demo.cpp` lists
  `run` values `em.steer`, `em.taper` and `visualization` options slices,
  mode and component that `beginRun` and `doVisualization` do not implement.
  They are removed or implemented in 034+035; the request's rule (never claim
  what does not run) applies to comments too.
- **`onFailure: continue`** exists and is never used or tested at application
  level; a planned profile being refused is not tested. (034+035)
- **No run time budget**: only waiting steps have a limit. (034+035)
- **The camera step jumps.** It sets presets, yaw, pitch, distance, zoom and a
  target instantly; only the Living Wave Engine and the bell ease one segment
  between two poses. (036; done: camera shots with keyframes, paths,
  bookmarks and safety, RES-DEMO-024, `CAMERA_CHOREOGRAPHY.md`; a classic
  pose stays a cut)
- **The schema is version 1, strictly.** A profile or sequence of another
  version is refused; there is no migration. (046; done: a registry of formats
  and a migration chain, profile format 2, `--migrate-demo`, RES-DEMO-030,
  `DEMO_VERSIONING.md`)
- **Demo G** compares a synthetic Touchstone file through the older
  experiments controller; it does not use the laboratory, and has no
  calibration or independent validation. (047; done: G calibrates the
  laboratory's dielectric sheet on one synthetic run and validates on the
  repeat run, `DEMOS_A_TO_H_UPGRADE.md`; REQ-CHAT-20261204-007: the
  laboratory imports the first run from Touchstone and compares it with the
  layered model before the calibration)
- **`DEMO_CATALOG.md` says it was generated from the profiles; it is
  hand-written** and no generator exists. (054+055)

## 3. What can be reused

- `render/CameraPath` (keyed poses with an ease-in/ease-out blend, the yaw the
  short way round, the distance blended geometrically) and the controllers'
  one-segment eases: the base of the camera choreography (036).
- `visualization/Exploration` `Timeline` (play, reverse, speed, loop, scrub,
  bookmarks) and `LinkedState`: the base of the presentation timeline and the
  synchronized views (037, 039).
- The frame clock (`demo/Recording` `FrameClock`) and frame-locked animations
  (wave experiment, acoustic and mechanical fields, the bell): the common time
  reference of animation synchronization (039).
- The visualization engine (section 5) and Birch's layer stack: the targets
  of visualization choreography (038).
- The laboratory (import report, Levenberg-Marquardt calibration with
  identifiability, residual validation that refuses overlapping datasets,
  dataset roles calibration, validation and holdout, a calibrated material
  copy): Demo G's calibration and Demonstration L (047, 051).
- The accounting ledgers and the energy-flow view (Demonstration M), the
  lumped and nonlinear oscillator networks with the pendulum element and phase
  portraits (Demonstration N), the graded-rod focusing experiment and the
  metastructure analyses (Demonstration J), matter regions, stacks, property
  fields and lamination (Demonstration K).
- The presentation package (042): the export side of demonstration packages
  (046).

## 4. What is missing

| Missing | Step (request) |
|---|---|
| An expanded profile schema: scientific and learning objectives, required physics capabilities and datasets, initial configuration, geometry and materials, visualization configuration, camera choreography, timing, expected observations, numerical verification criteria, export configuration | 2 (034) |
| Explicit, checked run states; typed step operations (scientific, visualization, camera, data selection, annotation, text, wait condition, verification, screenshot, recording marker), independently testable; failure recovery that restores a safe state | 3 (035) |
| Camera keyframes with field of view, transition and easing; circular, elliptical, linear, spline, user and target-following paths; orbit, pan, dolly, tracking, focus on object, region or field feature; bookmarks; camera safety (no clipping into geometry, no lost subject, no extreme zoom) | 4 (036): done, RES-DEMO-024, ADR-000305 |
| A presentation timeline (steps, camera, simulation events, visualization changes, annotations, graphs, callouts, narration, markers) with play, scrub, zoom, duration editing; transitions; pacing (fixed, presenter, automatic, wait for a condition or a calculation); world-space annotations, arrows, leader lines, highlight regions, equations, legends | 5 (037): done, RES-DEMO-025, ADR-000306 |
| Demo steps that add, remove, hide or change visualization layers (opacity, colormap, threshold, density, rendering technique); multitechnique scenes; synchronized views; spotlighting; comparison sequences | 6 (038): done, RES-DEMO-026, ADR-000308 (the instant changes came with Milestone 28's `layers` action) |
| One timeline for transient, frequency-domain (phase) and modal animation, with the reconstruction of a time-harmonic field stated as such | 7 (039): done, RES-DEMO-027, ADR-000309 (the `playback` step, `SCIENTIFIC_ANIMATION.md`) |
| An authoring editor for demonstrations; validation before execution | 12 (044): done, RES-DEMO-028, ADR-000311 (the presentation editor extended into the authoring workspace; `DemoValidation`) |
| Reusable camera sequences, visualization presets, annotation sets, recording profiles, data displays | 13 (045): done, RES-DEMO-029, ADR-000313 (component files used by `use` steps and `set` annotations) |
| Versioned profiles with migration; demonstration package import | 14 (046): done, RES-DEMO-030, ADR-000310 (`DEMO_VERSIONING.md`, `DEMO_PACKAGES.md`) |
| Demonstrations A-H upgraded to the new system; Demo G with calibration and independent validation | 15 (047): done, RES-DEMO-009 (`DEMOS_A_TO_H_UPGRADE.md`) |
| Demonstrations J-N | 17-21 (049-053) |
| A persistent coverage registry of capabilities against demonstrations and its report | 22 (054): done, RES-DEMO-031, ADR-000317 (`DEMO_COVERAGE_SYSTEM.md`, `DEMONSTRATION_COVERAGE.md`) |
| An asset structure with provenance; a generated catalog | 23 (055) |
| Full regression, reproducibility and performance records | 24 (056) |

## 5. Visualization capabilities available

In `src/core/visualization` (data, tested) and `src/render` (layers): colour
maps (sequential, diverging, phase circle, categories, custom) with linear,
logarithmic, symmetric and banded scales and thresholds; transfer functions
with seven presets; contours; density maps; glyphs; flow lines (streamlines,
pathlines, streaklines, tracers, line integral convolution); isosurfaces and
cross-sections; tensor glyphs; wave analysis (wavefronts, wave vectors,
interference, standing waves, phasor animation); structures (deformation,
stress); energy flow (Poynting vector, intensity, pathways from ledgers);
uncertainty displays; analytical views (phase portraits, Poincaré sections,
spectrograms, modal assurance); exploration (probes, profiles, linked state,
timeline, differences, measurements). The render layers are volume, scalar
field, scalar mesh, glyph, tensor glyph, particle, flow lines and isosurface
mesh; the layer stack with its renderer, the presets and multidimensional
encodings and the GPU budgets landed on master (ce4e52e, 6d8c955, 76deeb6).
Phase animation of harmonic fields (acoustic, electromagnetic) and modal
animation (mechanics) exist in their controllers and can be frame-locked.

What a demonstration cannot do with them today: add, remove or hide a layer,
or change a colour map, threshold or opacity from a step. Only the
`visualization` step (domain, quantity, animate) and the Living Wave Engine's
`animate present` operation change what is displayed.

## 6. Demonstration concepts that depend on physics not implemented

| Concept | What exists | What is missing (and is not presented as working) |
|---|---|---|
| J: energy-focusing metamaterial | built as Demonstration J (REQ-CHAT-20261128-049): EFM-1, a graded rod lens resolved in 2D steady and 3D transient full-wave runs, a uniform slab of the same rods as the reference geometry, the cell's bands, the power balance around the lens, a frequency sweep | resonant (locally resonant or negative-index) focusing is not modelled; the 3D runs are transient only; ordinary geometric focusing is not called metamaterial behaviour (the uniform slab's diffraction is named as ordinary) |
| K: architected matter | regions, stacks, interfaces, graded property fields, lamination (ply stresses, thermal curvature), conduction, the 3D material view (surfaces), manufacturing checks | shell or solid finite elements of layered bodies; volume rendering of material fields |
| L: experiment to model | the laboratory: import report, calibration, identifiability, independent validation, residuals, a calibrated material copy; since REQ-CHAT-20261128-051 the demo steps for the laboratory (`laboratory.*`) and the check of the original record | applying a calibration as a matter revision (the laboratory makes a calibrated material copy); a physical measurement (the example data are synthetic) |
| M: the energy ledger | ledgers, conservation checks, the energy-flow (Sankey-like) view, the energy-flow visualization data; since REQ-CHAT-20261128-052 the energy of a layered system in a plane wave in space (energy density, converted power, Poynting vector, energy velocity, temperature, heat flux, tracers), the junctions of a ledger and the demo steps for the accounting (`accounting.*`) | spatial (3D) accounting views beyond layered systems in a plane wave; momentum accounting of coupled participants |
| N: resonant pendulum | lumped and nonlinear networks with a pendulum element, the adaptive-systems pendulum model, energy transfer, phase portraits and Poincaré sections; since REQ-CHAT-20261128-053 the pendulums animated in the viewport from their calculated motion with their plots (Demonstration N) | a general timeline for any lumped network's motion (the presentation is Demonstration N's own); Poincaré sections are not shown in the demonstration |

## 7. External dependencies

Found at run time, none bundled: `ffmpeg` and `ffprobe` (video; `RESONANT_FFMPEG`),
`espeak-ng` (synthesized voice; `RESONANT_ESPEAK_NG`), an audio player
(`aplay`, `paplay`, `pw-play` or `ffplay`; `RESONANT_AUDIO_PLAYER`), a user
voice command (`RESONANT_NARRATION_COMMAND`). Qt Multimedia is not used.
Recording and narration degrade with a stated reason when a tool is absent
(VIDEO_PRODUCTION_GUIDE.md).

## 8. Ownership and order

One request at a time owns the demonstration schema, the execution engine
(`DemoController`) and the timeline (ADR-000296): the steps of this milestone
are processed in order by one track, so no two agents change the execution
engine independently. Demonstrations built by other tracks on the same engine
(I, P, R, V, and J started by Linden) add steps through the documented action
interface and their own controllers. The remaining steps and their grouping:

| Step | Request | Grouped with |
|---|---|---|
| 2, 3 | 034, 035 | one verification run |
| 4 | 036 | - |
| 5 | 037 | - |
| 6, 7 | 038, 039 | one verification run |
| 12 | 044 | - |
| 13, 14 | 045, 046 | one verification run |
| 15 | 047 | - |
| 17-21 | 049-053 | one each |
| 22, 23 | 054, 055 | one verification run |
| 24 | 056 | the milestone's acceptance list (section 9) |

## 9. The milestone's acceptance list

The twenty acceptance criteria of Prompt 29 are checked, item by item, in the
completion record of step 24 (REQ-CHAT-20261128-056). Items 8-11 (recording,
the frame clock, video export, narration) are met by RES-DEMO-018..020 and
RES-DEMO-013..017; item 14's Demonstration I by REQ-CHAT-20261128-048.
