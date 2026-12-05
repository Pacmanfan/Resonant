# Request: # 14. Field-Programmable Materials Workspace

Create a dedicated workspace:

**F

**Request ID:** REQ-CHAT-20261128-160
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:40:34-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 14. Field-Programmable Materials Workspace

Create a dedicated workspace:

**Field-Programmable Materials Studio**

Integrate it into existing RESONANT navigation.

The workspace should provide:

### A. Material Mechanism Designer

Select a material family and its supported physical mechanism.

Display the constitutive model, state variables, valid operating range, and model fidelity.

### B. Material State Editor

Define baseline and field-dependent material states.

Allow local and spatially varying state configuration.

### C. Electrode and Control Designer

Design electrode geometry, segmentation, voltage configuration, and control channels.

### D. Field Visualization

Display electric potential and electric-field distribution where available.

### E. Constitutive Property Visualization

Display spatial distributions of stiffness, anisotropy, damping, prestress, and other supported properties.

### F. Multiphysics Simulation

Run coupled electrical, material-state, mechanical, and wave simulations.

### G. Wave-Field Evaluation

Evaluate the effect of the programmed material on propagation, focusing, scattering, resonance, and energy routing.

### H. Inverse Design

Specify a desired wave-field objective and optimize the material-control configuration.

### I. State Transition Designer

Define and evaluate changes between material configurations.

### J. Validation and Provenance

View calibration, uncertainty, operating limits, and validation status.

Reuse existing editors, panels, visualization, and simulation infrastructure.

Do not create a monolithic interface.

---

# 15. Universal Scientific Visualization Integration

Use the existing Universal Scientific Visualization Engine.

Provide synchronized visualization of:

1. Electrical control geometry.
2. Applied potential.
3. Electric-field distribution.
4. Material internal state.
5. Local constitutive-property distribution.
6. Mechanical strain and stress.
7. Wave propagation.
8. Energy distribution.
9. Material-state transitions.
10. Measurement and uncertainty.

Support:

- Spatial stiffness maps.
- Anisotropy orientation glyphs.
- Material-state fields.
- Electric-field vectors.
- Wave propagation.
- Interference.
- Dynamic focusing.
- Energy-flow visualization.
- Configuration comparison.
- Time-synchronized playback.

A user must be able to see how an electrical control input changes the material, and how that material change alters the wave field.

The visualization must be driven by actual simulation or measurement results.

# 19. Automation and MCP

Expose the architecture through existing automation infrastructure.

Support:

- Creating field-programmable materials.
- Selecting material mechanisms.
- Configuring material states.
- Defining spatial property fields.
- Creating electrode layouts.
- Setting electrical control conditions.
- Calculating electric-field distributions.
- Evaluating material response.
- Running coupled simulations.
- Evaluating wave-field behavior.
- Running inverse design.
- Performing sensitivity analysis.
- Comparing configurations.
- Creating Laboratory experiments.
- Exporting reports and data.

Use existing job management, cancellation, provenance, and service conventions.

Document stable schemas.

Do not allow automation to bypass physical operating limits or model-fidelity restrictions.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Create
  - evidence: 'Create' [head]; 'Integrate' [body]; 'should provide' [body]; 'Allow' [body]; 'Design' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 8 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Field-Programmable Materials Studio, visualization and automation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 8 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Field-Programmable Materials Studio, visualization and automation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000214
- Evidence: pending
