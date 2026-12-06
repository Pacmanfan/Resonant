# Request: # MAJOR IMPLEMENTATION PROMPT — EIGHT COMPUTATIONAL OPTICS DEMONSTRATIONS

## Pr

**Request ID:** REQ-CHAT-20261206-001
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:51:56-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # MAJOR IMPLEMENTATION PROMPT — EIGHT COMPUTATIONAL OPTICS DEMONSTRATIONS

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

## Mission

Implement eight comprehensive, scientifically grounded optical demonstrations within RESONANT.

These demonstrations will establish and showcase RESONANT's ability to simulate, calculate, and visualize how engineered optical structures manipulate light.

The inspiration is the computational caustics technology demonstrated by Rayform:

https://rayform.ch/

The objective is to move beyond conventional optical visualization and establish a general-purpose computational optics platform capable of simulating:

- Refractive caustics.
- Reflective caustics.
- Image-forming optical structures.
- Multi-condition optical designs.
- Chromatic optical behavior.
- Multiple focal distributions.
- Three-dimensional optical energy distributions.
- Precision beam shaping.

Each demonstration must use the actual underlying physics engine. The projected patterns, images, focal points, and intensity distributions must originate from calculated optical behavior.

This initiative is focused on software, physics, inverse design, visualization, interactive experimentation, and demonstration video production.

**Physical manufacturing, fabrication planning, supplier research, procurement, and construction of physical devices are explicitly outside the scope of this initiative.** Preserve the ability to export optical geometry and integrate physical validation in future development work, but do not divert implementation resources into manufacturing infrastructure.

---

# PART I — AUDIT AND ARCHITECTURAL FOUNDATION

## 1. Audit RESONANT before implementation

Before writing code:

1. Read AGENTS.md and relevant architecture documentation.
2. Inspect the existing Shape–Function–Energy architecture.
3. Inspect geometry and material systems.
4. Inspect the existing field simulation infrastructure.
5. Inspect ray tracing and particle propagation capabilities.
6. Inspect the numerical optimization framework.
7. Inspect the visualization and OpenGL rendering architecture.
8. Inspect existing simulation data structures.
9. Inspect protobuf services and GUI automation.
10. Inspect Demo Studio and existing A–H demonstrations.
11. Inspect existing build, test, audit, and completion-gate procedures.

Identify opportunities to reuse existing infrastructure.

Do not create duplicate physics or geometry systems unnecessarily.

Produce a short architecture and implementation plan before modifying the project.

Preserve existing functionality and application compatibility.

## 2. Establish a unified computational optics architecture

Create a reusable computational optics subsystem integrated into the existing RESONANT architecture.

Adapt names and interfaces to existing project conventions.

Potential abstractions include:

- OpticalMaterial
- OpticalSource
- OpticalRay
- OpticalRayBundle
- OpticalSurface
- OpticalElement
- OpticalScene
- OpticalTarget
- OpticalSimulation
- OpticalDistribution
- OpticalField
- CausticSolver
- InverseOpticalDesigner
- OpticalOptimizationResult
- OpticalAnalysisResult

The architecture must distinguish between:

**Forward simulation:** Given a source, optical geometry, material properties, and target, calculate the resulting optical behavior.

**Inverse design:** Given a desired optical outcome, calculate geometry that produces that outcome.

**Analysis:** Quantify the physical and numerical properties of the result.

**Visualization:** Display the calculated physics without substituting visual approximations for actual simulation results.

These must be reusable capabilities rather than demonstration-specific implementations.

## 3. Core physics engine

Implement the geometric-optics foundation required by all eight demonstrations.

Support:

- Ray position and direction.
- Wavelength.
- Optical power and intensity.
- Ray bundles.
- Ray-surface intersection.
- Reflection.
- Refraction.
- Snell's law.
- Fresnel reflection and transmission.
- Total internal reflection.
- Absorption.
- Optical path length.
- Material interfaces.
- Target-surface intersection.
- Irradiance accumulation.
- Energy accounting.
- Spatial intensity distributions.

Support transparent, reflective, and mixed optical scenes.

