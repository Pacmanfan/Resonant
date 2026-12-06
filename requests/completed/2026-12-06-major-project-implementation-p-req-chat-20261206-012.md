# Request: # MAJOR PROJECT IMPLEMENTATION PROMPT
# LUMAFORGE — STANDALONE COMPUTATIONAL OPT

**Request ID:** REQ-CHAT-20261206-012
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:17:02-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # MAJOR PROJECT IMPLEMENTATION PROMPT
# LUMAFORGE — STANDALONE COMPUTATIONAL OPTICS APPLICATION
## A RESONANT Ecosystem Application
### Shape Light. Create Form.

---

# 1. MISSION

Create **LumaForge**, a standalone application within the RESONANT ecosystem dedicated to computational optical design, image and pattern projection, inverse optical engineering, simulation, and physical geometry generation.

LumaForge allows a user to describe a desired optical result and calculate the physical optical assembly that can produce it.

The user should be able to:

1. Upload an image, enter text, or create a pattern.
2. Choose the desired projection behavior.
3. Select a light source, such as sunlight, laser, flashlight, LED, or ambient illumination.
4. Define where the light should be projected and at what distance.
5. Select an optical material or use a predefined material.
6. Have LumaForge calculate an optical geometry.
7. Simulate the resulting optical behavior.
8. Compare the actual predicted projection against the intended target.
9. Refine and optimize the design.
10. Generate physical geometry suitable for either direct negative-mold printing or positive-master-then-mold fabrication.

The application must be approachable to someone without an optics background while providing a serious scientific and engineering environment underneath.

**This is not a conventional lens-design application with a complicated professional interface. It is a guided optical creation tool backed by a sophisticated computational optics engine.**

The initial user experience should be simple, visually engaging, and guided. Advanced optical parameters, optimization controls, scientific diagnostics, and engineering settings should exist but remain hidden or minimized until requested.

---

# 2. PRODUCT IDENTITY AND ARCHITECTURE

## 2.1 Application name

**LumaForge**

Full identity:

**LumaForge — Computational Optical Design by RESONANT**

Tagline:

**Shape Light. Create Form.**

The application should have its own visual identity consistent with the RESONANT ecosystem.

Do not make the application appear to be a generic RESONANT module or a dialog inside the existing application.

It must feel like a purpose-built product.

## 2.2 Standalone application requirement

LumaForge must be its own application.

It should have:

- Its own executable/application entry point.
- Its own main window.
- Its own application lifecycle.
- Its own user preferences.
- Its own project management.
- Its own guided workflow.
- Its own example library.
- Its own application documentation.
- Its own application branding.
- Its own independent launch experience.

It must be possible to launch LumaForge without opening the main RESONANT application.

However, LumaForge is part of the RESONANT ecosystem and should reuse appropriate existing RESONANT libraries.

## 2.3 Shared library architecture

Audit the existing RESONANT codebase before designing the integration.

Identify reusable capabilities including:

- Optical and electromagnetic simulation infrastructure.
- Geometry and mesh representations.
- Material definitions.
- Field and ray visualization.
- OpenGL rendering.
- Numerical optimization.
- Image processing.
- Scientific data structures.
- Project packaging.
- Serialization.
- Protobuf APIs.
- Automation interfaces.
- Logging and diagnostics.
- Existing GUI components and design systems.
- Demo Studio infrastructure where reusable.

Reuse existing libraries instead of creating competing implementations.

Do not fork or duplicate RESONANT functionality unnecessarily.

LumaForge should have a clear application layer that consumes shared scientific and engineering libraries through well-defined interfaces.

If existing RESONANT functionality is insufficient, extend it through reusable interfaces rather than introducing LumaForge-specific hacks into unrelated components.

The architecture should support future applications in the RESONANT ecosystem.

## 2.4 Independent application, shared ecosystem

Maintain clear boundaries:

**LumaForge owns:**
- User workflows.
- Optical design projects.
- Optical assembly editing.
- Guided design experiences.
- Optical-specific presets and examples.
- Application preferences.
- Optical project management.
- Optical geometry generation workflows.

**RESONANT shared libraries own:**
- Reusable simulation infrastructure.
- Common geometry and material infrastructure.
- Numerical and optimization services.
- Shared rendering infrastructure.
- Common serialization and messaging facilities.
- Reusable scientific algorithms.

