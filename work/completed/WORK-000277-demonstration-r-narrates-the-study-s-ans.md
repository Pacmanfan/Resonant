# WORK-000277: Demonstration R narrates the study's answer over the configurations' comparison

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-r-computing-with-req-auto-20261206-009.md
**Requirements:** RES-PHC-051, RES-PHC-039
**Evidence:** VER-000282
**Test-Suites:** core, app
**Test-Run:** 20261206T073436-833102

## Scope

Found reviewing R's re-recorded video (run demo-r-computing-with-waves-20261206T103742Z, 230 s):
Demonstration R narrates the reference study's answer ("no configuration reaches the precision asked;
the cancellation is deepest at 380 hertz") over a plot showing "No data". The study run before it has
no view ("Ran study: 0 view(s)") and clears the plot.

Found doing it: the comparison's precision view describes the tolerance as dashed, and the Physical
Computing Studio drew every dashed curve as points (nine kinds of view: the tolerance, the decoded
values' bounds, the digital reference R's narration calls "the red line", the lumped network beside
the full wave, the mean +- 2 sigma, ...). With the comparison drawn, configuration B's error, at the
top of the range, lay under the plot's legend.

## Implementation

- `demos/sequences/demo-r-computing-with-waves.json` (38 to 40 steps): after the study, `compare`
  runs the cancellation (a = b = 0.5, output cavity 2) on configurations A, B and C, captioned as
  computed, and `compare-precision` shows each configuration's error against the tolerance; both
  narrated (the three configurations; each error far above the dashed tolerance). The interpretation
  is then said over that view. `sequenceVersion` and `profileVersion` raised to 2 (DEMO_VERSIONING:
  R's sequence also changed in 9cde2942 without them).
- `src/app/PlotWidget.{h,cpp}`: a curve style (line, points, dashed); the former bool overload kept for
  the other panels. A dashed curve of one sample is drawn as its point. The legend goes to the corner
  that covers no value (top right first); when every corner covers one and the plot is tall enough,
  the range is raised at the top below the legend's band; `legendCoveredSamples()` reports it.
- `src/app/PhysicalComputingPanel.cpp`: a view's `dashed` curves are dashed lines.
- Presenter notes, assets (preview at `sync`), catalog and coverage regenerated.
- RES-PHC-039 (the Studio's curves and legend) and RES-PHC-051 (R's interpretation over the
  comparison) amended; `docs/computing/DEMO_R.md` and the help page updated.

## Tests

- `PhysicalComputingPanelTest.AComparisonShowsEachConfigurationsErrorAgainstTheDashedTolerance`
  (new): RAPN-1's cancellation compared on A, B, C; the precision view's metric (points) above ten
  times the tolerance for each, the tolerance 0.05 dashed; in the panel's picture the tolerance's row
  holds more than a quarter of the plot's width in its colour. With dashed curves drawn as points it
  fails (24 of 628 pixels).
- `PhysicalComputingPanelTest.ThePlotsLegendCoversNoValue` (new): at R's plot size the comparison's
  values and values in every corner are clear of the legend; a plot too short keeps its range. With
  the legend always top right it fails (1 and 2 values covered).
- R's runner and stop/restart cases, `PhysicalComputingPanelTest.*`, the adaptive, programmable,
  FPCM, EM and analytical-render panels' plot tests, `DemoNarration.*`, `DemoLibrary*.*` pass.
- R's views checked on 1920 x 1080 frames of its own steps: the cavity's lumped network, the
  decoded view's digital reference and the repeats' bounds dashed; at the interpretation the
  precision view, the three errors clear of the legend above the dashed tolerance.

## Regression impact and documentation

- Every Physical Computing Studio view with a dashed curve now draws it dashed (R's and T's videos
  show them as points: both are recorded again under REQ-CHAT-20261205-002).
- The legend placement applies to every PlotWidget: a plot whose top right corner covers no value is
  drawn as before; others move the legend or raise the top of the range. The adaptive panel still
  draws its dashed curves as points and says so in its note (its demonstration's stated limitation);
  not changed here.
- RES-PHC-039 and RES-PHC-051 amended; DEMO_R.md, the help page, presenter notes, catalog, coverage.

## Test runs

- t2 20261206T073436-833102: PASS (app/gui 321 cases, app/gui-demos 46, audits, layering). core/unit was
  CACHED from 20261206T064929-656916 (its inputs omit demos/**, REQ-AUTO-20261206-008): `DemoNarration.*`
  and `DemoLibrary*.*` (12 cases) were run directly on R's final sequence: PASS (a first run had found the
  compare step's narration without a caption, fixed).

## Traceability

REQ-AUTO-20261206-009 -> RES-PHC-051, RES-PHC-039 -> WORK-000277 -> evidence (pending)

## Transitions

- 2026-12-06T12:34:12.952423+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T12:42:30.852169+00:00 active -> completed by agent-dev-20261204224355-fd84e4
