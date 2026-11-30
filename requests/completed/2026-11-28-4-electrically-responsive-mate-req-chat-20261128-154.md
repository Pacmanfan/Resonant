# Request: # 4. Electrically Responsive Material Families

Establish an extensible material

**Request ID:** REQ-CHAT-20261128-154
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:40:33-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 4. Electrically Responsive Material Families

Establish an extensible material-mechanism framework.

Do not attempt to implement every material family at once.

Implement physically defensible mechanisms using existing capabilities wherever possible.

## 4.1 Piezoelectric and ferroelectric materials

Use existing piezoelectric infrastructure as a primary starting point.

Support the appropriate constitutive relationships, including:

\[
\mathbf T
=
\mathbf c^E\mathbf S
-
\mathbf e^T\mathbf E
\]

\[
\mathbf D
=
\mathbf e\mathbf S
+
\boldsymbol{\epsilon}^S\mathbf E
\]

where:

- \(\mathbf T\) is stress.
- \(\mathbf S\) is strain.
- \(\mathbf E\) is electric field.
- \(\mathbf D\) is electric displacement.
- \(\mathbf c^E\) is the elastic stiffness tensor under constant electric field.
- \(\mathbf e\) is the piezoelectric coupling tensor.
- \(\boldsymbol{\epsilon}^S\) is dielectric permittivity under constant strain.

Support electrical excitation and converse piezoelectric response.

Where supported, represent:

- Polarization state.
- Electromechanical coupling.
- Field-induced strain.
- Domain switching.
- Hysteresis.
- Remanent polarization.
- Orientation-dependent coupling.

Do not implement ferroelectric domain switching as a simple reversible voltage-to-stiffness lookup unless that approximation is explicitly justified and labeled.

If domain switching physics is unavailable, establish the appropriate model interface and document the missing capability.

## 4.2 Electroactive polymers

Establish support for electroactive material models.

Where appropriate, represent electric-field-induced stress, strain, deformation, and changes in effective mechanical response.

Account for:

- Dielectric properties.
- Elastic properties.
- Electrical loading.
- Mechanical constraints.
- Field distribution.
- Electromechanical stability.
- Breakdown limits.

Do not assume all electroactive polymers share one constitutive model.

## 4.3 Liquid-crystal-based responsive materials

Establish an architecture for field-dependent molecular director orientation.

Represent orientation as a spatially varying state variable.

Where supported, allow the material's anisotropic constitutive tensor to change with the director field.

Distinguish molecular orientation changes from actual crystallographic grain rotation.

## 4.4 Electrorheological materials

Establish a model interface for field-dependent rheological behavior.

Where supported, represent changes in effective viscosity, yield behavior, damping, or mechanical resistance.

Clearly identify the applicable mechanical and frequency ranges.

## 4.5 Future material families

Provide extension interfaces for:

- Magnetically responsive materials.
- Magnetostrictive materials.
- Thermally responsive materials.
- Phase-change materials.
- Ionic and electrochemical responsive materials.
- Other field-responsive engineered materials.

Do not claim these mechanisms are implemented merely because an adapter interface exists.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: framework
  - evidence: 'framework' [head]; 'implement' [body]; 'Implement' [body]; 'capabilities' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 2 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Constitutive mechanism framework and the first field-responsive mechanism. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 2 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Constitutive mechanism framework and the first field-responsive mechanism. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000127
- Evidence: pending
