# Request: Demonstration F (Inverse design) does not show the focus its search found: the l

**Request ID:** REQ-AUTO-20261206-002
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-06T01:36:36-05:00
**Status:** completed
**Attachments:** - `tmp/review2/demo-f-final-field.png`

## Original User Statement

> Demonstration F (Inverse design) does not show the focus its search found: the last step says 'the field of the promoted design is calculated ... to look at what the search found', but the field plane's colours are normalized to the field's maximum, 1027 Pa next to the elements (0.014, 0, 0 m), so the 96.45 Pa at the focus target (0.02, 0, 0.08 m) - the optimizer's best objective, reproduced by the field - is dark and no focus is visible. The panel also warns of 3.4 samples per wavelength (the picture looks coarse). Found reviewing the demonstration videos (REQ-CHAT-20261205-002); last frame of the recording attached.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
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
Conversational context: Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002. The numbers are right (pointsPa at the focus = bestObjective); the presentation hides them.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002. The numbers are right (pointsPa at the focus = bestObjective); the presentation hides them.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000275
- Evidence: pending
