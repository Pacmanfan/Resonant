# Request: Raise the time limits of the core/unit and app/gui test groups in scripts/test_m

**Request ID:** REQ-CHAT-20261129-002
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** HIGH
**Created:** 2026-11-29T10:51:33-05:00
**Status:** processing
**Attachments:** - none

## Original User Statement

> Raise the time limits of the core/unit and app/gui test groups in scripts/test_manifest.json. The core suite needs about 185-300 s under the load of several parallel tracks and has reached the fixed 300 s floor, so t2 runs time out for every track. The owner approved this process change on the agent roster (operator message #129): raise the core/unit and app/gui time limits; the lead does it.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests BUG: request statement is framed as bug: fixed)
  - evidence: 'process change' [head]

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
- Work: WORK-000069
- Evidence: pending
