# Request: # PROMPT 35 — PROGRAMMABLE MATTER AND RECONFIGURABLE WAVE STRUCTURES
## Physical

**Request ID:** REQ-CHAT-20261128-133
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:53:35-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 35 — PROGRAMMABLE MATTER AND RECONFIGURABLE WAVE STRUCTURES
## Physically Reconfigurable Architectures, Dynamic Geometry, Switchable Connectivity, and Adaptive Wave-Field Engineering

**Project:** RESONANT — Wave Field Engineering Studio  
**Milestone:** 35  
**Type:** Major physical architecture and multiphysics engineering capability  
**Priority:** Foundational expansion

---

# 1. Mission

Implement a general-purpose **Programmable Matter and Reconfigurable Wave Structures** engineering capability in RESONANT.

This milestone moves beyond static engineered materials and adaptive resonators.

The objective is to enable users to design physical structures whose geometry, connectivity, internal architecture, mechanical properties, and wave-propagation behavior can be deliberately changed during operation.

A conventional material has a defined geometry and set of physical properties.

An architected material uses geometry and internal structure to create engineered behavior.

An adaptive material changes its response through controlled physical or material-state changes.

A programmable structure goes further: its physical configuration can be deliberately changed to produce different functional states.

Examples include:

- Mechanical structures that change shape.
- Acoustic structures that redirect waves.
- Resonator networks that change connectivity.
- Metamaterials with switchable unit cells.
- Lattices with reconfigurable stiffness.
- Structures that alter their mechanical boundary conditions.
- Waveguides whose paths can be physically changed.
- Arrays that change their coupling topology.
- Structures that switch between different operating modes.

RESONANT must provide the tools to design, simulate, compare, optimize, and validate these systems.

The central engineering question is:

**Can we design a physical architecture whose behavior can be intentionally reprogrammed by changing its geometry, connectivity, material state, or mechanical configuration?**

This must be a genuine physical engineering capability.

A structure changing color or switching between predefined visualizations is not programmable matter.

A simulation parameter changing without a corresponding physical mechanism is not a reconfigurable structure.

Every configuration change must have an explicit physical meaning, a defined mechanism, and a calculable effect on the system.

---

# 2. Architectural reconnaissance

Before implementation, perform a thorough audit of the existing RESONANT architecture.

Inspect:

1. Architected Matter from Milestone 32.
2. Metamaterial and wave-field engineering from Milestone 31.
3. Adaptive Resonant Systems from Milestone 34.
4. Nonlinear dynamics and coupled resonator models.
5. Mechanical geometry and structural simulation.
6. Mesh generation and geometry revision systems.
7. Dynamic material-state infrastructure.
8. Functionally graded and anisotropic materials.
9. Interface and contact models.
10. Acoustic propagation and waveguide infrastructure.
11. Electromechanical and piezoelectric models.
12. Actuator and controller architecture.
13. Optimization and inverse design.
14. Experimental Laboratory.
15. Universal Scientific Visualization Engine.
16. Demo Studio and cinematic presentation.
17. Project serialization and versioning.
18. Manufacturing constraints and CAD export capabilities.

Produce an architecture map showing which capabilities can be reused.

Identify missing capabilities in:

- Dynamic geometry.
- Reconfigurable topology.
- Mechanical joints and connections.
- Switchable interfaces.
- Actuator-driven configuration changes.
- Configuration-dependent material properties.
- Dynamic mesh updates.
- Configuration-dependent wave propagation.
- Reconfiguration energy accounting.
- State transition validation.

Do not create a parallel architecture for functionality that already exists.

Verify actual implementation and test coverage rather than assuming that a feature is operational because its name appears in the codebase.

---

# 3. Core architectural concept: programmable physical configuration

Introduce a reusable data model for programmable physical structures.

A programmable structure must have a defined set of physical configurations and a mechanism for transitioning between them.

Represent the structure as a combination of:

- Physical geometry.
- Material architecture.
- Structural components.
- Connections and interfaces.
- Actuators.
- Sensors.
- Configuration states.
- Permitted transitions.
- Control rules.
- Physical constraints.

The system must distinguish between a structure's design definition and its current physical configuration.

For example, a reconfigurable acoustic lattice may have one design definition but several operational states:

- State A: straight-through propagation.
- State B: redirected propagation.
- State C: localized resonant response.
- State D: high-stiffness mechanical configuration.

These states must correspond to actual modeled physical arrangements.

## 3.1 Configuration model

Create a versioned configuration model containing:

- Configuration identifier.
- Geometry revision.
- Material revision.
- Connection topology.
- Actuator positions.
- Joint states.
- Boundary conditions.
- Active and inactive components.
- Configuration constraints.
- Expected physical behavior.
- Transition requirements.

Configuration states must be reproducible and serializable.

A user must be able to save a configuration, restore it, compare it with another configuration, and identify the physical changes responsible for differences in behavior.

## 3.2 Configuration transitions

A transition must describe how the structure moves from one physical state to another.

Record:

