# Request: # LUMAFORGE — PROMPT 2
# COMPUTATIONAL OPTICAL DESIGN, DIFFRACTIVE ENGINEERING &

**Request ID:** REQ-CHAT-20261206-021
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T17:23:44-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # LUMAFORGE — PROMPT 2
# COMPUTATIONAL OPTICAL DESIGN, DIFFRACTIVE ENGINEERING & MICROFABRICATION

## Project Identity

**Application:** LumaForge  
**Product identity:** LumaForge — Computational Optical Design by RESONANT  
**Tagline:** Shape Light. Create Form.

**Parent engineering ecosystem:** RESONANT

**Mission:** Expand LumaForge into a comprehensive computational optical engineering environment capable of designing, simulating, optimizing, fabricating, and experimentally validating optical structures that manipulate light through geometric optics, diffraction, interference, phase modulation, and hybrid optical systems.

---

# 1. MISSION

Implement the next major architectural capability of LumaForge.

LumaForge must evolve beyond conventional freeform optical design into a general-purpose computational optical design and microfabrication studio.

The application must allow users to specify a desired optical result and calculate the physical structures necessary to produce that result.

The user should be able to:

- Import an image.
- Enter text.
- Draw a shape.
- Define an optical intensity distribution.
- Design a diffraction grating.
- Generate a Fresnel zone plate.
- Create a computer-generated hologram.
- Specify a desired beam shape.
- Specify an image that should appear at a particular observation plane.
- Design different optical outputs for different viewing angles.
- Combine conventional optical geometry with microscopic diffractive structures.
- Select a material and fabrication technology.
- Evaluate whether the resulting structure can actually be manufactured.
- Simulate the expected optical output.
- Generate manufacturing geometry and machine-specific fabrication instructions.
- Manufacture the object.
- Measure its actual optical performance.
- Compare measurements against predictions.
- Refine the design and fabrication parameters.

The application must support the complete engineering cycle:

**Design → Simulate → Optimize → Validate Manufacturability → Fabricate → Measure → Refine**

This is not simply a graphical engraving application.

It is a computational optics and experimental engineering platform.

---

# 2. ENGINEERING PRINCIPLES

These principles govern the entire implementation.

## 2.1 Physics Before Presentation

All displayed optical effects must originate from the underlying optical simulation.

Do not create visual effects by compositing an expected image over a simulated projection.

Do not fabricate artificial diffraction patterns for demonstrations.

Do not represent geometric ray tracing as wave-optical simulation.

Do not claim a surface creates a holographic reconstruction unless the actual modeled phase structure and propagation calculation support that claim.

Every demonstration must be backed by the appropriate physical model.

## 2.2 Separate Design, Simulation, and Fabrication

The optical design must be independent of the manufacturing equipment.

A user should be able to create an optical design without owning a laser, 3D printer, or lithography system.

The same design should be usable with multiple fabrication processes, provided the selected process can achieve the required geometry.

Never encode a particular laser's assumptions into the optical design engine.

## 2.3 Manufacturability Is a First-Class Concern

An ideal optical structure is not necessarily physically achievable.

The application must distinguish:

1. The theoretically optimal optical structure.
2. The geometry that can be represented digitally.
3. The geometry that a selected fabrication process can produce.
4. The geometry that has been experimentally demonstrated.
5. The optical performance achieved by the manufactured object.

Do not silently substitute a manufacturable approximation without reporting the resulting optical performance loss.

## 2.4 Progressive Disclosure

LumaForge must remain approachable.

Basic users should be able to create interesting optical objects without understanding phase retrieval, Fourier propagation, or laser process parameters.

Advanced functionality should be available through progressively disclosed controls.

The interface should offer:

- Guided creation.
- Example-based learning.
- Visual parameter controls.
- Advanced physics controls.
- Engineering diagnostics.
- Fabrication controls.
- Experimental measurement tools.

## 2.5 Reuse RESONANT Infrastructure

Before implementing new infrastructure, audit the existing RESONANT and LumaForge repositories.

Reuse suitable components, libraries, data models, visualization infrastructure, serialization, project packaging, automation APIs, and engineering conventions.

Do not duplicate existing capabilities unnecessarily.

LumaForge must nevertheless remain a standalone application with its own executable, UI, lifecycle, project identity, release lifecycle, and documentation.

---

# 3. REQUIRED INITIAL REPOSITORY AUDIT

Before making changes:

1. Inspect the complete repository structure.
2. Read the applicable `AGENTS.md` files.
3. Inspect existing LumaForge implementation and architecture.
4. Inspect RESONANT shared libraries and APIs.
5. Identify existing geometric optics functionality.
6. Identify existing optical materials and source models.
7. Inspect current simulation and visualization architecture.
8. Inspect project serialization and ZIP packaging.
9. Inspect the automation/protobuf API.
10. Inspect the existing Demo Studio and demonstration conventions.
11. Inspect build, test, audit, and verification workflows.
12. Identify existing work items, ADR conventions, evidence requirements, and completion gates.

Produce an architecture audit before implementation.

The audit must identify:

- What already exists.
- What can be reused.
- What is missing.
- What needs to be extended.
- What must remain isolated.
- Which architectural changes require ADRs.
- Which proposed features are too large to implement safely in one increment.

Do not begin by replacing existing architecture.

Prefer incremental extensions and well-defined interfaces.

If the existing codebase contradicts assumptions in this prompt, document the discrepancy and follow the actual repository architecture unless a justified architectural decision is approved.

---

# 4. TARGET ARCHITECTURE

LumaForge must support four interconnected engineering domains.

## 4.1 Optical Design

Defines the desired physical optical structure and intended behavior.

## 4.2 Optical Simulation

Calculates how the structure interacts with light.

## 4.3 Fabrication Engineering

Determines how to manufacture the optical structure using a selected process.

## 4.4 Experimental Validation

Measures the manufactured object and compares actual behavior against the simulation.

These must be separate architectural subsystems.

