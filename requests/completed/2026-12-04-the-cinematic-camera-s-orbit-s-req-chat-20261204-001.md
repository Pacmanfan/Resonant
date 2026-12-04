# Request: The cinematic camera's orbit shot produces NaN camera poses in the CMake build: 

**Request ID:** REQ-CHAT-20261204-001
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-04T01:14:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The cinematic camera's orbit shot produces NaN camera poses in the CMake build: DemoCameraTest.AShotPlaysFrameByFrameOnTheFrameClockAndEndsWhereItWasPlanned (tests/app/test_demo_camera.cpp, added with REQ-CHAT-20261128-036, commit afc9aea) fails in build/cmake-verify (CMake Debug, -g0 -O1) on every frame of the orbit: the eye's distance from the subject is NaN (expected 0.7272, line 160) and the turned angle is -31.5 degrees instead of the eased sweep (line 163). It passes in the qmake build (t2 run 20261203T231301-2812457). Reproduced 2026-12-04 on master c597449 in the lead's CMake check (CTest: 257 app cases pass, this one fails) and again alone under xvfb-run. A result that differs between optimization levels points to an uninitialized value or undefined behaviour in the camera path (src/core/demo/CameraChoreography, src/app/CameraDirector, render/Camera's new optional near clip). Expected: the orbit keeps the eye on its circle in every build, and a release build never writes a NaN camera.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: PERFORMANCE (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests PERFORMANCE: performance/resource problem in the request statement: optimization)
  - evidence: 'fails' [head]; 'fails' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000215
- Evidence: pending
