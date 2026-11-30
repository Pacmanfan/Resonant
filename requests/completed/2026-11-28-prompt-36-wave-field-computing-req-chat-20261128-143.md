# Request: # PROMPT 36 — WAVE-FIELD COMPUTING AND PHYSICAL INFORMATION PROCESSING

## Proje

**Request ID:** REQ-CHAT-20261128-143
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:31:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 36 — WAVE-FIELD COMPUTING AND PHYSICAL INFORMATION PROCESSING

## Project: RESONANT — Wave Field Engineering Studio

## Mission

Implement the next major scientific and engineering capability in RESONANT:

**Wave-Field Computing and Physical Information Processing**

This milestone introduces the ability to design, simulate, analyze, optimize, and experimentally validate physical systems that perform information-processing operations through wave propagation, interference, resonance, coupled oscillators, and engineered physical structures.

The central concept is that physical dynamics can perform useful computational work.

A wave does not merely carry information through a structure. Under appropriate conditions, the structure itself transforms that information.

Interference can implement weighted combinations. Resonant networks can implement frequency-selective operations. Propagation through engineered structures can perform spatial transformations. Coupled oscillators can implement dynamic relationships. Reconfigurable structures can change the physical computational network.

RESONANT must make these capabilities engineerable.

This is not a request to build a generic software computer simulator with a wave-themed interface. It is not permission to label every simulation a physical computer.

The system must distinguish:

1. Actual physical computation performed by a physical system.
2. Numerically simulated physical computation.
3. Reduced-order or analytical approximations of physical computation.
4. Conventional digital computation that predicts or emulates a physical computation.
5. Hybrid systems in which physical dynamics perform part of an operation and digital electronics perform the remainder.

These distinctions must be explicit throughout the architecture, UI, reports, benchmarks, and demonstrations.

The first implementation should focus on acoustic and mechanical wave-based information processing, reusing RESONANT's existing acoustic, mechanical, metamaterial, architected-matter, programmable-structure, nonlinear-dynamics, and experimental-laboratory capabilities.

Do not attempt to implement every possible physical computing domain simultaneously.

The objective is a scientifically credible, extensible foundation for physical information processing.

---

# 1. Architectural Reconnaissance

Before implementing anything, audit the existing codebase.

Inspect and document the available capabilities from:

- Wave propagation and field solvers.
- Acoustic and mechanical simulation.
- Frequency-domain and time-domain analysis.
- Complex-valued fields and phase representation.
- Interference and superposition.
- Resonators and coupled oscillators.
- Metamaterials and periodic structures.
- Programmable and reconfigurable physical structures.
- Geometry-driven energy transformation.
- Material architecture and anisotropic properties.
- Nonlinear dynamics and adaptive control.
- Universal Scientific Visualization Engine.
- Experimental Laboratory.
- Optimization and inverse design.
- Automation APIs and MCP interfaces.
- Demo Studio and video production.
- Existing data models, units, provenance, and uncertainty handling.

Identify which existing services can be reused directly.

Do not create parallel implementations of existing physics engines.

Do not create a new visualization framework.

Do not introduce a second material, geometry, or experimental data model.

Identify missing capabilities and distinguish:
- Existing and reusable.
- Existing but requiring extension.
- Missing and genuinely requiring implementation.
- Not currently supportable without a new solver or external dependency.

Create an explicit capability and dependency map.

---

# 2. Foundational Architecture: Physical Information Processing

Introduce a reusable physical information-processing architecture.

The architecture must separate the abstract computational task from its physical implementation.

Establish the following conceptual layers:

1. Information representation.
2. Computational operation specification.
3. Physical network architecture.
4. Physical model and simulation.
5. Excitation and input encoding.
6. Wave propagation and interaction.
7. Physical readout and output decoding.
8. Calibration and error characterization.
9. Digital reference computation.
10. Comparative evaluation and validation.

A computational task must not depend on a specific physical device implementation.

