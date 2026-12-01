# Request: # PROMPT 29 — DEMO STUDIO EVOLUTION, CINEMATIC PRESENTATION AND SCIENTIFIC VIDEO

**Request ID:** REQ-CHAT-20261128-033
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:35:30-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 29 — DEMO STUDIO EVOLUTION, CINEMATIC PRESENTATION AND SCIENTIFIC VIDEO PRODUCTION

## Project: RESONANT — Wave Field Engineering Studio

# MISSION

Transform the existing RESONANT Demo Studio into a comprehensive scientific demonstration, presentation, and video-production environment.

This milestone builds directly upon:

- The existing Demo Studio architecture introduced in commit 5e62735.
- Existing demonstration profiles A–H.
- The unified scientific visualization engine developed in Milestone 28.
- The experimental laboratory.
- The functionally architected matter system.
- The coupled multiphysics engine.
- The energy-accounting architecture.
- The geometry and optimization systems.

Do not rebuild the existing demonstration infrastructure.

Extend it into a professional presentation and recording system.

The objective is to make it possible to create sophisticated, repeatable, scientifically accurate demonstrations that can be:

1. Run interactively inside Resonant.
2. Presented to an audience.
3. Executed unattended.
4. Recorded as high-quality videos.
5. Reproduced from saved demonstration configurations.
6. Exported as complete demonstration packages.

RESONANT must be capable of presenting complicated physical phenomena through carefully coordinated geometry, volumetric fields, particles, vectors, animations, numerical plots, measurements, and explanatory sequences.

The final result should support both rigorous engineering demonstrations and cinematic scientific storytelling.

**The demonstration system must show actual application functionality and actual simulation results. It must never manufacture scientific results to improve a presentation.**

---

# PART I — AUDIT THE EXISTING DEMO SYSTEM

Before implementation:

1. Read AGENTS.md and all applicable engineering instructions.
2. Inspect the existing Demo Studio implementation.
3. Review commit 5e62735 and the original implementation decisions.
4. Review all existing demonstration profiles A–H.
5. Read DEMO_CATALOG.md.
6. Inspect docs/demos/.
7. Review tests/app/test_demo_studio.cpp.
8. Inspect the unattended command-line execution pathway.
9. Review existing presenter mode, narration pauses, stop/restart, time limits, and failure handling.
10. Inspect the screenshot and manifest generation system.
11. Inspect the new visualization engine and its available interfaces.
12. Review the current video, audio, image, and export dependencies.

Produce an implementation gap report.

Explicitly establish:

- What already works.
- What needs modification.
- What can be reused.
- What is missing.
- Which visualization capabilities are available.
- Which demonstration concepts depend on physics not yet implemented.

Preserve all functioning capabilities.

The existing eight demonstrations must remain operational.

---

# PART II — DEMO STUDIO ARCHITECTURE

Expand the existing demonstration profile architecture.

A demonstration must be a reproducible sequence of scientific and presentation operations.

## 2.1 Demonstration definition

Each demonstration must describe:

- Unique identifier.
- Name.
- Description.
- Scientific objective.
- Learning objectives.
- Required physics capabilities.
- Required datasets.
- Initial simulation configuration.
- Geometry.
- Material configuration.
- Visualization configuration.
- Sequence of steps.
- Camera choreography.
- Presentation text.
- Presenter notes.
- Timing.
- Expected observations.
- Numerical verification criteria.
- Export configuration.

## 2.2 Demonstration execution

Support:

- Interactive execution.
- Presenter execution.
- Unattended execution.
- Recording execution.
- Deterministic replay.

Preserve the existing:

- Start.
- Stop.
- Restart.
- Time limits.
- Narration pauses.
- Failure handling.
- Manifest generation.
- Screenshot generation.

## 2.3 Execution state

Implement explicit demonstration states:

- Not started.
- Initializing.
- Ready.
- Running.
- Paused.
- Waiting for presenter.
- Recording.
- Completed.
- Failed.
- Cancelled.

Ensure state transitions are deterministic.

## 2.4 Step execution

Each demonstration step must support:

- Scientific operation.
- Visualization operation.
- Camera operation.
- Data selection.
- Annotation.
- Presentation text.
- Wait condition.
- Numerical verification.
- Screenshot capture.
- Recording marker.

