# Request: # PROMPT 37 — PROGRAMMABLE WAVE-FIELD COMPUTING AND PHYSICAL INFORMATION PROCESS

**Request ID:** REQ-CHAT-20261128-163
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:44:23-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 37 — PROGRAMMABLE WAVE-FIELD COMPUTING AND PHYSICAL INFORMATION PROCESSING

## Project: RESONANT — Wave Field Engineering Studio

## Mission

Implement a major new scientific and engineering capability in RESONANT:

**Programmable Wave-Field Computing and Physical Information Processing**

This milestone builds directly upon Field-Programmable Constitutive Materials (FPCM), programmable structures, metamaterials, coupled resonators, nonlinear dynamics, and the existing multiphysics simulation infrastructure.

The objective is to design physical systems that perform useful information-processing operations through their own physical behavior.

The central idea is:

**A physical structure can be engineered to transform information through wave propagation, interference, resonance, coupling, and spatially programmable constitutive behavior.**

Unlike a conventional fixed signal-processing network, a programmable physical computing system can change its operation by changing its local material states, coupling relationships, boundary conditions, and excitation configurations.

For example:

- An electrically controlled stiffness distribution can alter a network's transfer function.
- A spatially varying anisotropic material can change propagation paths.
- A resonator network can combine or separate frequency components.
- Interference can implement physically realized weighted combinations.
- Reconfigurable material regions can change how signals are routed.
- Nonlinear physical elements can implement supported threshold or state-dependent operations.
- Sensor feedback can select new material configurations in response to incoming signals.

RESONANT must make these systems designable, simulatable, optimizable, measurable, and comparable against conventional digital reference implementations.

This is not a request to build a generic computer simulator.

It is not a request to label every wave simulation as physical computation.

The system must establish exactly which operations are performed by physical dynamics, which are simulated, which are performed digitally, and which are implemented by hybrid systems.

Prioritize acoustic and mechanical/elastic-wave processing.

Do not spread implementation across every possible physical domain.

The result must be a scientifically credible foundation for programmable physical computing.

---

# 1. Architectural Reconnaissance

Before implementation, audit the existing codebase.

Inspect:

- Field-Programmable Constitutive Material System.
- Material-state models and spatial constitutive fields.
- Electrical control and electrode architecture.
- Piezoelectric and electromechanical coupling.
- Programmable structures.
- Metamaterial unit cells and dispersion models.
- Coupled resonators.
- Acoustic and elastic wave solvers.
- FDTD and other available time-domain solvers.
- Frequency-domain and transfer-function analysis.
- Nonlinear dynamics.
- Adaptive control.
- Experimental Laboratory.
- Universal Scientific Visualization Engine.
- Optimization and inverse design.
- Automation and MCP.
- Demo Studio.

Identify which components can be reused without modification, which require extension, and which capabilities are genuinely missing.

Do not introduce a competing material-state, solver, optimization, or visualization architecture.

Produce an architecture dependency map.

Explicitly identify which computational operations can be physically represented by the existing models and which require new physical models.

---

# 2. Foundational Architecture: Physical Computational Systems

Create a reusable architecture:

**Physical Computational Systems Framework**

Separate the abstract computational task from the physical implementation.

Establish these layers:

1. Computational task specification.
2. Information representation.
3. Input encoding.
4. Physical computational architecture.
5. Material and structural configuration.
6. Physical excitation.
7. Physical propagation and interaction.
8. Measurement and readout.
9. Output decoding.
10. Digital reference computation.
11. Performance and reliability evaluation.
12. Experimental validation.

Create reusable models for:

- Physical computing system.
- Computational task.
- Physical operation.
- Computational network.
- Computational node.
- Physical coupling.
- Input channel.
- Output channel.
- Information encoding.
- Excitation protocol.
- Material configuration.
- Material-state configuration.
- Physical transfer relationship.
- Readout model.
- Decoder.
- Calibration profile.
- Noise model.
- Uncertainty model.
- Digital reference.
- Benchmark.
- Validation record.

Every physical configuration must be versioned and reproducible.

All physical quantities must retain units, provenance, and applicable model-fidelity metadata.

A physical computing system must reference actual material, geometry, solver, and control configurations rather than maintaining disconnected copies of their properties.