A physical network must be able to implement multiple supported operations, and an operation must be implementable by multiple physical network configurations where the physics permits.

Create reusable abstractions for:

- Physical computing device.
- Physical computational network.
- Computational node.
- Physical coupling.
- Input channel.
- Output channel.
- Information encoding.
- Physical state.
- Excitation protocol.
- Measurement and readout.
- Computational operation.
- Operation sequence.
- Configuration and topology.
- Calibration profile.
- Noise model.
- Uncertainty model.
- Digital reference.
- Benchmark definition.
- Experimental validation record.

Each object must carry units, provenance, configuration identity, and relevant fidelity metadata.

Physical configurations must be versioned and reproducible.

---

# 3. Information Encoding in Physical Systems

Implement a general encoding architecture that maps information into physically realizable wave or system states.

Start with acoustic and mechanical implementations.

Support appropriate combinations of:

### Amplitude encoding

Represent information through wave amplitude.

Define normalization, dynamic range, sign representation where applicable, and limits imposed by the physical system.

### Phase encoding

Represent information through relative phase.

Support phase references, phase differences, phase stability, and phase-sensitive readout.

### Frequency encoding

Represent information through frequency or frequency bands.

Account for finite bandwidth, resonator selectivity, spectral overlap, and frequency resolution.

### Time-domain encoding

Represent information through pulses, temporal sequences, delays, or arrival times.

Account for pulse duration, propagation delay, temporal resolution, and overlap.

### Spatial encoding

Represent information through excitation location, sensor location, spatial mode, or channel position.

### Multi-channel encoding

Allow combinations of channels and encoding methods where physically meaningful.

Do not assume that every encoding is available in every physical implementation.

Each physical device must declare its supported encodings and limitations.

Implement encoding and decoding transformations as explicit, testable components.

Provide round-trip tests demonstrating that encoded information can be recovered within defined tolerances.

---

# 4. Wave Interference as a Computational Operation

Implement interference-based information processing as a first-class physical operation.

For compatible linear wave systems, support complex-valued superposition:

\[
u(\mathbf r,t)=\sum_{i=1}^{N}u_i(\mathbf r,t)
\]

For harmonic representations:

\[
U(\mathbf r,\omega)=\sum_{i=1}^{N}U_i(\mathbf r,\omega)
\]

The resulting physical intensity or energy must be calculated from the actual combined field, not by simply adding individual intensities.

Implement:

- Constructive interference.
- Destructive interference.
- Phase-dependent signal combination.
- Multi-source superposition.
- Spatial interference networks.
- Interference-based channel combination.
- Cancellation and suppression operations.
- Weighted combinations where the physical system supports them.

Support complex-valued transfer relationships:

\[
\mathbf y(\omega)=\mathbf H(\omega)\mathbf x(\omega)
\]

where this representation is valid for the modeled system.

Clearly distinguish a numerically applied matrix from a matrix realized by physical propagation through an actual network.

For each operation, report:

- Input representation.
- Physical configuration.
- Expected analytical or digital reference result.
- Simulated or measured physical result.
- Output error.
- Phase error.
- Amplitude error.
- Energy balance.
- Sensitivity to perturbations.

The architecture must be reusable for future wave-based computational operations.

---

# 5. Resonator Networks as Physical Processing Systems

Implement networks of coupled resonators as reusable physical computational structures.

Support:

- Individual resonators.
- Coupled resonator pairs.
- Linear resonator chains.
- Resonator arrays.
- Networked resonator topologies.
- Tunable coupling.
- Adjustable damping.
- Frequency-selective response.
- Multiple excitation and readout locations.

Use physically defensible models.

For a simplified coupled mechanical system:

\[
\mathbf M\ddot{\mathbf q}
+\mathbf C\dot{\mathbf q}
+\mathbf K\mathbf q
=\mathbf B\mathbf u
\]

Support frequency-domain analysis where applicable:

\[
\left(
-\omega^2\mathbf M+
j\omega\mathbf C+
\mathbf K
\right)\mathbf Q
=\mathbf B\mathbf U
\]

