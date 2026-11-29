# Request: # PROMPT 32 — ARCHITECTED MATTER, MULTISCALE MATERIAL ENGINEERING AND EXPERIMENT

**Request ID:** REQ-CHAT-20261128-094
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:54-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 32 — ARCHITECTED MATTER, MULTISCALE MATERIAL ENGINEERING AND EXPERIMENTAL VALIDATION

## Project: RESONANT — Wave Field Engineering Studio

# MISSION

Advance RESONANT into a comprehensive architected-material engineering environment.

Implement the ability to design materials whose physical behavior is determined not only by their chemical composition, but also by their internal geometry, topology, organization, interfaces, spatially varying properties, and manufacturing history.

The central principle:

**Material architecture is an engineering design variable.**

An engineer must be able to design the internal organization of matter, predict how that organization affects physical behavior, optimize it against engineering objectives, evaluate whether it can be manufactured, and validate the resulting model against experimental measurements.

This milestone unifies and advances the existing work on:

- Functionally architected matter.
- Geometry-driven energy transformation.
- Metamaterials.
- Material interfaces.
- Multiphysics coupling.
- Experimental calibration.
- Manufacturing constraints.
- Inverse design.
- Scientific visualization.

Do not create a parallel material system.

Extend the existing architecture.

The final system should support a progression from unit-cell architecture to an effective material description, from that description to a component-scale model, and from simulation to experimentally validated engineering results.

The system must clearly distinguish physically resolved internal architecture from homogenized approximations.

Never claim that a homogenized model captures local behavior that it cannot resolve.

---

# PART I — ARCHITECTURAL AUDIT

Before implementation:

1. Read AGENTS.md and all applicable engineering instructions.
2. Inspect the functionally architected matter implementation from Milestone 26.
3. Inspect the geometry-driven energy transformation architecture.
4. Inspect the metamaterial and periodic-geometry work from Milestone 31.
5. Inspect the existing material database and revision system.
6. Inspect layered-structure and interface models.
7. Inspect anisotropic and graded material representations.
8. Inspect the geometry and meshing systems.
9. Inspect the optimization architecture.
10. Inspect manufacturing constraints and feasibility checks.
11. Inspect the experimental laboratory.
12. Inspect calibration and independent-validation workflows.
13. Inspect the multiscale and atomistic integration foundations.
14. Inspect the visualization engine.
15. Review existing analytical benchmarks and regression tests.

Produce an architecture report covering:

- Existing material representations.
- Existing geometry representations.
- Available material-property tensors.
- Existing interface models.
- Existing homogenization methods.
- Available structural and thermal solvers.
- Available acoustic and electromagnetic models.
- Existing manufacturing descriptions.
- Existing optimization variables.
- Existing experimental data structures.
- Existing calibration and validation mechanisms.

Identify missing capabilities and their dependencies.

Preserve working implementations.

Do not duplicate material, geometry, physics, optimization, or laboratory subsystems.

---

# PART II — ARCHITECTED MATERIAL DATA MODEL

Introduce a unified representation of an architected material.

A material must describe more than a name and a collection of scalar properties.

It must represent the organization of matter and the physical relationships between its constituent regions.

## 2.1 Material architecture

Support descriptions containing:

- Base material.
- Multiple constituent materials.
- Material regions.
- Layers.
- Interfaces.
- Inclusions.
- Voids.
- Channels.
- Lattices.
- Cellular structures.
- Graded regions.
- Embedded resonators.
- Reinforcements.
- Coatings.
- Functional regions.
- Spatially varying orientations.

Each region must have a physical definition and a material assignment.

## 2.2 Hierarchical architecture

Support hierarchical organization:

- Constituent scale.
- Microstructure scale.
- Unit-cell scale.
- Mesostructure scale.
- Component scale.
- Assembly scale.

A higher-level structure must be able to reference lower-level architecture without duplicating its complete definition.

## 2.3 Provenance

Every material property must identify its origin where available:

- Measured.
- Manufacturer-supplied.
- Literature-derived.
- Calibrated.
- Computed.
- Homogenized.
- Estimated.
- Assumed.

Preserve units, uncertainty, temperature, frequency, orientation, and applicable conditions.

