# Request: # PROMPT 40 — THE VIBRATIONAL MATTER FABRICATOR
## From Chladni Patterns to Thre

**Request ID:** REQ-CHAT-20261129-004
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-29T12:00:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 40 — THE VIBRATIONAL MATTER FABRICATOR
## From Chladni Patterns to Three-Dimensional Acoustic Assembly

### Project: RESONANT — Wave Field Engineering Studio

## Mission

Take RESONANT beyond controlling how energy propagates through matter.

Begin demonstrating how precisely controlled vibration can manipulate matter itself.

Build a flagship animated scientific demonstration called:

# THE VIBRATIONAL MATTER FABRICATOR
### Sculpting matter with engineered wave fields

The central concept is that a carefully engineered acoustic or mechanical field can create forces that organize, transport, separate, concentrate, and assemble physical material.

This milestone should demonstrate three connected phenomena:

1. **Vibrational geometry:** physical objects develop intricate patterns determined by their resonant modes.
2. **Vibrational fluid manipulation:** vibration transfers energy into fluids, producing surface waves, nonlinear motion, and droplet ejection.
3. **Acoustic matter assembly:** controlled acoustic fields manipulate particles in three dimensions to create an intended physical arrangement.

The third capability is the long-term direction.

RESONANT should begin establishing the scientific foundation for a system that can calculate how to use vibration to assemble physical structures from existing material.

This is not a science-fiction rendering exercise. Every demonstrated physical effect must be calculated from a defined physical model.

The final experience should be visually spectacular and interactive.

**I want to watch matter organize itself under the influence of sound.**

---

# 1. Architecture audit and physical capability selection

Before implementation, audit the existing RESONANT architecture.

Inspect:

- Acoustic wave solvers.
- FDTD and time-domain simulation.
- Frequency-domain acoustic models.
- Structural vibration and modal analysis.
- Three-dimensional solid mechanics.
- Fluid and multiphysics infrastructure.
- Material geometry and field models.
- Acoustic focusing and lens systems.
- Acoustic metamaterials.
- Nonlinear dynamics.
- Particle and volumetric visualization.
- Scientific Visualization Engine.
- Demo Studio and animation infrastructure.
- Energy accounting.
- Experimental Laboratory.

Identify which physical phenomena can already be calculated and which require new infrastructure.

Do not assume a solver exists because it appeared in an earlier roadmap.

Establish three distinct fidelity levels:

**Level 1 — Demonstrable existing physics**

Use existing validated solvers directly.

**Level 2 — New reduced-order physical models**

Implement mathematically defensible models with clearly identified assumptions and validation.

**Level 3 — Advanced multiphysics research**

Establish the architecture and requirements for future high-fidelity simulation where full implementation is beyond the current milestone.

Never present Level 2 or Level 3 approximations as fully resolved multiphysics results.

# 2. Demonstration A — The Geometry of Sound

## Chladni patterns and vibrational mode formation

Create a physical demonstration of how geometry determines the vibrational patterns of an object.

Use thin elastic plates with different geometries:

- Circular.
- Square.
- Triangular.
- Rectangular.
- Irregular or custom geometry.

Each plate should have configurable:
- Dimensions.
- Thickness.
- Density.
- Elastic properties.
- Material.
- Boundary conditions.
- Support locations.
- Excitation location.

Calculate the plate's natural vibration modes using the most appropriate existing structural solver.

Where supported, calculate forced vibration responses as well as eigenmodes.

## 2.1 Chladni visualization

Show a thin layer of granular material on the plate.

The plate vibrates at a selected frequency.

The grains should migrate toward regions associated with low vibrational motion, forming visible nodal patterns.

Do not simply draw the expected nodal lines.

Calculate the plate displacement field and use it to drive the particle dynamics.

At minimum, implement a scientifically identified particle-transport model that represents the tendency of grains to move away from strongly vibrating regions and accumulate near nodal regions.

Clearly distinguish a simplified time-averaged transport model from fully resolved grain impacts and friction.