### Material system

Provide scientifically grounded optical properties for:

- Air.
- Water.
- Fused silica.
- Borosilicate glass.
- Optical glass.
- PMMA.
- Polycarbonate.
- Sapphire.
- Aluminum.
- Polished stainless steel.
- Gold.

Support wavelength-dependent refractive indices where relevant.

Document the provenance and applicable wavelength conditions of material data.

Allow configurable material properties.

### Light sources

Implement:

1. Directional illumination.
2. Sunlight with finite angular extent.
3. Point sources.
4. Extended sources.
5. Spotlights.
6. LEDs.
7. Monochromatic laser sources.
8. Configurable multispectral sources.

Represent source angular extent and spectral characteristics.

Do not assume that all sources are monochromatic, perfectly coherent, or infinitely small.

### Target surfaces

Support:

- Planar targets.
- Curved targets.
- Arbitrarily oriented surfaces.
- Existing RESONANT geometry as projection targets.

Calculate irradiance on the actual target geometry.

### Numerical methods

Use physically appropriate ray sampling and energy accumulation.

Investigate suitable approaches for:
- Ray-density estimation.
- Irradiance reconstruction.
- Adaptive sampling.
- Mesh-based surface mapping.
- Numerical optimization.
- GPU acceleration where beneficial.

Document numerical limitations and convergence behavior.

Do not represent ray tracing as a complete substitute for wave optics.

---

# PART II — INVERSE OPTICAL DESIGN

## 4. General-purpose inverse-design solver

Implement an inverse optical design capability.

The user should be able to define a desired optical outcome and ask RESONANT to calculate an optical surface that produces it.

Support targets represented as:

- Text.
- Binary images.
- Grayscale images.
- Color images.
- Vector geometry.
- Geometric distributions.
- Multiple focal points.
- Spatial intensity maps.
- Three-dimensional target distributions where supported.

The solver should support both refractive and reflective designs.

### General optimization workflow

1. Define the target optical distribution.
2. Define the source.
3. Define the optical material.
4. Define the initial optical geometry.
5. Generate an initial ray distribution.
6. Establish the mapping between optical surface and target.
7. Calculate the forward optical result.
8. Measure the difference from the desired result.
9. Update the optical geometry.
10. Repeat until convergence or a stopping condition.
11. Run a final forward simulation.
12. Produce a quantitative optimization report.

Investigate established computational methods including:
- Optimal transport.
- Mass transport.
- Gradient-based optimization.
- Surface reconstruction.
- Numerical ray mapping.
- Regularized inverse problems.

Use conservation of optical energy as a fundamental constraint.

The optimizer must not generate arbitrary geometry merely because it produces a visually attractive result.

### Optimization objectives

Support configurable weighting of:

- Image similarity.
- Intensity distribution.
- Contrast.
- Optical efficiency.
- Surface smoothness.
- Maximum surface slope.
- Maximum deformation.
- Numerical stability.

For this initiative, establish the software interfaces for manufacturing constraints but do not implement a full fabrication-planning system.

### Optimization reporting

Every inverse-design operation should provide:

- Target image or distribution.
- Initial optical geometry.
- Final optical geometry.
- Initial forward-simulation result.
- Final forward-simulation result.
- Error metrics.
- Convergence history.
- Ray count.
- Sampling resolution.
- Energy accounting.
- Known limitations.

---

# PART III — THE EIGHT DEMONSTRATIONS

# DEMONSTRATION A — REFRACTIVE TYPOGRAPHY

## 5. Sculpting words with transparent optical surfaces

### Objective

Demonstrate that RESONANT can calculate a transparent optical surface that redirects light into readable text on a projection surface.

This is the foundational Rayform-inspired demonstration.

### Scene configuration

Optical element:
- Material: PMMA.
- Rectangular transparent plate.
- Approximately 100 × 100 mm.
- Approximately 5 mm base thickness.
- One freeform refractive surface.

Light source:
- Directional sunlight approximation.
- Representative wavelength: 550 nm.
- Finite angular extent.
- Configurable direction.

