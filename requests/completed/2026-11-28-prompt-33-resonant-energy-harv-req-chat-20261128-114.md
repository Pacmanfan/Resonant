# Request: # PROMPT 33 — RESONANT ENERGY HARVESTER
## Integrated Wave-to-Electrical Convers

**Request ID:** REQ-CHAT-20261128-114
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:58-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 33 — RESONANT ENERGY HARVESTER
## Integrated Wave-to-Electrical Conversion, Engineered Resonators, and Optimized Energy-Capture Devices

**Project:** RESONANT — Wave Field Engineering Studio  
**Milestone:** 33  
**Type:** Integrated multiphysics engineering application  
**Priority:** Major flagship capability

---

# 1. Mission

Implement a complete, scientifically defensible **Resonant Energy Harvester** engineering capability in RESONANT.

This milestone brings together several capabilities that have been developed independently:

- Acoustic wave propagation and focusing.
- Periodic structures and acoustic metamaterials.
- Architected and functionally graded matter.
- Structural resonance and modal engineering.
- Piezoelectric energy conversion.
- Electrical load and circuit modeling.
- Energy accounting and conversion efficiency.
- Multiphysics optimization.
- Experimental measurement, calibration, and validation.
- Advanced scientific visualization and cinematic demonstration.

The result must be a reusable engineering environment in which a user can design, simulate, compare, and optimize a device that captures energy from an incident wave or vibration and converts it into useful electrical output.

This is not simply a demonstration of the Electric Bell. It is a more complete engineering problem.

The central question is:

**Can we engineer the propagation medium, resonant structure, material architecture, and transducer together to capture more useful energy from a defined environment than a conventional design?**

RESONANT must provide the models and measurements needed to answer that question quantitatively.

The flagship application will be a resonant acoustic energy harvester using a piezoelectric transducer. The architecture must remain reusable for future vibration harvesters and other supported energy-conversion technologies.

Do not claim universal energy harvesting, unlimited bandwidth, or efficiencies unsupported by the underlying models.

---

# 2. First task: architectural reconnaissance

Before implementing anything, perform a comprehensive audit of the existing application.

Inspect the actual implementation of:

1. Electric Bell and coupled energy-conversion infrastructure from Milestone 30.
2. Acoustic wave propagation and acoustic field solvers.
3. Metamaterial and Bloch-Floquet infrastructure from Milestone 31.
4. Architected matter, graded materials, and interfaces from Milestone 32.
5. Structural mechanics, modal analysis, and forced response.
6. Piezoelectric constitutive models and electrical coupling.
7. Electrical circuits, loads, and energy-storage models.
8. Energy accounting and conservation diagnostics.
9. Optimization and inverse-design infrastructure.
10. Experimental Laboratory, calibration, and validation workflows.
11. Universal Scientific Visualization Engine from Milestone 28.
12. Demo Studio and cinematic recording from Milestone 29.
13. Existing geometry, mesh, material, and revision-management systems.

Produce an architecture map showing which existing services and data models will be reused.

**Do not build parallel versions of existing capabilities.**

Identify missing physics, missing interfaces, and fidelity limitations before selecting the implementation strategy.

Create a dependency and capability matrix that distinguishes:

- Existing and reusable.
- Existing but requiring extension.
- Missing and required for this milestone.
- Optional future capability.

Do not assume that a capability exists merely because its name appears in a class, menu, or documentation page. Verify the actual implementation and tests.

---

# 3. The reference device

Implement a complete reference design named:

**RESONANT Acoustic Energy Harvester — REH-1**

The reference device must be configurable, reproducible, and suitable for comparative engineering studies.

Its architecture should contain the following functional stages:

1. Incident acoustic energy source.
2. Acoustic propagation and collection region.
3. Optional acoustic metamaterial or focusing structure.
4. Mechanical resonator.
5. Architected structural material.
6. Piezoelectric transducer.
7. Electrical interface and load.
8. Optional supported power conditioning or storage.
9. Measurement and energy-accounting boundary.

The implementation must support replacing individual stages without rebuilding the entire device.

