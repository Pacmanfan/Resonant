# Request: # PROMPT 36 — FIELD-PROGRAMMABLE CONSTITUTIVE MATERIALS
## Spatially Adaptive Ma

**Request ID:** REQ-CHAT-20261128-153
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:40:33-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 36 — FIELD-PROGRAMMABLE CONSTITUTIVE MATERIALS
## Spatially Adaptive Material Properties, Electromechanical Coupling, and Programmable Wave-Field Control

## Project: RESONANT — Wave Field Engineering Studio

## Mission

Implement a foundational new capability in RESONANT:

**Field-Programmable Constitutive Materials (FPCM)**

This milestone introduces materials whose physical properties and internal states can be deliberately altered through externally applied fields and other controllable stimuli.

The objective is to move beyond designing materials with fixed constitutive properties.

RESONANT must now support materials whose local physical behavior can change as a function of applied electrical fields, internal material state, mechanical loading, temperature, and time.

The material itself becomes a programmable engineering system.

Imagine an engineered plate containing hundreds or thousands of independently addressable regions. Applying different electrical potentials to selected regions changes their local electromechanical state, strain, prestress, effective stiffness, anisotropic response, or damping, depending on the physical mechanism.

The resulting spatial distribution of material properties changes how energy propagates through the structure.

This could enable:

- Electrically controlled wave focusing.
- Dynamically adjustable acoustic and elastic lenses.
- Programmable waveguides.
- Movable focal points.
- Adaptive resonators.
- Selective wave attenuation.
- Reconfigurable interference patterns.
- Direction-dependent energy routing.
- Spatially programmable mechanical impedance.
- Adaptive energy harvesting.
- Field-controlled physical information processing.

The objective is not to create a collection of isolated demonstrations.

Build a reusable multiphysics architecture that allows RESONANT to understand, design, simulate, optimize, and eventually control field-responsive materials.

The first implementation should prioritize electrically controlled elastic-wave behavior.

Do not claim a material property can be changed by an applied field unless an explicit physical mechanism supports that relationship.

---

# 1. Architectural Reconnaissance

Before implementation, perform a comprehensive audit of the existing codebase.

Inspect:

- Functionally architected matter.
- Multiscale material architecture.
- Material regions, layers, and interfaces.
- Anisotropic material properties.
- Spatially graded material fields.
- Piezoelectric constitutive models.
- Electromechanical coupling.
- Geometry-driven energy transformation.
- Metamaterial unit cells and dispersion models.
- Programmable and reconfigurable structures.
- Nonlinear material behavior.
- Dynamic material state.
- Thermal and mechanical multiphysics.
- Wave propagation solvers.
- FDTD and finite-element capabilities where present.
- Optimization and inverse design.
- Experimental Laboratory.
- Universal Scientific Visualization Engine.
- Automation and MCP infrastructure.
- Demo Studio.

Identify reusable infrastructure and genuine missing capabilities.

Do not create a competing material architecture, multiphysics engine, or visualization system.

Produce an architecture dependency map before making changes.

Explicitly document which proposed material mechanisms can be implemented with current solvers and which require additional physics.

---

# 2. Field-Programmable Constitutive Material Architecture

Create a reusable architecture named:

**Field-Programmable Constitutive Material System**

The architecture must separate the following concepts:

1. Material identity and composition.
2. Baseline constitutive properties.
3. Internal material state.
4. External control fields.
5. State-transition mechanisms.
6. Field-dependent constitutive response.
7. Mechanical and electromagnetic coupling.
8. Spatial distribution of material state.
9. Temporal evolution.
10. Physical constraints and operating limits.
11. Measurement and calibration.
12. Uncertainty and provenance.

A material region must no longer be restricted to a fixed collection of material constants.

It must be capable of carrying a state-dependent constitutive model.

Introduce reusable representations for:

- Field-responsive material.
- Material region.
- Material internal state.
- Constitutive state model.
- External control field.
- Electrode and actuator geometry.
- Material orientation field.
- Local property field.
- State-transition law.
- Hysteresis model.
- Relaxation model.
- Switching dynamics.
- Environmental conditions.
- Operating envelope.
- Calibration profile.
- Material-state history.
- Uncertainty model.

