# Request: Evidence run copies with machine paths are not caught by any test: the repositor

**Request ID:** REQ-CHAT-20261202-004
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-12-02T12:24:59-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Evidence run copies with machine paths are not caught by any test: the repository Identity scan skips evidence/, so a run record copied into evidence/VER-*/ that still holds /home/... paths can land again unnoticed. REQ-AUTO-20261130-001 redacted the 22 existing copies with evidence.py redact-runs (0 remain on master 867d6af), and ADR-000284 left the preventive check to a separate process-change request, which this is. Expected: a check in the static tier (t0) fails when any tracked file under evidence/ contains a machine path, using the same redaction rules as evidence.py redact-runs --check.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests BUG: request statement is framed as bug: fails)
  - evidence: 'process-change' [head]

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
- Work: WORK-000247
- Evidence: pending
