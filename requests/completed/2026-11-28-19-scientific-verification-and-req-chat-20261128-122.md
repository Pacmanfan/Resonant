# Request: # 19. Scientific verification and testing

This milestone must be verified as an

**Request ID:** REQ-CHAT-20261128-122
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:59-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 19. Scientific verification and testing

This milestone must be verified as an engineering system, not merely as a UI feature.

Add automated tests covering the following.

## 19.1 Acoustic model

- Plane-wave pressure/intensity relationship under its stated assumptions.
- Correct units and scaling.
- Reflection and transmission behavior.
- Energy accounting at acoustic boundaries.
- Frequency-response consistency.

## 19.2 Mechanical model

- Modal frequencies against analytical reference cases.
- Forced-response behavior.
- Damping behavior.
- Resonator mass and stiffness sensitivity.
- Energy dissipation.

## 19.3 Piezoelectric model

- Open-circuit behavior.
- Short-circuit behavior.
- Load-dependent output.
- Constitutive tensor orientation.
- Voltage, charge, current, and power consistency.
- Electromechanical coupling energy.

## 19.4 Integrated system

- Acoustic-to-mechanical transfer.
- Mechanical-to-electrical conversion.
- Correct coupling direction and signs.
- Energy conservation.
- Correct interval integration.
- No double-counting of internal energy transfers.
- Numerical stability.

## 19.5 Optimization

- Objective evaluation.
- Constraint enforcement.
- Reproducibility.
- Feasible and infeasible candidates.
- Sensitivity to parameter changes.
- Independent verification of the selected optimum.

## 19.6 Laboratory

- Measurement import.
- Unit handling.
- Calibration.
- Independent validation.
- Original-file preservation.
- Revision provenance.

## 19.7 GUI and Demo Studio

- Device creation and editing.
- Configuration persistence.
- Simulation execution.
- Result visualization.
- Design comparison.
- Optimization workflow.
- Report export.
- Demo O execution from a clean state.
- Video export and manifest generation where supported.

Include analytical reference cases and at least one independent numerical or cross-model comparison where feasible.

Tests must not merely verify that a solver returns a nonempty result.

# 22. Documentation and governance

Create or update:

- Architecture documentation.
- Device and component model documentation.
- Physics and equation references.
- Solver fidelity documentation.
- Assumptions and limitations.
- User guide.
- Engineering workflow guide.
- Reference study documentation.
- Demo O documentation.
- `DEMO_CATALOG.md`.
- Feature coverage reports.
- `IMPLEMENTATION_STATUS.md`.

Create the appropriate ADR, WORK item, and VER evidence record using the project's established conventions.

Update all relevant feature-to-demo coverage.

Do not mark a capability complete simply because a class or placeholder UI exists.

# 24. Completion criteria

This milestone is complete only when:

1. REH-1 can be configured and saved.
2. The acoustic input is physically defined.
3. The mechanical resonator is modeled.
4. The piezoelectric conversion stage is genuinely coupled to the supported mechanical model.
5. The electrical load is modeled.
6. Useful electrical output is calculated.
7. The device energy ledger is operational.
8. Energy conservation diagnostics are tested.
9. Frequency-response analysis is available.
10. Conventional and engineered designs can be compared.
11. Optimization operates on actual device parameters.
12. Material architecture and supported metamaterial designs can be evaluated.
13. The integrated workspace is usable.
14. Visualization uses actual simulation data.
15. Laboratory measurements can be imported and compared.
16. Calibration and independent validation remain distinct.
17. Demo O runs from a clean state.
18. Reports and exports preserve provenance.
19. Core, GUI, CMake build, CTest, and relevant audits pass.
20. The formal T2 completion gate passes.
21. ADR, WORK, VER, and project documentation are complete.
22. The work is committed and pushed according to project conventions.

Do not declare success while a mandatory criterion remains unfulfilled. Report partial completion honestly.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: feature, milestone
  - evidence: 'milestone' [head]; 'feature' [head]; 'Add' [body]; 'integration' [body]; 'Objective' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 9 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Verification and completion. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 9 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Verification and completion. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000241
- Evidence: pending
