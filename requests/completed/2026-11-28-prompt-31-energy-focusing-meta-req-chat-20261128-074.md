# Request: # PROMPT 31 — ENERGY-FOCUSING METAMATERIALS AND GEOMETRIC WAVE-FIELD ENGINEERING

**Request ID:** REQ-CHAT-20261128-074
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:03-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 31 — ENERGY-FOCUSING METAMATERIALS AND GEOMETRIC WAVE-FIELD ENGINEERING

## Project: RESONANT — Wave Field Engineering Studio

# MISSION

Implement a comprehensive metamaterial and engineered-wave-structure design capability in RESONANT.

This milestone advances Resonant from analyzing waves interacting with ordinary structures to designing structures whose internal geometry, periodicity, topology, material distribution, and resonant behavior deliberately control wave propagation.

The central engineering objective is:

**Design the structure to control the wave.**

RESONANT must allow an engineer to create, analyze, optimize, and visualize engineered structures that can:

- Focus wave energy.
- Redirect wave propagation.
- Suppress selected frequency bands.
- Create localized resonances.
- Control dispersion.
- Manipulate interference.
- Guide waves through selected regions.
- Concentrate energy in specified locations.
- Reduce transmission into protected regions.
- Transform the spatial distribution of wave energy.

The first flagship application will be an energy-focusing acoustic metamaterial.

However, the architecture must be reusable for elastic and other wave domains as the underlying physics becomes available.

This is not simply a geometry-generation project.

It is a physical modeling, numerical analysis, optimization, and scientific visualization capability.

All claimed metamaterial behavior must emerge from the implemented physical model. Do not assign extraordinary effective properties to a structure merely because its geometry looks unusual.

---

# PART I — ARCHITECTURAL AUDIT

Before implementation:

1. Read AGENTS.md and all applicable project instructions.
2. Inspect the existing geometry system.
3. Inspect the geometry-driven energy transformation work from Milestone 19.
4. Inspect the visualization engine from Milestone 28.
5. Inspect the Demo Studio architecture from Milestone 29.
6. Inspect the Electric Bell and energy-conversion architecture from Milestone 30.
7. Inspect the acoustic solver and boundary-condition infrastructure.
8. Inspect the mechanical and elastic solvers.
9. Inspect the material and functionally architected matter systems.
10. Inspect the optimization framework.
11. Inspect the existing meshing, discretization, and geometry export capabilities.
12. Review all existing physical benchmarks and validation tests.

Produce an architecture report identifying:

- Available wave-equation solvers.
- Existing acoustic propagation models.
- Existing elastic wave models.
- Available geometry representations.
- Existing periodic geometry support.
- Existing material-property representations.
- Existing boundary-condition types.
- Existing frequency-domain capabilities.
- Existing transient capabilities.
- Available eigenvalue solvers.
- Existing optimization capabilities.
- Existing field visualization interfaces.

Reuse existing infrastructure.

Do not introduce a separate geometry engine, material database, optimization engine, or visualization framework.

If a prerequisite capability is missing, implement the smallest reusable foundation necessary and document the dependency.

---

# PART II — METAMATERIAL DESIGN MODEL

Introduce a reusable engineered-wave-structure representation.

The model must describe both the physical structure and the intended wave behavior.

## 2.1 Structure definition

Support:

- Unit cells.
- Periodic arrays.
- Finite periodic structures.
- Non-periodic engineered structures.
- Layered structures.
- Graded structures.
- Resonant inclusions.
- Embedded resonators.
- Cavities.
- Channels.
- Lattices.
- Perforated structures.
- Composite material arrangements.

A structure must be representable as a combination of geometry, material regions, interfaces, and physical boundary conditions.

## 2.2 Unit-cell representation

Implement a first-class unit-cell model.

Support:

- Unit-cell dimensions.
- Lattice vectors.
- Cell topology.
- Material regions.
- Internal voids.
- Embedded resonators.
- Interfaces.
- Periodic boundary relationships.
- Orientation.
- Symmetry information.

Support common lattice types where appropriate:

- Square.
- Rectangular.
- Triangular.
- Hexagonal.
- Custom.

Do not assume that a unit cell is always rectangular.

## 2.3 Periodic structures