- Initial state.
- Target state.
- Actuation mechanism.
- Required movement.
- Transition duration.
- Actuator limits.
- Mechanical work.
- Energy consumption.
- Intermediate configurations.
- Constraints and collision checks.
- Transition completion criteria.

Do not assume that a structure can teleport between configurations.

If the transition path is not modeled, identify it as an idealized configuration change rather than a physically simulated transition.

---

# 4. Reconfigurable geometry

Implement infrastructure for geometry that can change during operation.

The first implementation should prioritize geometries and mechanisms compatible with existing RESONANT structural and mesh systems.

Support, where feasible:

- Hinged components.
- Sliding components.
- Rotating elements.
- Telescoping structures.
- Adjustable linkages.
- Foldable structures.
- Deployable lattices.
- Variable-angle members.
- Repositionable resonators.
- Reconfigurable boundaries.
- Mechanically adjustable apertures.

The geometry system must maintain:

- Component identity.
- Local and global coordinate systems.
- Geometric constraints.
- Joint relationships.
- Connection integrity.
- Collision information.
- Material assignments.
- Configuration history.

## 4.1 Geometry continuity

Configuration changes must preserve component identity and provenance.

Do not treat every new configuration as an unrelated replacement geometry.

The application should understand that a particular beam, resonator, hinge, or unit cell remains the same physical component as it moves.

## 4.2 Geometric constraints

Support appropriate constraints such as:

- Fixed joints.
- Revolute joints.
- Prismatic joints.
- Slider constraints.
- Distance constraints.
- Angular constraints.
- Linkage constraints.
- Contact constraints where supported.

A constraint must be represented mathematically and enforced by the relevant solver.

Do not merely draw connection symbols.

## 4.3 Collision and interference

Implement geometric interference checks for configuration transitions.

Detect:

- Component intersections.
- Invalid joint movement.
- Self-collision.
- Boundary violations.
- Impossible configurations.

Where continuous collision detection is unavailable, identify the limitations of discrete checks.

An invalid intermediate configuration must not be silently accepted as a valid physical transition.

---

# 5. Reconfigurable connectivity and topology

Physical structure is defined not only by geometry, but also by how components connect.

Implement a general connectivity model for reconfigurable structures.

Support:

- Fixed connections.
- Switchable connections.
- Mechanical couplings.
- Contact-dependent connections.
- Locking mechanisms.
- Releasable connections.
- Variable coupling strength where physically supported.
- Reconfigurable resonator networks.

Represent the connection network explicitly.

The system must distinguish between:

- A component that exists but is disconnected.
- A component that is mechanically connected.
- A component that is in contact but not bonded.
- A component with a compliant connection.
- A component with a rigid connection.
- A component with an actively controlled connection.

## 5.1 Switchable coupling

Allow selected connections to change between supported states.

Examples include:

- Locked and unlocked.
- Coupled and uncoupled.
- High stiffness and low stiffness.
- Contact and separation.
- Mechanically engaged and disengaged.

The physical meaning of every state must be defined.

For example, changing a coupling spring coefficient is valid only if the model identifies the mechanism responsible for that change.

Where a connection changes discontinuously, define how the solver handles the transition and any associated energy or momentum effects.

## 5.2 Topology analysis

Provide tools to inspect the connectivity graph.

Display:

- Nodes.
- Components.
- Connections.
- Active and inactive edges.
- Connected components.
- Paths through the structure.
- Changes between configurations.

Calculate topology-related metrics where meaningful.

Potential metrics include:

- Number of connected components.
- Connectivity degree.
- Path availability.
- Network redundancy.
- Effective connectivity.
- Coupling distribution.

Do not confuse graph connectivity with mechanical stiffness or wave transmission. Those require the appropriate physical analysis.

---

# 6. Reconfigurable metamaterials

Extend the metamaterial infrastructure from Milestone 31.

The objective is to support metamaterials whose effective behavior can be changed through physical reconfiguration.

Prioritize acoustic and mechanical metamaterials.

Potential architectures include:

- Switchable resonant inclusions.
- Rotating unit cells.
- Repositionable internal masses.
- Variable unit-cell geometry.
- Adjustable internal stiffness.
- Switchable mechanical coupling.
- Reconfigurable lattice orientation.
- Adjustable resonator spacing.
- Variable boundary conditions.
- Reconfigurable defect structures.

## 6.1 Unit-cell state model

A metamaterial unit cell must have a defined configuration state.

Its state should include:

- Geometry.
- Internal resonators.
- Material assignments.
- Connection topology.
- Boundary conditions.
- Actuator positions.
- Dynamic properties.

Allow multiple validated configurations of the same unit-cell design.

## 6.2 Configuration-dependent dispersion

Where the underlying periodic solver supports it, calculate dispersion relations for each configuration.

Compare:

- Band structures.
- Bandgap locations.
- Bandgap widths.
- Propagation modes.
- Group velocity.
- Direction-dependent behavior.
- Defect modes.

Show how a physical configuration change alters the calculated dispersion.

Do not infer dispersion changes from visual geometry alone.

## 6.3 Finite-structure validation

