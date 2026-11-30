# Request: # PART VII — DESIGN AND INVERSE DESIGN

Make metamaterial engineering a first-cl

**Request ID:** REQ-CHAT-20261128-086
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART VII — DESIGN AND INVERSE DESIGN

Make metamaterial engineering a first-class design activity.

## 7.1 Design objectives

Allow the user to define goals such as:

- Focus at a target location.
- Maximize target-region energy density.
- Minimize transmission through a protected region.
- Create a band gap.
- Shift a resonant frequency.
- Increase bandwidth.
- Redirect a wave.
- Minimize structural mass.
- Reduce material usage.
- Maximize a specified concentration metric.

## 7.2 Design variables

Support optimization of:

- Unit-cell dimensions.
- Lattice spacing.
- Inclusion geometry.
- Resonator dimensions.
- Material assignment.
- Grading profiles.
- Layer thickness.
- Defect placement.
- Cell orientation.

## 7.3 Objective functions

Provide reusable objective functions.

Examples:

- Band-gap width.
- Focal concentration ratio.
- Target-region integrated energy.
- Transmission coefficient.
- Reflection coefficient.
- Attenuation.
- Frequency response.
- Mass.
- Stress constraints.

Ensure objective functions use clearly defined physical quantities.

## 7.4 Multi-objective optimization

Support trade-offs between:

- Focusing performance.
- Bandwidth.
- Mass.
- Manufacturing complexity.
- Mechanical strength.
- Material usage.
- Frequency robustness.

Preserve non-dominated design alternatives.

## 7.5 Inverse design

Allow users to specify desired wave behavior and optimize the structure toward it.

For example:

- Desired focal position.
- Desired operating frequency.
- Desired band gap.
- Desired transmission attenuation.
- Desired spatial energy distribution.

Use the existing optimization architecture.

Do not introduce a separate optimization engine.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: DESIGN, Make , first-class
  - evidence: 'DESIGN' [head]; 'Make ' [head]; 'first-class' [head]; 'Allow' [body]; 'Create' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 13 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Metamaterial optimization integration. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 13 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Metamaterial optimization integration. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000138
- Evidence: pending