Projection:
- Matte white planar screen.
- Approximately 300 × 300 mm.
- Approximately 500 mm from the optical element.

Target:
- Text: RESONANT.
- Bold sans-serif font.
- High-contrast target mask.

### Required implementation

1. Convert target text into an intensity map.
2. Initialize a transparent optical plate.
3. Generate incoming ray bundles.
4. Simulate refraction through the plate.
5. Calculate the resulting irradiance distribution.
6. Run inverse optimization.
7. Generate a freeform surface.
8. Run forward validation.
9. Compare the calculated image with the intended text.

### Visualization

Show:
- The transparent plate.
- Incoming sunlight.
- Optical surface mesh.
- Refracted ray paths.
- Projection screen.
- Emerging text.
- Irradiance heatmap.
- Target-versus-result comparison.

### Interactive experiments

Allow the user to:
- Change the projected word.
- Change font and size.
- Change plate dimensions.
- Change source direction.
- Change projection distance.
- Change source angular extent.
- Recalculate the optical surface.

### Acceptance criteria

The calculated surface must produce a recognizable projection of RESONANT through actual simulated refraction.

Moving the light source must change the projection in a physically consistent way.

---

# DEMONSTRATION B — FULL GRAYSCALE IMAGE CAUSTICS

## 6. Sculpting photographs and images with light

### Objective

Demonstrate that an optical surface can reproduce more complex intensity distributions than simple text.

### Target images

Provide three selectable example targets:

1. A human portrait.
2. A RESONANT logo.
3. An abstract geometric image.

Use appropriately licensed or generated demonstration assets.

### Required physics

Implement intensity-aware inverse design.

A grayscale target must be represented as a desired spatial irradiance distribution.

The solver must redistribute incoming optical energy to reproduce the target brightness levels.

Address the physical distinction between:

- Bright target regions requiring concentrated optical power.
- Dark target regions requiring reduced optical power.
- Optical power that is diverted outside the target.

Do not assume that every target pixel can receive arbitrary independent brightness.

Respect conservation of energy and the available incoming optical power.

### Optimization

Compare:
- Binary target representation.
- Grayscale target representation.
- Different target resolutions.
- Different ray sampling densities.

Report image reconstruction accuracy.

### Visualization

Show the target image transforming into a calculated optical surface.

Then show the resulting image forming through actual simulated light redistribution.

Display:
- Target.
- Calculated irradiance.
- Difference map.
- Surface geometry.
- Ray density.
- Optimization convergence.

### Acceptance criteria

At least one complex grayscale target must be optimized and reproduced with measurable improvement over the initial geometry.

---

# DEMONSTRATION C — REFLECTIVE CAUSTIC SCULPTURE

## 7. Engineering images with reflected light

### Objective

Implement the reflective counterpart to refractive caustic design.

Use a freeform reflective surface to redistribute incoming light onto a target surface.

### Scene configuration

Create a polished metallic optical surface.

Support:
- Aluminum.
- Stainless steel.
- Gold.

Start with monochromatic illumination and then demonstrate broadband or colored illumination where the model supports it.

### Required physics

Implement:
- Surface intersection.
- Specular reflection.
- Reflection direction.
- Reflective ray redistribution.
- Reflectivity losses.
- Irradiance reconstruction.

Use the same general inverse-design architecture where applicable, but implement the appropriate reflective surface reconstruction and boundary conditions.

### Target patterns

Provide:
- A simple word.
- A geometric symbol.
- A grayscale pattern.

### Visualization

Show:
- Reflective surface geometry.
- Incoming rays.
- Reflected ray paths.
- Projection surface.
- Calculated caustic.
- Irradiance distribution.

Include a comparison between reflective and refractive approaches to the same target where practical.

### Acceptance criteria

At least one reflective geometry must produce a recognizable target pattern through forward optical simulation.

---

# DEMONSTRATION D — ANGULARLY MULTIPLEXED OPTICAL IMAGES

## 8. Different images from different illumination directions

### Objective

Demonstrate an optical structure whose output changes depending on incoming light direction.

