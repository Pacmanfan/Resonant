# Request: # PART XI — SCIENTIFIC VALIDATION

Validation is a major acceptance requirement.

**Request ID:** REQ-CHAT-20261128-093
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:05-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XI — SCIENTIFIC VALIDATION

Validation is a major acceptance requirement.

## 11.1 Analytical benchmarks

Implement suitable reference cases.

Examples:

- Homogeneous acoustic propagation.
- Plane-wave propagation.
- Reflection at an impedance interface.
- Transmission through layered media.
- One-dimensional periodic acoustic systems.
- Simple resonant inclusion models.
- Analytical band structures where available.

## 11.2 Numerical convergence

Test:

- Mesh refinement.
- Spatial resolution.
- Frequency sampling.
- Eigenvalue convergence.
- Boundary-condition sensitivity.
- Time-step refinement for transient simulations.

## 11.3 Energy verification

For finite structures, calculate energy flow and the relevant reflected, transmitted, absorbed, and stored terms.

Verify the energy balance for the selected physical model.

Do not assume that all apparent attenuation is absorption. It may represent reflection, scattering, or energy outside the measurement boundary.

## 11.4 Dispersion verification

Compare computed dispersion results against suitable analytical or independently implemented reference calculations.

## 11.5 Focusing verification

Verify:

- Focal location.
- Focal dimensions.
- Peak field.
- Integrated target-region energy.
- Concentration ratio.
- Sensitivity to frequency.
- Sensitivity to geometry.

## 11.6 Independent verification

Where possible, compare selected cases against a separate formulation or established reference.

Do not call two executions of the same algorithm independent validation.

## 11.7 Failure reporting

Report failed convergence, invalid boundary conditions, inadequate discretization, and unsupported physical assumptions.

Never silently substitute an approximate result for a failed calculation.

---

# PART XII — FUTURE-PROOF DOMAIN ARCHITECTURE

The initial implementation should focus on acoustics.

However, the design should establish reusable domain interfaces for future wave engineering.

Potential extensions include:

- Elastic metamaterials.
- Flexural-wave structures.
- Electromagnetic metamaterials.
- Photonic crystals.
- Thermal wave control.
- Coupled acoustic-elastic structures.

Do not attempt to implement all these domains in this milestone.

Instead, define the interfaces needed to share:

- Periodic geometry.
- Unit-cell definitions.
- Bloch-wave analysis.
- Dispersion visualization.
- Eigenmode inspection.
- Optimization.
- Uncertainty analysis.
- Demonstration authoring.

Each domain must supply its own correct physical equations and constitutive relationships.

Do not force unrelated physical systems into an inappropriate common solver.

---

# PART XIII — TESTING

Create comprehensive automated tests.

## 13.1 Geometry tests

Test:

- Unit-cell construction.
- Periodic assembly.
- Lattice orientation.
- Material regions.
- Defect placement.
- Graded geometry.
- Geometry validity.

## 13.2 Physics tests

Test:

- Acoustic propagation.
- Interface conditions.
- Resonant inclusion behavior.
- Reflection and transmission.
- Dispersion.
- Band-gap identification.
- Focusing.
- Energy flow.

## 13.3 Optimization tests

Test:

- Objective calculations.
- Parameter bounds.
- Constraint enforcement.
- Multi-objective results.
- Design revision preservation.

## 13.4 Visualization tests

Verify:

- Field values.
- Phase.
- Wavefronts.
- Volumetric rendering.
- Energy vectors.
- Dispersion diagrams.
- Interactive target measurements.
- Comparison views.

## 13.6 Regression

Run relevant existing tests.

Preserve the Electric Bell, acoustic focusing, passive acoustic focusing, and all other existing demonstrations.

# FINAL ACCEPTANCE CRITERIA

Milestone 31 is complete when:

1. A reusable engineered-wave-structure data model exists.
2. Unit-cell geometry is supported.
3. Periodic structures can be assembled and analyzed.
4. The acoustic metamaterial solver is operational.
5. Resonant inclusions are physically modeled.
6. Bloch-Floquet analysis is implemented for supported configurations.
7. Dispersion curves and band structures are calculated.
8. Band gaps are identified and characterized.
9. Finite-structure wave propagation is supported.
10. Reflection and transmission are quantified.
11. Energy focusing is physically calculated.
12. Focusing metrics are quantitatively defined.
13. Effective properties are retrieved where justified.
14. Homogenization validity is reported.
15. Geometry can be optimized using the existing optimization framework.
16. Uncertainty and sensitivity can be examined.
17. The visualization engine displays actual metamaterial behavior.
18. The design workspace is integrated into Resonant.
19. The Energy-Focusing Metamaterial demonstration runs through Demo Studio.
20. A professional video can be produced.
21. Analytical and numerical validation tests pass.
22. Energy-accounting residuals are reported.
23. Existing demonstrations remain functional.
24. Documentation and verification evidence are complete.

For each major capability, explicitly identify whether it is:

- Fully implemented.
- Implemented with limitations.
- Partially implemented.
- Prepared for future work.
- Not implemented.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Create, Design, Implement, Milestone
  - evidence: 'Implement' [body]; 'should establish' [body]; 'reusable' [body]; 'implement' [body]; 'milestone' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 20 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Validation, documentation, and final audits. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 20 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Validation, documentation, and final audits. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000220
- Evidence: pending
