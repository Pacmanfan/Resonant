# Request: # 10. Physical Computation Versus Digital Reference

This is one of the most imp

**Request ID:** REQ-CHAT-20261128-147
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:31:05-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 10. Physical Computation Versus Digital Reference

This is one of the most important requirements of the milestone.

Every computational operation must have a defined reference implementation.

Where practical, compare:

1. Analytical reference.
2. Conventional digital numerical reference.
3. Simulated physical-system output.
4. Experimental physical-system output.

Not every operation will have all four.

Record which references are available and why.

Define metrics appropriate to the operation:

- Absolute error.
- Relative error.
- RMS error.
- Normalized error.
- Phase error.
- Amplitude error.
- Correlation coefficient.
- Signal-to-noise ratio.
- Repeatability.
- Robustness to parameter variation.
- Sensitivity to input perturbations.

For suitable operations, compare:

- Accuracy.
- Latency.
- Throughput.
- Energy consumption.
- Physical size.
- Hardware complexity.
- Calibration burden.
- Readout overhead.
- Reconfiguration overhead.

Energy comparisons must include the complete system boundary.

For example, a physical filtering network must account for excitation, actuation where applicable, sensing, digitization, control, and supporting electronics.

Do not compare the energy consumed by a physical resonator alone against the energy consumed by a complete digital processing system.

Do not claim that physical computing is faster, more efficient, or more accurate without measurements or defensible calculations.

Provide a benchmark report with explicit operating conditions and confidence or uncertainty information.

---

# 11. Noise, Precision, and Information Capacity

Establish a quantitative framework for information-processing reliability.

Investigate:

- Input signal-to-noise ratio.
- Output signal-to-noise ratio.
- Channel crosstalk.
- Dynamic range.
- Phase noise.
- Frequency drift.
- Component tolerance.
- Thermal variation.
- Coupling variation.
- Measurement repeatability.
- Calibration sensitivity.

Where justified, estimate information capacity or distinguishable output states.

Do not use theoretical channel capacity as a substitute for measured practical capacity.

For any reported number of distinguishable states, define the measurement resolution, noise model, decision criteria, and error probability.

Support Monte Carlo uncertainty propagation where the existing infrastructure allows it.

Allow robustness analysis across manufacturing tolerances and environmental conditions.

# 18. Numerical Integrity and Scientific Limitations

Physical computing can be especially sensitive to numerical errors.

Establish explicit checks for:

- Solver convergence.
- Time-step stability.
- Frequency resolution.
- Boundary-condition validity.
- Mesh or spatial discretization.
- Numerical dispersion.
- Energy conservation.
- Phase accuracy.
- Coupling stability.
- Transient settling.
- Sampling and aliasing.

A numerically computed transfer function must not be presented as a measured transfer function.

A linear model must not be presented as validating nonlinear behavior.

A reduced-order model must disclose omitted physical effects.

Where a solver cannot support a proposed operation, report the limitation and do not fabricate a result.

Use fidelity labels consistently across the UI, reports, API, and Demo Studio.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: milestone
  - evidence: 'milestone' [head]; 'must include' [body]; 'Provide' [body]; 'framework' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 5 of 10 of Prompt 36 (REQ-CHAT-20261128-143, wave-field computing and physical information processing): Benchmarking and reliability: digital references, error metrics, noise, uncertainty, system boundaries. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 5 of 10 of Prompt 36 (REQ-CHAT-20261128-143, wave-field computing and physical information processing): Benchmarking and reliability: digital references, error metrics, noise, uncertainty, system boundaries. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000125
- Evidence: pending
