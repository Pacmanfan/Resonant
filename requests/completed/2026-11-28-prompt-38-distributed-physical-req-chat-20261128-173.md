# Request: # PROMPT 38 — DISTRIBUTED PHYSICAL INTELLIGENCE AND COOPERATIVE WAVE SYSTEMS

##

**Request ID:** REQ-CHAT-20261128-173
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:47:52-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 38 — DISTRIBUTED PHYSICAL INTELLIGENCE AND COOPERATIVE WAVE SYSTEMS

## Project: RESONANT — Wave Field Engineering Studio

## Mission

Implement the next major engineering capability in RESONANT:

**Distributed Physical Intelligence and Cooperative Wave Systems.**

RESONANT has developed the foundations for engineered wave propagation, architected matter, field-programmable constitutive materials, adaptive resonant systems, reconfigurable structures, and physical information processing.

The next step is to make these capabilities work together across multiple physically distinct systems.

A single programmable material or physical processing network can alter how energy propagates through itself. A distributed physical system goes further: multiple networks must coordinate their behavior, exchange information, respond to local conditions, and collectively achieve an objective that no individual subsystem could achieve as effectively on its own.

Consider a collection of spatially separated acoustic structures. Each has its own sensors, actuators, programmable material regions, resonators, and local controller. Each can alter its local response, but the overall objective requires cooperation: one node receives a signal, another redirects it, a third suppresses an unwanted frequency, and others adapt their configurations as the environment changes.

The system should be able to determine how these nodes should cooperate, what information they need, how their physical coupling affects one another, and whether their combined behavior actually achieves the intended result.

This is not merely distributed software control. It is the engineering of **cooperative physical systems whose collective behavior emerges from interacting physical networks and coordinated local decisions.**

Build this as a reusable architectural capability, not a one-off acoustic demonstration.

---

# 1. Architectural reconnaissance — understand what already exists

Before implementing anything, perform a thorough audit of the current RESONANT architecture.

Inspect and document the existing capabilities relevant to this milestone:

- Field-Programmable Constitutive Material System.
- Programmable Structures and reconfigurable geometry.
- Programmable metamaterials and wave-field engineering.
- Physical Computational Systems Framework.
- Nonlinear dynamics and adaptive resonant systems.
- Acoustic and elastic wave solvers.
- Resonator networks and coupled oscillators.
- Material-state evolution and control-field models.
- Sensors, actuators, and measurement models.
- Feedback control and state estimation.
- Energy accounting.
- Optimization and inverse design.
- Experimental Laboratory.
- Scientific Visualization Engine.
- Demo Studio and presentation infrastructure.
- Automation APIs, MCP interfaces, and workflow systems.

Identify reusable models, services, data structures, solvers, visualization components, and existing limitations.

Do not duplicate existing functionality.

Identify the smallest architectural extensions needed to support distributed physical systems.

Create an explicit dependency map showing how the new capability uses the existing architecture.

Document:
- What already works.
- What can be extended directly.
- What requires a new abstraction.
- What is currently only partially implemented.
- What cannot yet be modeled with sufficient physical fidelity.

Do not begin implementation until this audit has established a coherent design.

# 2. Establish the Distributed Physical Systems Framework

Create a reusable architecture for modeling collections of interacting physical subsystems.

The framework must represent a distributed system as a collection of independently identifiable physical nodes connected through explicitly modeled physical and informational relationships.

A node may represent:

- A programmable acoustic structure.
- An elastic-wave processing unit.
- A resonator assembly.
- A field-programmable material region.
- A programmable metamaterial.
- A physical signal-processing network.
- A sensor or measurement station.
- An actuator or energy-conversion subsystem.
- A more complex physical assembly containing several of these elements.

Each node must have a well-defined physical identity and state.

At minimum, represent:

**Physical identity**
- Unique identifier.
- Node type and physical domain.
- Geometry and spatial position.
- Material architecture.
- Physical boundary conditions.
- Connection interfaces.
- Model fidelity and solver dependencies.

**Internal physical state**
- Displacement and velocity fields where applicable.
- Pressure and particle velocity for acoustic systems.
- Stress and strain where applicable.
- Temperature.
- Material internal state.
- Resonator states.
- Electrical state.
- Stored and dissipated energy.
- Operating conditions.

**Local intelligence and control**
- Local measurements.
- Estimated state.
- Local objectives.
- Available control actions.
- Control policies.
- Actuator limits.
- Decision history.
- Communication state.
- Local operating mode.

**System-level relationships**
- Physical coupling to other nodes.
- Information exchange channels.
- Shared environmental influences.
- Dependencies and constraints.
- Cooperative objectives.
- Coordination responsibilities.

A distributed system must not be represented merely as a graph of named components. It must connect the graph to actual physical models.

