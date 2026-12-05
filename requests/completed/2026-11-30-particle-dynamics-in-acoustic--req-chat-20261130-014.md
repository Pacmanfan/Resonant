# Request: Particle dynamics in acoustic fields (Prompt 40 stage 4b): integrate particle tr

**Request ID:** REQ-CHAT-20261130-014
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-30T15:32:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Particle dynamics in acoustic fields (Prompt 40 stage 4b): integrate particle trajectories under the radiation force, Stokes drag with a stated finite-Reynolds correction, gravity, buoyancy and inertia (or the stated overdamped limit), with particle-particle and wall contact; programmable trapping fields from phased arrays and a rigid wall by image sources; traps found from the computed potential with their stiffness and depth; the energy ledger; trajectories as particle datasets; the air regime (40 kHz levitation) and the liquid regime (megahertz, overdamped).

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: integrate
  - evidence: 'integrate' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Part of Prompt 40, the Vibrational Matter Fabricator (REQ-CHAT-20261129-004), stage 4b of the stage plan in docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 9 (ADR-000293, RES-VMF; fidelity levels and models in sections 3-6). Its requirements are added to docs/requirements/matter_fabricator.md.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Part of Prompt 40, the Vibrational Matter Fabricator (REQ-CHAT-20261129-004), stage 4b of the stage plan in docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 9 (ADR-000293, RES-VMF; fidelity levels and models in sections 3-6). Its requirements are added to docs/requirements/matter_fabricator.md.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000257
- Evidence: pending