The implementation must reuse existing mechanical and acoustic solvers wherever possible.

Provide:

- Network topology visualization.
- Resonant modes.
- Coupling strength.
- Transfer functions.
- Frequency response.
- Transient response.
- Cross-channel response.
- Mode participation.
- Sensitivity to parameter variation.

Allow a physical network to be evaluated as a signal-processing system.

Examples include:

- Frequency-selective filtering.
- Band separation.
- Signal combination.
- Signal suppression.
- Resonant amplification.
- Channel coupling.
- Frequency-domain feature extraction.

Do not call resonant amplification an increase in available energy.

Report source energy, stored energy, dissipated energy, and output energy consistently.

---

# 6. Physical Filtering and Signal Transformation

Establish a reusable architecture for physical signal-processing operations.

Implement the following initial operation families where existing physics supports them:

### Frequency-selective filtering

Use actual modeled or measured physical transfer functions.

Support passband, stopband, bandwidth, resonance frequency, attenuation, and phase response.

### Multi-band separation

Use resonator networks or other physically supported structures to separate frequency components.

### Signal combination

Combine multiple inputs through actual modeled interference and coupling.

### Correlation

Implement correlation as a defined signal-processing operation.

Where a physical correlator is claimed, implement a physical configuration and measurement procedure that produces the correlation result.

Otherwise, label the result as digital analysis of physical measurements.

### Delay and phase transformation

Support propagation delay, phase shift, and their effects on output signals.

### Convolution

Support convolution as a computational operation.

Do not claim that a physical structure performs convolution merely because a digital routine applies a convolution to its simulated output.

If a physical convolution implementation is attempted, define the input encoding, physical impulse response, output measurement, and valid operating conditions.

### Feature extraction

Allow physical networks to produce measurable features such as:

- Resonance amplitudes.
- Peak frequencies.
- Phase relationships.
- Channel response ratios.
- Decay constants.
- Modal participation.
- Spectral energy distributions.

Keep the underlying physical measurements available.

The system must never replace measured data with an opaque feature vector.

---

# 7. Programmable Computational Topologies

Integrate the programmable matter and reconfigurable wave-structure architecture established in Milestone 35.

A physical computational network may be reconfigured by changing:

- Physical connectivity.
- Coupling strength.
- Resonator placement.
- Boundary conditions.
- Geometry.
- Material configuration.
- Excitation location.
- Readout location.
- Tunable physical parameters.

Represent a computational topology as an explicit physical graph.

Nodes and edges must refer to actual physical components and relationships.

Distinguish:

- Abstract graph connectivity.
- Mechanical connectivity.
- Acoustic transmission paths.
- Actual coupling coefficients.
- Effective transfer relationships.

A graph edge must not imply a physically meaningful wave path unless the physical model establishes one.

Support configuration-dependent transfer functions and response characteristics.

Allow multiple configurations of the same physical structure to implement different supported operations.

Where transitions between configurations are simulated, reuse the existing reconfiguration and transition mechanics.

Include transition cost, actuator work, settling time, and measurement overhead where applicable.

---

# 8. Nonlinear Physical Computing

Extend the architecture to support nonlinear physical information processing using Milestone 34's nonlinear dynamics foundation.

Do not assume that nonlinear behavior automatically provides useful computation.

Investigate and implement appropriate operations using:

- Nonlinear resonators.
- Amplitude-dependent frequency response.
- Coupled nonlinear oscillators.
- Nonlinear transfer characteristics.
- Threshold behavior.
- Bistable systems.
- Hysteresis.
- Mode interactions.

For supported models, evaluate:

- Operating range.
- Input-output relationships.
- Stability.
- Repeatability.
- Sensitivity.
- Hysteresis.
- Noise tolerance.
- Initial-condition dependence.

Clearly distinguish a deterministic nonlinear response from a chaotic response.

Where chaos is present, report the limits of reproducibility and prediction.