Recommended high-level architecture:

    LumaForge Application
    |
    +-- Project and Experiment Manager
    |
    +-- Optical Design System
    |   +-- Geometric Optics Designer
    |   +-- Diffractive Optics Designer
    |   +-- Hologram Designer
    |   +-- Hybrid Assembly Designer
    |   +-- Inverse Design
    |
    +-- Optical Simulation System
    |   +-- Geometric Optics Engine
    |   +-- Wave Optics Engine
    |   +-- Hybrid Simulation Coordinator
    |   +-- Reconstruction Analyzer
    |
    +-- Fabrication System
    |   +-- Fabrication Device Registry
    |   +-- Process Capability Profiles
    |   +-- Material Profiles
    |   +-- Feasibility Analyzer
    |   +-- Geometry Export
    |   +-- Toolpath and Job Generation
    |
    +-- Experimental System
    |   +-- Calibration Manager
    |   +-- Measurement Import
    |   +-- Optical Measurement Analysis
    |   +-- Prediction Comparison
    |   +-- Experiment Records
    |
    +-- Visualization and Demo Studio
    |
    +-- Automation API
    |
    +-- RESONANT Shared Libraries

Treat this as a conceptual architecture. Adapt it to existing repository conventions.

---

# 5. GEOMETRIC OPTICS ENGINE

Preserve and extend the existing geometric optics engine.

It must support:

- Ray tracing.
- Reflection.
- Refraction.
- Snell's law.
- Fresnel reflection and transmission.
- Total internal reflection.
- Absorption.
- Material dispersion.
- Irradiance calculations.
- Energy distribution.
- Freeform optical surfaces.
- Reflective optical surfaces.
- Compound optical assemblies.
- Extended light sources.
- Multiple wavelengths.
- Multiple observation planes.

The engine must continue supporting the original LumaForge workflows:

- Refractive optics.
- Reflective optics.
- Caustic image generation.
- Grayscale projections.
- Text and image projections.
- Optical molds and replication geometry.

Do not regress existing geometric-optics functionality.

---

# 6. NEW WAVE OPTICS ENGINE

Implement a dedicated wave-optics subsystem.

This is one of the most important architectural additions.

Geometric ray tracing is insufficient for modeling microscopic diffraction and holographic reconstruction.

The wave-optics subsystem must support appropriate scalar and, where justified, vectorial electromagnetic models.

## 6.1 Required Physical Models

Implement the following capabilities in an extensible manner:

- Scalar wave propagation.
- Fresnel diffraction.
- Fraunhofer diffraction.
- Angular spectrum propagation.
- Fourier-based propagation.
- Near-field and far-field calculations.
- Phase modulation.
- Amplitude modulation.
- Complex optical fields.
- Interference.
- Coherent and partially coherent sources.
- Wavelength-dependent propagation.
- Diffraction efficiency.
- Spatial frequency analysis.
- Polarization-aware modeling through an appropriate extensible model.

Use established numerical methods and validate them against analytical solutions and trusted reference cases.

Do not use a single propagation approximation for every optical problem.

The application must select or recommend the appropriate model based on the physical situation.

## 6.2 Numerical Requirements

The engine must explicitly manage:

- Sampling interval.
- Spatial resolution.
- Computational grid dimensions.
- Nyquist limits.
- Aliasing.
- Padding.
- Propagation distance.
- Numerical precision.
- Boundary conditions.
- Computational memory.
- GPU availability.

Provide diagnostics when a requested simulation is undersampled or numerically unreliable.

Never silently produce a visually plausible but invalid result.

## 6.3 Performance

Design the engine to support:

- CPU execution.
- Multithreaded processing.
- GPU acceleration where supported.
- Reusable simulation buffers.
- Efficient FFT operations.
- Large simulation grids.
- Progressive rendering.
- Cached intermediate calculations.

Do not make GPU support a requirement for the first working implementation.

Provide a reliable CPU reference implementation.

GPU results must be validated against CPU reference results within documented numerical tolerances.

---

# 7. DIFRACTIVE OPTICAL ELEMENT DESIGNER

Create a dedicated DOE design subsystem.

The user must be able to create, inspect, modify, simulate, and export microscopic optical structures.

## 7.1 Required Structure Types

Support these structures through a reusable parameterized primitive system:

1. Linear diffraction gratings.
2. Radial diffraction gratings.
3. Concentric diffraction gratings.
4. Crossed diffraction gratings.
5. Two-dimensional periodic gratings.
6. Variable-period gratings.
7. Variable-orientation gratings.
8. Blazed gratings.
9. Binary phase gratings.
10. Multilevel phase gratings.
11. Continuous phase-relief structures.
12. Fresnel zone plates.
13. Binary Fresnel zone plates.
14. Spatially varying phase structures.
15. Composite diffractive structures.
16. Computer-generated holograms.

Each primitive must expose appropriate parameters.

Examples:

- Period.
- Orientation.
- Groove depth.
- Duty cycle.
- Phase depth.
- Material.
- Wavelength.
- Spatial extent.
- Local frequency.
- Local phase.
- Diffraction order.

The structure system must support combinations of primitives.

## 7.2 Physical Parameter Calculations

Implement the relevant physical calculations.

For a transmission grating, support:

    d(sin(theta_m) - sin(theta_i)) = m * lambda

For a reflection grating, use the corresponding sign convention consistently.

The implementation must document its angle conventions.

For phase-relief structures, calculate the phase difference using the refractive-index contrast and optical path difference.

For a simple transmissive relief:

    delta_phi = (2*pi/lambda) * (n_structure - n_environment) * h

Where:

- lambda is wavelength.
- n_structure is the refractive index of the structured material.
- n_environment is the surrounding refractive index.
- h is the local relief depth.

Account for more complex optical geometry when the simple approximation is insufficient.

The design interface must explain the physical meaning of important parameters.

---

# 8. COMPUTER-GENERATED HOLOGRAM SYSTEM

Implement a dedicated CGH subsystem.

This must be a real computational holography capability, not an image texture generator.

## 8.1 Target Types

Allow users to define:

- Grayscale images.
- Binary images.
- Text.
- Logos.
- Intensity distributions.
- Multiple focal points.
- Multiple target planes.
- Desired beam profiles.
- Three-dimensional target distributions where supported.

## 8.2 Required Algorithms

Design the subsystem to support:

- Fourier-based hologram generation.
- Fresnel hologram generation.
- Phase-only holograms.
- Amplitude holograms.
- Complex-field holograms.
- Gerchberg–Saxton iteration.
- Iterative Fourier transform algorithms.
- Phase retrieval.
- Multi-plane optimization.

Do not attempt to implement every advanced algorithm in one development increment.

Establish the algorithm interfaces and implement a validated initial algorithm.

## 8.3 Hologram Validation

Every generated hologram must be propagated through the wave-optics engine.

