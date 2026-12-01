# Request: # 17. Experimental Validation

Extend the Experimental Laboratory to support phy

**Request ID:** REQ-CHAT-20261128-151
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:31:06-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 17. Experimental Validation

Extend the Experimental Laboratory to support physical computing experiments.

A suitable experimental workflow should include:

- Physical network identification.
- Excitation signal definition.
- Sensor configuration.
- Calibration.
- Measurement acquisition.
- Transfer-function estimation.
- Input/output comparison.
- Repeatability assessment.
- Uncertainty estimation.
- Model calibration.
- Independent validation.

Support imported measurement data where acquisition hardware is unavailable.

Preserve original measurement files.

Calibration must not silently modify source data.

Independent validation must use measurements not consumed during model fitting.

Provide explicit labels for:

- Synthetic data.
- Simulated data.
- Imported experimental data.
- Live experimental data.
- Calibrated model results.
- Independently validated results.

Do not make the availability of hardware a prerequisite for completing the software architecture.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Extend
  - evidence: 'Extend' [head]; 'should include' [body]; 'Support' [body]; 'must use' [body]; 'Provide' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 9 of 10 of Prompt 36 (REQ-CHAT-20261128-143, wave-field computing and physical information processing): Experimental Laboratory integration. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 9 of 10 of Prompt 36 (REQ-CHAT-20261128-143, wave-field computing and physical information processing): Experimental Laboratory integration. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000156
- Evidence: pending