Every state must be associated with a specific material revision and model configuration.

Support spatially and temporally varying material states.

The architecture must work for individual regions, layered materials, graded materials, periodic structures, and complex architected materials.

---

# 3. Material-State and Constitutive Modeling

Make constitutive behavior a function of material state rather than assuming all material properties are immutable.

Conceptually:

\[
\boldsymbol{\sigma}
=
\mathcal F(
\boldsymbol{\varepsilon},
\mathbf E,
\mathbf q,
T,
\dot{\boldsymbol{\varepsilon}},
t
)
\]

where:

- \(\boldsymbol{\sigma}\) is stress.
- \(\boldsymbol{\varepsilon}\) is strain.
- \(\mathbf E\) is the applied electric field.
- \(\mathbf q\) represents internal material state.
- \(T\) is temperature.
- \(\dot{\boldsymbol{\varepsilon}}\) is strain rate.
- \(t\) is time.

This expression represents a general architectural objective, not a universal constitutive law.

Each material mechanism must provide its own physically justified constitutive equations.

Support, where implemented:

- Field-dependent elastic response.
- Field-induced strain.
- Field-induced prestress.
- State-dependent anisotropy.
- State-dependent damping.
- State-dependent density or effective inertia where physically justified.
- Field-dependent coupling coefficients.
- Hysteretic material response.
- Time-dependent relaxation.
- Irreversible and reversible state changes.

Distinguish carefully between:

**Intrinsic material-property change:** The material's underlying constitutive response changes.

**Effective property change:** The apparent response of a material or structure changes because of coupling, constraints, prestress, geometry, or boundary conditions.

**Geometric change:** The structure physically changes shape.

**Configuration change:** The connectivity or arrangement of structural components changes.

These mechanisms must not be conflated.

For example, a piezoelectric actuator can change the effective stiffness of a constrained structure through electromechanical coupling and induced prestress without necessarily changing the intrinsic elastic stiffness tensor of the material.

The architecture must represent these distinctions explicitly.

---

# 4. Electrically Responsive Material Families

Establish an extensible material-mechanism framework.

Do not attempt to implement every material family at once.

Implement physically defensible mechanisms using existing capabilities wherever possible.

## 4.1 Piezoelectric and ferroelectric materials

Use existing piezoelectric infrastructure as a primary starting point.

Support the appropriate constitutive relationships, including:

\[
\mathbf T
=
\mathbf c^E\mathbf S
-
\mathbf e^T\mathbf E
\]

\[
\mathbf D
=
\mathbf e\mathbf S
+
\boldsymbol{\epsilon}^S\mathbf E
\]

where:

- \(\mathbf T\) is stress.
- \(\mathbf S\) is strain.
- \(\mathbf E\) is electric field.
- \(\mathbf D\) is electric displacement.
- \(\mathbf c^E\) is the elastic stiffness tensor under constant electric field.
- \(\mathbf e\) is the piezoelectric coupling tensor.
- \(\boldsymbol{\epsilon}^S\) is dielectric permittivity under constant strain.

Support electrical excitation and converse piezoelectric response.

Where supported, represent:

- Polarization state.
- Electromechanical coupling.
- Field-induced strain.
- Domain switching.
- Hysteresis.
- Remanent polarization.
- Orientation-dependent coupling.

Do not implement ferroelectric domain switching as a simple reversible voltage-to-stiffness lookup unless that approximation is explicitly justified and labeled.

If domain switching physics is unavailable, establish the appropriate model interface and document the missing capability.

## 4.2 Electroactive polymers

Establish support for electroactive material models.

Where appropriate, represent electric-field-induced stress, strain, deformation, and changes in effective mechanical response.

Account for:

- Dielectric properties.
- Elastic properties.
- Electrical loading.
- Mechanical constraints.
- Field distribution.
- Electromechanical stability.
- Breakdown limits.

Do not assume all electroactive polymers share one constitutive model.

## 4.3 Liquid-crystal-based responsive materials

Establish an architecture for field-dependent molecular director orientation.

Represent orientation as a spatially varying state variable.

Where supported, allow the material's anisotropic constitutive tensor to change with the director field.

Distinguish molecular orientation changes from actual crystallographic grain rotation.

