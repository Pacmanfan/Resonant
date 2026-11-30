# Request: # PART VII — TENSOR VISUALIZATION

Implement tensor-aware visualization.

## 7.1

**Request ID:** REQ-CHAT-20261128-019
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:34:11-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART VII — TENSOR VISUALIZATION

Implement tensor-aware visualization.

## 7.1 Tensor glyphs

Support:

- Ellipsoids.
- Principal-axis glyphs.
- Tensor orientation glyphs.
- Anisotropic glyphs.
- Eigenvector representations.

## 7.2 Principal quantities

Display:

- Principal values.
- Principal directions.
- Invariants.
- Trace.
- Determinant where applicable.
- Von Mises stress as an explicitly derived quantity.
- Other relevant derived tensor measures.

## 7.3 Spatial tensor fields

Allow tensor glyphs to be sampled throughout a structure.

Support density controls and selection of individual tensor components.

## 7.4 Material anisotropy

Support visualizing directional material properties.

For example:

- Directional thermal conductivity.
- Anisotropic elasticity.
- Dielectric anisotropy.
- Magnetic anisotropy.
- Diffusion tensors.

The rendering must preserve coordinate-system meaning.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement
  - evidence: 'Implement' [head]; 'Support' [body]; 'Allow' [body]; 'Support' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 8 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Tensor visualization. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 8 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Tensor visualization. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000121
- Evidence: pending