Do not silently replace missing properties with arbitrary defaults.

## 2.4 Material revisions

Support versioned material architecture.

Preserve:

- Original definition.
- Geometry revision.
- Constituent properties.
- Interface properties.
- Manufacturing assumptions.
- Calibration history.
- Experimental evidence.
- Derived properties.

A calibrated or optimized material must be created as a new revision.

Never overwrite the source material.

---

# PART III — ARCHITECTURAL FAMILIES

Provide reusable architectural families.

These are starting points, not restrictions on user-defined geometry.

## 3.1 Cellular materials

Support:

- Open-cell structures.
- Closed-cell structures.
- Periodic cellular structures.
- Stochastic cellular structures.
- Graded cellular structures.

Where appropriate, support common cell families:

- Cubic.
- Octet-truss.
- Tetrahedral.
- Gyroid.
- Diamond.
- Primitive.
- Custom implicit surfaces.

Do not assume all cell families have identical mechanical or transport behavior.

## 3.2 Lattice structures

Support:

- Strut-based lattices.
- Sheet-based lattices.
- Periodic lattices.
- Non-periodic lattices.
- Graded lattices.
- Hybrid lattices.

Expose design parameters including:

- Cell size.
- Strut diameter.
- Wall thickness.
- Node geometry.
- Orientation.
- Relative density.
- Grading profile.

## 3.3 Composite structures

Support:

- Fiber-reinforced composites.
- Particle-reinforced composites.
- Laminates.
- Multilayer composites.
- Hybrid composites.
- Continuous reinforcement.
- Discontinuous reinforcement.

Represent fiber or reinforcement orientation explicitly where relevant.

## 3.4 Functional architectures

Support material structures intended to provide:

- Mechanical stiffness.
- Flexibility.
- Vibration isolation.
- Acoustic absorption.
- Wave redirection.
- Thermal insulation.
- Thermal conduction.
- Electrical conduction.
- Electrical insulation.
- Energy storage.
- Energy conversion.
- Structural health monitoring.

A declared function must be associated with a measurable physical objective or an explicitly documented design intent.

Do not infer performance from a descriptive label.

## 3.5 User-defined architecture

Allow users to define custom architectures using existing geometry tools.

Support:

- Imported geometry.
- Procedural geometry.
- Parametric geometry.
- Unit-cell assembly.
- Boolean construction.
- Spatial material assignment.

Preserve references to source geometry and revisions.

---

# PART IV — MULTISCALE MATERIAL MODELING

This is one of the central capabilities of the milestone.

Establish a rigorous workflow between detailed architecture and component-scale physical behavior.

## 4.1 Explicit microstructure

Allow a model to resolve internal material geometry directly.

Support local physical analysis where the selected solver and mesh can resolve the relevant features.

Report:

- Resolved dimensions.
- Minimum feature size.
- Mesh resolution.
- Material interfaces.
- Local field quantities.
- Computational limitations.

Do not claim that a microstructure is resolved when its geometry is below the effective numerical resolution.

## 4.2 Homogenized representation

Extend the existing effective-material framework.

Support calculation of effective properties from detailed architectural models where the relevant physics and scale assumptions permit.

Potential properties include:

- Elastic stiffness.
- Effective density.
- Thermal conductivity.
- Electrical conductivity.
- Permittivity.
- Permeability.
- Diffusivity.
- Acoustic impedance.
- Effective wave speed.

Support anisotropic effective properties.

## 4.3 Tensor properties

Represent appropriate effective properties as tensors.

For example, elastic stiffness may require a fourth-order tensor representation.

Thermal and electrical conductivity may require second-order tensors.

Preserve coordinate-system orientation.

Do not reduce anisotropic properties to scalar values unless the approximation is justified and documented.

## 4.4 Scale separation

Every homogenized result must include a validity assessment.

Evaluate:

- Feature-to-wavelength ratio.
- Cell-size-to-component-size ratio.
- Relevant excitation frequency.
- Material contrast.
- Resonant behavior.
- Boundary effects.
- Spatial grading.
- Anisotropy.

Do not assume classical local homogenization remains valid near strong resonances or when scale separation is inadequate.

