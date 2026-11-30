# Request: ## 3.4 Isosurfaces

Implement three-dimensional isosurface extraction.

Support:

**Request ID:** REQ-CHAT-20261128-018
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:34:11-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 3.4 Isosurfaces

Implement three-dimensional isosurface extraction.

Support:

- Single isosurfaces.
- Multiple nested surfaces.
- Multiple independent thresholds.
- Transparency.
- Surface smoothing where appropriate.
- Surface normals.
- Time-dependent isosurfaces.

Use appropriate algorithms such as Marching Cubes or equivalent methods.

Do not smooth away meaningful discontinuities.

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
  - evidence: 'Implement' [head]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 7 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Isosurfaces and cross-sections. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 7 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Isosurfaces and cross-sections. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000120
- Evidence: pending
