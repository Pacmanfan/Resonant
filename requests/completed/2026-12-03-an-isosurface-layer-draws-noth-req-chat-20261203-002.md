# Request: An isosurface layer draws nothing on the 3D peak-pressure or exposure datasets: 

**Request ID:** REQ-CHAT-20261203-002
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-03T20:59:43-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> An isosurface layer draws nothing on the 3D peak-pressure or exposure datasets: the demo step check accepts the dataset, then the renderer refuses it and the view stays empty with no message. Found 2026-12-04 while building Demo J (REQ-CHAT-20261128-049, commit 87daa40), which works around it with isosurfaces of the pressure snapshots. Expected: an isosurface of any scalar 3D dataset the step check accepts is drawn, or the step is refused with the reason.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: draws nothing
  - evidence: 'draws nothing' [head]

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
- Work: WORK-000200
- Evidence: pending