The reconstructed field must be compared with the requested target.

Report:

- Reconstruction error.
- Image correlation.
- Intensity uniformity.
- Efficiency.
- Unwanted energy.
- Speckle or artifacts where measurable.
- Sensitivity to wavelength.
- Sensitivity to observation distance.
- Sensitivity to fabrication error.

The application must show the actual calculated reconstruction, not simply display the original input image.

---

# 9. HYBRID OPTICAL ASSEMBLIES

The most interesting designs will often combine macroscopic and microscopic structures.

Create an optical assembly model that supports multiple components.

Examples:

- Conventional lens with a diffractive overlay.
- Reflective freeform surface with microscopic grating.
- Fresnel lens with a phase-modulating structure.
- Two diffractive plates.
- Lens plus holographic phase element.
- Caustic generator plus microstructured surface.
- Multiple optical elements with different orientations.

Each component must define:

- Geometry.
- Material.
- Position.
- Orientation.
- Optical properties.
- Surface properties.
- Associated simulation model.
- Fabrication requirements.

## 9.1 Hybrid Simulation

Create a coordinator that allows the geometric and wave-optics engines to work together.

A suitable initial approach is:

1. Calculate incident illumination and macroscopic ray distribution.
2. Determine the relevant local optical field at the diffractive structure.
3. Transfer the appropriate field representation into the wave-optics engine.
4. Calculate diffraction and propagation.
5. Return the resulting optical field to the assembly-level simulation.

Do not assume that every ray-to-wave transition is physically valid.

Document the assumptions and limitations of each coupling method.

Preserve phase information wherever it is physically meaningful and available.

Do not invent coherence or phase information from an incoherent ray distribution.

---

# 10. LIGHT SOURCE MODEL

Expand the light-source architecture.

The source model must not assume a single idealized laser.

Support:

- Sunlight.
- Extended solar illumination.
- Flashlights.
- White LEDs.
- Monochromatic LEDs.
- Laser diodes.
- Fiber lasers.
- Solid-state lasers.
- Multiple simultaneous sources.
- Custom spectral sources.
- Partially coherent sources.
- Polarized and unpolarized illumination.

Represent sources through a reusable source profile.

Relevant properties include:

- Wavelength or spectral distribution.
- Power.
- Spatial extent.
- Angular distribution.
- Beam diameter.
- Divergence.
- Coherence.
- Polarization.
- Beam profile.
- Temporal characteristics where relevant.

The system must distinguish between:

- Idealized theoretical source.
- Manufacturer-specified source.
- Experimentally characterized source.

A simulation must identify which source model it is using.

For broadband illumination, calculate wavelength-dependent behavior rather than treating white light as a single wavelength.

For partially coherent sources, support an appropriate model or explicitly identify limitations.

---

# 11. FABRICATION PROCESS ABSTRACTION

This subsystem must make LumaForge independent of any particular manufacturing machine.

Create a general Fabrication Device and Fabrication Process architecture.

A process must define:

- Process identifier.
- Process type.
- Supported materials.
- Minimum feature width.
- Minimum feature spacing.
- Minimum feature depth.
- Maximum feature depth.
- Positioning accuracy.
- Depth repeatability.
- Surface roughness capability.
- Available working area.
- Supported output formats.
- Calibration status.
- Process limitations.
- Measured performance.

The system must distinguish between nominal manufacturer specifications and experimentally demonstrated capabilities.

## 11.1 Initial Fabrication Technology Families

Architecturally support:

### A. Fiber Laser

Support configurable profiles for fiber laser marking and micromachining systems.

Potential applications:

- Reflective metal gratings.
- Surface microstructures.
- Diffractive markings.
- Optical security patterns.
- Master fabrication.

Do not assume a particular power level or wavelength.

A 20W 1064 nm fiber laser may be the first available machine, but it must be treated as one device profile rather than a universal process definition.

### B. UV Laser

Support future profiles for:

- Polymer microstructuring.
- Precision ablation.
- Optical master production.
- Fine surface patterning.

### C. CO2 Laser

Support:

- Cutting.
- Material preparation.
- Suitable engraving workflows.
- Fixture and enclosure component production.

Do not assume a conventional CO2 laser can manufacture optical-grade microstructures.

### D. Picosecond and Femtosecond Lasers

Provide process abstractions for ultrafast laser processing.

Potential applications:

- Fine surface modification.
- Transparent material processing where compatible.
- Micro-optical structures.
- Advanced optical masters.

### E. Photolithography

Support future workflows for:

- Binary relief patterns.
- Gratings.
- Zone plates.
- Multilevel structures.
- Master fabrication.

### F. Grayscale Lithography

Support continuous or multilevel surface-profile workflows where suitable equipment and process profiles exist.

### G. High-Resolution Additive Manufacturing

Support:

- Optical master creation.
- Micro-optical geometry.
- Complex three-dimensional structures.
- Suitable replication workflows.

Include a distinction between conventional resin printing and specialized high-resolution microfabrication.

### H. CNC Micromachining and Diamond Turning

Support larger-scale precision optical geometry and hybrid structures.

### I. Master and Replication

Support:

1. Direct master fabrication.
2. Secondary mold creation.
3. Replication material selection.
4. Replicated geometry generation.
5. Replication fidelity assessment.

Account for shrinkage, demolding, material deformation, feature rounding, and loss of high-frequency details.

Never assume that a conventional silicone mold or casting resin can faithfully reproduce every diffractive structure.

---

# 12. FABRICATION FEASIBILITY ANALYZER

Create a dedicated manufacturability analysis subsystem.

This is essential.

The user must be able to select a fabrication process and receive an assessment of whether the optical design can actually be produced.

Evaluate:

- Minimum feature width.
- Minimum feature spacing.
- Minimum relief depth.
- Maximum relief depth.
- Positioning accuracy.
- Depth accuracy.
- Surface roughness.
- Material compatibility.
- Thermal effects.
- Surface deformation.
- Toolpath limitations.
- Working-area limitations.
- Replication fidelity.
- Expected optical degradation.

## 12.1 Three Resolution Levels

Always distinguish:

**Design resolution:** The feature size required by the ideal optical calculation.

**Process resolution:** The feature size the selected fabrication process is expected to achieve.

**Demonstrated resolution:** The feature size actually achieved and measured for the selected machine/material combination.

These are not interchangeable.

## 12.2 Feasibility Results