Allow unit cells to be assembled into finite structures.

Support:

- One-dimensional periodic arrangements.
- Two-dimensional periodic arrangements.
- Three-dimensional periodic arrangements where the geometry and solver support them.
- Variable cell counts.
- Defects.
- Missing cells.
- Modified cells.
- Graded periodicity.
- Spatially varying cell dimensions.

Preserve the distinction between an infinite periodic approximation and a finite physical structure.

## 2.4 Geometry parameters

Expose geometry as editable design parameters.

Examples:

- Lattice spacing.
- Inclusion diameter.
- Cavity dimensions.
- Neck width.
- Channel width.
- Resonator mass.
- Resonator stiffness.
- Membrane thickness.
- Structural thickness.
- Void fraction.
- Material-region dimensions.

Allow parameter constraints and manufacturing bounds.

## 2.5 Material assignment

Support material assignment at:

- Cell level.
- Region level.
- Inclusion level.
- Layer level.
- Interface level.

Support anisotropic and frequency-dependent properties where the underlying solver supports them.

Preserve material provenance and uncertainty.

---

# PART III — PHYSICAL WAVE MODELS

The first implementation target is acoustic metamaterials.

The architecture must not prevent future extension to elastic waves.

## 3.1 Acoustic wave equation

Implement or extend an appropriate acoustic propagation formulation.

For a simple homogeneous lossless medium, use the appropriate wave equation, such as:

\[
\nabla^2 p -
\frac{1}{c^2}
\frac{\partial^2 p}{\partial t^2}
= 0
\]

For frequency-domain analysis, support the corresponding Helmholtz formulation where appropriate:

\[
\nabla^2 p + k^2p = 0
\]

The actual formulation must account for the physical assumptions of the selected medium and model.

Support:

- Homogeneous media.
- Piecewise material regions.
- Appropriate interface conditions.
- Material-dependent wave speed.
- Acoustic impedance.
- Damping and attenuation where modeled.
- Excitation sources.
- Radiation boundaries where available.

Do not apply the homogeneous equation unchanged to every material configuration.

## 3.2 Heterogeneous media

Support spatially varying acoustic properties.

Allow:

- Density fields.
- Bulk modulus fields.
- Sound-speed fields.
- Acoustic impedance fields.
- Damping fields.

Support graded material distributions.

Ensure that interface conditions are physically consistent.

## 3.3 Local resonators

Implement resonant inclusions where appropriate.

Examples:

- Mass-spring resonators.
- Membrane resonators.
- Helmholtz-type cavities.
- Side-branch resonators.
- Embedded mechanical resonators.

Allow coupling between the acoustic field and the resonator.

Calculate resonant response from the physical model.

Do not simply insert an attenuation notch into the frequency response.

## 3.4 Elastic wave foundation

Where the existing mechanical solver permits, establish a reusable elastic-wave analysis interface.

Support the appropriate elastic constitutive and dynamic equations.

Potential future applications include:

- Flexural wave control.
- Elastic band gaps.
- Mechanical waveguides.
- Elastic localization.
- Vibration isolation.

Do not claim a full elastic metamaterial solver if only a simplified mechanical model is available.

## 3.5 Model fidelity

Every result must state whether it uses:

- Analytical unit-cell model.
- Reduced-order model.
- Modal model.
- Frequency-domain spatial model.
- Transient spatial model.
- Fully coupled multiphysics model.

Identify the assumptions and limitations of each.

---

# PART IV — DISPERSION AND BAND-STRUCTURE ANALYSIS

This is a foundational capability.

Implement dispersion analysis for periodic structures.

## 4.1 Bloch-Floquet formulation

Support Bloch-periodic boundary conditions where the chosen discretization and solver permit.

For a periodic field:

\[
u(\mathbf{x}+\mathbf{a})
=
u(\mathbf{x})e^{i\mathbf{k}\cdot\mathbf{a}}
\]

Where:

- \(\mathbf{a}\) is a lattice translation.
- \(\mathbf{k}\) is the Bloch wavevector.

Implement the appropriate formulation for the selected physical domain.

Do not use a periodic-boundary approximation without documenting its assumptions.

## 4.2 Dispersion curves