This is a more advanced inverse-design problem.

### Example

One optical structure produces:

- RESONANT at illumination angle A.
- A geometric symbol at illumination angle B.
- A different word or pattern at illumination angle C.

### Required implementation

Create a multi-condition inverse-design solver.

The optimization must evaluate the same optical geometry under several illumination configurations.

Each illumination condition has its own target distribution.

The optimization objective should combine errors across all configured conditions.

Support:
- Multiple source directions.
- Different source positions.
- Different target images.
- Weighted optimization.
- Angular transitions.

### Visualization

Show a single optical object while the incoming light direction changes.

The projection should transition between the independently optimized target conditions.

Show the source angle and current target condition.

### Acceptance criteria

The same calculated optical geometry must be evaluated under multiple incoming light directions and demonstrate distinguishable, physically calculated outputs.

Do not fake angle-dependent behavior by swapping target textures.

Document the degree of achievable separation between output images.

---

# DEMONSTRATION E — CHROMATIC AND MULTISPECTRAL CAUSTICS

## 9. Wavelength-dependent optical behavior

### Objective

Demonstrate how different wavelengths interact with optical materials and affect projected images.

### Required physics

Implement wavelength-dependent refractive indices.

Support:
- Monochromatic illumination.
- Red, green, and blue source components.
- Configurable spectral distributions.
- Wavelength-dependent ray tracing.
- Chromatic dispersion.

Use physically grounded spectral data.

### Experiments

1. Project the same target using red, green, and blue illumination.
2. Compare image positions and sharpness.
3. Demonstrate chromatic aberration.
4. Investigate surface geometries that reduce chromatic image separation.
5. Explore wavelength-selective target distributions.

### Visualization

Use distinguishable wavelength visualization.

Show:
- Individual wavelength ray paths.
- Combined spectral result.
- Separate irradiance maps.
- Chromatic displacement.
- Spectral comparison.

### Important distinction

The initial implementation may use geometric optics with wavelength-dependent refractive properties.

Do not claim that this models diffraction, interference, or coherent color mixing.

Those require separate wave-optics models.

### Acceptance criteria

The same optical geometry must produce wavelength-dependent forward simulation results consistent with its material dispersion model.

---

# DEMONSTRATION F — MULTIPLE FOCAL POINTS AND ILLUMINATION PATTERNS

## 10. Engineering spatial light distributions

### Objective

Demonstrate that RESONANT can calculate optical structures for arbitrary illumination distributions rather than only recognizable images.

### Required targets

Provide selectable targets:

- Single focal point.
- Multiple focal points.
- Circular ring.
- Rectangular illumination.
- Linear illumination.
- Grid of illuminated points.
- Multiple separated illumination regions.

### Required implementation

Extend the inverse-design solver to support target intensity maps without requiring image or text preprocessing.

Support:
- Multiple target regions.
- Configurable target intensities.
- Independent focal locations.
- Weighted intensity distributions.
- Spatial target masks.

### Visualization

Show:
- Incoming light.
- Optical element.
- Calculated focal distribution.
- Ray paths.
- Target irradiance heatmap.
- Three-dimensional spatial representation.

### Acceptance criteria

At least three distinct target distributions must be generated through inverse design and validated through forward simulation.

---

# DEMONSTRATION G — THREE-DIMENSIONAL CAUSTIC FORMATION

## 11. Optical energy distributions in three-dimensional space

### Objective

Extend the optical simulation beyond a single projection plane.

Investigate how optical surfaces can produce controlled light concentrations at different positions in space.

### Required implementation

Represent target distributions in three dimensions.

Support:
- Multiple spatial target regions.
- Volumetric sampling.
- Three-dimensional ray density.
- Spatial irradiance estimation.
- Configurable target volumes.

Implement a suitable volumetric representation.

Investigate voxel grids, spatial density fields, and adaptive sampling.

Distinguish optical energy density from irradiance at a surface. Use physically appropriate quantities for each visualization.

### Example targets

1. Multiple spatially separated focal regions.
2. A line of concentrated illumination.
3. A curved spatial arrangement of focal points.
4. Multiple depth planes with separate target distributions.