Steps must be independently testable.

## 2.5 Failure recovery

If a step fails:

- Stop dependent operations.
- Preserve the failure context.
- Record the failed step.
- Preserve relevant logs.
- Restore a safe application state.
- Allow controlled restart.

Do not silently continue after a scientifically significant operation fails.

---

# PART III — CINEMATIC CAMERA SYSTEM

This is a major priority.

Implement a professional camera choreography subsystem.

The objective is to make scientific demonstrations visually engaging without compromising spatial accuracy.

## 3.1 Camera operations

Support:

- Orbit.
- Pan.
- Zoom.
- Dolly.
- Tracking.
- Fly-through.
- Focus on object.
- Focus on region.
- Focus on field feature.
- Camera path following.
- Camera transitions.

## 3.2 Camera keyframes

Implement keyframe-based camera control.

Each keyframe should support:

- Position.
- Orientation.
- Focal target.
- Field of view.
- Camera distance.
- Time.
- Transition type.
- Easing.

Support interpolation between keyframes.

Avoid abrupt camera movement unless explicitly requested.

## 3.3 Camera paths

Support:

- Circular paths.
- Elliptical paths.
- Linear paths.
- Spline paths.
- User-defined paths.
- Target-following paths.
- Geometry-relative paths.

Allow camera movement around structures while maintaining a specified focal target.

## 3.4 Camera bookmarks

Allow saved camera positions.

Bookmarks should be reusable across demonstrations.

Support:

- Initial overview.
- Front.
- Side.
- Top.
- Isometric.
- Close-up.
- Field-focused views.
- Custom views.

## 3.5 Camera safety

Ensure camera paths cannot accidentally:

- Enter invalid geometry.
- Clip important structures.
- Lose the demonstration subject.
- Create unintended extreme zoom.
- Produce disorienting transitions.

Provide configurable clipping and framing controls.

---

# PART IV — SCIENTIFIC PRESENTATION SEQUENCES

Develop a presentation sequence editor.

This is not intended to replace a full video-editing application.

It is a scientific presentation authoring environment.

## 4.1 Presentation timeline

Provide a timeline containing:

- Demonstration steps.
- Camera movements.
- Simulation events.
- Visualization changes.
- Text annotations.
- Graph visibility.
- Numerical callouts.
- Narration.
- Recording markers.

## 4.2 Timeline control

Support:

- Play.
- Pause.
- Stop.
- Scrubbing.
- Step selection.
- Timeline zoom.
- Duration editing.
- Event positioning.
- Looping.
- Restart.

## 4.3 Transitions

Support:

- Camera transitions.
- Visualization layer transitions.
- Color-map transitions.
- Opacity transitions.
- Geometry visibility transitions.
- Annotation transitions.
- Graph transitions.
- Scene transitions.

Transitions must preserve the underlying scientific data.

## 4.4 Presentation pacing

Support:

- Fixed-duration steps.
- User-triggered pauses.
- Presenter-controlled advancement.
- Automatic advancement.
- Wait-for-condition.
- Wait-for-simulation-completion.

A demonstration should not advance before a required calculation has completed.

## 4.5 Presentation annotations

Support:

- Text labels.
- Arrows.
- Leader lines.
- Highlight regions.
- Bounding boxes.
- Coordinate markers.
- Numerical callouts.
- Physical quantity labels.
- Units.
- Equations.
- Legends.

Annotations must be tied to meaningful scientific objects or coordinates where appropriate.

Allow screen-space and world-space annotations.

---

# PART V — VISUALIZATION CHOREOGRAPHY

Integrate directly with Milestone 28.

A demonstration must be capable of changing visualization configurations during execution.

## 5.1 Visualization layer sequencing

Support:

- Adding layers.
- Removing layers.
- Hiding layers.
- Changing opacity.
- Changing color maps.
- Changing thresholds.
- Changing vector density.
- Changing particle density.
- Changing volume rendering settings.
- Changing rendering technique.

## 5.2 Multitechnique demonstrations

Support coordinated combinations of:

- Volumetric clouds.
- Density maps.
- Particle systems.
- Vector fields.
- Streamlines.
- LIC.
- Isosurfaces.
- Cross-sections.
- Tensor glyphs.
- Wavefronts.
- Deformation.
- Energy-flow visualization.

## 5.3 Synchronized views

Allow demonstrations to coordinate:

- 3D geometry.
- 2D cross-sections.
- Field plots.
- Time series.
- Spectrograms.
- Energy accounting.
- Numerical readouts.
- Experimental comparisons.

All views must share the correct simulation time and data source.

## 5.4 Scientific focus

Support spotlighting specific physical phenomena.

Examples:

- Isolate an acoustic pressure field.
- Highlight a resonance mode.
- Illuminate a region of concentrated energy.
- Display the E-field while hiding other field components.
- Reveal the H-field.
- Show a tensor field's principal direction.
- Highlight a material interface.
- Display a thermal gradient.

## 5.5 Visual comparison sequences

Allow demonstrations to transition between:

- Before and after.
- Input and output.
- Uniform and optimized.
- Bare and coated structures.
- Uncalibrated and calibrated models.
- Simulation and measurement.
- Original and modified material architectures.

---

# PART VI — SCIENTIFIC ANIMATION

Implement animation control that is explicitly connected to simulation data.

## 6.1 Time-dependent animation

Support:

- Transient field animation.
- Mechanical deformation.
- Wave propagation.
- Particle movement.
- Vector field evolution.
- Volume evolution.
- Thermal diffusion.
- Energy transfer.
- Resonance.
- Coupled dynamics.

## 6.2 Frequency-domain animation

Where mathematically appropriate, support animated phase progression through frequency-domain results.

Provide:

- Frequency selection.
- Phase selection.
- Animation speed.
- Cycle count.
- Phase reference.
- Amplitude scaling.

Clearly distinguish reconstructed time-harmonic fields from actual transient simulations.

## 6.3 Modal animation

Support:

- Mode selection.
- Frequency display.
- Modal deformation.
- Amplitude scaling.
- Phase control.
- Reference geometry.
- Multiple mode comparisons.

Do not confuse modal visualization with a complete transient response.

## 6.4 Synchronization

Every animation must have a common timeline reference.

A particle animation, field visualization, structural deformation, and graph must remain synchronized.

---

# PART VII — VIDEO RECORDING ENGINE

This is one of the most important deliverables.

Implement native demonstration video capture.

## 7.1 Recording architecture

Capture actual application output.

The recording system should support:

- 3D viewport.
- Scientific plots.
- Numerical panels.
- Presentation annotations.
- Multiple coordinated views.
- Camera movements.
- Visualization transitions.

Where feasible, provide both full-workspace recording and a clean presentation composition.

## 7.2 Video export

Support:

- MP4.
- H.264.
- Appropriate high-quality encoding settings.
- Configurable frame rate.
- Configurable resolution.
- Audio where available.

Investigate FFmpeg integration or another appropriate encoding solution.

Avoid bundling unnecessary dependencies.

Document external dependency requirements.

## 7.3 Recording quality

Support configurable recording profiles:

- Preview.
- Standard.
- High quality.
- Presentation.
- High resolution.

Provide controls for:

- Resolution.
- Frame rate.
- Bitrate or quality factor.
- Encoding quality.
- Antialiasing.
- Rendering quality.

Support 1080p as a minimum presentation target and investigate 4K recording.

Do not claim a resolution or frame rate is supported without successful validation on the tested hardware.

## 7.4 Deterministic recording

The recording system must be able to reproduce the same demonstration from the same configuration.

Support:

- Fixed simulation parameters.
- Controlled random seeds where applicable.
- Deterministic simulation playback where supported.
- Stable camera keyframes.
- Stable visualization configurations.
- Fixed output timing.
- Recorded application version.
- Recorded solver version.
- Recorded dataset identifiers.

Where simulation nondeterminism exists, document it.

## 7.5 Frame accuracy

Do not rely exclusively on wall-clock timing.

The recording engine must support simulation-time-based frame capture.

Where a simulation is slower than real time, it should be possible to render the sequence offline without dropping scientific states.

Implement a controlled frame scheduler.

## 7.6 Recording diagnostics

Display:

- Current frame.
- Target frame count.
- Recording time.
- Simulation time.
- Rendering time.
- Encoding progress.
- Output size.
- Errors.

Support cancellation without corrupting the output.

---

# PART VIII — AUDIO AND NARRATION

Provide an optional narration system.

## 8.1 Narration tracks

Support:

- Presenter narration.
- Recorded audio.
- Imported narration.
- Optional generated narration through supported local or external services.

Do not require a cloud service.

## 8.2 Audio synchronization

Support:

- Audio tracks.
- Timeline positioning.
- Volume.
- Fade-in.
- Fade-out.
- Pause.
- Synchronization with presentation events.

## 8.3 Presenter notes

Preserve existing presenter notes.

Allow notes to be associated with individual timeline steps.

Support:

- Talking points.
- Scientific explanations.
- Key numerical results.
- Warnings.
- Suggested narration duration.

## 8.4 Captions

Support subtitle and caption export where practical.

Prefer standard subtitle formats such as SRT.

Narration must never be required for a demonstration to function.

---

# PART IX — DEMONSTRATION AUTHORING INTERFACE

Extend Demo Studio with an authoring workspace.

## 9.1 Demonstration editor

Provide a visual editor for:

- Demonstration metadata.
- Initial configuration.
- Sequence steps.
- Camera keyframes.
- Visualization states.
- Timeline events.
- Presenter notes.
- Recording configuration.

## 9.2 Reusable components

Support reusable:

- Camera sequences.
- Visualization presets.
- Presentation sequences.
- Annotation sets.
- Recording profiles.
- Scientific data displays.

## 9.3 Demonstration validation

Before execution, validate:

- Required physics engines.
- Required datasets.
- Geometry references.
- Visualization references.
- Step dependencies.
- Camera paths.
- Recording configuration.
- Output locations.

Report missing capabilities clearly.

## 9.4 Demonstration versioning

Support versioned demonstration profiles.

Preserve compatibility with older profiles.

Provide migration procedures when schemas change.

## 9.5 Import and export

Allow demonstration packages to be exported and imported.

A package should include, where appropriate:

- Demonstration definition.
- Configuration.
- Geometry.
- Material references.
- Required datasets.
- Visualization presets.
- Camera paths.
- Narration.
- Documentation.
- Asset manifest.

Respect licensing and data provenance.

Do not include proprietary or user-private source data without explicit authorization.

---

# PART X — EXPAND THE DEMONSTRATION CATALOG

Preserve demonstrations A–H.

Audit them against the new visualization system.

Update them where appropriate without changing their scientific objectives.

The existing catalog is:

A. Resonant overview.

B. Acoustic focusing.

C. Passive acoustic focusing.

D. Mechanical resonance.

E. RF antenna engineering.

F. Inverse design.

G. Experimental correlation.

H. Python automation.

Demo G is currently partial. Its synthetic measurement data can now support a more complete laboratory calibration and independent validation sequence.

Implement this where the available laboratory capabilities support it.

Never use the calibration dataset as its own independent validation dataset.

## 10.1 New demonstration I — The Electric Bell

<badge color="success">Flagship demonstration</badge>

Implement the foundation for the Electric Bell.

Scientific objective:

Demonstrate the conversion of acoustic excitation into electrical output through a mechanical structure and piezoelectric material.

The intended sequence is:

1. Introduce the bell geometry.
2. Display the acoustic excitation.
3. Reveal the acoustic field.
4. Show pressure and wave propagation.
5. Display mechanical response.
6. Reveal the resonant behavior.
7. Focus on the piezoelectric cantilever or structure.
8. Show mechanical deformation.
9. Display electromechanical coupling.
10. Show electrical output.
11. Display the energy-accounting pathway.
12. Compare input, output, stored and dissipated energy.
13. Present the final numerical results.

Use the most appropriate visualization techniques:

- Volumetric acoustic fields.
- Wavefronts.
- Pressure maps.
- Particle tracers where physically justified.
- Vector fields.
- Structural deformation.
- Electric potential.
- Electrical output plots.
- Energy-flow diagrams.

Important:

The demonstration must use genuinely implemented physics.

The current single-mode piezoelectric cantilever model must not be presented as a complete 3D coupled bell simulation.