For example, a user should be able to compare:

- A conventional acoustic resonator.
- A resonator with an engineered acoustic focusing structure.
- A resonator using a periodic metamaterial.
- A resonator using a functionally graded structure.
- A resonator with a different piezoelectric configuration.
- Multiple resonators arranged as an array.

The reference design must have a clearly defined operating environment, geometry, material properties, excitation, and electrical load.

Provide a documented baseline configuration with reasonable physical parameters. Clearly identify assumed, measured, and literature-derived parameters. Do not present illustrative assumptions as measured properties.

---

# 4. Acoustic energy collection and propagation

The incident acoustic field is the input energy source.

Implement the necessary acoustic models using existing RESONANT solvers wherever possible.

The model must account for the parameters that materially influence energy capture:

- Incident pressure amplitude.
- Frequency and frequency spectrum.
- Waveform and temporal variation.
- Source distance and geometry, where relevant.
- Propagation medium and its properties.
- Boundary conditions.
- Acoustic impedance.
- Reflection and transmission.
- Absorption and dissipative losses.
- Spatial distribution of incident energy.

Support both:

**Single-frequency excitation**

Useful for identifying resonant behavior and measuring frequency response.

**Frequency-swept and broadband excitation**

Useful for measuring operating bandwidth, robustness, and performance under realistic environments.

Where supported, permit time-dependent excitation.

The application must distinguish incident acoustic intensity from pressure amplitude. Do not treat pressure amplitude as equivalent to energy flux.

For a plane progressive harmonic acoustic wave, the implementation should use the appropriate relationship between pressure, particle velocity, and intensity. For example, under the applicable plane-wave assumptions:

\[
I = \frac{p_{\mathrm{rms}}^2}{\rho c}
\]

where:

- \(p_{\mathrm{rms}}\) is RMS acoustic pressure.
- \(\rho\) is the medium density.
- \(c\) is the speed of sound.

This relationship must not be applied indiscriminately to standing waves, near fields, or arbitrary acoustic fields.

Use the appropriate local intensity or energy-flux formulation for the actual field model.

## 4.1 Collection geometry

Allow the user to define:

- Collector aperture.
- Resonator entrance geometry.
- Acoustic channel dimensions.
- Tapered or shaped collection structures.
- Reflective and absorptive surfaces.
- Focusing structures.
- Coupling interfaces between the acoustic and mechanical domains.

Where appropriate, calculate the effective acoustic collection area and compare it with the physical aperture.

Do not imply that a passive structure creates energy or increases total available energy. It may redistribute, concentrate, reflect, or redirect energy, subject to conservation and losses.

## 4.2 Acoustic metamaterial integration

Reuse Milestone 31.

Permit an acoustic metamaterial to be placed upstream of, around, or integrated with the mechanical resonator.

Support only the structures and physics actually implemented.

Potential configurations include:

- Periodic resonant inclusions.
- Locally resonant structures.
- Acoustic bandgap structures.
- Defect modes.
- Graded periodic structures.
- Waveguiding and focusing arrangements.

Calculate the effects on the incident field and the energy delivered to the mechanical interface.

Compare the metamaterial configuration with a geometrically and materially documented conventional reference.

Do not assume that a visually concentrated field necessarily produces increased useful electrical power. That must be demonstrated by the coupled model.

---

# 5. Mechanical resonator engineering

Implement the mechanical energy-capture component as a first-class design object.

Support the geometries that the existing mechanical infrastructure can reliably model, prioritizing:

- Cantilever resonators.
- Membrane or plate resonators.
- Beam-based resonators.
- Tuned mechanical masses.
- Multiple coupled resonators.
- Resonator arrays.

The user must be able to define:

- Geometry and dimensions.
- Mass distribution.
- Density.
- Elastic properties.
- Damping.
- Boundary conditions.
- Mechanical coupling.
- Attachment and support conditions.
- Transducer placement.

Reuse the existing modal-analysis and forced-response infrastructure.

## 5.1 Resonance characterization

Calculate and display:

- Natural frequencies.
- Mode shapes.
- Modal participation.
- Frequency response.
- Displacement.
- Velocity.
- Acceleration.
- Stress and strain.
- Mechanical energy storage.
- Damping losses.

Identify the frequency at which useful energy transfer to the electrical domain is maximized.

Do not assume this is always the undamped natural frequency or the maximum-displacement frequency.

Electrical loading can alter effective mechanical damping and resonance behavior. Where the coupled model supports it, demonstrate and quantify this interaction.

## 5.2 Coupled resonators

Allow multiple resonant elements to be configured in a common structure.

Support coupled modes and frequency splitting where the underlying mechanical model can calculate them.

A future design may use several resonators tuned to different frequencies to increase usable bandwidth.

Do not represent a collection of independent resonators as a coupled system unless their mechanical interaction is actually modeled.

---

# 6. Architected material integration

Reuse Milestone 32 as the material architecture foundation.

The resonator must be constructible from architected material definitions rather than being limited to a single homogeneous material.

Support, where implemented:

- Cellular and lattice structures.
- Layered materials.
- Composite architectures.
- Functionally graded structures.
- Anisotropic materials.
- Local stiffness variation.
- Local density variation.
- Engineered damping distributions.
- Embedded or attached transducer regions.
- Interface and interphase properties.

The user should be able to explore how the architecture affects:

- Resonance frequency.
- Modal shape.
- Mechanical impedance.
- Stress concentration.
- Mechanical energy storage.
- Damping.
- Piezoelectric strain distribution.
- Electrical output.

Where a homogenized model is used, clearly identify its scale-separation assumptions and validity range.

Where an explicit microstructure model is available, preserve the relationship between its geometry, material properties, and resulting response.

Do not silently substitute homogenized properties for an explicit microstructure calculation.

## 6.1 Material design comparison

Create a reusable comparison workflow for:

1. Conventional homogeneous resonator.
2. Layered resonator.
3. Functionally graded resonator.
4. Cellular or lattice resonator.
5. Resonator with an engineered metamaterial interface.

Not every design must be supported by the same solver fidelity.

Each comparison must report the actual model fidelity and any excluded effects.

---

# 7. Piezoelectric energy conversion

Reuse the piezoelectric model developed for Milestone 30.

The electrical conversion stage must be physically coupled to the mechanical resonator.

Use the appropriate constitutive formulation, such as:

\[
T = c^E S - e^T E
\]

\[
D = eS + \epsilon^S E
\]

where:

- \(T\) is mechanical stress.
- \(S\) is mechanical strain.
- \(c^E\) is stiffness at constant electric field.
- \(e\) is the piezoelectric coupling matrix.
- \(E\) is electric field.
- \(D\) is electric displacement.
- \(\epsilon^S\) is permittivity at constant strain.

Use the existing implementation's actual conventions and verify tensor orientation, sign conventions, and units.

Allow the user to define:

- Piezoelectric material.
- Transducer geometry.
- Electrode configuration.
- Polarization direction.
- Transducer placement.
- Electrical connection.
- Mechanical attachment.
- Electrical boundary conditions.

Calculate the electrical output supported by the selected model:

- Open-circuit voltage.
- Short-circuit charge or current.
- Loaded voltage.
- Loaded current.
- Instantaneous power.
- Average power.
- Electrical energy delivered over an interval.

Where spatially resolved electrical fields are available, provide their distribution and relevant derived quantities.

Do not infer electrical output from mechanical displacement using an arbitrary conversion coefficient when a constitutive model is available.

## 7.1 Electrical load matching

Integrate the electrical load model.

At minimum, support the existing validated load types, prioritizing:

- Open circuit.
- Short circuit.
- Resistive load.
- Capacitive load.
- RC load.

Permit parameter sweeps across load resistance and capacitance.

Identify the load conditions that maximize useful output for a defined operating condition.

Report the operating conditions under which the result is valid.

If the existing circuit infrastructure supports rectification, power conditioning, or energy storage, integrate those models.

Otherwise, clearly mark them as future extensions. Do not simulate a rectifier or battery using an unexplained efficiency multiplier.