Display:
- Plate displacement.
- Nodal regions.
- Antinodal regions.
- Particle positions.
- Resonant frequency.
- Mode number.
- Material properties.
- Accumulation over time.

## 2.2 Interactive geometry exploration

Allow the user to change plate geometry and observe how the patterns change.

Include:
- Frequency scanning.
- Mode selection.
- Geometry comparison.
- Boundary-condition changes.
- Material changes.
- Excitation location.

The user should be able to move from one mode to another and watch the granular pattern reorganize.

The same frequency must not be assumed to produce the same pattern on different geometries.

## 2.3 Signature visual moment

Begin with a nearly uniform distribution of grains.

Activate the plate.

As the plate vibrates, the grains gradually migrate and collect along the calculated nodal lines.

The pattern should emerge progressively rather than appear instantly.

Create a camera sequence showing:
1. The complete plate.
2. The onset of vibration.
3. Grain movement.
4. Formation of nodal patterns.
5. A close-up of the final geometry.

This should be the first visual demonstration of vibration organizing matter.

# 3. Demonstration B — The Spouting Singing Bowl

## Coupled structural vibration and fluid dynamics

Build a reference experiment inspired by the documented singing-bowl and spouting-bowl phenomena.

The experiment must represent the actual physical interaction between a resonating bowl and the water inside it.

Do not model the bowl as a generic sound source aimed at a separate water surface.

The important mechanism is that the vibrating bowl wall transfers energy directly into the fluid.

## 3.1 Bowl structural model

Create a configurable bowl geometry.

Represent:
- Bowl dimensions.
- Wall thickness.
- Material density.
- Elastic properties.
- Boundary conditions.
- Excitation location.
- Excitation frequency.
- Excitation amplitude.

Calculate its relevant structural vibration modes.

Where possible, couple the structural response to the water domain.

## 3.2 Fluid response

Model:
- Water depth.
- Free-surface displacement.
- Surface-wave propagation.
- Fluid-wall interaction.
- Surface-wave interference.
- Gravity.
- Surface tension where relevant.
- Viscous dissipation.

The preferred implementation is a coupled structural-acoustic and nonlinear free-surface fluid model.

Investigate appropriate numerical approaches, including existing fluid solvers and suitable free-surface formulations.

If the current infrastructure cannot support a complete fluid simulation, implement a validated reduced-order model of the relevant surface-wave behavior and clearly label its limitations.

Do not generate artificial jets or droplets solely for visual effect.

## 3.3 Droplet generation

The defining visual event is water leaving the bowl.

Investigate the physical conditions under which surface waves become sufficiently large and nonlinear to produce droplet ejection.

Where the selected fluid model supports it, calculate:
- Free-surface deformation.
- Wave breaking.
- Surface fracture.
- Droplet detachment.
- Droplet trajectories.
- Gravity-driven motion.
- Surface tension effects.

If the model cannot calculate droplet breakup, do not show physically invented droplets as solver results.

Instead, provide a clearly labeled deferred capability and retain the validated surface-wave demonstration.

## 3.4 Interactive bowl experiment

Allow the user to vary:
- Excitation frequency.
- Excitation amplitude.
- Water depth.
- Bowl geometry.
- Bowl material.
- Excitation location.

Display how the fluid response changes.

Identify the onset of nonlinear behavior and the conditions under which the model predicts it.

## 3.5 Signature visual moment

Show a resonating bowl in three dimensions.

The water surface begins with subtle motion.

As excitation increases, waves develop, interact, and grow.

Where the model supports the phenomenon, droplets rise from the water and fall back into the bowl.

The camera moves from a wide shot to a close-up of the moving surface.

Show the bowl wall's vibration alongside the water response so the energy-transfer mechanism is visible.

# 4. Demonstration C — The Acoustic Matter Sculptor

This is the central capability and the long-term direction of the project.

Create a physical system that uses acoustic wave fields to manipulate particles in three dimensions.