## 2.1 Separate physical coupling from information exchange

This distinction is fundamental.

Create separate, explicitly typed relationships.

**Physical coupling** describes actual physical interaction:

- Acoustic propagation between nodes.
- Elastic wave transmission.
- Mechanical connections.
- Shared structures or substrates.
- Electrical connections.
- Thermal coupling.
- Electromagnetic coupling where supported.
- Near-field interactions where physically modeled.

**Information exchange** describes the transmission of measurements, estimates, commands, or coordination messages:

- Sensor measurements.
- Local state estimates.
- Target and objective information.
- Control recommendations.
- Configuration proposals.
- Synchronization messages.
- Health and fault notifications.

A physical wave traveling between two nodes is not automatically an information message. A digital message sent between controllers is not automatically physical coupling.

The architecture must make both relationships visible and independently configurable.

A system may have:
- Physical coupling without digital communication.
- Digital communication without meaningful physical coupling.
- Both.
- Neither, if nodes are independent.

Do not conflate these cases.

# 3. Physical coupling between distributed systems

Implement reusable coupling models that allow nodes to influence one another through actual modeled physical mechanisms.

Start with acoustic coupling and reuse existing acoustic propagation infrastructure wherever possible.

Support, where the underlying solvers permit:

- Direct acoustic propagation between nodes.
- Reflection and scattering.
- Transmission through intervening structures.
- Resonant coupling.
- Frequency-dependent transmission.
- Phase relationships.
- Interference.
- Attenuation and dissipation.
- Environmental propagation effects.
- Delays and travel times.
- Coupling through shared physical structures.

Extend the architecture to elastic and mechanical coupling where existing capabilities support it.

For every physical connection, define:
- Source and destination interfaces.
- Coupling mechanism.
- Geometry and propagation path.
- Frequency dependence.
- Directionality.
- Attenuation.
- Phase and delay.
- Relevant boundary conditions.
- Energy transfer.
- Model fidelity.

A coupling relationship must have a physical interpretation and, wherever possible, a quantitative model.

## 3.1 Network-level wave propagation

Create a network-level representation of physical wave propagation.

The framework should be able to answer questions such as:

- How much energy reaches each node?
- Which nodes contribute to a focal region?
- How do phase differences influence cooperative focusing?
- Which paths dominate transmission?
- Where does energy reflect or become dissipated?
- How does changing one node's material state affect other nodes?
- How do multiple nodes interfere?
- Does a configuration improve the intended field distribution or simply move energy elsewhere?

Do not assume that independent node responses can always be added without accounting for coupling.

Where a linear frequency-domain approximation is appropriate, support network relationships of the general form:

\[
\mathbf{y}(\omega)
=
\mathbf{H}_{\mathrm{network}}(\omega)
\mathbf{x}(\omega)
\]

The network transfer operator must be constructed from the physical subsystem and coupling models, not from arbitrary user-supplied gains masquerading as physical behavior.

For coupled systems, account for feedback between nodes where applicable.

Where nonlinear or transient interactions invalidate a simple transfer-matrix approach, use the appropriate time-domain or coupled-system formulation.

Explicitly report when a network-level result uses a reduced-order approximation rather than a fully coupled spatial simulation.

# 4. Distributed sensing and local state estimation

A cooperative system needs to understand its own state.

Implement a reusable local sensing and state-estimation architecture.

Support:
- Local pressure and acoustic measurements.
- Displacement and acceleration.
- Strain and stress measurements where available.
- Temperature.
- Electrical voltage and current.
- Resonant frequency estimates.
- Phase and amplitude measurements.
- Material-state estimates.
- Actuator position and status.
- Node health and operating conditions.

Sensors must have realistic measurement characteristics.

Represent:
- Sampling rate.
- Measurement bandwidth.
- Noise.
- Resolution.
- Bias.
- Calibration.
- Drift.
- Latency.
- Saturation.
- Dropout and failure.
- Uncertainty.

Separate true physical state from measured state and estimated state.

A node must not have perfect knowledge of the entire network unless that information is actually available through a modeled communication or measurement process.

Where supported, integrate existing state-estimation techniques:
- Kalman filtering.
- Extended Kalman filtering.
- Unscented Kalman filtering.
- Other suitable estimation methods.

Do not add an algorithm merely to expand a feature list. Each estimator must have a clearly defined state model, observation model, assumptions, and validation.

Allow local estimates to be compared against the actual simulated state so estimation error can be measured.

# 5. Distributed control and cooperative decision-making

Build a reusable architecture for local and network-level control.

A distributed physical system should not require every decision to originate from a central controller.

Support several coordination architectures.

**Centralized**
- A central controller observes the network and issues commands.
- Local nodes execute assigned actions.
- Centralized coordination provides a useful baseline.