## 4.5 Multiscale transfer

Support a workflow in which:

1. A detailed representative architecture is defined.
2. The relevant physical model is solved at that scale.
3. Effective properties are derived.
4. Validity and uncertainty are assessed.
5. The effective description is assigned to a larger component.
6. Component-scale analysis is performed.
7. Selected local regions can be returned to detailed analysis.

Preserve the mapping between the detailed model and its derived material properties.

## 4.6 Boundary and size effects

Identify when a representative-volume or unit-cell approximation may be inadequate.

Account for or report:

- Boundary layers.
- Finite cell count.
- Surface effects.
- Defects.
- Grading.
- Non-periodicity.
- Localized modes.

Do not assume that an infinite periodic model predicts every finite manufactured structure.

---

# PART V — FUNCTIONALLY GRADED AND ANISOTROPIC MATERIALS

Advance the existing functionally architected material system.

## 5.1 Spatially varying properties

Support continuous or piecewise-continuous spatial variation of:

- Density.
- Elastic stiffness.
- Thermal conductivity.
- Electrical conductivity.
- Permittivity.
- Permeability.
- Damping.
- Porosity.
- Material orientation.
- Constituent volume fraction.

## 5.2 Grading functions

Support:

- Linear grading.
- Polynomial grading.
- Exponential grading.
- Radial grading.
- Directional grading.
- Layered grading.
- User-defined field functions.
- Geometry-driven grading.

Support combinations of grading functions.

## 5.3 Anisotropy

Support orientation-dependent material properties.

Provide:

- Principal directions.
- Orientation fields.
- Tensor rotation.
- Spatially varying anisotropy.
- Material symmetry classification where supported.

Visualize local principal directions.

## 5.4 Physical consistency

Validate:

- Tensor symmetry where required.
- Positive-definiteness or other applicable stability conditions.
- Unit consistency.
- Material bounds.
- Orientation validity.
- Spatial continuity where required.

Do not silently repair invalid material tensors.

Report the physical and numerical reason for rejection.

---

# PART VI — INTERFACES AND INTERPHASE ENGINEERING

Interfaces are first-class physical objects.

Extend the existing interface architecture.

## 6.1 Interface definitions

Support:

- Perfect bonding.
- Finite normal stiffness.
- Finite tangential stiffness.
- Thermal contact resistance.
- Electrical contact resistance.
- Interfacial damping.
- Slip.
- Friction.
- Debonding.
- Cohesive failure where implemented.

## 6.2 Interface properties

Allow interface-specific properties:

- Stiffness.
- Conductance.
- Resistance.
- Friction coefficient.
- Damping.
- Strength.
- Failure criteria.

Preserve provenance and uncertainty.

## 6.3 Interface physics

Where supported, calculate:

- Stress transfer.
- Displacement discontinuity.
- Heat transfer.
- Electrical transfer.
- Interfacial energy.
- Failure initiation.
- Energy dissipation.

Do not imply that a finite-stiffness interface is equivalent to perfect bonding.

## 6.4 Interface visualization

Display:

- Interface location.
- Interface type.
- Property distribution.
- Normal and tangential response.
- Local stress.
- Thermal gradients.
- Contact or separation state.
- Failure indicators where modeled.

---

# PART VII — MANUFACTURING-AWARE ARCHITECTURE

Connect internal material architecture to actual manufacturing constraints.

The system should be able to distinguish an attractive numerical design from a design that can plausibly be manufactured.

## 7.1 Manufacturing process descriptions

Support process metadata for relevant manufacturing methods, including:

- Additive manufacturing.
- Powder-bed fusion.
- Material extrusion.
- Vat photopolymerization.
- Directed energy deposition.
- Machining.
- Casting.
- Lamination.
- Composite layup.
- Sintering.
- Other user-defined processes.

Do not assume that every process supports every material or geometry.

## 7.2 Manufacturing constraints

Represent:

- Minimum feature size.
- Minimum wall thickness.
- Minimum strut diameter.
- Overhang limits.
- Build orientation.
- Support requirements.
- Tool access.
- Surface finish.
- Material compatibility.
- Layer orientation.
- Process-specific dimensional tolerances.

## 7.3 Manufacturability analysis