A change in unit-cell dispersion does not automatically establish how a finite device behaves.

Where feasible, validate reconfigured metamaterial designs using finite structures.

Calculate:

- Transmission.
- Reflection.
- Scattering.
- Localization.
- Wave redirection.
- Focusing.
- Energy distribution.

Explicitly report when a result is based on an infinite periodic approximation rather than a finite structure.

---

# 7. Programmable waveguides and wave-field routing

Create a reusable framework for physically reconfigurable wave propagation paths.

The initial implementation should focus on acoustic and mechanical waves.

Support structures whose physical configuration can alter the propagation path.

Examples include:

- Adjustable acoustic channels.
- Switchable waveguide branches.
- Reconfigurable resonant paths.
- Variable-aperture structures.
- Mechanically redirected waveguides.
- Switchable reflective boundaries.
- Reconfigurable acoustic cavities.
- Networks of coupled resonant channels.

The system should allow the user to define a desired propagation configuration and calculate the resulting physical response.

## 7.1 Wave routing

Support a routing graph where branches can be enabled, disabled, or physically reconfigured.

The application must calculate:

- Input and output fields.
- Transmission through each route.
- Reflection at interfaces.
- Energy distribution.
- Attenuation.
- Cross-coupling.
- Interference between paths.

Do not represent wave routing as a purely logical switch when the actual mechanism changes geometry or boundary conditions.

## 7.2 Reconfiguration comparison

Provide side-by-side comparisons of the same structure in different configurations.

Display the actual calculated field and transmission behavior.

A user should be able to see how one physical system performs multiple functions through different configurations.

---

# 8. Reconfigurable mechanical lattices and structures

Extend architected matter to support structures whose mechanical behavior changes through reconfiguration.

Potential configurations include:

- Variable lattice orientation.
- Adjustable cell angles.
- Switchable braces.
- Reconfigurable load paths.
- Variable stiffness networks.
- Deployable beams.
- Folding structures.
- Adjustable support conditions.
- Repositionable masses.
- Mechanically switchable resonators.

Calculate the configuration-dependent:

- Stiffness.
- Mass distribution.
- Natural frequencies.
- Mode shapes.
- Static deformation.
- Forced response.
- Stress and strain.
- Buckling behavior where supported.
- Mechanical energy storage.
- Damping.

## 8.1 Reconfigurable load paths

A structure may have multiple configurations that distribute loads differently.

Implement a comparison workflow showing:

- Load distribution.
- Stress concentration.
- Deformation.
- Strain energy.
- Reaction forces.
- Structural efficiency.

The user must be able to identify which configuration is best for a selected load case and why.

## 8.2 Structural validity

Reconfiguration may create new stress concentrations, weak connections, or unstable states.

Each configuration must be independently evaluated.

A configuration that is valid for wave propagation is not necessarily structurally safe.

Do not assume that a configuration validated under one loading condition remains valid under another.

---

# 9. Physical actuation and transition mechanics

Integrate the actuator architecture from Milestone 34.

A programmable structure needs a physical mechanism to change its state.

Support actuator models appropriate to the available physics.

Potential mechanisms include:

- Linear actuators.
- Rotary actuators.
- Piezoelectric actuators.
- Electromagnetic actuators where supported.
- Shape-memory material models where supported.
- Mechanical locking mechanisms.
- Controlled preload systems.
- Motor-driven mechanisms.

Each actuator must expose:

- Input.
- Output force or torque.
- Travel or rotation range.
- Speed.
- Acceleration limits.
- Power consumption.
- Efficiency.
- Mechanical constraints.
- Thermal or electrical limits where modeled.
- Failure and saturation behavior where supported.

Do not model an actuator as an instantaneous position change unless the simulation explicitly identifies that as an idealized assumption.

## 9.1 Transition energy

Calculate the work required to change configurations.

Include:

- Actuator work.
- Mechanical losses.
- Friction where modeled.
- Elastic energy changes.
- Gravitational potential changes where relevant.
- Electrical energy consumed.
- Energy recovered during transitions where the model supports regeneration.

Distinguish between energy stored in the new configuration and energy dissipated during the transition.

A structure that requires energy to reconfigure must account for that energy.

## 9.2 Transition feasibility

Determine whether the target configuration is physically reachable under actuator limits.

Check:

- Required force.
- Required torque.
- Required displacement.
- Required time.
- Collision constraints.
- Joint limits.
- Structural limits.
- Actuator saturation.

If a target configuration is unreachable, report why.

---

# 10. Reconfiguration as a dynamic process

Implement a staged capability for simulating the transition itself.

A configuration transition may involve:

- Moving components.
- Changing contact conditions.
- Engaging or disengaging connections.
- Changing boundary conditions.
- Changing internal mass positions.
- Changing stiffness or damping.
- Reconfiguring wave paths.

Where supported, simulate the transition as a time-dependent physical process.

Track the structure's state throughout the transition.

Do not assume the system instantly reaches its new steady-state response.

## 10.1 Transient effects

Investigate the physical consequences of reconfiguration:

- Transient vibration.
- Mechanical shock.
- Excitation of structural modes.
- Transient wave generation.
- Energy redistribution.
- Contact impacts.
- Resonance changes.
- Temporary loss of structural stability.

Where a complete transition simulation is unavailable, use a documented staged approximation.

## 10.2 Transition scheduling

Allow transitions to be scheduled or triggered based on:

- Time.
- Measured environmental conditions.
- Resonance estimates.
- Controller outputs.
- Energy thresholds.
- User commands.

Use the existing automation and control architecture.

The transition scheduler must respect physical constraints and controller safety limits.

---

# 11. Programmable matter and material state

Extend the architected matter system to support configuration-dependent material behavior.

Distinguish between:

- Geometric reconfiguration.
- Topological reconfiguration.
- Material-state changes.
- Changes in effective constitutive properties.

These are different physical mechanisms and must not be conflated.

Potential material mechanisms include:

- Reversible stiffness changes.
- Phase-dependent properties where modeled.
- Shape-memory behavior.
- Magnetically or electrically controlled material states where supported.
- Switchable damping.
- Controlled preload.
- Reversible contact and interface behavior.

The initial implementation should prioritize mechanisms compatible with existing structural and material models.

## 11.1 Effective material properties

Calculate configuration-dependent effective properties where the model supports them.

Potential outputs include:

- Effective stiffness.
- Effective density.
- Effective damping.
- Anisotropy.
- Directional response.
- Effective acoustic properties.
- Effective wave propagation behavior.

Where homogenization is used, document the assumptions and scale limitations.

Do not claim that changing a unit-cell geometry automatically produces a particular effective property without calculation.

---

# 12. Configuration planning and optimization

Extend optimization to handle discrete and continuous configuration choices.

A programmable structure may have:

- Continuous variables, such as beam length or actuator position.
- Discrete variables, such as locked/unlocked connections.
- Categorical variables, such as selected configuration modes.
- Time-dependent variables, such as transition schedules.

The optimization architecture must support the actual problem type.

## 12.1 Objectives

Support engineering objectives such as:

- Maximize transmission through a selected path.
- Minimize transmission through a selected path.
- Redirect a wave toward a target region.
- Maximize focal concentration.
- Shift a bandgap.
- Maximize structural stiffness.
- Minimize structural mass.
- Minimize peak stress.
- Maximize resonant response.
- Maximize useful energy capture.
- Minimize reconfiguration energy.
- Minimize transition time.
- Maximize operating flexibility.

## 12.2 Constraints

Support:

- Geometric limits.
- Joint constraints.
- Collision avoidance.
- Actuator limits.
- Structural limits.
- Material limits.
- Manufacturing constraints.
- Minimum feature sizes.
- Maximum transition energy.
- Maximum transition time.
- Configuration stability.
- Required connectivity.

## 12.3 Configuration sequence optimization

Where feasible, optimize not only the final configuration but also the sequence of configurations.

For example, a wave-routing structure may need to move through intermediate states to reach a target configuration safely.

The optimizer should consider:

- Transition cost.
- Transition time.
- Intermediate collision.
- Mechanical loading.
- Actuator limits.
- Transient response.
- Final operating performance.

Do not present a sequence as feasible unless the intermediate states have been checked.

---

# 13. Control and intelligent reconfiguration

Integrate with Milestone 34's adaptive control architecture.

Create a reusable reconfiguration controller.

The controller should be able to:

1. Observe the current system state.
2. Identify the current configuration.
3. Evaluate the operating objective.
4. Select a valid target configuration.
5. Plan a transition.
6. Check constraints.
7. Issue actuator commands.
8. Monitor the transition.
9. Confirm the resulting configuration.
10. Evaluate whether the new configuration improved performance.

Support manual, scheduled, and automated reconfiguration.

## 13.1 Supervisory control

Implement supervisory logic for selecting between operating modes.

For example, a reconfigurable acoustic structure might select a different wave path based on the measured source frequency.

The controller must account for:

- Sensor uncertainty.
- Tracking latency.
- Configuration availability.
- Transition time.
- Transition energy.
- Actuator state.
- Structural constraints.
- Performance tradeoffs.

## 13.2 Control stability

Evaluate the interaction between control and changing physical configurations.

A controller tuned for one configuration may not be stable or effective in another.

Where appropriate, support:

- Configuration-specific controllers.
- Gain scheduling.
- Supervisory controller selection.
- Transition-aware control.
- Safe fallback states.

Do not assume one controller is valid for every physical configuration.

---

# 14. Energy accounting for programmable structures

This is mandatory.

Every reconfigurable device must account for the energy associated with changing and operating its configuration.

Track, where supported:

- Incident energy.
- Useful output energy.
- Actuator energy.
- Energy consumed during transitions.
- Mechanical energy stored.
- Mechanical energy dissipated.
- Energy recovered during reconfiguration.
- Electrical conversion losses.
- Control-system consumption.
- Standby consumption.
- Residual numerical imbalance.

For an energy-harvesting application, calculate net useful energy after all modeled control and reconfiguration costs.

