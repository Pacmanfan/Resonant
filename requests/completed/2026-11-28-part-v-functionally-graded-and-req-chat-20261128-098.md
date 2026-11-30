# Request: # PART V — FUNCTIONALLY GRADED AND ANISOTROPIC MATERIALS

Advance the existing f

**Request ID:** REQ-CHAT-20261128-098
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:55-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART V — FUNCTIONALLY GRADED AND ANISOTROPIC MATERIALS

Advance the existing functionally architected material system.

## 5.1 Spatially varying properties

Support continuous or piecewise-continuous spatial variation of:

- Density.
- Elastic stiffness.
- Thermal conductivity.
- Electrical conductivity.
- Permittivity.
- Permeability.
- Damping.
- Porosity.
- Material orientation.
- Constituent volume fraction.

## 5.2 Grading functions

Support:

- Linear grading.
- Polynomial grading.
- Exponential grading.
- Radial grading.
- Directional grading.
- Layered grading.
- User-defined field functions.
- Geometry-driven grading.

Support combinations of grading functions.

## 5.3 Anisotropy

Support orientation-dependent material properties.

Provide:

- Principal directions.
- Orientation fields.
- Tensor rotation.
- Spatially varying anisotropy.
- Material symmetry classification where supported.

Visualize local principal directions.

## 5.4 Physical consistency

Validate:

- Tensor symmetry where required.
- Positive-definiteness or other applicable stability conditions.
- Unit consistency.
- Material bounds.
- Orientation validity.
- Spatial continuity where required.

Do not silently repair invalid material tensors.

Report the physical and numerical reason for rejection.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Advance
  - evidence: 'Advance' [head]; 'Support' [body]; 'Support' [body]; 'Support' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 5 of 20 of Prompt 32 (REQ-CHAT-20261128-094, architected matter, multiscale material engineering and experimental validation): Anisotropic and graded material fields. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 5 of 20 of Prompt 32 (REQ-CHAT-20261128-094, architected matter, multiscale material engineering and experimental validation): Anisotropic and graded material fields. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000057
- Evidence: pending
