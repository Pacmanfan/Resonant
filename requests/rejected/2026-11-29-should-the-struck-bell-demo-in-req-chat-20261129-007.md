# Request: Should the struck-bell demo include a Helmholtz resonator between the bell and t

**Request ID:** REQ-CHAT-20261129-007
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-11-29T14:41:23-05:00
**Status:** rejected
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
Conversational context: Owner decision of 2026-11-29. It was appended as a follow-up to REQ-CHAT-20261129-006, but 006 (the struck hand bell, a767621) completed before the resonator was added, so this request carries it. Add a Helmholtz resonator to the hand bell's chain, tuned to a bell partial (the cantilever is tuned to the 793 Hz prime), using the existing acoustic.helmholtz / acoustic.helmholtz-gain models coupled to the face; its gain and losses in the ledger; then Demonstration I shows it (REQ-CHAT-20261128-048)

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner decision of 2026-11-29. It was appended as a follow-up to REQ-CHAT-20261129-006, but 006 (the struck hand bell, a767621) completed before the resonator was added, so this request carries it. Add a Helmholtz resonator to the hand bell's chain, tuned to a bell partial (the cantilever is tuned to the 793 Hz prime), using the existing acoustic.helmholtz / acoustic.helmholtz-gain models coupled to the face; its gain and losses in the ledger; then Demonstration I shows it (REQ-CHAT-20261128-048). demos/scenarios/electric-bell.json lists 'a Helmholtz resonator in the chain' as the missing stage.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: pending
- Evidence: pending
