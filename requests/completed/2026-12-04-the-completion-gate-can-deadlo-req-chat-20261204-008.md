# Request: The completion gate can deadlock on its own earlier FAIL: completion_gate.py --r

**Request ID:** REQ-CHAT-20261204-008
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-12-04T09:24:33-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The completion gate can deadlock on its own earlier FAIL: completion_gate.py --record runs drift_detect, whose lifecycle check (UNVERIFIED_COMPLETION, drift_detect.py around line 343) fails a completed work item whose latest gate-record verdict is not PASS. Once a FAIL verdict has been appended for a completed work item (2026-12-04: WORK-000230 of REQ-CHAT-20261128-169, after its notes briefly named a crashed run), every later --record evaluates that FAIL and appends another FAIL, so the work can never pass again; completed is a terminal work state, so it cannot go back to active either. Expected: the gate excludes the work item it is evaluating from the drift lifecycle check (or drift reads the newest PASS for the current code fingerprint), so a fresh evaluation that passes every other check records PASS, keeping every earlier verdict in the record.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: CRASH (confidence high)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests CRASH: reported fatal runtime failure: crashed)
  - evidence: 'completion gate' [head]; 'completion_gate' [head]; 'drift_detect' [head]; 'drift_detect' [head]; 'work item' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate process-change per classification; derive requirement and verify.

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
- Work: WORK-000243
- Evidence: pending
