# Request: # PART III — PHYSICAL WAVE MODELS

The first implementation target is acoustic m

**Request ID:** REQ-CHAT-20261128-077
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:03-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART III — PHYSICAL WAVE MODELS

The first implementation target is acoustic metamaterials.

The architecture must not prevent future extension to elastic waves.

## 3.1 Acoustic wave equation

Implement or extend an appropriate acoustic propagation formulation.

For a simple homogeneous lossless medium, use the appropriate wave equation, such as:

\[
\nabla^2 p -
\frac{1}{c^2}
\frac{\partial^2 p}{\partial t^2}
= 0
\]

For frequency-domain analysis, support the corresponding Helmholtz formulation where appropriate:

\[
\nabla^2 p + k^2p = 0
\]

The actual formulation must account for the physical assumptions of the selected medium and model.

Support:

- Homogeneous media.
- Piecewise material regions.
- Appropriate interface conditions.
- Material-dependent wave speed.
- Acoustic impedance.
- Damping and attenuation where modeled.
- Excitation sources.
- Radiation boundaries where available.

Do not apply the homogeneous equation unchanged to every material configuration.

## 3.4 Elastic wave foundation

Where the existing mechanical solver permits, establish a reusable elastic-wave analysis interface.

Support the appropriate elastic constitutive and dynamic equations.

Potential future applications include:

- Flexural wave control.
- Elastic band gaps.
- Mechanical waveguides.
- Elastic localization.
- Vibration isolation.

Do not claim a full elastic metamaterial solver if only a simplified mechanical model is available.

## 3.5 Model fidelity

Every result must state whether it uses:

- Analytical unit-cell model.
- Reduced-order model.
- Modal model.
- Frequency-domain spatial model.
- Transient spatial model.
- Fully coupled multiphysics model.

Identify the assumptions and limitations of each.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Implement, Support, extend, reusable
  - evidence: 'Implement' [body]; 'extend' [body]; 'Support' [body]; 'reusable' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 4 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Periodic boundary-condition foundation. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 4 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Periodic boundary-condition foundation. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000049
- Evidence: pending
