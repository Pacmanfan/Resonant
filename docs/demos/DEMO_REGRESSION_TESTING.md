# Demo Studio regression testing

**Request:** REQ-CHAT-20261128-056 (Prompt 29 step 24, Part XIV). **Requirements:** RES-DEMO-005,
RES-DEMO-009, RES-DEMO-020 (amended). **Tests:** `tests/app/test_demo_studio.cpp`,
`tests/app/test_demo_regression.cpp`, `tests/core/test_demo_recording_checks.cpp`, with the earlier
suites named below. **Benchmarks:** `tools/demo/benchmark_demonstrations.py`.

What each part of the testing plan is verified by. No earlier test was removed or loosened; the
per-demonstration case checks more than before.

## 14.1 Existing demonstrations

Every bundled demonstration runs from a clean application state in its own case,
`DemoStudioTest/EveryDemonstrationRunsFromACleanStateWithRealResults/<id>` (app/gui-demos):

| Item | How |
|---|---|
| Initialization | a new main window per case; the run's validation before it starts (`run.validation`) |
| Execution | the run completes and every step is done |
| Step progression | each step begins only after the one before it finished, in order (the `stepStarted` / `stepFinished` events alternate, index by index) |
| Screenshots | every `capture` step's image is in the run folder at the size the manifest records |
| Manifest generation | the manifest is written, names the demonstration, lists every step of the sequence in order, records the project's SHA-256, and every verification criterion passed |
| Stop and restart | `DemoRegressionTest/EveryDemonstrationStopsRestartsAndGivesTheLayoutBack/<id>` (app/gui): stopped as its second step begins, the run is cancelled, nothing after the stop runs, no calculation is left running, the manifest says cancelled; restarted, it begins at its first step; stopped again, no calculation is left running 10 s later. Demonstration I is restarted too: the struck bell's calculation, which opening its project starts, stops within a moment of a cancellation (REQ-CHAT-20261204-009) |
| Failure handling | `DemoStudioTest.AFailingSimulationFailsItsStepAndATimeLimitIsEnforced`, `AFailureKeepsItsContextLeavesTheApplicationSafeAndAllowsARestart`, the per-demonstration "a step on a missing ... fails" tests |
| Presenter mode | every demonstration is stopped and restarted in presenter mode, which gives the layout back afterwards (the case above); `DemoStudioTest.PresenterModeHidesAndRestoresTheLayoutAndKeepsTheProject` |

## 14.2 New demonstrations

The same per-demonstration cases cover every demonstration added since A-H (I to V) - a new one gets
its case by itself.

| Item | How |
|---|---|
| Each required physical calculation runs | every calculating step (`stepCalculation`: the `run` kinds, workflows, Python, experiment data, the wave experiment, the bell, the pendulum) is done and has recorded its result when it finishes |
| Visualization states reference valid data | checked before every run by `DemoValidation` (step dependencies and visualization), which refuses to start otherwise; `VisualizationChoreographyTest.WhatWouldChangeTheDataOrDisagreeIsRefused` |
| Steps do not advance prematurely | the event order above; a step that waits for a calculation finishes after it (`PresentationTimelineTest.PacesWaitForThePresenterAConditionAndTheCalculations`) |

## 14.3 Camera

| Item | Test |
|---|---|
| Keyframe interpolation | `DemoCamera.EasingsRestAtTheirEndsAndInterpolationTakesTheShortWay`, `KeyframesCarryEveryFieldTheirTransitionAndEasing` |
| Camera paths | `DemoCamera.PathsAreFollowedWhileTheirFocalTargetIsKept`, `CameraPath.PosesBlendTheShortWayAndPathsRestAtTheirKeys` |
| Transitions | `DemoCamera.KeyframesCarryEveryFieldTheirTransitionAndEasing` (cut, ease, fly) |
| Bookmarks | `DemoCamera.BookmarksFrameTheirSubjectInAnySceneAndAreReusable`, `DemoCameraTest.DemoStudioMovesToBookmarksAndSavesTheUsersOwnViews` |
| Focus targets | `DemoCameraTest.AFocusOnTheFieldsPeakFindsTheFieldTheViewportShows` |
| Clipping | `DemoCamera.SafetyKeepsTheEyeOutOfSolidsAndTheZoomWithinItsLimits` (the near plane), the near plane carried by keyframes and bookmarks |
| Camera restoration | `DemoCameraTest.AnUnsafeShotFailsItsStepAndLeavesTheCameraWhereItWas`; a saved bookmark gives back its pose exactly |

## 14.4 Recording

