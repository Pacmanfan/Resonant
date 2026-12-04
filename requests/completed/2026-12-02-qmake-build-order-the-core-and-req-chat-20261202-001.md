# Request: qmake build order: the core and app test binaries can link against a stale autom

**Request ID:** REQ-CHAT-20261202-001
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-02T12:11:55-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> qmake build order: the core and app test binaries can link against a stale automation library. In project.pro the automation block adds automation_api to app.depends, main.depends, core_tests.depends and app_tests.depends with +=, but lines 45-48 later reassign those four with plain =, which discards the automation_api dependency. A parallel build (t2 --build after a merge that changes src/automation_api) can then link resonant_core_tests before libresonant_automation_api.a is rewritten. Observed 2026-12-02 in t2 run 20261202T115346-3791916 (p28-viz): AutomationApi.TheDispatcherImplementsExactlyTheContractsMethods failed only because the test binary was linked 3 s before the library was rewritten; a program linked against the finished libraries finds dispatcher == contract (222 methods). Reported earlier by Rowan as a build-order race. Expected: every target that links the automation library depends on it in the qmake build (use += in lines 45-48 or move the automation block after them), with a structural test that would catch the reassignment; CMake already orders these targets.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: failed, stale
  - evidence: 'stale' [head]; 'failed' [head]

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
- Work: WORK-000194
- Evidence: pending