A programmable structure must not be considered more efficient merely because it produces a larger instantaneous output while ignoring the energy needed to reach that state.

## 14.1 Reconfiguration economics

Provide metrics including:

- Energy per transition.
- Time per transition.
- Energy cost per configuration.
- Useful output per operating interval.
- Net energy over repeated configuration cycles.
- Break-even operating duration.
- Number of cycles required to recover transition energy.

Define all measurement boundaries.

The system should help answer:

**Does the ability to reconfigure the structure provide enough performance improvement to justify the energy and complexity required to change its physical state?**

---

# 15. Manufacturing and physical realization

A programmable structure must be manufacturable or have its manufacturing limitations clearly identified.

Reuse the manufacturing infrastructure from Milestone 32.

Support descriptions of:

- Components.
- Joints.
- Bearings.
- Hinges.
- Sliding interfaces.
- Locking mechanisms.
- Actuators.
- Wiring and electrical interfaces.
- Flexible sections.
- Replaceable components.
- Assembly sequence.

## 15.1 Manufacturing constraints

Evaluate:

- Minimum feature size.
- Clearances.
- Joint accessibility.
- Assembly feasibility.
- Actuator placement.
- Material compatibility.
- Print or machining orientation where supported.
- Tolerance sensitivity.
- Wear-sensitive interfaces.

Distinguish between a geometrically valid design and a manufacturable design.

## 15.2 Tolerance and wear

Where supported, investigate the effects of:

- Manufacturing tolerance.
- Joint clearance.
- Backlash.
- Friction.
- Wear.
- Fatigue.
- Repeated configuration cycles.

Do not imply that a mechanism has a validated service life without an appropriate fatigue or wear model.

## 15.3 CAD export

Extend existing CAD export capabilities where appropriate.

A reconfigurable design should be exportable with:

- Component identities.
- Geometry.
- Assembly relationships.
- Configuration identifiers.
- Joint definitions where supported.
- Manufacturing metadata.

If a format cannot preserve dynamic behavior or assembly constraints, document the loss of information.

---

# 16. Scientific visualization

Integrate fully with the Universal Scientific Visualization Engine.

Do not create a separate rendering architecture.

The user must be able to inspect both the current physical configuration and the process of changing between configurations.

Provide:

**Geometry**
- Current configuration.
- Previous configuration.
- Target configuration.
- Intermediate geometry.
- Joint motion.
- Component displacement.
- Collision and clearance visualization.

**Connectivity**
- Active connections.
- Disabled connections.
- Coupling strength where calculated.
- Connectivity graph.
- Topology changes.

**Mechanical response**
- Deformation.
- Stress.
- Strain.
- Mode shapes.
- Natural frequencies.
- Energy distribution.

**Wave behavior**
- Acoustic pressure.
- Particle velocity.
- Acoustic intensity.
- Wave propagation.
- Transmission and reflection.
- Focusing.
- Localization.
- Dispersion and bandgaps where supported.

**Control and actuation**
- Actuator commands.
- Actuator positions.
- Transition progress.
- Sensor readings.
- Controller state.
- Configuration state.

**Energy accounting**
- Transition energy.
- Stored energy.
- Dissipation.
- Useful output.
- Net energy.

## 16.1 Configuration comparison

Provide a synchronized comparison view.

Allow the user to compare two or more configurations of the same physical design.

Display:

- Geometry differences.
- Connectivity differences.
- Material-state differences.
- Resonance changes.
- Wave-field changes.
- Structural performance.
- Energy performance.

## 16.2 Transition playback

Provide simulation-time-based playback of reconfiguration.

The visual representation must follow the actual modeled transition.

Do not interpolate geometry merely to make a transition look smooth if that interpolation does not correspond to the physical mechanism.

Clearly distinguish a visual transition preview from a physically simulated transition.

---

# 17. Dedicated Programmable Structures workspace

Create a coherent workspace for designing reconfigurable physical systems.

Suggested sections:

1. **Structure** — define the base geometry and component architecture.
2. **Materials** — assign architected and configuration-dependent materials.
3. **Connections** — define joints, links, interfaces, and switchable coupling.
4. **Configurations** — define valid physical states.
5. **Actuation** — configure physical mechanisms.
6. **Transitions** — define and validate transition paths.
7. **Wave Engineering** — configure acoustic or mechanical wave behavior.
8. **Simulation** — run structural, dynamic, and wave analyses.
9. **Control** — configure automated reconfiguration.
10. **Optimization** — optimize configuration and transition strategy.
11. **Manufacturing** — inspect manufacturability and export geometry.
12. **Validation** — compare simulated behavior with experimental measurements.

The workspace must integrate with existing geometry, materials, simulation, and optimization tools.

Avoid duplicating those tools inside a new application-specific subsystem.

The workflow should support:

1. Design a base structure.
2. Define its reconfigurable components.
3. Define valid configurations.
4. Specify physical transition mechanisms.
5. Simulate each configuration.
6. Simulate transitions where supported.
7. Compare wave and mechanical behavior.
8. Optimize the configuration strategy.
9. Validate against measurements.
10. Export a reproducible engineering design.

