# Request: # PART VIII — WAVE AND PHASE VISUALIZATION

Develop dedicated visualization tech

**Request ID:** REQ-CHAT-20261128-020
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:34:12-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART VIII — WAVE AND PHASE VISUALIZATION

Develop dedicated visualization techniques for wave physics.

## 8.1 Wavefronts

Support:

- Propagating wavefront surfaces.
- Phase fronts.
- Amplitude envelopes.
- Reflected waves.
- Refracted waves.
- Diffracted waves.
- Standing waves.

## 8.2 Phase visualization

Support cyclic phase color maps.

Allow simultaneous visualization of:

- Phase by hue.
- Magnitude by brightness.
- Amplitude by opacity.

Provide phase wrapping controls.

## 8.3 Interference

Provide visualization of:

- Constructive interference.
- Destructive interference.
- Standing-wave nodes.
- Antinodes.
- Spatial interference patterns.

## 8.4 Wave propagation animation

Support:

- Time-dependent wave propagation.
- Frequency-domain phase animation.
- Group and phase velocity visualization.
- Wave packet propagation where supported.
- Multiple frequency components.

Do not infer group velocity from phase velocity or vice versa.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Develop
  - evidence: 'Develop' [head]; 'Support' [body]; 'Support' [body]; 'Allow' [body]; 'Provide' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 9 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Complex fields and wavefront visualization. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 9 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Complex fields and wavefront visualization. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000122
- Evidence: pending
