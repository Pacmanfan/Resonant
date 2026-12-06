# WORK-000274: Demonstration U shows its field, the target and the membranes

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-u-a-cooperative--req-auto-20261206-006.md
**Requirements:** RES-DPS-036, RES-DPS-041
**Evidence:** VER-000279
**Test-Suites:** core, app
**Test-Run:** 20261206T061849-526560

## Scope

Found reviewing the recorded demonstration videos (REQ-CHAT-20261205-002). For the whole video,
Demonstration U (A Cooperative Physical Network) showed four grey boxes on the grid while the panel
said "Acoustic pressure shown as a layer"; the field its narration describes - the four nodes'
pressure, their waves arriving at the target out of step, the coordinated focus - and the membranes'
stiffness were never seen.

Causes:
- The wave plane's grid took its axes as the plane's edges divided by its cells; a structured grid's
  axes are its whole edges. The pressure was drawn - and computed - over a fortieth of the plane, at
  its corner.
- The membranes' stiffness is a value at four points; the colour map draws surfaces and refused it,
  while the panel reported it shown. Lines (couplings, channels) were reported shown and drew nothing.
- The plane lay at the nodes' mean height (4 cm), above every node at height zero: the opaque field
  hid the target, the quiet-zone monitor, N1 and the coordinator.
- The "independent" run used the drive "maximum", which also ran the target's own pilot loudspeaker:
  the target was lit by itself. CAN-1's experiment A drives only the four cooperating drivers.
- Each field was scaled to its own largest value: the cells next to the nodes, where the field grows
  as 1/r. A focus two metres away was not seen, and the two fields could not be compared.

## Implementation

- `src/core/coupling/DistributedVisualization.cpp/.h`:
  - the plane's grid axes are its edges `p.u`, `p.v`;
  - `automaticPlane` lies at the lowest node's height;
  - `DistributedSceneItem::colorTop` and `colorTopMeaning`, written as the item's `colorRange`; the
    pressure's is the coherent optimum at the coordination target (the sum over the inputs of H times
    the focused drive), the same for every drive.
- `src/app/SceneDatasets.cpp/.h` (`showSceneInViewport`, shared with the harvester and FPCM studios):
  - a scalar dataset of points is drawn on a cube around each point (`pointMarkers`, six faces a
    point, each its value, cell-constant), the cube's size in the layer's name; the studio's colour
    maps under it are dimmed to 0.35, and markers hide nothing;
  - an item's `colorRange` fixes a colour map's scale, stated in the layer's name;
  - a colour map of lines is refused with the reason (arrows along a line, as O's beam, still drawn).
- `demos/sequences/demo-u-cooperative-physical-network.json` (20 to 21 steps):
  - the independent run's drive is CAN-1's experiment A: N1..N4 at their maximum, phase zero;
  - a camera step views the plane from above the nodes towards the target;
  - the two fields' narration says what they show on the shared scale; "every node's loudspeaker".
  Presenter notes, assets (preview at coordinated-field), catalog and coverage regenerated.

- Narration over the on-screen limit (240 characters), found by this request's t2: Demo R's interpret and
  conclusion (the conclusion's pause text also held a number without a caption) and Demo T's
  papn-open-play, committed with REQ-AUTO-20261206-005 and -007, whose t2 runs reused a cached core/unit
  run (its manifest inputs omit demos/**; filed as REQ-AUTO-20261206-008), and U's new field
  narration. Shortened, keeping what each says; R's and T's presenter notes regenerated.

## Tests

- `DistributedStudio.TheSceneKeepsPhysicalAndInformationDatasetsApart` (extended): the plane's corners and
  a sample lie where the plane says; the pressure's colour top equals the focused drive's pressure at
  the target and is kept by a scene of the maximum drive; the JSON's `colorRange`.
- `DistributedStudio.TheAutomaticPlaneLiesUnderEveryNodeAndCoversThem` (new).
- `DistributedPanelTest.TheScenesFieldAndItsPointValuesAreDrawn` (new): on CAN-1 the pressure and the
  stiffness are shown; lines are refused with the reason; the markers hold six values a point; the
  plane spans metres; the pressure's scale is fixed, named and dimmed under the markers; after a
  rendered frame neither layer has a problem.
- The scene panels' tests (distributed, harvester, FPCM) and Demo U's runner case pass.
- U's views checked on 1920 x 1080 frames of its own steps: both fields from above the nodes, the
  target visible, dark when independent and reached by the beam when coordinated; the membranes'
  cubes on the dimmed field.

## Test runs

- t2 20261206T055450-428107: FAIL - DemoNarration.EveryBundledDemonstrationIsNarratedHonestly (R's, T's and
  U's narration over 240 characters, R's conclusion with a number and no caption); everything else PASS
  (core 2046 cases, app/gui 317, app/gui-demos 46).
- t2 20261206T061849-526560: PASS (core/unit 2046 cases run; app groups cached from the run above, same
  binary, only narration text changed since).
- Because the app groups were cached across a narration change (REQ-AUTO-20261206-008), Demo R's, T's and
  U's runner cases were run directly on the final sequences: all three PASS (49 s, 86 s, 12 s).

## Regression impact and documentation

- The shared scene function also serves the harvester (O) and FPCM (S) studios: markers apply only to
  scalar point datasets, colour ranges only to items that carry one, the line refusal only to colour
  maps; their tests pass.
- The distributed field's values change (the whole plane, at another height): its datasets, not any
  study's numbers. CAN-1's study is unchanged.
- The asset run under the offscreen platform crashed inside Qt (QPlatformBackingStore::rhiFlush: the
  platform does not support QOpenGLWidget; no Resonant frame): BLOCKED / ENVIRONMENTAL, the assets
  were generated under Xvfb as before.
- RES-DPS-036 and RES-DPS-041 amended; DEMO_U.md, STUDIO_AND_AUTOMATION.md and the help page's
  distributed systems page updated.

## Traceability

REQ-AUTO-20261206-006 -> RES-DPS-036, RES-DPS-041 -> WORK-000274 -> evidence (pending)

## Transitions

- 2026-12-06T10:54:05.596867+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T11:41:13.231828+00:00 active -> completed by agent-dev-20261204224355-fd84e4
