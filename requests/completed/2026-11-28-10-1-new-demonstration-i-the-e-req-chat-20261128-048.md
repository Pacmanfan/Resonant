# Request: ## 10.1 New demonstration I — The Electric Bell

<badge color="success">Flagship

**Request ID:** REQ-CHAT-20261128-048
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 10.1 New demonstration I — The Electric Bell

<badge color="success">Flagship demonstration</badge>

Implement the foundation for the Electric Bell.

Scientific objective:

Demonstrate the conversion of acoustic excitation into electrical output through a mechanical structure and piezoelectric material.

The intended sequence is:

1. Introduce the bell geometry.
2. Display the acoustic excitation.
3. Reveal the acoustic field.
4. Show pressure and wave propagation.
5. Display mechanical response.
6. Reveal the resonant behavior.
7. Focus on the piezoelectric cantilever or structure.
8. Show mechanical deformation.
9. Display electromechanical coupling.
10. Show electrical output.
11. Display the energy-accounting pathway.
12. Compare input, output, stored and dissipated energy.
13. Present the final numerical results.

Use the most appropriate visualization techniques:

- Volumetric acoustic fields.
- Wavefronts.
- Pressure maps.
- Particle tracers where physically justified.
- Vector fields.
- Structural deformation.
- Electric potential.
- Electrical output plots.
- Energy-flow diagrams.

Important:

The demonstration must use genuinely implemented physics.

The current single-mode piezoelectric cantilever model must not be presented as a complete 3D coupled bell simulation.

If the necessary full coupling is unavailable, implement a scientifically honest demonstration using supported models and explicitly identify the modeled boundaries.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Implement, Introduce, implement, must use
  - evidence: 'Implement' [body]; 'objective' [body]; 'Introduce' [body]; 'must use' [body]; 'implement' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 16 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration I - Electric Bell. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 16 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration I - Electric Bell. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000082
- Evidence: pending
