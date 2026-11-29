# Request: # PROMPT 39 — THE LIVING WAVE ENGINE
## A Flagship Animated Scientific Demonstra

**Request ID:** REQ-CHAT-20261128-182
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T15:00:28-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 39 — THE LIVING WAVE ENGINE
## A Flagship Animated Scientific Demonstration for RESONANT — Wave Field Engineering Studio

## Mission

Build the most visually impressive, scientifically defensible animated demonstration RESONANT can currently produce.

The immediate objective is simple:

**When this work is finished, I want to launch RESONANT, start the demonstration, and watch an extraordinary animated physical simulation unfold on my screen.**

This is not a request for another static plot, a collection of screenshots, or a cinematic sequence with fabricated physics.

Build a genuine animated scientific experience using RESONANT's existing simulation engines, visualization infrastructure, and Demo Studio.

The demonstration should communicate something profound:

**Energy is not merely traveling through a material. The geometry and physical properties of that material determine how the energy moves—and changing those properties changes the behavior of the wave field.**

The working title is:

# THE LIVING WAVE ENGINE
### Sculpting the movement of energy through matter

The demonstration should show a wave entering an engineered material, propagating through its internal structure, interacting with spatially varying physical properties, and emerging as a dramatically transformed wave field.

The material should be visually understandable as an engineered object, while the wave field should be visible as a dynamic, evolving physical phenomenon.

The result should feel like watching an advanced scientific instrument operate.

---

# 1. First: audit what is actually available

Before implementation, inspect the current repository and identify the strongest existing capabilities that can support this demonstration.

Inspect:

- Acoustic wave solvers.
- Elastic wave solvers.
- FDTD and time-domain simulation infrastructure.
- Frequency-domain solvers.
- Wave propagation and interference.
- Acoustic focusing and lens models.
- Metamaterial and periodic structure models.
- Graded material fields.
- Anisotropic material properties.
- Three-dimensional layered solids.
- Field-programmable constitutive material capabilities, if implemented.
- Material-state evolution, if implemented.
- Scientific Visualization Engine.
- GPU rendering infrastructure.
- Demo Studio.
- Existing animation and video-production infrastructure.
- Existing camera controls and cinematic camera paths.

Produce a brief capability audit before choosing the final physical scenario.

**Do not assume that a capability described in a roadmap prompt has already been implemented.**

Select the most impressive scenario that can be supported by the actual current implementation.

Preferred physical scenario:

A time-dependent wave propagating through a three-dimensional engineered material whose internal geometry and spatially varying material properties transform the propagation.

If a validated elastic-wave implementation supports this, use it.

If acoustic propagation offers greater numerical fidelity and a more complete animated result, use acoustic physics.

If neither supports a fully transient three-dimensional simulation, use the strongest validated existing model and make the fidelity limitation explicit.

Do not invent missing physics to satisfy the visual concept.

# 2. The flagship physical experiment

Create a parameterized reference experiment called:

**LWE-1 — Living Wave Engine**

The experiment should contain:

1. A defined wave source.
2. A physically modeled propagation region.
3. An engineered material structure.
4. Spatially varying material properties where supported.
5. Interfaces and boundaries.
6. A target region.
7. A receiver or observation region.
8. A time-dependent simulation.
9. A quantitative analysis of the resulting field.

The physical object should be designed to produce a visibly interesting transformation of the incoming wave.

Potential designs include:

- A graded acoustic or elastic lens.
- A structured material with spatially varying stiffness or density.
- A layered wave-guiding structure.
- A periodic structure with resonant inclusions.
- A curved or graded propagation region.
- A structure with spatially varying anisotropy, if supported by the selected solver.

Choose one coherent design rather than trying to demonstrate every capability at once.

The design should produce a meaningful transformation such as:

- Wavefront bending.
- Focusing.
- Interference.
- Reflection and transmission.
- Standing-wave formation.
- Energy concentration.
- Frequency-selective propagation.
- Wave redirection.

The demonstration must calculate its own physical outcome.

Do not hardcode a desired focal point or draw an artificial wavefront that merely looks like it is focusing.

# 3. The animation: make the physics come alive

This is the most important part of the assignment.

Implement a genuinely animated simulation presentation.

The wave field should evolve over time, with the viewer able to watch the propagation process.

At minimum, show:

**Wave generation**
- A source begins emitting a wave.
- The wavefront develops and propagates.
- The source frequency and amplitude are displayed.
- The emitted field is calculated by the actual physical model.

**Material interaction**
- The wave reaches the engineered material.
- Its propagation changes as dictated by the material properties and geometry.
- Reflection, transmission, refraction, scattering, and interference appear where physically supported.
- The viewer can see how the material changes the wave field.

