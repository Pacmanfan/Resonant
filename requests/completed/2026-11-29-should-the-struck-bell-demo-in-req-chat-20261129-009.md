# Request: Should the struck-bell demo include a Helmholtz resonator between the bell and t

**Request ID:** REQ-CHAT-20261129-009
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-11-29T14:44:13-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Should the struck-bell demo include a Helmholtz resonator between the bell and the cantilever, tuned to a bell partial so it amplifies the sound before it reaches the cantilever? Owner's answer: Yes, include it (bell -> sound -> Helmholtz resonator -> piezoelectric cantilever -> load).

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Owner decision of 2026-11-29, taken after REQ-CHAT-20261129-006 (the struck hand bell, a767621) had passed its gate. REQ-CHAT-20261129-007 carried it but was rejected in error as a duplicate of a REQ-CHAT-20261129-008 that had been written only into a worktree's inbox (create_request.py run in a worktree) and then deleted, so 008 never existed in the shared record. This request carries the decision. Design agreed with the lead: the resonator's mouth flush in the wall at the old face position, th

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner decision of 2026-11-29, taken after REQ-CHAT-20261129-006 (the struck hand bell, a767621) had passed its gate. REQ-CHAT-20261129-007 carried it but was rejected in error as a duplicate of a REQ-CHAT-20261129-008 that had been written only into a worktree's inbox (create_request.py run in a worktree) and then deleted, so 008 never existed in the shared record. This request carries the decision. Design agreed with the lead: the resonator's mouth flush in the wall at the old face position, the retuned cantilever in the cavity's back wall, the existing lumped Helmholtz model integrated in time from the mouth's pressure, tuned to the 793 Hz prime by the cavity length, one-way coupling stated; ledger through the resonator; Demonstration I (REQ-CHAT-20261128-048) shows it.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000083
- Evidence: pending
