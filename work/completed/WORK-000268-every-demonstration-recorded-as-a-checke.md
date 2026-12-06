# WORK-000268: Every demonstration recorded as a checked video

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-create-demo-videos-for-all-dem-req-chat-20261205-002.md
**Requirements:** RES-DEMO-020, RES-DEMO-022, RES-BELLDEMO-007, RES-REH-045
**Evidence:** VER-000285
**Test-Suites:** core, app, scripts
**Test-Run:** 20261206T085736-1195482

## Scope

The owner asked (chat, 2026-12-06 UTC) to "create demo videos for all demos": all 23 bundled
demonstrations (A-W) recorded with the application's own recorder (`--run-demo <id> --demo-video`,
the `standard` profile and the presentation package), each video checked by the application. The
videos are too large for the repository (`dist/demo-videos/`, gitignored).

Found while recording and reviewing the first takes:
- L and W failed: "the run exceeded its time budget of 600 s / 900 s". On the frame clock a 1920 x 1080
  frame took 70-230 ms to draw and save, so a recording runs about six times slower than real time, and
  the budget timer counted that time (it was exempt from a step's limit, not from the run's budget).
- I: at 1920 x 1080 the model's fidelity line ran under the instruments' table, the chain's last stage
  ("load") was hidden behind it, and the strike's label was cut off at the left edge (its box measured
  with the screen's font metrics was also narrower than its text).
- Every demonstration showing a panel (P, Q, S, U, K, ...): the narration was laid out over 80 % of the
  window and the panel beside the 3D view covered the end of every line; in a narrower box its head row
  ran together. The first recordings were stopped at 05:43 UTC and every demonstration is recorded again.
- S: its show steps report a layer, but the viewport shows only the grey plate (no wave, no cells) -
  recorded as REQ-AUTO-20261206-001 (BUG), outside this request: the plane datasets lie at z = 0 under
  the plate's top face and the cell grids in it.
- O: its view framed the whole scene from above - the incident wave's plane widened it and the wall hid
  the device below it - so no frame of the 3 min 19 s video showed the resonator or the cantilever.

## Implementation

- `src/app/DemoController.cpp` `frameTick()`: the run's budget timer is restored after each frame as the
  step's limit was (RES-DEMO-022, RES-DEMO-019).
- `src/app/BellPresentationController.*`, `src/app/PresentationOverlay.*`: `tableSize()` shared with
  `table()`; the instruments' rows apart from their painting; the header (title, chain, model lines,
  status) ends left of the table, the chain going on in a second row and the lines wrapping; in a view too
  narrow for both the table goes under the header; label boxes measured with the painter's metrics and
  moved inside the view with their leader; `drawnLayout()` records where the last paint put the text.
- `src/app/NarrationOverlay.*`, `forms/NarrationOverlay.ui`: the overlay lies along the bottom of the
  central view (four fifths of a wide one, nearly all of a narrow one), follows it and stays on top; its
  height is that of its wrapped lines; the demonstration, step and voice on their own row, the provenance
  and a wrapping caption on the next (RES-DEMO-013 "Placement").
- `demos/profiles/demo-o-energy-harvester.json`: an initial view of the device from below the wall
  (yaw -60, pitch -25, 0.3 m, chosen from three captured candidates).
- `tools/demo/record_videos.py` (new): records the catalog or named demonstrations with a profile and the
  package, `--jobs` at a time under virtual displays on free display numbers (displays 100-108 were held
  by other servers on this machine, and five first recordings failed on them), at `--nice`; recorded only
  with the application's "video checked" line; frames removed; `index.json` / `INDEX.md`; `--reindex`
  from the run manifests' checks; `--plan`.
- Requirements: RES-DEMO-019/022 (the budget on the frame clock), RES-DEMO-020 (every demonstration
  recorded), RES-BELLDEMO-007 (no text under the table or off the view), RES-REH-045 (O's view).
- Docs: `docs/demos/VIDEO_PRODUCTION_GUIDE.md` "Every demonstration", `docs/demos/DEMO_VIDEOS.md` (the
  recorded set, regenerated from the final index), the changelog, `IMPLEMENTATION_STATUS.md`, `docs/README.md`; the Electric Bell's help
  screenshot recaptured with the fixed layout.

## Tests

- `DemoStudioTest.OnTheFrameClockDrawingFramesTakesNoTimeFromTheBudget` (new): 20 frames each made
  150 ms slower complete within a 1.5 s budget; a calculation on the frame clock still fails a 0.3 s
  budget. Against the committed controller it fails ("the run exceeded its time budget of 1.5 s").
- `ElectricBellDemo.NoTextRunsUnderTheInstrumentsOrOffTheView` (new): every scene at 1920 x 1000,
  1920 x 1560 and 847 x 1281 - the header inside the picture and clear of the table; every label inside
  the view. With the former layout it fails in 14 scene-size cases (the header reached x = 1280 where the
  table began at 945-1220) and for 11 labels (one at x = -814).
- `ElectricBellDemo.EachSceneShowsItsKeyNumberLargeEnoughToRead`: now in a 1920 x 1080 window. The
  fixture's view between the docks was 320 px wide, narrower than the 432 px place it reads (it read out
  of the image), and a label kept inside the view landed in that place.
