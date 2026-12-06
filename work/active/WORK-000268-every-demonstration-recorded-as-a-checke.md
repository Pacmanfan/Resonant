# WORK-000268: Every demonstration recorded as a checked video

**Status:** active
**Type:** feature
**Request:** requests/processing/2026-12-05-create-demo-videos-for-all-dem-req-chat-20261205-002.md
**Requirements:** RES-DEMO-020, RES-DEMO-022, RES-BELLDEMO-007, RES-REH-045
**Evidence:** pending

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
  recorded set), the changelog, `IMPLEMENTATION_STATUS.md`, `docs/README.md`; the Electric Bell's help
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

## Traceability

REQ-CHAT-20261205-002 -> RES-DEMO-020, RES-DEMO-022, RES-BELLDEMO-007, RES-REH-045 -> WORK-000268 -> evidence (pending)

## Transitions

- 2026-12-06T04:23:09.787726+00:00 created in active by agent-dev-20261204224355-fd84e4