Classify designs as:

- Feasible.
- Feasible with reduced performance.
- Experimental.
- Not supported by the selected process.
- Insufficient characterization data.

For each result, explain why.

Provide alternative process recommendations when possible.

## 12.3 Fabrication-Aware Optimization

Where practical, allow the optical design engine to optimize against fabrication constraints.

For example:

- Increase feature dimensions.
- Simplify phase levels.
- Reduce spatial frequency.
- Change material.
- Change fabrication process.
- Adjust optical distance.
- Use a replication workflow.

The optimized design must be re-simulated.

Show the difference between ideal and fabrication-constrained optical performance.

Never silently degrade the design.

---

# 13. MATERIAL LIBRARY

Expand the existing material library.

Support:

- Air.
- Water.
- Optical glass.
- Borosilicate.
- Fused silica.
- PMMA.
- Polycarbonate.
- Optical polymers.
- Optical resins.
- Metals.
- Reflective coatings.
- Suitable photoresists.
- Replication materials.

Each material profile should support, where applicable:

- Refractive index.
- Dispersion.
- Absorption.
- Reflectivity.
- Transmission.
- Density.
- Thermal properties.
- Fabrication compatibility.
- Surface properties.
- Wavelength-dependent data.

Distinguish between:

- Generic theoretical material.
- Manufacturer-characterized material.
- Experimentally characterized material.

Provide provenance for measured material properties.

Do not treat a generic resin profile as an optical-grade material specification.

---

# 14. INVERSE OPTICAL DESIGN

This should become a central LumaForge capability.

The user should describe what light should do.

LumaForge should calculate a candidate optical structure.

Examples:

- Produce this image at a specified distance.
- Generate a ring-shaped beam.
- Create an array of focal points.
- Separate white light into a particular pattern.
- Create two different images at different angles.
- Focus light at a specified location.
- Produce a desired intensity distribution.
- Generate a recognizable holographic reconstruction.

## 14.1 Inverse Design Pipeline

Implement a reusable optimization framework:

1. Accept desired optical behavior.
2. Define source and illumination conditions.
3. Define optical material and geometry constraints.
4. Select the appropriate optical model.
5. Generate an initial structure.
6. Simulate its optical response.
7. Calculate error against the target.
8. Optimize design parameters.
9. Apply fabrication constraints.
10. Re-simulate the constrained design.
11. Report performance and feasibility.

Support appropriate optimization methods through extensible interfaces.

Do not tie inverse design to one particular optimization algorithm.

## 14.2 Independent Forward Validation

This is mandatory.

Every inverse-designed result must be independently evaluated by the forward simulation engine.

The application must not report success simply because an optimizer converged.

Show:

- Requested result.
- Calculated result.
- Error distribution.
- Performance metrics.
- Remaining limitations.

---

# 15. ANGLE-, WAVELENGTH-, AND POLARIZATION-DEPENDENT DESIGN

Create a multi-condition optical design system.

A single structure may be required to produce different effects under different conditions.

Support design targets based on:

- Observation angle.
- Illumination angle.
- Wavelength.
- Polarization state.
- Propagation distance.

Examples:

- Different images at different viewing angles.
- Color-shifting structures.
- Hidden messages.
- Angle-dependent security features.
- Multi-wavelength diffraction.
- Polarization-dependent optical behavior.

Allow multiple target conditions to be defined in one design.

The inverse-design engine should be capable of optimizing a structure across multiple target conditions.

Report compromises and conflicting requirements.

---

# 16. OPTICAL MEASUREMENT AND EXPERIMENTAL VALIDATION

Create a new experimental engineering subsystem.

The purpose is to close the gap between calculated optical performance and actual manufactured performance.

## 16.1 Measurement Inputs

Support importing:

- Camera images.
- Grayscale measurement images.
- CSV measurement data.
- Intensity maps.
- Spectral measurements where available.
- Manually entered measurements.
- Calibration datasets.

Provide extensible interfaces for future direct camera and measurement-device integration.

Do not require specific hardware for the initial implementation.

## 16.2 Analysis

Implement suitable measurement analysis capabilities:

- Image alignment.
- Image registration.
- Background correction.
- Intensity normalization.
- Contrast measurement.
- Spatial-frequency analysis.
- Diffraction-order detection.
- Peak-location measurement.
- Beam-profile extraction.
- Focal-position measurement.
- Reconstruction correlation.
- Error maps.

Compare actual results against the predicted optical output.

## 16.3 Experiment Records

Every experiment must be reproducible.

Record:

- Project ID.
- Design revision.
- Simulation revision.
- Source configuration.
- Material.
- Fabrication device.
- Fabrication process.
- Process settings.
- Calibration profile.
- Fabrication date.
- Measurement conditions.
- Measurement files.
- Predicted performance.
- Measured performance.
- Analysis results.
- User notes.

Preserve experiment history.

Do not overwrite previous experimental results when a design is changed.

---

# 17. CALIBRATION SYSTEM

Create a reusable calibration manager.

A calibration profile must be associated with the relevant machine, material, process, and measurement conditions.

Support calibration artifacts such as:

- Linear gratings with known periods.
- Crossed gratings.
- Known-depth relief structures.
- Test patterns for positioning accuracy.
- Repeated-feature structures.
- Surface-quality test patterns.
- Known optical reference elements.

The calibration manager should allow users to:

1. Select a test artifact.
2. Generate its geometry.
3. Export it to a supported fabrication process.
4. Record the actual process parameters.
5. Import measurements.
6. Analyze deviations.
7. Update the calibration profile.
8. Preserve the previous calibration revision.

Calibration must be evidence-based.

Never claim a process is characterized simply because a machine specification says it can achieve a particular resolution.

---

# 18. THE NINE REQUIRED DEMONSTRATIONS

Implement all nine demonstrations as first-class LumaForge Demo Studio projects.

They must be accessible from the application and independently runnable through the existing demonstration infrastructure.

Each demo must contain:

- A clear explanation.
- A defined optical objective.
- A complete source configuration.
- A defined optical structure.
- The appropriate simulation model.
- An interactive visualization.
- Relevant calculated measurements.
- A fabrication feasibility assessment.
- Exportable geometry where applicable.
- Documentation of physical limitations.

The demonstrations should progressively introduce the major capabilities of LumaForge.

## DEMO A — RAINBOW SIGNATURE

