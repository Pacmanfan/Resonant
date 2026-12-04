# Request: Reusable demonstration components after versioning and packages: two follow-ups 

**Request ID:** REQ-CHAT-20261204-005
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-04T03:29:23-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Reusable demonstration components after versioning and packages: two follow-ups left open by REQ-CHAT-20261128-045 (commit 5220375, reusable components) that need REQ-CHAT-20261128-046 (demonstration versioning and package export/import) on master. (1) An imported demonstration package's own components (<package>/demos/components) are loaded with it, after the user's and the bundled ones, and its uses resolve to them. (2) componentFromJson runs the versioning migration (migrateDocument) so older component files load. Expected: both covered by tests, including an exported-then-imported package that uses its own component.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Reusable, reusable
  - evidence: 'Reusable' [head]; 'reusable' [head]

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
- Work: WORK-000236
- Evidence: pending