**Hierarchical**
- Local controllers manage individual nodes.
- Regional controllers coordinate groups of nodes.
- A supervisory controller manages system-wide objectives.

**Decentralized**
- Each node makes decisions using local measurements and permitted messages from neighboring nodes.
- Nodes coordinate without relying on a continuously available central controller.

**Hybrid**
- Local autonomy operates continuously.
- Higher-level coordination provides objectives and constraints.
- A supervisory controller can intervene when necessary.

These must be actual execution models with different information and control dependencies, not merely different labels in a UI.

## 5.1 Local control policies

Each node should be able to operate using a defined local policy.

Examples:
- Maintain a target resonance.
- Maximize local transmission within a frequency band.
- Minimize reflection.
- Maintain a desired phase relationship.
- Reduce unwanted vibration.
- Maintain a material state within operating limits.
- Route energy toward a designated interface.
- Suppress a local unwanted response.
- Maintain a specified temperature or electrical condition.

Policies must declare:
- Required measurements.
- Required estimated state.
- Available actuators.
- Objective function.
- Constraints.
- Update rate.
- Control law.
- Communication dependencies.
- Failure behavior.

Integrate the existing adaptive-control infrastructure rather than building an unrelated control framework.

## 5.2 Cooperative objectives

Create system-level objectives that can be distributed across nodes.

Examples:
- Focus energy at a shared target.
- Improve transmission along a selected route.
- Suppress energy in a protected region.
- Maintain a specified field distribution.
- Maximize useful energy capture across multiple harvesting nodes.
- Reduce unwanted resonant coupling.
- Maintain a target frequency response.
- Reconfigure a network to accommodate a changing environment.

A cooperative objective must be measurable.

For example, an acoustic focusing objective might include:
- Target-region pressure or intensity.
- Focal-region size.
- Sidelobe levels.
- Unwanted-region exposure.
- Energy delivered to the target.
- Energy dissipated.
- Control energy consumed.

Do not treat an abstract optimization score as proof of physical performance.

# 6. Physical communication and wave-mediated coordination

This is a particularly important capability.

Explore the possibility of nodes communicating through the physical wave fields they already generate and receive.

Examples include:
- Acoustic signaling between nodes.
- Mechanical vibration as a communication channel.
- Resonant frequency signatures.
- Phase-coded signals.
- Amplitude-coded signals.
- Frequency-selective signaling.
- Modulated waveforms.
- Physical responses that encode local state.

Build a reusable communication-channel abstraction that can model:

- Signal generation.
- Encoding.
- Propagation.
- Channel attenuation.
- Interference.
- Noise.
- Delay.
- Bandwidth.
- Signal detection.
- Decoding.
- Error rate.
- Communication energy.

Distinguish physical communication from digital communication.

A digital controller message can be used as a reference channel, but it must not be represented as a physical acoustic or mechanical communication mechanism.

Where a node uses the physical environment to communicate, the simulation must account for the actual wave channel.

Do not claim that a system has developed emergent physical communication merely because two nodes exchange ordinary software messages.

## 6.1 Communication protocols

Implement a small set of reusable message types:

- Measurement.
- State estimate.
- Synchronization.
- Objective update.
- Control proposal.
- Configuration update.
- Health status.
- Fault notification.
- Acknowledgment.

Support:
- Message timestamps.
- Sequence identifiers.
- Expiration.
- Delivery failure.
- Duplicate handling.
- Latency.
- Packet loss where appropriate.
- Stale information detection.

Keep protocol design independent from the physical channel implementation.

This will allow the same distributed system to be studied using digital, acoustic, mechanical, or hybrid communication.

# 7. Synchronization, timing, and coordination stability

Distributed physical systems are sensitive to timing.

Implement a reusable synchronization model.

Represent:
- Local clocks.
- Clock offset.
- Clock drift.
- Synchronization uncertainty.
- Update intervals.
- Communication latency.
- Actuator response time.
- Sensor acquisition time.
- Physical propagation delay.

Support synchronized and asynchronous operation.

Investigate the consequences of imperfect synchronization for:
- Cooperative focusing.
- Phase-controlled interference.
- Coupled resonator operation.
- Distributed filtering.
- Adaptive control.
- Physical communication.

For phase-sensitive acoustic cooperation, calculate the effect of timing error on phase alignment.

Do not assume ideal global time unless the simulation explicitly configures it.

## 7.1 Network stability

Investigate stability at both local and network levels.

Support analysis of:
- Local controller stability.
- Coupled-system stability.
- Synchronization stability.
- Delayed feedback.
- Oscillatory coordination.
- Loss of communication.
- Control saturation.
- Unstable configuration transitions.

Where mathematical assumptions permit, use eigenvalue analysis, linearized models, or appropriate stability criteria.

