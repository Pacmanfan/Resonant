# Request: # PROMPT 30 — THE ELECTRIC BELL
## Coupled Acoustic, Mechanical, Piezoelectric a

**Request ID:** REQ-CHAT-20261128-057
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:37:20-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 30 — THE ELECTRIC BELL
## Coupled Acoustic, Mechanical, Piezoelectric and Electrical Energy Conversion

**Project: RESONANT — Wave Field Engineering Studio**

# MISSION

Implement the first complete flagship multiphysics energy-conversion system in RESONANT.

The system will model an acoustic source exciting a mechanical resonator, which transfers mechanical energy into a piezoelectric transducer and produces usable electrical output across an electrical load.

This capability will be presented through a comprehensive demonstration called **The Electric Bell**.

The Electric Bell is intended to become a reference implementation for RESONANT's broader energy-conversion architecture.

It must demonstrate that the software can model a chain of interacting physical domains, account for energy transfer between them, visualize the physical phenomena, and produce independently verifiable numerical results.

The intended energy pathway is:

**Acoustic source → acoustic field → mechanical structure → piezoelectric transducer → electrical circuit → useful electrical output**

Energy may also be stored, reflected, radiated, converted, or dissipated at each stage.

The model must account for these pathways explicitly.

This is not a request to create a visually convincing animation with approximate numbers attached. Implement the physical model first, validate it, and then make the visualization communicate what the model actually computes.

---

# PART I — ARCHITECTURAL AND SCIENTIFIC AUDIT

Before implementation:

1. Read AGENTS.md and all applicable project instructions.
2. Inspect the current multiphysics and coupled-solver architecture.
3. Inspect the energy-conversion architecture introduced in Milestone 27.
4. Inspect the functionally architected matter implementation.
5. Inspect the experimental laboratory and calibration infrastructure.
6. Inspect the geometry and material systems.
7. Inspect the visualization engine from Milestone 28.
8. Inspect Demo Studio and the presentation/recording infrastructure from Milestone 29.
9. Inspect existing acoustic, structural, modal, and electrical models.
10. Review the current energy-accounting implementation.
11. Review all existing physical benchmarks and validation tests.

Produce an architecture report identifying:

- Existing reusable physical models.
- Missing physical models.
- Existing coupling mechanisms.
- Missing coupling mechanisms.
- Available geometry representations.
- Available material properties.
- Available energy-accounting interfaces.
- Available visualization data sources.
- Existing numerical limitations.

Do not duplicate existing engines.

Do not create a second energy ledger or an isolated multiphysics framework.

Extend the existing architecture.

If a prerequisite milestone has not been completed, identify the missing dependency and implement only the necessary compatible foundation.

---

# PART II — DEFINE THE PHYSICAL SYSTEM

Implement a parameterized Electric Bell system.

The initial reference configuration should contain:

1. Acoustic source.
2. Acoustic propagation region.
3. Mechanical resonator.
4. Mechanical support or mounting structure.
5. Piezoelectric transducer.
6. Electrode geometry.
7. Electrical connections.
8. Electrical load.
9. Optional electrical storage element.

The reference design should be simple enough to validate analytically but rich enough to demonstrate meaningful coupled behavior.

The user must be able to change the geometry and physical parameters without rewriting the model.

## 2.1 Acoustic source

Support an acoustic excitation source with configurable:

- Frequency.
- Amplitude.
- Phase.
- Waveform.
- Source position.
- Direction.
- Duration.
- Spatial distribution.

Support at least:

- Harmonic excitation.
- Transient excitation.
- Frequency sweep.

Where supported by the acoustic engine, expose monopole, dipole, and distributed source models.

Clearly distinguish prescribed acoustic excitation from a source whose dynamics are themselves modeled.

## 2.2 Acoustic environment

Support configurable:

- Fluid density.
- Speed of sound.
- Acoustic impedance.
- Damping or attenuation.
- Boundary conditions.
- Ambient pressure.

Provide a reference air configuration.

Allow alternative fluid properties where the acoustic solver supports them.

## 2.3 Mechanical resonator

Implement a mechanical structure that can receive acoustic excitation and transfer energy into the transducer.

The reference structure may be a plate, diaphragm, cantilever, or another physically appropriate resonator.