The reference system should contain:
- A bounded three-dimensional workspace.
- Acoustic sources or transducer array.
- A fluid or gas propagation medium, explicitly defined.
- Material particles.
- A target arrangement.
- A calculated acoustic field.
- Particle-motion simulation.
- Quantitative assembly metrics.

The system must calculate how the acoustic field generates forces on the particles.

## 4.1 Acoustic radiation force

Implement a suitable acoustic radiation-force model.

For small spherical particles in an appropriate standing-wave regime, investigate the Gor'kov potential formulation:

\[
U =
V_p
\left(
\frac{f_1\kappa_0}{2}
\langle p^2\rangle
-
\frac{3f_2\rho_0}{4}
\langle |\mathbf v|^2\rangle
\right)
\]

where:
- \(V_p\) is particle volume.
- \(p\) is acoustic pressure.
- \(\mathbf v\) is acoustic particle velocity.
- \(\rho_0\) is medium density.
- \(\kappa_0\) is medium compressibility.
- \(f_1\) and \(f_2\) are appropriate acoustic contrast factors.

The radiation force is:

\[
\mathbf F_{\mathrm{rad}}=-\nabla U
\]

Use this formulation only within its applicable assumptions.

For particles or conditions outside its validity, use a more appropriate model or explicitly refuse the unsupported configuration.

Do not assume all particles migrate to pressure nodes. The direction and location of stable trapping depend on particle-medium contrast and the physical regime.

## 4.2 Particle dynamics

Implement particle motion using an appropriate force balance.

Depending on the physical regime, include:
- Acoustic radiation force.
- Drag.
- Gravity.
- Buoyancy.
- Particle inertia.
- Interparticle interactions where relevant.
- Wall interactions.
- Collision handling.
- Acoustic streaming effects where supported.

For small particles in viscous fluids, an overdamped approximation may be appropriate, but its assumptions must be documented.

For larger particles or faster dynamics, include inertia.

Do not make particles teleport between target locations.

Every particle trajectory must be calculated.

## 4.3 Three-dimensional field manipulation

Build a programmable acoustic field that can create spatially controlled trapping regions.

Support:
- Standing-wave patterns.
- Multiple trapping locations.
- Spatially varying field intensity.
- Phase-controlled source configurations.
- Amplitude-controlled source configurations.
- Multiple particles.
- Reconfigurable trapping patterns.

Use the existing acoustic solver and array infrastructure wherever possible.

If a full holographic acoustic field solution is not currently supported, implement a defensible phased-source model and validate it against simpler analytical cases.

The user must be able to see the acoustic field and the particles simultaneously.

## 4.4 Assembly patterns

Create several target arrangements.

At minimum:

- A line.
- A circular ring.
- A square lattice.
- A three-dimensional grid.
- A simple user-defined three-dimensional object.

Each pattern should be represented by target particle positions and tolerances.

The system must calculate how the acoustic field can move particles toward those positions.

Do not simply draw particles at their final locations.

## 4.5 Reconfiguration

Demonstrate that the field can be changed to move particles from one arrangement to another.

For example:

1. Begin with a disordered particle distribution.
2. Generate a trapping field.
3. Move particles into a regular lattice.
4. Change the acoustic field.
5. Rearrange the lattice into a different geometry.
6. Return to a dispersed configuration where physically possible.

Show the acoustic field changing alongside the particle movement.

This should be the first real demonstration of sound being used as a spatial material-organization tool.

# 5. The fabrication question — from assembly to permanent structure

Do not claim that acoustic vibration alone creates a permanent solid object.

Establish a reusable architecture for distinguishing:

1. Particle transport.
2. Particle positioning.
3. Particle organization.
4. Particle contact and packing.
5. Binding or consolidation.
6. Final material formation.

Investigate potential consolidation mechanisms:

- Photopolymer curing.
- Thermal sintering.
- Chemical binding.
- Gelation.
- Polymerization.
- Drying and solidification.
- Other suitable material-specific processes.

These processes must be represented as separate physical stages.