Calculate frequency versus wavevector.

Support:

- One-dimensional dispersion.
- Two-dimensional reciprocal-space paths.
- Selected three-dimensional paths where feasible.

Provide common high-symmetry paths for supported lattice types.

Allow custom reciprocal-space paths.

## 4.3 Band gaps

Identify frequency intervals with no propagating modes in the modeled periodic system.

Display:

- Lower band edge.
- Upper band edge.
- Band-gap width.
- Relative band-gap width.
- Mode information near the gap.
- Relevant eigenvalue convergence.

Distinguish complete band gaps from directional or partial gaps.

## 4.4 Band visualization

Provide:

- Dispersion diagrams.
- Band diagrams.
- Mode shapes.
- Eigenfrequency lists.
- Mode classification.
- Band-gap highlighting.

Allow selection of a point on the dispersion curve to inspect the corresponding mode.

## 4.5 Mode analysis

Where supported, identify:

- Extended modes.
- Localized modes.
- Resonant modes.
- Symmetry-related modes.
- Modes near band edges.

Do not overstate automated classification when the evidence is ambiguous.

## 4.6 Numerical validation

Validate dispersion calculations against suitable analytical cases.

Examples include:

- Homogeneous periodic media.
- Simple layered acoustic media.
- One-dimensional periodic mass-spring systems.
- Known resonant inclusion models.

Test mesh and eigenvalue convergence.

---

# PART V — WAVE PROPAGATION AND ENERGY CONTROL

The software must be able to demonstrate how engineered structures change the propagation of actual waves.

## 5.1 Finite-structure propagation

Simulate waves through finite metamaterial structures.

Support:

- Incident waves.
- Reflected waves.
- Transmitted waves.
- Scattered waves.
- Localized responses.
- Interference.
- Resonant amplification.
- Attenuation.

Where possible, distinguish reflected, transmitted, absorbed, and stored energy.

## 5.2 Focusing

Implement physically based wave-focusing structures.

Support:

- Geometric focusing.
- Phase-gradient focusing.
- Graded-index focusing.
- Resonant focusing where justified.
- Engineered scattering structures.

Allow the engineer to specify:

- Source location.
- Target location.
- Operating frequency.
- Target region.
- Desired focus size.
- Working distance.

Calculate the resulting field rather than assuming that the target receives the desired energy.

## 5.3 Energy concentration

Provide quantitative measures of focusing.

Examples:

- Peak energy density.
- Average energy density in the target region.
- Integrated target-region energy.
- Background energy density.
- Concentration ratio.
- Focal spot dimensions.
- Spatial distribution.
- Frequency sensitivity.

Define every metric mathematically.

For example, a concentration metric may compare the average energy density within a specified target region to the average energy density in a reference region.

The user must be able to inspect the regions and measurement definitions.

## 5.4 Wave redirection

Support structures that redirect wave propagation.

Calculate:

- Incident direction.
- Reflected direction.
- Transmitted direction.
- Local energy flow.
- Angular distribution.

Distinguish wavefront direction from energy-flow direction when the physics requires it.

## 5.5 Waveguiding

Support engineered structures that confine or guide waves along selected paths.

Where supported, analyze:

- Guided modes.
- Leakage.
- Propagation loss.
- Dispersion.
- Coupling between adjacent guides.

## 5.6 Localization

Support physically justified localization analysis.

Examples:

- Defect states.
- Local resonances.
- Standing-wave localization.
- Spatially concentrated modal energy.

Quantify the localization region.

---

# PART VI — EFFECTIVE MATERIAL PROPERTIES

Introduce an effective-property analysis framework.

This must be scientifically careful.

## 6.1 Effective medium analysis

Where a homogenized description is valid, calculate effective properties from the underlying structure.

For acoustic applications, investigate appropriate effective parameters such as:

- Effective density.
- Effective bulk modulus.
- Effective impedance.
- Effective sound speed.

## 6.2 Homogenization

Support appropriate homogenization methods.

Document:

- Scale separation assumptions.
- Unit-cell requirements.
- Frequency validity range.
- Directional dependence.
- Anisotropy.
- Resonance limitations.

Do not assume that every periodic structure can be represented by a local homogeneous effective medium.

