# WORK-000071: Deterministic recording: the frame clock, the reproduction record and comparing two runs

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-7-4-deterministic-recording-th-req-chat-20261128-041.md
**Requirements:** RES-DEMO-019
**Decision:** ADR-000252
**Evidence:** VER-000077
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T141637-1784340

## Scope

Prompt 29, Part VII, 7.4 (deterministic recording) and 7.5 (frame accuracy):
the same demonstration from the same configuration gives the same recording;
frames follow the simulation's and the presentation's own time, not only the
wall clock; a sequence slower than real time renders offline without dropping
states; a controlled frame scheduler; the application, solver and dataset
versions recorded; the remaining nondeterminism documented.

## Implementation

- **Frame clock** (`src/core/demo/Recording`): `RecordingClock` (wall |
  frames) and `FrameClock` (whole frames counted; k / fps).
- **Frame scheduler** (`DemoController`, `--demo-clock frames`): one frame at
  a time from the event loop, the next one only when the previous one is
  saved. The run's time (`runSeconds()`) is the frame clock, which narration
  and sound times, holds, subtitles and the video's frame list all follow.
  - The clock runs while a step holds or an animation segment plays, and for
    the one frame each finished step owes (`nextAfterFrame`).
  - It stands still during calculations and presenter waits.
  - No live voice is played; rendering takes no time from a step's limit.
- **Frame-locked animations**: the wave experiment (existing `advance`); the
  acoustic and mechanical phase animations (`setFrameLocked`,
  `advanceAnimation`, from phase zero).
- **Reproduction record** (`DemoRun::reproduction`):
  - the clock and the configuration with its SHA-256s;
  - the application (version, Qt, compiler, build);
  - the solvers and versions of this run's results, with their backends;
  - the datasets with their SHA-256, the seeds in the project;
  - the camera keyframes, the visualization settings, the timing;
  - the nondeterminism statements.

  On the frame clock each frame also records its camera, the SHA-256 of its
  pixels and the simulated time shown.
- **Comparison** (`compareRecordings`, `--compare-demo-runs <first>
  <second>`): what differs between two run folders, with machine
  measurements excluded.
- Tours start from the default layout, like `--run-demo`.

## Tests

- `tests/core/test_demo_narration.cpp`:
  `DemoRecording.TheFrameClockCountsWholeFramesNotTheWallClock`,
  `TwoRecordingsAreComparedFrameByFrameAndResultByResult`,
  `WhatCannotBeComparedIsSaid`.
- `tests/app/test_demo_walkthrough.cpp`:
  `DemoWalkthroughTest.OnTheFrameClockTheSameConfigurationGivesTheSameFramesHoweverSlowlyTheyAreRendered`.
  The same narrated sequence (open, layout, camera, a calculation, an animated
  field) is recorded twice from a fresh window, the second time slower than
  real time. The test checks:
  - identical frames, pictures, results and narration times;
  - frame k at k / 8 s;
  - instant steps in exactly one frame;
  - the calculation taking no clock time;
  - the animation moving per frame;
  - the reproduction record.

## Regression impact and documentation

- The wall clock stays the default and its frames gain only a `camera` field.
  The narration and voice interface is unchanged.
- Documentation: RES-DEMO-019; `docs/demos/VIDEO_PRODUCTION_GUIDE.md`
  ("Deterministic recording"), `DEMO_SYSTEM_ARCHITECTURE.md`,
  `help/src/ui/demo-studio.md`; `IMPLEMENTATION_STATUS.md`.
- Limits, stated there:
  - pictures were shown to be identical on one machine and renderer, not
    across machines or GPUs;
  - an offline render takes as long as its frames take;
  - a calculation's progress is not in the picture on the frame clock;
  - the first frame shows the window as the run found it.

## Traceability

REQ-CHAT-20261128-041 -> RES-DEMO-019 -> ADR-000252 -> WORK-000071 -> VER-000077

## Transitions

- 2026-11-29T16:12:58.196528+00:00 created in active by agent-dev-20261128230635-217366
- 2026-11-29T19:28:12.271521+00:00 active -> completed by agent-dev-20261128230635-217366
