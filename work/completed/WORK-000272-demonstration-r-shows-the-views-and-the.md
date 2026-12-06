# WORK-000272: Demonstration R shows the views and the field its narration describes

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-r-computing-with-req-auto-20261206-005.md
**Requirements:** RES-PHC-039, RES-PHC-049, RES-PHC-051
**Evidence:** VER-000277
**Test-Suites:** app
**Test-Run:** 20261206T050552-234493

## Scope

Found reviewing the recorded demonstration videos (REQ-CHAT-20261205-002). From its tenth step on,
Demonstration R (Computing With Waves) showed the full-wave field plane edge-on or nearly white, and
the Physical Computing Studio stayed on the design's JSON with an empty box, while the status said
"Ran operation: 4 view(s)". The band moving, the decoded result beside the digital a - b, and the
measured repeats were never seen. Once they were on screen, the views showed numbers the narration
contradicted.

Causes:
- A run plotted its views on the Studio's Run page, but nothing brought that page to the front:
  a demonstration's run and show steps left the Design page in front.
- Each field plane's colour scale was the largest |p| over its frames. On the plane through the
  mouths that is the point source's own cell, 132 Pa against 24 Pa for the 99.9th percentile, so
  the waves were drawn at a fifth of the scale or less: nearly white.
- The `pulse` step came before the `side` camera, so the pulse was seen edge-on from the face view.
  The two mouths (not part of the network's physicalRefs) stayed visible in front of the plane through
  them, and the grid lines crossed it.
- The weights plot's points lay on the range's ends and were cut in half by the frame.
- At the design's 200 Hz carrier, configuration A's two paths to cavity 2 add (+3.3 dB): the decoded
  result is 0.73 against the digital 0. The narration said the repeats "scatter around their mean"
  (they lie together near 0.69) and the conclusion that the network "computed a band filter and a
  cancellation". The reference study's own answer is that no configuration realizes either within
  the precision asked.

## Implementation

- src/app/PhysicalComputingPanel.cpp: a run with views and a chosen view bring the Run page (the plot)
  to the front.
- src/app/PhysicalComputingController.cpp/.h: `fieldScale(frames)`, the 99.9th percentile of |p| over a
  plane's frames (the source's cells saturate; the shader clamps), used by selectPlane; `fieldScale()`
  reports the current one.
- src/app/PlotWidget.cpp: a points-only curve of fewer than 100 values (weights, repeats) is drawn
  with 3.5 px points and widens the range by a twentieth on each side. Dense point series keep 2 px
  points and their range: 3.5 px made the lumped network's dotted curve a band hiding the full wave.
- demos/sequences/demo-r-computing-with-waves.json (34 to 38 steps):
  - `side` before `pulse`, front preset, no grid or axes, zoom 0.75;
  - mouths 1 and 4 hidden with the network (`scene.set`) and shown again with it;
  - `sync` starts at frame 40;
  - the narration of `weights`, `repeats`, `decoded`, `error` and `interpret` and the conclusion say
    what the views show and the study's answer (the cancellation is deepest at 379.5 Hz in A, -14.1 dB);
  - `repeats`, `decoded`, `error` and `interpret` have captions with provenance "computed" (the loader
    refuses numbers in an explanatory narration).
- demos/presenter_notes/demo-r-computing-with-waves.md: steps regenerated from the sequence (the same
  format, checked against HEAD's), and the study's answer under the story.
- demos/assets/demo-r-computing-with-waves/*: the preview recaptured at `sync` (it was taken at
  `propagate`: the Design page's JSON and the plane edge-on). docs/demos/DEMO_CATALOG.md regenerated;
  DEMONSTRATION_COVERAGE.md unchanged.

## Tests

- PhysicalComputingPanelTest.ARunsViewsAreOnScreen (new): with another page in front, a run's plot
  becomes visible, and so does a chosen view's.
- PhysicalComputingPanelTest.TheFieldsColourScaleIsNotSetByTheSourcesCells (new): fieldScale on
  synthetic frames (a source of 100 among 2000 ones gives 1), and on Demo R's recorded run the scale
  is below half the largest |p|, with at most 0.1 % of the samples above it. With the former largest-
  |p| rule both fail.
- R's views checked on 1920 x 1080 frames of its own steps: the pulse, the plane through the mouths
  at frame 20, the plane through the necks at frame 40, the transfer of configuration C, the repeats,
  the decoded result, the error, the overview.

## Test runs

- t2 20261206T050552-234493: PASS (core/unit cached from 20261206T041737-9539: the relinked binary is
  unchanged; app/gui, app/gui-demos and layering cached from 20261206T045546-193829).
- t2 20261206T045546-193829: BLOCKED only by core/unit STALE (an app header newer than the core test
  binary, which make does not relink); app/gui (315 cases), app/gui-demos (46) and the audits PASS.

## Regression impact and documentation

- The Run page, the colour scale and the plot's points are shared with Demonstration T and the
  Studio's other views (T is REQ-AUTO-20261206-007).
- RES-PHC-039, RES-PHC-049 and RES-PHC-051 amended; requirements.txt notes it.
- docs/computing/DEMO_R.md: the stages, the colour scale, the hidden mouths, what the panel shows and
  how well it computes.
- help/src/core-concepts/physical-computing.md: the field's colour scale and the Run page.

## Traceability

REQ-AUTO-20261206-005 -> RES-PHC-039, RES-PHC-049, RES-PHC-051 -> WORK-000272 -> evidence (pending)

## Transitions

- 2026-12-06T09:54:43.997032+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T10:06:32.673155+00:00 active -> completed by agent-dev-20261204224355-fd84e4
