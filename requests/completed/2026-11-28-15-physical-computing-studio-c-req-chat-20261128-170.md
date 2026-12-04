# Request: # 15. Physical Computing Studio

Create a dedicated workspace:

**Physical Compu

**Request ID:** REQ-CHAT-20261128-170
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:44:24-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 15. Physical Computing Studio

Create a dedicated workspace:

**Physical Computing Studio**

It must integrate with existing RESONANT navigation and design conventions.

Provide modular panels.

### A. Computational Task Designer

Define the computational task, input, expected output, operation, and precision requirements.

### B. Physical Architecture Designer

Create or import a physical network.

Reuse existing geometry, material, resonator, metamaterial, and programmable-structure editors.

### C. Material Programming

Configure local material states, electrode layouts, control fields, and state transitions.

### D. Input Encoding

Configure excitation signals, amplitude, phase, frequency, spatial distribution, and timing.

### E. Physical Simulation

Run the appropriate existing solvers.

Show the physical process, internal state, and output response.

### F. Readout and Decoding

Configure virtual or experimental sensors and output decoding.

### G. Digital Reference

Run a conventional numerical reference.

### H. Benchmarking

Compare outputs, accuracy, latency, energy, robustness, and uncertainty.

### I. Configuration Comparison

Compare multiple physical implementations of the same task.

### J. Experimental Validation

Send suitable designs and measurement plans to the Experimental Laboratory.

### K. Provenance

Preserve every input, material configuration, model version, solver setting, calibration profile, and result.

---

# 16. Scientific Visualization

Integrate with the Universal Scientific Visualization Engine.

Provide synchronized views of:

1. Input information.
2. Input encoding.
3. Electrical control field.
4. Material-state distribution.
5. Constitutive-property distribution.
6. Physical network.
7. Wave propagation.
8. Interference and resonance.
9. Output measurements.
10. Decoded output.
11. Digital reference.
12. Error and uncertainty.

Support:

- Wave propagation through programmable materials.
- Dynamic material-state visualization.
- Amplitude and phase fields.
- Resonant modes.
- Coupling relationships.
- Signal routing.
- Transfer-function magnitude and phase.
- Configuration transitions.
- Energy distribution.
- Measurement locations.
- Error maps.

Allow an engineer to follow a computational operation from input to physical transformation to output.

All visualizations must use actual simulation or measurement data.

# 20. Automation and MCP Integration

Expose the physical computing architecture through existing automation infrastructure.

Support operations to:

- Create a physical computing system.
- Define computational tasks.
- Configure input encoding.
- Build physical networks.
- Configure material states.
- Configure electrical control.
- Run physical simulations.
- Calculate transfer functions.
- Decode outputs.
- Run digital references.
- Benchmark results.
- Compare configurations.
- Perform robustness analysis.
- Export results.
- Create Laboratory experiments.

Use existing service conventions, job management, cancellation, and provenance.

Document stable schemas.

Do not expose operations that silently substitute digital calculations for physical computation.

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
  - evidence: 'Create' [head]; 'integrate' [body]; 'Provide' [body]; 'Create' [body]; 'Reuse' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 8 of 10 of Prompt 37 (REQ-CHAT-20261128-163, programmable wave-field computing): Physical Computing Studio (programmable), visualization and automation. Extends the first Prompt 36's physical-computing architecture (REQ-CHAT-20261128-143..152) and the field-programmable materials (-153..162); no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 8 of 10 of Prompt 37 (REQ-CHAT-20261128-163, programmable wave-field computing): Physical Computing Studio (programmable), visualization and automation. Extends the first Prompt 36's physical-computing architecture (REQ-CHAT-20261128-143..152) and the field-programmable materials (-153..162); no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000207
- Evidence: pending
