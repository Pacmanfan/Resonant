# Request: # PART XI — EXPERIMENTAL MATERIAL CHARACTERIZATION

Extend the existing experime

**Request ID:** REQ-CHAT-20261128-108
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:57-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XI — EXPERIMENTAL MATERIAL CHARACTERIZATION

Extend the existing experimental laboratory into an architected-material characterization environment.

## 11.1 Measurement ingestion

Support relevant measurement data, including:

- Stress-strain curves.
- Force-displacement data.
- Dynamic mechanical response.
- Frequency response.
- Modal frequencies.
- Thermal conductivity.
- Temperature-dependent measurements.
- Acoustic transmission.
- Acoustic absorption.
- Electrical response.
- Piezoelectric response.
- Microscopy-derived geometry where supported.

Reuse existing import formats and validation infrastructure.

Preserve original files.

## 11.2 Measurement metadata

Capture:

- Specimen identifier.
- Material revision.
- Geometry revision.
- Manufacturing process.
- Build orientation.
- Measurement method.
- Instrument information.
- Environmental conditions.
- Temperature.
- Frequency.
- Loading conditions.
- Calibration status.
- Measurement uncertainty.

## 11.3 Simulation correlation

Compare experimental data against the appropriate model.

Support:

- Overlaid curves.
- Difference plots.
- Residual maps.
- Frequency-dependent comparison.
- Parameter sensitivity.
- Uncertainty ranges.

Ensure the compared quantities have matching definitions and units.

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
  - evidence: 'Extend' [head]; 'Support' [body]; 'Reuse' [body]; 'Build' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 15 of 20 of Prompt 32 (REQ-CHAT-20261128-094, architected matter, multiscale material engineering and experimental validation): Experimental material characterization. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 15 of 20 of Prompt 32 (REQ-CHAT-20261128-094, architected matter, multiscale material engineering and experimental validation): Experimental material characterization. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000167
- Evidence: pending