---

# 3. Information Encoding

Implement a general information-encoding architecture for physically realizable wave and material states.

Start with acoustic and mechanical/elastic-wave systems.

Support the following encoding methods where physically appropriate.

## 3.1 Amplitude encoding

Represent information through wave amplitude.

Support normalization, dynamic range, signed representation where applicable, and physical amplitude constraints.

## 3.2 Phase encoding

Represent information through relative phase.

Support phase references, phase stability, phase differences, and phase-sensitive readout.

## 3.3 Frequency encoding

Represent information through frequencies or frequency bands.

Account for finite bandwidth, resonator selectivity, spectral overlap, and frequency resolution.

## 3.4 Temporal encoding

Represent information through pulses, delays, pulse sequences, and arrival times.

Account for pulse duration, propagation delay, timing precision, and temporal overlap.

## 3.5 Spatial encoding

Represent information through excitation position, sensor position, spatial modes, or distinct physical channels.

## 3.6 Material-state encoding

Allow information to be represented by controlled physical configurations, including:

- Local material-state values.
- Constitutive-property distributions.
- Orientation fields.
- Electromechanical states.
- Programmable coupling states.
- Reconfigurable network configurations.

Do not assume every material mechanism supports arbitrary or continuous encoding.

Each implementation must declare its supported encoding range and physical resolution.

Provide explicit, testable encoding and decoding transformations.

Implement round-trip tests with defined accuracy and uncertainty.

---

# 4. Interference as Physical Computation

Implement interference-based operations as first-class physical computations.

For compatible linear wave systems:

\[
u(\mathbf r,t)=\sum_{i=1}^{N}u_i(\mathbf r,t)
\]

For harmonic representations:

\[
U(\mathbf r,\omega)=\sum_{i=1}^{N}U_i(\mathbf r,\omega)
\]

Calculate resulting fields and energy from the combined physical solution.

Do not simply add individual intensities when phase-dependent interference is present.

Support:

- Constructive interference.
- Destructive interference.
- Phase-dependent combination.
- Multi-source superposition.
- Spatially distributed interference.
- Cancellation.
- Channel combination.
- Weighted combinations where physically realizable.
- Interference controlled by programmable material states.

For suitable linear systems, support transfer relationships:

\[
\mathbf y(\omega)=
\mathbf H(\omega;\mathbf q,\mathbf c)
\mathbf x(\omega)
\]

where:

- \(\mathbf x\) is the input.
- \(\mathbf y\) is the output.
- \(\mathbf H\) is the physical transfer relationship.
- \(\mathbf q\) represents material state.
- \(\mathbf c\) represents physical configuration and control state.

The transfer relationship must come from the physical model or measurement.

Do not allow an arbitrary matrix to be presented as a physically implemented transfer operation.

For every operation, report:

- Input representation.
- Physical configuration.
- Material state.
- Control conditions.
- Predicted response.
- Simulated or measured response.
- Output error.
- Phase error.
- Amplitude error.
- Energy balance.
- Sensitivity to perturbations.

---

# 5. Field-Programmable Computational Networks

This is the defining extension beyond fixed physical computing networks.

Integrate the Field-Programmable Constitutive Material System directly into the computational architecture.

A computational network must be capable of changing its physical transfer behavior through controlled local material states.

Support configurations in which:

- Local stiffness changes.
- Effective stiffness changes through electromechanical coupling.
- Material anisotropy changes.
- Orientation-dependent response changes.
- Local damping changes.
- Electromechanical coupling changes.
- Resonant frequencies shift.
- Local wave impedance changes.
- Physical coupling paths change.
- Boundary conditions change.

Only support changes that the selected material mechanisms can physically produce.

Represent the complete mapping:

\[
\text{Control input}
\rightarrow
\text{Material state}
\rightarrow
\text{Constitutive response}
\rightarrow
\text{Physical network response}
\]

A computational network must not jump directly from voltage to a desired transfer function.

Calculate or explicitly approximate each intermediate stage.

Allow one physical network to implement multiple computational operations through different valid configurations.

Allow multiple network configurations to implement the same computational operation.

Support configuration comparison and reproducible switching between configurations.

---

# 6. Resonator Networks and Coupled Physical Operations

