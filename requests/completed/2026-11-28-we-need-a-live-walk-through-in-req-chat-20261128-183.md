# Request: We need a live walk-through in-program, as well as pre-recorded voiced walkthrou

**Request ID:** REQ-CHAT-20261128-183
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-11-28T23:05:59-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> We need a live walk-through in-program, as well as pre-recorded voiced walkthrough demonstrations of multiple features, voiced and narrated on screen. This should be the standard for demos. We should be able to walk through multiple demos such as the electric bell.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: - (heuristic)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: features, need a, should be able to
  - evidence: 'need a' [head]; 'features' [head]; 'should be able to' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.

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
- Work: WORK-000044
- Evidence: pending
