# Request: Demonstration T (The Programmable Physical Computer) does not show the results i

**Request ID:** REQ-AUTO-20261206-007
**Source:** automation
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-06T04:18:02-05:00
**Status:** completed
**Attachments:** - `tmp/review2/demo-t-frames.png`

## Original User Statement

> Demonstration T (The Programmable Physical Computer) does not show the results its narration describes: for most of its 6 min 35 s the 3D view shows the same grey box and cylinder, and the Physical Computing Studio stays on 'A Computational Task Designer' with the design's JSON, although its status reports views computed ('Ran operation: 7 view(s)'). 'The difference between the realized filter and the digital reference, frequency by frequency' and the band moving with the material state are never seen; the full-wave grid at its end shows the pistons on a grey grid without the field. Found reviewing the demonstration videos (REQ-CHAT-20261205-002); frames at 120 and 300 s attached.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: does not
  - evidence: 'does not' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002. Same studio and symptom as Demonstration R (REQ-AUTO-20261206-005): the computed views are not displayed.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002. Same studio and symptom as Demonstration R (REQ-AUTO-20261206-005): the computed views are not displayed.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000273
- Evidence: pending
