# Request: # 16. Experimental Laboratory Integration

Extend the Experimental Laboratory to

**Request ID:** REQ-CHAT-20261128-162
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:40:34-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 16. Experimental Laboratory Integration

Extend the Experimental Laboratory to support characterization and validation of field-responsive materials.

Support:

- Material characterization.
- Voltage-dependent response measurements.
- Frequency-dependent measurements.
- Hysteresis characterization.
- Switching-time measurement.
- Repeated cycling.
- Temperature-dependent behavior.
- Calibration.
- Independent validation.
- Measurement uncertainty.

Allow imported measurement files.

Preserve original measurements.

Use calibration data to create new material revisions rather than silently altering existing models.

Support comparison between predicted and measured material response.

Where actual material samples or electrical test equipment are unavailable, complete the software architecture and use clearly labeled synthetic examples.

Do not claim experimental validation from synthetic data.

# 18. Demo Studio Integration

Create:

**Demo S — A Material That Changes Its Mind**

The demonstration should show:

1. A conventional fixed-property material.
2. The introduction of field-responsive material regions.
3. Electrode layout.
4. Applied electrical control.
5. Internal material-state changes.
6. Constitutive-property changes.
7. Elastic-wave propagation.
8. The resulting change in energy distribution.
9. A second control configuration.
10. Quantitative baseline comparison.
11. Energy and operating-limit analysis.

Use existing Demo Studio and cinematic presentation infrastructure.

Show the control field, material state, and wave field in synchronized views.

Use actual simulation outputs.

Clearly identify the demonstration as numerical simulation unless experimental data is genuinely available.

The demo must run unattended and produce its complete artifact manifest.

# 20. Testing and Numerical Verification

Add comprehensive tests.

### Material architecture
- Material-state creation.
- State serialization.
- Constitutive model selection.
- Provenance.
- Spatial material regions.
- Revision behavior.

### Electrical control
- Electrode geometry.
- Potential boundary conditions.
- Electric-field calculation.
- Voltage limits.
- Field distribution.
- Control-region addressing.

### Constitutive response
- Field-induced strain.
- Piezoelectric coupling.
- State-dependent properties.
- Anisotropy.
- Orientation transformations.
- Hysteresis where implemented.
- Relaxation where implemented.

### Multiphysics
- Electrical-mechanical coupling.
- Material-state evolution.
- Prestress.
- Wave propagation.
- Energy balance.
- Numerical stability.

### Wave-field behavior
- Baseline versus controlled configuration.
- Focusing metrics.
- Wave-routing objectives.
- Reflection and transmission.
- Resonance changes.
- Configuration comparisons.

### Optimization
- Control-field constraints.
- Physical feasibility.
- Objective evaluation.
- Sensitivity.
- Reproducibility.

### Energy and reliability
- Electrical energy accounting.
- Dissipation.
- Switching limits.
- Breakdown constraints.
- Operating-envelope checks.

### Integration
- Field-Programmable Materials Studio.
- Existing material systems.
- Existing solvers.
- Visualization.
- Optimization.
- Experimental Laboratory.
- Automation and MCP.
- Demo Studio.

### Regression
- Existing material workflows.
- Piezoelectric simulations.
- Metamaterial simulations.
- Architected matter.
- Programmable structures.
- Existing energy accounting.
- Existing demos.

Add GUI and end-to-end tests for the reference application.

Do not require laboratory hardware for automated testing.

---

# 21. Documentation and Architectural Governance

Create or update:

- Field-Programmable Constitutive Materials architecture.
- Material-state model documentation.
- Electrical control and electrode documentation.
- Field-responsive material mechanism documentation.
- Constitutive modeling documentation.
- Multiphysics coupling documentation.
- EPEWL-1 reference application.
- Demo S documentation.
- Experimental validation procedures.
- API and MCP documentation.
- Model-fidelity and limitations documentation.
- `IMPLEMENTATION_STATUS.md`.
- `DEMO_CATALOG.md`.
- Feature coverage reports.

Record architectural decisions through ADRs.

Create appropriate WORK and VER records.

Explicitly document:

- What physical mechanisms are implemented.
- Which material families are supported.
- Which properties can actually change.
- Which changes are intrinsic versus effective.
- Which mechanisms are simulated versus experimentally validated.
- Which proposed mechanisms remain future work.

Do not mark an architecture extension complete merely because an interface or placeholder exists.

# 23. Completion Criteria

This milestone is complete only when:

- Field-programmable material architecture exists.
- Material internal state is spatially and temporally represented.
- Constitutive models can depend on supported control fields and material states.
- At least one genuine field-responsive physical mechanism is implemented.
- Electrical control and electrode configurations are represented.
- The electric field is calculated or explicitly approximated with disclosed limitations.
- Material response is coupled to existing mechanical and wave physics.
- Spatially varying material properties can be evaluated.
- At least one field-controlled elastic-wave transformation is demonstrated.
- Baseline and controlled configurations can be quantitatively compared.
- The inverse-design architecture can optimize physically achievable control configurations.
- Operating limits and energy costs are represented to the extent supported.
- Field-Programmable Materials Studio is functional.
- Experimental Laboratory integration is available.
- EPEWL-1 is reproducible.
- Demo S runs unattended and produces its artifact manifest.
- Automation and MCP interfaces are documented and tested.
- Numerical verification and regression tests pass.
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
  - classifier_reason: request statement is framed as feature: Extend, Integration
  - evidence: 'Integration' [head]; 'Extend' [head]; 'Support' [body]; 'Allow' [body]; 'create' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 10 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Laboratory and Demo S integration, verification and completion. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 10 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Laboratory and Demo S integration, verification and completion. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000225
- Evidence: pending