## 6.3 Frequency-dependent properties

Allow effective properties to vary with frequency.

Display:

- Real component.
- Imaginary component.
- Magnitude.
- Phase.
- Uncertainty where available.

## 6.4 Negative effective properties

If the physical model supports them, identify frequency intervals with negative effective parameters.

For example:

- Negative effective density.
- Negative effective bulk modulus.

These claims must be based on a defensible retrieval or homogenization procedure.

Distinguish:

- Negative retrieved effective properties.
- Negative local constitutive properties.
- Anomalous dispersion.
- Resonant scattering.

Do not infer negative material properties merely from a negative slope in a dispersion curve.

## 6.5 Validity reporting

Every effective-property result must include:

- Retrieval method.
- Frequency interval.
- Validity assumptions.
- Applicable geometry.
- Uncertainty.
- Known limitations.

---

# PART VII — DESIGN AND INVERSE DESIGN

Make metamaterial engineering a first-class design activity.

## 7.1 Design objectives

Allow the user to define goals such as:

- Focus at a target location.
- Maximize target-region energy density.
- Minimize transmission through a protected region.
- Create a band gap.
- Shift a resonant frequency.
- Increase bandwidth.
- Redirect a wave.
- Minimize structural mass.
- Reduce material usage.
- Maximize a specified concentration metric.

## 7.2 Design variables

Support optimization of:

- Unit-cell dimensions.
- Lattice spacing.
- Inclusion geometry.
- Resonator dimensions.
- Material assignment.
- Grading profiles.
- Layer thickness.
- Defect placement.
- Cell orientation.

## 7.3 Objective functions

Provide reusable objective functions.

Examples:

- Band-gap width.
- Focal concentration ratio.
- Target-region integrated energy.
- Transmission coefficient.
- Reflection coefficient.
- Attenuation.
- Frequency response.
- Mass.
- Stress constraints.

Ensure objective functions use clearly defined physical quantities.

## 7.4 Multi-objective optimization

Support trade-offs between:

- Focusing performance.
- Bandwidth.
- Mass.
- Manufacturing complexity.
- Mechanical strength.
- Material usage.
- Frequency robustness.

Preserve non-dominated design alternatives.

## 7.5 Inverse design

Allow users to specify desired wave behavior and optimize the structure toward it.

For example:

- Desired focal position.
- Desired operating frequency.
- Desired band gap.
- Desired transmission attenuation.
- Desired spatial energy distribution.

Use the existing optimization architecture.

Do not introduce a separate optimization engine.

## 7.6 Sensitivity and uncertainty

Analyze sensitivity to:

- Geometry tolerances.
- Material uncertainty.
- Frequency variation.
- Boundary conditions.
- Damping.
- Manufacturing variation.

Where possible, display robust-performance ranges rather than a single ideal result.

---

# PART VIII — VISUALIZATION

Integrate deeply with the Milestone 28 visualization engine.

The objective is to make metamaterial behavior visually understandable without sacrificing scientific accuracy.

## 8.1 Geometry visualization

Show:

- Unit-cell boundaries.
- Material regions.
- Resonant inclusions.
- Voids and channels.
- Periodic arrangements.
- Defects.
- Graded structures.
- Interfaces.

Allow the user to inspect individual cells and the full assembly.

## 8.2 Acoustic field visualization

Support:

- Volumetric pressure.
- Pressure magnitude.
- Pressure phase.
- Wavefronts.
- Isosurfaces.
- Cross-sectional maps.
- Acoustic intensity vectors.
- Energy density.
- Animated propagation.

## 8.3 Dispersion visualization

Provide:

- Band diagrams.
- Band-gap regions.
- Selected mode shapes.
- Frequency markers.
- Wavevector path indicators.
- Interactive mode inspection.

## 8.4 Particle visualization

Use particle tracers only when their interpretation is scientifically appropriate.

For example, acoustic particle velocity tracers may illustrate the modeled oscillatory motion of fluid particles.

Do not present arbitrary moving particles as literal representations of acoustic energy.

Provide legends explaining what the particles represent.

## 8.5 Energy visualization

Show:

- Incident energy.
- Reflected energy.
- Transmitted energy.
- Absorbed energy.
- Localized energy.
- Target-region concentration.