**Objective:** Demonstrate wavelength-dependent diffraction using a reflective microstructured surface.

Create a linear and crossed grating on a reflective surface.

Simulate white-light illumination.

Display the resulting diffraction orders and color distribution.

Allow users to modify:

- Grating period.
- Orientation.
- Groove profile.
- Illumination angle.
- Observation angle.
- Spectral distribution.
- Reflective material.

Show how changing the period changes diffraction angles.

Include a 3D surface visualization and an optical output visualization.

Provide a metal-surface fabrication profile as the initial practical manufacturing route.

The result should be suitable for a small physical demonstration coupon if the selected fabrication process can produce the required features.

**Acceptance:** Calculated diffraction orders must agree with analytical grating-equation reference cases within documented tolerances.

## DEMO B — LIGHT SPLITTER

**Objective:** Demonstrate controlled division of a coherent laser beam.

Create a diffractive optical element that distributes incoming light into a defined arrangement of output beams.

Support:

- Two output spots.
- Four output spots.
- Symmetric arrays.
- Custom spot arrangements.
- Line patterns.
- Simple geometric distributions.

Display:

- Incident beam.
- Diffractive structure.
- Propagated intensity distribution.
- Individual diffraction orders.
- Relative output energy.

Allow adjustment of phase structure and design parameters.

Include fabrication feasibility analysis.

**Acceptance:** The simulation must calculate actual output locations and relative intensities. It must not draw decorative spots independently of the optical model.

## DEMO C — FLAT LENS

**Objective:** Demonstrate focusing with a Fresnel zone plate.

Create a zone plate for a selected wavelength and focal distance.

Allow users to specify:

- Wavelength.
- Focal distance.
- Aperture.
- Zone count.
- Material.
- Binary or supported multilevel structure.

Visualize the concentric structure.

Calculate and display propagation through the focal region.

Show the axial intensity distribution and focal position.

Compare against an appropriate analytical reference.

Include geometry export and manufacturing feasibility.

**Acceptance:** The calculated focal position must agree with the expected theoretical result within documented numerical tolerances.

## DEMO D — HIDDEN MESSAGE

**Objective:** Create a microstructured optical element that reveals a message under selected viewing or illumination conditions.

Allow the user to enter:

- Text.
- A simple symbol.
- A logo.
- A binary image.

Support a defined illumination and observation configuration.

Develop an initial design method based on diffractive patterns or a suitable holographic approach.

Show the intended output and the results at other angles.

Do not claim that an arbitrary message can be invisibly encoded in every simple grating.

Explain the actual design method used.

**Acceptance:** The simulated optical output must demonstrate the encoded message under its specified conditions, and show the result under at least one alternate condition.

## DEMO E — HOLOGRAPHIC PORTRAIT

**Objective:** Demonstrate genuine computer-generated holography.

Allow the user to load a grayscale image or choose a built-in target.

Generate a phase-only hologram using an implemented and validated algorithm.

Begin with a manageable target resolution.

Propagate the calculated field to the reconstruction plane.

Display:

- Original target.
- Calculated phase map.
- Generated microstructure representation.
- Reconstructed intensity.
- Reconstruction error.
- Efficiency.
- Propagation distance.

Allow users to modify the wavelength and reconstruction distance.

Include a fabrication feasibility assessment.

Do not promise that a conventional fiber laser can reproduce every generated phase pattern.

**Acceptance:** The reconstructed image must originate from the simulated phase pattern and forward propagation, not from displaying the input image.

## DEMO F — VORTEX BEAM

**Objective:** Demonstrate optical phase manipulation and an optical vortex.

Generate a phase structure that produces a beam with a defined topological charge.

Support a basic Laguerre-Gaussian-style vortex-beam model or another appropriate validated formulation.

Display:

- Phase distribution.
- Intensity distribution.
- Propagation.
- Characteristic central intensity minimum.
- Phase winding around the vortex.

Allow users to change the topological charge and wavelength.

Show how the intensity and phase change.

Include a feasibility assessment for manufacturing the required phase structure.

**Acceptance:** Demonstrate the expected phase winding and vortex intensity distribution through the actual wave-optics simulation.

## DEMO G — TWO IMAGES, ONE SURFACE

**Objective:** Demonstrate angle-dependent optical reconstruction.

Allow users to specify two different target images or patterns.

Define two illumination and/or observation conditions.

Calculate a diffractive structure intended to produce the two different outputs.

Begin with manageable image complexity.

Show both target conditions and the actual simulated outputs.

Report reconstruction quality and compromises.

The same physical structure must be used for both conditions.

Do not simulate two unrelated optical structures and present them as a single surface.

Include manufacturing feasibility analysis.

**Acceptance:** The same generated structure must be independently simulated under both conditions, and both outputs must be measured against their targets.

## DEMO H — SCULPTED LIGHT

**Objective:** Demonstrate controlled beam shaping.

Allow the user to specify an output intensity distribution.

Include built-in targets:

- Circular ring.
- Rectangle.
- Line.
- Multiple spots.
- Uniform top-hat approximation.
- Custom grayscale intensity target.

Generate a diffractive optical element to transform the incoming beam.

Show:

- Input beam profile.
- Calculated phase structure.
- Propagated output.
- Target intensity.
- Error distribution.
- Efficiency.

Include inverse design and forward validation.

**Acceptance:** The output must be generated through the calculated optical structure and propagation engine, with quantitative comparison to the desired distribution.

## DEMO I — STRUCTURAL COLOR

**Objective:** Demonstrate color generated through microscopic structure rather than conventional pigment.

Create a surface with controllable periodic or spatially varying microstructure.

Support:

- Grating period.
- Groove orientation.
- Local period variation.
- Surface orientation.
- Illumination angle.
- Viewing angle.
- Broadband source spectrum.

Calculate the wavelength-dependent output and resulting observed color.

Display the same surface under different illumination and viewing conditions.

Include reflective and, where supported, transmissive configurations.

The application must distinguish structural color from conventional material coloration.

**Acceptance:** The color visualization must be derived from the calculated wavelength-dependent optical response.

---

# 19. DEMONSTRATION IMPLEMENTATION STRATEGY

All nine demos must be included in the architecture and delivered as part of this milestone.

However, their implementation should follow dependency order.

Recommended sequence:

### Foundation

- A — Rainbow Signature.
- B — Light Splitter.
- C — Flat Lens.