For nonlinear systems, distinguish local stability results from global claims.

The application must identify cases where stability has not been established.

# 8. Cooperative field-programmable materials

Integrate the Field-Programmable Constitutive Material System into distributed operation.

Each node may contain material regions with independently controlled constitutive states.

The system should be able to coordinate these regions across multiple nodes.

Examples:
- One node changes local stiffness to alter wave transmission.
- Another adjusts anisotropy to redirect propagation.
- A third modifies damping to suppress an unwanted response.
- A fourth changes its resonant configuration to improve energy capture.

These changes must follow the actual modeled physical mechanisms.

The control chain must remain explicit:

\[
\text{Control input}
\rightarrow
\text{Material internal state}
\rightarrow
\text{Constitutive response}
\rightarrow
\text{Physical network response}
\]

Do not directly map a controller command to an arbitrary wave-field modification.

Include:
- Material switching time.
- Hysteresis.
- Energy required for state changes.
- Electrical or other control energy.
- Thermal effects.
- Material limits.
- Reversibility.
- Fatigue or degradation where modeled.
- Uncertainty in material response.

Investigate whether coordinated material-state changes can improve network-level performance compared with independently optimized nodes.

This should be one of the principal research questions of the milestone.

# 9. Fault tolerance, resilience, and graceful degradation

A distributed system should be studied under imperfect conditions.

Implement fault models for:
- Sensor failure.
- Actuator failure.
- Node shutdown.
- Communication loss.
- Delayed information.
- Stale measurements.
- Material-state failure.
- Reduced actuator authority.
- Local controller instability.
- Physical coupling degradation.

Support:
- Fault detection.
- Fault isolation.
- Node health assessment.
- Local fallback operation.
- Reconfiguration around failed nodes.
- Degraded but safe operating modes.
- Recovery and reconnection.

A network should be able to answer:

- Can the objective still be achieved if one node fails?
- Which nodes are critical?
- How much performance is lost?
- Can remaining nodes compensate?
- What additional control energy is required?
- Does the system become unstable during recovery?

Distinguish simulated fault tolerance from verified physical reliability.

Do not claim that a system is fault tolerant simply because it can remove a node from a graph.

The remaining network must be recalculated using its actual physical and control models.

# 10. Distributed optimization and emergent system behavior

Extend the existing optimization infrastructure to support distributed objectives.

Support:
- Centralized optimization as a baseline.
- Distributed optimization where mathematically appropriate.
- Hierarchical optimization.
- Local objective decomposition.
- Multiobjective tradeoffs.
- Communication-constrained optimization.
- Robust optimization.
- Uncertainty-aware optimization.
- Reconfiguration planning.

Allow comparison of:
- Independent node optimization.
- Centralized network optimization.
- Cooperative decentralized optimization.

Measure:
- Objective quality.
- Convergence.
- Computation time.
- Communication overhead.
- Control energy.
- Sensitivity to initial conditions.
- Sensitivity to uncertainty.
- Robustness to node failure.

Do not assume that a distributed optimizer will always outperform a centralized one.

Report when decentralized optimization is slower, less accurate, or unable to converge.

## 10.1 Emergent behavior

Create a carefully defined framework for investigating emergent behavior.

A system-level behavior may be considered emergent when the collective response cannot be adequately understood by considering isolated node behavior alone.

Examples:
- Cooperative focusing.
- Collective suppression of a frequency band.
- Distributed resonant response.
- Adaptive redistribution of energy.
- Self-organized phase relationships.
- Network-level reconfiguration.

Do not use the term emergence as marketing language.

For every claimed emergent effect, provide:
- The local rules.
- The physical coupling.
- The communication assumptions.
- The initial conditions.
- The observed collective result.
- A comparison against isolated-node behavior.
- A reproducible test.

# 11. Network-level energy accounting

Extend energy accounting to distributed physical systems.

The framework must distinguish:

**Physical energy**
- Energy entering the network.
- Energy transferred between nodes.
- Energy stored in nodes.
- Energy delivered to useful targets.
- Energy dissipated in materials.
- Energy lost during propagation.
- Energy reflected or radiated out of the modeled boundary.

**Control and coordination energy**
- Sensor energy where relevant.
- Actuator energy.
- Electrical material-control energy.
- Communication energy.
- Computation energy when included in the system boundary.
- Energy consumed during synchronization.
- Energy consumed during reconfiguration.

**Recovered energy**
- Recovered mechanical energy.
- Electrical energy harvested.
- Energy returned through regenerative actuation where modeled.

Prevent double-counting energy transferred between nodes.

Define clear system boundaries and reporting intervals.

A system that delivers more energy to a target but consumes substantially more control energy must not automatically be described as more efficient.

