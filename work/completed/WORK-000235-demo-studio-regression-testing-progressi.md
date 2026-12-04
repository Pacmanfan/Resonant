# WORK-000235: Demo Studio regression testing: progression, stop and restart, recording checks, reproducibility classes, benchmarks

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xiv-testing-expand-existi-req-chat-20261128-056.md
**Requirements:** RES-DEMO-005, RES-DEMO-009, RES-DEMO-020
**Evidence:** VER-000237
**Test-Suites:** core, app

## Scope

Prompt 29 step 24 (Part XIV, testing): expand the Demo Studio tests without discarding or weakening
any - existing demonstrations from a clean state (initialization, execution, step progression,
screenshots, manifest, stop and restart, failure handling, presenter mode), new demonstrations
(their calculations run, visualization states reference valid data, no premature advance), camera,
recording (and the exported video: duration, resolution, rate, encoding, synchronization, missing or
duplicated frames, rendering artifacts), reproducibility (scientific against rendering differences)
and performance (benchmarks with the hardware stated). No architecture change: no ADR.

### Audit: what existed and what was added

| Item | Before | Now |
|---|---|---|
| 14.1 initialization, execution | one case per bundled demonstration (REQ-CHAT-20261204-002): completes, every step done, manifest written, project SHA-256 | kept |
| 14.1 step progression | none per demonstration | each step begins after the one before finished, in order (event order), in every demonstration's case |
| 14.1 screenshots, manifest | `ACaptureWritesTheImageAndItsAnnotatedCopy` (one sequence) | every capture step's image at its recorded size; the manifest's format, demonstration, steps in order and passed criteria, per demonstration |
| 14.1 stop and restart, presenter mode | B, F and custom sequences only | `DemoRegressionTest/EveryDemonstrationStopsRestartsAndGivesTheLayoutBack/<id>` for every bundled demonstration (Demo I without the restart: see Limitations) |
| 14.1 failure handling | `AFailingSimulationFailsItsStep...`, `AFailureKeepsItsContext...`, per-demonstration failure tests | kept (mapped in `DEMO_REGRESSION_TESTING.md`) |
| 14.2 calculations run | the run completes | every calculating step recorded its result when it finished, per demonstration |
| 14.2 visualization states, premature advance | pre-run validation; `PacesWaitFor...Calculations` | kept; the event order above |
| 14.3 camera | keyframes, paths, transitions, bookmarks, focus, near plane, restoration (`DemoCamera.*`, `DemoCameraTest.*`) | mapped, nothing missing found |
| 14.4 recording | frame clock, encoder, profiles, video checked by ffprobe (codec, size, rate, duration, sound present), missing encoder | the frame index checked (`checkFrameIndex`, `frames.check`); the video's frame count against the plan and the sound's length against the picture; no blank frame |
| 14.5 reproducibility | `compareRecordings` (everything or nothing); a custom sequence recorded twice | differences classed scientific / presentation / rendering with a verdict (also printed by `--compare-demo-runs`); demonstration C recorded twice on the frame clock |
| 14.6 performance | recording diagnostics per run; the profile table of 2026-11-29 in `VIDEO_PRODUCTION_GUIDE.md` | `tools/demo/benchmark_demonstrations.py` and one machine's measurements of five configurations in `DEMO_REGRESSION_TESTING.md` |

## Implementation

- `src/core/demo/Recording.{h,cpp}`: `checkFrameIndex` (missing, repeated, out-of-order and off-clock frames); `RecordingComparison` classes every difference (scientific, presentation, rendering), `scientificallyReproduced`, `presentationReproduced`, `verdict()`.
- `src/app/DemoController.cpp`: the frame index checked when the frames end (`frames.check`, findings are recording errors); the video's check reads the picture's frame count and the sound's and picture's durations.
- `src/main/main.cpp`: `--compare-demo-runs` prints the classes and the verdict.
- `tools/demo/benchmark_demonstrations.py` (new): five configurations, each run's own diagnostics and the process's peak memory, with the machine.

## Tests

- `tests/core/test_demo_recording_checks.cpp` (new, `DemoRecordingChecks.*`): a frame-clock index passes; missing, repeated, out-of-order, off-clock and misnamed frames are each found with the expected numbers (worked out from the constructed index); pixel-only differences are an acceptable rendering variation; camera and timing differences are presentation; a changed result, simulated instant or configuration is scientific; machine timings are not compared.
- `tests/app/test_demo_studio.cpp`: the per-demonstration case checks the step event order, each calculating step's recorded result, capture images and the manifest (nothing removed).
- `tests/app/test_demo_regression.cpp` (new, `DemoRegressionTest.*`): every bundled demonstration stopped, restarted and stopped in presenter mode; demonstration C recorded twice on the frame clock: reproduced, frame index clean, no blank frame.
- `tests/app/test_demo_walkthrough.cpp`: the voiced video's check holds the planned frames and the sound in step; its frame index is clean; no blank frame.

**Test-Run:** 20261204T104204-2793815 (t2 PASS, all scope: core 1896 cases, app/gui 291, app/gui-demos 39, audits, layering)
**Test-Run:** 20261204T112343-3018904 (t2 on the tree merged with master after the commit - it brought changes to DemoController.cpp and the demonstration packages and components - and with REQ-CHAT-20261204-009 named beside the Demo I skip; PASS with one FLAKY case, VisualizationPanelTest/AStreamlineLayerThatLeavesLinesOutSaysSoInTheDiagnosticsAndTheScreenshot, whose shard exceeded 900 s at a load average above 30 and which passed when re-run alone)

## Regression impact and documentation

- `RecordingComparison::reproduced` and `differences` are unchanged; the classes are added beside them.
- A recording whose frames are missing, repeated or off the clock now reports a recording error.
- Documentation: RES-DEMO-005, -009, -020 amended; `docs/demos/DEMO_REGRESSION_TESTING.md` (new); `VIDEO_PRODUCTION_GUIDE.md`; `DEMO_SYSTEM_ARCHITECTURE.md`; `demos/README.md`; `IMPLEMENTATION_STATUS.md`; `docs/README.md`.

## Limitations

- Demonstration I is stopped but not restarted in its case: opening its project starts the struck bell's calculation as background jobs, and a cancellation ends them only when their current part ends (28 s and 86 s measured after cancel()); reported to the lead and filed as REQ-CHAT-20261204-009, not changed here (the bell's code).
- The benchmarks ran once on one machine while other work loaded it; they are not a test (the application's tests have no performance lane) and not a pass/fail criterion. "Interactive" is each step's duration in an unattended run, not measured with a presenter.
- The blank-frame check samples every eighth pixel in each direction.
- Visualization states are checked by the validation before every run (step dependencies, visualization), not by a separate audit of each layer after the run.

## Traceability

REQ-CHAT-20261128-056 -> RES-DEMO-005, RES-DEMO-009, RES-DEMO-020 -> WORK-000235 -> evidence (pending)

## Transitions

- 2026-12-04T15:09:38.027304+00:00 created in active by agent-dev-20261204070859-e0e9ee
- 2026-12-04T16:04:08.196845+00:00 active -> completed by agent-dev-20261204070859-e0e9ee