A particle arrangement that exists only while the acoustic field is active must be labeled temporary.

A structure that remains after the field is removed must have a modeled stabilization mechanism.

The architecture should eventually allow RESONANT to investigate materials that can be acoustically positioned and subsequently bonded into a functional object.

## 5.1 Fabrication architecture

Create a reusable model containing:

**Feedstock**
- Particle type.
- Material.
- Size distribution.
- Density.
- Shape.
- Acoustic properties.
- Fluid or gas compatibility.

**Acoustic manipulation**
- Source configuration.
- Field distribution.
- Particle trajectories.
- Target positions.
- Assembly sequence.

**Consolidation**
- Binding mechanism.
- Required conditions.
- Energy input.
- Time.
- Resulting material properties.

**Final structure**
- Geometry.
- Material distribution.
- Porosity.
- Density.
- Structural integrity where modeled.
- Provenance.

Do not claim structural strength or functional performance without a corresponding material and mechanical model.

# 6. The next-level demonstration — assemble a three-dimensional object

Create a flagship reference study:

**VMA-1 — Vibrational Matter Assembly**

The study should use the acoustic manipulation infrastructure to assemble a recognizable three-dimensional structure from particles.

Choose an object that is visually obvious and physically manageable.

Recommended first object: a small open lattice structure.

The structure should be assembled from discrete particles in a bounded volume.

The sequence should demonstrate:

1. Initial disordered particle distribution.
2. Acoustic field generation.
3. Formation of stable trapping locations.
4. Particle movement toward the intended positions.
5. Progressive assembly of the lattice.
6. Reconfiguration of the acoustic field.
7. Final assembled geometry.
8. Removal or reduction of the acoustic field.
9. Assessment of whether the arrangement remains stable.
10. Consolidation only if a validated physical model is available.

The reference study must calculate the particle positions, trajectories, assembly order, and final geometry.

If the full lattice cannot be assembled under the available physical model, reduce the number of particles rather than fabricate a successful result.

## 6.1 Quantitative assembly metrics

Report:
- Number of particles.
- Particle size distribution.
- Target-position error.
- Assembly time.
- Particle collision count.
- Trapping stability.
- Particle loss.
- Field intensity.
- Acoustic radiation force.
- Control energy where available.
- Energy dissipation.
- Final geometric deviation.
- Stability after field removal.

Show the difference between a visually assembled pattern and a physically stable material structure.

# 7. Inverse design — calculate the sound required to make the object

Extend RESONANT's inverse-design capabilities.

The user should be able to specify a target arrangement and ask:

**What acoustic field would be required to assemble this?**

Create an optimization architecture that considers:
- Source locations.
- Source amplitudes.
- Source phases.
- Frequency.
- Field geometry.
- Particle properties.
- Target positions.
- Assembly time.
- Force limits.
- Particle interactions.
- Stability.
- Control energy.

The optimizer must use the actual acoustic and particle models.

Do not allow the optimizer to directly assign particle positions.

It must find field configurations that produce the desired trajectories through the physical force model.

Support multiobjective optimization where appropriate:
- Minimize assembly time.
- Minimize positioning error.
- Minimize energy.
- Maximize trapping stability.
- Minimize particle collisions.
- Maximize assembly reliability.

Report infeasible designs honestly.

# 8. Scientific Visualization

Integrate all three demonstrations into the existing Scientific Visualization Engine.

The Matter Fabricator presentation should support:

**Structural visualization**
- Three-dimensional plate geometry.
- Vibration modes.
- Displacement fields.
- Nodal and antinodal regions.

**Fluid visualization**
- Bowl geometry.
- Fluid volume.
- Free-surface deformation.
- Surface-wave propagation.
- Droplet trajectories where calculated.

**Acoustic visualization**
- Three-dimensional pressure field.
- Phase.
- Amplitude.
- Standing-wave patterns.
- Acoustic trapping regions.
- Radiation-force vectors.

