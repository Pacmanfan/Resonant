# Request: # 17. Experimental Laboratory Integration

Extend the Experimental Laboratory to

**Request ID:** REQ-CHAT-20261128-172
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:44:24-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 17. Experimental Laboratory Integration

Extend the Experimental Laboratory to support physical computing experiments.

Support:

- Physical network identification.
- Excitation definition.
- Sensor configuration.
- Calibration.
- Measurement acquisition.
- Transfer-function estimation.
- Input/output comparison.
- Repeatability assessment.
- Uncertainty estimation.
- Model calibration.
- Independent validation.

Allow imported measurement data where physical acquisition hardware is unavailable.

Preserve original data.

Calibration must create new material or network revisions rather than silently modifying original models.

Independent validation must use measurements not consumed during model fitting.

Clearly distinguish:

- Synthetic data.
- Simulated data.
- Imported experimental data.
- Live experimental data.
- Calibrated model results.
- Independently validated results.

# 19. Demo Studio Integration

Create:

**Demo T — The Programmable Physical Computer**

The demonstration should show:

1. A computational task.
2. A physical acoustic network.
3. Input information.
4. Wave excitation.
5. Material-state programming.
6. Wave propagation and interaction.
7. Physical computation.
8. Output measurement.
9. Decoding.
10. Digital reference comparison.
11. A change in physical configuration.
12. A different resulting operation.
13. Accuracy, uncertainty, and energy analysis.

Use existing Demo Studio and cinematic presentation infrastructure.

Use synchronized visualizations to show the connection between control input, material state, wave behavior, and computational result.

Clearly label numerical simulations and experimental measurements.

Do not imply that PAPN-1 is manufactured hardware unless actual hardware has been constructed and measured.

The demo must run unattended and produce a complete artifact manifest.

# 22. Testing Requirements

Add comprehensive tests.

### Architecture
- Physical computing system creation.
- Task specification.
- Configuration serialization.
- Provenance.
- Reproducibility.
- Version compatibility.

### Encoding
- Amplitude encoding and decoding.
- Phase encoding and decoding.
- Frequency encoding and decoding.
- Temporal encoding and decoding.
- Material-state encoding.
- Invalid encoding rejection.
- Noise tolerance.

### Physical operations
- Interference.
- Complex superposition.
- Resonant filtering.
- Coupled resonator response.
- Multi-channel response.
- Configuration-dependent response.

### Material programming
- Control-field configuration.
- Material-state transitions.
- Constitutive response.
- Electromechanical coupling.
- Property-field updates.
- Operating limits.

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
- Existing acoustic and mechanical simulations.
- Field-programmable materials.
- Metamaterials.
- Programmable structures.
- Energy accounting.
- Existing demos.
- Existing automation workflows.

Add focused GUI and end-to-end tests.

Do not require laboratory hardware for automated testing.

---

# 23. Documentation and Governance

Create or update:

- Physical Computing architecture.
- Information encoding documentation.
- Programmable material integration.
- Physical network modeling.
- Operation library.
- Measurement and decoding.
- Benchmark methodology.
- PAPN-1 reference study.
- Demo T documentation.
- API and MCP documentation.
- Fidelity and limitations.
- Validation procedures.
- `IMPLEMENTATION_STATUS.md`.
- `DEMO_CATALOG.md`.
- Feature coverage reports.

Record architectural decisions using the established ADR process.

Create the appropriate WORK and VER records.

Document precisely which operations are:

- Physically modeled.
- Experimentally validated.
- Reduced-order.
- Digitally computed.
- Hybrid.

Do not mark unsupported operations complete.

# 25. Completion Criteria

This milestone is complete only when:

- A reusable physical computing architecture exists.
- Encoding and decoding are explicit and testable.
- Physical operations reuse existing simulation infrastructure.
- Resonator networks can be designed and evaluated as processing systems.
- Field-programmable material states can alter supported physical processing behavior.
- At least three defensible operations are demonstrated in PAPN-1.
- At least one operation demonstrates material-state-dependent behavior.
- At least two physical configurations can be compared.
- Digital reference calculations are available.
- Physical and digital results can be quantitatively compared.
- Measurement noise and uncertainty are represented.
- Energy and performance comparisons use explicit system boundaries.
- Physical Computing Studio is functional.
- Experimental Laboratory integration is available.
- Automation and MCP interfaces are documented and tested.
- Demo T runs unattended and produces its artifact manifest.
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
- Reference application execution.
- Demo execution.
- Packaging or distribution checks required by the current project process.

Resolve failures or document genuine external blockers with evidence.

Commit and push completed work according to established repository conventions.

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
  - classifier_reason: request statement is framed as feature: Extend, Integration
  - evidence: 'Integration' [head]; 'Extend' [head]; 'Support' [body]; 'Allow' [body]; 'create' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 10 of 10 of Prompt 37 (REQ-CHAT-20261128-163, programmable wave-field computing): Experimental and Demo T integration, verification and completion. Extends the first Prompt 36's physical-computing architecture (REQ-CHAT-20261128-143..152) and the field-programmable materials (-153..162); no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 10 of 10 of Prompt 37 (REQ-CHAT-20261128-163, programmable wave-field computing): Experimental and Demo T integration, verification and completion. Extends the first Prompt 36's physical-computing architecture (REQ-CHAT-20261128-143..152) and the field-programmable materials (-153..162); no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000210
- Evidence: pending
