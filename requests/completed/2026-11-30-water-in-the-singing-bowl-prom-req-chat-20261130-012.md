# Request: Water in the singing bowl (Prompt 40 stage 3b): add a Level 2 reduced-order mode

**Request ID:** REQ-CHAT-20261130-012
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-30T15:32:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Water in the singing bowl (Prompt 40 stage 3b): add a Level 2 reduced-order model of the water's free surface driven by the computed bowl wall - linear gravity-capillary surface waves with viscous damping in an idealized container, the added mass of the water on the wall (the frequency drop), and the model's own onset criteria for nonlinear behaviour (wave steepness, the parametric Faraday threshold). Droplet ejection stays Level 3 and is stated as not calculated. Verify the literature used before relying on it; reference tests for the dispersion relation, the damping and the added mass.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: add, added
  - evidence: 'add' [head]; 'added' [head]; 'added' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Part of Prompt 40, the Vibrational Matter Fabricator (REQ-CHAT-20261129-004), stage 3b of the stage plan in docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 9 (ADR-000293, RES-VMF; fidelity levels and models in sections 3-6). Its requirements are added to docs/requirements/matter_fabricator.md.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Part of Prompt 40, the Vibrational Matter Fabricator (REQ-CHAT-20261129-004), stage 3b of the stage plan in docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 9 (ADR-000293, RES-VMF; fidelity levels and models in sections 3-6). Its requirements are added to docs/requirements/matter_fabricator.md.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000256
- Evidence: pending
