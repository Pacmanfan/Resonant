# Request: # 16. Demo Studio Integration

Create:

**Demo R — Computing With Waves**

This 

**Request ID:** REQ-CHAT-20261128-152
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:31:06-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 16. Demo Studio Integration

Create:

**Demo R — Computing With Waves**

This should be a flagship scientific demonstration of physical information processing.

The presentation should show:

1. The computational problem.
2. The physical network.
3. The input information.
4. Wave excitation.
5. Propagation and interference.
6. Resonant interaction.
7. Physical transformation.
8. Output measurement.
9. Decoding.
10. Digital reference comparison.
11. Accuracy and uncertainty.
12. Physical interpretation.

Use the Demo Studio architecture and Milestone 29's cinematic presentation capabilities.

Use Milestone 28 visualization techniques where appropriate.

Provide camera choreography that makes the physical network understandable.

Show the wave field and computational result in synchronized views.

Include at least one configuration change demonstrating a different physical response.

The demonstration must distinguish simulation from experimental measurement.

Do not imply that RAPN-1 is a manufactured physical computer unless actual hardware has been constructed and measured.

The demo must run unattended and produce a complete artifact manifest.

# 19. Testing Requirements

Add comprehensive tests covering:

### Architecture
- Physical computing model creation.
- Configuration serialization.
- Provenance.
- Reproducibility.
- Version compatibility.

### Encoding
- Amplitude encoding and decoding.
- Phase encoding and decoding.
- Frequency encoding and decoding.
- Time-domain encoding and decoding.
- Invalid encoding rejection.
- Noise tolerance.

### Physical operations
- Interference.
- Complex superposition.
- Resonant filtering.
- Coupled resonator response.
- Multi-channel response.
- Configuration-dependent response.

### Numerical integrity
- Analytical reference comparisons.
- Solver convergence.
- Energy accounting.
- Phase accuracy.
- Frequency resolution.
- Stability.

### Readout
- Measurement models.
- Calibration.
- Noise.
- Quantization.
- Decoding accuracy.
- Uncertainty propagation.

### Benchmarking
- Digital reference correctness.
- Error metrics.
- Repeatability.
- Energy-boundary calculations.
- Robustness analysis.

### Integration
- Physical Computing Studio.
- Existing solvers.
- Visualization.
- Laboratory.
- Automation and MCP.
- Demo Studio.
- Export and import.

### Regression
- Existing demos.
- Existing acoustic and mechanical simulations.
- Existing programmable structures.
- Existing material and energy-accounting workflows.
- Existing automation functionality.

Add focused GUI tests for the new workspace and important end-to-end workflows.

Do not make tests depend on unavailable laboratory hardware.

---

# 20. Documentation and Scientific Governance

Create or update:

- Physical Computing architecture documentation.
- Information encoding documentation.
- Physical network modeling documentation.
- Operation and reference-model documentation.
- Measurement and decoding documentation.
- Benchmark methodology.
- RAPN-1 reference study.
- Demo R documentation.
- API and MCP documentation.
- Fidelity and limitations documentation.
- Validation procedures.
- `IMPLEMENTATION_STATUS.md`.
- `DEMO_CATALOG.md`.
- Relevant architecture and coverage reports.

Record the architectural decisions using the established ADR process.

Create the appropriate WORK and VER records.

Update feature coverage to reflect the actual implemented capabilities.

Do not mark unsupported operations complete.

# 22. Completion Criteria

This milestone is complete only when:

- A reusable physical information-processing architecture exists.
- Information encoding and decoding are explicit and testable.
- Physical wave operations reuse existing simulation infrastructure.
- Resonator networks can be designed and evaluated as processing systems.
- At least three defensible operations are demonstrated in RAPN-1.
- At least two physical configurations can be compared.
- Digital reference calculations are available.
- Physical and digital results can be quantitatively compared.
- Measurement noise and uncertainty are represented.
- Energy and performance comparisons use explicit system boundaries.
- The Physical Computing Studio is functional.
- Experimental Laboratory integration is functional.
- Automation and MCP interfaces are documented and tested.
- Demo R runs unattended and produces its artifact manifest.
- All new functionality has appropriate tests.
- Existing functionality remains intact.
- Scientific limitations are documented honestly.
- ADR, WORK, VER, status, and coverage records are complete.

Run the full project-mandated T2 completion gate:

- Core tests.
- GUI tests.
- CMake build.
- CTest.
- Relevant audits.
- Integration and regression tests.
- Demo execution.
- Packaging or distribution checks required by the current project process.

Resolve failures or document genuine external blockers with evidence.

Commit and push the completed work according to established repository conventions.

Do not declare completion based on compilation alone.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Create, Integration
  - evidence: 'Integration' [head]; 'Create' [head]; 'should show' [body]; 'Milestone' [body]; 'capabilities' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 10 of 10 of Prompt 36 (REQ-CHAT-20261128-143, wave-field computing and physical information processing): Demo R and release verification. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 10 of 10 of Prompt 36 (REQ-CHAT-20261128-143, wave-field computing and physical information processing): Demo R and release verification. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000157
- Evidence: pending
