# Request: work/work.txt lists WORK-000114 (the record of REQ-CHAT-20261128-153) on two ide

**Request ID:** REQ-CHAT-20261130-006
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-11-30T04:33:32-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> work/work.txt lists WORK-000114 (the record of REQ-CHAT-20261128-153) on two identical rows: a union-merge artefact on master. scripts/drift_detect.py reports FAIL DUPLICATE_MANIFEST_ROW, so the audits/drift group of every t2 on current master fails. Remove the superseded duplicate row so the manifest lists the record once (REQ-DEVOPS-004).

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: PROCESS-CHANGE (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests PROCESS-CHANGE: request statement is framed as process-change: manifest, scripts/drift_detect.py)
  - evidence: 'duplicate' [head]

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
- Work: WORK-000158
- Evidence: pending