**Particle visualization**
- Individual particles.
- Particle trajectories.
- Velocity.
- Force.
- Target positions.
- Assembly progress.
- Final structure.

**Material visualization**
- Particle material identity.
- Particle size.
- Spatial material distribution.
- Porosity.
- Consolidation state.

All visualizations must be driven by calculated physical results.

Provide cinematic, engineering, and analytical modes.

# 9. The Matter Fabricator Studio

Create a dedicated workspace that unifies the three experiments.

The user should be able to switch between:

- Chladni Plate.
- Spouting Bowl.
- Acoustic Matter Sculptor.
- Three-Dimensional Assembly.

The workspace should support:
- Geometry selection.
- Material configuration.
- Excitation configuration.
- Frequency and amplitude controls.
- Simulation playback.
- Camera control.
- Physical quantity selection.
- Cross-sections.
- Measurement probes.
- Comparison.
- Save and reload.

For the acoustic matter system, provide an object-design view where the user can define a target particle arrangement.

The workspace must reuse the existing project, simulation, and visualization infrastructure.

Do not create a separate application framework.

# 10. Flagship Demo Studio presentation

Create:

**Demo W — The Vibrational Matter Fabricator**

Use the existing Demo Studio infrastructure.

The presentation should progress through three increasingly ambitious demonstrations.

### Act I — Geometry emerges from sound

A plate begins vibrating.

Granular material gradually migrates.

A complex Chladni pattern emerges.

The camera reveals the relationship between the geometry, vibration mode, and resulting pattern.

Change the plate geometry and frequency to create another pattern.

### Act II — Water responds to vibration

A singing bowl begins resonating.

The water surface develops increasingly complex motion.

The demonstration reveals the connection between bowl vibration and fluid response.

Where the fluid model supports it, show the transition to nonlinear waves and droplet ejection.

### Act III — Sound assembles matter

Reveal the three-dimensional acoustic workspace.

Show a disordered cloud of particles.

Activate the acoustic field.

The particles begin moving toward calculated trapping positions.

The acoustic field changes.

Particles rearrange.

A three-dimensional lattice gradually emerges.

Show the final structure, its measured geometry, and its stability assessment.

The final message should be:

**We have moved from using sound to reveal the hidden geometry of vibration to using sound to manipulate and organize physical matter.**

The demonstration must use actual simulation results.

No pre-positioned particles masquerading as assembly.

No artificial water jets.

No fabricated physical metrics.

# 11. Performance and numerical integrity

This milestone combines several demanding physical models.

Preserve scientific validity.

For each model, document:
- Governing equations.
- Assumptions.
- Boundary conditions.
- Solver.
- Numerical resolution.
- Time-step.
- Coupling approach.
- Convergence.
- Model limitations.

Validate:
- Structural modal frequencies.
- Plate displacement fields.
- Chladni nodal locations.
- Bowl vibration response.
- Fluid surface behavior.
- Acoustic pressure fields.
- Acoustic radiation forces.
- Particle trajectories.
- Particle trapping.
- Energy accounting.

For the acoustic particle model, validate limiting cases and compare against analytical radiation-force results where appropriate.

For particle assembly, test whether particles actually converge toward target locations and whether the target configurations are stable under the modeled conditions.

Do not sacrifice numerical validity to achieve a more impressive animation.

Use precomputed simulation data if necessary.

A precomputed, validated simulation is acceptable.

A real-time animation with fabricated physical behavior is not.

# 12. Testing and engineering governance

Add comprehensive tests for:

- Structural modal analysis.
- Geometry-dependent vibration.
- Particle transport on vibrating plates.
- Nodal accumulation.
- Bowl structural response.
- Fluid coupling where implemented.
- Free-surface behavior.
- Acoustic field calculations.
- Radiation-force calculations.
- Particle trajectories.
- Particle trapping.
- Assembly convergence.
- Target-position error.
- Consolidation-state handling.
- Energy accounting.
- Animation playback.
- Simulation reproducibility.
- Demo restart.
- Export consistency.