Where supported, visualize acoustic intensity vectors and energy flow.

## 8.6 Focal-region inspection

Allow interactive placement of a target region.

Display:

- Peak field value.
- Average field value.
- Integrated energy.
- Concentration ratio.
- Focal position.
- Focal dimensions.
- Frequency response.

Update these values from actual simulation data.

## 8.7 Comparison mode

Support synchronized comparisons between:

- Reference material.
- Engineered material.
- Different unit cells.
- Different frequencies.
- Different geometry revisions.
- Optimized and unoptimized designs.

Provide difference maps and quantitative comparison.

---

# PART IX — METAMATERIAL DESIGN WORKSPACE

Integrate the new capability into the existing Resonant application.

Provide a coherent workspace with:

1. Geometry editor.
2. Unit-cell editor.
3. Material assignment.
4. Periodic assembly controls.
5. Wave source configuration.
6. Boundary conditions.
7. Solver configuration.
8. Dispersion analysis.
9. Wave propagation analysis.
10. Effective-property analysis.
11. Optimization.
12. Visualization.
13. Results and validation.

Do not duplicate existing geometry, material, optimization, or visualization interfaces.

Reuse the existing project and revision model.

## 9.1 Guided workflow

Provide a guided workflow:

1. Select a wave domain.
2. Create or import geometry.
3. Define the unit cell.
4. Assign materials.
5. Configure periodicity.
6. Define excitation.
7. Select analysis type.
8. Run simulation.
9. Inspect results.
10. Evaluate energy behavior.
11. Optimize geometry.
12. Compare design revisions.

## 9.2 Example library

Provide a set of scientifically meaningful starter structures:

- Simple periodic acoustic medium.
- Layered acoustic structure.
- Helmholtz-resonator array.
- Membrane-resonator array.
- Graded acoustic structure.
- Defect-containing periodic structure.
- Acoustic focusing structure.
- Waveguide structure.

Each example must identify:

- Physical principle.
- Model fidelity.
- Applicable frequency range.
- Assumptions.
- Expected behavior.
- Validation reference.

Do not label an example a metamaterial if it does not demonstrate a defensible engineered-wave phenomenon.

---

# PART X — FLAGSHIP DEMONSTRATION J: ENERGY-FOCUSING METAMATERIAL

Implement a complete demonstration through the existing Demo Studio.

## 10.1 Demonstration identity

Name: **Energy-Focusing Metamaterial**

Category: Engineered Wave Propagation.

Scientific objective:

Show how a deliberately engineered structure changes acoustic propagation and concentrates energy in a specified region.

## 10.2 Demonstration sequence

### Scene 1 — The problem

Show a conventional acoustic source and a reference structure.

Display the initial wave field.

Identify the target region.

### Scene 2 — Introducing the engineered structure

Reveal the metamaterial geometry.

Show the unit-cell architecture.

Highlight resonant inclusions and material regions.

### Scene 3 — The incoming wave

Introduce the acoustic excitation.

Display wave propagation through the structure.

Use volumetric pressure visualization and wavefronts.

### Scene 4 — Wave interaction

Show reflection, transmission, scattering, and interference.

Reveal relevant local resonances where modeled.

### Scene 5 — Energy focusing

Move the camera toward the target region.

Show the actual computed field concentration.

Display focal position, peak energy density, average target-region energy density, and concentration ratio.

### Scene 6 — Reference comparison

Compare the engineered structure with the reference structure.

Use synchronized views and difference maps.

Show numerical performance differences.

### Scene 7 — Frequency exploration

Change excitation frequency.

Show how focusing behavior changes.

Identify operating range and frequency sensitivity.

### Scene 8 — Engineering optimization

Show the effect of modifying a geometry parameter.

Display the resulting change in physical performance.

### Scene 9 — Conclusion

Present:

- Structure geometry.
- Operating frequency.
- Focal position.
- Concentration metric.
- Bandwidth or operating range.
- Energy accounting.
- Numerical validation.
- Model limitations.

The demonstration must be driven by actual solver results.

---

# PART XI — SCIENTIFIC VALIDATION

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

## 13.5 Demonstration tests

Run Energy-Focusing Metamaterial through Demo Studio.

