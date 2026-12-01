# Request: # 14. Experimental validation

Integrate with the Experimental Laboratory from M

**Request ID:** REQ-CHAT-20261128-120
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:59-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 14. Experimental validation

Integrate with the Experimental Laboratory from Milestone 32 and the existing measurement infrastructure.

The objective is to make the harvester experimentally testable, not to claim experimental validation without measurements.

Support import and comparison of relevant measurements, such as:

- Acoustic pressure measurements.
- Frequency sweeps.
- Resonator displacement.
- Accelerometer measurements.
- Piezoelectric voltage.
- Piezoelectric current.
- Load power.
- Impedance measurements.
- Temperature measurements where available.

Preserve original measurement files.

Record:

- Instrument and acquisition method.
- Sampling rate.
- Calibration information.
- Units.
- Measurement uncertainty.
- Sensor location.
- Excitation conditions.
- Environmental conditions.
- Time and frequency references.

Provide model-to-measurement comparisons and residual analysis.

Allow parameter calibration using the existing Laboratory workflow.

Maintain strict separation between:

- Calibration data.
- Independent validation data.
- Synthetic demonstration data.
- Simulated data.
- Actual experimental data.

Do not use the same observations for calibration and then present agreement with those observations as independent validation.

When validation data is unavailable, report the model as unvalidated against experiment.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Integrate, Milestone
  - evidence: 'Integrate' [head]; 'Milestone' [head]; 'objective' [body]; 'Support' [body]; 'Provide' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 7 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Experimental Laboratory integration. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 7 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Experimental Laboratory integration. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000169
- Evidence: pending