---

# 18. Automation and API integration

Expose programmable structure functionality through the existing service and automation architecture.

Provide appropriate API and MCP operations for:

- Creating programmable structures.
- Adding components.
- Defining joints.
- Defining connections.
- Creating configurations.
- Validating configurations.
- Planning transitions.
- Simulating transitions.
- Calculating configuration-dependent properties.
- Running wave propagation analysis.
- Comparing configurations.
- Optimizing configuration sequences.
- Exporting geometry and results.

Automation must use the same validation and constraint logic as the GUI.

It must not be possible to bypass physical constraints simply by calling an API directly.

All operations must preserve:

- Structure revision.
- Configuration identifier.
- Geometry revision.
- Material revision.
- Connection topology.
- Actuator configuration.
- Solver configuration.
- Simulation results.
- Transition history.

---

# 19. Experimental validation

Integrate with the Experimental Laboratory.

The capability should be experimentally testable using appropriate physical measurements.

Potential measurements include:

- Component position.
- Joint angle.
- Actuator displacement.
- Actuator force.
- Structural vibration.
- Acoustic pressure.
- Wave transmission.
- Resonant frequency.
- Electrical power.
- Transition time.
- Energy consumption.

Record:

- Measurement source.
- Sensor calibration.
- Units.
- Sampling rate.
- Time synchronization.
- Sensor placement.
- Environmental conditions.
- Measurement uncertainty.
- Configuration state during acquisition.

Support comparison of measured and predicted responses for each configuration.

Where a physical transition is measured, preserve its time history rather than reducing it to only initial and final configurations.

Maintain strict separation between:

- Calibration measurements.
- Independent validation measurements.
- Synthetic examples.
- Simulated data.
- Actual experimental data.

Do not describe a structure as experimentally validated without appropriate measurements.

---

# 20. Flagship engineering application

Create a complete reference application:

**PWS-1 — Programmable Acoustic Wave Structure**

The reference design should demonstrate a physical structure that can change its acoustic response through mechanical reconfiguration.

The design should use supported existing acoustic, mechanical, metamaterial, and control capabilities.

A suitable reference architecture is a reconfigurable lattice or waveguide containing movable resonant elements and switchable connections.

The structure should have at least three meaningfully different configurations.

For example:

**Configuration A — Direct transmission**

A relatively unobstructed propagation path.

**Configuration B — Resonant attenuation**

A configuration that introduces resonant interaction and reduces transmission over a defined frequency range.

**Configuration C — Redirected propagation**

A physically reconfigured geometry that changes the propagation path.

These are engineering objectives, not predetermined results.

The application must calculate the actual behavior of each configuration.

For every state, report:

- Geometry.
- Connectivity.
- Material assignments.
- Boundary conditions.
- Resonance characteristics.
- Wave transmission.
- Reflection.
- Energy distribution.
- Structural response.
- Configuration limitations.
- Model fidelity.

## 20.1 Reconfiguration study

Run a reproducible study comparing the three configurations.

Where supported, include the transition between them.

Calculate:

- Transition duration.
- Actuator work.
- Energy consumption.
- Transient structural response.
- Wave-field changes.
- Final operating performance.

The study must establish whether the structure can physically reach the intended configurations under the modeled constraints.

---

# 21. Flagship demonstration

Create a Demo Studio demonstration:

**Demo Q — Matter That Reconfigures**

The demonstration should communicate the difference between a static material, an adaptive resonator, and a physically reconfigurable structure.

Suggested sequence:

**Scene 1 — Static structure**

Introduce a conventional fixed acoustic structure and its wave response.

**Scene 2 — Architected matter**

Show how internal geometry changes its physical response.

**Scene 3 — Adaptive resonator**

Introduce a resonator whose dynamic properties can be controlled.

**Scene 4 — Programmable structure**

Reveal the reconfigurable components, joints, and connection topology.

**Scene 5 — Configuration A**

Calculate and display the first wave-propagation state.

**Scene 6 — Physical transition**

Show the modeled actuators and mechanical transition.

Display the actual transition energy and time.

**Scene 7 — Configuration B**

Calculate the new wave response.

**Scene 8 — Configuration C**

Show a different physical configuration and its resulting wave behavior.

**Scene 9 — Configuration comparison**

Compare transmission, reflection, resonance, structural response, and energy consumption.

**Scene 10 — Engineering conclusion**

Demonstrate how one physical structure can perform different functions through deliberate reconfiguration.

The demonstration must use actual outputs from the application.

Do not hardcode numerical performance claims or generate fictional field behavior.

Use the existing Demo Studio timeline, camera system, visualization sequencing, and video export.

Clearly identify simulated results and model limitations.

---

# 22. Testing and scientific verification

This milestone must have rigorous engineering verification.

## 22.1 Geometry and configuration

Test:

- Configuration creation.
- Configuration serialization.
- Configuration restoration.
- Component identity preservation.
- Geometry validity.
- Joint constraints.
- Configuration comparison.
- Invalid configuration rejection.

