# Request: Demonstration R (Computing With Waves) narrates the reference study's answer ove

**Request ID:** REQ-AUTO-20261206-009
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-06T06:19:31-05:00
**Status:** completed
**Attachments:** - `tmp/review3/r-sheet.png`

## Original User Statement

> Demonstration R (Computing With Waves) narrates the reference study's answer over an empty plot: step 31 'interpret' says 'How well, the study says: no configuration reaches the precision asked; the cancellation is deepest at 380 hertz', but the study run before it ('Ran study: 0 view(s)') leaves the Physical Computing Studio's plot showing 'No data' for the whole step. Found reviewing R's re-recorded video (run demo-r-computing-with-waves-20261206T103742Z, frame at 230 s). Demonstration T shows each configuration's precision metric against the tolerance (a 'compare' request); R could show the same for its operations, which is what its narration states.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: INVESTIGATION (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests INVESTIGATION: request statement is framed as investigation: compare, reviewing, study, which is)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the agent while reviewing the re-recorded demonstration videos for REQ-CHAT-20261205-002, after REQ-AUTO-20261206-005 and -007 landed.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent while reviewing the re-recorded demonstration videos for REQ-CHAT-20261205-002, after REQ-AUTO-20261206-005 and -007 landed.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000277
- Evidence: pending
