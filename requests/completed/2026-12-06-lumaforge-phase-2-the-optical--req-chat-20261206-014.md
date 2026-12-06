# Request: LumaForge phase 2 - the optical data model and forward simulation: optical assem

**Request ID:** REQ-CHAT-20261206-014
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:29:35-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge phase 2 - the optical data model and forward simulation: optical assemblies, components and surfaces, materials, sources, targets, projection geometry, ray tracing through the shared engine, irradiance and basic visualization.

It is one phase of the LumaForge prompt (REQ-CHAT-20261206-012, recorded whole there; ADR-000337; docs/requirements/lumaforge.md RES-LUMA-001..023; docs/architecture/LUMAFORGE_ARCHITECTURE.md, whose section 9 gives the plan by phase). LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing tracer, material catalogue, source model, target reader or caustic solver. The phase passes its own completion gate with tests, evidence and documentation. It builds on phase 1 and on the shared engine of REQ-CHAT-20261206-002 (on master): OpticalScene, OpticalSource, OpticalSurface, the reference material catalogue, the Tracer, IrradianceMap, EnergyLedger, fidelity presets and OpticsTraceJob. The assembly model is a new shared file src/core/optics/OpticalAssembly (ADR-000337 decision 5); the source presets (sunlight, laser, flashlight, white LED, ambient, custom) are parameter sets of the engine's source kinds.

The prompt's text for this phase and the sections it implements:

## Phase 2 — Optical data model and forward simulation

Implement:

- Optical assemblies.
- Components and surfaces.
- Materials.
- Sources.
- Targets.
- Projection geometry.
- Ray tracing.
- Refraction.
- Reflection.
- Irradiance.
- Basic visualization.

Establish independently testable physics.

# 5. OPTICAL PHYSICS AND SIMULATION ENGINE

The application must use real optical calculations.

A visually attractive rendering is not sufficient.

## 5.1 Forward optical simulation

Support:

- Ray generation.
- Ray propagation.
- Refraction.
- Reflection.
- Snell's law.
- Fresnel reflection and transmission.
- Total internal reflection.
- Absorption.
- Transmission.
- Optical path length.
- Irradiance accumulation.
- Energy accounting.
- Surface intersection.
- Multiple optical elements.
- Multiple surfaces.
- Arbitrary component transforms.

Use physically appropriate coordinate systems and units.

Maintain a clear distinction between optical simulation data and visualization data.

## 5.2 Inverse optical design

The solver must calculate geometry from a target optical result.

Support:

- Target irradiance mapping.
- Ray mapping.
- Surface reconstruction.
- Surface regularization.
- Geometry constraints.
- Optimization objectives.
- Multiple target regions.
- Multiple source conditions.
- Forward validation after optimization.

Separate the inverse solver from the forward simulation engine.

The inverse solver must not simply generate a surface that visually resembles the target.

It must produce an optical geometry whose forward simulation reproduces the intended behavior.

## 5.3 Physics model transparency

Establish a documented capability matrix.

Initial implementation should include geometric optics.

Clearly distinguish the following:

| Capability | Initial status |
|---|---|
| Geometric ray tracing | Required |
| Refraction | Required |
| Reflection | Required |
| Fresnel effects | Required |
| Total internal reflection | Required |
| Absorption/transmission | Required |
| Extended sources | Required |
| Wavelength-dependent material properties | Required |
| Polarization | Extensible, implementation as appropriate |
| Diffraction | Future wave-optics capability |
| Interference | Future wave-optics capability |
| Coherence effects | Future wave-optics capability |
| Thermal effects | Future coupled-physics capability |

Do not claim diffraction, interference, or laser coherence effects are simulated when only ray optics is being used.

## 5.4 Source library

Implement a reusable source abstraction.

A source should include:

- Source type.
- Spatial geometry.
- Emitting area.
- Angular distribution.
- Spectral distribution.
- Wavelength range.
- Power or irradiance.
- Orientation.
- Position.
- Divergence.
- Polarization metadata.
- Coherence metadata.
- Optional measured source data.

