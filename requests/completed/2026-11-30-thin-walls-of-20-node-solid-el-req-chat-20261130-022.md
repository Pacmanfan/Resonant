# Request: Thin walls of 20-node solid elements lock without a warning: with one Solid20 el

**Request ID:** REQ-CHAT-20261130-022
**Source:** chat
**Type:** INVESTIGATION
**Priority:** NORMAL
**Created:** 2026-11-30T17:09:19-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Thin walls of 20-node solid elements lock without a warning: with one Solid20 element through a curved wall, the elements must not be much longer than the wall is thick or the structure is too stiff, and nothing says so. Measured on a free open cylinder (r 0.1 m, length 0.1 m, wall 2 mm, bronze, one element through the wall, 6 along the axis) against the inextensional shell frequency D n^2 (n^2 - 1)^2 / (rho h R^4 (n^2 + 1)): 32 elements around (element about 10 wall thicknesses long) gives +12 % (n = 2) and +13 % (n = 3); 64 around (about 5 thicknesses) gives -0.24 % and -0.1 %; a 3 mm hemisphere at 32 around is 2.4 % too stiff. Investigate the limit (element length against thickness, one or two elements through) across the layered-solid users (hand bell, electric bell resonator, bowl) and state it where results are shown, with a warning in the layered solid and the structure study like the existing one for the trilinear element.

## Classification

- Type: INVESTIGATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: INVESTIGATION (override)
  - final_type: INVESTIGATION
  - heuristic_type: INVESTIGATION (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as investigation: Investigate, study
  - evidence: 'Investigate' [head]; 'study' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate investigation per classification; derive requirement and verify.
Conversational context: Found by the p40-fabricator track while drafting REQ-CHAT-20261130-011 (Prompt 40, REQ-CHAT-20261129-004); the hand bell's walls (2.5 to 4 mm at 24 around) may be near the limit.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the p40-fabricator track while drafting REQ-CHAT-20261130-011 (Prompt 40, REQ-CHAT-20261129-004); the hand bell's walls (2.5 to 4 mm at 24 around) may be near the limit.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000263
- Evidence: pending