## 4.4 Electrorheological materials

Establish a model interface for field-dependent rheological behavior.

Where supported, represent changes in effective viscosity, yield behavior, damping, or mechanical resistance.

Clearly identify the applicable mechanical and frequency ranges.

## 4.5 Future material families

Provide extension interfaces for:

- Magnetically responsive materials.
- Magnetostrictive materials.
- Thermally responsive materials.
- Phase-change materials.
- Ionic and electrochemical responsive materials.
- Other field-responsive engineered materials.

Do not claim these mechanisms are implemented merely because an adapter interface exists.

---

# 5. Spatially Programmable Material Properties

This is a central capability.

Allow the material's constitutive state to vary spatially.

Represent local fields such as:

\[
\mathbf C(\mathbf r,t)
\]

\[
\boldsymbol{\eta}(\mathbf r,t)
\]

\[
\boldsymbol{\theta}(\mathbf r,t)
\]

where these may represent appropriate spatial distributions of stiffness, damping, orientation, or other supported constitutive properties.

The precise fields must be determined by the material model.

Support:

- Local stiffness variation.
- Local anisotropy.
- Local orientation.
- Local damping.
- Local coupling.
- Graded constitutive response.
- Discrete addressable regions.
- Continuously varying property fields.
- Spatially distributed material-state transitions.

Support multiple spatial resolutions:

- Individual material cells.
- Metamaterial unit cells.
- Mesostructural regions.
- Functional material regions.
- Whole-device property distributions.

Maintain consistency between material state, geometry, and numerical discretization.

A property field must not be silently interpolated beyond the validity of its source model.

---

# 6. Electrical Control Field and Electrode Architecture

Introduce a reusable electrical control architecture.

Support:

- Electrode geometry.
- Electrode placement.
- Electrode segmentation.
- Addressable control regions.
- Applied voltage.
- Electrical boundary conditions.
- Electric-field distribution.
- Grounding and reference potentials.
- Dielectric properties.
- Electrical isolation.
- Control channel identity.
- Voltage limits.
- Current limits where modeled.
- Electrical power.
- Control timing.

Where the existing solver supports it, calculate the electric field from the electrical boundary-value problem rather than treating voltage as a direct material-state input.

For an appropriate electrostatic model:

\[
\nabla\cdot(\boldsymbol{\epsilon}\nabla V)
=
-\rho_f
\]

\[
\mathbf E=-\nabla V
\]

where \(V\) is electric potential, \(\boldsymbol{\epsilon}\) is permittivity, and \(\rho_f\) is free charge density.

Do not assume uniform electric fields between arbitrary electrode arrangements.

Account for field concentration, shielding, edge effects, and dielectric interfaces to the extent supported by the solver.

Where full electrostatic field solving is not available, implement a clearly labeled reduced-order control-field model with explicit validity limits.

The architecture must support local electrode control and independently configurable regions.

---

# 7. Multiphysics Coupling

Build the necessary coupling between:

- Electrical control.
- Material internal state.
- Mechanical strain.
- Mechanical stress.
- Material stiffness.
- Anisotropy.
- Acoustic and elastic wave propagation.
- Temperature.
- Dissipation.
- Geometry.

The architecture must support feedback between coupled physical systems when the selected models require it.

For example:

Electrical field → electromechanical strain → prestress → changed mechanical response → altered elastic-wave propagation.

Another supported chain might be:

Electrical field → internal orientation state → changed anisotropic constitutive tensor → altered wave propagation.

Do not model these chains as independent post-processing steps when the underlying physics requires coupled solution.

Establish a coupling strategy that supports:

- One-way coupling.
- Sequential coupling.
- Iterative coupling.
- Fully coupled solution where available.

Report which coupling method is being used.

Evaluate numerical stability and convergence.

---

# 8. Programmable Elastic-Wave Engineering

Use the new material architecture to implement a first major application:

**Electrically Programmable Elastic-Wave Structures**

Design a parameterized structure containing independently addressable material regions.

The structure should support:

- Controlled local stiffness or effective stiffness.
- Spatially varying anisotropy.
- Adjustable prestress.
- Local electromechanical coupling.
- Programmable damping where supported.
- Configurable electrode layouts.
- Time-dependent electrical control.