### Visualization

Provide:
- Three-dimensional ray paths.
- Spatial energy distribution.
- Volumetric density rendering.
- Slices through the calculated distribution.
- Target-versus-result comparison.

### Scientific limitations

A ray-density concentration in a volume is not automatically a stable three-dimensional image.

Clearly document the physical meaning of the modeled distribution.

Do not claim volumetric image formation where the model only demonstrates ray concentration.

### Acceptance criteria

At least one non-planar spatial target must be represented and evaluated using the three-dimensional optical simulation.

---

# DEMONSTRATION H — PRECISION BEAM SHAPING

## 12. Transforming light into engineered illumination fields

### Objective

Demonstrate that RESONANT can calculate optical elements that transform an incoming beam into prescribed illumination distributions.

This demonstration should emphasize practical engineering applications.

### Target configurations

Provide:
- Uniform rectangular illumination.
- Uniform circular illumination.
- Ring-shaped illumination.
- Line illumination.
- Multiple uniform illumination regions.
- Custom intensity distributions.

### Required implementation

Support:
- Beam geometry.
- Beam divergence.
- Source intensity distribution.
- Optical surface optimization.
- Target uniformity analysis.
- Energy efficiency analysis.

Allow the user to compare an unmodified beam against the optimized output.

### Quantitative metrics

Calculate:
- Mean target irradiance.
- Irradiance uniformity.
- RMS deviation.
- Maximum deviation.
- Optical efficiency.
- Power outside the target region.

### Visualization

Show:
- Incoming beam.
- Optical element.
- Output beam.
- Target illumination.
- Two-dimensional intensity map.
- Three-dimensional ray visualization.

### Acceptance criteria

At least three different illumination distributions must be generated and evaluated using actual forward simulation.

---

# PART IV — CROSS-DEMONSTRATION PHYSICS AND ANALYSIS

## 13. Shared quantitative analysis

All eight demonstrations must share common analysis capabilities.

Implement:

### Energy analysis

Track:
- Incident optical power.
- Reflected power.
- Transmitted power.
- Absorbed power.
- Power reaching the target.
- Power outside the target.

Account for numerical sampling and modeled losses.

### Image analysis

Where appropriate, calculate:
- Normalized image similarity.
- RMS error.
- Contrast ratio.
- Spatial resolution.
- Target uniformity.
- Peak intensity.
- Mean intensity.

Use metrics appropriate to the particular demonstration rather than forcing every phenomenon into an image-comparison metric.

### Sensitivity analysis

Allow users to investigate the effects of:

- Source direction.
- Source angular extent.
- Source position.
- Projection distance.
- Optical geometry.
- Refractive index.
- Wavelength.
- Ray sampling density.

### Comparative analysis

Where applicable, compare:
- Refractive versus reflective.
- Binary versus grayscale.
- Single-condition versus multi-condition.
- Monochromatic versus multispectral.
- Initial versus optimized geometry.

Use consistent visual scales when comparing intensity maps.

---

# PART V — VISUALIZATION AND GUI

## 14. Optical Engineering workspace

Integrate an Optical Engineering workspace into the existing RESONANT GUI.

It must provide:

### Scene editor

- Optical objects.
- Light sources.
- Target surfaces.
- Ray bundles.
- Materials.
- Scene configuration.

### Target editor

- Text entry.
- Image import.
- SVG import.
- Geometric target generation.
- Intensity editing.
- Multiple target conditions.
- Spatial target definitions.

### Optical design editor

- Surface geometry.
- Optical material.
- Source configuration.
- Target distance.
- Target orientation.
- Sampling resolution.

### Solver controls

- Start optimization.
- Cancel optimization.
- Configure iterations.
- Configure resolution.
- Display progress.
- Show convergence.
- Run forward validation.

### Visualization modes

Provide:
1. Engineering view.
2. Ray-path view.
3. Surface geometry view.
4. Irradiance heatmap.
5. Volumetric view.
6. Cinematic presentation view.

The GUI must operate through the existing application service architecture.

