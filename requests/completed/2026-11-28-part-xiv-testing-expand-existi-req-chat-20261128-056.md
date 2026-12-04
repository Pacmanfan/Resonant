# Request: # PART XIV — TESTING

Expand existing Demo Studio tests.

Do not discard or weak

**Request ID:** REQ-CHAT-20261128-056
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:02-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XIV — TESTING

Expand existing Demo Studio tests.

Do not discard or weaken current tests.

## 14.1 Existing demonstrations

Run every existing demonstration from a clean application state.

Verify:

- Initialization.
- Execution.
- Step progression.
- Screenshots.
- Manifest generation.
- Stop and restart.
- Failure handling.
- Presenter mode.

## 14.2 New demonstrations

Test every new demonstration.

Verify that each required physical calculation actually runs.

Verify that visualization states reference valid data.

Verify that presentation steps do not advance prematurely.

## 14.3 Camera testing

Test:

- Keyframe interpolation.
- Camera paths.
- Transitions.
- Bookmarks.
- Focus targets.
- Clipping.
- Camera restoration.

## 14.4 Recording testing

Test:

- Recording initialization.
- Frame scheduling.
- Simulation-time synchronization.
- Frame capture.
- Encoding.
- Audio synchronization.
- Cancellation.
- Recovery.
- Output validation.

Inspect exported video files for:

- Correct duration.
- Correct resolution.
- Correct frame rate.
- Valid encoding.
- Correct synchronization.
- Missing or duplicated frames.
- Rendering artifacts.

## 14.5 Reproducibility

Run selected demonstrations twice from identical configurations.

Compare:

- Scientific outputs.
- Numerical results.
- Frame timing.
- Camera positions.
- Visualization configuration.
- Export manifests.

Distinguish acceptable rendering variation from actual scientific differences.

## 14.6 Performance

Benchmark:

- Interactive demonstration execution.
- Unattended execution.
- High-resolution recording.
- Multiple visualization layers.
- Long recordings.
- Memory usage.
- Rendering throughput.
- Encoding throughput.

Document tested hardware.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: PERFORMANCE (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests PERFORMANCE: performance/resource symptoms dominate the request body)
  - evidence: 'advance' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 24 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Full regression testing. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 24 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Full regression testing. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000235
- Evidence: pending