---

# 8. Complete energy accounting

This is a mandatory core feature.

RESONANT must calculate a complete energy ledger across the device.

Define the control volume and its boundaries before calculating efficiency.

Track, where supported:

- Incident acoustic energy.
- Reflected acoustic energy.
- Transmitted acoustic energy.
- Absorbed acoustic energy.
- Mechanical energy transferred into the resonator.
- Stored mechanical energy.
- Mechanical dissipation.
- Piezoelectric conversion.
- Electrical energy delivered to the load.
- Electrical energy retained in modeled storage.
- Electrical losses.
- Residual numerical imbalance.

Internal energy transfers must not be double-counted as additional energy sources.

The application must distinguish:

- Energy.
- Power.
- Energy density.
- Power density.
- Instantaneous values.
- Time-averaged values.
- Integrated values over a defined interval.

For a transient simulation, calculate energy over a consistent time interval.

For harmonic steady-state simulations, calculate average power using the correct RMS or cycle-averaged quantities.

## 8.1 Efficiency definitions

Do not display a single unlabeled efficiency percentage.

Provide clearly defined metrics, including where calculable:

**Acoustic capture efficiency**

\[
\eta_{\mathrm{capture}} =
\frac{P_{\mathrm{mechanical\ input}}}
{P_{\mathrm{incident\ acoustic}}}
\]

**Electromechanical conversion efficiency**

\[
\eta_{\mathrm{conversion}} =
\frac{P_{\mathrm{electrical\ output}}}
{P_{\mathrm{mechanical\ input}}}
\]

**Overall useful efficiency**

\[
\eta_{\mathrm{overall}} =
\frac{P_{\mathrm{useful\ electrical}}}
{P_{\mathrm{incident\ acoustic}}}
\]

The precise numerator and denominator must correspond to the actual control-volume boundaries and modeled losses.

If a term cannot be calculated reliably, mark the metric unavailable rather than substituting an estimate without disclosure.

## 8.2 Conservation diagnostics

Implement automated checks for:

- Energy imbalance.
- Missing energy pathways.
- Double-counted transfers.
- Inconsistent simulation intervals.
- Unit mismatches.
- Unphysical negative dissipation.
- Numerical instability.

Display the residual as both an absolute quantity and a normalized quantity where meaningful.

Set acceptance tolerances based on the solver, discretization, and numerical method. Do not invent a universal tolerance that every model must satisfy.

A model that fails its conservation checks must not be presented as a validated design result.

---

# 9. Integrated design optimization

The harvester must become a genuine engineering optimization problem.

Reuse the existing optimization infrastructure.

Allow the user to select design variables from the supported model:

- Resonator dimensions.
- Resonator mass.
- Material properties.
- Grading profiles.
- Lattice parameters.
- Metamaterial geometry.
- Unit-cell dimensions.
- Number and placement of resonators.
- Transducer dimensions and location.
- Piezoelectric material.
- Electrical load.
- Damping and coupling parameters.

## 9.1 Objective functions

Support objective functions such as:

- Maximum average electrical power.
- Maximum useful energy over a specified interval.
- Maximum overall efficiency.
- Maximum operating bandwidth.
- Maximum power density.
- Maximum energy per unit mass.
- Minimum mass for a target output.
- Minimum stress for a target output.
- Maximum robustness across a frequency range.

Allow multiobjective optimization where supported.

For example:

- Maximize electrical output.
- Minimize device mass.
- Minimize peak stress.
- Maximize bandwidth.
- Maintain manufacturability.

Do not collapse multiple objectives into an arbitrary weighted sum without exposing the weights and their meaning.

## 9.2 Constraints

Implement physically meaningful constraints:

- Maximum stress.
- Maximum strain.
- Maximum displacement.
- Maximum temperature if thermal coupling is actually modeled.
- Material property bounds.
- Geometric constraints.
- Manufacturing limitations.
- Minimum feature sizes.
- Electrical voltage and current limits.
- Required operating frequency range.

