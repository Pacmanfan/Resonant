# Request: # 17. Reference Application: Electrically Programmable Elastic-Wave Lens

Implem

**Request ID:** REQ-CHAT-20261128-161
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:40:34-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 17. Reference Application: Electrically Programmable Elastic-Wave Lens

Implement a complete reference application:

**EPEWL-1 — Electrically Programmable Elastic-Wave Lens**

Design a parameterized elastic-wave structure containing a spatial array of electrically addressable material regions.

Use a physically supported field-responsive material mechanism.

The first implementation should use the most defensible mechanism supported by existing solvers and material models.

If a suitable piezoelectric model is available, investigate electromechanical control through induced strain and prestress.

If a validated field-dependent constitutive model is available, use it to demonstrate actual local property modulation.

Do not invent intrinsic stiffness changes merely to create an impressive demonstration.

The reference application must demonstrate:

1. A baseline material configuration.
2. An applied electrical control configuration.
3. The resulting material-state distribution.
4. The resulting constitutive-property distribution.
5. The resulting elastic-wave field.
6. A quantitative comparison against baseline.
7. A second electrical configuration.
8. A different calculated wave-field response.
9. Electrical control-energy accounting where supported.
10. Material and solver limitations.

Implement at least one defensible electrically controlled wave-field transformation.

The focal location should be adjustable through the control configuration if the selected physical mechanism supports it.

If moving a focal point is not physically achievable with the initial mechanism, demonstrate another valid effect and document the limitation.

All results must be calculated by the application.

Do not hardcode desired focal patterns or expected outcomes.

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
  - evidence: 'Implement' [head]; 'Design' [body]; 'should use' [body]; 'create' [body]; 'Implement' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 9 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): EPEWL-1 electrically programmable elastic-wave lens. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 9 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): EPEWL-1 electrically programmable elastic-wave lens. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000221
- Evidence: pending