Use existing elastic and mechanical wave solvers.

Investigate how local property changes affect:

- Wave speed.
- Mechanical impedance.
- Reflection.
- Transmission.
- Refraction.
- Scattering.
- Interference.
- Resonance.
- Mode shapes.
- Energy concentration.
- Energy routing.

Distinguish changes in material properties from changes in geometry and boundary conditions.

Do not assume a change in stiffness necessarily produces a particular focusing effect. Calculate the resulting field.

---

# 9. Programmable Wave Focusing and Routing

Implement the ability to design a material configuration that produces a specified wave-field objective.

Support objectives such as:

- Focus energy at a specified location.
- Move a focal point.
- Create multiple focal regions.
- Suppress energy in a selected region.
- Route energy around an obstruction.
- Create a temporary waveguide.
- Concentrate energy along a line or surface.
- Reduce transmission through a selected region.
- Change the preferred propagation direction.

Define quantitative objective functions.

Examples include:

Focal concentration:

\[
G_f =
\frac{
\text{energy in target region}
}{
\text{incident energy or defined reference energy}
}
\]

Energy suppression:

\[
S =
1-
\frac{
E_{\mathrm{target,configured}}
}{
E_{\mathrm{target,baseline}}
}
\]

The precise definitions must be appropriate to the simulated system and its energy boundaries.

Do not use undefined or misleading terms such as focusing efficiency.

Support:

- Target location.
- Target size.
- Desired frequency range.
- Desired bandwidth.
- Permitted field strength.
- Material operating limits.
- Electrical power limits.
- Switching-time constraints.

The optimizer must search for physically achievable material-state and control-field configurations.

It must not directly assign the desired wave field as its solution.

---

# 10. Inverse Design and Control-Field Optimization

Integrate the architecture with existing optimization and inverse-design systems.

Allow an engineer to specify a desired physical outcome and solve for a control configuration.

Optimization variables may include:

- Electrode voltage.
- Electrode activation.
- Local control-field distribution.
- Material-state targets.
- Orientation fields.
- Local effective stiffness.
- Damping.
- Prestress.
- Electrode segmentation.
- Spatial control resolution.

Where appropriate, solve jointly for electrode design and applied control values.

Support multiobjective optimization involving:

- Focal concentration.
- Wave-routing accuracy.
- Bandwidth.
- Switching speed.
- Electrical energy.
- Material stress.
- Thermal limits.
- Robustness.
- Manufacturing complexity.

The optimizer must respect the actual material model.

It must not select a material state that cannot be produced by the specified field and mechanism.

Provide sensitivity analysis and robustness evaluation.

---

# 11. Dynamic Material State and Switching

Model the time evolution of field-responsive material states.

A commanded state change is not necessarily instantaneous.

Support, where physically justified:

- Switching time.
- Relaxation.
- Hysteresis.
- Remanence.
- State retention.
- Reversible transitions.
- Irreversible transitions.
- Fatigue.
- Drift.
- Cycling behavior.

Represent commanded, actual, and measured material states separately.

For a simple state model:

\[
\dot{\mathbf q}
=
\mathcal G(
\mathbf q,\mathbf E,T,\boldsymbol{\sigma}
)
\]

The actual function must be material-specific.

Support transient wave-field behavior during material-state transitions where the existing solver can resolve it.

Where only quasi-static state transitions are supported, label the result accordingly.

Do not animate an instantaneous property change and present it as a validated dynamic switching model.

---

# 12. Electrical and Material Energy Accounting

This is essential.

Changing a material's state may require energy, produce heat, or store recoverable energy.

Integrate with existing energy-accounting infrastructure.

Track:

- Electrical input energy.
- Electrical losses.
- Stored electrical energy.
- Electromechanical work.
- Material internal energy where modeled.
- Mechanical work.
- Dissipation.
- Thermal generation.
- Recoverable energy.
- Wave energy redirected or absorbed.

Use a clearly defined accounting boundary.

Distinguish the energy used to control the material from the energy being manipulated by the material.

A passive or low-power control system must not be described as creating energy.

For cyclic operation, calculate the net energy cost of repeated state changes.