Implement initial source presets for sunlight, laser, flashlight/LED, and ambient illumination.

Sunlight must be modeled as an extended angular source for realistic validation.

Lasers must have configurable wavelength, beam diameter, and divergence.

Flashlights and LEDs must account for finite source geometry and beam distribution.

Ambient illumination must be represented as a broad angular distribution.

Allow users to define custom sources and save them to a source library.

## 5.5 Material library

Create an optical material database.

Support:

- Refractive index.
- Wavelength-dependent refractive index.
- Dispersion.
- Absorption.
- Spectral transmission.
- Reflectivity.
- Density.
- Temperature-dependent data where available.
- Anisotropy as a future extension.
- Coatings as a future extension.

Include appropriate predefined material examples:

- Air.
- Water.
- Fused silica.
- Borosilicate glass.
- Optical glass.
- PMMA.
- Polycarbonate.
- Sapphire.
- Aluminum.
- Stainless steel.
- Gold.

For resin casting, distinguish generic resin from characterized optical resin.

Allow custom material creation.

Every material should have data provenance and indicate whether its properties are measured, manufacturer-published, or estimated.

# 6. OPTICAL ASSEMBLY AND GEOMETRY ARCHITECTURE

The central design object must be an Optical Assembly.

Do not hard-code the application around one lens.

An Optical Assembly contains components.

Each component can contain multiple surfaces and material definitions.

Define extensible representations for:

- OpticalAssembly.
- OpticalComponent.
- OpticalSurface.
- OpticalMaterial.
- OpticalSource.
- OpticalScene.
- ProjectionTarget.
- TargetDistribution.
- RayBundle.
- OpticalSimulation.
- InverseDesignProblem.
- OptimizationResult.
- AnalysisResult.
- GeometryExport.
- FabricationWorkflow.

Use existing RESONANT abstractions where appropriate.

The optical assembly should have a persistent identity and revision history.

Support both generated and manually edited geometry.

Geometry must remain editable and inspectable.

The application should support common mesh representations and maintain numerical precision throughout transformations.

# 9. SIMULATION VISUALIZATION

Create a polished, interactive optical visualization.

The user should be able to see:

- The source.
- The optical assembly.
- Individual optical surfaces.
- Incident rays.
- Refracted rays.
- Reflected rays.
- The target surface.
- The projected image.
- The irradiance distribution.

Provide multiple visualization modes:

1. Optical assembly view.
2. Ray-path view.
3. Projection view.
4. Irradiance heatmap.
5. Surface curvature view.
6. Error comparison view.
7. Energy distribution view.

The projected image must come from actual forward simulation.

Do not composite the original target image onto the projection surface and present it as a simulation result.

Provide a comparison between:

- Desired target.
- Actual predicted result.
- Difference/error map.

Support interactive camera control, zoom, rotation, and component selection.

# 18. PERFORMANCE AND COMPUTATIONAL DESIGN

Support multiple computation quality levels.

**Preview**

- Lower ray count.
- Lower target resolution.
- Fast feedback.
- Suitable for interactive parameter changes.

**Design**

- Progressive resolution.
- Iterative optimization.
- Improved accuracy.
- Normal design workflow.

**Validation**

- High ray count.
- Higher target resolution.
- Extended-source sampling.
- Spectral sampling where relevant.
- Independent forward validation.
- Full quantitative analysis.

Provide cancellation and resumability where practical.

Long-running calculations must not freeze the GUI.

Use background computation and meaningful progress reporting.

Support CPU execution as a reliable baseline.

Provide an extensible GPU acceleration interface.

Do not introduce unnecessary hardware dependencies.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: phase 2
  - evidence: 'phase 2' [head]; 'implements' [body]; 'phase 1' [body]; 'implements' [body]; 'Phase 2' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 2 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 2 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000286
- Evidence: pending