Provide a clearly defined reference geometry.

Support:

- Density.
- Elastic properties.
- Poisson ratio.
- Damping.
- Boundary constraints.
- Mounting conditions.
- Geometry dimensions.
- Material selection.

Calculate natural frequencies and mode shapes using the appropriate available mechanical model.

Allow excitation near, below, and above resonance.

## 2.4 Piezoelectric transducer

Implement a real piezoelectric constitutive model.

Support the relevant constitutive relationships between:

- Mechanical stress.
- Mechanical strain.
- Electric field.
- Electric displacement.
- Applied voltage.
- Generated charge.

Use a consistent constitutive convention.

For example, implement the stress-charge formulation where appropriate:

\[
T = c^E S - e^T E
\]

\[
D = eS + \epsilon^S E
\]

Where:

- \(T\) is stress.
- \(S\) is strain.
- \(c^E\) is stiffness at constant electric field.
- \(e\) is the piezoelectric coupling tensor.
- \(E\) is electric field.
- \(D\) is electric displacement.
- \(\epsilon^S\) is permittivity at constant strain.

Ensure unit consistency and correct tensor orientation.

Support appropriate piezoelectric material properties, including anisotropic behavior where represented.

Do not assume that every piezoelectric material has identical coupling coefficients.

## 2.5 Electrode configuration

Support:

- Electrode placement.
- Electrode area.
- Electrode orientation.
- Electrode connection.
- Poling direction.
- Electrical boundary conditions.

Provide a physically meaningful distinction between open-circuit and short-circuit conditions.

---

# PART III — MULTIPHYSICS COUPLING

This is the central engineering requirement.

Implement the energy-transfer chain using the existing coupled-engine architecture.

## 3.1 Acoustic-to-mechanical coupling

Acoustic pressure must produce the appropriate mechanical loading on the resonator.

Support the applicable pressure distribution and surface loading.

Where the mechanical model uses modal coordinates, calculate generalized forces consistently from the pressure field and mode shapes.

Do not replace spatially varying loading with an arbitrary scalar force unless the approximation is explicitly declared.

## 3.2 Mechanical-to-piezoelectric coupling

Mechanical deformation must produce electrical response through the piezoelectric constitutive model.

The electrical response must depend on:

- Material coefficients.
- Geometry.
- Electrode configuration.
- Mechanical strain distribution.
- Electrical boundary conditions.

Implement the converse coupling where the electrical boundary conditions influence mechanical response.

Do not implement only a one-way mechanical-to-electrical calculation while describing the model as fully coupled.

## 3.3 Electrical circuit coupling

Connect the piezoelectric transducer to an electrical circuit.

Support:

- Open circuit.
- Short circuit.
- Resistive load.
- Capacitive load.
- Resistive-capacitive load.
- Optional rectifier and storage circuit if supported by the existing electrical modeling architecture.

Calculate voltage, current, charge, power, and stored electrical energy.

Provide transient and frequency-domain operation where supported.

## 3.4 Coupling architecture

Prefer a reusable coupling interface.

The implementation should permit future integration of:

- Electromagnetic generators.
- Thermoelectric devices.
- Magnetostrictive transducers.
- Photovoltaic devices.
- Other energy-conversion mechanisms.

Avoid an Electric-Bell-specific implementation that cannot be generalized.

## 3.5 Coupling validation

Verify that:

- Mechanical loading is consistent with acoustic pressure.
- Piezoelectric charge is consistent with the constitutive model.
- Electrical output responds correctly to mechanical excitation.
- Electrical loading affects the transducer response where two-way coupling is implemented.
- Energy transfer remains consistent across domain boundaries.

Document the coupling formulation and numerical assumptions.

---

# PART IV — SOLVER STRATEGY AND MODEL FIDELITY

Do not assume that a single numerical approach is appropriate for every physical domain.

Select the solver formulation after auditing the existing engines.

Support a hierarchy of models.

## 4.1 Reduced-order reference model

Implement a reference model suitable for rapid parameter studies and analytical validation.

It should include:

- Acoustic excitation.
- Mechanical resonant response.
- Piezoelectric coupling.
- Electrical loading.
- Energy accounting.

Use modal or lumped representations where appropriate.