**Wave transformation**
- The wave exits or propagates through the structure.
- The transformed field develops.
- Any focusing, redirection, attenuation, or concentration is calculated.
- The resulting field is displayed in a way that makes the physical transformation obvious.

**Final state**
- The animation reaches a meaningful observation point.
- Quantitative metrics appear.
- The user can pause and inspect the field.
- The simulation can be restarted.

Do not simply animate a traveling sine wave over a static material image.

The field must evolve from simulation data.

## 3.1 Animation fidelity

Use actual time-dependent solver snapshots whenever available.

If the solver produces snapshots at discrete time intervals, use physically valid temporal interpolation only where appropriate.

Do not interpolate between unrelated frequency-domain solutions and present the result as a transient physical simulation.

If the underlying solver is frequency-domain only, create a defensible time-harmonic visualization with correct phase evolution, clearly labeled as a reconstructed harmonic field rather than a transient simulation.

Distinguish:
- Physical simulation time.
- Animation playback time.
- Wall-clock execution time.

Allow playback speed to change without altering the underlying physical results.

The animation must remain scientifically meaningful at different playback speeds.

# 4. Make the material itself visible

The viewer should understand that the material is an engineered physical object, not a decorative background.

Create a visually compelling three-dimensional representation of the material.

Show:
- Outer geometry.
- Internal layers or regions.
- Material boundaries.
- Graded properties.
- Structural inclusions or periodic features, where applicable.
- Coordinate axes.
- Source and observation locations.

Use the actual geometry and material data from the reference model.

If the material contains spatially varying stiffness, density, anisotropy, or other supported fields, make those variations visually apparent.

Provide an option to display the material without the wave field so the viewer can inspect the structure itself.

Provide another option to make the material partially transparent so the wave field can be seen inside it.

The viewer should be able to understand both the structure and its physical response simultaneously.

# 5. Visualization: deliver a genuinely impressive result

Use the Universal Scientific Visualization Engine wherever implemented.

The visual presentation should prioritize clarity, depth, and physical meaning.

Implement the strongest applicable techniques:

- Three-dimensional volumetric field rendering.
- Animated wavefront surfaces.
- Amplitude-based brightness.
- Phase-based color mapping.
- Transparent material geometry.
- Isosurfaces.
- Cross-sectional slices.
- Field probes.
- Particle or energy-flow representations only where physically justified.
- Dynamic focal-region highlighting.
- Time-dependent field contours.

For acoustic fields, provide a clear distinction between pressure amplitude, instantaneous pressure, and intensity.

For elastic fields, distinguish displacement, velocity, strain, stress, and energy density.

Never label one physical quantity as another merely because it looks more attractive.

## 5.1 Visual presentation modes

Provide at least three coordinated visual modes.

**Mode A — Cinematic**

A visually striking three-dimensional presentation.

- Dark, uncluttered environment.
- Carefully chosen scientific color mapping.
- Transparent engineered material.
- Clearly visible propagating wave field.
- Smooth camera movement.
- Controlled lighting and depth.
- Minimal but readable annotations.

This is the default presentation mode.

**Mode B — Engineering**

Emphasize physical interpretation.

- Geometry and material boundaries.
- Axes and dimensions.
- Quantitative field scales.
- Source and receiver.
- Measurement locations.
- Material properties.
- Boundary conditions.

**Mode C — Analytical**

Emphasize scientific inspection.

- Cross-sectional field views.
- Time-series plots.
- Field probes.
- Frequency response.
- Quantitative comparisons.
- Conservation and residual information.

All three modes must use the same underlying simulation results.

Changing presentation mode must not change the physics.

# 6. Cinematic camera choreography

Use the existing Demo Studio camera infrastructure.

Create a deliberate camera sequence.

Suggested sequence:

1. **Establishing shot:** reveal the entire engineered material in three dimensions.
2. **Source approach:** move toward the wave source.
3. **Wave generation:** hold a clear view as the wave begins propagating.
4. **Material approach:** follow the wave toward the engineered structure.
5. **Material penetration:** move to a transparent or cutaway view.
6. **Internal propagation:** track the wave as it interacts with the internal structure.
7. **Transformation:** reveal the changing wavefront geometry.
8. **Focusing or redirection:** move toward the resulting focal or target region.
9. **Wide view:** show the complete transformed field.
10. **Scientific inspection:** transition to analytical views and quantitative results.

Camera movement must be smooth, intentional, and synchronized with simulation time.

Avoid constant camera motion. Give important physical events time to be understood.

Provide a user-accessible option to disable camera choreography and control the view manually.

# 7. On-screen information

The demonstration should not overwhelm the viewer with numbers.

Present a compact scientific instrument panel with:

- Simulation time.
- Playback speed.
- Source frequency.
- Source amplitude.
- Material configuration.
- Current field quantity.
- Peak field value.
- Target-region measurement.
- Energy balance or conservation residual where available.
- Solver status.