Do not claim computational advantages based solely on nonlinear complexity.

---

# 9. Readout, Measurement, and Calibration

Physical computation is not useful unless its output can be measured.

Build a reusable measurement and decoding architecture.

Support:

- Amplitude measurements.
- Phase measurements.
- Frequency measurements.
- Time-domain waveform measurements.
- Multiple sensor channels.
- Cross-channel measurements.
- Spectral measurements.
- Resonance identification.
- Output feature extraction.

Represent the complete readout chain:

Physical state → sensor → measurement model → digitization or numerical sampling → calibration → decoding → computational output.

Account for:

- Sensor noise.
- Measurement noise.
- Quantization.
- Bandwidth.
- Dynamic range.
- Phase reference uncertainty.
- Timing uncertainty.
- Calibration drift.
- Sensor placement.
- Channel mismatch.
- Measurement latency.

Provide calibration workflows that can be reused by the Experimental Laboratory.

A decoding algorithm must be explicit and independently testable.

Report uncertainty in the decoded output.

Do not treat a sensor measurement as the exact physical state.

---

# 10. Physical Computation Versus Digital Reference

This is one of the most important requirements of the milestone.

Every computational operation must have a defined reference implementation.

Where practical, compare:

1. Analytical reference.
2. Conventional digital numerical reference.
3. Simulated physical-system output.
4. Experimental physical-system output.

Not every operation will have all four.

Record which references are available and why.

Define metrics appropriate to the operation:

- Absolute error.
- Relative error.
- RMS error.
- Normalized error.
- Phase error.
- Amplitude error.
- Correlation coefficient.
- Signal-to-noise ratio.
- Repeatability.
- Robustness to parameter variation.
- Sensitivity to input perturbations.

For suitable operations, compare:

- Accuracy.
- Latency.
- Throughput.
- Energy consumption.
- Physical size.
- Hardware complexity.
- Calibration burden.
- Readout overhead.
- Reconfiguration overhead.

Energy comparisons must include the complete system boundary.

For example, a physical filtering network must account for excitation, actuation where applicable, sensing, digitization, control, and supporting electronics.

Do not compare the energy consumed by a physical resonator alone against the energy consumed by a complete digital processing system.

Do not claim that physical computing is faster, more efficient, or more accurate without measurements or defensible calculations.

Provide a benchmark report with explicit operating conditions and confidence or uncertainty information.

---

# 11. Noise, Precision, and Information Capacity

Establish a quantitative framework for information-processing reliability.

Investigate:

- Input signal-to-noise ratio.
- Output signal-to-noise ratio.
- Channel crosstalk.
- Dynamic range.
- Phase noise.
- Frequency drift.
- Component tolerance.
- Thermal variation.
- Coupling variation.
- Measurement repeatability.
- Calibration sensitivity.

Where justified, estimate information capacity or distinguishable output states.

Do not use theoretical channel capacity as a substitute for measured practical capacity.

For any reported number of distinguishable states, define the measurement resolution, noise model, decision criteria, and error probability.

Support Monte Carlo uncertainty propagation where the existing infrastructure allows it.

Allow robustness analysis across manufacturing tolerances and environmental conditions.

---

# 12. Physical Information Processing Workspace

Create a dedicated workspace named:

**Physical Computing Studio**

It must integrate with existing RESONANT navigation and design conventions.

The workspace should provide:

### A. Operation Designer

Create and configure computational tasks.

Select operation type, inputs, expected outputs, precision requirements, and reference implementation.

### B. Physical Network Designer

Construct or import a physical computational network.

Reuse existing geometry, resonator, material, and programmable-structure editors where possible.

### C. Encoding and Excitation

Configure input channels, encoding schemes, excitation signals, phase references, and timing.

### D. Simulation and Analysis

Run physical simulations using existing solvers.

Display input and output signals, physical fields, transfer functions, and relevant internal state.

### E. Measurement and Decoding

Configure virtual or experimental sensors, calibration, and output decoding.