Do not put optical physics calculations directly into GUI classes.

---

# PART VI — DEMO STUDIO INTEGRATION

## 15. Create eight independent, reproducible demonstrations

Each demonstration must be available as a separate Demo Studio entry.

Each entry must contain:

- Demo description.
- Scientific objective.
- Scene configuration.
- Initial geometry.
- Light-source configuration.
- Target configuration.
- Material configuration.
- Simulation settings.
- Expected outputs.
- Analysis metrics.
- Interactive controls.

Each demonstration must be independently executable.

Use reproducible configurations rather than hidden state or hardcoded results.

Allow the user to restore the original demonstration configuration.

Where inverse optimization is required, preserve the ability to rerun it.

Cache results only when the cache can be reliably invalidated by configuration changes.

The same demonstration should be runnable through the GUI and supported automation/API pathways.

---

# PART VII — MULTI-DEMONSTRATION VIDEO

## 16. Produce the flagship video

Create one cohesive presentation:

**SCULPTING LIGHT — Eight Optical Experiments in RESONANT**

Target specifications:
- 1920 × 1080.
- 16:9.
- 30 FPS.
- Approximately 3–4 minutes.
- MP4/H.264.

Use the actual RESONANT simulation output.

Do not create fake optical effects by compositing words or images onto screens.

### Storyboard

**Opening — 0:00–0:15**

Show a transparent plate illuminated by light.

The word RESONANT forms on a projection surface.

Title:

SCULPTING LIGHT

Subtitle:

Eight Computational Optics Experiments

**Experiment 1 — 0:15–0:40**

Refractive typography.

Show inverse optimization, surface deformation, ray paths, and projected text.

**Experiment 2 — 0:40–1:05**

Grayscale image projection.

Show a portrait or logo forming through redistributed light.

**Experiment 3 — 1:05–1:30**

Reflective caustics.

Show the reflective surface and projected pattern.

**Experiment 4 — 1:30–1:55**

Angularly multiplexed optical images.

Move the light source and show the same optical geometry producing different results.

**Experiment 5 — 1:55–2:20**

Chromatic caustics.

Show different wavelengths and their resulting optical distributions.

**Experiment 6 — 2:20–2:45**

Multiple focal points and illumination patterns.

Show the optical element creating several distinct light distributions.

**Experiment 7 — 2:45–3:10**

Three-dimensional caustics.

Show spatial ray concentration and volumetric visualization.

**Experiment 8 — 3:10–3:35**

Precision beam shaping.

Show a beam transformed into a uniform or custom illumination distribution.

**Closing — 3:35–3:50**

Show all eight phenomena in a short montage.

Conclude:

RESONANT

Engineering the Geometry of Light.

### Video requirements

The video must:
- Use actual simulation data.
- Use actual calculated optical geometry.
- Include camera animations.
- Include meaningful transitions.
- Include concise engineering labels.
- Display the intended target alongside calculated results where useful.
- Distinguish forward simulation from inverse design.
- Avoid unsupported claims about physical manufacturing.

For demonstrations that are not yet fully implemented, do not substitute a conceptual animation and present it as a completed simulation.

A partially implemented demonstration must be clearly identified as such.

The video-generation process must be reproducible.

---

# PART VIII — API AND AUTOMATION

## 17. Protobuf integration

Expose the optical engine through the existing protobuf service architecture.

Support appropriate operations for:

- Creating optical scenes.
- Configuring sources.
- Configuring materials.
- Creating optical surfaces.
- Defining target distributions.
- Running forward simulations.
- Running inverse optimization.
- Retrieving solver progress.
- Retrieving optical results.
- Retrieving irradiance maps.
- Retrieving calculated geometry.
- Running sensitivity analysis.
- Running comparative analysis.
- Exporting simulation data.

All eight demonstration configurations should be accessible through the same application-level service architecture.

GUI operations should use the same underlying services.

Ensure all major operations can be automated through the existing RESONANT automation architecture.

Do not create separate demonstration-only computation pathways.

---

# PART IX — SCIENTIFIC DOCUMENTATION

