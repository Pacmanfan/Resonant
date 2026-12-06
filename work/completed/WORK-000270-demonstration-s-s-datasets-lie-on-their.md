# WORK-000270: Demonstration S's datasets lie on their region in the scene and are seen

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-s-a-material-tha-req-auto-20261206-001.md
**Requirements:** RES-FPCM-031, RES-FPCM-040
**Evidence:** VER-000275
**Test-Suites:** core, app
**Test-Run:** 20261206T031710-3965048

## Scope

Found reviewing the recorded demonstration videos (REQ-CHAT-20261205-002): Demonstration S (A Material
That Changes Its Mind) shows no wave and no cells in the viewport. Its show steps report "... shown as a
layer" and the layers are in the visualization stack, but the viewport shows only the grey plate for the
whole 4-minute video.

Cause: `coupling::fpcmScene` builds region datasets in the region's frame and plate datasets in the
plate's (RES-FPCM-031), and nothing placed them in the scene. In `examples/fpcm/epewl-1.resonant` the
plate is a 1 mm box centred at z = 0, so the wave plane at z = 0 lay inside it, hidden from every side;
the cell grids lay at z = 0.5 mm with their origin at the scene's origin, not at the patches
(regionX 0.07, regionY 0.045), on the plate's face and under the patch box.

## Implementation

- `src/core/coupling/FpcmVisualization.*`: the scene states where its frames lie: `object` (the region's
  scene object) and `plateOrigin` (the plate frame's origin in the region's frame, minus the region's
  place on the plate); `toJson` writes them as `placement`.
- `src/app/SceneDatasets.*`: `showSceneInViewport` takes an optional placer (an item's frame-to-world
  matrix and where it was placed); a placed dataset's points, grid and features are moved there and its
  metadata frame says so. The distributed studio passes none (unchanged).
  A colour map shown hides the studio's earlier layers whose footprint it overlaps (they stay in the
  stack): S's layers accumulate, and its region datasets lie on one surface, so the shunt cells were seen
  in stripes through the wave, the electrodes and the field. Vectors and tensors still draw over what is
  shown. This also holds for the distributed studio's layers (by system).
- `src/app/FpcmController.cpp`: the placer for FPCM scenes. The region's frame has its origin at its
  object's lower corner (from the object's tessellated bounds and world matrix); the plate's datasets at
  the region's place on the plate, above the object's top; both are lifted a hundredth of the object's
  footprint diagonal (or a fifth of its height, at least 0.05 mm), so the object does not hide them. A
  first lift of a fifth of the height (0.1 mm) still left the patches grey at a slant: the field layer is
  drawn with a polygon offset (its contour lines stay in front), worth more than 0.1 mm there.
- `src/core/coupling/FpcmVisualization.cpp`: the plate's wave grid and the region's cell grids spanned one
  node or cell spacing (2.5 mm), not the plate or the region: a grid's axes are its whole extent
  (`StructuredGrid::point`). They now span what they sample, the strain glyphs' grid from the first cell's
  centre to the last's.
- `demos/sequences/demo-s-material-that-changes-its-mind.json` (28 to 33 steps): the electrodes and the
  field are on the driven cell, a 1 cm square beside the plate, which the whole-plate view showed as a
  speck. `cell-camera` cuts to it for its electrodes; `cell-open` hides its solid (`scene.set`,
  `visible: false`: the field is inside it) and `cell-side` looks low across it, so its two electrodes
  and the field arrows between them are seen; `cell-close` shows the solid again and `plate-camera`
  cuts back to the plate. A 2 s move was refused by the camera's safety check (too fast a zoom), so
  these are cuts.
- `docs/requirements/fpcm.md` RES-FPCM-031: "In the viewport" and its verification; RES-FPCM-040: what
  Demonstration S shows. The index row in `requirements.txt` notes it.
- S's preview, thumbnail and results (`demos/assets/demo-s-material-that-changes-its-mind/`) recaptured
  after step `wave-view` (it showed the grey plate); `docs/demos/DEMO_CATALOG.md` and
  `docs/demos/DEMONSTRATION_COVERAGE.md` regenerated (`resonant --demo-catalog`, `--demo-coverage`);
  `docs/fpcm/DEMO_S.md` and the help page on field-programmable materials updated.

## Tests

- `FpcmStudio.TheSceneShowsTheChainFromControlToWave` also checks the scene's placement (the strip's
  object; the plate's origin at minus regionX, regionY).
- `FpcmPanelTest.TheDatasetsLieOnTheirRegionInTheSceneAndAreSeen` (new): epewl-1 with Demonstration S's
  first request through the panel. The wave lies over the plate from its corner and just above the
  patches' top, and the cells lie on the patches' footprint (0.07..0.21 by 0.045..0.165 m) above their
  top. Both name the object. Seen from above, at 25 and at 15 degrees, three quarters of the pixels
  around the patches' centre carry the colour map. With the first lift it fails at 25 and 15 degrees
  (0 of 25 pixels).
  Then the cells shown hide the wave, and the wave shown again hides the cells: one visible layer each
  time, three in the stack.
- `FpcmStudio.TheSceneShowsTheChainFromControlToWave` also checks that the wave grid spans the plate and
  the cell grid the region.

Checked on frames (`--capture-screenshots` of S's steps at 1920 x 1080): the plain wave, the cell's
electrodes, its field, the state map on the patches, the stiffness map, the programmed wave and the
focused energy are each seen. A limit stays: the field's fringe at the electrode edges is not picked out
by the arrows at this scale.

## Test runs

- t2 20261206T031710-3965048: PASS. core/unit ran (2045 cases); app/gui and app/gui-demos were reused from
  run 20261206T023822-3789055 on the same binaries (PASS, 312 and 46 cases). It ran with `--allow-stale`:
  after the build, REQ-AUTO-20261206-004's sources (the energy harvester's viewport) changed in the
  shared worktree. Every source of this request is in the binaries.
- Earlier runs:
  - 20261206T023822-3789055: core/unit TIMEOUT. Under the four recordings' load,
    `StructureConvergence.MeshRefinement...` (1.3 s alone) gave no result for 900 s; the SingingBowl
    cases passed alone.
  - 20261206T030256-3902435: FAIL. The demo catalog had been generated from O's committed assets while
    the worktree held REQ-CHAT-20261205-002's recaptured ones (now set back; REQ-AUTO-20261206-004
    recaptures O). The coverage report was regenerated for S's new steps.

## Regression impact and documentation

- Only FPCM datasets shown in the viewport move; the datasets, their values, plots and exports are
  unchanged. The distributed studio's datasets are not placed.

## Traceability

REQ-AUTO-20261206-001 -> RES-FPCM-031, RES-FPCM-040 -> WORK-000270 -> evidence (pending)

## Transitions

- 2026-12-06T06:57:24.494073+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T08:32:55.834167+00:00 active -> completed by agent-dev-20261204224355-fd84e4
