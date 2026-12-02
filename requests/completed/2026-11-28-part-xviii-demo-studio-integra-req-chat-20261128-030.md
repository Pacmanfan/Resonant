# Request: # PART XVIII — DEMO STUDIO INTEGRATION

The existing Demo Studio is operational 

**Request ID:** REQ-CHAT-20261128-030
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:34:13-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XVIII — DEMO STUDIO INTEGRATION

The existing Demo Studio is operational and tested.

Do not rebuild it.

Extend it to use the new visualization engine.

Ensure demonstrations can:

- Select visualization layers.
- Change rendering techniques.
- Animate fields.
- Control camera movements.
- Synchronize plots and 3D views.
- Display field probes.
- Transition between visualization configurations.
- Save presentation states.
- Restore previous states.
- Capture deterministic screenshots.

Audit all eight existing demos, A–H.

Preserve their functionality.

Identify which new visualization techniques materially improve each existing demonstration.

Prepare the foundation for new demos:

- Electric Bell.
- Energy-Focusing Metamaterial.
- Architected Matter.
- Experimental Calibration and Validation.
- Energy Accounting.
- Resonant Pendulum.

Do not fabricate missing physics to complete these demos.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: INTEGRATION
  - evidence: 'INTEGRATION' [head]; 'Extend' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 19 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Demo Studio integration. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 19 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Demo Studio integration. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000191
- Evidence: pending
