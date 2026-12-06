# WORK-000276: Demonstration E shows the whole of its dipole's pattern

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-e-rf-antenna-eng-req-auto-20261206-003.md
**Requirements:** RES-DEMO-009
**Evidence:** VER-000281
**Test-Suites:** core, app
**Test-Run:** 20261206T070929-742277

## Scope

Found reviewing the recorded demonstration videos (REQ-CHAT-20261205-002). In Demonstration E
(RF antenna engineering), at "And its radiation pattern, in three dimensions" and "The pattern is a
doughnut", the dipole's 3D pattern filled the view as a yellow wall with the dark dip around the
wire at the top; the doughnut's shape was never seen.

Cause: E's camera step framed the scene (`preset: frame-all`), whose bounds are the 0.15 m wire's:
0.22 m from it. The 3D pattern is drawn around the wire with a radius of three quarters of the wire's
length (0.11 m) and is not part of the scene's bounds, so its near side was 0.1 m from the eye. The
step also came after the pattern was drawn, so the pattern step's narration played over the wall.

## Implementation

- `demos/sequences/demo-e-rf-antennas.json`: the camera step moves to the extent of the dipole's
  pattern (a region of 0.24 x 0.24 x 0.12 m around the wire, `fill` 0.9, the same direction) and
  comes before the pattern step, so the pattern appears whole while it is narrated; the orbit keeps
  the distance. No change to the engine: framing a region fits the view's height (RES-DEMO-024), and
  frame-all still frames the scene's objects.
- Presenter notes (the steps: the reorder, and the orbit step they had left out), assets (preview at
  the orbit), catalog regenerated.
- RES-DEMO-009 amended.

## Tests

- `DemoCameraTest.DemonstrationEShowsTheWholeOfItsDipolesPattern` (new): E's bundled sequence runs
  to its pattern step, and again to its orbit; every vertex of the drawn pattern projects inside the
  view and the pattern spans more than a third of it. In a window 1920 px wide (the video's width;
  the docked panel makes it taller, the viewport narrower than the video's: a stricter check).
  Against the former sequence it fails: the pattern reaches 2.7 times the view's half-width.
- E's runner and stop/restart cases, `DemoCameraTest.*`, `DemoAssets*`, `DemoCatalog*`,
  `DemoNarration.*`, `DemoCamera.*` pass.
- E's views checked on 1920 x 1080 frames of its own steps: at the pattern step and after the orbit
  the doughnut is whole, the wire through its hole.

## Regression impact and documentation

- Only E's sequence changes; E's checks (directivity, impedance, the array's beam) are unchanged.
- The preview (`--demo-assets`, a 1600 px window the docked panel makes 1698 px tall, a viewport a
  third as wide as it is tall) shows the doughnut cut at its sides; the video's view (840 x 960)
  holds it whole. Every demonstration's preview has that narrow viewport; not changed here.
- RES-DEMO-009 amended; presenter notes and catalog updated.

## Test runs

- t2 20261206T070929-742277: PASS (app/gui 319 cases, app/gui-demos 46, audits, layering). core/unit was
  CACHED from 20261206T064929-656916: the core suite's inputs do not include demos/** (REQ-AUTO-20261206-008),
  so `DemoNarration.*`, `DemoLibrary*.*` and `DemoCamera.*` (22 cases) were run directly on E's new sequence:
  PASS.

## Traceability

REQ-AUTO-20261206-003 -> RES-DEMO-009 -> WORK-000276 -> evidence (pending)

## Transitions

- 2026-12-06T12:09:09.708918+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T12:18:09.465086+00:00 active -> completed by agent-dev-20261204224355-fd84e4