Document the integration boundaries.

Avoid circular dependencies between LumaForge and RESONANT libraries.

---

# 3. PRODUCT DESIGN PHILOSOPHY

This section is critical.

The application must be designed around ease of use, not around exposing every available engineering parameter.

A novice should be able to create a basic optical design without understanding:

- Refractive index.
- Snell's law.
- Fresnel equations.
- Ray mapping.
- Caustics.
- Optimization algorithms.
- Mesh topology.
- Irradiance distributions.

The application should handle these concepts automatically where possible.

## 3.1 Progressive disclosure

Use progressive disclosure throughout the application.

Default experience:

- Simple language.
- Guided workflow.
- Sensible defaults.
- Visual previews.
- Minimal technical controls.
- Clear next steps.
- Helpful explanations.
- Automatic parameter selection where appropriate.

Advanced experience:

- Detailed optical properties.
- Custom source distributions.
- Material dispersion.
- Ray counts.
- Solver selection.
- Optimization weights.
- Mesh resolution.
- Surface constraints.
- Numerical convergence.
- Energy analysis.
- Sensitivity analysis.
- Advanced export settings.

Advanced controls should be hidden behind clearly labeled expandable sections, settings panels, or an Advanced Mode.

Do not clutter the initial workspace with dozens of controls.

## 3.2 Avoid unnecessary modes

The user should not have to choose between numerous engineering modes just to begin.

The application should present a straightforward primary workflow:

1. What do you want to create?
2. What should illuminate it?
3. Where should the light go?
4. Calculate the optical design.
5. Preview and refine.
6. Prepare the physical geometry.

Advanced functionality should be accessible within these steps.

## 3.3 Explain technical decisions

When the application makes an automatic decision, it should be possible to understand why.

Examples:

- "We selected a refractive optical element because your target is a projected image."
- "Your selected flashlight has a relatively wide beam. This may reduce image contrast."
- "The current projection distance is likely to produce a slightly blurred result with sunlight."
- "This design requires a more complex surface to reproduce the grayscale target."
- "Your selected material has no measured dispersion data. Published or estimated values are being used."

Provide short explanations, with optional expandable technical details.

Never silently substitute an approximate physical model for a more accurate one without indicating the limitation.

---

# 4. MAIN APPLICATION EXPERIENCE

Create a dedicated, polished main window.

The home screen should immediately communicate what LumaForge does.

## 4.1 Home screen

The home screen should provide three primary actions:

**Create a design**

Start a new optical design from text, an image, a pattern, or a custom target.

**Explore examples**

Browse included, fully functional optical designs that users can inspect, simulate, modify, and save as their own projects.

**Open a project**

Continue an existing optical design.

Also provide:

- Recent projects.
- Example gallery.
- Short introduction.
- Application version.
- Access to settings.
- Access to documentation.

Use a visually attractive optical theme.

The interface should demonstrate the relationship between light, geometry, and projected patterns.

Avoid making the home screen look like an engineering control panel.

## 4.2 Guided workflow

The primary workflow should be organized into six stages.

### Stage 1 — Create your target

The user can:

- Upload PNG.
- Upload JPEG.
- Upload SVG.
- Enter text.
- Choose a predefined pattern.
- Create a simple geometric target.
- Import an existing grayscale image.

Image processing controls:

- Crop.
- Resize.
- Rotate.
- Invert.
- Brightness.
- Contrast.
- Gamma.
- Threshold.
- Grayscale conversion.
- Aspect ratio.
- Target dimensions.

Support two principal target types:

**Black-and-white**

Binary target with dark and bright regions.

**Grayscale**

Continuous intensity target representing desired relative irradiance.

Do not limit targets to photographs.

Support logos, symbols, typography, geometric patterns, gradients, and custom target definitions.

Provide a clear preview of the processed target.

### Stage 2 — Choose your light source

Provide simple source presets:

- Sunlight.
- Laser.
- Flashlight.
- White LED.
- Ambient light.
- Custom source.

Each preset should provide reasonable defaults.

The user should be able to change simple properties such as:

- Light color.
- Brightness or power.
- Direction.
- Distance.
- Beam size or spread.