The reduced-order model must retain physically meaningful coupling coefficients and energy relationships.

## 4.2 Spatially resolved model

Where supported by the existing architecture, implement spatially resolved acoustic and structural fields.

Support:

- Spatial pressure distribution.
- Structural displacement.
- Strain.
- Stress.
- Piezoelectric polarization response.
- Electric potential.
- Electric field.

Preserve geometry and coordinate-system consistency.

## 4.3 Model fidelity labels

Every result must identify its model fidelity:

- Reduced-order.
- Modal.
- Spatially resolved.
- Fully coupled spatial multiphysics.

Use the final label only when every claimed physical domain and coupling is actually represented.

Do not present a reduced-order model as a complete 3D multiphysics solution.

## 4.4 Numerical stability

Implement appropriate:

- Time-step constraints.
- Solver convergence checks.
- Coupling convergence checks.
- Boundary-condition validation.
- Residual monitoring.
- Energy-balance monitoring.

Detect non-convergent coupled solutions.

Do not silently accept unconverged results.

---

# PART V — ENERGY ACCOUNTING

The Electric Bell must become a reference demonstration of RESONANT's energy-accounting system.

## 5.1 Energy pathways

Account for:

**Acoustic domain**
- Incident acoustic energy.
- Reflected acoustic energy.
- Transmitted acoustic energy.
- Acoustic absorption.
- Acoustic energy transferred into mechanical motion.

**Mechanical domain**
- Kinetic energy.
- Elastic strain energy.
- Mechanical damping.
- Energy transferred into piezoelectric coupling.

**Electrical domain**
- Electrical field energy.
- Capacitive storage.
- Resistive dissipation.
- Load power.
- Energy delivered to storage.

Where a pathway is not represented by the selected model, identify it as outside the accounting boundary.

## 5.2 Conservation equation

Implement an appropriate energy balance.

For the complete modeled system:

\[
E_{\mathrm{in}} =
E_{\mathrm{stored}} +
E_{\mathrm{useful}} +
E_{\mathrm{dissipated}} +
E_{\mathrm{outgoing}} +
E_{\mathrm{residual}}
\]

Define each term carefully.

Do not count energy transferred between internal domains as both an input and an output of the complete system.

Track internal transfers separately from external energy flows.

## 5.3 Energy ledger

Integrate directly with the existing energy ledger.

Provide:

- Total input energy.
- Acoustic energy.
- Mechanical energy.
- Electrical energy.
- Useful output energy.
- Dissipated energy.
- Stored energy.
- Residual energy.
- Conversion efficiency.

Provide time-dependent values for transient simulations.

## 5.4 Conversion efficiency

Define the measurement boundary and efficiency metric.

For example:

\[
\eta =
\frac{E_{\mathrm{useful\ electrical}}}
{E_{\mathrm{acoustic\ input}}}
\]

Do not use this definition if the actual system boundary differs.

Distinguish:

- Instantaneous power.
- Average power.
- Energy integrated over a defined interval.
- Peak output.
- Conversion efficiency.

Never report an efficiency without specifying its denominator, measurement interval, and system boundary.

## 5.5 Energy-balance diagnostics

Report:

- Absolute energy residual.
- Relative energy residual.
- Maximum energy imbalance.
- Time-dependent energy balance.
- Coupling transfer residuals.

Define tolerances based on the numerical formulation.

An energy balance that fails tolerance must be reported as a failed verification, not hidden by renormalizing the outputs.

---

# PART VI — PARAMETER EXPLORATION AND OPTIMIZATION

Make the Electric Bell a useful engineering design environment.

Expose relevant parameters:

### Acoustic parameters
- Source frequency.
- Source amplitude.
- Source location.
- Source waveform.
- Fluid properties.

### Mechanical parameters
- Resonator dimensions.
- Thickness.
- Material.
- Support stiffness.
- Damping.
- Boundary conditions.

### Piezoelectric parameters
- Material.
- Thickness.
- Electrode area.
- Poling direction.
- Orientation.
- Coupling coefficients.

### Electrical parameters
- Load resistance.
- Capacitance.
- Circuit configuration.
- Storage capacity.

## 6.1 Parameter sweeps

Support sweeps across:

- Excitation frequency.
- Mechanical dimensions.
- Piezoelectric thickness.
- Electrode area.
- Load resistance.
- Damping.
- Material selection.

## 6.2 Resonance exploration

Display:

- Mechanical resonance.
- Electrical loading effects.
- Open-circuit response.
- Short-circuit response.
- Frequency response.
- Output voltage.
- Output power.
- Conversion efficiency.

## 6.3 Optimization

Integrate with the existing optimization framework.

Allow optimization of:

- Electrical power.
- Conversion efficiency.
- Resonant frequency.
- Bandwidth.
- Mass.
- Mechanical stress.
- Material usage.

Support multi-objective trade-off results.

Include manufacturing constraints where supported.

Do not assume that maximum output power and maximum efficiency occur at the same operating point.

## 6.4 Design comparison

Allow users to compare multiple revisions.

Preserve:

- Original design.
- Modified design.
- Parameter values.
- Material revisions.
- Solver settings.
- Results.
- Optimization provenance.

---

# PART VII — SCIENTIFIC VISUALIZATION

Integrate the model with the Milestone 28 visualization engine.

The visualization must be driven by actual simulation data.

## 7.1 Acoustic visualization

Support:

- Volumetric acoustic pressure.
- Pressure density maps.
- Wavefronts.
- Isosurfaces.
- Cross-sectional pressure maps.
- Acoustic intensity vectors.
- Time-dependent propagation.
- Frequency-dependent response.

Use volume rendering where the available field data and resolution justify it.

## 7.2 Mechanical visualization

Support:

- Original geometry.
- Deformed geometry.
- Displacement vectors.
- Stress maps.
- Strain maps.
- Modal shapes.
- Resonance animation.
- Structural energy distribution.

Clearly distinguish physical displacement from exaggerated deformation.

## 7.3 Piezoelectric visualization

Support:

- Electric potential.
- Electric field.
- Polarization.
- Charge distribution.
- Mechanical strain.
- Piezoelectric coupling response.
- Electrode surfaces.
- Voltage difference.

Use tensor and vector visualization where appropriate.

## 7.4 Electrical visualization

Display:

- Voltage.
- Current.
- Instantaneous power.
- Average power.
- Stored energy.
- Load response.

Synchronize these quantities with the mechanical and acoustic response.

## 7.5 Combined presentation

Provide a coordinated scene in which the viewer can see:

1. Acoustic excitation.
2. Acoustic propagation.
3. Structural response.
4. Piezoelectric deformation.
5. Electrical output.
6. Energy transfer.

The viewer should be able to isolate individual domains or display them together.

---

# PART VIII — THE ELECTRIC BELL DEMONSTRATION

Create a flagship demonstration profile using the existing Demo Studio.

Use the cinematic recording architecture from Milestone 29.

## 8.1 Demonstration identity

Name: **The Electric Bell**

Category: Multiphysics Energy Conversion.

Scientific objective:

Demonstrate the conversion of acoustic energy into mechanical energy and then electrical energy using a piezoelectric transducer.

## 8.2 Presentation sequence

### Scene 1 — Introduction

Open with a detailed view of the complete system.

Show the geometry, acoustic source, mechanical resonator, piezoelectric element, and electrical load.

Display the system's model fidelity.

### Scene 2 — Acoustic excitation

Introduce the acoustic source.

Animate the excitation.

Reveal the pressure field using volumetric rendering.

Show wave propagation and the interaction with the resonator.

### Scene 3 — Mechanical response

Transition the camera toward the mechanical structure.

Display its displacement.

Reveal the relevant resonant mode.

Animate the response.

Display natural frequency and excitation frequency.

### Scene 4 — Piezoelectric conversion

Focus on the transducer.

Reveal its mechanical deformation.

Show the generated electric field and potential distribution.

Display the piezoelectric coupling response.

### Scene 5 — Electrical output

Move the camera toward the electrical connections and load.

Show voltage and current.

Display instantaneous and average electrical power.

### Scene 6 — Energy accounting

Transition to the complete system.

Display the energy ledger.

Animate the energy transfer through the physical domains.

Reveal stored energy, useful output, and dissipative pathways.

### Scene 7 — Parameter exploration

Demonstrate the effect of changing excitation frequency or electrical load.

Compare at least two operating conditions.

