# Request: ## 2.5 Material assignment

Support material assignment at:

- Cell level.
- Reg

**Request ID:** REQ-CHAT-20261128-076
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:03-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 2.5 Material assignment

Support material assignment at:

- Cell level.
- Region level.
- Inclusion level.
- Layer level.
- Interface level.

Support anisotropic and frequency-dependent properties where the underlying solver supports them.

Preserve material provenance and uncertainty.

## 3.2 Heterogeneous media

Support spatially varying acoustic properties.

Allow:

- Density fields.
- Bulk modulus fields.
- Sound-speed fields.
- Acoustic impedance fields.
- Damping fields.

Support graded material distributions.

Ensure that interface conditions are physically consistent.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Support
  - evidence: 'Support' [head]; 'Support' [body]; 'Support' [body]; 'Allow' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 3 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Acoustic metamaterial material representation. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 3 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Acoustic metamaterial material representation. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000046
- Evidence: pending