Advanced controls should expose:

- Source emitting area.
- Angular distribution.
- Spectral distribution.
- Wavelength.
- Bandwidth.
- Divergence.
- Coherence metadata.
- Polarization metadata.
- Source geometry.
- Spatial and angular intensity distribution.

The application must model the physical distinctions between sources.

Do not assume that all light sources can produce equivalent optical results.

Support multiple sources in the underlying data model, even if the initial guided workflow defaults to one source.

### Stage 3 — Choose the projection

Provide intuitive projection presets:

- Image onto a flat screen.
- Image onto a curved surface.
- Image onto a custom 3D surface.
- Circular or rectangular beam.
- Ring or line.
- Multiple focal regions.
- Custom illumination pattern.
- Reflective projection.

The user should define:

- Projection distance.
- Desired image size.
- Projection surface.
- Target orientation.
- Target position.

For a simple first-time workflow, offer a distance and projected-size control with sensible defaults.

Advanced mode should allow full projection-plane geometry, surface meshes, orientation, and spatial positioning.

The same target should be reusable with different projection configurations.

### Stage 4 — Choose the optical design

Default users should not have to select an optical architecture manually.

LumaForge should recommend an appropriate configuration.

Initial supported designs:

- Single-surface freeform refractive optic.
- Two-sided freeform refractive optic.
- Compound optical assembly.
- Reflective optic.
- Multi-component optical assembly.

Start with a single optical element as the default, but make the design data model capable of representing complete optical assemblies.

An assembly can contain:

- Multiple components.
- Multiple surfaces per component.
- Different materials.
- Relative positioning.
- Reflective surfaces.
- Refractive surfaces.
- Apertures and stops.
- Future coatings and optical structures.

Advanced users should be able to expand the assembly and inspect individual components.

### Stage 5 — Calculate and preview

The application should guide the user through the calculation.

Show:

- Design progress.
- Current optimization stage.
- Estimated remaining work where meaningful.
- Preliminary geometry.
- Actual simulated projection.
- Target-versus-result comparison.

Do not display a decorative animation and claim that an optical calculation has completed.

The calculation must use the actual optical simulation and inverse-design infrastructure.

When optimization completes, display:

- The calculated optical object.
- The predicted projection.
- A quality summary.
- Any limitations.
- Suggested improvements.

### Stage 6 — Prepare your physical object

The user selects one of two fabrication workflows.

**Workflow 1: Direct negative mold**

1. Generate the negative mold geometry.
2. Add necessary mold structure.
3. Validate the mold mesh.
4. Export the printable geometry.

**Workflow 2: Positive master and secondary mold**

1. Generate positive master geometry.
2. Prepare the master for the chosen mold workflow.
3. Generate any necessary mold geometry or reference geometry.
4. Validate and export the geometry.

The optical design remains authoritative.

Manufacturing geometry must always be derived from the optical geometry.

Provide an export summary and warnings about geometric and optical surface quality.

Physical manufacturing is not the primary focus of this implementation. The application should generate geometry and support the two workflows, but detailed manufacturing process engineering, procurement, and physical laboratory procedures are separate future work.

---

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

---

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

---

# 7. TARGET PROCESSING AND IMAGE QUALITY

Implement a dedicated target-processing subsystem.

A target should be represented as a desired optical distribution, not simply a bitmap.

Support:

- Binary target.
- Grayscale target.
- Multiple target regions.
- Image masks.
- Geometric patterns.
- Text outlines.
- Custom mathematical distributions.
- Spatial targets.

Support image normalization and configurable intensity mapping.

For grayscale targets, account for energy conservation and physically achievable irradiance distributions.

Do not assume arbitrary grayscale values can be reproduced perfectly by a passive optic.

Provide an achievable-target assessment.

When a target is physically unrealistic, explain why and offer reasonable adjustments.

Possible adjustments include:

- Increasing optical aperture.
- Changing projection distance.
- Changing source.
- Changing material.
- Simplifying the target.
- Reducing target resolution.
- Changing contrast.

---

# 8. DESIGN OPTIMIZATION

The inverse-design system must support multiple objectives.

Initial optimization objectives:

- Image similarity.
- Contrast.
- Edge sharpness.
- Irradiance accuracy.
- Energy efficiency.
- Target coverage.
- Surface smoothness.
- Geometric complexity.