These validate basic diffraction, propagation, and analytical reference cases.

### Wave and Phase Engineering

- F — Vortex Beam.
- H — Sculpted Light.

These validate phase modulation and inverse beam shaping.

### Image Reconstruction

- D — Hidden Message.
- E — Holographic Portrait.

These validate image-based optical design and reconstruction.

### Multi-condition and Material Effects

- G — Two Images, One Surface.
- I — Structural Color.

These validate multi-condition optimization and broadband illumination.

A demo may initially be delivered as a software simulation before a compatible fabrication profile exists.

The application must make this distinction explicit.

Do not mark a physical manufacturing workflow as validated when only its simulation is complete.

---

# 20. OPTICAL PLAYGROUND

Create an interactive Optical Playground.

This should be a major usability and educational feature.

The user should be able to interactively explore optical structures and see how the calculated output changes.

Include interactive controls for:

- Grating period.
- Grating orientation.
- Zone plate focal distance.
- Wavelength.
- Illumination angle.
- Observation angle.
- Phase depth.
- Material.
- Propagation distance.
- Source coherence where supported.

The user should be able to switch between:

- Geometric optics.
- Wave optics.
- Hybrid optics.

Provide an intuitive visualization of:

- Optical surfaces.
- Microstructure.
- Incident light.
- Propagation.
- Phase.
- Intensity.
- Diffraction orders.
- Focal distributions.

The Playground must use the actual simulation engine.

It must not be a collection of static illustrative images.

Provide beginner-friendly presets and advanced controls.

---

# 21. FABRICATION GEOMETRY AND EXPORT

Extend existing geometry-generation functionality to include microscopic structures.

Support:

- Surface mesh generation.
- Height-field representation.
- Binary relief representation.
- Multilevel relief.
- Phase-to-depth conversion.
- Hybrid macro/micro geometry.
- Separate optical surfaces.
- Master geometry.
- Mold geometry.
- Replication geometry.

Support suitable export formats through an extensible export architecture.

Potential formats include:

- STL.
- 3MF.
- OBJ.
- PLY.
- Height maps.
- Image-based process representations.
- Machine-specific formats where a validated device integration exists.

Preserve precision.

Do not silently quantize or simplify microstructures beyond the selected process capabilities.

Provide geometry inspection tools.

Allow the user to examine the smallest feature, maximum depth, surface continuity, and export resolution.

## 21.1 Replication Workflows

Support both:

**Direct negative mold**

Generate a negative geometry suitable for the selected mold-making process.

**Positive master followed by secondary mold**

Generate a positive master, then calculate a secondary mold accounting for appropriate orientation, shrinkage, material, and demolding constraints.

Preserve microstructure fidelity.

Provide warnings for:

- Undercuts.
- Fragile features.
- Excessively high spatial frequencies.
- Features smaller than the mold material can reproduce.
- Expected shrinkage.
- Surface rounding.
- Demolding difficulty.

---

# 22. MACHINE-SPECIFIC JOB GENERATION

Create an extensible job-generation layer.

A machine profile must specify:

- Supported process.
- Supported materials.
- Machine coordinate system.
- Working area.
- Positioning accuracy.
- Motion capabilities.
- Supported commands.
- Process parameter ranges.
- Output format.
- Calibration data.
- Safety requirements.

Do not assume every laser uses the same command format or process model.

For laser-based processes, support the relevant machine-specific parameters where applicable:

- Wavelength.
- Average power.
- Pulse duration.
- Pulse repetition frequency.
- Pulse energy.
- Scan speed.
- Hatch spacing.
- Spot size.
- Focus.
- Pass count.
- Scan strategy.

Do not assume that a 20W laser has a known spot size, pulse duration, or achievable optical resolution.

These values must come from the actual device profile or measured characterization.

## 22.1 Safety and Execution Boundaries

The initial implementation should prioritize job preparation, preview, validation, and export.

Do not automatically execute a laser job.

Direct machine execution must require a validated device integration and appropriate safety interlocks.

The application must not bypass:

- Enclosures.
- Interlocks.
- Emergency stops.
- Manufacturer safety systems.
- Applicable laser safety requirements.

Provide a preflight validation step.

Do not encourage open-beam operation.

---

# 23. MATERIAL AND PROCESS CHARACTERIZATION

Implement versioned material and process profiles.

The user must be able to create custom profiles.

Each profile should identify:

- Profile name.
- Version.
- Material or machine.
- Process.
- Measurement source.
- Characterization date.
- Known limitations.
- Calibration references.
- Measured properties.

Allow multiple profiles for different combinations of machine and material.

For example, a fiber laser operating on one grade of stainless steel must not automatically reuse a characterization profile for another metal.

Keep theoretical and measured values distinguishable.

---

# 24. EXPERIMENT MANAGEMENT

Extend the LumaForge project model to support optical experiments.

An experiment should reference:

- Optical design.
- Design revision.
- Simulation configuration.
- Light source.
- Material.
- Fabrication process.
- Device profile.
- Calibration revision.
- Fabrication job.
- Actual measurements.
- Analysis.
- Photographs.
- Notes.

Preserve a complete revision history.

The user should be able to compare two experiments side by side.

Allow the user to create an experiment directly from a design.

Provide exportable experiment reports.

The system must be useful for actual laboratory work.

---

# 25. USER INTERFACE AND WORKFLOW

Preserve the approachable LumaForge identity.

Add a new top-level creation choice:

1. Refractive / Reflective Optic.
2. Diffractive Surface.
3. Computer-Generated Hologram.
4. Hybrid Optical Assembly.
5. Optical Experiment.
6. Explore Optical Playground.

## 25.1 Guided Workflow

For a diffractive optical design, provide the following guided workflow:

### Step 1 — Define the Goal

Select:

- Create a grating.
- Focus light.
- Split a beam.
- Generate an image.
- Create a hologram.
- Shape a beam.
- Create an angle-dependent effect.
- Create structural color.
- Define a custom optical target.

### Step 2 — Define the Light Source

Select a preset or custom source.

### Step 3 — Define the Optical Conditions

Set:

- Wavelength.
- Source characteristics.
- Illumination geometry.
- Observation plane.
- Distance.
- Viewing angle.

Hide advanced controls initially.

### Step 4 — Choose the Optical Structure

Recommend a suitable structure or inverse-design method.

Explain why it was selected.

### Step 5 — Calculate and Simulate

Generate the structure.

