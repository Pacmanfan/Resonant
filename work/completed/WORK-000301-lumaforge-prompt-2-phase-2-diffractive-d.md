# WORK-000301: LumaForge Prompt 2 phase 2: diffractive design, microstructure geometry and the feasibility foundation

**Test-Run:** 20261207T001210-1023668

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-phase-2-dif-req-chat-20261206-023.md
**Requirements:** RES-WOPT-006, RES-WOPT-007, RES-OFAB-004, RES-OFAB-006, RES-LUMA-026, RES-LUMA-027, RES-LUMA-031, RES-LUMA-035, RES-LUMA-036
**Decision:** ADR-000338, ADR-000337
**Evidence:** VER-000308
**Test-Suites:** core, lumaforge, app, layering

## Scope

LumaForge Prompt 2 phase 2 (the prompt's Phase 2, sections 7, 8, 11.1, 11.3, 12, 26 and 29.8):
diffractive structures in the shared optical engine, the Diffractive Surface workflow, the
microstructure geometry and its export, the feasibility foundation against generic process
templates with the relief simulated as the process would make it, the project format version 2,
the six creation choices and the Optical Playground.

Decisions (within ADR-000338 and ADR-000337; no new ADR):
- Diffraction physics is a new engine file (`src/core/optics/DiffractiveStructure`) beside the
  phase 1 wave optics; no file of the engine's owner is changed. The fabrication side
  (`src/core/fabrication/MicroRelief`, `ReliefExport`, `ProcessFeasibility`) works on heights
  and process limits only and includes no optics (ADR-000337's layering); the optical cost of
  an as-made relief is computed by its caller (LumaForge's `DiffractiveDesign`).
- Fourteen primitives rather than the plan's sixteen numbers: the two zone plates are one
  primitive of four kinds, and the hologram (16) becomes a phase map in phase 4. The
  variable-period and variable-orientation gratings take a linear chirp and a bend; a spatially
  arbitrary design is a phase map.
- A periodic structure (a grating, a splitter) is calculated over a tile of whole periods: each
  order's power is the Fourier coefficient of the sampled transmission (exact for that sampled
  structure) and is shown beside scalar theory's closed form. A focusing or aperture-limited
  structure is calculated over its aperture with the engine's propagation.
- Sampling: a periodic tile takes max(4, 2·levels) samples a finest period; a focus takes
  max(8, 2·levels) (a binary plate's sharp steps carry light to the grid's Nyquist angle, and
  the engine's own sampling check refuses fewer); a far field four; each sample is the mean of
  the transmission over its area. The propagation padding is sized from the field's own
  direction spectrum (the window plus the light that leaves it within the propagated distance,
  holding 1 - 2e-4 of the power, 2 to 8 times) rather than fixed: a fixed 8 made the flat lens
  take 28 s, a fixed 4 failed the engine's wrap-around check.
- Scalar theory's zone-plate efficiency is quoted as the reference only for plates of five or
  more zones; below, the summary says the plate is outside that regime. The Playground's flat
  lens preset has eleven zones for that reason (with two zones its 53 % against a 36.9 %
  reference misled).
- Previews (the coarse grid shown first) and the as-made comparison accept a result the engine
  marks unreliable, and say so in the limitations; the full calculation is strict.
- Feasibility: the ideal relief is simulated once per assessment and as-made figures are cached
  by their heights (`assessFabrications`); the as-made relief closes runs narrower than the
  process resolves, averages a continuous relief over the smallest feature and rounds it to the
  depth step, leaves a flank of the process's steepest wall at the foot of each step, and clips
  the depth. More levels than the process makes is a failed check, never a silently changed
  relief. "Feasible with reduced performance" means every limit met and more than 5 % of the
  light lost by the as-made relief.
- The workflow delivers steps 1 to 8 now (the plan said 1 to 5): steps 6 to 8 work with the
  generic templates, labelled nominal, and the machines' own profiles arrive with phase 6.
  Step 9 is listed with phase 7.
- The home screen's six choices: the hologram and the hybrid assembly are shown, disabled, with
  the phase that brings them; Optical Experiment opens the existing experiment workspace for an
  open refractive design (disabled without one) until the Laboratory of phase 7. A diffractive
  project disables the geometric simulation, the 3D setup and the studies, which are a
  refractive design's.
- Project schema 2 (`kind`, `diffractive`, `experiments`, `calibrations`); version 1 migrates to
  a freeform project with its design, revisions and fingerprints unchanged.
- The Playground computes in the background with a generation counter and a 250 ms debounce: a
  preview, then the full calculation; a change while it computes restarts from the preview.
  Hybrid optics and partially coherent light are shown, disabled, with phase 5.
- `docs/requirements/requirements.txt` was held by REQ-CHAT-20261206-009 (another session); on
  the path request (MSG-67a67eef58) it was made concurrent (MSG-dbe1c48eb8), and the wave-optics
  and optical-fabrication rows carry the phase 2 delivery and its tests. The delivery is also
  recorded in the domain requirement files (`wave_optics.md`, `optical_fabrication.md`,
  `lumaforge.md`).

## Implementation

- Engine (new): `src/core/optics/DiffractiveStructure.{h,cpp}` (primitives, evaluation of phase,
  transmission and local period, sampling with its refusal, quantization, phase scale, heights,
  periods, validity, JSON); `src/core/fabrication/MicroRelief.{h,cpp}` (relief, validation,
  snapping, inspection), `ReliefExport.{h,cpp}` (16-bit PNG with a stored-deflate encoder and
  its sidecar, CSV, level masks, a closed solid), `ProcessFeasibility.{h,cpp}` (limits with
  their basis, profiles and their JSON, eight generic templates, checks, classification,
  alternatives, the as-made relief). `src/core/optics/WavePropagation.cpp` (phase 1's file):
  `DirectionSpectrum::powerNear`.
- LumaForge model (new): `DiffractiveDesign.{h,cpp}` (the design and its JSON, goals,
  recommendation, grid plan, simulation, figures of merit, relief, feasibility of one or many
  processes), `DiffractiveOperations.{h,cpp}` (`diffractive.*`, `fabrication.processes`,
  `fabrication.feasibility`, `playground.*`), `Playground.{h,cpp}` (settings, presets, wave and
  geometric benches). Changed: `LumaProject` and `LumaPackage` (schema 2, kind, migration),
  `LumaVersion.h`, `LumaForgeService.cpp` (`project.new {kind}`, the new operations),
  `DemoStudio.{h,cpp}` (A-C assessed against every template, `run.fabrication`),
  `CapabilityMatrix.cpp`.
- LumaForge application (new): `BackgroundTask.{h,cpp}`, `DiffractiveWorkspace.{h,cpp}` and
  `forms/DiffractiveWorkspace.ui` (the eight steps), `PlaygroundWindow.{h,cpp}` and
  `forms/PlaygroundWindow.ui`. Changed: `HomeScreen` (the six choices), `LumaMainWindow`
  (the Diffractive page, File > New Diffractive Surface, Help > Optical Playground, actions by
  project kind), `LumaProjectController` (kind), `DemoViewWidget` (relief views, elided
  titles), `DocumentationWindow.cpp` (the two new pages in order).
- Documentation: `docs/lumaforge/DIFFRACTIVE_DESIGNER.md` and `PLAYGROUND.md` (new);
  `docs/lumaforge/API.md`, `PROJECT_FORMAT.md`, `README.md`, `CAPABILITIES.md`,
  `DEMO_STUDIO.md`; `docs/optics/WAVE_OPTICS.md` (diffractive structures, microstructure
  geometry and feasibility, the validation rows); `docs/requirements/wave_optics.md`,
  `optical_fabrication.md`, `lumaforge.md` (delivery notes), `requirements.txt` (the two rows);
  `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (9.1 phase 2 as delivered, the test
  table); `docs/README.md`; `IMPLEMENTATION_STATUS.md`.

## Tests

- `tests/core/test_diffractive_structures.cpp` (DiffractiveStructures: local periods and
  orientations, sampled gratings against their exact Fourier coefficients and scalar theory,
  quantization, crossed gratings, composites, relief and phase both ways, phase scale with
  wavelength and material, validity and sampling refusal, every primitive's JSON round trip).
- `tests/core/test_micro_relief.cpp` (MicroRelief: inspection, refusals and snapping, the PNG
  decoded against the heights, masks, CSV, a closed solid with the relief's volume).
- `tests/core/test_process_feasibility.cpp` (ProcessFeasibility: each classification from
  constructed reliefs, alternatives, profile JSON, the as-made relief: closed runs, wall flanks,
  averaging, rounding, clipping). `tests/core/test_wave_sources.cpp`: `powerNear`.
- `tests/lumaforge/test_lumaforge_diffractive.cpp` (`diffractive` group: LumaDiffractive,
  LumaPlayground, LumaDiffractiveService - goals, a grating against scalar theory, equal split
  beams, a zone plate focusing at its design distance with its figure against scalar theory
  (0.795 against 0.738), a custom structure, the relief's levels, the feasibility of the ideal
  and as-made reliefs, the version 1 migration of every example and a diffractive round trip,
  the playground, the service operations, the demonstrations' feasibility).
- `tests/lumaforge/test_lumaforge_diffractive_gui.cpp` (gui group, xvfb: the six choices, the
  menu, the guide's two pages; the guided steps through the widgets - design, simulate,
  assess, export, save and reopen; the Playground recomputing as controls change, wave and
  geometric).
- Registered in `scripts/test_manifest.json` (the `diffractive` group; `LumaForgeDiffractiveGui/*`
  in the gui group); the core suites run in the core unit group.
- Ran before the gate: the four core suites (27 passed); the LumaForge binary in full under
  xvfb (141 cases; the one failure, the Playground preview refused by the engine's sampling
  check, fixed by the focus sampling above and rerun: 14 + 8 passed).
- t2 run 20261207T001210-1023668: PASS (25 jobs: core/unit 2216 cases, app gui 321 and
  gui-demos 46, LumaForge model 74, diffractive 11, demos 10, gui 38, examples 8, scripts,
  audits, layering); no FLAKY or EXPECTED case.

## Regression impact and documentation

- Every existing project and example opens through the version 2 migration (tested); a freeform
  project's workflow is unchanged. The home screen's layout changed (two columns of creation
  choices); the existing GUI tests drive it by object names and pass.
- The engine change is additive (`powerNear`, new files); no engine owner's file is changed.
- Documentation updated as listed above; the offline guide carries the two new pages.

## Traceability

REQ-CHAT-20261206-023 -> RES-WOPT-006, RES-WOPT-007, RES-OFAB-004, RES-OFAB-006, RES-LUMA-026, RES-LUMA-027, RES-LUMA-031, RES-LUMA-035, RES-LUMA-036 -> WORK-000301 -> evidence (pending)

Also delivered in part, as recorded in the requirement files: RES-OFAB-005 (the as-made relief
simulated again and its cost shown), RES-LUMA-037 (the operations listed above) and RES-LUMA-038
(the relief, phase, orders, far-field, focal and as-made views).

## Transitions

- 2026-12-07T04:24:26.458529+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T05:30:07.489018+00:00 active -> completed by agent-dev-20261206131719-ff86ad