Where material-state energy is not fully modeled, disclose the missing terms and avoid presenting an incomplete balance as a complete energy budget.

---

# 13. Reliability and Operating Limits

Establish operating constraints for field-programmable materials.

Support appropriate limits for:

- Electric-field strength.
- Applied voltage.
- Dielectric breakdown.
- Temperature.
- Mechanical stress.
- Strain.
- Fatigue.
- Switching frequency.
- Material degradation.
- Hysteresis.
- Repeated cycling.

Represent uncertainty in material parameters and state transitions.

Allow Monte Carlo or sensitivity analysis where appropriate.

Report whether a proposed control configuration is:

- Within the validated operating envelope.
- Within a documented but unvalidated range.
- Outside known operating limits.
- Physically unsupported.

Do not silently extrapolate beyond validated material data.

---

# 14. Field-Programmable Materials Workspace

Create a dedicated workspace:

**Field-Programmable Materials Studio**

Integrate it into existing RESONANT navigation.

The workspace should provide:

### A. Material Mechanism Designer

Select a material family and its supported physical mechanism.

Display the constitutive model, state variables, valid operating range, and model fidelity.

### B. Material State Editor

Define baseline and field-dependent material states.

Allow local and spatially varying state configuration.

### C. Electrode and Control Designer

Design electrode geometry, segmentation, voltage configuration, and control channels.

### D. Field Visualization

Display electric potential and electric-field distribution where available.

### E. Constitutive Property Visualization

Display spatial distributions of stiffness, anisotropy, damping, prestress, and other supported properties.

### F. Multiphysics Simulation

Run coupled electrical, material-state, mechanical, and wave simulations.

### G. Wave-Field Evaluation

Evaluate the effect of the programmed material on propagation, focusing, scattering, resonance, and energy routing.

### H. Inverse Design

Specify a desired wave-field objective and optimize the material-control configuration.

### I. State Transition Designer

Define and evaluate changes between material configurations.

### J. Validation and Provenance

View calibration, uncertainty, operating limits, and validation status.

Reuse existing editors, panels, visualization, and simulation infrastructure.

Do not create a monolithic interface.

---

# 15. Universal Scientific Visualization Integration

Use the existing Universal Scientific Visualization Engine.

Provide synchronized visualization of:

1. Electrical control geometry.
2. Applied potential.
3. Electric-field distribution.
4. Material internal state.
5. Local constitutive-property distribution.
6. Mechanical strain and stress.
7. Wave propagation.
8. Energy distribution.
9. Material-state transitions.
10. Measurement and uncertainty.

Support:

- Spatial stiffness maps.
- Anisotropy orientation glyphs.
- Material-state fields.
- Electric-field vectors.
- Wave propagation.
- Interference.
- Dynamic focusing.
- Energy-flow visualization.
- Configuration comparison.
- Time-synchronized playback.

A user must be able to see how an electrical control input changes the material, and how that material change alters the wave field.

The visualization must be driven by actual simulation or measurement results.

---

# 16. Experimental Laboratory Integration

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

---

# 17. Reference Application: Electrically Programmable Elastic-Wave Lens

Implement a complete reference application:

**EPEWL-1 — Electrically Programmable Elastic-Wave Lens**

Design a parameterized elastic-wave structure containing a spatial array of electrically addressable material regions.

Use a physically supported field-responsive material mechanism.

The first implementation should use the most defensible mechanism supported by existing solvers and material models.

If a suitable piezoelectric model is available, investigate electromechanical control through induced strain and prestress.

If a validated field-dependent constitutive model is available, use it to demonstrate actual local property modulation.

Do not invent intrinsic stiffness changes merely to create an impressive demonstration.

The reference application must demonstrate:

1. A baseline material configuration.
2. An applied electrical control configuration.
3. The resulting material-state distribution.
4. The resulting constitutive-property distribution.
5. The resulting elastic-wave field.
6. A quantitative comparison against baseline.
7. A second electrical configuration.
8. A different calculated wave-field response.
9. Electrical control-energy accounting where supported.
10. Material and solver limitations.

Implement at least one defensible electrically controlled wave-field transformation.

The focal location should be adjustable through the control configuration if the selected physical mechanism supports it.

