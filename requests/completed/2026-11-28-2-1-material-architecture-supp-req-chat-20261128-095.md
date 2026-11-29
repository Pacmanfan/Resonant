# Request: ## 2.1 Material architecture

Support descriptions containing:

- Base material.

**Request ID:** REQ-CHAT-20261128-095
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:55-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 2.1 Material architecture

Support descriptions containing:

- Base material.
- Multiple constituent materials.
- Material regions.
- Layers.
- Interfaces.
- Inclusions.
- Voids.
- Channels.
- Lattices.
- Cellular structures.
- Graded regions.
- Embedded resonators.
- Reinforcements.
- Coatings.
- Functional regions.
- Spatially varying orientations.

Each region must have a physical definition and a material assignment.

## 2.3 Provenance

Every material property must identify its origin where available:

- Measured.
- Manufacturer-supplied.
- Literature-derived.
- Calibrated.
- Computed.
- Homogenized.
- Estimated.
- Assumed.

Preserve units, uncertainty, temperature, frequency, orientation, and applicable conditions.

Do not silently replace missing properties with arbitrary defaults.

## 2.4 Material revisions

Support versioned material architecture.

Preserve:

- Original definition.
- Geometry revision.
- Constituent properties.
- Interface properties.
- Manufacturing assumptions.
- Calibration history.
- Experimental evidence.
- Derived properties.

A calibrated or optimized material must be created as a new revision.

Never overwrite the source material.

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
  - evidence: 'Support' [head]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 2 of 20 of Prompt 32 (REQ-CHAT-20261128-094, architected matter, multiscale material engineering and experimental validation): Unified architected-material data model. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 2 of 20 of Prompt 32 (REQ-CHAT-20261128-094, architected matter, multiscale material engineering and experimental validation): Unified architected-material data model. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000043
- Evidence: pending
