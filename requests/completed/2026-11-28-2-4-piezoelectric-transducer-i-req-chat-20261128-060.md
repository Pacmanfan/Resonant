# Request: ## 2.4 Piezoelectric transducer

Implement a real piezoelectric constitutive mod

**Request ID:** REQ-CHAT-20261128-060
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:37:21-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 2.4 Piezoelectric transducer

Implement a real piezoelectric constitutive model.

Support the relevant constitutive relationships between:

- Mechanical stress.
- Mechanical strain.
- Electric field.
- Electric displacement.
- Applied voltage.
- Generated charge.

Use a consistent constitutive convention.

For example, implement the stress-charge formulation where appropriate:

\[
T = c^E S - e^T E
\]

\[
D = eS + \epsilon^S E
\]

Where:

- \(T\) is stress.
- \(S\) is strain.
- \(c^E\) is stiffness at constant electric field.
- \(e\) is the piezoelectric coupling tensor.
- \(E\) is electric field.
- \(D\) is electric displacement.
- \(\epsilon^S\) is permittivity at constant strain.

Ensure unit consistency and correct tensor orientation.

Support appropriate piezoelectric material properties, including anisotropic behavior where represented.

Do not assume that every piezoelectric material has identical coupling coefficients.

## 2.5 Electrode configuration

Support:

- Electrode placement.
- Electrode area.
- Electrode orientation.
- Electrode connection.
- Poling direction.
- Electrical boundary conditions.

Provide a physically meaningful distinction between open-circuit and short-circuit conditions.

## 3.2 Mechanical-to-piezoelectric coupling

Mechanical deformation must produce electrical response through the piezoelectric constitutive model.

The electrical response must depend on:

- Material coefficients.
- Geometry.
- Electrode configuration.
- Mechanical strain distribution.
- Electrical boundary conditions.

Implement the converse coupling where the electrical boundary conditions influence mechanical response.

Do not implement only a one-way mechanical-to-electrical calculation while describing the model as fully coupled.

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
  - evidence: 'Implement' [head]; 'Support' [body]; 'implement' [body]; 'Support' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 4 of 17 of Prompt 30 (REQ-CHAT-20261128-057, the Electric Bell): Piezoelectric constitutive model. Extends the existing coupled engine, energy ledger, laboratory, visualization engine and Demo Studio; no second ledger or framework.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 4 of 17 of Prompt 30 (REQ-CHAT-20261128-057, the Electric Bell): Piezoelectric constitutive model. Extends the existing coupled engine, energy ledger, laboratory, visualization engine and Demo Studio; no second ledger or framework.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000060
- Evidence: pending