Report:
- Gross useful energy.
- Control overhead.
- Net useful energy where the accounting boundary supports it.
- Total losses.
- Stored energy changes.
- Conservation residual.
- Efficiency under an explicitly defined boundary.

# 12. Distributed physical intelligence and learning

Establish an architecture that can accommodate more sophisticated adaptive behavior without prematurely introducing unsupported artificial intelligence claims.

Support a progression of control sophistication:

1. Fixed local control rules.
2. State-dependent local control.
3. Cooperative rule-based coordination.
4. Model-based predictive control.
5. Optimization-driven adaptation.
6. Learning-based policies where suitable training and validation data exist.

Every policy must declare:
- Inputs.
- Outputs.
- State dependencies.
- Training or calibration requirements.
- Operating envelope.
- Constraints.
- Failure behavior.
- Validation status.

Where learning-based approaches are introduced, compare them against deterministic baselines.

Do not use a black-box policy when a validated physical or mathematical model is sufficient.

Do not call a network intelligent simply because it contains an AI component.

The scientific contribution is the interaction of physical systems, local state, communication, and coordinated behavior.

# 13. Distributed Physical Systems Studio

Create a dedicated workspace for constructing and investigating distributed physical systems.

The workspace should integrate naturally with existing RESONANT project and simulation workflows.

## 13.1 Network editor

Provide a visual editor that allows users to:

- Add physical nodes.
- Define node types.
- Position nodes in space.
- Connect physical interfaces.
- Define communication channels.
- Configure coupling models.
- Assign local sensors and actuators.
- Define local controllers.
- Create network-level objectives.
- Configure environmental conditions.
- Configure timing and synchronization.
- Set node operating states.

Clearly distinguish physical connections from information connections.

Provide filtering and visibility controls so complex networks remain understandable.

## 13.2 Node inspection

Selecting a node should expose:
- Geometry.
- Materials.
- Internal state.
- Constitutive configuration.
- Sensor data.
- Actuator state.
- Local controller.
- Local objective.
- Communication status.
- Physical coupling.
- Energy balance.
- Model fidelity.

Users should be able to inspect the node without losing the network-level context.

## 13.3 Network operation

Provide controls to:
- Initialize.
- Start.
- Pause.
- Step.
- Resume.
- Stop.
- Reset.
- Introduce faults.
- Change environmental conditions.
- Modify objectives.
- Reconfigure nodes.
- Compare operating strategies.

For time-dependent simulations, distinguish physical simulation time from wall-clock execution time.

## 13.4 Network analysis

Provide network-level views of:
- Physical connectivity.
- Information connectivity.
- Coupling strength.
- Signal paths.
- Propagation delay.
- Node health.
- Synchronization.
- Energy transfer.
- Objective performance.
- Fault impact.

The workspace must remain usable for both small research models and larger distributed systems.

# 14. Scientific visualization

Integrate the distributed framework with the Universal Scientific Visualization Engine.

Provide coordinated visualizations for:

**Physical network**
- Three-dimensional node arrangement.
- Physical coupling paths.
- Information channels.
- Directionality and propagation delay.
- Node operating state.

**Wave-field behavior**
- Pressure fields.
- Particle velocity.
- Phase relationships.
- Interference.
- Energy propagation.
- Focal regions.
- Reflection and scattering.

**Material state**
- Spatially varying constitutive state.
- Programmable stiffness and anisotropy.
- Material orientation where physically meaningful.
- Switching and transition history.
- Control-field distributions.

**Distributed control**
- Local control outputs.
- Objective convergence.
- State estimates.
- Communication latency.
- Synchronization error.
- Fault propagation and recovery.

**Energy accounting**
- Node-level energy balances.
- Inter-node transfer.
- Network-level Sankey diagrams.
- Control overhead.
- Useful output.
- Losses and residuals.

Provide synchronized timelines and linked inspection.

Users should be able to select a node and see its local state in the context of the full network.

Do not represent information flow as physical energy flow or vice versa.

All visualizations must be driven by actual simulation results.

# 15. Experimental Laboratory integration

Distributed physical systems must be testable against real measurements.

Extend the Experimental Laboratory so users can:

- Import measurements from multiple physical nodes.
- Associate measurements with network nodes and interfaces.
- Align timestamps.
- Estimate synchronization offsets.
- Compare local measurements with predicted states.
- Compare network-level field predictions with measured results.
- Calibrate node-specific parameters.
- Evaluate communication-channel models.
- Assess coupling-model accuracy.
- Identify discrepancies between isolated and coupled models.

Support measurement uncertainty, calibration history, provenance, and independent validation.

Where multiple physical nodes have been measured, preserve the identity and timing of each measurement source.

Do not merge asynchronous measurements into a fictional synchronized dataset without recording the alignment method and uncertainty.