- `DemoWalkthroughTest.NoPanelCoversTheNarrationNorDoesTheNarrationCoverAPanel` (new): at 1920 x 1080 with
  the FPCM panel, with panels on both sides and with a panel shown during the narration, the box lies in
  the central view, meets no dock, is the widget at its ends and its lines do not meet. With the former
  placement it fails in all three cases.
- `python/tests/test_record_videos.py` (new, 7 cases): the catalog, free displays, the command, only the
  application's check counts, a recorded and a failed run with a stand-in application (frames removed,
  index, earlier rows kept), `--reindex`, refusals.

## Regression impact and documentation

- The budget change applies only on the frame clock; on the wall clock the budget is wall time as before.
- The bell's overlay keeps its look where it fitted; it changes where text collided.
- O's first frames now show the device; its steps and numbers are unchanged.

## Watching the recordings

Each video was watched against its narration (frames sampled during each line). Where the picture did not
show what was said, the demonstration was fixed under its own request, with a test that fails without the
fix, and recorded again:
- S: the plate only (REQ-AUTO-20261206-001).
- O: grey solids only (REQ-AUTO-20261206-004). Then each scene's line came before its view
  (REQ-AUTO-20261206-010).
- R: views edge-on or white and the design's text, with narration that contradicted the views
  (REQ-AUTO-20261206-005). Then the study's answer over an empty plot (REQ-AUTO-20261206-009).
- T: the design's text, PAPN-1 without its field, and its field playing too fast (REQ-AUTO-20261206-007).
- U: the network map without the field, the target or the membranes (REQ-AUTO-20261206-006).
- F: the designed focus dark on the scale of the elements' near field (REQ-AUTO-20261206-002).
- E: the wire framed and its 3D pattern filling the view (REQ-AUTO-20261206-003).
- The test orchestrator had reused cached core runs on demonstration changes (REQ-AUTO-20261206-008,
  process change, ADR-000335).

The demonstrations changed by those fixes have raised profile and sequence versions (DEMO_VERSIONING.md):
O, T and U at 2 (be288bf3), then O at 3 (REQ-AUTO-20261206-010); F and E at 3 / 4; R at 2.

## The recorded set

23 of 23 recorded and checked by the application (`dist/demo-videos/`, gitignored): 73 min 15 s, 499 MB,
H.264 1920 x 1080 at 30 frames a second with AAC sound. `docs/demos/DEMO_VIDEOS.md` lists each video, its
SHA-256, when it was recorded and the commit checked out in the recording checkout at that time (from its
reflog). The final takes of the demonstrations fixed after watching were recorded at 1042751a (E, F, R, T,
U) and fc174ff6 (O), and their frames were sampled during each line again.

Known limits, stated in `DEMO_VIDEOS.md`: the voice is synthetic; the workspace composition shows the
panels, so a demonstration whose steps do not frame its subject shows it small; G is partial (no antenna
model). The Adaptive Resonator panel still draws dashed curves as points (its view says so); changing it
would change another demonstration's stated limitation.

## Test runs

- t2 20261206T085736-1195482: PASS. core/unit, app/gui, app/gui-demos and scripts/unit CACHED on the binaries and inputs of
  t2 20261206T083054-1094971 (REQ-AUTO-20261206-010, PASS, core 2047 cases, GUI 321 + 46, run in full on
  this tree); the t0 audits run. `python/tests/test_record_videos.py`: 7 passed.
- Each fix found by watching has its own t2 and evidence (VER-000271 ... VER-000284).

## Traceability

REQ-CHAT-20261205-002 -> RES-DEMO-020, RES-DEMO-022, RES-BELLDEMO-007, RES-REH-045 -> WORK-000268 -> evidence (pending)

## Transitions

- 2026-12-06T04:23:09.787726+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T13:58:07.520218+00:00 active -> completed by agent-dev-20261204224355-fd84e4