If the necessary full coupling is unavailable, implement a scientifically honest demonstration using supported models and explicitly identify the modeled boundaries.

## 10.2 New demonstration J — Energy-Focusing Metamaterial

Scientific objective:

Demonstrate geometry-driven wave interaction and energy redistribution.

Sequence:

1. Show the structure.
2. Reveal its internal geometry.
3. Display the material architecture.
4. Introduce an incoming wave.
5. Show propagation through the structure.
6. Reveal focusing and interference.
7. Compare against a reference geometry.
8. Display energy distribution.
9. Explore parameter changes.
10. Present optimization or comparison results where supported.

Use:

- Volumetric fields.
- Isosurfaces.
- Wavefronts.
- Particle tracers where appropriate.
- Streamlines where the underlying vector field supports them.
- Cross-sections.
- Density maps.
- Energy-density visualizations.

Do not describe ordinary geometric focusing as metamaterial behavior unless the structure and physics actually justify that classification.

## 10.3 New demonstration K — Architected Matter

Scientific objective:

Show how internal material organization affects physical behavior.

Sequence:

1. Introduce the material.
2. Reveal its regions and layers.
3. Display interface properties.
4. Reveal graded material fields.
5. Show the physical model.
6. Display structural response.
7. Display thermal response.
8. Highlight stress concentrations.
9. Explore manufacturing constraints.
10. Compare alternative architectures.

Use:

- 3D material visualization.
- Layer boundaries.
- Tensor glyphs.
- Stress and strain.
- Thermal fields.
- Interface visualization.
- Deformation.
- Manufacturing feasibility displays.

## 10.4 New demonstration L — From Experiment to Model

Scientific objective:

Show the experimental laboratory workflow.

Sequence:

1. Import a measurement file.
2. Display its import report.
3. Visualize measured data.
4. Compare against a physical model.
5. Calibrate supported parameters.
6. Display parameter identifiability.
7. Validate using independent measurements.
8. Show residuals.
9. Apply calibration as a new material revision.
10. Preserve the original record.

Use actual laboratory capabilities and data.

Clearly identify synthetic examples.

## 10.5 New demonstration M — The Energy Ledger

Scientific objective:

Make energy transformations understandable.

Sequence:

1. Introduce a physical system.
2. Identify energy inputs.
3. Display stored energy.
4. Reveal energy transfer.
5. Show conversion mechanisms.
6. Display dissipative processes.
7. Reveal the system energy ledger.
8. Compare input and output.
9. Examine conservation residuals.

Use:

- Spatial energy-density maps.
- Energy flux vectors.
- Animated flow.
- Sankey diagrams.
- Numerical energy panels.

## 10.6 New demonstration N — Resonant Pendulum

Scientific objective:

Demonstrate coupled dynamic systems.

Sequence:

1. Introduce the geometry.
2. Show the initial state.
3. Apply excitation.
4. Display motion.
5. Reveal coupled response.
6. Show energy transfer.
7. Explore resonance.
8. Display phase-space trajectories.
9. Introduce damping.
10. Show energy dissipation.

Use:

- Animated geometry.
- Particle or marker trajectories.
- Phase-space plots.
- Time-series plots.
- Energy accounting.
- Camera choreography.

Only claim coupled behavior actually represented by the implemented model.

---

# PART XI — COVERAGE TRACKING

The previous coverage report identified 21 of 38 listed features without demonstrations.

Implement a persistent demonstration coverage system.

## 11.1 Coverage model

Each major application capability must be associated with:

- Demonstration identifier.
- Demonstration status.
- Relevant scientific objective.
- Visualization techniques used.
- Verification status.
- Documentation reference.

## 11.2 Coverage categories

Distinguish:

- Demonstrated.
- Partially demonstrated.
- Demonstration prepared.
- Not demonstrated.
- Not currently supported.

## 11.3 Coverage report

Generate an updated coverage report.

Include:

- Existing features.
- New features.
- Demonstration references.
- Screenshot availability.
- Scientific verification status.

Do not claim that a feature is demonstrated simply because its panel is visible in a screenshot.

## 11.4 Screenshot coverage

Expand help documentation and the demonstration catalog.

Generate genuine application screenshots for new major features.

Aim to provide at least one useful screenshot for every major user-facing capability.