Create explicit validation reports for:
- Individual node behavior.
- Physical coupling.
- Communication behavior.
- Cooperative system performance.

# 16. Reference application — Cooperative Acoustic Network CAN-1

Implement a substantial reference application:

**CAN-1 — Cooperative Acoustic Network**

The purpose is to demonstrate multiple spatially separated acoustic nodes cooperating to achieve a shared acoustic field objective.

This must be a reusable, parameterized study, not a hardcoded presentation.

## 16.1 Physical configuration

Create a network of at least four independently identifiable acoustic nodes.

Each node should contain a configurable combination of:
- Acoustic interface.
- Resonant structure.
- Field-programmable material region, where supported.
- Local sensor.
- Local actuator or controllable boundary.
- Local control policy.
- Communication interface.

Arrange the nodes in a spatial environment with an explicitly defined target region.

The environment must support meaningful acoustic propagation between nodes.

## 16.2 Required experiments

Implement at least these experiments.

**Experiment A — Independent operation**

Each node operates independently.

Measure:
- Local performance.
- Network-wide field distribution.
- Energy delivered to the target.
- Unwanted field regions.
- Total energy losses.

This establishes the baseline.

**Experiment B — Centralized coordination**

A central controller coordinates the nodes to improve the shared objective.

Compare the resulting field against independent operation.

**Experiment C — Decentralized cooperation**

Nodes coordinate using local information and permitted communication with neighboring nodes.

Measure:
- Objective performance.
- Convergence.
- Communication overhead.
- Sensitivity to latency.
- Sensitivity to information loss.

**Experiment D — Material-state cooperation**

Where the available FPCM models support it, allow nodes to change local constitutive states to alter the network's collective response.

Demonstrate the actual chain from control input to material state to physical response.

Compare against an equivalent system with fixed material states.

**Experiment E — Fault and recovery**

Disable one node or introduce a communication failure.

Measure:
- Degradation.
- Recovery behavior.
- Reconfiguration.
- Additional control effort.
- Final objective performance.

**Experiment F — Synchronization sensitivity**

Introduce clock offset, drift, and communication delay.

Measure how synchronization errors affect cooperative field behavior.

## 16.3 Quantitative results

Every experiment must report measurable outcomes.

Include:
- Target-region pressure or intensity.
- Focal-region dimensions where applicable.
- Field uniformity or concentration.
- Sidelobe levels.
- Unwanted-region exposure.
- Frequency response.
- Energy delivered to the target.
- Energy dissipated.
- Control overhead.
- Network-level conservation residual.
- Communication latency.
- Synchronization error.
- Optimization convergence.
- Fault-recovery performance.

Use actual solver outputs.

Do not hardcode desired outcomes into the reference application.

If a particular experiment cannot yet be supported by a validated physical model, mark it as deferred rather than substituting an invented result.

# 17. Demo Studio — Demo U: A Cooperative Physical Network

Create a flagship Demo Studio presentation:

**Demo U — A Cooperative Physical Network**

The presentation should demonstrate the transition from isolated physical nodes to coordinated distributed behavior.

Suggested sequence:

1. Introduce the four-node acoustic network.
2. Inspect each node's physical construction and local capabilities.
3. Run independent operation.
4. Display the resulting field.
5. Introduce centralized coordination.
6. Show the improvement or tradeoff in network-level performance.
7. Switch to decentralized coordination.
8. Show the local information available to each node.
9. Introduce communication latency.
10. Demonstrate the effect of imperfect synchronization.
11. Enable field-programmable material behavior where supported.
12. Show the actual material-state changes and their effect on propagation.
13. Disable one node.
14. Demonstrate fault detection and recovery.
15. Compare energy accounting across operating strategies.
16. Present the final network-level analysis.

The demo must use the actual CAN-1 reference application and its real simulation results.

Use the existing Demo Studio's presentation timeline, camera system, scientific visualization, annotations, and video-production infrastructure.

Do not build a separate demonstration engine.

The presentation should make the central idea clear:

**The network's collective physical behavior is more capable than the isolated behavior of its individual components.**

But only claim improvements demonstrated by the actual results.

# 18. Automation and programmatic interfaces

Expose the distributed physical systems framework through the existing automation architecture.

Provide reusable APIs and MCP tools for:

- Creating a distributed physical system.
- Adding and configuring nodes.
- Defining physical couplings.
- Defining information channels.
- Configuring sensors and actuators.
- Assigning local control policies.
- Defining cooperative objectives.
- Configuring synchronization.
- Running distributed simulations.
- Introducing faults.
- Comparing coordination strategies.
- Inspecting node states.
- Inspecting network state.
- Retrieving energy accounting.
- Retrieving validation results.
- Exporting reproducible studies.