Future objectives:

- Minimum thickness.
- Minimum number of components.
- Robustness to alignment.
- Robustness to source variation.
- Manufacturing tolerance.
- Multi-wavelength performance.
- Multi-source performance.

Allow optimization weights to be adjusted in advanced settings.

The normal user should see a few understandable choices:

- Best image quality.
- Best brightness.
- Simplest optical object.
- Balanced design.

Advanced users can control individual objective weights.

Do not force every design to use the same optimization algorithm.

Create an extensible optimizer interface supporting future gradient-based, evolutionary, stochastic, adjoint, and hybrid methods as appropriate.

The physics engine and optimization algorithms must remain separate.

---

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

---

# 10. ADVANCED SETTINGS AND EXPERT CONTROLS

All advanced controls should be accessible without cluttering the default workflow.

Create dedicated expandable sections.

Potential sections:

**Source Settings**
- Detailed source geometry.
- Angular distribution.
- Spectral distribution.
- Divergence.
- Polarization.
- Coherence metadata.

**Material Settings**
- Refractive index.
- Dispersion model.
- Absorption.
- Transmission.
- Custom material data.

**Solver Settings**
- Algorithm.
- Iteration limits.
- Convergence tolerance.
- Optimization weights.
- Regularization.
- Ray count.
- Sampling strategy.

**Geometry Settings**
- Surface representation.
- Mesh density.
- Boundary constraints.
- Thickness.
- Curvature constraints.
- Component count.

**Simulation Settings**
- Resolution.
- Ray count.
- Spectral sampling.
- Source sampling.
- Accuracy level.
- CPU/GPU selection.

**Fabrication Geometry**
- Mold workflow.
- Geometry resolution.
- Offsets.
- Registration features.
- Export formats.

Provide sensible defaults for every section.

Remember that an advanced feature being implemented does not mean it should be visible by default.

---

# 11. INCLUDED EXAMPLE LIBRARY

The application must ship with at least FIVE complete, pre-generated optical design examples.

These are not screenshots or static illustrations.

Each example must contain:

- A saved optical project.
- A target definition.
- A source definition.
- Material definitions.
- Optical assembly geometry.
- Projection configuration.
- Simulation results.
- Quality metrics.
- A descriptive explanation.
- Instructions for exploring and modifying it.

Examples should be immediately openable and reproducible.

Provide an Explore Examples gallery on the home screen.

Each example should have:

- Thumbnail.
- Name.
- Description.
- Difficulty.
- Light source.
- Optical type.
- What the user can learn.

Include the following eight examples if feasible. At minimum, complete the first five.

## Example 1 — Light Writes a Word

**Category:** Refractive image projection.

Create a transparent freeform optical object that projects a bold word onto a flat screen.

Use a simple, high-contrast text target.

Demonstrate:

- Text-to-target conversion.
- Inverse optical design.
- Forward simulation.
- Projection distance.
- Image quality.
- Geometry inspection.

Allow users to change the text and recalculate the design.

This is the flagship introductory example.

## Example 2 — A Picture Made of Light

**Category:** Grayscale projection.

Create an optical assembly designed to reproduce a grayscale image.

Demonstrate:

- Grayscale target processing.
- Irradiance redistribution.
- Energy constraints.
- Image similarity.
- Contrast and sharpness.
- Limitations of passive optics.

Allow the user to replace the image and explore how target complexity affects the solution.

## Example 3 — The Solar Signature

**Category:** Sunlight and refractive caustics.

Create an optic that produces a recognizable image or symbol when illuminated by sunlight.

Demonstrate:

- Extended solar source modeling.
- Source direction.
- Projection distance.
- Angular source effects.
- Image blur and contrast.
- Sensitivity to sun position.

Allow the user to change solar incidence and observe the projection.

## Example 4 — Laser Light Sculptor

**Category:** Laser beam shaping.

Create an optical assembly that shapes a laser beam into a ring, rectangle, or other geometric distribution.

Demonstrate:

- Wavelength selection.
- Beam diameter.
- Divergence.
- Optical surfaces.
- Irradiance distribution.
- Beam-shaping objectives.

Clearly indicate that the initial geometric-optics simulation does not calculate diffraction or interference patterns.

