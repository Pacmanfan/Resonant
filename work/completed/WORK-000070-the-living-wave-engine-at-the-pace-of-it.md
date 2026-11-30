# WORK-000070: The Living Wave Engine at the pace of its video: background calculation, a true playback rate, a faster demonstration

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-29-the-living-wave-engine-demo-is-req-chat-20261129-001.md
**Requirements:** RES-LWE-007, RES-LWE-011, RES-LWE-012, RES-LWE-014
**Decision:** ADR-000250
**Evidence:** VER-000070
**Test-Suites:** app, core
**Test-Run:** 20261129T121724-755495

## Scope

The owner found the narrated recording of Demo V too slow (11 min 27 s for
about 2.2 minutes of speech) and chose the pace of the 4x cut (3 min 17 s),
which still opened with a progress bar and labelled its playback "x1". This
work removes the wait, makes the playback label true and re-paces the
demonstration to that tempo.

Diagnosis (from the run manifests): the presentation advanced 1/30 s of
playback per captured frame while the video, as the demonstration standard
requires, held each frame for its real capture time (90 to 490 ms at 1080p on
the integrated GPU), so segments lasted 4 to 12 times longer than written and
the overlay's rate was wrong by the same factor; the overlay printed the
free-play rate, not the segment's rate or the tempo; the opening waited for
both calculations; the `approach` segment played simulated time backwards.

## Implementation

- `src/app/WaveAnimationController.h/.cpp`: `advanceToFrame()` moves the
  presentation by the wall-clock time since the previous captured frame (the
  video's clock); `playbackRate()`/`playbackText()` state the true rate (the
  segment's span over its duration with the tempo, free play's nominal rate
  times the speed, "stands still", the slow-motion factor), shown in the
  overlay and the report; the configuration shown first is calculated first;
  `prepare` takes `wait` and `cache`; new demonstration operations `await`
  (named configurations, records origins, a waiting notice over the scene)
  and `move` (camera only, no result needed); `play` refuses a backwards span
  unless `backwards`; a session result cache keyed by the SHA-256 of the
  configured project, frequency scale, backend request, version and build
  (at most four entries) with an `Origin` per slot shown in the overlay of
  every mode, the panel, the report and `origins()`; material display levels
  re-scaled to one contrast whatever order the configurations finish in.
- `src/app/DemoController.cpp`: `captureFrame` calls `advanceToFrame()`;
  `beginAnimate` waits for `awaitFinished` on `await` and records the origins
  of `prepare`/`await`; `stop()` ends a segment step at once; `finishRun`
  cancels a background wave calculation of a run that did not complete.
- `src/app/WaveAnimationPanel.cpp`: the origin of each configuration in the
  measured text.
- `src/core/demo/Demo.cpp`: the action list's comment names the new operations.
- `demos/sequences/demo-v-living-wave-engine.json` (sequence version 2),
  profile, presenter notes, `demos/manifest.json`: both calculations start
  after the opening (engineered first) while the camera glides over the
  set-up for 16.5 s with a new narration line; `await` before the first
  result and before the field; segments as long as their narration (v1 and
  4x-cut durations against the new ones in `docs/demos/LIVING_WAVE_ENGINE.md`);
  `generation` ends at 10 % of the run and `approach` runs from there to the
  entry arrival (no longer backwards).

## Tests

- `LivingWaveEngineUi.ThePlaybackLineStatesTheTrueRateAndARecordingFollowsTheVideoClock`
  (segment rate, tempo, camera-only, free play, the recording clock against
  wall-clock bounds, the backwards refusal).
- `LivingWaveEngineUi.ADemonstrationCalculatesInTheBackgroundAndAwaitsOnlyWhatItNeeds`
  (move before any result, prepare without waiting with the engineered
  configuration first, await of one and of all, origins, one material scale).
- `LivingWaveEngineUi.ARepeatedCalculationOfTheSameConfigurationIsLoadedFromTheCacheAndSaysSo`
  (the same result object, its origin text and key, report and panel, a
  different key after a change, back from the cache after undo, `cache: false`).
- Updated: the demonstration test checks the background start, the origins
  recorded by `ready`/`all-ready` and that no segment runs backwards; the stop
  test clears the cache and waits for the cancelled job; the stale-results
  test turns the cache off where it expects a calculation.
- Full-resolution narrated recording with the new sequence (trial): 2 min 55 s,
  every step done, the engineered result computed in this run 14.9 s on CUDA,
  the overlay's rate equal to each segment's span over its duration.

## Regression impact and documentation

- Recordings of every demonstration: only the wave presentation's advance per
  frame changed; other demonstrations have no `animate` step. The demo,
  narration and walk-through suites run every bundled demonstration.
- Documentation: `docs/requirements/living_wave_engine.md` (RES-LWE-007, -011,
  -012 extended, -014 new), ADR-000250 (amends ADR-000245 decision 7),
  `docs/demos/LIVING_WAVE_ENGINE.md` (background calculation, cache,
  recording clock, pacing table), `docs/demos/DEMO_SEQUENCE_FORMAT.md`,
  `docs/demos/VIDEO_PRODUCTION_GUIDE.md`, `docs/demos/DEMO_CATALOG.md`, the help
  page `help/src/acoustics/living-wave-engine.md`, `IMPLEMENTATION_STATUS.md`,
  `DECISIONS.md`, `docs/README.md`, the requirements and decisions manifests.
- Limitations kept: a recording is as smooth as the machine captures (3 to 11
  frames per second at 1080p here); frame-exact offline rendering is
  REQ-CHAT-20261128-041. The cache is in memory only.

## Traceability

REQ-CHAT-20261129-001 -> RES-LWE-007, RES-LWE-011, RES-LWE-012, RES-LWE-014 -> WORK-000070 -> evidence (pending)

## Transitions

- 2026-11-29T15:54:32.109689+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-29T17:35:34.830741+00:00 active -> completed by agent-dev-20261128230417-d19bcd
