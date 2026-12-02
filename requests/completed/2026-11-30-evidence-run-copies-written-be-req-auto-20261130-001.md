# Request: Evidence run copies written before the evidence-paths fix carry machine paths: '

**Request ID:** REQ-AUTO-20261130-001
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-11-30T19:41:55-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Evidence run copies written before the evidence-paths fix carry machine paths: 'python3 scripts/evidence.py redact-runs --check' on master lists 20 run record copies under evidence/VER-000151, 152, 153, 154, 155, 156, 158, 159, 160, 161, 162, 163, 164, 168, 169 and 170 that contain absolute machine paths. They were written by tracks that had not yet merged ece2c58/fd88670 (REQ-CHAT-20261130-003, ADR-000284). Expected: no evidence file carries a machine path (REQ-DEVOPS-048); rewrite them with 'evidence.py redact-runs --request <file>' so that --check reports 0 and the gate still verifies each run from its copy.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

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
- Work: WORK-000184
- Evidence: pending