The optimizer must reject infeasible candidates and explain why.

## 9.3 Robustness and uncertainty

Include uncertainty analysis using the existing uncertainty infrastructure.

Investigate sensitivity to:

- Material-property variation.
- Manufacturing tolerances.
- Damping variation.
- Source-frequency variation.
- Incident amplitude variation.
- Electrical load variation.
- Temperature variation, if supported.

Distinguish deterministic optimization from robust or probabilistic optimization.

Do not label a design robust merely because it performs well at one nominal operating point.

---

# 10. Bandwidth and operating environment

A practical energy harvester must work under a defined operating environment.

Provide a frequency-response study covering the user-selected operating range.

Display:

- Incident acoustic power.
- Mechanical response.
- Piezoelectric output.
- Electrical load power.
- Overall efficiency.
- Resonant frequencies.
- Useful operating bandwidth.
- Performance degradation away from resonance.

Support comparison of:

1. A single tuned resonator.
2. Multiple tuned resonators.
3. Coupled resonators.
4. Metamaterial-assisted configurations.

Where a bandwidth metric is reported, define its threshold and measurement basis.

For example, a user-selected fraction of peak electrical output may define a useful operating band. Do not use a bandwidth number without identifying the threshold.

The application should help answer an important engineering question:

**Is the device a narrowband resonant collector, or has the architecture meaningfully expanded its useful operating range?**

---

# 11. Multi-device arrays

Extend the design to arrays of energy harvesters.

Support configurations such as:

- Linear arrays.
- Planar arrays.
- Repeated unit-cell arrays.
- Multiple resonators with different tuning frequencies.
- Spatially distributed harvesters.

Where the acoustic model supports it, calculate mutual acoustic interactions, interference, and shadowing.

Where mechanical or electrical coupling is modeled, include those interactions explicitly.

Do not assume independent outputs can always be added. The model must account for interactions that materially affect the result.

Provide array-level metrics:

- Total incident energy.
- Total useful electrical output.
- Per-element output.
- Spatial output distribution.
- Array efficiency.
- Mass and volume.
- Variation between elements.

This capability should be architecturally reusable for future engineered acoustic surfaces and distributed energy-capture structures.

---

# 12. Visualization and scientific exploration

Use the Universal Scientific Visualization Engine from Milestone 28.

Do not create a separate visualization framework for this milestone.

The harvester must be visually understandable as a complete physical system.

Provide synchronized views for:

**Acoustic domain**
- Pressure field.
- Particle velocity.
- Acoustic intensity.
- Wave propagation.
- Standing waves.
- Reflection and transmission.
- Focusing and concentration.
- Metamaterial unit-cell behavior.

**Mechanical domain**
- Undeformed and deformed geometry.
- Mode shapes.
- Displacement.
- Velocity.
- Stress and strain.
- Resonance response.
- Energy distribution.
- Damping.

**Piezoelectric domain**
- Strain distribution.
- Electric potential.
- Electric field.
- Electric displacement.
- Charge distribution where available.

**Electrical domain**
- Voltage.
- Current.
- Instantaneous power.
- Average power.
- Load response.
- Integrated energy.

**System-level views**
- Complete energy-flow diagram.
- Energy ledger.
- Frequency-response comparison.
- Efficiency breakdown.
- Design optimization history.
- Uncertainty and sensitivity visualization.

## 12.1 Synchronized simulation playback

The user must be able to select a simulation time or frequency and inspect the corresponding state across all coupled domains.

Linked views must use the same underlying simulation state.

Do not animate independent visual effects that imply physical coupling when the corresponding quantities were not calculated.

## 12.2 Presentation quality

The reference device should be visually compelling, but engineering accuracy takes priority.

Provide:

- A clear device cutaway.
- Visible acoustic propagation.
- Structural deformation.
- Transducer location.
- Electrical output indication.
- Energy-flow visualization.
- Optional particle or field visualization where scientifically appropriate.

Allow the user to switch between Engineering, Analytical, Material Science, and Cinematic presentation styles.

Every color mapping and visual encoding must have a defined physical meaning.

