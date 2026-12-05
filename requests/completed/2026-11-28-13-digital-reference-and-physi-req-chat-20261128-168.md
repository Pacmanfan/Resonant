# Request: # 13. Digital Reference and Physical Benchmarking

Every computational operation

**Request ID:** REQ-CHAT-20261128-168
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:44:24-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 13. Digital Reference and Physical Benchmarking

Every computational operation must have a defined digital reference.

Where possible, compare:

1. Analytical reference.
2. Conventional digital numerical reference.
3. Simulated physical-system output.
4. Experimental physical-system output.

Not every operation will have all four.

Record the available references and their provenance.

Support appropriate metrics:

- Absolute error.
- Relative error.
- RMS error.
- Normalized error.
- Phase error.
- Amplitude error.
- Correlation coefficient.
- Signal-to-noise ratio.
- Repeatability.
- Robustness.
- Sensitivity.
- Throughput.
- Latency.

For suitable operations, compare:

- Accuracy.
- Processing latency.
- Throughput.
- Energy consumption.
- Physical size.
- Hardware complexity.
- Calibration burden.
- Readout overhead.
- Reconfiguration overhead.

Energy comparisons must use equivalent system boundaries.

Include excitation, actuation, sensing, digitization, control, and supporting electronics where applicable.

Do not compare a passive physical resonator's energy consumption with the energy consumption of an entire digital computing system.

Do not claim superior speed, efficiency, or accuracy without defensible evidence.

---

# 14. Noise, Precision, and Information Capacity

Establish a quantitative reliability framework.

Investigate:

- Input signal-to-noise ratio.
- Output signal-to-noise ratio.
- Channel crosstalk.
- Dynamic range.
- Phase noise.
- Frequency drift.
- Material tolerances.
- Temperature variation.
- Coupling variation.
- Measurement repeatability.
- Calibration sensitivity.
- Material-state reproducibility.

Where justified, estimate information capacity and distinguishable output states.

Define the measurement resolution, noise assumptions, decision criteria, and error probability.

Do not substitute theoretical channel capacity for demonstrated practical information capacity.

Support Monte Carlo analysis and uncertainty propagation where existing infrastructure permits.

Report how many reliably distinguishable states the physical system can actually support under specified conditions.

# 21. Numerical Integrity and Scientific Limitations

Establish explicit verification for:

- Solver convergence.
- Time-step stability.
- Frequency resolution.
- Boundary-condition validity.
- Mesh discretization.
- Numerical dispersion.
- Energy conservation.
- Phase accuracy.
- Coupling stability.
- Transient settling.
- Sampling and aliasing.
- Material-state validity.

A numerically computed transfer function must not be presented as a measured one.

A linear model must not be presented as validating nonlinear operation.

A reduced-order model must disclose omitted physical effects.

A material-control configuration must not be presented as physically realizable if the underlying material mechanism cannot produce it.

Use consistent fidelity labels throughout the UI, API, reports, and demonstrations.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: PERFORMANCE (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests PERFORMANCE: performance/resource symptoms dominate the request body)
  - evidence: 'Support' [body]; 'must use' [body]; 'framework' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 6 of 10 of Prompt 37 (REQ-CHAT-20261128-163, programmable wave-field computing): Benchmarking, reliability, noise and information capacity, numerical integrity. Extends the first Prompt 36's physical-computing architecture (REQ-CHAT-20261128-143..152) and the field-programmable materials (-153..162); no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 6 of 10 of Prompt 37 (REQ-CHAT-20261128-163, programmable wave-field computing): Benchmarking, reliability, noise and information capacity, numerical integrity. Extends the first Prompt 36's physical-computing architecture (REQ-CHAT-20261128-143..152) and the field-programmable materials (-153..162); no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000205
- Evidence: pending
