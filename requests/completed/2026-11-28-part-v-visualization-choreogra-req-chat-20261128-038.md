# Request: # PART V — VISUALIZATION CHOREOGRAPHY

Integrate directly with Milestone 28.

A 

**Request ID:** REQ-CHAT-20261128-038
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:00-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART V — VISUALIZATION CHOREOGRAPHY

Integrate directly with Milestone 28.

A demonstration must be capable of changing visualization configurations during execution.

## 5.1 Visualization layer sequencing

Support:

- Adding layers.
- Removing layers.
- Hiding layers.
- Changing opacity.
- Changing color maps.
- Changing thresholds.
- Changing vector density.
- Changing particle density.
- Changing volume rendering settings.
- Changing rendering technique.

## 5.2 Multitechnique demonstrations

Support coordinated combinations of:

- Volumetric clouds.
- Density maps.
- Particle systems.
- Vector fields.
- Streamlines.
- LIC.
- Isosurfaces.
- Cross-sections.
- Tensor glyphs.
- Wavefronts.
- Deformation.
- Energy-flow visualization.

## 5.3 Synchronized views

Allow demonstrations to coordinate:

- 3D geometry.
- 2D cross-sections.
- Field plots.
- Time series.
- Spectrograms.
- Energy accounting.
- Numerical readouts.
- Experimental comparisons.

All views must share the correct simulation time and data source.

## 5.4 Scientific focus

Support spotlighting specific physical phenomena.

Examples:

- Isolate an acoustic pressure field.
- Highlight a resonance mode.
- Illuminate a region of concentrated energy.
- Display the E-field while hiding other field components.
- Reveal the H-field.
- Show a tensor field's principal direction.
- Highlight a material interface.
- Display a thermal gradient.

## 5.5 Visual comparison sequences

Allow demonstrations to transition between:

- Before and after.
- Input and output.
- Uniform and optimized.
- Bare and coated structures.
- Uncalibrated and calibrated models.
- Simulation and measurement.
- Original and modified material architectures.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Integrate, Milestone
  - evidence: 'Integrate' [head]; 'Milestone' [head]; 'Support' [body]; 'Adding' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 6 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Visualization choreography. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 6 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Visualization choreography. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000211
- Evidence: pending
