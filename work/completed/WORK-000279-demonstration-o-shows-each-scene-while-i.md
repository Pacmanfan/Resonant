# WORK-000279: Demonstration O shows each scene while its line is spoken

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-o-the-resonant-e-req-auto-20261206-010.md
**Requirements:** RES-REH-045
**Evidence:** VER-000284
**Test-Suites:** core, app
**Test-Run:** 20261206T083054-1094971

## Scope

Found watching the video of Demonstration O recorded after REQ-AUTO-20261206-004's fix
(`dist/demo-videos/runs/demo-o-energy-harvester-20261206T124547Z`). A narrated step's line plays while
the step runs, and the unnarrated steps after it run once the line has ended. O's scene steps came
before the steps that set their view:
- scene 2: "the incident and reflected waves form a standing wave in front of the wall" played over the
  grey cavity (0:36-0:45); the solids were hidden and the camera turned side-on after the line, and the
  standing wave was on screen for under a second before the channel replaced it;
- scene 3: the channel's line played before the camera drew back to the whole channel;
- scene 4: "the stiffness now changes through the thickness" played over the channel's distant view;
- scene 5: "the beam bends in its first mode" played over the previous 6 mm close-up, which showed only
  the arrows' stems.

## Implementation

- `demos/sequences/demo-o-energy-harvester.json` (sequence version 3; profile version 3): the steps
  that hide the wall, neck, cavity, piezoelectric layer and substrate and the side-on camera come before
  `conventional-scene`; `engineered-camera` before `engineered`, `architected-camera` before
  `architected-scene`, `mode-camera` before `mode-scene`. No step, line or caption changed; 42 steps.
- Assets regenerated (`--demo-assets`, preview at `conventional-shot`: the preview and thumbnail are
  unchanged, the state at that capture is the same), the catalog regenerated.
- RES-REH-045 amended; `docs/demos/ENERGY_HARVESTER_DEMO.md` (Steps for authors).

## Tests

- `DemoCamera.DemonstrationOSetsEachScenesViewBeforeItsLine` (new, core): every narrated
  `harvester.scene` step of O is followed by no camera move or visibility change before its scene's
  capture; four scenes. Against the former order it fails with all nine misplaced steps.
- O's four narrated scenes captured at 1920 x 1080 in the new order (`tmp/upto.py`): the standing wave
  and cutaway side-on with the solids hidden, the whole channel, the graded layers close, the magnified
  bending beam, each on screen when its step runs.

## Regression impact and documentation

- Only O's step order; its results are unchanged (`results.json` differs in run times and hashes).
- O's video is recorded again under REQ-CHAT-20261205-002.
- A scan of every sequence for view changes after a narrated line found others, but in those the moved
  view stays on screen during the next line (the earlier takes were watched); O's is the case where the
  view arrives after its line and is replaced before the next.

## Test runs

- t2 20261206T083054-1094971: PASS. core/unit 2047 cases, app/gui 321, app/gui-demos 46, run (not CACHED: the demonstration's
  files are inputs of both suites since REQ-AUTO-20261206-008), the t0 audits and layering.

## Traceability

REQ-AUTO-20261206-010 -> RES-REH-045 -> WORK-000279 -> evidence (pending)

## Transitions

- 2026-12-06T13:30:17.519544+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T13:43:07.169805+00:00 active -> completed by agent-dev-20261204224355-fd84e4