Keep API behavior consistent with existing RESONANT services.

Do not expose UI-only operations as the only way to use the new capability.

# 19. Numerical integrity and model fidelity

This milestone introduces additional complexity because local models, physical coupling, communication, and control all interact.

Establish explicit numerical and scientific safeguards.

For every model, identify:
- Governing equations.
- Assumptions.
- Boundary conditions.
- Spatial resolution.
- Temporal resolution.
- Solver method.
- Coupling method.
- Stability constraints.
- Convergence criteria.
- Model fidelity.
- Known limitations.

For coupled transient simulations, investigate:
- Time-step compatibility.
- Coupling stability.
- Numerical energy drift.
- Synchronization of subsystem solvers.
- Propagation-delay accuracy.
- Accumulated approximation error.

For frequency-domain network models, document assumptions about linearity, stationarity, and coupling.

Provide independent checks against simpler analytical or reduced-order models where possible.

Use appropriate convergence tests and conservation checks.

A visually impressive result is not sufficient evidence of a correct distributed simulation.

# 20. Testing requirements

Add comprehensive tests across the new architecture.

## Core tests

- Node identity and lifecycle.
- Physical network construction.
- Information network construction.
- Separation of physical and informational relationships.
- Coupling-model behavior.
- Node state propagation.
- Local sensing.
- State estimation.
- Local controller operation.
- Cooperative objectives.
- Synchronization.
- Communication latency.
- Message loss and stale information.
- Fault detection.
- Recovery.
- Distributed optimization.
- Energy accounting.
- Model-fidelity reporting.

## Physics tests

- Acoustic propagation between nodes.
- Phase-sensitive interference.
- Coupled resonator behavior.
- Frequency-dependent coupling.
- Material-state-dependent propagation.
- Conservation across connected nodes.
- Isolated-node versus coupled-network comparisons.

Use analytical solutions and independently constructed reference cases wherever possible.

## Integration tests

- Four-node CAN-1 construction.
- Independent operation.
- Centralized coordination.
- Decentralized coordination.
- Material-state cooperation.
- Fault recovery.
- Synchronization sensitivity.
- Energy accounting.
- Experimental Laboratory data association.
- Automation and MCP operations.
- Demo U execution.

## GUI tests

Test:
- Network creation.
- Node editing.
- Connection creation.
- Physical versus informational connection display.
- Node inspection.
- Local and global objectives.
- Simulation controls.
- Network analysis.
- Fault injection.
- Visualization synchronization.
- Save and reload.

## Regression tests

Run all relevant existing tests.

Do not weaken or delete existing tests to make the new implementation pass.

Investigate the known flaky cancellation test `Jobs/RunningJobIsCancelledPromptly` if it affects the full test suite.

# 21. Documentation and engineering governance

Create or update:

- Distributed Physical Systems architecture documentation.
- Physical coupling model documentation.
- Information-channel documentation.
- Distributed control architecture.
- Synchronization and timing documentation.
- Fault-tolerance documentation.
- Model-fidelity documentation.
- CAN-1 reference application documentation.
- Demo U documentation.
- API and MCP documentation.
- Numerical validation report.
- Test coverage report.

Update:
- `IMPLEMENTATION_STATUS.md`
- `DEMO_CATALOG.md`
- Relevant architecture indexes.
- Feature coverage documentation.
- Relevant user documentation.

Create the required:
- ADR.
- WORK record.
- VER evidence record.

Follow the existing request, ticket, and evidence conventions.

Do not invent request identifiers. Use the project's established intake and allocation process.

# 22. Implementation strategy

Work in carefully staged increments.

**Stage 1 — Architecture and physical network foundation**
- Complete reconnaissance.
- Define node and network abstractions.
- Separate physical and informational relationships.
- Establish physical coupling interfaces.
- Implement basic network construction and persistence.

**Stage 2 — Coupled physical models**
- Implement acoustic coupling.
- Connect existing acoustic solvers.
- Establish network-level field calculation.
- Validate energy transfer and phase behavior.

**Stage 3 — Local sensing and control**
- Implement sensor and state-estimation abstractions.
- Integrate local controllers.
- Implement centralized and decentralized coordination.
- Add timing and communication models.

**Stage 4 — FPCM integration**
- Connect material-state control to distributed operation.
- Implement cooperative material-state experiments.
- Validate constitutive and wave-field consequences.

**Stage 5 — Resilience and optimization**
- Implement fault models.
- Implement recovery strategies.
- Add distributed optimization and performance comparisons.
- Add network-level energy accounting.

**Stage 6 — Workspace and visualization**
- Build the Distributed Physical Systems Studio.
- Integrate network editing and inspection.
- Implement coordinated visualizations.
- Add reproducible experiment management.

