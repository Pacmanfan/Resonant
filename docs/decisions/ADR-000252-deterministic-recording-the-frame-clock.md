# ADR-000252: Deterministic recording: the frame clock, the reproduction record and the comparison of two runs

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-041
**Requirements:** `docs/requirements/automation.md` RES-DEMO-019.

**Builds on:**
- ADR-000246 (the demonstration standard: narration, pacing, voiced video);
- ADR-000245 (the Living Wave Engine: its playback advanced one frame at a
  time while frames are captured).

## Context

Prompt 29 asks that a recording reproduce the same demonstration from the same
configuration. It names fixed parameters, controlled seeds, deterministic
playback, stable camera keyframes, stable visualization settings and fixed
output timing. It asks for the application, solver and dataset versions to be
recorded and for any remaining nondeterminism to be documented. It also asks
that frame capture not rely only on the wall clock: a sequence slower than real
time must render offline without dropping scientific states.

What existed:
- Frames were taken by a 1/fps timer and stamped with the wall clock. A busy
  machine took fewer frames, about five a second at 1400 x 1200 under load.
- Narration holds and clip times followed the wall clock as well.
- Steps waited for events, never for fixed delays, and two runs from a clean
  start calculated the same values (RES-DEMO-005). Seeds were already part of
  the project data.
- The wave experiment's playback advanced by 1/fps per captured frame, but its
  frames were still placed at wall-clock times.

## Decision

**A second clock, chosen per run.** `DemoController` gets a recording clock:
`wall`, the default and unchanged, or `frames`. On the frame clock:
- the scheduler takes frame k at time k / fps, one frame at a time from the
  event loop, the next only when the previous one is saved;
- the run's time is the number of frames taken (`FrameClock` in
  `src/core/demo/Recording` counts whole frames, never accumulated seconds);
- narration start times, holds, delays, pauses, sound placement, subtitles and
  the video's frame list all read that one clock;
- the clock runs while a step is shown for a duration: a narration's hold, an
  animation segment playing, and the single frame every finished step owes;
- it stands still while a calculation runs or the presenter is awaited.

A slow machine therefore renders the same frames later, and a fast one renders
them sooner. Nothing is dropped and nothing is interpolated.

**Animations move with the frames.** Before each frame the scheduler advances,
by 1/fps:
- the wave experiment's segment (its existing `advance`);
- the phase animations of the acoustic and mechanical fields, which get the
  same frame lock (`setFrameLocked`, `advanceAnimation`) and start from phase
  zero.

Their own timers keep running and do nothing while locked.

**No live voice on the frame clock.** The run's pace is no longer the
listener's: the clips go into the video's sound track at their times on the
clock, and nothing is played aloud.

**A step's limit stays a wall-clock bound for failure.** Rendering a frame does
not count against it. On the frame clock an action advances only frame by
frame, so it cannot hang while frames are being taken.

**One record of what a run depends on.** The manifest gets a `reproduction`
entry, written once at the end of the run:
- the clock and the configuration, with the SHA-256 of the sequence and the
  profile as loaded;
- the application: version, Qt, compiler and the bundle's build record;
- the solver id and version of every result calculated during the run,
  collected from the results that the domain controllers and the wave
  experiment hold (each `SimulationResult` already carries them);
- the datasets read, with their SHA-256;
- every `seed` in the project's JSON, by its path;
- the camera after each step that moved it, and the visualization settings
  each step made;
- the timing, and the list of where another run can still differ.

On the frame clock each frame in `frames/frames.json` also carries its camera,
the SHA-256 of its pixels and the wave experiment's simulated time.

**A comparison that says what differs.** `compareRecordings` (core, Qt-free)
compares two manifests and frame indexes. The command line exposes it as
`--compare-demo-runs <first> <second>`. It compares:
- frames: count, times, steps, captions, views, camera, simulated time and
  pixel hashes;
- the reproduction record, except its timing;
- each step's outcome, result and narration.

It ignores dates and machine measurements: a fixed list of keys, including
`elapsedSeconds`, `solverSeconds` and `cellUpdatesPerSecond`. A frame without a
pixel hash is not shown to be the same.

**Tours start from the default layout**, like `--run-demo`, so their first
frames do not depend on the user's saved layout.

## Consequences

- Two runs of the same configuration from a fresh application are identical
  frame for frame, picture for picture and result for result on one machine
  and renderer. This is tested, with one run rendered slower than real time.
- Pictures may differ between machines, GPUs or drivers (antialiasing,
  rasterization), even when times, frames and results agree. This is stated,
  not hidden.
- On the frame clock a calculation's progress is not in the picture: the
  picture waits for the result. The wall-clock recording keeps showing it.
- An offline render takes as long as its frames take to draw and save. The
  command prints both durations.
- Nothing changes for a run without `--demo-clock frames`. The narration and
  voice interface (`RESONANT_NARRATION_COMMAND`, the cache) is untouched.

## Alternatives considered

- **Interpolating or dropping frames to keep real time**: rejected. It hides
  states the request says must not be dropped.
- **Recording the wall-clock run and retiming it afterwards**: rejected. The
  frames that a slow machine never took cannot be recovered.
- **A separate offline renderer**: rejected. A second rendering path would not
  be the application's own output, and Demo Studio's single path is the
  architectural rule (ADR-000246).