---

# PART XII — DEMONSTRATION ASSETS AND DOCUMENTATION

Implement an organized demonstration asset structure.

Support:

- Thumbnails.
- Preview images.
- Screenshots.
- Camera sequences.
- Narration.
- Captions.
- Exported videos.
- Scientific result summaries.

Every asset must have identifiable provenance.

Provide a demonstration catalog with:

- Name.
- Scientific objective.
- Duration.
- Required capabilities.
- Preview image.
- Available visualization techniques.
- Execution instructions.
- Limitations.

Update DEMO_CATALOG.md and docs/demos/.

---

# PART XIII — VIDEO EXPORT AND PRESENTATION PACKAGES

Each completed recording should be accompanied by a machine-readable manifest.

Include:

- Demonstration ID.
- Demonstration version.
- Application version.
- Solver versions.
- Simulation configuration.
- Dataset references.
- Visualization configuration.
- Camera sequence.
- Output resolution.
- Frame rate.
- Duration.
- Recording date.
- Data provenance.
- Scientific limitations.

Support export of a complete presentation package containing:

- Video.
- Captions.
- Thumbnail.
- Demonstration manifest.
- Scientific result summary.
- Relevant screenshots.
- Presenter notes.
- Reproduction instructions.

Ensure video exports are independent of the live application session once completed.

---

# PART XIV — TESTING

Expand existing Demo Studio tests.

Do not discard or weaken current tests.

## 14.1 Existing demonstrations

Run every existing demonstration from a clean application state.

Verify:

- Initialization.
- Execution.
- Step progression.
- Screenshots.
- Manifest generation.
- Stop and restart.
- Failure handling.
- Presenter mode.

## 14.2 New demonstrations

Test every new demonstration.

Verify that each required physical calculation actually runs.

Verify that visualization states reference valid data.

Verify that presentation steps do not advance prematurely.

## 14.3 Camera testing

Test:

- Keyframe interpolation.
- Camera paths.
- Transitions.
- Bookmarks.
- Focus targets.
- Clipping.
- Camera restoration.

## 14.4 Recording testing

Test:

- Recording initialization.
- Frame scheduling.
- Simulation-time synchronization.
- Frame capture.
- Encoding.
- Audio synchronization.
- Cancellation.
- Recovery.
- Output validation.

Inspect exported video files for:

- Correct duration.
- Correct resolution.
- Correct frame rate.
- Valid encoding.
- Correct synchronization.
- Missing or duplicated frames.
- Rendering artifacts.

## 14.5 Reproducibility

Run selected demonstrations twice from identical configurations.

Compare:

- Scientific outputs.
- Numerical results.
- Frame timing.
- Camera positions.
- Visualization configuration.
- Export manifests.

Distinguish acceptable rendering variation from actual scientific differences.

## 14.6 Performance

Benchmark:

- Interactive demonstration execution.
- Unattended execution.
- High-resolution recording.
- Multiple visualization layers.
- Long recordings.
- Memory usage.
- Rendering throughput.
- Encoding throughput.

Document tested hardware.

---

# PART XV — IMPLEMENTATION STRATEGY

Use the existing request-management framework.

This is a substantial milestone and should be broken into coherent implementation requests.

Suggested order:

1. Demo Studio architecture audit.
2. Expanded demonstration profile schema.
3. Demonstration state and execution improvements.
4. Camera choreography engine.
5. Presentation timeline and sequencing.
6. Visualization choreography.
7. Scientific animation synchronization.
8. Native recording architecture.
9. Frame scheduler and deterministic capture.
10. Video encoding and export.
11. Audio and narration.
12. Demonstration authoring GUI.
13. Reusable presentation components.
14. Demonstration package import/export.
15. Upgrade demos A–H.
16. Implement demonstration I — Electric Bell.
17. Implement demonstration J — Energy-Focusing Metamaterial.
18. Implement demonstration K — Architected Matter.
19. Implement demonstration L — From Experiment to Model.
20. Implement demonstration M — The Energy Ledger.
21. Implement demonstration N — Resonant Pendulum.
22. Coverage tracking.
23. Documentation and assets.
24. Full regression testing.

Parallelize where appropriate.