Implement resonator networks as reusable physical processing architectures.

Support:

- Individual resonators.
- Coupled resonator pairs.
- Linear resonator chains.
- Two-dimensional resonator arrays.
- Three-dimensional networks where existing infrastructure supports them.
- Tunable coupling.
- Variable damping.
- Field-controlled resonance.
- Multiple excitation channels.
- Multiple measurement channels.

For a mechanical network:

\[
\mathbf M\ddot{\mathbf q}
+
\mathbf C\dot{\mathbf q}
+
\mathbf K\mathbf q
=
\mathbf B\mathbf u
\]

Support appropriate frequency-domain representations:

\[
\left(
-\omega^2\mathbf M
+j\omega\mathbf C
+\mathbf K
\right)\mathbf Q
=
\mathbf B\mathbf U
\]

Reuse existing mechanical and acoustic simulation infrastructure.

Support:

- Resonance identification.
- Coupled-mode behavior.
- Transfer functions.
- Transient response.
- Frequency response.
- Cross-channel response.
- Modal participation.
- Energy transfer.
- Damping and loss.
- Sensitivity to parameter changes.

Allow field-programmable material states to modify the network where the physical model supports the relationship.

Do not confuse a mathematical network topology with actual physical coupling.

---

# 7. Physical Signal Processing Operations

Establish a reusable operation library.

Implement the following operation families where physically defensible.

## 7.1 Frequency-selective filtering

Use actual modeled or measured transfer functions.

Support:

- Passbands.
- Stopbands.
- Resonance frequency.
- Bandwidth.
- Attenuation.
- Phase response.
- Frequency-dependent group delay.

## 7.2 Multi-band separation

Use physically modeled resonators or structures to separate input frequency components.

## 7.3 Signal combination and cancellation

Use actual interference and coupling.

Allow programmable material states to change the resulting combination.

## 7.4 Correlation

Define the correlation operation mathematically.

Where a physical correlator is claimed, define its physical architecture, excitation, interaction, and measurement procedure.

Otherwise, explicitly label the operation as digital analysis of physical measurements.

## 7.5 Delay and phase transformation

Support propagation delay, phase shifts, and programmable phase relationships where the physical mechanism permits them.

## 7.6 Convolution

Support convolution as an abstract computational operation.

A physical convolution implementation must identify:

- Input encoding.
- Physical impulse response.
- Network configuration.
- Propagation mechanism.
- Output measurement.
- Decoding procedure.
- Validity range.

Do not claim a physical convolution merely because a digital routine processes a simulated output.

## 7.7 Feature extraction

Support physical measurements that produce useful features:

- Resonance amplitudes.
- Peak frequencies.
- Phase relationships.
- Channel response ratios.
- Decay constants.
- Modal participation.
- Spectral energy distributions.
- Cross-channel response.

Preserve all original physical measurements.

A feature vector must never replace its source data.

---

# 8. Nonlinear Physical Processing

Extend the architecture using existing nonlinear dynamics.

Support nonlinear physical operations only where the underlying model is established.

Investigate:

- Nonlinear resonators.
- Amplitude-dependent frequency response.
- Coupled nonlinear oscillators.
- Threshold behavior.
- Bistability.
- Hysteresis.
- Mode interactions.
- Nonlinear transfer relationships.

Evaluate:

- Operating range.
- Input-output behavior.
- Stability.
- Repeatability.
- Sensitivity.
- Noise tolerance.
- Initial-condition dependence.

Distinguish deterministic nonlinear operation from chaotic behavior.

Do not claim that nonlinear complexity automatically provides useful computational capability.

Every implemented nonlinear operation must have a defined task, physical implementation, reference result, and validation method.

---

# 9. Physical Readout and Information Recovery

Implement a reusable measurement and decoding architecture.

Represent the complete readout chain:

Physical state → sensor → measurement model → sampling or digitization → calibration → decoding → computational result.

Support:

- Amplitude measurement.
- Phase measurement.
- Frequency measurement.
- Time-domain waveforms.
- Multiple sensor channels.
- Cross-channel measurements.
- Spectral measurements.
- Resonance identification.
- Feature extraction.

Account for:

- Sensor noise.
- Measurement noise.
- Quantization.
- Bandwidth.
- Dynamic range.
- Phase-reference uncertainty.
- Timing uncertainty.
- Calibration drift.
- Channel mismatch.
- Sensor placement.
- Measurement latency.

Represent measured output separately from estimated internal physical state.

The decoder must be explicit, testable, and versioned.

Report output uncertainty.

---

# 10. Programmable Physical Computing Operations

Introduce the concept of a physical operation whose behavior can be changed by material configuration.

For each operation, define:

- Abstract task.
- Physical mechanism.
- Required material family.
- Required structure.
- Supported input encoding.
- Control variables.
- Operating range.
- Output measurement.
- Decoder.
- Digital reference.
- Fidelity.
- Limitations.

Support configuration-dependent operations.

For example, the same physical network might support:

- A low-pass filtering configuration.
- A band-pass filtering configuration.
- A multi-channel interference configuration.

These are calculated outcomes, not predefined labels.

The system must determine whether the requested operation is achievable by the available physical structure.

Provide an operation-feasibility assessment before optimization.

Do not allow the user to assign an arbitrary mathematical function to a material network and assume that the physical system can implement it.

---

# 11. Inverse Design of Physical Computation

Integrate the existing optimization and inverse-design infrastructure.

Allow the engineer to specify a computational objective and search for a physical configuration that performs it.

Optimization variables may include:

- Electrode voltage.
- Electrode activation.
- Material-state distribution.
- Local constitutive properties.
- Orientation fields.
- Resonator geometry.
- Coupling strength.
- Damping.
- Boundary conditions.
- Input and output locations.
- Physical topology.

Respect all actual material and structural constraints.

Support multiobjective optimization for:

- Output accuracy.
- Frequency bandwidth.
- Signal-to-noise ratio.
- Physical size.
- Electrical control energy.
- Switching time.
- Robustness.
- Manufacturing complexity.
- Readout complexity.
- Repeatability.

The optimizer must not directly assign desired outputs or transfer functions.

It must solve for physically realizable configurations.

Support uncertainty-aware optimization and robustness testing.

---

# 12. Dynamic and Adaptive Physical Computing

Integrate the existing adaptive systems architecture.

Allow a physical computational system to change configuration in response to measured inputs or operating conditions.

Distinguish:

**Passive adaptation:** The physical material responds naturally to an external stimulus.

**Active adaptation:** Sensors and control systems explicitly change material states or physical configurations.

**Computational adaptation:** A digital controller analyzes measurements and selects a new physical configuration.

Support:

- State estimation.
- Material-state control.
- Resonance tracking.
- Configuration selection.
- Feedback control.
- Lock detection.
- Settling-time assessment.
- Switching overhead.
- Control stability.

Represent physical configuration transitions and their transient effects.

A digital controller must not be represented as part of the physical computation unless the system is explicitly labeled hybrid.

---

# 13. Digital Reference and Physical Benchmarking

Every computational operation must have a defined digital reference.

Where possible, compare:

1. Analytical reference.
2. Conventional digital numerical reference.
3. Simulated physical-system output.
4. Experimental physical-system output.

Not every operation will have all four.

Record the available references and their provenance.

Support appropriate metrics:

- Absolute error.
- Relative error.
- RMS error.
- Normalized error.
- Phase error.
- Amplitude error.
- Correlation coefficient.
- Signal-to-noise ratio.
- Repeatability.
- Robustness.
- Sensitivity.
- Throughput.
- Latency.

For suitable operations, compare:

- Accuracy.
- Processing latency.
- Throughput.
- Energy consumption.
- Physical size.
- Hardware complexity.
- Calibration burden.
- Readout overhead.
- Reconfiguration overhead.

Energy comparisons must use equivalent system boundaries.

Include excitation, actuation, sensing, digitization, control, and supporting electronics where applicable.

Do not compare a passive physical resonator's energy consumption with the energy consumption of an entire digital computing system.

Do not claim superior speed, efficiency, or accuracy without defensible evidence.

---

# 14. Noise, Precision, and Information Capacity

Establish a quantitative reliability framework.

Investigate:

- Input signal-to-noise ratio.
- Output signal-to-noise ratio.
- Channel crosstalk.
- Dynamic range.
- Phase noise.
- Frequency drift.
- Material tolerances.
- Temperature variation.
- Coupling variation.
- Measurement repeatability.
- Calibration sensitivity.
- Material-state reproducibility.

Where justified, estimate information capacity and distinguishable output states.

Define the measurement resolution, noise assumptions, decision criteria, and error probability.

Do not substitute theoretical channel capacity for demonstrated practical information capacity.

Support Monte Carlo analysis and uncertainty propagation where existing infrastructure permits.

Report how many reliably distinguishable states the physical system can actually support under specified conditions.

---

# 15. Physical Computing Studio

Create a dedicated workspace:

**Physical Computing Studio**

It must integrate with existing RESONANT navigation and design conventions.

Provide modular panels.

### A. Computational Task Designer

Define the computational task, input, expected output, operation, and precision requirements.

### B. Physical Architecture Designer

Create or import a physical network.

Reuse existing geometry, material, resonator, metamaterial, and programmable-structure editors.

### C. Material Programming

Configure local material states, electrode layouts, control fields, and state transitions.

### D. Input Encoding

Configure excitation signals, amplitude, phase, frequency, spatial distribution, and timing.

### E. Physical Simulation

Run the appropriate existing solvers.

Show the physical process, internal state, and output response.

### F. Readout and Decoding

Configure virtual or experimental sensors and output decoding.

### G. Digital Reference

Run a conventional numerical reference.

### H. Benchmarking

Compare outputs, accuracy, latency, energy, robustness, and uncertainty.

### I. Configuration Comparison

Compare multiple physical implementations of the same task.

### J. Experimental Validation

Send suitable designs and measurement plans to the Experimental Laboratory.

### K. Provenance

Preserve every input, material configuration, model version, solver setting, calibration profile, and result.

---

# 16. Scientific Visualization

Integrate with the Universal Scientific Visualization Engine.

Provide synchronized views of:

1. Input information.
2. Input encoding.
3. Electrical control field.
4. Material-state distribution.
5. Constitutive-property distribution.
6. Physical network.
7. Wave propagation.
8. Interference and resonance.
9. Output measurements.
10. Decoded output.
11. Digital reference.
12. Error and uncertainty.

Support:

- Wave propagation through programmable materials.
- Dynamic material-state visualization.
- Amplitude and phase fields.
- Resonant modes.
- Coupling relationships.
- Signal routing.
- Transfer-function magnitude and phase.
- Configuration transitions.
- Energy distribution.
- Measurement locations.
- Error maps.

Allow an engineer to follow a computational operation from input to physical transformation to output.

All visualizations must use actual simulation or measurement data.

---

# 17. Experimental Laboratory Integration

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

---

# 18. Reference Application: Programmable Acoustic Processing Network

Implement:

**PAPN-1 — Programmable Acoustic Physical Processing Network**

This should be the first complete demonstration of programmable physical computation.

Design a parameterized acoustic network containing:

- Multiple acoustic resonators.
- Defined coupling paths.
- Electrically addressable material regions where supported.
- Configurable boundary conditions.
- Multiple input excitation channels.
- Multiple output measurement channels.
- Reconfigurable physical configurations.

Use actual existing acoustic models.

Begin with a small network that can be independently analyzed.

Implement at least three defensible computational operations:

1. Frequency-selective filtering.
2. Multi-input interference-based combination or cancellation.
3. Multi-channel frequency-response feature extraction.

At least one operation must demonstrate a genuine effect from field-programmable material behavior.

For each operation:

- Define the computational task.
- Define the physical network.
- Define input encoding.
- Define material configuration.
- Calculate the control-field response where applicable.
- Calculate the physical response.
- Measure the output.
- Decode the result.
- Calculate the digital reference.
- Compare results.
- Report error and uncertainty.

Demonstrate at least two distinct physical configurations of the same network.

Where appropriate, demonstrate that changing the material configuration changes the computational operation.

Do not hardcode expected outputs.

All results must come from actual model execution.

If the current acoustic solver cannot support a particular material coupling mechanism, use a supported reduced-order or sequential model and disclose the limitation.

---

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

---

# 20. Automation and MCP Integration

Expose the physical computing architecture through existing automation infrastructure.