As the wave reaches important stages, show short annotations.

Examples:

- "Wave generation"
- "Interaction with graded material"
- "Wavefront transformation"
- "Interference region"
- "Energy concentration"
- "Final field measurement"

Annotations must correspond to actual simulation events or measured conditions.

Do not show fabricated progress percentages or unsupported physical metrics.

# 8. Interactive controls

Although the default experience should be cinematic, the viewer must be able to take control.

Provide:

- Play.
- Pause.
- Restart.
- Step forward.
- Step backward where snapshots permit.
- Playback speed.
- Camera mode.
- Visualization mode.
- Cross-section toggle.
- Material transparency.
- Field quantity selector.
- Probe placement.
- Measurement display.

Where computationally reasonable, allow the user to modify:

- Source frequency.
- Source amplitude.
- Material configuration.
- Selected material field parameters.
- Target location.

Changing a physical parameter must invalidate or update the affected simulation results.

Never allow the user to change a parameter while continuing to display stale results as if they represented the new configuration.

If recalculation is required, display the simulation status and retain the last valid result separately until the new result is ready.

# 9. The dramatic reveal: compare two materials

The demonstration should include a particularly compelling comparison.

Create two configurations using the same source, environment, and comparable simulation conditions:

**Configuration A — Reference material**

A conventional or uniform material configuration.

**Configuration B — Engineered material**

The graded or structured material used in LWE-1.

Run both configurations using equivalent physical assumptions and numerical conditions.

Provide synchronized playback and a side-by-side comparison.

Show how the wave field changes between the two cases.

Measure:
- Peak target-region field.
- Target-region average field.
- Spatial concentration.
- Focal-region dimensions where applicable.
- Sidelobe levels.
- Reflected energy.
- Transmitted energy.
- Dissipated energy.
- Conservation residual.

Do not assume the engineered material wins.

If it produces a different result rather than a better result, report that honestly.

The comparison should make the effect of engineered material properties immediately understandable.

# 10. Performance and rendering architecture

This demonstration must be responsive and practical to run.

Audit the existing rendering and simulation architecture before making performance changes.

Requirements:

- Reuse existing GPU rendering infrastructure.
- Avoid unnecessary CPU-to-GPU transfers.
- Avoid unnecessary copying of volumetric fields.
- Support progressive rendering where appropriate.
- Use level of detail for complex geometry.
- Separate simulation execution from presentation.
- Do not block the UI thread with long simulation calculations.
- Preserve the ability to pause and inspect the simulation.
- Provide graceful fallback behavior when advanced GPU rendering is unavailable.

Do not compromise physical solver accuracy simply to improve frame rate.

The renderer may reduce visual resolution independently of simulation resolution, provided the distinction is clear.

Report:
- Solver time.
- Rendering time.
- Playback frame rate.
- Simulation resolution.
- Visualization resolution.
- Memory consumption where practical.

If the complete transient simulation is too expensive to run interactively, precompute the scientifically valid simulation and animate its stored snapshots.

That is acceptable.

A precomputed real simulation is far better than a real-time fake.

# 11. Demo Studio integration

Create:

**Demo V — The Living Wave Engine**

Integrate it into the existing Demo Studio.

Do not create a second demonstration or presentation framework.

The demo must:
- Load a reproducible reference experiment.
- Initialize the physical model.
- Run or load the validated simulation.
- Present the animated sequence.
- Support pause and restart.
- Support manual inspection.
- Produce an exportable presentation.
- Generate a reproducibility manifest.
- Record simulation configuration and model fidelity.
- Capture screenshots and video through existing infrastructure.

If the existing Demo Studio already has a suitable demo identifier or registration convention, follow it rather than assuming the letter V is available.

The demo should be accessible from the normal application interface without requiring a terminal command.

It should also remain runnable through the existing CLI demo mechanism.

## 11.1 Launch experience

Make the demonstration exceptionally easy to discover and launch.

Add a prominent, clearly named entry in the existing Demo Studio interface:

**THE LIVING WAVE ENGINE**

Subtitle:

*Watch energy move through an engineered material.*

The launch action should:
1. Load the LWE-1 reference study.
2. Verify that its required simulation results are available.
3. Initialize the visualization.
4. Present the cinematic establishing shot.
5. Begin the animation when the user starts the demo.

Do not silently start a lengthy computation without informing the user.

If precomputation is necessary, provide a clear preparation screen with the ability to cancel.

# 12. Video export

Use the existing Demo Studio video infrastructure.

Create a polished presentation export.

Target:
- 1920×1080 minimum.
- 30 FPS minimum.
- 60 FPS where practical.
- MP4/H.264 if supported by the existing pipeline.
- Smooth camera choreography.
- Synchronized simulation time.
- Readable annotations.
- No visible UI artifacts unless intentionally included.