| Item | Test |
|---|---|
| Initialization, frame scheduling, simulation-time synchronization | `DemoRecording.TheFrameClockCountsWholeFramesNotTheWallClock`, `DemoWalkthroughTest.OnTheFrameClockTheSameConfigurationGivesTheSameFramesHoweverSlowlyTheyAreRendered`, `LivingWaveEngineUi.ThePlaybackLineStatesTheTrueRateAndARecordingFollowsTheVideoClock` |
| Frame capture | the frame index checked for missing, repeated, misplaced and off-clock frames (`checkFrameIndex`, `DemoRecordingChecks.*`), recorded in every run's manifest (`frames.check`) |
| Encoding, output validation | the video's own streams checked by ffprobe: codec, size, rate, duration, a sound track as planned, and now its frame count against the plan (missing or repeated frames) |
| Audio synchronization | the sound track as long as the picture, within a frame and 0.1 s |
| Cancellation, recovery | `DemoWalkthroughTest.AMissingEncoderIsReportedAndTheFramesAreKept`; a stopped encoding removes its partial file |
| Rendering artifacts | no frame of one colour (`DemoRegressionTest.ABundledDemonstrationRecordedTwiceIsReproducedFrameByFrame`) |

## 14.5 Reproducibility

A comparison of two recordings (`compareRecordings`, `--compare-demo-runs`) now classes every
difference: **scientific** (configuration, versions, solvers, datasets, seeds, the steps' outcomes,
results, captions, narration and sounds, the simulated instant a frame shows), **presentation** (the
clock, the camera, the visualization settings, frame times, steps, views and callouts, the video's
properties) or **rendering** (the pixels of a frame only). A recording whose only differences are
rendering ones is scientifically reproduced with an acceptable rendering variation; a scientific
difference never is. `DemoRegressionTest.ABundledDemonstrationRecordedTwiceIsReproducedFrameByFrame`
records demonstration C twice on the frame clock and compares them.

## 14.6 Performance

`tools/demo/benchmark_demonstrations.py` runs the configurations below once each and reports what the
runs recorded about themselves (step durations, drawing time per frame, encoding time) and the peak
memory of the process. The numbers are one machine's, once.

| Configuration | What it measures |
|---|---|
| interactive | demonstration B unattended: each step's duration is what a presenter waits after **Next** |
| unattended | demonstration D unattended from a clean state, start to end |
| layers | demonstration B (two field layers, wavefronts, a wipe comparison) at 10 frames per second on the frame clock: drawing and saving each frame |
| high-res | demonstration D recorded with the `high-resolution` profile (3840 x 2160) at 5 frames per second, encoder effort `veryfast` |
| long | demonstration N recorded with the `preview` profile (1280 x 720, 15 frames per second, wall clock) for its whole narrated length |

    python3 tools/demo/benchmark_demonstrations.py --resonant build/debug/src/main/resonant --output <folder>

Measured on 2026-12-04: Intel Core Ultra 7 255H, 16 logical cores, 30.7 GB, Linux 7.0.0; an X virtual
frame buffer (Xvfb) with Mesa llvmpipe (software OpenGL); the build/debug tree; load average 15.7 from
other agents' builds and tests when the runs began. Each configuration ran once.

| Configuration | Demonstration | Status | Wall s | Peak memory MB | Step s (median / max, slowest) | Frames | Drawing ms (mean / max) | Frames drawn per s | Video | Encoding s (video s per s) |
|---|---|---|---|---|---|---|---|---|---|---|
| interactive | demo-b-acoustic-focusing | completed | 6.0 | 400 | 0.005 / 2.03 (compare) | - | - | - | - | - |
| unattended | demo-d-mechanical-resonance | completed | 9.4 | 382 | 0.014 / 6.0 (orbit-mode1) | - | - | - | - | - |
| layers | demo-b-acoustic-focusing | completed | 13.0 | 398 | 0.005 / 4.08 (compare) | 64 | 117.0 / 203.0 | 8.5 | - | - |
| high-res | demo-d-mechanical-resonance | completed | 158.3 | 2977 | 13.004 / 23.16 (explain-resonance) | 286 | 256.1 / 374.7 | 3.9 | 3840 x 2160, 5.0 fps, 57.6 s | 17.0 (3.38) |
| long | demo-n-resonant-pendulum | completed | 238.3 | 447 | 10.866 / 17.02 (transfer) | 3196 | 49.2 / 454.6 | 20.3 | 1280 x 720, 15.0 fps, 215.7 s | 21.7 (9.92) |

How to read it:
- Peak memory is the process's maximum resident set size, from the operating system.
- In the two recorded runs a step lasts at least as long as its narration is held (the reading time,
  no voice), so their step times are pacing, not computation.
- Drawing is grabbing the window and saving the frame as a PNG; frames drawn per second is its
  reciprocal. At 4K a frame takes about 0.26 s, so a 4K recording is made slower than real time
  (the frame clock keeps its timing right).
- Encoding speed is seconds of video per second of encoding.
- The frame checks and the video's check passed in both recordings: every frame once, the picture's
  frame count as planned.
