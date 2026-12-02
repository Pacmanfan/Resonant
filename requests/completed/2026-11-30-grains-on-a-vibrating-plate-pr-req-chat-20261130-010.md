# Request: Grains on a vibrating plate (Prompt 40 stage 2b): implement the Chladni study - 

**Request ID:** REQ-CHAT-20261130-010
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-30T15:32:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Grains on a vibrating plate (Prompt 40 stage 2b): implement the Chladni study - the plate's steady response at a drive frequency, a Level 2 time-averaged hop-diffusion transport of individual grains driven by the computed deflection (grains are never drawn on nodal lines), progressive emergence from a uniform layer, mode changes that reorganize the grains, free edges that lose grains or a rim that keeps them, the energy ledger with the grains' one-way coupling error flagged above its bound, and the grains as a particle dataset. Validate the transport model against its own closed forms and on computed plate modes.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: REFACTOR (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests REFACTOR: request statement is framed as refactor: reorganize)
  - evidence: 'implement' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Part of Prompt 40, the Vibrational Matter Fabricator (REQ-CHAT-20261129-004), stage 2b of the stage plan in docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 9 (ADR-000293, RES-VMF; fidelity levels and models in sections 3-6). Its requirements are added to docs/requirements/matter_fabricator.md. A tested draft exists in tmp/p40/draft-2 (track p40-fabricator).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Part of Prompt 40, the Vibrational Matter Fabricator (REQ-CHAT-20261129-004), stage 2b of the stage plan in docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 9 (ADR-000293, RES-VMF; fidelity levels and models in sections 3-6). Its requirements are added to docs/requirements/matter_fabricator.md. A tested draft exists in tmp/p40/draft-2 (track p40-fabricator).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000171
- Evidence: pending
