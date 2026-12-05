# Request: Acoustic radiation force (Prompt 40 stage 4a): add second derivatives of the fre

**Request ID:** REQ-CHAT-20261130-013
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-30T15:32:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Acoustic radiation force (Prompt 40 stage 4a): add second derivatives of the free-field acoustic transfer to the acoustics domain (exact for monopoles) and a coupling adapter for the Gor'kov potential and force on small spheres with their contrast factors, evaluating its validity (k a, the viscous boundary layer against the radius, travelling-wave dominance, sphericity) and refusing configurations outside it; reference tests: the one-dimensional standing-wave closed form and the trap stiffness.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: REFACTOR (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests REFACTOR: request statement is framed as refactor: boundary)
  - evidence: 'add' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Part of Prompt 40, the Vibrational Matter Fabricator (REQ-CHAT-20261129-004), stage 4a of the stage plan in docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 9 (ADR-000293, RES-VMF; fidelity levels and models in sections 3-6). Its requirements are added to docs/requirements/matter_fabricator.md.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Part of Prompt 40, the Vibrational Matter Fabricator (REQ-CHAT-20261129-004), stage 4a of the stage plan in docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 9 (ADR-000293, RES-VMF; fidelity levels and models in sections 3-6). Its requirements are added to docs/requirements/matter_fabricator.md.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000242
- Evidence: pending