Evaluate:

- Geometric feasibility.
- Feature-size violations.
- Unsupported regions.
- Accessibility.
- Material compatibility.
- Orientation sensitivity.
- Expected dimensional deviations.

Provide a structured manufacturing report.

## 7.4 Process-induced material state

Where supported by physical models, account for manufacturing-induced changes.

Potential effects include:

- Residual stress.
- Thermal distortion.
- Porosity.
- Anisotropy.
- Microstructural variation.
- Interfacial stress.
- Material-property variation.

Clearly distinguish process metadata from physically simulated process outcomes.

## 7.5 Manufacturing-aware optimization

Integrate manufacturability into the existing optimization framework.

Allow optimization to consider:

- Physical performance.
- Mass.
- Material usage.
- Feature constraints.
- Process feasibility.
- Manufacturing complexity.

A design must not be marked manufacturing-feasible merely because its geometry is valid.

---

# PART VIII — MULTIPHYSICS OF ARCHITECTED MATERIALS

Make architected materials usable across the physical domains supported by Resonant.

## 8.1 Structural behavior

Support applicable analyses of:

- Stiffness.
- Strength.
- Deformation.
- Stress.
- Strain.
- Buckling.
- Modal behavior.
- Dynamic response.
- Vibration isolation.

## 8.2 Thermal behavior

Support:

- Thermal conduction.
- Temperature distribution.
- Thermal expansion.
- Thermal gradients.
- Thermal stress.
- Thermal contact resistance.
- Thermal energy storage where modeled.

## 8.3 Acoustic and wave behavior

Integrate with Milestone 31.

Support analysis of:

- Acoustic propagation.
- Elastic waves.
- Resonant inclusions.
- Wave localization.
- Attenuation.
- Dispersion.
- Energy focusing.
- Vibration isolation.

Use the correct physical solver for each domain.

## 8.4 Electrical behavior

Where supported, model:

- Electrical conductivity.
- Dielectric behavior.
- Electrical insulation.
- Charge distribution.
- Electrical field concentration.
- Piezoelectric coupling.

## 8.5 Energy transformation

Integrate with the Milestone 30 energy-conversion architecture.

Support architectures designed to transform energy between domains.

Examples:

- Piezoelectric cellular structures.
- Thermoelectric architectures.
- Electromechanical composites.
- Acoustic energy harvesters.

Only claim conversion mechanisms for which a physical model exists.

## 8.6 Coupled analysis

Support coupled analyses when the relevant solvers and coupling formulations exist.

Examples:

- Thermomechanical response.
- Acoustic-structural interaction.
- Piezoelectric electromechanical response.
- Thermal expansion with interface effects.

Report which domains are coupled and which are merely analyzed independently.

---

# PART IX — DESIGN, OPTIMIZATION AND INVERSE ARCHITECTURE

Make architecture a first-class optimization variable.

## 9.1 Design variables

Support optimization of:

- Unit-cell topology.
- Cell dimensions.
- Strut thickness.
- Wall thickness.
- Void fraction.
- Material assignment.
- Constituent proportions.
- Orientation.
- Grading profile.
- Interface properties.
- Layer thickness.
- Resonator dimensions.
- Defect placement.

## 9.2 Engineering objectives

Support objectives including:

- Stiffness.
- Mass reduction.
- Strength.
- Thermal conductivity.
- Thermal insulation.
- Acoustic attenuation.
- Wave focusing.
- Vibration isolation.
- Energy conversion.
- Electrical properties.
- Manufacturing cost or complexity where suitable data exists.

## 9.3 Constraints

Support:

- Maximum stress.
- Minimum stiffness.
- Maximum displacement.
- Minimum feature size.
- Maximum mass.
- Manufacturing limits.
- Material compatibility.
- Frequency limits.
- Thermal limits.

## 9.4 Multi-objective optimization

Support trade-off analysis between competing objectives.

Preserve non-dominated design alternatives.

Display the physical meaning of each objective and constraint.

## 9.5 Inverse architecture

Allow the user to specify a desired material behavior and search for a suitable architecture.

Examples:

- A target stiffness with minimum mass.
- A desired thermal conductivity tensor.
- A target acoustic band gap.
- A specified focal-energy distribution.
- A target resonant frequency.
- A desired vibration-isolation response.

The system should generate candidate architectures through the existing optimization infrastructure.

Do not imply that an inverse design is globally optimal unless the optimization method and evidence justify that claim.

## 9.6 Robust design

Account for uncertainty in:

- Material properties.
- Geometry.
- Manufacturing tolerances.
- Interface behavior.
- Operating conditions.

Report performance distributions or bounds where appropriate.

---

# PART X — ATOMISTIC AND MULTISCALE INTEGRATION

Advance the multiscale architecture established in earlier milestones.

The purpose is to connect material behavior at smaller scales with continuum-scale engineering models.

## 10.1 Integration architecture

Inspect existing atomistic integration foundations and available engine integrations.

Consider suitable external engines such as:

- LAMMPS.
- GROMACS where its physical scope is appropriate.
- Other scientifically justified molecular or atomistic tools.

Do not assume that all engines can calculate all material properties.

## 10.2 Engine adapters

Define a common adapter interface for:

- Input generation.
- Material and structure definition.
- Simulation configuration.
- Execution.
- Progress reporting.
- Result retrieval.
- Unit conversion.
- Provenance.
- Failure reporting.

External tools must remain optional dependencies.

Do not make the core Resonant application depend on an installed atomistic engine.

## 10.3 Property extraction

Where scientifically supported, extract useful quantities such as:

- Elastic response.
- Thermal transport.
- Diffusion.
- Structure information.
- Temperature-dependent behavior.
- Relevant constitutive parameters.

Record the method used to derive each quantity.

## 10.4 Scale bridging

Support a documented workflow:

1. Define an atomistic or molecular model.
2. Execute the external calculation.
3. Validate its convergence and physical scope.
4. Extract relevant properties.
5. Estimate uncertainty.
6. Convert units.
7. Create a derived material revision.
8. Use the result in a continuum model.

Do not invent atomistic results if an external engine is unavailable.

Do not treat an empirical force field as a universally valid representation of a material.

## 10.5 Provenance and uncertainty

Preserve:

- Engine name and version.
- Potential or force-field identifier.
- Input files.
- Simulation settings.
- Boundary conditions.
- Temperature.
- Sampling information.
- Convergence information.
- Extracted-property methodology.
- Uncertainty.

Clearly identify whether a property is measured, simulated, fitted, or estimated.

---

# PART XI — EXPERIMENTAL MATERIAL CHARACTERIZATION

Extend the existing experimental laboratory into an architected-material characterization environment.

## 11.1 Measurement ingestion

Support relevant measurement data, including:

- Stress-strain curves.
- Force-displacement data.
- Dynamic mechanical response.
- Frequency response.
- Modal frequencies.
- Thermal conductivity.
- Temperature-dependent measurements.
- Acoustic transmission.
- Acoustic absorption.
- Electrical response.
- Piezoelectric response.
- Microscopy-derived geometry where supported.

Reuse existing import formats and validation infrastructure.

Preserve original files.

## 11.2 Measurement metadata

Capture:

- Specimen identifier.
- Material revision.
- Geometry revision.
- Manufacturing process.
- Build orientation.
- Measurement method.
- Instrument information.
- Environmental conditions.
- Temperature.
- Frequency.
- Loading conditions.
- Calibration status.
- Measurement uncertainty.

## 11.3 Simulation correlation

Compare experimental data against the appropriate model.

Support:

- Overlaid curves.
- Difference plots.
- Residual maps.
- Frequency-dependent comparison.
- Parameter sensitivity.
- Uncertainty ranges.

Ensure the compared quantities have matching definitions and units.

## 11.4 Calibration

Calibrate supported material and interface parameters.

Examples:

- Elastic modulus.
- Damping.
- Thermal conductivity.
- Contact resistance.
- Piezoelectric coefficients.
- Effective material parameters.

Report parameter identifiability.

Do not fit parameters that cannot be identified from the available data without clearly reporting the ambiguity.

## 11.5 Independent validation

Preserve the laboratory's existing rule:

Calibration data must not be presented as independent validation data.

Support:

- Separate validation datasets.
- Held-out measurements.
- Repeatability analysis.
- Residual analysis.
- Uncertainty-aware comparisons.

## 11.6 Material revision creation

When calibration is explicitly accepted, create a new material revision.

Preserve:

- Original material.
- Original properties.
- Calibration data.
- Fitted parameters.
- Validation data.
- Calibration method.
- Revision history.

Never silently modify the source material.

---

# PART XII — MICROSTRUCTURE AND MATERIAL VISUALIZATION

Integrate with the Milestone 28 visualization system.

The objective is to make internal architecture and its physical consequences understandable.

## 12.1 Architecture visualization

Support:

- Unit-cell rendering.
- Lattice rendering.
- Cellular structures.
- Layer stacks.
- Composite regions.
- Inclusions.
- Voids.
- Interfaces.
- Graded properties.
- Material orientation.

Allow hierarchical navigation from component to cell to local feature.

## 12.2 Field visualization

Display actual computed fields:

- Stress.
- Strain.
- Displacement.
- Temperature.
- Heat flux.
- Electric field.
- Potential.
- Acoustic pressure.
- Energy density.
- Relevant constitutive quantities.

## 12.3 Tensor visualization

Use:

- Principal directions.
- Tensor glyphs.
- Ellipsoids.
- Orientation fields.
- Directional property maps.

Ensure the tensor is represented in the correct coordinate system.

## 12.4 Multiscale visualization

Allow users to move between:

- Component-scale view.
- Representative architecture.
- Unit-cell view.
- Local material region.

Show how the selected lower-scale architecture contributes to the higher-scale material description.

Clearly label homogenized fields versus explicitly resolved local fields.

## 12.5 Manufacturing visualization

Display:

- Minimum feature violations.
- Build orientation.
- Unsupported regions.
- Manufacturing constraints.
- Predicted process-induced effects where modeled.

## 12.6 Experimental comparison

Support synchronized visualization of:

- Model prediction.
- Measured field or geometry.
- Residual.
- Uncertainty.

Do not display experimental values as if they were directly measured when they have been reconstructed or interpolated.

---

# PART XIII — ARCHITECTED MATTER WORKSPACE

Integrate the capability into the existing application.

Provide a coherent workspace with:

1. Material architecture.
2. Geometry hierarchy.
3. Constituent materials.
4. Interfaces.
5. Grading and orientation fields.
6. Physical properties.
7. Manufacturing process.
8. Solver selection.
9. Multiscale analysis.
10. Optimization.
11. Experimental data.
12. Calibration.
13. Validation.
14. Visualization.
15. Revision history.

Reuse existing application conventions.

## 13.1 Guided workflow

Support a guided workflow:

1. Select a material architecture family.
2. Define or import geometry.
3. Assign constituent materials.
4. Define interfaces.
5. Configure spatial property fields.
6. Select manufacturing process.
7. Evaluate manufacturability.
8. Select physical analyses.
9. Run multiscale calculations where appropriate.
10. Optimize the architecture.
11. Import experimental measurements.
12. Calibrate supported parameters.
13. Validate against independent measurements.
14. Save a new material revision.

## 13.2 Material comparison

Allow direct comparison of material architectures.

Compare:

- Geometry.
- Constituent properties.
- Effective properties.
- Physical response.
- Mass.
- Manufacturing feasibility.
- Uncertainty.
- Experimental agreement.

---

# PART XIV — FLAGSHIP DEMONSTRATION K: ARCHITECTED MATTER

Implement the existing Demo Studio demonstration K.

## 14.1 Demonstration identity

Name: **Architected Matter**

Category: Multiscale Material Engineering.

Scientific objective:

Show how internal geometry, material organization, interfaces, and manufacturing choices affect the physical behavior of an engineered material.

## 14.2 Presentation sequence

### Scene 1 — The material

Introduce a complete engineered component.

Show its external geometry and overall function.

### Scene 2 — Reveal the internal architecture

Transition into the material.

Reveal its cellular or lattice organization.

Show the constituent regions and material assignments.

### Scene 3 — Examine the unit cell

Zoom into a representative unit cell.

Identify:

- Geometry.
- Material regions.
- Interfaces.
- Orientation.
- Relevant geometric parameters.

