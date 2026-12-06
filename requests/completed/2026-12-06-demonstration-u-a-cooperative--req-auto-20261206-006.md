# Request: Demonstration U (A Cooperative Physical Network) does not show the field its nar

**Request ID:** REQ-AUTO-20261206-006
**Source:** automation
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-06T04:18:01-05:00
**Status:** completed
**Attachments:** - `tmp/review2/demo-u-frames.png`

## Original User Statement

> Demonstration U (A Cooperative Physical Network) does not show the field its narration describes: the panel says '19 datasets in the viewport's registry; Acoustic pressure shown as a layer', but for the whole video the 3D view shows only the four nodes as small grey boxes on the grid. 'The pressure the four nodes make together', their waves arriving out of step and the coordinated focus are never seen in the viewport. Found reviewing the demonstration videos (REQ-CHAT-20261205-002); frames at 40 and 100 s attached.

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
Conversational context: Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002. Same symptom as Demonstration S (REQ-AUTO-20261206-001): a layer reported as shown but not seen. The distributed studio's node values use the presentation 'points', which the colour map does not draw.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002. Same symptom as Demonstration S (REQ-AUTO-20261206-001): a layer reported as shown but not seen. The distributed studio's node values use the presentation 'points', which the colour map does not draw.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000274
- Evidence: pending