Show the actual numerical differences.

### Scene 8 — Engineering conclusion

Present:

- Input energy.
- Useful electrical energy.
- Conversion efficiency.
- Resonant frequency.
- Output power.
- Energy-balance residual.
- Model fidelity.
- Important limitations.

Do not invent results to make the ending more impressive.

## 8.3 Presentation quality

Use:

- Carefully framed camera movement.
- Smooth transitions.
- Synchronized visualization.
- Concise scientific annotations.
- Readable numerical callouts.
- Clear units.
- Appropriate color scales.
- Professional pacing.

Produce a recording suitable for a technical presentation.

---

# PART IX — EXPERIMENTAL VALIDATION

Use the existing experimental laboratory.

Create synthetic reference datasets only where real measurements are unavailable.

Clearly label synthetic data.

## 9.1 Analytical validation

Validate the reduced-order model against appropriate analytical solutions.

Examples:

- Damped harmonic oscillator.
- Forced resonator frequency response.
- Piezoelectric charge generation.
- Open-circuit voltage.
- Resistive load response.
- Electrical power dissipation.

## 9.2 Numerical convergence

Test:

- Time-step refinement.
- Spatial resolution where applicable.
- Modal truncation.
- Coupling convergence.
- Energy conservation.

## 9.3 Independent verification

Where possible, verify selected results using a separately implemented analytical calculation or independent numerical formulation.

Do not use the same calculation twice and call it independent validation.

## 9.4 Measurement comparison

Support imported experimental data for:

- Frequency response.
- Displacement.
- Voltage.
- Current.
- Output power.

Compare measurements with simulation.

Report residuals and uncertainty where available.

## 9.5 Calibration

Allow supported parameters to be calibrated from experimental data.

Maintain the existing laboratory rules:

- Original measurement files remain unchanged.
- Calibration provenance is preserved.
- Identifiability is reported.
- Validation uses independent data.
- Calibration is applied only through an explicit new material or model revision.

---

# PART X — USER INTERFACE

Integrate the Electric Bell into the existing Resonant interface.

Do not create an isolated application or duplicate the existing modeling controls.

Provide an Electric Bell workspace or example project with:

- Geometry.
- Material configuration.
- Acoustic source.
- Mechanical model.
- Piezoelectric configuration.
- Electrical load.
- Solver controls.
- Visualization controls.
- Energy ledger.
- Results.
- Validation status.

Provide a guided setup for the reference system.

Allow users to modify parameters and rerun the model.

Expose advanced solver and physical configuration controls without overwhelming the initial workflow.

Preserve existing application navigation conventions.

---

# PART XI — TESTING AND ACCEPTANCE

Implement comprehensive tests.

## 11.1 Physics tests

Test:

- Acoustic source behavior.
- Acoustic-to-mechanical loading.
- Mechanical resonance.
- Piezoelectric constitutive relationships.
- Electrode boundary conditions.
- Electrical circuit response.
- Two-way coupling where implemented.
- Energy transfer.

## 11.2 Energy tests

Verify:

- Conservation.
- Internal transfer accounting.
- Stored energy.
- Dissipation.
- Useful output.
- Conversion efficiency.
- Residual reporting.

## 11.3 Integration tests

Test the complete reference configuration from acoustic excitation through electrical load.

Test multiple frequencies and electrical loads.

Test transient and frequency-domain cases where supported.

## 11.4 Visualization tests

Verify that:

- Acoustic field data reaches the renderer.
- Mechanical displacement matches solver output.
- Piezoelectric fields match computed quantities.
- Electrical plots match circuit results.
- All views share a consistent simulation timeline.

## 11.5 Demonstration tests

Run The Electric Bell through Demo Studio.

Verify:

- Every presentation step.
- Camera transitions.
- Visualization transitions.
- Numerical callouts.
- Timeline synchronization.
- Screenshots.
- Video export.
- Recording manifest.

## 11.6 Regression tests

Run all relevant existing tests.

Preserve all previous demonstration functionality.

---

# PART XII — ENGINEERING GOVERNANCE

Use the established request-management framework.

Break implementation into independently verifiable requests.

Suggested implementation order:

1. Physical model architecture and requirements.
2. Acoustic excitation and boundary coupling.
3. Mechanical resonator reference model.
4. Piezoelectric constitutive model.
5. Electrical load and circuit coupling.
6. Coupled solver integration.
7. Energy accounting.
8. Analytical validation.
9. Spatially resolved extensions where feasible.
10. Parameter exploration.
11. Optimization integration.
12. Visualization integration.
13. Electric Bell workspace.
14. Demo Studio presentation sequence.
15. Video production.
16. Experimental comparison.
17. Documentation and final audits.

Follow the established T2 verification requirements:

- Core tests.
- GUI tests.
- CMake build.
- CTest.
- Relevant audits.
- Completion gate.

Commit and push completed requests according to project conventions.

Create appropriate ADR, WORK, and VER records.

Update:

- IMPLEMENTATION_STATUS.md.
- DEMO_CATALOG.md.
- Scientific model documentation.
- User documentation.
- Validation documentation.

Record all limitations.

Do not mark the milestone complete merely because the demonstration video exists.

The physics, verification, and demonstration must all pass their respective acceptance criteria.

---

# FINAL ACCEPTANCE CRITERIA

Milestone 30 is complete when:

1. A reusable acoustic-to-mechanical-to-piezoelectric-to-electrical conversion architecture exists.
2. A reference Electric Bell physical configuration is operational.
3. Acoustic excitation produces a physically meaningful mechanical response.
4. Mechanical response produces electrical output through a piezoelectric model.
5. Electrical loading influences the response wherever two-way coupling is claimed.
6. The electrical output is connected to a real modeled circuit or load.
7. Energy transfer is accounted for across the modeled domains.
8. Conservation residuals are calculated and reported.
9. Analytical reference tests pass.
10. Numerical convergence is demonstrated for the applicable models.
11. The visualization engine displays actual physical fields.
12. The Electric Bell workspace is integrated into the application.
13. Parameter exploration is operational.
14. The Electric Bell demonstration runs through Demo Studio.
15. A complete demonstration video can be generated.
16. The exported video has an accompanying reproducibility manifest.
17. Experimental comparison is supported where suitable measurements exist.
18. Scientific limitations and model fidelity are visible to the user.
19. Existing regression tests pass.
20. Documentation and evidence are complete.

---

# THE BIGGER VISION

The Electric Bell is the first complete demonstration of a general principle:

**RESONANT should be able to model how energy moves between physical domains, how structures and materials transform that energy, and how the resulting behavior can be measured, optimized, and understood.**

The architecture established here should be reusable for:

- Acoustic energy harvesting.
- Piezoelectric actuators.
- Ultrasonic transducers.
- Mechanical-to-electrical generators.
- Electromagnetic energy conversion.
- Thermoelectric devices.
- Magnetostrictive systems.
- Coupled acoustic and structural systems.

We are not merely building an electric bell.

We are building the foundation for engineering systems that transform energy through interacting physical phenomena.

Make the physics real. Make the energy accounting rigorous. Make the visualization extraordinary.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: capability, create
  - evidence: 'Implement' [body]; 'capability' [head]; 'create' [head]; 'Implement' [body]; 'Milestone' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this ticket - process in order' (sent while REQ-CHAT-20261128-002 was in progress, after Prompts 28 and 29 were queued). Queued after Prompt 29 (REQ-CHAT-20261128-033..056). Processed as the prompt's 17 implementation steps, each its own request; this one carries the full statement and step 1 (Part I audit, Part II the reference physical system). Overlap: Prompt 27's REQ-CHAT-20261128-005 (piezoelectric multiphysics, cross-domain chains) and -011 (the bell scenario), and Prompt 29's R

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this ticket - process in order' (sent while REQ-CHAT-20261128-002 was in progress, after Prompts 28 and 29 were queued). Queued after Prompt 29 (REQ-CHAT-20261128-033..056). Processed as the prompt's 17 implementation steps, each its own request; this one carries the full statement and step 1 (Part I audit, Part II the reference physical system). Overlap: Prompt 27's REQ-CHAT-20261128-005 (piezoelectric multiphysics, cross-domain chains) and -011 (the bell scenario), and Prompt 29's REQ-CHAT-20261128-048 (demonstration I) come first; this milestone extends what they deliver and does not duplicate it.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000041
- Evidence: pending
