# Request: # 9. Integrated design optimization

The harvester must become a genuine enginee

**Request ID:** REQ-CHAT-20261128-118
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:58-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 9. Integrated design optimization

The harvester must become a genuine engineering optimization problem.

Reuse the existing optimization infrastructure.

Allow the user to select design variables from the supported model:

- Resonator dimensions.
- Resonator mass.
- Material properties.
- Grading profiles.
- Lattice parameters.
- Metamaterial geometry.
- Unit-cell dimensions.
- Number and placement of resonators.
- Transducer dimensions and location.
- Piezoelectric material.
- Electrical load.
- Damping and coupling parameters.

## 9.1 Objective functions

Support objective functions such as:

- Maximum average electrical power.
- Maximum useful energy over a specified interval.
- Maximum overall efficiency.
- Maximum operating bandwidth.
- Maximum power density.
- Maximum energy per unit mass.
- Minimum mass for a target output.
- Minimum stress for a target output.
- Maximum robustness across a frequency range.

Allow multiobjective optimization where supported.

For example:

- Maximize electrical output.
- Minimize device mass.
- Minimize peak stress.
- Maximize bandwidth.
- Maintain manufacturability.

Do not collapse multiple objectives into an arbitrary weighted sum without exposing the weights and their meaning.

## 9.2 Constraints

Implement physically meaningful constraints:

- Maximum stress.
- Maximum strain.
- Maximum displacement.
- Maximum temperature if thermal coupling is actually modeled.
- Material property bounds.
- Geometric constraints.
- Manufacturing limitations.
- Minimum feature sizes.
- Electrical voltage and current limits.
- Required operating frequency range.

The optimizer must reject infeasible candidates and explain why.

## 9.3 Robustness and uncertainty

Include uncertainty analysis using the existing uncertainty infrastructure.

Investigate sensitivity to:

- Material-property variation.
- Manufacturing tolerances.
- Damping variation.
- Source-frequency variation.
- Incident amplitude variation.
- Electrical load variation.
- Temperature variation, if supported.

Distinguish deterministic optimization from robust or probabilistic optimization.

Do not label a design robust merely because it performs well at one nominal operating point.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: PERFORMANCE (confidence high)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests PERFORMANCE: performance/resource problem in the request statement: optimization)
  - evidence: 'must become' [head]; 'Reuse' [body]; 'Allow' [body]; 'Support' [body]; 'objective' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 5 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Optimization and uncertainty. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 5 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Optimization and uncertainty. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000150
- Evidence: pending
