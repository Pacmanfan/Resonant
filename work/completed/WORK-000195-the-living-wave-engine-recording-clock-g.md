# WORK-000195: The Living Wave Engine recording-clock GUI test waits for the segment's own end instead of wall-clock sleeps

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-02-a-living-wave-engine-gui-test--req-chat-20261202-005.md
**Requirements:** RES-LWE-007
**Decision:** ADR-000250
**Evidence:** VER-000196
**Test-Suites:** app
**Test-Run:** 20261203T193829-1354467

## Scope

REQ-CHAT-20261202-005 (BUG): `LivingWaveEngineUi.ThePlaybackLineStatesTheTrueRateAndARecordingFollowsTheVideoClock` (from 5780902) was reported FLAKY at load 45 and above. Root cause, in the test: it started a 1 s segment on the recording clock, waited 250 ms by wall clock, took one frame, and only then created the `segmentFinished` spy. When the 250 ms wait stretched past 1 s on a loaded machine, that first frame already ended the segment, the spy never saw the signal, and the second wait (`ceil((1 - upper) * 1000) + 20` ms, negative by then) checked `finished.count() == 1` and failed. The application behaved as specified.

While making the test exact, one imprecision in the application turned up: `advanceToFrame()` read the clock and then restarted it, so the time between the two calls was lost at every frame (normally tens of nanoseconds; under load, as long as the thread was held up between the two calls). Not the cause of the reported failure, but it made the frames' times add up to slightly less than the recording's wall-clock time, which an exact lower bound in the test would catch. Fixed in the application.

## Implementation

- `src/app/WaveAnimationController.cpp`, `.h`: a recording's frame is measured from the previous frame's reading of one running clock (`frameMark_`), not by reading and restarting it, so the frames' times add up to exactly the wall-clock time since the segment or playback began. Every former restart of the clock goes through `restartClock()`, which also resets the mark. No other behaviour changes: free play's timer step is unchanged (capped at 0.1 s), and a recording's frame is still uncapped.
- `tests/app/test_living_wave_engine_ui.cpp`: the recording part of the case creates the `segmentFinished` spy before the segment starts and takes frames until the segment reports its own end (at most 1000 frames). Two clocks bracket the segment's: one started before `playSegment`, one after it, so at every frame the playback time shown lies between their readings (capped at the segment's end), never runs back, and the segment has ended exactly when at least its 1 s has passed (not before it, and at the first frame after it). These bounds hold whatever the machine's load; the 150 ms between frames is a frame interval (longer than free play's 0.1 s step, so the lower bound also shows a recording's frame is not capped), not a synchronisation. After the end, a further frame moves nothing and ends nothing again.

## Tests

- The changed case above; the rest of the case (the rate the playback line states, camera-only segments, free play, backwards segments) is unchanged and has no wall-clock dependence. Run in the t2 linked as **Test-Run:** (20261203T193829-1354467: PASS, 14 groups, core 1717 and app 230 cases, the case passed in its shard and was not FLAKY).
- Starvation check (scratch, not committed): the case run repeatedly while its process was frozen with SIGSTOP/SIGCONT at random moments for 0.2 to 1.4 s, which is what a loaded scheduler does to it, without adding load. The case as it was (compiled from HEAD into a scratch binary): 5 of 15 repeats failed, every one at the `finished.count() == 1` check, the failure reported in the request (177 freezes, 139 s frozen). The fixed case: 40 of 40 passed (427 freezes, 344 s frozen).
- Under load: the fixed case with `--gtest_repeat=100` while this request's own t2 run (build and sharded suites) and the other tracks kept the machine busy: 100 of 100 passed; one-minute load 24 to 36 on 16 cores (31 samples, median 31), the case taking 2.4 to 6.8 s (median 3.7 s).

## Regression impact and documentation

- Recordings of the Living Wave Engine (Demo V) now advance by exactly the time between captured frames; before, each frame lost the time between reading and restarting the clock (normally negligible). Nothing else uses the change: `advance()`, free play and the frame-clocked scheduler (`DemoController`, RES-DEMO-019) are unchanged.
- Docs: RES-LWE-007 in `docs/requirements/living_wave_engine.md` states that the frames' times add up exactly and how the test verifies it independently of load. No ADR: ADR-000250's decision (a recording follows the video's clock) stands; this makes it exact. `docs/demos/LIVING_WAVE_ENGINE.md` already describes the behaviour.

## Traceability

REQ-CHAT-20261202-005 -> RES-LWE-007 (ADR-000250) -> WORK-000195 -> VER-000196

## Transitions

- 2026-12-04T00:29:24.707771+00:00 created in active by agent-dev-20261203192636-19dd9d
- 2026-12-04T00:56:15.014484+00:00 active -> completed by agent-dev-20261203192636-19dd9d