If moving a focal point is not physically achievable with the initial mechanism, demonstrate another valid effect and document the limitation.

All results must be calculated by the application.

Do not hardcode desired focal patterns or expected outcomes.

---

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

---

# 19. Automation and MCP

Expose the architecture through existing automation infrastructure.

Support:

- Creating field-programmable materials.
- Selecting material mechanisms.
- Configuring material states.
- Defining spatial property fields.
- Creating electrode layouts.
- Setting electrical control conditions.
- Calculating electric-field distributions.
- Evaluating material response.
- Running coupled simulations.
- Evaluating wave-field behavior.
- Running inverse design.
- Performing sensitivity analysis.
- Comparing configurations.
- Creating Laboratory experiments.
- Exporting reports and data.

Use existing job management, cancellation, provenance, and service conventions.

Document stable schemas.

Do not allow automation to bypass physical operating limits or model-fidelity restrictions.

---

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

---

# 22. Implementation Strategy

Implement in independently verifiable stages.

**Stage 1 — Architecture Audit and Material-State Foundation**

Establish the field-programmable material model and integrate it with existing material architecture.

**Stage 2 — Constitutive Mechanism Framework**

Create reusable mechanism interfaces and implement the first defensible field-responsive material mechanism.

**Stage 3 — Electrical Control Architecture**

Implement electrode, voltage, potential, and electric-field representations.

Use a full electrostatic solver where available; otherwise implement a clearly labeled reduced-order model.

**Stage 4 — Electromechanical Coupling**

Integrate electrical control with material response, strain, prestress, and supported constitutive changes.

**Stage 5 — Spatially Programmable Properties**

Support local and continuously varying material states and constitutive-property fields.

**Stage 6 — Elastic-Wave Integration**

Evaluate how field-controlled material changes alter wave propagation and energy distribution.

**Stage 7 — Inverse Design**

Optimize electrical control configurations for desired physical outcomes.

**Stage 8 — Workspace and Visualization**

Complete Field-Programmable Materials Studio.

**Stage 9 — EPEWL-1 Reference Application**

Implement and validate the electrically programmable elastic-wave lens.

**Stage 10 — Laboratory and Demo Integration**

Complete validation workflows, Demo S, documentation, regression, and release checks.

Prioritize one physically defensible, fully validated mechanism over numerous superficial material-family integrations.

---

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

---

# Final Engineering Principle

A conventional material is generally treated as something that has properties.

An engineered programmable material is something whose properties can be deliberately changed.

RESONANT must make those changes understandable, calculable, optimizable, and measurable.

The engineer should be able to specify a desired physical behavior, design a material capable of producing it, calculate the required control fields, observe the resulting constitutive state, and validate the resulting energy flow.

**We are no longer just designing structures that guide energy. We are designing materials that can change the rules by which energy moves through them.**


## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement, enable, introduces, milestone
  - evidence: 'Implement' [head]; 'new capability' [head]; 'milestone' [head]; 'introduces' [head]; 'objective' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this prompt and process in order' (sent while REQ-CHAT-20261128-004 was in progress). This is the second prompt titled 'Prompt 36' (Field-Programmable Constitutive Materials); queued after the first one (wave-field computing, REQ-CHAT-20261128-143..152). Processed as its 10 implementation stages (section 22), each its own request; this one carries the full statement and stage 1 (the audit, the dependency map, the field-programmable material-state foundation). Builds on the piezoelectr

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this prompt and process in order' (sent while REQ-CHAT-20261128-004 was in progress). This is the second prompt titled 'Prompt 36' (Field-Programmable Constitutive Materials); queued after the first one (wave-field computing, REQ-CHAT-20261128-143..152). Processed as its 10 implementation stages (section 22), each its own request; this one carries the full statement and stage 1 (the audit, the dependency map, the field-programmable material-state foundation). Builds on the piezoelectric models (REQ-CHAT-20261127-001, Prompt 30), architected matter (Prompt 32), the 3D layered solids (REQ-CHAT-20261128-004), metamaterials (Prompt 31), programmable structures (Prompt 35), the laboratory and Demo Studio; Demo S. No field-dependent property without an explicit physical mechanism.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000114
- Evidence: pending