## 22.2 Connectivity and topology

Test:

- Connection creation.
- Connection removal.
- Switchable connection states.
- Connectivity graph correctness.
- Connected-component analysis.
- Topology changes.
- Mechanical interpretation of connection states.

## 22.3 Reconfiguration mechanics

Test:

- Joint movement.
- Actuator travel.
- Actuator limits.
- Transition feasibility.
- Collision detection.
- Transition timing.
- Transition energy.
- Invalid intermediate states.

## 22.4 Structural physics

Test:

- Static response in multiple configurations.
- Modal response.
- Forced response.
- Configuration-dependent stiffness.
- Configuration-dependent mass.
- Stress and strain.
- Boundary-condition changes.

## 22.5 Wave physics

Test:

- Transmission changes.
- Reflection changes.
- Frequency-response changes.
- Configuration-dependent resonance.
- Waveguide routing where implemented.
- Metamaterial dispersion where supported.
- Energy conservation.

Use analytical or independently established reference cases wherever feasible.

## 22.6 Control and actuation

Test:

- Configuration selection.
- Transition planning.
- Actuator command generation.
- Constraint enforcement.
- Sensor feedback.
- Transition completion.
- Failed transition handling.
- Safe fallback behavior.

## 22.7 Energy accounting

Test:

- Actuator energy.
- Mechanical work.
- Dissipation.
- Stored energy changes.
- Recovered energy where supported.
- Net useful energy.
- Conservation residual.

## 22.8 GUI and automation

Test:

- Structure creation.
- Configuration editing.
- Joint editing.
- Transition execution.
- Wave analysis.
- Configuration comparison.
- Project persistence.
- Automation and MCP workflows.
- Export.
- Demo Q execution from a clean state.

Tests must verify actual physical and numerical behavior, not simply successful method execution.

---

# 23. Fidelity, limitations, and scientific honesty

Every capability must identify its actual physical and numerical fidelity.

Use explicit classifications such as:

- Geometric configuration only.
- Kinematic transition.
- Dynamic mechanical transition.
- Quasi-static reconfiguration.
- Fully simulated transition.
- Static wave analysis.
- Configuration-dependent wave analysis.
- Time-dependent wave analysis.
- Homogenized material model.
- Explicit unit-cell model.
- Finite-structure model.
- Experimentally calibrated.
- Independently validated.

A kinematic model must not be presented as a dynamic mechanical simulation.

A static wave solution for two configurations must not be presented as a time-dependent wave simulation during reconfiguration.

A graph-level connection change must not be presented as a fully modeled physical contact transition.

A visualized actuator must not be represented as physically modeled unless its forces, motion, and energy are included.

If a capability is not supported, clearly state that limitation.

**A smaller physically correct programmable structure is preferable to an impressive but fictional simulation of programmable matter.**

---

# 24. Architecture and implementation requirements

The capability must be reusable across future applications.

Create or extend appropriate domain models and services for:

- Programmable structures.
- Reconfigurable components.
- Geometric constraints.
- Joints.
- Switchable connections.
- Configuration states.
- Configuration transitions.
- Actuator models.
- Transition planning.
- Configuration-dependent physical properties.
- Reconfiguration energy accounting.
- Configuration comparison.

Keep domain models independent of the GUI and visualization implementation.

Reuse existing:

- Geometry infrastructure.
- Material architecture.
- Mechanical solvers.
- Acoustic solvers.
- Control systems.
- Optimization.
- Laboratory.
- Visualization.

Support versioned project serialization.

Preserve component identity and revision history.

Do not silently change the interpretation of existing projects when introducing configuration-aware data models.

Provide explicit migration and compatibility handling where necessary.

Avoid rebuilding the geometry or simulation architecture to accommodate this milestone.

---

# 25. Documentation and governance

Create or update:

- Programmable structure architecture.
- Configuration data model documentation.
- Joint and connection model documentation.
- Reconfiguration mechanics.
- Actuator model documentation.
- Transition energy accounting.
- Reconfigurable metamaterial documentation.
- Programmable waveguide documentation.
- Manufacturing and assembly documentation.
- Fidelity and limitation documentation.
- PWS-1 reference study.
- Demo Q documentation.
- `DEMO_CATALOG.md`.
- Feature coverage reports.
- `IMPLEMENTATION_STATUS.md`.

Create the appropriate ADR, WORK item, and VER evidence record using established project conventions.

Update the project roadmap with capabilities that are explicitly deferred.

Do not mark placeholders or planned extensions as completed features.

---

# 26. Implementation sequence

Implement this milestone in controlled stages.

**Stage 1 — Architecture and configuration model**

- Audit existing systems.
- Define programmable structure architecture.
- Implement versioned configuration states.
- Preserve component identity.

**Stage 2 — Geometry and connectivity**

- Implement supported joints.
- Implement switchable connections.
- Add geometric constraints.
- Add configuration validation.
- Add collision checks.

**Stage 3 — Actuation and transition mechanics**