### F. Digital Reference

Run a conventional reference calculation for comparison.

### G. Benchmarking

Compare physical and digital results.

Show accuracy, latency, energy, robustness, and uncertainty with clear system boundaries.

### H. Configuration Comparison

Compare different physical networks or configurations performing the same task.

### I. Experiment Integration

Send suitable designs and measurement plans to the Experimental Laboratory.

### J. Provenance

Preserve all input data, configurations, model versions, solver settings, calibration profiles, and benchmark results.

Do not create a monolithic UI.

Use modular panels and reusable components.

---

# 13. Integration with Universal Scientific Visualization

Use Milestone 28's Universal Scientific Visualization Engine.

Physical computation requires visualization of both the information and the physical process.

Support:

- Input and output waveform comparisons.
- Amplitude and phase fields.
- Interference patterns.
- Resonator motion.
- Coupled-mode behavior.
- Frequency response.
- Transfer-function magnitude and phase.
- Spatial energy distributions.
- Wave propagation through computational networks.
- Network topology and coupling.
- Signal routing.
- Measurement locations.
- Configuration transitions.
- Error and uncertainty maps.
- Noise and crosstalk visualization.

Provide synchronized views showing:

1. The input information.
2. The physical wave field.
3. The physical network state.
4. The measured output.
5. The decoded result.
6. The digital reference.
7. The error between results.

Allow a user to follow an operation from input to physical transformation to measured output.

Visualizations must be driven by actual solver or measurement data.

Never generate decorative wave patterns and present them as computed physical behavior.

---

# 14. Automation, API, and MCP Integration

Expose the new architecture through the existing automation infrastructure.

Support operations to:

- Create a physical computing design.
- Define computational tasks.
- Configure input encoding.
- Build or modify a physical network.
- Configure excitation and readout.
- Run simulations.
- Calculate transfer functions.
- Decode outputs.
- Run digital references.
- Benchmark results.
- Compare configurations.
- Perform robustness studies.
- Export results.
- Create Laboratory experiments.

Use existing service conventions.

Expose stable, documented schemas.

Long-running operations must use existing job management and cancellation behavior.

Ensure all automation operations are reproducible and report errors explicitly.

Do not expose an API that silently substitutes digital computation for physical simulation.

---

# 15. Reference Application: A Reconfigurable Acoustic Processing Network

Implement a complete reference study:

**RAPN-1 — Reconfigurable Acoustic Physical Processing Network**

This should be the first end-to-end demonstration of the new capability.

Design a parameterized acoustic network consisting of:

- Multiple acoustic resonators.
- Defined coupling paths.
- Configurable boundary conditions.
- Input excitation channels.
- Output measurement channels.
- Optional reconfigurable connections.
- Optional tunable resonant elements.

The network must be based on actual supported acoustic models.

Begin with a small network whose behavior can be understood and independently verified.

Implement at least three operations, selected according to what the existing solvers can defensibly support:

1. Frequency-selective filtering.
2. Multi-input interference-based combination or cancellation.
3. Multi-channel frequency-response feature extraction.

For each operation:

- Define the computational task.
- Define the physical network.
- Define input encoding.
- Define excitation.
- Calculate the physical response.
- Measure the output.
- Decode the result.
- Calculate the digital reference.
- Compare results.
- Report error and uncertainty.

Demonstrate at least two distinct physical network configurations.

Where appropriate, demonstrate that changing the physical configuration changes the computational operation.

The reference study must be reproducible from a clean project state.

Do not hardcode the expected outputs.

All reported outputs must come from actual model execution.

---

# 16. Demo Studio Integration

Create:

**Demo R — Computing With Waves**

This should be a flagship scientific demonstration of physical information processing.

The presentation should show:

1. The computational problem.
2. The physical network.
3. The input information.
4. Wave excitation.
5. Propagation and interference.
6. Resonant interaction.
7. Physical transformation.
8. Output measurement.
9. Decoding.
10. Digital reference comparison.
11. Accuracy and uncertainty.
12. Physical interpretation.