### Scene 4 — Material behavior

Display the appropriate computed physical fields.

Depending on the selected example, show:

- Stress.
- Strain.
- Displacement.
- Temperature.
- Heat flux.
- Acoustic response.
- Electrical response.

### Scene 5 — Multiscale relationship

Compare the explicitly resolved architecture with the homogenized material representation.

Display the validity range and differences.

### Scene 6 — Interface behavior

Highlight interfaces.

Show relevant stress, heat-transfer, or other supported interfacial effects.

### Scene 7 — Manufacturing

Reveal the manufacturing constraints.

Show geometric violations or feasibility results.

Compare an unconstrained design with a manufacturable alternative where supported.

### Scene 8 — Optimization

Display the selected objective and constraints.

Show the effect of changing architecture.

Present the trade-off between competing design goals.

### Scene 9 — Experimental correlation

Display a measurement dataset and model prediction where suitable data exists.

Show calibration and independent validation as distinct operations.

### Scene 10 — Engineering conclusion

Present:

- Architecture.
- Effective properties.
- Physical performance.
- Manufacturing status.
- Experimental agreement.
- Uncertainty.
- Model fidelity.
- Limitations.

The demonstration must use actual calculations and appropriately labeled datasets.

---

# PART XV — SCIENTIFIC VALIDATION

Implement rigorous tests and benchmarks.

## 15.1 Geometry validation

Test:

- Architecture construction.
- Unit-cell assembly.
- Lattice geometry.
- Material assignment.
- Interfaces.
- Grading fields.
- Orientation fields.
- Geometry hierarchy.

## 15.2 Material validation

Test:

- Constitutive tensor validity.
- Tensor rotations.
- Unit consistency.
- Anisotropy.
- Effective property derivation.
- Material revision preservation.

## 15.3 Multiscale validation

Compare detailed and homogenized calculations for appropriate benchmark cases.

Evaluate:

- Effective stiffness.
- Effective conductivity.
- Effective thermal behavior.
- Effective acoustic properties where applicable.

Report convergence and validity limits.

## 15.4 Interface validation

Test:

- Perfect bonding.
- Finite stiffness.
- Thermal resistance.
- Electrical resistance.
- Slip or friction where implemented.
- Interfacial energy consistency.

## 15.5 Manufacturing validation

Test:

- Minimum feature checks.
- Wall thickness.
- Strut diameter.
- Build orientation.
- Process constraints.
- Manufacturability reports.

Use known valid and invalid reference geometries.

## 15.6 Experimental validation

Test:

- Data ingestion.
- Metadata preservation.
- Unit conversion.
- Calibration.
- Identifiability.
- Independent validation.
- Residual reporting.
- Revision creation.

## 15.7 Visualization validation

Verify that all displayed fields originate from actual model data.

Test coordinate transformations, tensor orientation, units, and multiscale representation.

## 15.8 Regression

Run relevant existing tests and preserve all existing capabilities.

---

# PART XVI — IMPLEMENTATION ORDER

Use the established request-management framework.

Break the milestone into independently verifiable requests.

Recommended order:

1. Architecture audit and requirements.
2. Unified architected-material data model.
3. Hierarchical geometry and material organization.
4. Architectural family support.
5. Anisotropic and graded material fields.
6. Interface and interphase modeling.
7. Explicit microstructure analysis.
8. Effective-property and homogenization extensions.
9. Multiscale transfer and validity reporting.
10. Manufacturing process descriptions.
11. Manufacturability checks.
12. Manufacturing-aware optimization.
13. Multiphysics material integration.
14. Atomistic adapter and property-transfer improvements.
15. Experimental material characterization.
16. Calibration and independent-validation integration.
17. Multiscale visualization.
18. Architected Matter workspace.
19. Demonstration K.
20. Scientific validation, documentation, and audits.

Parallelize independent tasks where appropriate.

Assign clear ownership of the material data model and shared revision interfaces.

Integrate continuously.

Do not permit competing implementations of the same material or multiscale abstractions.

---

# PART XVII — ENGINEERING GOVERNANCE

Follow established project conventions.

Every completed request must pass the applicable T2 verification tier:

- Core tests.
- GUI tests.
- CMake build.
- CTest.
- Relevant audits.
- Completion gate.

Preserve existing tests.

Commit and push completed requests according to project conventions.

Create the appropriate:

- ADR records.
- WORK records.
- VER evidence.

Update:

- IMPLEMENTATION_STATUS.md.
- Material architecture documentation.
- Multiscale modeling documentation.
- Manufacturing documentation.
- Experimental laboratory documentation.
- User documentation.
- DEMO_CATALOG.md.
- Demonstration coverage report.

Document:

- Physical assumptions.
- Scale limitations.
- Homogenization validity.
- Manufacturing limitations.
- External dependencies.
- Numerical limitations.
- Experimental uncertainty.

Do not mark an interface complete simply because it appears in the GUI.

---

# FINAL ACCEPTANCE CRITERIA

Milestone 32 is complete when:

1. Architected materials are represented as hierarchical physical structures.
2. Multiple architectural families are supported.
3. Constituent materials and interfaces are represented independently.
4. Graded and anisotropic material fields are supported.
5. Explicit microstructure analysis is available where supported.
6. Effective material properties can be derived from appropriate detailed models.
7. Homogenization validity is reported.
8. Multiscale transfer preserves provenance and uncertainty.
9. Interface models support the implemented non-ideal behaviors.
10. Manufacturing processes and constraints are represented.
11. Manufacturability checks produce meaningful reports.
12. Manufacturing constraints can participate in optimization.
13. Architected materials integrate with the supported multiphysics solvers.
14. Atomistic integrations use a reusable adapter architecture.
15. External-engine results are not fabricated when engines are unavailable.
16. Experimental characterization is integrated.
17. Calibration preserves original material revisions.
18. Independent validation is maintained.
19. Multiscale visualization is operational.
20. The Architected Matter workspace is integrated.
21. Demonstration K executes through Demo Studio.
22. Analytical and numerical validation tests pass.
23. Existing application functionality remains operational.
24. Documentation and verification evidence are complete.

For every capability, explicitly report whether it is:

- Fully implemented.
- Implemented with limitations.
- Partially implemented.
- Prepared for future work.
- Not implemented.

---

# THE BIGGER VISION

The traditional view of a material is that it has a set of properties.

RESONANT should enable a more powerful engineering approach:

**Design the internal architecture of matter to create the properties and behavior that the application requires.**

The engineer should be able to move from:

- Desired physical performance.
- To internal geometry.
- To material organization.
- To physical modeling.
- To multiscale prediction.
- To manufacturing.
- To experimental characterization.
- To calibrated and independently validated material revisions.

The material is no longer simply selected from a catalog.

It becomes something the engineer can design.

**RESONANT is becoming an environment in which geometry, material, and physical behavior are designed together.**


## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Advance, Extend, Implement, ability to
  - evidence: 'Advance' [head]; 'Implement' [head]; 'ability to' [head]; 'must be able' [head]; 'objectives' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this and process in order' (sent while REQ-CHAT-20261128-002 was in progress, after Prompts 27-31 were queued). Queued after Prompt 31 (REQ-CHAT-20261128-074..093). Processed as the prompt's 20 implementation steps (Part XVI), each its own request; this one carries the full statement and step 1 (Part I audit and requirements). Extends the functionally architected matter of REQ-CHAT-20261127-001 (ADR-000228), the laboratory (REQ-CHAT-20261126-023), Prompt 27's multiscale phase and Prom

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this and process in order' (sent while REQ-CHAT-20261128-002 was in progress, after Prompts 27-31 were queued). Queued after Prompt 31 (REQ-CHAT-20261128-074..093). Processed as the prompt's 20 implementation steps (Part XVI), each its own request; this one carries the full statement and step 1 (Part I audit and requirements). Extends the functionally architected matter of REQ-CHAT-20261127-001 (ADR-000228), the laboratory (REQ-CHAT-20261126-023), Prompt 27's multiscale phase and Prompt 31's periodic geometry; demonstration K is Prompt 29's REQ-CHAT-20261128-050. No atomistic engine is installed: adapters only, never fabricated results.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000039
- Evidence: pending