## Example 5 — The Reflective Signature

**Category:** Reflective optical design.

Create a reflective surface that redistributes incident light into a recognizable pattern on a target surface.

Demonstrate:

- Reflective surface modeling.
- Surface geometry.
- Incident direction.
- Ray reflection.
- Target irradiance.
- Inverse design.

Allow users to change the target and source direction.

## Example 6 — One Object, Two Images

**Category:** Angle-dependent projection.

Create one optical assembly that produces different patterns under different illumination directions.

The same geometry must be used for every illumination condition.

Demonstrate multi-condition optimization.

Do not substitute separate geometry or textures for the different projections.

## Example 7 — Chromatic Light

**Category:** Spectral behavior.

Create an optic demonstrating wavelength-dependent refraction.

Show how different wavelengths produce different spatial distributions.

Demonstrate dispersion and spectral sampling.

Clearly distinguish geometric spectral dispersion from diffraction and interference.

## Example 8 — Many Places at Once

**Category:** Multiple focal regions.

Create an optical assembly that produces several separate illuminated regions or focal patterns.

Demonstrate multi-target optimization and energy distribution.

Include a visualization of the spatial optical distribution.

Do not claim a stable volumetric image where the simulation only establishes ray density or focal concentration.

## Example library requirements

Users must be able to:

- Open an example.
- Inspect its parameters.
- Inspect the optical assembly.
- Run its simulation.
- Change the source.
- Change the target.
- Change projection distance.
- Change material.
- Recalculate.
- Save a modified copy.

Protect the original examples from accidental modification.

Examples should also serve as automated regression tests for the optical engine.

---

# 12. PHYSICAL GEOMETRY GENERATION

Implement the geometry generation system as a separate subsystem.

It consumes a validated optical assembly and generates derived physical geometry.

Support both workflows.

## Workflow A — Direct negative mold

Generate a negative representation of the optical geometry.

Provide:

- Mold cavity geometry.
- Mold base.
- Optional walls.
- Alignment features.
- Registration geometry.
- Pouring and venting provisions.
- Mesh validation.
- Export.

## Workflow B — Positive master followed by mold

Generate:

- Positive master geometry.
- Optional master support geometry.
- Reference geometry for secondary mold creation.
- Optional registration features.
- Mesh validation.
- Export.

Keep the physical optical surface geometrically traceable to the authoritative optical design.

Do not introduce unreported changes to the optical surface during mold generation.

Provide warnings for:

- Open meshes.
- Non-manifold geometry.
- Self-intersections.
- Excessive mesh density.
- Insufficient geometric resolution.
- Unsupported surface geometry.
- Potentially problematic mold features.

Clearly distinguish geometric quality from expected optical surface quality.

A valid STL is not necessarily an optically adequate surface.

Support export formats appropriate to the geometry backend, including STL, 3MF, OBJ, PLY, and STEP where supported.

---

# 13. DESIGN HISTORY, PROJECTS, AND REPRODUCIBILITY

LumaForge projects must be first-class, self-contained design artifacts.

A project should preserve:

- Target image.
- Processed target.
- Source definitions.
- Material definitions.
- Optical assembly.
- Projection configuration.
- Solver settings.
- Optimization history.
- Simulation results.
- Quality metrics.
- Geometry exports.
- Design revisions.
- Notes and observations.

Use a versioned project schema.

Support project migration where the schema evolves.

Provide:

- Save.
- Save As.
- Duplicate.
- Import.
- Export.
- Revert to prior revision.
- Compare revisions.

Use a self-contained package format consistent with RESONANT's existing ZIP packaging conventions where appropriate.

A project must be reproducible.

Record relevant software, algorithm, solver, and material-data versions.

Allow a user to rerun an old design and compare its new result with the stored result.

Do not make the GUI session state the sole source of design information.

---

# 14. EXPERIMENTAL WORKSPACE

Although LumaForge is primarily a guided design tool, it should support serious experimentation.

Provide an optional Experiment workspace.

Features:

- Design variants.
- Parameter sweeps.
- Side-by-side comparisons.
- Optimization history.
- Source variation studies.
- Material variation studies.
- Projection-distance sweeps.
- Sensitivity analysis.
- User notes.
- Experimental observations.