Run the appropriate forward simulation.

Display actual calculated output.

### Step 6 — Select Fabrication Process

Choose a supported machine and material.

### Step 7 — Evaluate Feasibility

Show process limitations and expected optical degradation.

### Step 8 — Generate Fabrication Geometry

Prepare the selected output.

### Step 9 — Create Experiment

Allow the user to record fabrication and measurement results.

## 25.2 Advanced Workspace

Provide a separate advanced workspace for:

- Detailed optical parameters.
- Numerical propagation controls.
- Phase visualization.
- Frequency-domain analysis.
- Material properties.
- Fabrication constraints.
- Optimization controls.
- Measurement analysis.

Do not overwhelm the default workflow.

---

# 26. VISUALIZATION REQUIREMENTS

The application must provide technically useful visualizations.

Required visualizations:

1. Three-dimensional optical surface.
2. Microscopic surface relief.
3. Incident light.
4. Propagated wavefront.
5. Phase map.
6. Intensity map.
7. Diffraction-order visualization.
8. Focal-region visualization.
9. Reconstructed holographic image.
10. Fabrication geometry.
11. Fabrication feasibility overlay.
12. Measured-versus-predicted comparison.

Provide suitable color scales and numerical legends.

For phase maps, clearly identify the phase range and wavelength.

For intensity maps, indicate normalization and physical units where available.

For geometric and wave simulations, identify the simulation method being displayed.

Do not mix incompatible physical representations without clearly explaining the approximation.

---

# 27. AUTOMATION API

Extend the existing automation/protobuf API.

Every major operation must be accessible programmatically.

Include operations for:

- Create diffractive design.
- Create grating.
- Create zone plate.
- Generate hologram.
- Create optical assembly.
- Configure light source.
- Run wave propagation.
- Run hybrid simulation.
- Run inverse design.
- Evaluate fabrication feasibility.
- Generate geometry.
- Generate fabrication job.
- Import measurements.
- Analyze measurement data.
- Create experiment.
- Run demonstration.
- Export report.

The GUI should use the same underlying operations as the automation API.

Do not implement GUI-only optical calculations.

The automation API must support structured results and meaningful error reporting.

Document all operations and include tests for them.

---

# 28. PROJECT FORMAT AND REPRODUCIBILITY

Extend the existing LumaForge project package.

A project must preserve:

- Optical designs.
- Optical assemblies.
- Source profiles.
- Materials.
- Simulation settings.
- Generated phase patterns.
- Fabrication profiles.
- Geometry.
- Toolpaths.
- Experiment records.
- Measurements.
- Calibration references.
- Demo configuration.
- Revision history.

Use versioned serialization.

Provide migration handling for previous project versions.

Do not break existing LumaForge projects.

A project must remain portable and reproducible.

Where practical, store enough information to rerun its simulation on another compatible installation.

---

# 29. TESTING AND PHYSICS VALIDATION

This milestone must include meaningful physics validation.

Visual plausibility is not sufficient.

## 29.1 Grating Tests

Validate diffraction-order positions against the grating equation.

Test:

- Multiple wavelengths.
- Multiple periods.
- Multiple incidence angles.
- Different diffraction orders.

## 29.2 Zone Plate Tests

Validate focal distance against analytical calculations.

Test:

- Different wavelengths.
- Different apertures.
- Different zone counts.
- Different focal distances.

## 29.3 Propagation Tests

Validate Fresnel and angular spectrum propagation against appropriate analytical or reference solutions.

Test numerical stability and sampling constraints.

## 29.4 Hologram Tests

Validate:

- Phase generation.
- Forward propagation.
- Reconstruction quality.
- Algorithm convergence.
- Numerical reproducibility.

## 29.5 Vortex Tests

Validate phase winding and expected intensity structure.

## 29.6 Beam-Shaping Tests

Validate target intensity distributions and energy accounting.

## 29.7 Multi-Condition Tests

Ensure the same optical structure is evaluated under each requested viewing or illumination condition.

## 29.8 Fabrication Tests

Test:

- Feature-limit calculations.
- Material compatibility.
- Process compatibility.
- Geometry generation.
- Export precision.
- Feasibility classifications.
- Calibration profile versioning.

## 29.9 Regression Tests

Run the complete existing LumaForge and relevant RESONANT test suites.

Do not regress:

- Existing optical design workflows.
- Existing project files.
- Existing geometric optics.
- Existing demos.
- Existing automation functionality.
- Existing packaging.

---

# 30. DOCUMENTATION

Create or update architecture and user documentation.

Required documentation:

- LumaForge optical architecture.
- Geometric versus wave optics.
- Wave propagation methods.
- Diffractive optical structures.
- Computer-generated holography.
- Hybrid optical systems.
- Inverse design.
- Fabrication process architecture.
- Fabrication feasibility.
- Material characterization.
- Calibration.
- Experimental workflows.
- Automation API.
- All nine demonstrations.

Include equations and references to established optical theory.

Clearly distinguish:

- Analytical theory.
- Numerical approximation.
- Simulated results.
- Manufacturer specifications.
- Experimentally measured results.

Do not present unvalidated performance claims as established capabilities.

---

# 31. IMPLEMENTATION PHASES

Implement this as a controlled architectural expansion.

Do not attempt to build every advanced capability simultaneously.

## Phase 0 — Audit and Architecture

- Complete repository audit.
- Identify reusable infrastructure.
- Establish architecture.
- Create ADRs.
- Define subsystem boundaries.
- Define data models.
- Establish the implementation plan.

## Phase 1 — Wave Optics Foundation

- Wave-field representation.
- FFT infrastructure.
- Fresnel propagation.
- Angular spectrum propagation.
- Basic grating simulation.
- Basic zone plate simulation.
- Numerical validation.

Deliver working A, B, and C demonstrations.

## Phase 2 — Diffractive Design

- Grating primitives.
- Zone plates.
- Phase structures.
- Microstructure visualization.
- Geometry generation.
- Fabrication feasibility foundation.

## Phase 3 — Phase Engineering and Beam Shaping

- Phase-only structures.
- Vortex beam.
- Basic inverse design.
- Beam-shaping optimization.
- Forward validation.

Deliver F and H.

## Phase 4 — Holography and Image Reconstruction

- CGH framework.
- Initial Gerchberg–Saxton implementation.
- Image reconstruction.
- Hidden-message design.
- Reconstruction metrics.