The exported animation must represent the same physical simulation as the interactive demo.

Do not generate a separate fake animation for the video.

Include a clean presentation version without the application interface and an optional engineering version with measurements and annotations.

# 13. Validation

The visual quality must not come at the expense of scientific validity.

Implement or reuse tests for:

- Simulation reproducibility.
- Time-step consistency.
- Wave propagation.
- Material interaction.
- Boundary behavior.
- Field snapshot correctness.
- Temporal playback ordering.
- Comparison consistency.
- Measurement accuracy.
- Energy accounting.
- Visualization quantity labeling.
- Camera timeline determinism.
- Demo restart.
- Export consistency.

Where an analytical reference solution exists, compare against it.

Verify that the uniform-material baseline behaves as expected.

Verify that changes in material parameters produce physically consistent changes in the calculated field.

Document all approximations and limitations.

# 14. Documentation and completion records

Update:
- `IMPLEMENTATION_STATUS.md`
- `DEMO_CATALOG.md`
- Demo Studio documentation.
- Scientific Visualization documentation.
- LWE-1 reference study documentation.
- Numerical validation report.
- Relevant test coverage reports.

Create the required ADR, WORK, and VER records according to project conventions.

Use the existing request intake and allocation process.

Do not invent request identifiers.

# 15. Implementation strategy

Work in this order:

**Stage 1 — Audit and selection**
- Identify the strongest existing physics and visualization capabilities.
- Select the most defensible animated scenario.
- Document model fidelity and missing capabilities.

**Stage 2 — Physical reference experiment**
- Construct LWE-1.
- Configure the source, material, environment, and observation region.
- Validate the simulation.
- Generate reproducible field data.

**Stage 3 — Animated field visualization**
- Connect simulation snapshots to the visualization pipeline.
- Implement the animated wave field.
- Implement transparent material rendering.
- Implement field and measurement displays.

**Stage 4 — Cinematic presentation**
- Build the camera sequence.
- Add scientific annotations.
- Add visualization modes.
- Implement interactive playback controls.

**Stage 5 — Comparative experiment**
- Build the uniform-material baseline.
- Run the engineered-material comparison.
- Calculate and display quantitative differences.

**Stage 6 — Demo Studio integration**
- Register Demo V.
- Add the launch experience.
- Implement reproducibility and export.

**Stage 7 — Validation and delivery**
- Run core and GUI tests.
- Run CMake and CTest validation.
- Run relevant audits.
- Complete the full T2 completion gate.
- Update records and documentation.
- Commit and push according to repository conventions.

If any validation stage fails, report it accurately. Do not weaken tests or conceal resource-related failures.

# 16. Definition of done

This request is complete only when:

1. A real, reproducible physical reference experiment exists.
2. Its simulation results drive the animation.
3. The wave field visibly evolves over time.
4. The engineered material is visible and inspectable.
5. The material's effect on propagation is physically calculated.
6. A baseline comparison exists.
7. Quantitative measurements are displayed.
8. The cinematic camera sequence works.
9. Interactive playback works.
10. The presentation is integrated into the existing Demo Studio.
11. The user can launch it from the application interface.
12. Video export works if supported by the existing infrastructure.
13. Numerical validity and limitations are documented.
14. Relevant tests pass.
15. The full T2 completion gate passes.
16. Documentation and evidence records are complete.
17. The work is committed and pushed.

Most importantly:

**Do not declare this request complete merely because the demo code builds. Actually launch the application and run the demonstration.**

Verify the result on screen.

Capture evidence of the running animation and its important stages.

If the environment permits, leave the application displaying the completed demonstration after verification, so the first thing visible is the result rather than a build log or development console.

---

# Final direction

I do not want another engineering dashboard that happens to contain a wave plot.

I want to see the physics.

I want to see a three-dimensional engineered object, a wave entering it, and the field transforming as it interacts with the material.

I want to be able to rotate the camera, look inside the structure, pause the wave, inspect a cross-section, and compare what happens when the material changes.

I want the experience to communicate, immediately and visually, why RESONANT is different.

**Build something that makes the underlying science impossible to ignore.**

Make it beautiful. Make it animated. Make it technically honest. Make it run.

And when it is finished, show me.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Build a , Build the , I want, objective
  - evidence: 'Build the ' [head]; 'objective' [head]; 'I want' [head]; 'Build a ' [head]; 'should show' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: The owner: 'add this ticket and perform it in sequence'. Prompt 39: a flagship animated demonstration (LWE-1, The Living Wave Engine) in Demo Studio, processed after the requests already queued.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

The owner: 'add this ticket and perform it in sequence'. Prompt 39: a flagship animated demonstration (LWE-1, The Living Wave Engine) in Demo Studio, processed after the requests already queued.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000045
- Evidence: pending