---

# 13. Dedicated Energy Harvester workspace

Create a coherent user workflow rather than scattering the capability across unrelated panels.

The workspace should guide users through the engineering process.

Suggested sections:

1. **Device Architecture** — assemble and configure the complete device.
2. **Acoustic Environment** — define source, medium, and incident field.
3. **Structure and Materials** — configure resonators and architected matter.
4. **Transducer and Circuit** — configure piezoelectric conversion and load.
5. **Simulation** — configure fidelity, excitation, solver, and time/frequency range.
6. **Results** — inspect fields, frequency response, output, and energy accounting.
7. **Optimization** — configure design variables, objectives, and constraints.
8. **Validation** — import measurements, calibrate, and independently validate.
9. **Comparison** — compare device revisions and alternative architectures.

The exact UI organization should follow the existing application conventions.

The user must be able to save the device as a project artifact with its complete configuration and provenance.

Every result must identify the design revision and simulation configuration that generated it.

---

# 14. Experimental validation

Integrate with the Experimental Laboratory from Milestone 32 and the existing measurement infrastructure.

The objective is to make the harvester experimentally testable, not to claim experimental validation without measurements.

Support import and comparison of relevant measurements, such as:

- Acoustic pressure measurements.
- Frequency sweeps.
- Resonator displacement.
- Accelerometer measurements.
- Piezoelectric voltage.
- Piezoelectric current.
- Load power.
- Impedance measurements.
- Temperature measurements where available.

Preserve original measurement files.

Record:

- Instrument and acquisition method.
- Sampling rate.
- Calibration information.
- Units.
- Measurement uncertainty.
- Sensor location.
- Excitation conditions.
- Environmental conditions.
- Time and frequency references.

Provide model-to-measurement comparisons and residual analysis.

Allow parameter calibration using the existing Laboratory workflow.

Maintain strict separation between:

- Calibration data.
- Independent validation data.
- Synthetic demonstration data.
- Simulated data.
- Actual experimental data.

Do not use the same observations for calibration and then present agreement with those observations as independent validation.

When validation data is unavailable, report the model as unvalidated against experiment.

---

# 15. Design comparison: conventional versus engineered

Create a standard comparison workflow that demonstrates whether engineered structures actually improve the device.

The baseline comparison must include at least:

**Design A — Conventional resonator**

A straightforward resonant acoustic collector with a conventional mechanical structure and piezoelectric transducer.

**Design B — Architected resonator**

A resonator using an engineered material architecture.

**Design C — Metamaterial-assisted resonator**

A resonator incorporating a supported acoustic focusing or metamaterial structure.

**Design D — Integrated optimized design**

An optimized combination of acoustic geometry, material architecture, mechanical resonance, transducer placement, and electrical load.

The comparison must use equivalent incident conditions, consistent output definitions, and clearly documented model settings.

Report:

- Incident acoustic power.
- Captured mechanical power.
- Electrical output power.
- Overall efficiency.
- Operating bandwidth.
- Device mass.
- Peak stress.
- Useful energy over a defined interval.
- Model fidelity.
- Numerical energy residual.

The results should make it possible to identify whether a gain comes from:

- Better acoustic collection.
- Improved mechanical coupling.
- Higher electromechanical conversion.
- Better load matching.
- Reduced losses.
- A combination of these effects.

Do not attribute an improvement to a component unless the comparison isolates or otherwise supports that conclusion.

---

# 16. Reference engineering study

Create a complete, reproducible reference study named:

**REH-1: Resonant Acoustic Energy Harvester — Baseline and Optimization Study**

The study must include:

1. A defined acoustic environment.
2. A documented conventional resonator.
3. A piezoelectric transducer.
4. A supported electrical load.
5. A complete energy ledger.
6. A frequency-response sweep.
7. A material architecture comparison.
8. A metamaterial-assisted comparison where supported.
9. An optimization run.
10. An uncertainty or sensitivity study.
11. A validation-ready measurement configuration.
12. A final engineering report.

Use realistic, internally consistent parameters.

