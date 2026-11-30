# Request: # PART VI — EFFECTIVE MATERIAL PROPERTIES

Introduce an effective-property analy

**Request ID:** REQ-CHAT-20261128-085
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART VI — EFFECTIVE MATERIAL PROPERTIES

Introduce an effective-property analysis framework.

This must be scientifically careful.

## 6.1 Effective medium analysis

Where a homogenized description is valid, calculate effective properties from the underlying structure.

For acoustic applications, investigate appropriate effective parameters such as:

- Effective density.
- Effective bulk modulus.
- Effective impedance.
- Effective sound speed.

## 6.2 Homogenization

Support appropriate homogenization methods.

Document:

- Scale separation assumptions.
- Unit-cell requirements.
- Frequency validity range.
- Directional dependence.
- Anisotropy.
- Resonance limitations.

Do not assume that every periodic structure can be represented by a local homogeneous effective medium.

## 6.3 Frequency-dependent properties

Allow effective properties to vary with frequency.

Display:

- Real component.
- Imaginary component.
- Magnitude.
- Phase.
- Uncertainty where available.

## 6.4 Negative effective properties

If the physical model supports them, identify frequency intervals with negative effective parameters.

For example:

- Negative effective density.
- Negative effective bulk modulus.

These claims must be based on a defensible retrieval or homogenization procedure.

Distinguish:

- Negative retrieved effective properties.
- Negative local constitutive properties.
- Anomalous dispersion.
- Resonant scattering.

Do not infer negative material properties merely from a negative slope in a dispersion curve.

## 6.5 Validity reporting

Every effective-property result must include:

- Retrieval method.
- Frequency interval.
- Validity assumptions.
- Applicable geometry.
- Uncertainty.
- Known limitations.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Introduce, framework
  - evidence: 'Introduce' [head]; 'framework' [head]; 'Support' [body]; 'Allow' [body]; 'must include' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 12 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Effective-property analysis. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 12 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Effective-property analysis. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000123
- Evidence: pending