Allow a design to be duplicated into a new experimental branch.

Preserve the original design.

The experimental workspace should remain hidden or secondary for new users.

---

# 15. QUANTITATIVE ANALYSIS

Implement an optical analysis subsystem.

Report:

- Image similarity.
- PSNR.
- SSIM.
- Contrast.
- Edge sharpness.
- Target coverage.
- Irradiance error.
- Energy efficiency.
- Energy conservation.
- Uniformity.
- Projection distortion.
- Geometric displacement.
- Sensitivity to source position.
- Sensitivity to projection distance.

Do not use any single metric as the sole indicator of optical quality.

Provide visual error maps and quantitative summaries.

For grayscale targets, report both global and regional intensity errors.

For binary targets, report contrast separation and edge transition quality.

Clearly explain metrics in plain language.

---

# 16. ROBUSTNESS AND FEASIBILITY

Include a basic feasibility assessment before expensive optimization.

Evaluate whether the requested target is plausible given:

- Source characteristics.
- Source power.
- Source angular extent.
- Optical aperture.
- Projection distance.
- Target size.
- Material properties.
- Optical configuration.

Identify impossible or poorly conditioned designs.

Provide helpful recommendations.

Examples:

- Increase the optical aperture.
- Reduce the projection distance.
- Simplify the image.
- Change the source.
- Change the material.
- Reduce target resolution.
- Accept lower contrast.

Build the architecture for uncertainty and tolerance analysis.

Future robustness variables should include:

- Alignment errors.
- Source-angle variation.
- Material variation.
- Geometry errors.
- Projection-surface position.
- Surface quality.

Do not silently present an ideal result as a robust physical prediction.

---

# 17. AUTOMATION AND PROTOBUF API

LumaForge must integrate with the RESONANT automation architecture.

Every meaningful application operation should be accessible through a well-defined API.

This includes:

- Create project.
- Load project.
- Import target.
- Process target.
- Configure source.
- Configure material.
- Configure projection.
- Create optical assembly.
- Run forward simulation.
- Run inverse optimization.
- Retrieve results.
- Analyze results.
- Export geometry.
- Save project.
- Compare revisions.
- Run examples.

GUI operations should invoke the same underlying services used by automation.

Do not implement a separate GUI-only optical engine.

Support programmatic creation and modification of designs.

Maintain API versioning and document the available operations.

The application should eventually be usable by other RESONANT tools and autonomous engineering agents.

---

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

---

# 19. APPLICATION SETTINGS

Create a dedicated preferences interface.

Include:

- Theme.
- Recent projects.
- Default units.
- Default source.
- Default material.
- Default projection.
- Default simulation quality.
- CPU/GPU preferences.
- Advanced-mode visibility.
- Example library management.
- Project storage.
- Logging and diagnostics.

The default application experience should remain simple regardless of the number of available settings.

Advanced settings must not overwhelm the normal workflow.

---

# 20. DOCUMENTATION AND SCIENTIFIC REFERENCES

Create application-specific documentation.

Include:

- Getting started.
- Guided workflow.
- Source guide.
- Projection guide.
- Material guide.
- Optical design concepts.
- Simulation limitations.
- Inverse-design methodology.
- Physical geometry export.
- Project format.
- API documentation.
- Example documentation.

Include scientific references for implemented optical methods.

Distinguish:

- Established physics.
- Numerical approximations.
- Engineering assumptions.
- Unimplemented future capabilities.

Document how the software calculates its results.

Do not make unsupported claims about the physical accuracy of an optical design.

---

# 21. TESTING AND VALIDATION

Testing is mandatory.

## Unit tests

Test:

- Refraction.
- Reflection.
- Fresnel behavior.
- Total internal reflection.
- Absorption.
- Material dispersion.
- Source distributions.
- Ray intersections.
- Coordinate transforms.
- Target processing.
- Irradiance accumulation.
- Geometry generation.
- Project serialization.

## Optical regression tests

Use analytical or independently established expected results wherever possible.

Test:

- Flat-interface refraction.
- Reflection from known surfaces.
- Simple focusing geometries.
- Energy accounting.
- Known material behavior.
- Source angular distributions.

## Inverse-design tests

For each supported problem class:

1. Define a target.
2. Calculate an optical geometry.
3. Run independent forward simulation.
4. Calculate quality metrics.
5. Verify that the design improves over its initial state.

Do not accept a solver simply because it returns a geometry.

## Application tests

Verify:

- Standalone launch.
- Project creation.
- Project loading.
- Target import.
- Source selection.
- Guided workflow.
- Optical optimization.
- Simulation visualization.
- Example exploration.
- Example modification.
- Geometry export.
- Both mold workflows.
- Save and reload.
- Automation operations.

## Example regression tests

All included examples must be reproducible.

Their expected outputs and tolerances should be versioned.

Avoid relying exclusively on exact floating-point image equality. Use physically meaningful numerical tolerances.

---

# 22. VISUAL DESIGN AND INTERACTION QUALITY

The application should feel like a polished creative engineering tool.

Visual characteristics:

- Modern.
- Clean.
- Optical and scientific.
- Strong visual hierarchy.
- Generous visualization space.
- Clear workflow progression.
- Minimal clutter.
- Intuitive controls.

The optical preview should be a central feature, not a tiny panel.

Use accessible terminology.

Technical terminology should appear when needed, accompanied by concise explanations.

Make the application usable on different desktop window sizes.

Use the existing RESONANT design language where appropriate, but establish a distinct LumaForge identity.

Do not compromise scientific visualization for decorative effects.

---

# 23. IMPLEMENTATION STRATEGY

Do not attempt to implement every capability in one unstructured coding pass.

Use phased implementation.

## Phase 0 — Audit and architecture

Inspect the existing RESONANT codebase.

Read all relevant architecture documentation, project instructions, build instructions, and existing subsystem implementations.

Identify reusable libraries.

Document:

- Existing reusable capabilities.
- Missing capabilities.
- Dependency boundaries.
- Application entry-point strategy.
- Data model.
- API strategy.
- GUI strategy.
- Testing strategy.

Produce an architecture proposal and implementation plan.

Do not duplicate existing functionality without justification.

## Phase 1 — Standalone application foundation

Implement:

- LumaForge executable.
- Main window.
- Application identity.
- Home screen.
- Project management.
- Shared-library integration.
- Basic project format.
- Example gallery framework.
- Guided workflow framework.

At the end of this phase, LumaForge must launch independently of the main RESONANT application.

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

## Phase 3 — Target and guided design workflow

Implement:

- Image import.
- Text targets.
- Binary targets.
- Grayscale targets.
- Source selection.
- Projection configuration.
- Material selection.
- Guided user workflow.

The user must be able to complete the configuration without accessing advanced controls.

## Phase 4 — Inverse optical design

Implement:

- Target mapping.
- Surface generation.
- Optimization.
- Forward validation.
- Quality analysis.
- Design refinement.

Start with the most tractable single-element refractive design.

Keep the architecture extensible for compound assemblies and additional optimization methods.

## Phase 5 — Geometry generation

Implement:

- Positive optical geometry.
- Negative mold geometry.
- Direct negative-mold workflow.
- Positive-master workflow.
- Mesh validation.
- Export.

## Phase 6 — Example library

Complete at least five functional examples.

Preferably deliver all eight specified examples.

Ensure each is editable and reproducible.

## Phase 7 — Advanced functionality

Implement the highest-value advanced capabilities that fit the project scope:

- Custom sources.
- Reflective designs.
- Curved projection surfaces.
- Multi-condition optimization.
- Advanced material definitions.
- Experimental workspace.
- Robustness analysis.

Provide extension points for future wave optics.

## Phase 8 — Integration and release readiness

Complete:

- API integration.
- Documentation.
- Full regression suite.
- Application usability audit.
- Performance audit.
- Architecture audit.
- Example verification.
- Packaging and installation.
- Independent launch verification.

---

# 24. ENGINEERING PROCESS REQUIREMENTS

Follow the project's established engineering workflow.

Before modifying code:

1. Read AGENTS.md and applicable project instructions.
2. Audit the existing architecture.
3. Inspect related RESONANT libraries.
4. Identify existing implementations and reusable interfaces.
5. Establish the intended dependency boundaries.
6. Produce an implementation plan.
7. Identify risks and testing requirements.

Do not begin with broad speculative refactoring.

