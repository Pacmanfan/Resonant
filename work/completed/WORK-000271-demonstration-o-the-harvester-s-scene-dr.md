# WORK-000271: Demonstration O: the harvester's scene drawn in the viewport

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-o-the-resonant-e-req-auto-20261206-004.md
**Requirements:** RES-REH-038, RES-REH-045
**Evidence:** VER-000276
**Test-Suites:** core, app
**Test-Run:** 20261206T041737-9539

## Scope

REQ-AUTO-20261206-004 (BUG, HIGH), found reviewing the recorded demonstration videos (REQ-CHAT-20261205-002).
For its 3 min 19 s, Demonstration O (the Resonant Energy Harvester) showed only grey solids. Its narration
named the standing wave, the cutaway and the beam's deflection. Causes:
- The Energy Harvester workspace computed the scene and listed its datasets in a table, but nothing drew
  one in the viewport (RES-REH-038 named no such action).
- Once drawn, the cutaway was refused: its electrode was a line cell, and the colour map draws only
  triangles and quadrilaterals. The layer was added, the panel said "shown", and nothing appeared.
- The cutaway's wall was one slanted cell per side, from the neck's radius at the face to the cavity's
  at the bottom. It lay across the cavity, so the cavity looked like a cone.
- The beam's displacement (about 40 micrometres on a 30 mm beam) was drawn with the automatic arrow
  scale, half a millimetre at most. At phase 0, near the power resonance, it is also near its zero.
- The datasets lie in the frame of the scene objects, inside the opaque solid wall, neck, cavity and
  cantilever, and the camera stayed on the initial view from below the wall.

## Implementation

- `src/core/coupling/HarvesterOperations.cpp`: the scene operation with `"values": true` writes each
  item's dataset (the viewport needs the values; without it the result is as before).
- `src/core/coupling/HarvesterVisualization.cpp` (the cutaway):
  - the electrode is the top tenth of its transducer's layer over its span, so every cell is a quad (an
    assumption says so);
  - the wall lies beside each part (channel elements, neck, cavity, the beam below its face) at that
    part's radius;
  - the unused line helper is removed.
- `src/app/EnergyHarvesterController.*`:
  - `setVisualization()`; `showInViewport()` maps each item's encoding and geometry to how it is drawn:
    a series on an axis, line, bars or flow as a plot (refused in the viewport), values at points to the
    table (refused), arrows and a deformation as vectors, the rest as colours;
  - a deformation's arrows are magnified to a quarter of the dataset's size;
  - `shownLayerName()`.
- `src/app/SceneDatasets.*` (shared with the FPCM and distributed studios):
  - a colour map hides the same studio's earlier layers it covers. The test is now across each
    dataset's own plane (both thinnest along the same axis, overlapping with an area in the two
    others), not only seen from above; S's horizontal datasets are judged as before;
  - a dataset shown again hides its earlier layer;
  - "table" (values a panel reads in its table) is refused with a reason. The distributed studio's
    "points" keep their meaning (the first t2 run, 20261206T040433-4146300, failed Demo U's `material`
    step when "points" was refused);
  - an item's "magnify" scales its arrows: the longest is that fraction of the dataset's size, a
    phasor's at the instant it is largest, with the factor and the instant in the layer's name.
- `src/app/EnergyHarvesterPanel.*`, `forms/EnergyHarvesterPanel.ui`: **Show in Viewport** draws the
  selected dataset (enabled once a scene is computed, which is now evaluated with values); the status
  names the layer drawn. The button has its own row under the table: in the style row it widened the
  dock's minimum, and the 3D view in the panel tests' window shrank to 320 px.
- `src/app/MainWindow.cpp`: the harvester controller gets the visualization workspace.
- `src/app/DemoController.cpp`: `harvester.scene` accepts `show` (an id or a list), and the harvester
  `show` step accepts `dataset`.
- `demos/sequences/demo-o-energy-harvester.json` (33 to 42 steps):
  - the scene steps show their datasets: scene 2 the cutaway and the pressure, scene 3 the channel's,
    scene 4 the graded cutaway, scene 5 the cutaway and the magnified displacement;
  - five steps hide the solid wall, neck, cavity, ceramic and substrate after scene 2;
  - four camera cuts frame each view, side-on to the plane through the opening, grid and axes off.
- O's preview, thumbnail and results recaptured at `conventional-shot` (the field over the wall, the
  device in section); `docs/demos/DEMO_CATALOG.md` and `DEMONSTRATION_COVERAGE.md` regenerated.
- Requirements: RES-REH-038 ("In the viewport"), RES-REH-045 ("What it shows"); the index row notes it.
- Docs: `docs/demos/ENERGY_HARVESTER_DEMO.md` (what each scene shows, `show` / `dataset`), the panel's
  help page (Show in Viewport).

## Tests

- `EnergyHarvesterPanelTest.TheScenesDatasetsAreDrawnInTheViewport` (new):
  - before a scene, showing fails ("compute the scene first");
  - the pressure is a colour map, the velocity glyphs, every dataset registered;
  - a series (the standing wave, the strain along the beam) is refused as plotted, the collector's two
    values as read in the table, an unknown id as unknown;
  - the cutaway and the beam's displacement shown: the displacement as glyphs magnified more than ten
    times, the panel's status says "magnified";
  - after a rendered frame no layer has a problem and all four are visible. With the electrode as a line
    cell the cutaway's layer is refused;
  - the channel's pressure replaces REH-1's (one visible), and the cutaway behind the wall stays.
- `HarvesterScene.TheLinkedViewsReadOneStateAcrossTheDomains`: every cutaway cell is a quad; one
  electrode cell; the six wall cells' inner edges run along the normal (the slanted wall fails it).
- `FpcmPanelTest.TheDatasetsLieOnTheirRegionInTheSceneAndAreSeen` (S, unchanged) passes with the
  general covering rule. It failed while the button widened the dock (a 320 px view).
- O's views checked on 1920 x 1080 frames of its own steps (`--capture-screenshots` up to each camera
  cut): the field over the wall with the neck, cavity and cantilever in section; the channel; the graded
  layers; the magnified arrows growing to the tip, the status giving 53.2 times at omega t = 287 deg.

## Test runs

- t2 20261206T041737-9539: PASS (core/unit, app/gui, app/gui-demos).
- t2 20261206T040433-4146300: FAIL. Demo U's `material` step: the distributed studio's "points" were
  refused by the shared function. The harvester's case is now named "table". core/unit was STALE in that
  run (an app header newer than the core test binary, which make does not relink); the binary was relinked.

## Regression impact and documentation

- `showSceneInViewport` is shared with the FPCM and distributed studios. Horizontal datasets are judged as
  before; datasets on another plane (a vertical one) are now judged across it too. In every studio a
  dataset shown again hides its earlier layer.
- The cutaway's categories gain no new part; their order changes (the electrode now comes before the
  layers above it), so their colours shift.
- Without `values`, the harvester's scene operation returns what it did.

## Traceability

REQ-AUTO-20261206-004 -> RES-REH-038, RES-REH-045 -> WORK-000271 -> evidence (pending)

## Transitions

- 2026-12-06T09:03:30.349492+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T09:32:41.818299+00:00 active -> completed by agent-dev-20261204224355-fd84e4