- Integrate actuator models.
- Implement transition planning.
- Calculate actuator work.
- Add transition feasibility checks.

**Stage 4 — Reconfigurable mechanical structures**

- Integrate configuration-dependent structural models.
- Add static and modal analysis.
- Add forced response.
- Verify configuration-dependent behavior.

**Stage 5 — Reconfigurable wave structures**

- Integrate acoustic and mechanical wave models.
- Implement configuration-dependent propagation.
- Add waveguide routing where supported.
- Extend metamaterial configuration analysis.

**Stage 6 — Control and optimization**

- Integrate Milestone 34 control infrastructure.
- Implement configuration selection.
- Add transition-aware control.
- Optimize configuration and transition strategies.

**Stage 7 — Energy accounting**

- Account for transition energy.
- Calculate operating energy.
- Calculate net useful energy.
- Verify conservation.

**Stage 8 — Workspace and visualization**

- Implement the Programmable Structures workspace.
- Add configuration comparison.
- Add transition playback.
- Integrate scientific visualization.

**Stage 9 — Reference study and demonstration**

- Implement PWS-1.
- Create Demo Q.
- Generate engineering reports and reproducibility manifests.

**Stage 10 — Verification and completion**

- Complete automated tests.
- Run all relevant audits.
- Resolve regressions.
- Complete documentation and evidence.
- Pass the full T2 completion gate.

If full dynamic reconfiguration is beyond the current solver architecture, deliver a validated kinematic or quasi-static foundation first, clearly labeled, and preserve the architecture for subsequent dynamic implementation.

Do not simulate physical effects that are not actually modeled.

---

# 27. Completion criteria

This milestone is complete only when:

1. A reusable programmable structure data model exists.
2. Physical configuration states can be created and saved.
3. Component identity survives configuration changes.
4. Supported joints and connections are modeled.
5. Configuration validity is checked.
6. Switchable connectivity is operational.
7. Supported actuators can change physical configurations.
8. Transition feasibility is evaluated.
9. Transition energy is calculated where modeled.
10. Multiple configurations can be simulated independently.
11. Configuration-dependent structural response is available.
12. Configuration-dependent wave response is available.
13. Reconfigurable metamaterial behavior is calculated where supported.
14. A configuration comparison workflow exists.
15. Reconfiguration can be controlled through the existing control architecture.
16. Optimization can evaluate configuration choices.
17. Energy accounting includes reconfiguration costs.
18. Manufacturing constraints are integrated.
19. Project persistence preserves configuration and transition history.
20. The visualization engine displays actual configuration and simulation data.
21. PWS-1 is reproducible.
22. Demo Q executes from a clean state.
23. Core, GUI, CMake build, CTest, and relevant audits pass.
24. The formal T2 completion gate passes.
25. ADR, WORK, VER, and documentation are complete.
26. The work is committed and pushed according to project conventions.

Do not declare completion while mandatory criteria remain unfulfilled.

Report partial implementations and deferred capabilities honestly.

---

# 28. Final engineering objective

This milestone represents a fundamental expansion of the RESONANT concept.

We are no longer limited to designing a physical structure with a particular geometry and studying how it behaves.

We are designing structures that can change their physical configuration to produce different behaviors.

A single structure may be able to:

- Redirect a wave.
- Suppress a frequency range.
- Change its resonant modes.
- Alter its stiffness.
- Change its load paths.
- Reconfigure its connectivity.
- Modify its effective material properties.
- Adapt its function to changing conditions.

But each change must have a physical mechanism, a valid transition, an energy cost, and a measurable consequence.

The ambition is to make physical architecture itself programmable.

Not through software alone, but through engineered matter whose geometry, topology, and dynamic properties can be deliberately changed.

**RESONANT should become an environment where we can design not only what a physical structure is, but what it can become, how it gets there, and what it can do in each state.**


## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: create, enable, milestone, objective
  - evidence: 'Milestone' [body]; 'capability' [body]; 'Implement' [body]; 'capability' [body]; 'milestone' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this ticket and process in order' (sent while REQ-CHAT-20261128-002 was in progress). Queued after Prompt 34 (REQ-CHAT-20261128-123..132). Processed as the prompt's 10 implementation stages (section 26), each its own request; this one carries the full statement and stage 1 (reconnaissance, the programmable-structure architecture, versioned configuration states, component identity). Builds on Prompt 31's metamaterials (-074..093), Prompt 32's architected matter (-094..113), Prompt 34's

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this ticket and process in order' (sent while REQ-CHAT-20261128-002 was in progress). Queued after Prompt 34 (REQ-CHAT-20261128-123..132). Processed as the prompt's 10 implementation stages (section 26), each its own request; this one carries the full statement and stage 1 (reconnaissance, the programmable-structure architecture, versioned configuration states, component identity). Builds on Prompt 31's metamaterials (-074..093), Prompt 32's architected matter (-094..113), Prompt 34's actuators and control (-123..132) and the laboratory; Demo Q. A validated kinematic or quasi-static foundation first, labelled, if full dynamic reconfiguration is beyond the solvers.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000094
- Evidence: pending