Use the Demo Studio architecture and Milestone 29's cinematic presentation capabilities.

Use Milestone 28 visualization techniques where appropriate.

Provide camera choreography that makes the physical network understandable.

Show the wave field and computational result in synchronized views.

Include at least one configuration change demonstrating a different physical response.

The demonstration must distinguish simulation from experimental measurement.

Do not imply that RAPN-1 is a manufactured physical computer unless actual hardware has been constructed and measured.

The demo must run unattended and produce a complete artifact manifest.

---

# 17. Experimental Validation

Extend the Experimental Laboratory to support physical computing experiments.

A suitable experimental workflow should include:

- Physical network identification.
- Excitation signal definition.
- Sensor configuration.
- Calibration.
- Measurement acquisition.
- Transfer-function estimation.
- Input/output comparison.
- Repeatability assessment.
- Uncertainty estimation.
- Model calibration.
- Independent validation.

Support imported measurement data where acquisition hardware is unavailable.

Preserve original measurement files.

Calibration must not silently modify source data.

Independent validation must use measurements not consumed during model fitting.

Provide explicit labels for:

- Synthetic data.
- Simulated data.
- Imported experimental data.
- Live experimental data.
- Calibrated model results.
- Independently validated results.

Do not make the availability of hardware a prerequisite for completing the software architecture.

---

# 18. Numerical Integrity and Scientific Limitations

Physical computing can be especially sensitive to numerical errors.

Establish explicit checks for:

- Solver convergence.
- Time-step stability.
- Frequency resolution.
- Boundary-condition validity.
- Mesh or spatial discretization.
- Numerical dispersion.
- Energy conservation.
- Phase accuracy.
- Coupling stability.
- Transient settling.
- Sampling and aliasing.

A numerically computed transfer function must not be presented as a measured transfer function.

A linear model must not be presented as validating nonlinear behavior.

A reduced-order model must disclose omitted physical effects.

Where a solver cannot support a proposed operation, report the limitation and do not fabricate a result.

Use fidelity labels consistently across the UI, reports, API, and Demo Studio.

---

# 19. Testing Requirements

Add comprehensive tests covering:

### Architecture
- Physical computing model creation.
- Configuration serialization.
- Provenance.
- Reproducibility.
- Version compatibility.

### Encoding
- Amplitude encoding and decoding.
- Phase encoding and decoding.
- Frequency encoding and decoding.
- Time-domain encoding and decoding.
- Invalid encoding rejection.
- Noise tolerance.

### Physical operations
- Interference.
- Complex superposition.
- Resonant filtering.
- Coupled resonator response.
- Multi-channel response.
- Configuration-dependent response.

### Numerical integrity
- Analytical reference comparisons.
- Solver convergence.
- Energy accounting.
- Phase accuracy.
- Frequency resolution.
- Stability.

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
- Existing demos.
- Existing acoustic and mechanical simulations.
- Existing programmable structures.
- Existing material and energy-accounting workflows.
- Existing automation functionality.

Add focused GUI tests for the new workspace and important end-to-end workflows.

Do not make tests depend on unavailable laboratory hardware.

---

# 20. Documentation and Scientific Governance

Create or update:

- Physical Computing architecture documentation.
- Information encoding documentation.
- Physical network modeling documentation.
- Operation and reference-model documentation.
- Measurement and decoding documentation.
- Benchmark methodology.
- RAPN-1 reference study.
- Demo R documentation.
- API and MCP documentation.
- Fidelity and limitations documentation.
- Validation procedures.
- `IMPLEMENTATION_STATUS.md`.
- `DEMO_CATALOG.md`.
- Relevant architecture and coverage reports.

Record the architectural decisions using the established ADR process.

Create the appropriate WORK and VER records.

Update feature coverage to reflect the actual implemented capabilities.

Do not mark unsupported operations complete.

---

# 21. Implementation Strategy

Implement in staged, independently verifiable increments.