Prefer small, coherent, verifiable changes.

Do not replace existing infrastructure without demonstrating why it is inadequate.

Maintain compatibility with existing RESONANT functionality.

Use the established work-item, ADR, verification, and evidence conventions.

Create or update:

- Architecture decision records.
- Work items.
- Verification records.
- Test evidence.
- Scientific documentation.

Every completed phase must have an explicit completion gate.

Build and run tests after each meaningful implementation milestone.

Perform a final architecture and integration audit.

Commit changes using the project's established conventions.

Push only after all applicable completion gates pass.

Do not claim functionality is complete unless it is implemented and verified.

Clearly distinguish implemented functionality from placeholders and future extensions.

---

# 25. ACCEPTANCE CRITERIA

The project is not complete merely because the application window opens.

The following criteria must be satisfied.

## Application

- LumaForge is a standalone application.
- It launches without the main RESONANT application.
- It uses shared RESONANT libraries appropriately.
- It has its own identity and project management.
- It has a polished home screen and guided workflow.

## Ease of use

- A new user can create a basic design without understanding optical engineering.
- Advanced settings are hidden or minimized by default.
- The guided workflow provides understandable feedback.
- The application explains important physical limitations.

## Optical functionality

- Image and text targets work.
- Binary and grayscale targets work.
- Sunlight, laser, flashlight/LED, and ambient source models are available.
- Projection configuration is independent of the target.
- The optical engine performs actual forward simulation.
- Inverse design generates actual optical geometry.
- Forward simulation independently validates inverse-design results.

## Geometry

- Optical assemblies are represented independently of the GUI.
- Positive geometry can be generated.
- Negative mold geometry can be generated.
- Both fabrication workflows are available.
- Exported geometry passes applicable mesh validation.

## Examples

- At least five complete, reproducible examples ship with the application.
- Examples can be opened, inspected, simulated, modified, and saved as new projects.
- Examples use the actual optical engine.

## Engineering

- Core physics has unit tests.
- Inverse-design behavior has regression tests.
- Project serialization is tested.
- Automation interfaces are documented and tested.
- Documentation distinguishes modeled physics from future capabilities.
- Build, test, audit, and verification evidence is available.

---

# 26. FINAL PRODUCT PRINCIPLE

LumaForge should make a sophisticated scientific process feel approachable.

A user should be able to say:

"I want this image projected onto a wall, from this distance, using sunlight."

And LumaForge should help them turn that intention into:

- A defined optical target.
- A configured illumination system.
- A calculated optical assembly.
- A validated projection.
- A physical geometry.
- A reproducible engineering project.

The application should be simple on the surface and sophisticated underneath.

Do not build a simplified toy that sacrifices scientific correctness.

Do not build an intimidating professional optics application that requires the user to understand everything before they can create something.

Build a guided creative engineering application backed by a serious computational optics platform.

**LumaForge — Shape Light. Create Form.**

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Generate, allows, create, providing
  - evidence: 'Create' [body]; 'allows' [head]; 'should be able to' [head]; 'create' [head]; 'Generate' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Owner message received mid-turn on 2026-12-06 while Sculpting Light Phase 1 (REQ-CHAT-20261206-002) and the demo-video voice re-render (REQ-CHAT-20261206-011) were in progress. The owner asked to add this ticket, spawn a subagent and start working on it immediately: a dedicated agent processes it in its own worktree, beginning with Phase 0 (audit and architecture). It builds on the shared optical engine src/core/optics (Sculpting Light, ADR-000336); the inverse caustic solver is Sculpting Light 

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner message received mid-turn on 2026-12-06 while Sculpting Light Phase 1 (REQ-CHAT-20261206-002) and the demo-video voice re-render (REQ-CHAT-20261206-011) were in progress. The owner asked to add this ticket, spawn a subagent and start working on it immediately: a dedicated agent processes it in its own worktree, beginning with Phase 0 (audit and architecture). It builds on the shared optical engine src/core/optics (Sculpting Light, ADR-000336); the inverse caustic solver is Sculpting Light phase 2 (REQ-CHAT-20261206-003), owned by the lead agent, and LumaForge consumes it rather than implementing its own. The full statement is also kept in tmp/lumaforge-prompt/full.md.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000283
- Evidence: pending
