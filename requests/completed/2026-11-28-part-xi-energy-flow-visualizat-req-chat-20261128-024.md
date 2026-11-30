# Request: # PART XI — ENERGY FLOW VISUALIZATION

Integrate with the energy-accounting arch

**Request ID:** REQ-CHAT-20261128-024
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:34:12-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XI — ENERGY FLOW VISUALIZATION

Integrate with the energy-accounting architecture.

## 11.1 Spatial energy flow

Visualize:

- Energy flux.
- Poynting vectors.
- Heat flux.
- Mechanical energy transfer.
- Acoustic intensity.
- Stored energy density.
- Dissipation.

Use appropriate vector and volume representations.

## 11.2 System energy flow

Implement a Sankey-style visualization.

Represent:

- Input energy.
- Conversion stages.
- Transferred energy.
- Stored energy.
- Output energy.
- Dissipation.
- Unaccounted numerical residuals.

Support time-dependent energy flow where the underlying accounting data permits it.

## 11.3 Multiphysics energy pathways

Allow multiple conversion stages to be linked.

Example:

Acoustic → Mechanical → Piezoelectric → Electrical.

Each conversion stage must display actual calculated energy quantities.

## 11.4 Conservation visualization

Display:

- Initial energy.
- Final energy.
- Transferred energy.
- Dissipated energy.
- Stored energy.
- Conservation residual.

Provide numerical values and a clear accounting status.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Integrate
  - evidence: 'Integrate' [head]; 'Implement' [body]; 'Support' [body]; 'Allow' [body]; 'must display' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 13 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Energy-flow visualization. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 13 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Energy-flow visualization. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000147
- Evidence: pending
