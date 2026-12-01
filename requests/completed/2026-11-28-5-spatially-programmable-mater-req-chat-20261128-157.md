# Request: # 5. Spatially Programmable Material Properties

This is a central capability.



**Request ID:** REQ-CHAT-20261128-157
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:40:34-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 5. Spatially Programmable Material Properties

This is a central capability.

Allow the material's constitutive state to vary spatially.

Represent local fields such as:

\[
\mathbf C(\mathbf r,t)
\]

\[
\boldsymbol{\eta}(\mathbf r,t)
\]

\[
\boldsymbol{\theta}(\mathbf r,t)
\]

where these may represent appropriate spatial distributions of stiffness, damping, orientation, or other supported constitutive properties.

The precise fields must be determined by the material model.

Support:

- Local stiffness variation.
- Local anisotropy.
- Local orientation.
- Local damping.
- Local coupling.
- Graded constitutive response.
- Discrete addressable regions.
- Continuously varying property fields.
- Spatially distributed material-state transitions.

Support multiple spatial resolutions:

- Individual material cells.
- Metamaterial unit cells.
- Mesostructural regions.
- Functional material regions.
- Whole-device property distributions.

Maintain consistency between material state, geometry, and numerical discretization.

A property field must not be silently interpolated beyond the validity of its source model.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: capability
  - evidence: 'capability' [head]; 'Allow' [body]; 'Support' [body]; 'Support multiple' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 5 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Spatially programmable material properties. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 5 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Spatially programmable material properties. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000151
- Evidence: pending