Verify:

- All presentation steps.
- Camera choreography.
- Visualization transitions.
- Synchronized numerical results.
- Comparison mode.
- Screenshot generation.
- Video recording.
- Reproduction manifest.

## 13.6 Regression

Run relevant existing tests.

Preserve the Electric Bell, acoustic focusing, passive acoustic focusing, and all other existing demonstrations.

---

# PART XIV — IMPLEMENTATION ORDER

Use the established request-management framework.

Break this milestone into independently verifiable implementation requests.

Recommended order:

1. Architecture audit and physical requirements.
2. Unit-cell and periodic geometry model.
3. Acoustic metamaterial material representation.
4. Periodic boundary-condition foundation.
5. Bloch-Floquet analysis.
6. Dispersion and band-structure analysis.
7. Resonant inclusion models.
8. Finite periodic acoustic structures.
9. Wave propagation through engineered structures.
10. Energy-flow and transmission analysis.
11. Focusing and localization metrics.
12. Effective-property analysis.
13. Metamaterial optimization integration.
14. Uncertainty and sensitivity analysis.
15. Visualization integration.
16. Metamaterial design workspace.
17. Starter structure library.
18. Energy-Focusing Metamaterial demonstration.
19. Video production.
20. Validation, documentation, and final audits.

Parallelize independent tasks where appropriate.

Establish clear ownership of shared geometry, solver, and data interfaces.

Integrate continuously.

Do not allow separate agents to independently create competing periodic geometry or dispersion architectures.

---

# PART XV — ENGINEERING GOVERNANCE

Follow established project conventions.

Every completed request must pass the applicable T2 verification tier:

- Core tests.
- GUI tests.
- CMake build.
- CTest.
- Relevant audits.
- Completion gate.

Preserve all existing tests.

Commit and push completed requests according to project policy.

Create the appropriate:

- ADR records.
- WORK records.
- VER evidence.

Update:

- IMPLEMENTATION_STATUS.md.
- Architecture documentation.
- Physics documentation.
- Material documentation.
- User documentation.
- DEMO_CATALOG.md.
- Demonstration coverage report.

Document all physical assumptions, solver limitations, and external dependencies.

Do not mark a feature complete merely because its interface exists.

---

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

---

# THE BIGGER VISION

This milestone establishes a fundamental engineering capability.

Ordinary engineering asks:

**How does a wave interact with this structure?**

Metamaterial engineering asks:

**What structure should we create so that the wave behaves the way we want?**

RESONANT must support both questions.

An engineer should be able to specify a desired physical outcome, construct a candidate architecture, analyze its wave behavior, inspect the energy distribution, optimize the geometry, and validate the result.

The geometry becomes a mechanism for controlling physical behavior.

The material becomes an engineered wave-processing system.

The simulation becomes a design instrument.

**We are building the ability to engineer the propagation of energy through deliberately designed matter.**

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Create, Implement, capability, create
  - evidence: 'Implement' [head]; 'capability' [head]; 'milestone' [head]; 'objective' [head]; 'must allow' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this ticket - process in order' (sent while REQ-CHAT-20261128-002 was in progress, after Prompts 28-30 were queued). Queued after Prompt 30 (REQ-CHAT-20261128-057..073). Processed as the prompt's 20 implementation steps, each its own request; this one carries the full statement and step 1 (Part I audit and the physical requirements). Builds on the existing metamaterial work (REQ-CHAT-20261126-019), Prompt 27's fields, Prompt 28's visualization, Prompt 29's Demo Studio (demonstration J

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this ticket - process in order' (sent while REQ-CHAT-20261128-002 was in progress, after Prompts 28-30 were queued). Queued after Prompt 30 (REQ-CHAT-20261128-057..073). Processed as the prompt's 20 implementation steps, each its own request; this one carries the full statement and step 1 (Part I audit and the physical requirements). Builds on the existing metamaterial work (REQ-CHAT-20261126-019), Prompt 27's fields, Prompt 28's visualization, Prompt 29's Demo Studio (demonstration J, REQ-CHAT-20261128-049) and Prompt 30's conversion architecture; one periodic-geometry and dispersion architecture only.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000038
- Evidence: pending