**Stage 7 — CAN-1 and Demo U**
- Complete the reference application.
- Run all required experiments.
- Produce validated quantitative reports.
- Build Demo U using existing Demo Studio infrastructure.

**Stage 8 — Validation and completion**
- Run core, GUI, integration, CMake, and CTest validation.
- Run relevant audits.
- Complete the full T2 completion gate.
- Update all records and documentation.
- Commit and push completed work according to repository conventions.

If the full milestone cannot be completed in one implementation cycle, preserve the staged architecture and report exactly what is complete, what remains, and what is deferred.

Do not claim completion based on a partial implementation.

# 23. Definition of done

This milestone is complete only when:

1. RESONANT has a reusable Distributed Physical Systems Framework.
2. Physical coupling and information exchange are modeled separately.
3. Multiple independently identifiable physical nodes can be constructed.
4. Nodes can interact through actual modeled physical mechanisms.
5. Local sensing and state estimation are represented explicitly.
6. Centralized and decentralized coordination can be compared.
7. Communication latency and synchronization errors affect results where relevant.
8. Field-programmable material states can participate in cooperative behavior where supported.
9. Faults can be introduced and their physical and operational consequences evaluated.
10. Network-level energy accounting is implemented.
11. Distributed optimization can be evaluated against appropriate baselines.
12. The Distributed Physical Systems Studio is functional.
13. The CAN-1 reference application runs reproducibly.
14. Demo U uses real CAN-1 simulation results.
15. Automation and MCP interfaces expose the major capabilities.
16. Numerical and physical validation is documented.
17. Tests pass, including the relevant T2 completion gate.
18. Documentation, ADR, WORK, and VER records are complete.
19. Implementation status and demo coverage are accurate.
20. The work is committed and pushed according to project conventions.

# 24. Scientific and architectural principles

Throughout this milestone, preserve these principles:

- Physical coupling is not the same as software communication.
- Local knowledge is not global knowledge.
- A distributed system is not automatically decentralized.
- Coordination does not guarantee improved performance.
- Physical waves must obey the modeled propagation physics.
- Material-state changes must follow real constitutive mechanisms.
- Synchronization errors and delays must have consequences.
- Energy transferred between nodes must not be counted twice.
- Fault tolerance must be demonstrated through recalculated physical behavior.
- Emergent behavior must be reproducible and quantitatively demonstrated.
- Simulation, measurement, and experimental validation must remain distinguishable.
- Model limitations must be visible to the user.

Do not introduce unnecessary external dependencies.

Do not create placeholder controls that appear functional but have no meaningful implementation.

Do not substitute a graph visualization for physical network simulation.

Do not hide reduced-order approximations behind polished presentation.

The objective is not to make RESONANT appear more sophisticated. It is to make its underlying engineering capabilities more sophisticated.

---

# Final vision

RESONANT has progressed from designing individual wave fields to engineering materials that can change their constitutive behavior, structures that can reconfigure themselves, and physical networks that can process information.

This milestone introduces a new scale of engineering.

We are now designing collections of physical systems that can sense their environments, understand their local conditions, communicate, adapt, and cooperate.

A single node may be limited. A coordinated network can exhibit capabilities that no individual node possesses.

The deeper question is no longer simply how to control a physical structure.

It is:

**How do we engineer a collection of physical systems whose interactions allow the entire network to behave as one coordinated, adaptive physical intelligence?**

Build the scientific and engineering foundation that allows RESONANT to investigate that question rigorously.


## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement, capabilities, capability, objective
  - evidence: 'Implement' [head]; 'capability' [head]; 'capabilities' [head]; 'objective' [head]; 'objective' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add and process in order' (sent while REQ-CHAT-20261128-004 was in progress). Queued after Prompt 37 (REQ-CHAT-20261128-163..172). Processed as its 8 implementation stages (section 22), each its own request; this one carries the full statement and stage 1 (the audit, the dependency map, node and network abstractions, physical coupling separate from information exchange, persistence). Builds on the acoustic solvers, Prompt 34's control and estimation, Prompt 35's programmable structures, t

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add and process in order' (sent while REQ-CHAT-20261128-004 was in progress). Queued after Prompt 37 (REQ-CHAT-20261128-163..172). Processed as its 8 implementation stages (section 22), each its own request; this one carries the full statement and stage 1 (the audit, the dependency map, node and network abstractions, physical coupling separate from information exchange, persistence). Builds on the acoustic solvers, Prompt 34's control and estimation, Prompt 35's programmable structures, the field-programmable materials (-153..162), the physical-computing framework (-143..152, -163..172), the accounting, the laboratory and Demo Studio; CAN-1 and Demo U. The flaky cancellation test it mentions was fixed by REQ-CHAT-20261128-003 (ADR-000231).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000145
- Evidence: pending
