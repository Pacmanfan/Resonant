# WORK-000262: Demo W, the Vibrational Matter Fabricator

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-demo-w-the-vibrational-matter--req-chat-20261130-019.md
**Requirements:** RES-VMF-009, RES-VMF-056, RES-VMF-057, RES-VMF-058, RES-VMF-059
**Decision:** ADR-000293
**Evidence:** VER-000268
**Test-Suites:** core, app
**Test-Run:** 20261205T095641-3889668

## Scope

Prompt 40 stage 9 (section 10): Demo W, the Vibrational Matter Fabricator, in three acts on calculated results
only - Act I two Chladni plates of different outline and mode with the sand gathering into their patterns, Act II the
singing bowl's wall and water moving together at two singing modes with droplets stated as not calculated, Act III
the VMA-1 cube assembled from a disordered cloud, turned, measured and released - and the closing message verbatim;
the bowl's wall motion shown alongside its water (section 3.5); verified on screen.

## Implementation

- `src/core/coupling/BowlWater.*`: the driven mode's rings of the inner surface (`BowlWater::wall`, per unit
  waterline amplitude).
- `src/core/coupling/MatterFabricator.*`: the bowl's `wall-motion` dataset and layer (the wall moving with its
  water, RES-VMF-056); the water drawn on rings a sixth of a wavelength apart where its waves are (`playback.around`
  replaces the grid); opaque bowl layers; the oblique camera; a session cache of a bowl's dry modes (shared futures,
  at most two configurations); the plate's mode and material in its summary; every colour map fixed to its run's
  range over all frames.
- `src/core/demo/*`: the `fabricator` action (a presentation action: its kinds, waits, validation, coverage,
  assets, timeline, authoring) with the capability `matter-fabricator`.
- `src/app/FabricatorPresentationController.*` (new): prepare (the runs side by side in one background job),
  await, show (through the Studio's controller, a heading, a panel of the run's quantities, the time with its
  phase, what is not calculated, colour bars), play (camera moves, the recording's frames), close; cameras with a
  zoom of the run's framing and `at`, `hide` by layer name, a play's heading. `MainWindow`, `DemoController` (the
  dispatch, cancel, frame lock, show again), `MatterFabricatorController` (the oblique view, `clearLayers`).
- Demo files: `demos/profiles|sequences|presenter_notes/demo-w-vibrational-matter-fabricator.*`, the manifest,
  coverage (`matter-fabricator` demonstrated), the standard tour's last stop, the assets recorded from a run
  (`--demo-assets`, preview at the closing message), the catalog and coverage report regenerated;
  `examples/fabricator/demo-w.resonant` written through the automation API (the second plate, a disc, chosen over a
  triangle by looking at both: 44 % of its grains in a 2 % band against 29 % in 24 %).

## Tests

- `tests/app/test_matter_fabricator_demo.cpp` (new, `FabricatorDemo.*`): the action on the Studio example
  (prepare returns at once, show's numbers equal the run's, the panel rows and labels, the play's end, a hidden
  layer, fixed colour ranges, close); its refusals with the reason (play before show, unknown experiment, layer,
  operation, phase); Demo W to completion with its six verification criteria passed, every panel number equal to
  its run's, the five experiments, the wall motion and the steepness of both bowl runs, the cube placed and turned,
  the closing message verbatim and a capture of every act.
- `tests/core/test_matter_fabricator.cpp`: the bowl's wall motion (times, mesh, the waterline ratio 0.9993, the
  t = 0 values), the water's rings (72 on the waterline equal to the model's eta_n(R) cos(n theta), the widest step
  near the wall at most a sixth of a wavelength), the fixed symmetric colour range, the third singing mode sharing
  the dry modes (0.03 s against 8.6 s); the plate's mode and material quantities.
- `tests/core/test_examples.cpp`: an example holding Matter Fabricator Studio experiments (the extension
  `matterFabricator`) holds something, as one holding experiments does: `demo-w.resonant` has no scene objects (the
  first t2 run, 20261205T094516-3838421, failed `Examples.EveryExampleProjectLoads` on it).
- Run before t2: `MatterFabricator.*` 5/5, `FabricatorDemo.*` 3/3, `*demo_w*` 2/2, core demo tests 152/152, the
  Demo Studio, asset and walkthrough cases 20/20; the help builds with 0 errors.

## Regression impact and documentation

- Affects every Studio run's colour maps (a fixed range instead of the renderer's per-frame one), the bowl's
  datasets (`surface` is now a ring mesh; `playback.gridPoints` no longer applies to the bowl) and the Demo Studio
  action vocabulary; the Studio panel tests pass unchanged.
- Documentation: `docs/demos/VIBRATIONAL_MATTER_FABRICATOR_DEMO.md` (new), `docs/demos/DEMO_SEQUENCE_FORMAT.md`
  (the `fabricator` action), `docs/physics/MATTER_FABRICATOR_STUDIO.md`, `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md`
  (stage 9 implemented), `docs/requirements/matter_fabricator.md` (RES-VMF-056..059) and `requirements.txt`,
  `IMPLEMENTATION_STATUS.md`, `docs/README.md`, the help page, `examples/README.md`, `examples/fabricator/README.md`,
  the generated `DEMO_CATALOG.md` and `DEMONSTRATION_COVERAGE.md`.
- On screen (RES-VMF-059): captures of every act were looked at and changed the demonstration - the water's grid
  lost its waves, translucent layers let the wall cover the water, per-frame colour ranges changed the colours'
  meaning, a play's zoom compounded; each is fixed and named in the demo document.

## Traceability

REQ-CHAT-20261130-019 -> RES-VMF-009, RES-VMF-056, RES-VMF-057, RES-VMF-058, RES-VMF-059 -> WORK-000262 -> evidence (pending)

## Transitions

- 2026-12-05T13:37:43.330392+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T15:07:13.185726+00:00 active -> completed by agent-dev-20261204224355-fd84e4
