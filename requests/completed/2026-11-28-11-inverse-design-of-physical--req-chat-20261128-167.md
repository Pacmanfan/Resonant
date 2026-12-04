# Request: # 11. Inverse Design of Physical Computation

Integrate the existing optimizatio

**Request ID:** REQ-CHAT-20261128-167
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:44:24-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 11. Inverse Design of Physical Computation

Integrate the existing optimization and inverse-design infrastructure.

Allow the engineer to specify a computational objective and search for a physical configuration that performs it.

Optimization variables may include:

- Electrode voltage.
- Electrode activation.
- Material-state distribution.
- Local constitutive properties.
- Orientation fields.
- Resonator geometry.
- Coupling strength.
- Damping.
- Boundary conditions.
- Input and output locations.
- Physical topology.

Respect all actual material and structural constraints.

Support multiobjective optimization for:

- Output accuracy.
- Frequency bandwidth.
- Signal-to-noise ratio.
- Physical size.
- Electrical control energy.
- Switching time.
- Robustness.
- Manufacturing complexity.
- Readout complexity.
- Repeatability.

The optimizer must not directly assign desired outputs or transfer functions.

It must solve for physically realizable configurations.

Support uncertainty-aware optimization and robustness testing.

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
  - evidence: 'Integrate' [head]; 'Allow' [body]; 'objective' [body]; 'Support' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 5 of 10 of Prompt 37 (REQ-CHAT-20261128-163, programmable wave-field computing): Physical network designer and inverse design of physical computation. Extends the first Prompt 36's physical-computing architecture (REQ-CHAT-20261128-143..152) and the field-programmable materials (-153..162); no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 5 of 10 of Prompt 37 (REQ-CHAT-20261128-163, programmable wave-field computing): Physical network designer and inverse design of physical computation. Extends the first Prompt 36's physical-computing architecture (REQ-CHAT-20261128-143..152) and the field-programmable materials (-153..162); no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000199
- Evidence: pending
