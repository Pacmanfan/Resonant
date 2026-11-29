# ADR-000250: The wave presentation follows the video's clock; calculations run ahead in the background; a session result cache

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261129-001 (the Living Wave Engine, faster)
**Requirements:** `docs/requirements/living_wave_engine.md` RES-LWE-007, RES-LWE-011,
RES-LWE-012, RES-LWE-014.

**Amends:** ADR-000245 decision 7 (a captured frame advanced the presentation
by exactly one frame's playback time).
**Builds on:** ADR-000246 (the demonstration standard: frames placed in the
video at the time they were captured).

## Context

The owner watched the narrated recording of Demo V and found it too slow:
11 min 27 s for about 2.2 minutes of speech. The run manifest showed why.

- The presentation was **frame-locked** while recording: each captured frame
  advanced it by 1/30 s of playback. The video, as the demonstration standard
  requires, places every frame at the time it was captured. Capturing a
  1920 x 1184 window with a ray-marched volume on the integrated GPU took 90 to
  490 ms per frame (3 to 11 frames per second), so a segment written as 7 s
  lasted 31 to 66 s in the video, and the overlay's "1 s shows 28.0 µs (×1)"
  was wrong by the same factor.
- With `RESONANT_WAVE_PLAYBACK_SCALE=4` the cut ran 3 min 17 s, the pace the
  owner then asked for, but the overlay still said ×1: the line printed the
  free-play rate, not the rate of the segment being played, and not the
  scale.
- The demonstration began with a 27 to 40 s progress bar: nothing could be
  shown before both configurations were calculated.
- One segment (`approach`) played simulated time backwards, because the
  previous segment ended at a fixed fraction of the run that lay beyond the
  arrival event the next one started from.

## Decision

1. **A recording advances the presentation by the time between its captured
   frames**, the time the video holds each frame. The presentation's clock is
   then the video's clock: a segment of 10 s lasts 10 s in the video, and the
   rate the overlay states is the rate the viewer sees. A slow capture gives
   fewer distinct frames, not a slower wave, which is the demonstration
   standard's rule for everything else in a recording. Frame-exact offline
   rendering, independent of capture speed, is the controlled frame scheduler
   of REQ-CHAT-20261128-041, not this decision.

2. **The playback line states the true rate.** During a segment it is the
   segment's simulated span over its playback duration (the demonstration
   tempo included); in free play the nominal rate times the speed; "stands
   still" when only the camera moves; "paused" when nothing runs. It also
   gives the slow-motion factor against real time. The demonstration tempo
   (`RESONANT_WAVE_PLAYBACK_SCALE`) stays a documented setting and is part of
   the stated rate and of the report.

3. **Calculations run ahead.** The configuration shown first (the engineered
   one) is queued first. `prepare` accepts `wait: false`: the jobs start and
   the step ends. `await` (optionally naming configurations) ends when those
   configurations have results and records each one's origin; while it waits
   the overlay says what it waits for. `move` eases the camera over the scene
   for a number of seconds without any result, so the opening of a
   demonstration can show the set-up while the solver works. The material
   display levels of all configurations are recomputed on one scale whenever
   a later configuration raises the largest contrast, so the finishing order
   does not change the picture.

4. **A result cache of the session.** Each completed calculation is kept,
   keyed by a hash of the serialized project with the configuration applied
   (without its name and modification time), the frequency scale, the
   requested backend and the application's version and build. `prepare`
   adopts a kept result whose key matches instead of calculating; at most four
   are kept (about 0.5 GB each for LWE-1 at full resolution). Each slot keeps
   its origin: computed in this run (when, solver seconds, backend) or loaded
   from the cache (the key, when it was computed). The overlay shows the
   origin in every mode, the panel and the report carry it, and an `await`
   step writes it into the run manifest. `prepare` with `cache: false`
   refuses the cache. Nothing is written to disk: a result that outlives the
   application would need its own format and checks, and the background
   calculation already removes the wait for a run of the bundled study on
   this hardware.

5. **The sequence is re-paced** to the tempo of the 4x cut: both
   calculations start with the opening, the narration runs during the
   motion, segments last about as long as their narration, and `play`
   refuses a segment that runs backwards unless it says `backwards`.

## Consequences

- A recording made on a slower machine shows the same video length and the
  same stated rates with fewer distinct frames.
- A repeated demonstration in the same session starts its presentation at
  once, and says that its results were loaded from the cache.
- The opening narration describes a calculation that runs while it is
  spoken; on a machine without CUDA the `await` step waits, visibly, for the
  engineered configuration.
- Tests that count calculations clear the cache first
  (`WaveAnimationController::clearResultCache`).

## Alternatives rejected

- **Keep frame-locking and relabel**: the true rate would depend on the
  capture speed of each frame, known only after the frame is written.
- **A disk cache of FdtdResult**: about 1 GB for LWE-1, a second serializer
  of the solver's records, and a result whose build and inputs would need
  checking on every load; not needed for the stated problem.
- **Precomputed results shipped with the demonstration**: contradicts the
  standard (everything shown is calculated by the application while it
  runs).