## 18. Permanent computational optics documentation

Create a dedicated documentation section.

Include:

1. Geometric optics.
2. Ray tracing.
3. Reflection.
4. Refraction.
5. Fresnel equations.
6. Caustic formation.
7. Computational caustics.
8. Inverse optical design.
9. Optimal transport.
10. Irradiance reconstruction.
11. Chromatic dispersion.
12. Multi-condition optimization.
13. Three-dimensional ray distributions.
14. Beam shaping.
15. Numerical accuracy.
16. Simulation limitations.

Include relevant scientific literature.

Investigate the following starting references:

- High-contrast Computational Caustic Design, SIGGRAPH 2014.
- Controlling Caustics.
- Computational caustics research from EPFL's Computer Graphics and Geometry Laboratory.
- Established optical ray-tracing and non-imaging optics literature.
- Classical beam-shaping and optical design research.

Use actual scientific publications and reliable references.

Clearly distinguish:
- Established physics.
- Published numerical methods.
- RESONANT-specific algorithms.
- Experimental or exploratory functionality.

Document assumptions and equations.

---

# PART X — TESTING AND VALIDATION

## 19. Fundamental optical physics tests

Test:
- Snell's law.
- Reflection angles.
- Total internal reflection.
- Fresnel coefficients.
- Energy accounting.
- Flat-plate transmission.
- Material dispersion.
- Ray-surface intersection.
- Target irradiance accumulation.

## 20. Demonstration-specific tests

A:
- Recognizable text target.
- Successful inverse optimization.
- Forward validation.
- Illumination-angle sensitivity.

B:
- Grayscale target.
- Multiple intensity levels.
- Image reconstruction improvement.
- Energy conservation.

C:
- Reflective geometry.
- Specular reflection.
- Recognizable projected pattern.
- Energy accounting.

D:
- Multiple illumination conditions.
- One shared geometry.
- Distinguishable output patterns.
- Multi-condition optimization.

E:
- Wavelength-dependent refractive behavior.
- Chromatic displacement.
- Spectral irradiance outputs.

F:
- Multiple focal locations.
- Ring distribution.
- Rectangular or linear distribution.

G:
- Three-dimensional ray distribution.
- Volumetric sampling.
- Spatial target evaluation.

H:
- Uniform rectangular beam.
- Circular or ring beam.
- Multiple illumination patterns.
- Uniformity analysis.

Test performance and numerical convergence.

Include regression tests for existing RESONANT capabilities.

---

# PART XI — PERFORMANCE

## 21. Progressive simulation fidelity

Implement configurable simulation fidelity.

Provide:

**Preview**
- Low ray count.
- Fast feedback.
- Reduced target resolution.

**Standard**
- Moderate ray count.
- Interactive experimentation.
- Normal optimization.

**High fidelity**
- Higher ray count.
- Improved irradiance reconstruction.
- Final optimization and validation.

Support:
- Cancellation.
- Progress reporting.
- Background execution.
- Parallel processing where practical.
- GPU acceleration where justified.

Do not silently compromise physics to obtain a faster result.

---

# PART XII — IMPLEMENTATION STRATEGY

## 22. Implement in coherent phases

Do not attempt to implement all eight demonstrations independently.

### Phase 1 — Core optical engine

Implement:
- Materials.
- Sources.
- Rays.
- Reflection.
- Refraction.
- Target surfaces.
- Irradiance.
- Energy accounting.

Validate fundamental physics.

### Phase 2 — Refractive and reflective inverse design

Implement:
- General target representation.
- Refractive caustic solver.
- Reflective caustic solver.
- Forward validation.
- Optimization reporting.

Complete demonstrations A, B, and C.

### Phase 3 — Multi-condition and spectral optics

Implement:
- Multiple source configurations.
- Multi-condition inverse optimization.
- Wavelength-dependent materials.
- Multispectral simulation.

Complete demonstrations D and E.

### Phase 4 — Spatial distributions and beam shaping

Implement:
- Multiple focal targets.
- Arbitrary intensity distributions.
- Three-dimensional spatial representation.
- Beam uniformity analysis.