**Stage 1 — Architecture**

Audit existing systems and establish the physical information-processing data model.

**Stage 2 — Encoding and Readout**

Implement reusable encoding, excitation, measurement, decoding, and reference interfaces.

**Stage 3 — Linear Physical Processing**

Implement interference, transfer functions, resonator networks, and frequency-selective operations using existing solvers.

**Stage 4 — Physical Network Designer**

Integrate existing geometry, material, and programmable-structure capabilities.

**Stage 5 — Benchmarking and Reliability**

Implement digital reference comparisons, error metrics, noise, uncertainty, and system-boundary accounting.

**Stage 6 — Nonlinear Extensions**

Integrate supported nonlinear operations without destabilizing the linear foundation.

**Stage 7 — Workspace and Automation**

Complete Physical Computing Studio and automation interfaces.

**Stage 8 — RAPN-1**

Implement and validate the reference application.

**Stage 9 — Experimental Laboratory Integration**

Complete experimental workflows and imported measurement validation.

**Stage 10 — Demo R and Release Verification**

Complete the flagship demonstration, documentation, regression, and release-readiness checks.

Prioritize a small number of real, validated operations over a large catalog of theoretical capabilities.

---

# 22. Completion Criteria

This milestone is complete only when:

- A reusable physical information-processing architecture exists.
- Information encoding and decoding are explicit and testable.
- Physical wave operations reuse existing simulation infrastructure.
- Resonator networks can be designed and evaluated as processing systems.
- At least three defensible operations are demonstrated in RAPN-1.
- At least two physical configurations can be compared.
- Digital reference calculations are available.
- Physical and digital results can be quantitatively compared.
- Measurement noise and uncertainty are represented.
- Energy and performance comparisons use explicit system boundaries.
- The Physical Computing Studio is functional.
- Experimental Laboratory integration is functional.
- Automation and MCP interfaces are documented and tested.
- Demo R runs unattended and produces its artifact manifest.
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
- Demo execution.
- Packaging or distribution checks required by the current project process.

Resolve failures or document genuine external blockers with evidence.

Commit and push the completed work according to established repository conventions.

Do not declare completion based on compilation alone.

---

# Final Engineering Principle

RESONANT should ultimately allow engineers to design physical structures that do more than transmit or transform energy.

They should be able to design structures that transform information through their own physical behavior.

A resonator can select. Interference can combine. Coupling can distribute. Propagation can transform. Measurement can recover. Reconfiguration can change the operation.

The goal is not to claim that every physical system is a computer.

The goal is to discover, model, engineer, and validate the computational operations that physical systems can genuinely perform.

**We are moving from engineering wave fields to engineering what wave fields can calculate.**


## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement, ability to, build a , capabilities
  - evidence: 'Implement' [head]; 'capability' [head]; 'milestone' [head]; 'introduces' [head]; 'ability to' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this and perform in order' (sent while REQ-CHAT-20261128-004 was in progress). Queued after Prompt 35 (REQ-CHAT-20261128-133..142). Processed as the prompt's 10 implementation stages (section 21), each its own request; this one carries the full statement and stage 1 (reconnaissance, the capability and dependency map, the physical information-processing data model). Builds on the acoustic and mechanical solvers, Prompt 31's metamaterials, Prompt 34's nonlinear dynamics, Prompt 35's pro

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this and perform in order' (sent while REQ-CHAT-20261128-004 was in progress). Queued after Prompt 35 (REQ-CHAT-20261128-133..142). Processed as the prompt's 10 implementation stages (section 21), each its own request; this one carries the full statement and stage 1 (reconnaissance, the capability and dependency map, the physical information-processing data model). Builds on the acoustic and mechanical solvers, Prompt 31's metamaterials, Prompt 34's nonlinear dynamics, Prompt 35's programmable structures, the laboratory and Demo Studio; Demo R. Physical, simulated, reduced-order, digital and hybrid computation are always distinguished.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000096
- Evidence: pending