If a parameter is illustrative, say so.

If the current solver cannot support a requested physical effect, document the limitation and use a defensible lower-fidelity model rather than inventing results.

The study must be runnable from a clean application state.

---

# 17. Demo Studio integration

Create a flagship demonstration:

**Demo O — Resonant Energy Harvester**

Integrate it into the evolved Demo Studio from Milestone 29.

The demonstration should tell a coherent scientific and engineering story.

Suggested sequence:

**Scene 1 — The energy source**

Introduce the incident acoustic field and define the available energy.

**Scene 2 — The conventional resonator**

Show how a conventional resonator responds to the incoming wave.

**Scene 3 — Engineered propagation**

Introduce an acoustic metamaterial or focusing structure and show its calculated effect on the field.

**Scene 4 — Architected matter**

Reveal the internal resonator architecture and demonstrate its effect on mechanical response.

**Scene 5 — Mechanical resonance**

Show the resonant mode and its response to the incident excitation.

**Scene 6 — Electromechanical conversion**

Show the piezoelectric transducer responding to mechanical strain and producing electrical output.

**Scene 7 — The electrical load**

Show voltage, current, and useful power delivered to the load.

**Scene 8 — Follow the energy**

Display the energy ledger, including losses and residual numerical imbalance.

**Scene 9 — Optimization**

Compare the conventional and optimized configurations.

**Scene 10 — Engineering conclusion**

Present measured or simulated performance, model fidelity, operating range, and limitations.

The demonstration must use actual outputs from the application.

Do not hardcode performance numbers into the presentation.

Use the Demo Studio's deterministic execution, presentation timeline, visualization sequencing, and video production capabilities.

Include a complete export manifest and reproducibility information.

If actual experimental data is unavailable, clearly label the demonstration as simulation-based.

---

# 18. Engineering report and export

Provide a reproducible engineering report containing:

- Device description.
- Geometry and material architecture.
- Acoustic environment.
- Mechanical model.
- Piezoelectric model.
- Electrical load.
- Solver configuration.
- Model fidelity.
- Assumptions and exclusions.
- Frequency-response results.
- Electrical output.
- Energy accounting.
- Optimization results.
- Sensitivity and uncertainty.
- Design comparison.
- Validation status.
- Known limitations.

Export relevant numerical data in appropriate formats, reusing existing export infrastructure.

Every export must identify the device revision and simulation run.

The report must distinguish between calculated results, assumptions, and experimental observations.

---

# 19. Scientific verification and testing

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

---

# 20. Model fidelity and honest capability reporting

The system must explicitly identify the fidelity of every result.

Use clear labels such as:

- Analytical.
- Reduced-order.
- Homogenized.
- Spatially resolved.
- Fully coupled.
- Partially coupled.
- Experimental.
- Calibrated.
- Independently validated.

These labels must describe what the implementation actually calculates.

For example:

A reduced-order piezoelectric resonator model must not be presented as a fully resolved three-dimensional piezoelectric simulation.

A homogenized metamaterial model must not be presented as an explicit unit-cell simulation.

A one-way coupled model must not be presented as bidirectionally coupled.

A simulated energy balance must not be presented as experimental validation.

Where the application uses approximations, expose their assumptions and applicable range.

If a physical effect is unsupported, state that explicitly.

**Scientific credibility is more important than the number of features shown in a demonstration.**

---

# 21. Architecture and implementation requirements

The capability must be reusable beyond REH-1.

Create or extend appropriate domain models and services for:

- Energy harvester device architecture.
- Acoustic collection systems.
- Resonant mechanical structures.
- Transducer assemblies.
- Electrical loads.
- Coupled energy pathways.
- Device-level simulation configuration.
- Performance metrics.
- Design comparisons.
- Optimization problems.
- Validation records.

Keep domain models independent of GUI presentation.

Reuse existing simulation engines and material definitions.

Avoid tightly coupling the device model to a particular renderer.

Ensure that project serialization preserves all relevant design information and provenance.

Support versioned device revisions.

Do not silently change the meaning of an existing saved project when extending the schema.