Establish clear ownership of the shared demonstration schema and timeline architecture.

Do not allow multiple agents to independently modify the same execution engine.

Integrate continuously.

---

# PART XVI — ENGINEERING GOVERNANCE

Every completed request must pass the appropriate T2 verification tier:

- Core tests.
- GUI tests.
- CMake build.
- CTest.
- Relevant audits.
- Completion gate.

Preserve all existing tests.

Commit and push completed work according to project conventions.

Do not leave untracked implementation changes.

Update:

- IMPLEMENTATION_STATUS.md.
- DEMO_CATALOG.md.
- Architecture documentation.
- Demo documentation.
- ADR records.
- WORK records.
- VER evidence.

Record all external dependencies and packaging implications.

---

# FINAL ACCEPTANCE CRITERIA

Milestone 29 is complete when:

1. The existing Demo Studio has been extended rather than replaced.
2. All existing demos A–H remain functional.
3. Demonstration profiles support the expanded scientific and presentation operations.
4. Camera choreography is operational.
5. A presentation timeline is operational.
6. Visualization sequencing works with Milestone 28.
7. Time-dependent visualizations remain synchronized.
8. Native video recording is operational.
9. Simulation-time-based recording is supported.
10. Video export produces valid output.
11. Audio and narration support is operational or its remaining limitations are documented.
12. Demonstration authoring and configuration are supported.
13. Demonstration packages can be exported and imported.
14. The new demonstrations I–N are implemented to the extent supported by actual physics capabilities.
15. Experimental calibration and independent validation are demonstrated correctly.
16. The coverage report is updated.
17. Screenshot and demonstration asset coverage is improved.
18. Recording manifests preserve scientific provenance.
19. All demonstration tests pass.
20. Performance and reproducibility are documented.

For every demonstration, distinguish:

- Fully implemented.
- Implemented with scientific limitations.
- Prepared but dependent on another milestone.
- Not implemented.

Do not use visual presentation to conceal missing scientific functionality.

---

# THE ULTIMATE OBJECTIVE

RESONANT should be able to take a complicated physical engineering problem and turn it into a coherent scientific presentation.

A viewer should be able to watch a demonstration and understand:

- What physical system is being studied.
- What excitation is being applied.
- What physical phenomena occur.
- How energy moves through the system.
- How geometry influences behavior.
- How materials respond.
- What the numerical results mean.
- How the model has been validated.
- What limitations remain.

A researcher should be able to reproduce the demonstration and inspect its underlying numerical results.

An engineer should be able to use the demonstration as an interactive exploration tool.

A presenter should be able to produce a polished video without manually operating the application throughout the recording.

**We are not building a movie generator that happens to display engineering graphics. We are building a scientific presentation system that can turn genuine engineering computation into compelling visual communication.**

The scientific truth must remain intact from the simulation engine all the way through the final exported video.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Extend, Milestone, create, make it possible
  - evidence: 'milestone' [head]; 'Milestone' [head]; 'Extend' [head]; 'objective' [head]; 'make it possible' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this as a ticket - process in order' (sent while REQ-CHAT-20261128-002 was in progress, after Prompt 28 was queued). Queued after Prompt 28 (REQ-CHAT-20261128-012..032). Processed as the prompt's 24 implementation steps, each its own request; this one carries the full statement and step 1 (the Demo Studio audit). Overlap: Prompt 27's phase 10 (REQ-CHAT-20261128-011) prepares the bell, metamaterial and pendulum scenarios' physics and projects; Prompt 28 step 19 (REQ-CHAT-20261128-030) 

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this as a ticket - process in order' (sent while REQ-CHAT-20261128-002 was in progress, after Prompt 28 was queued). Queued after Prompt 28 (REQ-CHAT-20261128-012..032). Processed as the prompt's 24 implementation steps, each its own request; this one carries the full statement and step 1 (the Demo Studio audit). Overlap: Prompt 27's phase 10 (REQ-CHAT-20261128-011) prepares the bell, metamaterial and pendulum scenarios' physics and projects; Prompt 28 step 19 (REQ-CHAT-20261128-030) connects Demo Studio to the visualization engine; this milestone builds the presentation and recording on both, without redoing them.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000182
- Evidence: pending
