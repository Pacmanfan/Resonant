# Request: # 12. Physical Information Processing Workspace

Create a dedicated workspace na

**Request ID:** REQ-CHAT-20261128-149
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:31:05-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 12. Physical Information Processing Workspace

Create a dedicated workspace named:

**Physical Computing Studio**

It must integrate with existing RESONANT navigation and design conventions.

The workspace should provide:

### A. Operation Designer

Create and configure computational tasks.

Select operation type, inputs, expected outputs, precision requirements, and reference implementation.

### B. Physical Network Designer

Construct or import a physical computational network.

Reuse existing geometry, resonator, material, and programmable-structure editors where possible.

### C. Encoding and Excitation

Configure input channels, encoding schemes, excitation signals, phase references, and timing.

### D. Simulation and Analysis

Run physical simulations using existing solvers.

Display input and output signals, physical fields, transfer functions, and relevant internal state.

### E. Measurement and Decoding

Configure virtual or experimental sensors, calibration, and output decoding.

### F. Digital Reference

Run a conventional reference calculation for comparison.

### G. Benchmarking

Compare physical and digital results.

Show accuracy, latency, energy, robustness, and uncertainty with clear system boundaries.

### H. Configuration Comparison

Compare different physical networks or configurations performing the same task.

### I. Experiment Integration

Send suitable designs and measurement plans to the Experimental Laboratory.

### J. Provenance

Preserve all input data, configurations, model versions, solver settings, calibration profiles, and benchmark results.

Do not create a monolithic UI.

Use modular panels and reusable components.

---

# 13. Integration with Universal Scientific Visualization

Use Milestone 28's Universal Scientific Visualization Engine.

Physical computation requires visualization of both the information and the physical process.

Support:

- Input and output waveform comparisons.
- Amplitude and phase fields.
- Interference patterns.
- Resonator motion.
- Coupled-mode behavior.
- Frequency response.
- Transfer-function magnitude and phase.
- Spatial energy distributions.
- Wave propagation through computational networks.
- Network topology and coupling.
- Signal routing.
- Measurement locations.
- Configuration transitions.
- Error and uncertainty maps.
- Noise and crosstalk visualization.

Provide synchronized views showing:

1. The input information.
2. The physical wave field.
3. The physical network state.
4. The measured output.
5. The decoded result.
6. The digital reference.
7. The error between results.

Allow a user to follow an operation from input to physical transformation to measured output.

Visualizations must be driven by actual solver or measurement data.

Never generate decorative wave patterns and present them as computed physical behavior.

---

# 14. Automation, API, and MCP Integration

Expose the new architecture through the existing automation infrastructure.

Support operations to:

- Create a physical computing design.
- Define computational tasks.
- Configure input encoding.
- Build or modify a physical network.
- Configure excitation and readout.
- Run simulations.
- Calculate transfer functions.
- Decode outputs.
- Run digital references.
- Benchmark results.
- Compare configurations.
- Perform robustness studies.
- Export results.
- Create Laboratory experiments.

Use existing service conventions.

Expose stable, documented schemas.

Long-running operations must use existing job management and cancellation behavior.

Ensure all automation operations are reproducible and report errors explicitly.

Do not expose an API that silently substitutes digital computation for physical simulation.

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
  - evidence: 'Create' [head]; 'integrate' [body]; 'should provide' [body]; 'Create' [body]; 'Reuse' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 7 of 10 of Prompt 36 (REQ-CHAT-20261128-143, wave-field computing and physical information processing): Physical Computing Studio, visualization and automation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 7 of 10 of Prompt 36 (REQ-CHAT-20261128-143, wave-field computing and physical information processing): Physical Computing Studio, visualization and automation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000142
- Evidence: pending
