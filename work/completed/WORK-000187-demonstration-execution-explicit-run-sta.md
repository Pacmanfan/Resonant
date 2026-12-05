# WORK-000187: Demonstration execution: explicit run states, run modes, step operations, failure recovery (Prompt 29 step 3)

**Test-Run:** 20261202T141759-864228 20261202T140913-780755
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-2-2-demonstration-execution-su-req-chat-20261128-035.md
**Requirements:** RES-DEMO-023
**Decision:** ADR-000297
**Evidence:** VER-000194
**Test-Suites:** core, app

## Scope

Step 3 of Prompt 29 (REQ-CHAT-20261128-035), sections 2.2-2.5 of the request:
- execution modes (interactive, presenter, unattended, recording, deterministic
  replay), keeping start, stop, restart, time limits, narration pauses, failure
  handling, manifests and screenshots;
- explicit, deterministic run states;
- steps that perform scientific, visualization, camera, data-selection,
  annotation, text, wait, verification, screenshot and recording-marker
  operations, each testable on its own;
- failure recovery: dependent operations stopped, the context and logs kept,
  the failed step recorded, a safe state restored, a controlled restart, and no
  silent continuation after a scientifically significant failure.
Processed as one batch with step 2 (REQ-CHAT-20261128-034, WORK-000186).

## Implementation

- `src/core/demo/RunState.{h,cpp}` (new): the ten states, their names, the
  transition table (`canTransition`), terminal states; run modes
  (`runModeOf`); the step-operation vocabulary, `primaryKind` and
  `stepOperations`; `mayContinueAfterFailure` and `checkFailureBehaviour` (no
  `onFailure: continue` on a calculation or a check).
- `src/app/DemoController.{h,cpp}`:
  - `derivedState()` and `publishState()` replace every bare `stateChanged`
    emission. Each change is recorded in the manifest's `states` with its
    time; a transition outside the table is logged and flagged. `state()` is
    public.
  - the run mode is recorded in the manifest, and each step's operations;
  - the `marker`, `wait` (until idle) and `verify` actions;
  - the profile's initial view, verification criteria (evaluated after the
    last step; a failing one fails the run) and unattended time budget
    (RES-DEMO-022);
  - the mechanics `run` step records its modal frequencies as numbers;
  - on failure, `failure.json` (step, index, parameters, operations, state,
    verification, project SHA-256, the run's log entries) and
    `restoreSafeState()` (animations and presentations stopped, presenter mode
    left when the run switched it on);
  - a sequence with `continue` on a calculation or a check is refused before it runs;
    steps allowed to continue are named in the run's message.
- `src/app/DemoStudioPanel.{h,cpp}`, `src/app/forms/DemoStudioPanel.ui`: the
  State line (state and mode); the definition in the profile view; the
  profile's export defaults preselected.
- RES-DEMO-023 (`docs/requirements/automation.md`), ADR-000297 (with
  WORK-000186); `docs/demos/DEMO_SEQUENCE_FORMAT.md` (the new actions, modes,
  states and transitions, operations, failure); `DEMO_SYSTEM_ARCHITECTURE.md`;
  the Demo Studio help page; `IMPLEMENTATION_STATUS.md`.

## Tests

- `tests/core/test_demo_run_state.cpp` (new):
  `DemoRunState.TheStatesHaveStableNamesAndTheTransitionsAreTheOnlyOnesAllowed`,
  `TheRunModeFollowsHowTheRunIsExecuted`,
  `EveryStepSaysWhichOperationsItPerforms`,
  `AScientificStepNeverLetsARunGoOnAfterItFailed`.
- `tests/app/test_demo_studio.cpp`:
  - `DemoStudioTest.ARunGoesThroughExplicitStatesTheSameWayEveryTime`
    (unattended twice: the same states; attended: waiting for presenter,
    paused, resumed; stopped: cancelled; the panel's State line);
  - `MarkersWaitsAndVerificationsAreStepsOfTheirOwn` (a marker alone; a
    calculation, marker, wait, export and verify; a failing verify);
  - `AFailureKeepsItsContextLeavesTheApplicationSafeAndAllowsARestart`;
  - `AProfilesInitialViewNumericalChecksAndTimeBudgetApplyToItsRun`;
  - `CaptionsExportsAndFramesAreRecordedWithTheRun` now also checks the
    recording's mode and states.
- The existing Demo Studio, walk-through and demonstration tests run
  unchanged.

## Regression impact and documentation

- Every place that emitted `stateChanged` now goes through `publishState()`,
  which still emits it: listeners see the same signal.
- Limitations (IMPLEMENTATION_STATUS.md): `wait` waits for the job
  manager's calculations only; the safe state stops what the run started and
  undoes nothing in the project.

## Traceability

REQ-CHAT-20261128-035 -> RES-DEMO-023 -> WORK-000187 -> evidence (pending)

## Transitions

- 2026-12-02T16:38:19.525868+00:00 created in active by agent-dev-20261128230635-217366
- 2026-12-02T19:19:34.153269+00:00 active -> completed by agent-dev-20261128230635-217366
