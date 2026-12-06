# Request: Demonstration R (Computing With Waves) does not show the results its narration d

**Request ID:** REQ-AUTO-20261206-005
**Source:** automation
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-06T03:19:28-05:00
**Status:** completed
**Attachments:** - `tmp/review2/demo-r-frames.png`

## Original User Statement

> Demonstration R (Computing With Waves) does not show the results its narration describes: from step 10 on, the 3D view looks edge-on at the full-wave field plane or shows only two small spheres, and the Physical Computing Studio stays on 'A Computational Task Designer' with the design's JSON and an empty box below it, although its status says 'Ran operation: 4 view(s)'. 'The band moves down', 'a minus b computed digitally, beside the physical result' and 'Each point is one measurement, decoded. They scatter around their mean' are never seen: the views the run computes are not displayed. Found reviewing the demonstration videos (REQ-CHAT-20261205-002); frames at 80, 140 and 180 s attached.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: are not, does not
  - evidence: 'does not' [head]; 'are not' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002. The top view of the full-wave field (step 11) is seen; the other views are not.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002. The top view of the full-wave field (step 11) is seen; the other views are not.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000272
- Evidence: pending