Deliver D and E.

## Phase 5 — Multi-Condition and Broadband Design

- Multiple target conditions.
- Angle-dependent optimization.
- Broadband spectral simulation.
- Structural color.
- Multi-condition validation.

Deliver G and I.

## Phase 6 — Fabrication Architecture

- Device registry.
- Process profiles.
- Material profiles.
- Calibration architecture.
- Export pipeline.
- Job generation.
- Manufacturing constraints.

Support the initial available laser through a configurable profile, without hardcoding assumptions about its capabilities.

## Phase 7 — Experimental Validation

- Measurement import.
- Image analysis.
- Prediction comparison.
- Experiment records.
- Calibration updates.
- Reporting.

## Phase 8 — Integration and Release

- Full regression.
- Performance review.
- Documentation.
- Demo verification.
- Packaging.
- Final acceptance audit.

Phases may be reorganized if repository dependencies require it, but the dependency order must remain sound.

---

# 32. ENGINEERING WORK MANAGEMENT

Follow the established RESONANT engineering workflow.

For every meaningful implementation increment:

- Create or update a work item.
- Record architecture decisions.
- Define acceptance criteria.
- Implement the smallest coherent change.
- Add appropriate tests.
- Run required builds.
- Run audits.
- Capture verification evidence.
- Update documentation.
- Complete the work item only when its acceptance criteria are satisfied.

Use existing repository conventions and tools, including `AGENTS.md`, claim scripts, ADRs, work records, and verification evidence where applicable.

Do not bypass repository ownership or task-claim procedures.

Do not claim completion based solely on successful compilation.

Do not mark a physical fabrication capability complete when only a theoretical simulation exists.

Do not commit incomplete or unverified work.

Commit and push only after the applicable verification and completion gates have passed.

If an external hardware dependency prevents full validation, document precisely what was tested, what remains untested, and why.

---

# 33. NON-GOALS AND SCOPE BOUNDARIES

This milestone establishes the computational design, simulation, fabrication-planning, and experimental architecture.

Do not attempt to:

- Build every possible laser driver.
- Support every commercial machine immediately.
- Claim nanoscale manufacturing from conventional laser marking.
- Assume every resin is suitable for optical applications.
- Assume every microstructure can be replicated using conventional molding.
- Implement full vector electromagnetic simulation unless justified by a concrete requirement and appropriate validation.
- Claim full-color holographic reconstruction without a validated physical and numerical basis.
- Automatically execute laser jobs without validated hardware integration and safety systems.
- Replace existing RESONANT functionality unnecessarily.

The architecture should make future expansion possible without pretending all future capabilities are already implemented.

---

# 34. FINAL ACCEPTANCE CRITERIA

The milestone is accepted only when all of the following are satisfied.

## Architecture

- LumaForge remains a standalone application.
- Shared RESONANT infrastructure is reused appropriately.
- Geometric and wave-optics engines have clear boundaries.
- Hybrid optics has a defined integration architecture.
- Fabrication and measurement systems are independent subsystems.
- Automation APIs expose the new operations.
- Project files remain versioned and portable.

## Optical Engineering

- Grating calculations are validated.
- Fresnel zone plate calculations are validated.
- Wave propagation is validated.
- Phase structures can be generated and simulated.
- At least one CGH method is implemented and validated.
- Forward simulation independently evaluates inverse-designed results.
- Hybrid simulation assumptions are documented.

## Fabrication

- Fabrication devices are represented by configurable profiles.
- Material profiles are versioned.
- Process capabilities are evaluated.
- Feasibility reports identify unsupported features.
- Geometry export preserves required precision.
- Direct and master/replication workflows are represented.
- Machine-specific execution is not assumed.

## Demonstrations

All nine demonstrations must be included:

- A — Rainbow Signature.
- B — Light Splitter.
- C — Flat Lens.
- D — Hidden Message.
- E — Holographic Portrait.
- F — Vortex Beam.
- G — Two Images, One Surface.
- H — Sculpted Light.
- I — Structural Color.

Each must have a working simulation, documentation, and feasibility assessment.

## User Experience

- The new workflows are accessible through the main LumaForge UI.
- Beginners can use guided workflows.
- Advanced parameters remain accessible.
- The Optical Playground uses actual simulations.
- The user can inspect and export generated structures.
- Results clearly identify theoretical, simulated, and measured capabilities.

## Verification

- Relevant builds pass.
- Relevant automated tests pass.
- Physics validation tests pass.
- Regression tests pass.
- All nine demos run.
- Documentation is complete.
- Work items and evidence are complete.
- Final engineering audit passes.

---

# 35. FINAL PRODUCT VISION

LumaForge should become a place where someone can begin with an idea about light and work toward a physical optical device.

A user should be able to say:

"I want this image to appear over there."

"I want a flat surface that focuses light."

"I want a piece of metal that creates a rainbow."

"I want this laser beam to become a ring."

"I want a microscopic structure that creates two different images depending on the viewing angle."

"I want a holographic pattern that reconstructs this image."

And LumaForge should help answer:

- What optical structure can accomplish this?
- What physics governs the effect?
- What will the actual output look like?
- How accurate is the simulation?
- What material should be used?
- What manufacturing technology can produce it?
- What will manufacturing limitations do to the result?
- How can the manufactured object be measured?
- How can the next iteration be improved?

The defining capability of LumaForge is not simply producing attractive optical designs.

It is connecting **desired optical behavior, mathematical design, physical simulation, manufacturable geometry, and measured experimental results** in one coherent engineering environment.

Build that foundation carefully.

Make it extensible.

Make it scientifically honest.

Make it approachable enough to explore and powerful enough to engineer real optical devices.

**LumaForge — Shape Light. Create Form.**

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: - (heuristic)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Create, Design, Generate, Implement
  - evidence: 'Create' [body]; 'Implement' [head]; 'capability' [head]; 'evolve' [head]; 'must allow' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: LumaForge Prompt 2, added by the owner during the LumaForge Prompt 1 work (REQ-CHAT-20261206-012..020). Its Phase 0 (audit and architecture) is this request; phases 1-8 are separate requests that refer to it.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

LumaForge Prompt 2, added by the owner during the LumaForge Prompt 1 work (REQ-CHAT-20261206-012..020). Its Phase 0 (audit and architecture) is this request; phases 1-8 are separate requests that refer to it.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000299
- Evidence: pending