Use explicit migration and compatibility handling where required.

---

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

---

# 23. Implementation sequence

Implement this milestone in controlled stages.

**Stage 1 — Architecture and reference model**

- Audit dependencies.
- Define REH-1.
- Establish model fidelity.
- Reuse existing acoustic, mechanical, piezoelectric, and circuit infrastructure.
- Define energy boundaries.

**Stage 2 — Coupled device simulation**

- Implement acoustic-to-mechanical coupling.
- Integrate the resonator and piezoelectric transducer.
- Integrate the electrical load.
- Verify energy transfer.

**Stage 3 — Material and metamaterial integration**

- Incorporate architected matter.
- Incorporate supported acoustic metamaterial structures.
- Enable conventional-versus-engineered comparisons.

**Stage 4 — Energy accounting and analysis**

- Implement device-level energy ledger.
- Add frequency response and bandwidth analysis.
- Add performance metrics and diagnostics.

**Stage 5 — Optimization and uncertainty**

- Expose supported design variables.
- Implement meaningful objectives and constraints.
- Add sensitivity and robustness analysis.

**Stage 6 — Workspace and visualization**

- Implement the integrated engineering workflow.
- Add synchronized scientific views.
- Integrate the visualization engine.

**Stage 7 — Experimental Laboratory**

- Implement measurement-ready workflows.
- Add calibration and independent validation.
- Preserve provenance.

**Stage 8 — Reference study and Demo O**

- Build the reproducible REH-1 study.
- Implement Demo O.
- Produce the engineering report and video output.

**Stage 9 — Verification and completion**

- Run all required tests.
- Resolve regressions.
- Complete documentation and evidence.
- Pass the project's full completion gate.

If the full spatially resolved coupled model is beyond the current architecture, do not fake it or force an unstable implementation. Deliver a rigorously validated reduced-order model first, with a clean architecture for subsequent spatial extensions. Explicitly identify what remains.

---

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

---

# 25. Final engineering objective

The ultimate objective is to make RESONANT capable of designing an energy-harvesting device as a unified physical system.

The acoustic field is not a decorative input.

The metamaterial is not merely an interesting geometry.

The resonator is not just a vibrating object.

The piezoelectric element is not an arbitrary voltage generator.

The electrical output is not a number selected for a presentation.

Each stage must have a defensible physical relationship to the next.

The user should be able to start with an incident wave, engineer the structure that receives it, tune its mechanical response, select its transducer and electrical load, optimize the design, and quantify the useful energy actually delivered.

**The ambition is to move from simulating individual physical phenomena to engineering complete devices that transform energy in measurable, verifiable ways.**

That is the next major step for RESONANT.


## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: capabilities, milestone, reusable, user can
  - evidence: 'Milestone' [body]; 'capability' [body]; 'Implement' [body]; 'capability' [body]; 'milestone' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this ticket and process in order' (sent while REQ-CHAT-20261128-002 was in progress). Queued after Prompt 32 (REQ-CHAT-20261128-094 and its steps). Processed as the prompt's 9 implementation stages (section 23), each its own request; this one carries the full statement and stage 1 (reconnaissance, the REH-1 reference model, fidelity, energy boundaries). Builds on Prompt 30's electric bell and conversion chain (REQ-CHAT-20261128-057..073), Prompt 31's metamaterials (-074..093), Prompt 

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this ticket and process in order' (sent while REQ-CHAT-20261128-002 was in progress). Queued after Prompt 32 (REQ-CHAT-20261128-094 and its steps). Processed as the prompt's 9 implementation stages (section 23), each its own request; this one carries the full statement and stage 1 (reconnaissance, the REH-1 reference model, fidelity, energy boundaries). Builds on Prompt 30's electric bell and conversion chain (REQ-CHAT-20261128-057..073), Prompt 31's metamaterials (-074..093), Prompt 32's architected matter, the accounting (REQ-CHAT-20261126-022) and the laboratory; Demo O. A validated reduced-order model first if the spatial coupled model is beyond the architecture.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000103
- Evidence: pending