Complete demonstrations F, G, and H.

### Phase 5 — GUI and Demo Studio

Integrate all eight demonstrations.

Implement interactive scene editing and reproducible configurations.

### Phase 6 — Flagship video

Produce the complete eight-demonstration presentation using actual simulation outputs.

### Phase 7 — Verification and completion

Complete:
- Regression tests.
- Numerical validation.
- Performance testing.
- Documentation.
- API verification.
- Demo verification.
- Video verification.

Maintain working functionality throughout implementation.

Do not leave the project in a state where a later phase invalidates earlier demonstrations.

---

# PART XIII — COMPLETION CRITERIA

## 23. Definition of done

The initiative is complete when:

1. A reusable computational optics engine is integrated into RESONANT.
2. Refractive ray tracing works.
3. Reflective ray tracing works.
4. Optical materials are implemented.
5. Source models are implemented.
6. Target irradiance calculation works.
7. Inverse optical design works for supported target types.
8. All eight demonstration configurations exist.
9. All eight demonstrations are independently executable.
10. Demonstrations A, B, and C have validated inverse-design workflows.
11. Demonstration D evaluates one shared geometry under multiple illumination conditions.
12. Demonstration E models wavelength-dependent optical behavior.
13. Demonstration F calculates multiple focal and illumination distributions.
14. Demonstration G evaluates three-dimensional spatial optical distributions.
15. Demonstration H calculates and evaluates beam-shaping distributions.
16. The Optical Engineering workspace is operational.
17. Protobuf operations support the implemented capabilities.
18. GUI and automation use the same underlying services.
19. Quantitative analysis is available.
20. The flagship video is generated from real simulation output.
21. Scientific documentation is complete.
22. Automated tests pass.
23. Existing functionality remains intact.
24. All applicable project audit and completion gates pass.

For any capability that cannot be implemented to the required physical standard, document the limitation explicitly. Do not substitute a fake simulation merely to satisfy a demonstration checklist.

Record architectural decisions in appropriate ADRs.

Create the appropriate work items and verification evidence.

Follow existing repository conventions for commits, pushes, and completion records.

---

# FINAL DESIGN PRINCIPLE

The eight demonstrations are not eight unrelated graphics experiments.

They are eight different tests of one underlying engineering philosophy:

**Geometry can be deliberately engineered to control the behavior and spatial distribution of energy.**

RESONANT should allow us to specify what light should do, calculate the geometry that makes it happen, simulate the result, and understand the physical limitations of the design.

The result should be a reusable computational optics capability, not a collection of impressive visual effects.

**RESONANT — Engineering the Geometry of Light.**

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement, ability to, must use, objective
  - evidence: 'Implement' [head]; 'ability to' [head]; 'objective' [head]; 'must use' [head]; 'ability to' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: The owner pasted this prompt on 2026-12-06 at about 16:49 UTC with "add this prompt and execute". This umbrella request holds the whole prompt; its own scope is PART I (the audit, the architecture and implementation plan, the ADR and the requirements) and PART XIII (the definition of done is checked by the last phase). The prompt's PART XII phases are recorded as their own requests, in its order: Phase 1 core optical engine; Phase 2 inverse design and demonstrations A-C; Phase 3 D-E; Phase 4 F-H

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

The owner pasted this prompt on 2026-12-06 at about 16:49 UTC with "add this prompt and execute". This umbrella request holds the whole prompt; its own scope is PART I (the audit, the architecture and implementation plan, the ADR and the requirements) and PART XIII (the definition of done is checked by the last phase). The prompt's PART XII phases are recorded as their own requests, in its order: Phase 1 core optical engine; Phase 2 inverse design and demonstrations A-C; Phase 3 D-E; Phase 4 F-H; PART VIII the automation API; Phase 5 the Optical Engineering workspace and Demo Studio; PART IX the scientific documentation; Phase 6 the flagship video; Phase 7 verification. The prompt's demonstrations A-H are new optics demonstrations, not the existing Demo Studio demonstrations A-H.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000280
- Evidence: pending