Support operations to:

- Create a physical computing system.
- Define computational tasks.
- Configure input encoding.
- Build physical networks.
- Configure material states.
- Configure electrical control.
- Run physical simulations.
- Calculate transfer functions.
- Decode outputs.
- Run digital references.
- Benchmark results.
- Compare configurations.
- Perform robustness analysis.
- Export results.
- Create Laboratory experiments.

Use existing service conventions, job management, cancellation, and provenance.

Document stable schemas.

Do not expose operations that silently substitute digital calculations for physical computation.

---

# 21. Numerical Integrity and Scientific Limitations

Establish explicit verification for:

- Solver convergence.
- Time-step stability.
- Frequency resolution.
- Boundary-condition validity.
- Mesh discretization.
- Numerical dispersion.
- Energy conservation.
- Phase accuracy.
- Coupling stability.
- Transient settling.
- Sampling and aliasing.
- Material-state validity.

A numerically computed transfer function must not be presented as a measured one.

A linear model must not be presented as validating nonlinear operation.

A reduced-order model must disclose omitted physical effects.

A material-control configuration must not be presented as physically realizable if the underlying material mechanism cannot produce it.

Use consistent fidelity labels throughout the UI, API, reports, and demonstrations.

---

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

---

# 24. Implementation Strategy

Implement in independently verifiable stages.

**Stage 1 — Architecture**

Establish the physical computational system model and integration with existing material and structure systems.

**Stage 2 — Information Encoding and Readout**

Implement encoding, excitation, measurement, decoding, and digital reference interfaces.

**Stage 3 — Linear Physical Processing**

Implement interference, transfer functions, resonator networks, and filtering using existing solvers.

**Stage 4 — Programmable Material Integration**

Allow local field-responsive material configurations to change physical processing behavior.

**Stage 5 — Physical Network Designer**

Integrate geometry, materials, metamaterials, and programmable structures.

**Stage 6 — Benchmarking and Reliability**

Implement reference comparisons, error metrics, noise, uncertainty, and energy accounting.

**Stage 7 — Nonlinear Extensions**

Integrate supported nonlinear operations.

**Stage 8 — Workspace and Automation**

Complete Physical Computing Studio and its automation interfaces.

**Stage 9 — PAPN-1**

Implement and validate the reference application.

**Stage 10 — Experimental and Demo Integration**

Complete Laboratory integration, Demo T, documentation, regression, and release verification.

Prioritize a small number of real, validated physical operations over a large catalog of theoretical capabilities.

---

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

---

# Final Engineering Principle

A conventional computational system changes information by executing operations through electronic circuits and software.

A physical computational system can transform information through the dynamics of its own material and structure.

RESONANT must make these physical operations understandable and engineerable.

An engineer should be able to specify a computational task, design a material and structural network capable of performing it, calculate the required material-state configuration, excite the network, measure its response, decode the output, and compare the result against a conventional digital implementation.

The physical system must be able to change its operation by changing its own material and structural configuration.

**We are engineering materials and structures that don't just carry information. They physically transform it.**


## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement, capability, milestone, objective
  - evidence: 'Implement' [head]; 'capability' [head]; 'milestone' [head]; 'objective' [head]; 'implement' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this ticket and process in order' (sent while REQ-CHAT-20261128-004 was in progress). Queued after the second Prompt 36 (field-programmable constitutive materials, REQ-CHAT-20261128-153..162). Processed as its 10 implementation stages (section 24), each its own request; this one carries the full statement and stage 1. It extends the physical-computing architecture and the one Physical Computing Studio of the first Prompt 36 (REQ-CHAT-20261128-143..152) with field-programmable material

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this ticket and process in order' (sent while REQ-CHAT-20261128-004 was in progress). Queued after the second Prompt 36 (field-programmable constitutive materials, REQ-CHAT-20261128-153..162). Processed as its 10 implementation stages (section 24), each its own request; this one carries the full statement and stage 1. It extends the physical-computing architecture and the one Physical Computing Studio of the first Prompt 36 (REQ-CHAT-20261128-143..152) with field-programmable material states (-153..162): one architecture, no second studio; RAPN-1 grows into PAPN-1; Demo T.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000172
- Evidence: pending