Update:
- `IMPLEMENTATION_STATUS.md`
- `DEMO_CATALOG.md`
- Scientific Visualization documentation.
- Matter Fabricator documentation.
- Relevant physics and material architecture documents.
- Test coverage reports.

Create the required ADR, WORK, and VER records using the established project workflow.

Do not invent request identifiers.

Run core, GUI, CMake, CTest, relevant audits, and the full T2 completion gate.

Commit and push completed work according to project conventions.

If any stage cannot be completed, report it honestly.

# 13. Implementation sequence

**Stage 1 — Physical foundation**
- Audit existing solvers.
- Select validated models.
- Establish the reference studies.
- Document model fidelity.

**Stage 2 — Chladni patterns**
- Implement or extend structural modal analysis.
- Calculate nodal patterns.
- Implement particle transport.
- Deliver the animated plate demonstration.

**Stage 3 — Singing bowl**
- Implement the bowl structural model.
- Couple it to the fluid model.
- Implement surface-wave behavior.
- Add droplet dynamics only when supported.

**Stage 4 — Acoustic matter manipulation**
- Implement acoustic radiation force.
- Implement particle dynamics.
- Create three-dimensional trapping.
- Demonstrate multiple particle arrangements.

**Stage 5 — Three-dimensional assembly**
- Implement target geometry.
- Calculate particle trajectories.
- Demonstrate assembly and reconfiguration.
- Measure assembly accuracy and stability.

**Stage 6 — Fabrication architecture**
- Separate temporary organization from permanent consolidation.
- Establish material and process interfaces.
- Implement consolidation only where validated.

**Stage 7 — Matter Fabricator Studio and Demo W**
- Build the workspace.
- Create the cinematic demonstration.
- Verify actual simulation playback.
- Add quantitative reports and reproducibility.

**Stage 8 — Validation and completion**
- Run all required tests.
- Complete T2.
- Update documentation and evidence.
- Commit and push.

# 14. Definition of done

This milestone is complete when:

1. RESONANT can calculate and display geometry-dependent plate vibration.
2. Chladni patterns emerge from calculated plate modes and particle transport.
3. The user can change geometry and frequency to produce different patterns.
4. A singing-bowl structural vibration experiment exists.
5. Its fluid response is calculated using a documented physical model.
6. Droplet ejection is demonstrated only if supported by the model.
7. Acoustic radiation forces can be calculated in the applicable physical regime.
8. Particles can move through a three-dimensional acoustic workspace.
9. Multiple target arrangements can be assembled.
10. Particle trajectories are calculated rather than scripted.
11. The user can reconfigure the acoustic field and rearrange the particles.
12. A reference three-dimensional assembly study exists.
13. Temporary particle organization is distinguished from permanent material consolidation.
14. The Matter Fabricator Studio is functional.
15. Demo W runs through the existing Demo Studio.
16. The animation is driven by actual simulation data.
17. Quantitative measurements and physical limitations are documented.
18. Relevant tests pass.
19. The full T2 completion gate passes.
20. Documentation, ADR, WORK, and VER records are complete.
21. The application is launched and the demonstration is actually verified on screen.

---

# Final vision

This milestone is not simply about producing attractive Chladni patterns or making a singing bowl splash water.

It is about investigating a much larger possibility.

What if vibration could become a programmable tool for manipulating physical matter?

What if a machine could calculate a three-dimensional acoustic field, generate that field, and use it to position thousands of particles into a desired arrangement?

What if multiple acoustic sources could cooperate to assemble structures without touching the material?

What if those structures could then be stabilized, bonded, and tested?

That is the direction.

**RESONANT should begin evolving from a wave-field engineering studio into a scientific platform for acoustically directed material fabrication.**

Start with the physics we can validate today.

Build the architecture for what comes next.

And make the demonstration extraordinary.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Build a 
  - evidence: 'Build a ' [head]; 'create' [body]; 'milestone' [body]; 'create' [body]; 'capability' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000164
- Evidence: pending
