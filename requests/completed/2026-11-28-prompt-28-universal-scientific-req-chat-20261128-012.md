# Request: # PROMPT 28 — UNIVERSAL SCIENTIFIC VISUALIZATION ENGINE
## Project: RESONANT — W

**Request ID:** REQ-CHAT-20261128-012
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:33:40-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 28 — UNIVERSAL SCIENTIFIC VISUALIZATION ENGINE
## Project: RESONANT — Wave Field Engineering Studio

# MISSION

Implement a comprehensive, general-purpose scientific visualization engine within RESONANT.

This is a major architectural milestone.

RESONANT must evolve beyond conventional engineering plots, colored simulation surfaces, and basic three-dimensional geometry rendering.

It must become an environment in which complex physical phenomena can be explored through multiple simultaneous visualization techniques.

The objective is to make physical fields, particles, waves, energy transfer, material structures, tensor quantities, and time-dependent behavior visually understandable and scientifically explorable.

The visualization engine must serve the entire application.

It must support existing physics engines and automatically accommodate future additions, including:

- Acoustic simulation.
- Electromagnetic simulation.
- RF and antenna engineering.
- FDTD and Yee solvers.
- Mechanical and structural simulation.
- Resonance engineering.
- Thermal simulation.
- Piezoelectric conversion.
- Thermoelectric conversion.
- Magnetostrictive conversion.
- Photovoltaic conversion.
- Functional material architectures.
- Multiscale materials.
- Experimental measurements.
- Optimization results.
- Energy accounting.

Do not implement isolated visualization features inside individual physics modules.

Create a unified visualization architecture.

**The scientific data model must be independent of the rendering technique.**

---

# PART I — ARCHITECTURAL AUDIT

Before implementation:

1. Read AGENTS.md and applicable engineering instructions.
2. Inspect the current rendering architecture.
3. Identify the existing graphics API and GPU capabilities.
4. Inspect the current geometry and field representations.
5. Inspect how simulation results are stored and accessed.
6. Inspect existing graphing, plotting, and viewport components.
7. Review Demo Studio and its visualization dependencies.
8. Review recent material architecture, experimental laboratory, and coupled physics work.
9. Identify opportunities to reuse existing infrastructure.

Produce an architecture and gap report.

Determine:

- Which visualization techniques already exist.
- Which data types are currently supported.
- Which rendering operations are GPU accelerated.
- Which operations currently require CPU processing.
- Where simulation data is copied unnecessarily.
- Existing limitations involving memory, precision, and performance.

Do not duplicate functioning systems unnecessarily.

Preserve existing application behavior.

---

# PART II — UNIFIED SCIENTIFIC VISUALIZATION DATA MODEL

This is the foundation of the entire milestone.

Implement a common data representation capable of describing all supported physical quantities.

## 2.1 Scalar fields

Support spatial and temporal scalar fields.

Examples:

- Acoustic pressure.
- Electric potential.
- Magnetic potential.
- Temperature.
- Density.
- Charge density.
- Energy density.
- Stress magnitude.
- Strain magnitude.
- Material properties.
- Particle concentration.
- Probability density.
- Absorption.
- Dissipation.

Support:

- 1D.
- 2D.
- 3D.
- Surface-defined fields.
- Mesh-defined fields.
- Time-dependent fields.

## 2.2 Vector fields

Support:

- Electric field.
- Magnetic flux density.
- Magnetic field intensity.
- Fluid velocity.
- Particle velocity.
- Mechanical displacement.
- Heat flux.
- Energy flux.
- Poynting vector.
- Magnetization.
- Polarization.
- Wave propagation direction.

Preserve coordinate systems and units.

## 2.3 Tensor fields

Support tensor representations for:

- Stress.
- Strain.
- Elastic stiffness.
- Thermal conductivity.
- Electrical conductivity.
- Permittivity.
- Permeability.
- Diffusion.
- Other applicable constitutive quantities.

Support:

- Tensor rank.
- Component representation.
- Coordinate transformations.
- Symmetry information.
- Eigenvalues.
- Eigenvectors.
- Principal directions.

Do not flatten tensor information into scalar values without explicitly identifying the derived quantity.

## 2.4 Complex-valued fields

This is particularly important for electromagnetic and wave simulation.

Support complex-valued fields:

- Real component.
- Imaginary component.
- Magnitude.
- Phase.
- Real and imaginary decomposition.
- Complex vector fields.
- Frequency-domain quantities.

Provide visualization strategies for both phase and magnitude.

Ensure phase wrapping is handled correctly.

## 2.5 Particle datasets

Support independent particle populations.

Each particle may contain:

- Position.
- Velocity.
- Acceleration.
- Mass.
- Charge.
- Energy.
- Temperature.
- Material identity.
- Particle type.
- Time history.
- Optional custom attributes.

Distinguish actual simulated particles from visualization tracers.

## 2.6 Geometry and mesh datasets

Support:

- Points.
- Lines.
- Triangles.
- Surface meshes.
- Volumetric meshes.
- Structured grids.
- Unstructured grids.
- Material regions.
- Layer boundaries.
- Interfaces.
- Microstructure geometry.

Preserve connectivity and spatial indexing.

## 2.7 Metadata and provenance

Every visualization dataset must preserve:

- Source solver.
- Source simulation.
- Physical quantity.
- Units.
- Coordinate system.
- Spatial dimensions.
- Temporal information.
- Sampling resolution.
- Interpolation method.
- Precision.
- Data provenance.
- Uncertainty information where available.

The visualization engine must never invent missing physical information.

---

# PART III — SCALAR FIELD VISUALIZATION

Implement a comprehensive scalar-field visualization subsystem.

## 3.1 Color-mapped surfaces

Support configurable color-mapped surfaces.

Include:

- Continuous color maps.
- Discrete color maps.
- Sequential color maps.
- Diverging color maps.
- Cyclic color maps.
- Logarithmic scaling.
- Linear scaling.
- Symmetric scaling around zero.
- Automatic and fixed numerical ranges.

Provide:

- Color legends.
- Units.
- Numerical minimum and maximum.
- Threshold controls.
- Transparency.
- Interpolation controls.

Support custom color-map definitions.

## 3.2 Density maps

Implement 2D and 3D density maps.

Support:

- Spatial density.
- Particle density.
- Energy density.
- Charge density.
- Acoustic intensity.
- Thermal distributions.
- Material property distributions.

Provide heat-map rendering and configurable density contours.

## 3.3 Contour visualization

Support:

- Filled contours.
- Contour lines.
- Multiple contour levels.
- Automatic level selection.
- User-defined levels.
- Moving contour thresholds.
- Contour labels.

## 3.4 Isosurfaces

Implement three-dimensional isosurface extraction.

Support:

- Single isosurfaces.
- Multiple nested surfaces.
- Multiple independent thresholds.
- Transparency.
- Surface smoothing where appropriate.
- Surface normals.
- Time-dependent isosurfaces.

Use appropriate algorithms such as Marching Cubes or equivalent methods.

Do not smooth away meaningful discontinuities.

---

# PART IV — VOLUMETRIC CLOUD AND SMOKE VISUALIZATION

This is a major priority.

Implement genuine three-dimensional volumetric rendering.

The goal is to make it possible to see the internal structure of a physical field rather than only its exterior surfaces.

## 4.1 Volume rendering

Support:

- Scalar volumes.
- Density volumes.
- Intensity volumes.
- Temperature volumes.
- Pressure volumes.
- Energy-density volumes.
- Charge-density volumes.
- Material property volumes.

Use GPU-accelerated volume rendering.

Investigate ray marching and appropriate alternatives.

## 4.2 Transfer functions

Provide interactive transfer-function controls.

Control:

- Color.
- Opacity.
- Brightness.
- Density threshold.
- Contrast.
- Gradient response.
- Transparency.
- Dynamic range.

Support nonlinear transfer functions.

Provide editable transfer-function curves.

## 4.3 Cloud and smoke appearances

Provide visualization presets:

- Soft volumetric clouds.
- Dense smoke.
- Fine mist.
- Luminous energy clouds.
- Transparent field density.
- High-contrast scientific volume.
- Multilayer volume.

These must remain data-driven representations.

Do not introduce physically misleading smoke motion or density behavior when the source dataset does not contain it.

## 4.4 Volume clipping

Support:

- Orthogonal clipping.
- Arbitrarily oriented clipping planes.
- Multiple clipping planes.
- Clipping boxes.
- Interactive volume cropping.
- Region isolation.

## 4.5 Volume performance

Implement:

- Adaptive sampling.
- Empty-space skipping where appropriate.
- Progressive rendering.
- Level of detail.
- GPU memory management.
- Large-volume handling.
- Frame-to-frame coherence.

Do not require a full copy of a large simulation volume for each visualization.

---

# PART V — PARTICLE VISUALIZATION ENGINE

Implement a GPU-accelerated particle renderer.

## 5.1 Particle rendering

Support:

- Points.
- Spheres.
- Billboards.
- Instanced geometry.
- Velocity-aligned particles.
- Directional particles.
- Custom glyphs.

Particle properties must be independently configurable.

## 5.2 Visual encoding

Support:

- Color by velocity.
- Color by energy.
- Color by charge.
- Color by temperature.
- Color by particle type.
- Size by mass.
- Size by energy.
- Opacity by density.
- Direction by velocity.
- Trail length by persistence or history.

Provide user-configurable mappings.

## 5.3 Particle trajectories

Implement:

- Trajectory lines.
- Historical trails.
- Animated trajectories.
- Velocity vectors.
- Acceleration vectors.
- Particle selection.
- Individual particle inspection.

Support time-dependent particle datasets.

## 5.4 Particle animation

Support:

- Time-controlled playback.
- Speed controls.
- Pause.
- Reverse playback where data supports it.
- Time scrubbing.
- Trail persistence.
- Particle emission visualization where supported by actual simulation data.

## 5.5 Performance

Use GPU instancing and efficient buffers.

Target support for hundreds of thousands of visible particles and investigate scaling toward millions, subject to hardware capabilities.

Provide configurable limits and performance reporting.

Do not create a separate GUI object for each particle.

---

# PART VI — VECTOR FIELD VISUALIZATION

Implement a comprehensive vector-field visualization subsystem.

## 6.1 Vector glyphs

Support:

- Arrows.
- Cones.
- Lines.
- Ribbons.
- Oriented glyphs.
- Hedgehog plots.
- Magnitude-scaled glyphs.
- Direction-only glyphs.

Allow independent control of:

- Density.
- Scale.
- Size.
- Color.
- Opacity.
- Sampling.
- Normalization.

## 6.2 Vector field overlays

Allow multiple vector fields to be displayed simultaneously.

Examples:

- Electric and magnetic fields.
- Velocity and acceleration.
- Stress principal directions and displacement.
- Heat flux and temperature gradient.
- Mechanical displacement and energy flux.

Each field must have independently configurable rendering.

## 6.3 Streamlines

Implement vector-field streamline generation.

Support:

- Forward integration.
- Backward integration.
- Bidirectional integration.
- Seed points.
- Seed grids.
- Region-based seeding.
- Integration tolerances.
- Maximum path lengths.
- Termination criteria.

Support appropriate numerical integration methods.

## 6.4 Pathlines

Implement time-dependent particle pathlines.

Keep pathlines distinct from instantaneous streamlines.

## 6.5 Streaklines

Support streakline generation when the underlying time-dependent vector data permits it.

## 6.6 Animated flow

Support:

- Moving particles along streamlines.
- Directional flow indicators.
- Animated ribbons.
- Velocity-dependent animation.
- Time-dependent vector evolution.

## 6.7 Line Integral Convolution

Implement Line Integral Convolution visualization.

LIC must provide a continuous texture-based representation of vector-field direction.

Support:

- 2D LIC.
- 3D-compatible LIC strategies where appropriate.
- Animated LIC for time-dependent fields.
- Texture-length controls.
- Contrast.
- Color mapping.
- Overlay combinations.

Ensure LIC is mathematically consistent with the supplied vector field.

---

# PART VII — TENSOR VISUALIZATION

Implement tensor-aware visualization.

## 7.1 Tensor glyphs

Support:

- Ellipsoids.
- Principal-axis glyphs.
- Tensor orientation glyphs.
- Anisotropic glyphs.
- Eigenvector representations.

## 7.2 Principal quantities

Display:

- Principal values.
- Principal directions.
- Invariants.
- Trace.
- Determinant where applicable.
- Von Mises stress as an explicitly derived quantity.
- Other relevant derived tensor measures.

## 7.3 Spatial tensor fields

Allow tensor glyphs to be sampled throughout a structure.

Support density controls and selection of individual tensor components.

## 7.4 Material anisotropy

Support visualizing directional material properties.

For example:

- Directional thermal conductivity.
- Anisotropic elasticity.
- Dielectric anisotropy.
- Magnetic anisotropy.
- Diffusion tensors.

The rendering must preserve coordinate-system meaning.

---

# PART VIII — WAVE AND PHASE VISUALIZATION

Develop dedicated visualization techniques for wave physics.

## 8.1 Wavefronts

Support:

- Propagating wavefront surfaces.
- Phase fronts.
- Amplitude envelopes.
- Reflected waves.
- Refracted waves.
- Diffracted waves.
- Standing waves.

## 8.2 Phase visualization

Support cyclic phase color maps.

Allow simultaneous visualization of:

- Phase by hue.
- Magnitude by brightness.
- Amplitude by opacity.

Provide phase wrapping controls.

## 8.3 Interference

Provide visualization of:

- Constructive interference.
- Destructive interference.
- Standing-wave nodes.
- Antinodes.
- Spatial interference patterns.

## 8.4 Wave propagation animation

Support:

- Time-dependent wave propagation.
- Frequency-domain phase animation.
- Group and phase velocity visualization.
- Wave packet propagation where supported.
- Multiple frequency components.

Do not infer group velocity from phase velocity or vice versa.

---

# PART IX — STRUCTURAL AND MATERIAL VISUALIZATION

## 9.1 Deformation rendering

Support actual geometry deformation.

Display:

- Displacement.
- Deformed shape.
- Reference shape.
- Exaggerated deformation.
- Time-dependent deformation.
- Modal deformation.
- Thermal expansion.
- Buckling modes.
- Elastic wave propagation.

Allow user selection of deformation scale.

Always distinguish exaggerated displacement from actual physical displacement.

## 9.2 Stress and strain

Support:

- Stress contours.
- Strain contours.
- Principal stresses.
- Principal strain directions.
- Tensor glyphs.
- Surface and volume rendering.
- Cross-sectional stress maps.

## 9.3 Layered materials

Support visualization of:

- Material regions.
- Layer stacks.
- Coatings.
- Interfaces.
- Graded properties.
- Directional material fields.
- Delamination.
- Interface failure where modeled.

## 9.4 Microstructure

Prepare visualization support for:

- Grains.
- Grain boundaries.
- Defects.
- Inclusions.
- Porosity.
- Phase distributions.
- Dislocations.

Distinguish actual atomistic representations from continuum-scale approximations.

---

# PART X — ADVANCED ANALYTICAL VISUALIZATION

Implement additional visualization families.

## 10.1 Phase-space plots

Support multidimensional state-space visualization.

Examples:

- Position versus velocity.
- Displacement versus force.
- Current versus voltage.
- Energy versus phase.
- Coupled oscillator state trajectories.

Support:

- Trajectory history.
- Direction indicators.
- Multiple initial conditions.
- Fixed points where mathematically appropriate.
- Periodic orbits.
- Poincare sections where applicable.

## 10.2 Spectrograms

Implement time-frequency visualization.

Support:

- STFT spectrograms.
- Configurable windows.
- Window overlap.
- Frequency scaling.
- Logarithmic frequency.
- Dynamic range.
- Time-frequency selection.

## 10.3 Wavelet visualization

Where appropriate, implement continuous wavelet analysis.

Support time-frequency or time-scale visualization.

## 10.4 Modal analysis visualization

Support:

- Mode shapes.
- Modal participation.
- Modal displacement.
- Mode comparison.
- Mode animation.
- Frequency labeling.
- Modal energy where available.

## 10.5 Uncertainty visualization

This is a major requirement.

Support visualization of:

- Confidence intervals.
- Prediction envelopes.
- Variance fields.
- Standard deviation.
- Uncertainty volumes.
- Spatial confidence maps.
- Measurement uncertainty.
- Model uncertainty.
- Parameter uncertainty.

Possible techniques:

- Transparency.
- Color intensity.
- Uncertainty envelopes.
- Error bars.
- Confidence contours.
- Uncertainty bands.

Do not conflate different sources of uncertainty.

## 10.6 Sensitivity visualization

Support:

- Parameter sensitivity maps.
- Spatial sensitivity.
- Local sensitivity.
- Global sensitivity results where available.
- Parameter influence rankings.

## 10.7 Residual visualization

Support experimental versus predicted comparisons.

Display:

- Measurement values.
- Predicted values.
- Residual fields.
- Relative error.
- Normalized residuals.
- Spatial disagreement.
- Frequency-dependent disagreement.

Ensure zero or near-zero denominators are handled correctly.

---

# PART XI — ENERGY FLOW VISUALIZATION

Integrate with the energy-accounting architecture.

## 11.1 Spatial energy flow

Visualize:

- Energy flux.
- Poynting vectors.
- Heat flux.
- Mechanical energy transfer.
- Acoustic intensity.
- Stored energy density.
- Dissipation.

Use appropriate vector and volume representations.

## 11.2 System energy flow

Implement a Sankey-style visualization.

Represent:

- Input energy.
- Conversion stages.
- Transferred energy.
- Stored energy.
- Output energy.
- Dissipation.
- Unaccounted numerical residuals.

Support time-dependent energy flow where the underlying accounting data permits it.

## 11.3 Multiphysics energy pathways

Allow multiple conversion stages to be linked.

Example:

Acoustic → Mechanical → Piezoelectric → Electrical.

Each conversion stage must display actual calculated energy quantities.

## 11.4 Conservation visualization

Display:

- Initial energy.
- Final energy.
- Transferred energy.
- Dissipated energy.
- Stored energy.
- Conservation residual.

Provide numerical values and a clear accounting status.

---

# PART XII — INTERACTIVE SCIENTIFIC EXPLORATION

The visualization engine must be interactive.

## 12.1 Field probes

Implement a universal field probe.

Selecting a location must display all available physical quantities at that point.

Include:

- Coordinates.
- Units.
- Scalar values.
- Vector components.
- Tensor components.
- Complex magnitude and phase.
- Time.
- Uncertainty.
- Data source.

## 12.2 Probe trajectories

Allow users to define a path through a field.

Generate plots of physical quantities along that path.

Support:

- Straight lines.
- Arbitrary paths.
- Polyline paths.
- Surface paths where appropriate.
- Time-dependent sampling.

## 12.3 Linked views

Implement coordinated views.

Examples:

- 3D viewport linked to 2D slices.
- Field probe linked to numerical plots.
- Geometry selection linked to material properties.
- Simulation time linked to all visible views.
- Frequency selection linked to field visualization.
- Measurement selection linked to residual maps.

## 12.4 Comparison

Support:

- Two simulation runs.
- Multiple simulation runs.
- Before and after optimization.
- Before and after calibration.
- Simulation versus measurement.

Provide overlay and difference modes.

## 12.5 Time controls

Provide a universal timeline.

Support:

- Play.
- Pause.
- Stop.
- Reverse where supported.
- Step forward.
- Step backward.
- Time scrubbing.
- Playback speed.
- Loop.
- Time bookmarks.

All linked visualizations must remain temporally synchronized.

## 12.6 Measurement tools

Support:

- Distance.
- Angle.
- Area.
- Volume.
- Coordinate measurement.
- Field magnitude.
- Line integral where mathematically appropriate.
- Surface integral where mathematically appropriate.
- Volume integral where mathematically appropriate.

Use physical units.

---

# PART XIII — VISUALIZATION LAYER MANAGER

Implement a dedicated visualization layer manager.

Users must be able to combine multiple visualization techniques in one viewport.

Each layer should have:

- Visibility.
- Rendering technique.
- Data source.
- Physical quantity.
- Color map.
- Opacity.
- Scale.
- Sampling density.
- Thresholds.
- Units.
- Time source.
- Rendering quality.

Support layer ordering where relevant.

Allow saving and restoring visualization configurations.

Example configuration:

- Volume rendering: acoustic pressure.
- Isosurfaces: selected pressure thresholds.
- Vector glyphs: particle velocity.
- Streamlines: energy flux.
- Geometry: physical structure.
- Probe: selected spatial coordinate.
- Graph: pressure versus time.

All visual layers must reference the same underlying simulation state where appropriate.

---

# PART XIV — VISUALIZATION PERSONALITIES AND PRESETS

Implement reusable presentation styles.

These are presets built on the same rendering infrastructure, not separate rendering engines.

## 14.1 Engineering

- Technical meshes.
- Dimensions.
- Units.
- Contours.
- Geometry.
- Numerical labels.
- Boundary conditions.
- Precise measurement overlays.

## 14.2 Cinematic

- Volumetric clouds.
- Luminous field lines.
- Animated particles.
- Dramatic but accurate color mapping.
- Smooth camera movement.
- High-quality transparency.
- Carefully controlled lighting.

## 14.3 Analytical

- Dense vector fields.
- Probe values.
- Cross-sections.
- Linked plots.
- Residual maps.
- Uncertainty overlays.

## 14.4 Material Science

- Microstructure.
- Layers.
- Grains.
- Defects.
- Interfaces.
- Anisotropy.
- Material property fields.

## 14.5 Custom

Allow users to save their own combinations.

---

# PART XV — COLOR AND MULTIDIMENSIONAL VISUAL ENCODING

Implement a configurable visual-encoding system.

Users must be able to map physical quantities to:

- Hue.
- Brightness.
- Opacity.
- Size.
- Orientation.
- Length.
- Texture.
- Animation speed.
- Trail persistence.
- Surface deformation.

Support multiple simultaneous encodings.

Example electromagnetic visualization:

- Electric field direction: vector orientation.
- Electric field magnitude: vector length.
- Electric field phase: hue.
- Magnetic field: separate glyph representation.
- Energy flux: animated streamlines.
- Field intensity: volume rendering.

Ensure legends explain every encoding.

Do not use misleading color maps.

Provide color-blind-friendly presets and scientifically appropriate cyclic maps for phase.

Color maps must never replace access to actual numerical data.

---

# PART XVI — GPU PERFORMANCE AND RENDERING INFRASTRUCTURE

This is a critical engineering requirement.

Audit the current graphics stack before selecting new dependencies.

## 16.1 GPU acceleration

Prioritize GPU acceleration for:

- Volume rendering.
- Particle rendering.
- Vector glyph rendering.
- Streamlines where appropriate.
- Surface rendering.
- Isosurface rendering.
- LIC.
- Transparency.
- Large field datasets.

## 16.2 Data management

Implement efficient handling of large scientific datasets.

Support:

- Zero-copy access where feasible.
- GPU-resident data.
- Efficient buffers.
- Progressive loading.
- Streaming.
- Caching.
- Data reuse.
- Memory budgeting.

## 16.3 Level of detail

Provide adaptive quality controls.

Examples:

- Particle sampling.
- Vector glyph decimation.
- Volume sampling resolution.
- Mesh simplification.
- Adaptive rendering quality.

## 16.4 Performance diagnostics

Expose:

- Frame rate.
- GPU memory usage where available.
- CPU memory usage.
- Rendering time.
- Data preparation time.
- Dataset dimensions.
- Active layer count.

## 16.5 Hardware compatibility

Support graceful fallback where GPU features are unavailable.

Do not silently substitute a lower-quality visualization without communicating the change.

---

# PART XVII — VISUALIZATION CONFIGURATION AND REPRODUCIBILITY

Every visualization configuration must be serializable.

Save:

- Selected dataset.
- Selected physical quantity.
- Rendering technique.
- Color mapping.
- Transfer functions.
- Layer stack.
- Camera position.
- Camera orientation.
- Probe locations.
- Slice definitions.
- Time position.
- Playback settings.
- Display options.
- Relevant rendering parameters.

A saved visualization must be reproducible.

Provide import/export of visualization presets.

The configuration must be versioned and migrated appropriately.

---

# PART XVIII — DEMO STUDIO INTEGRATION

The existing Demo Studio is operational and tested.

Do not rebuild it.

Extend it to use the new visualization engine.

Ensure demonstrations can:

- Select visualization layers.
- Change rendering techniques.
- Animate fields.
- Control camera movements.
- Synchronize plots and 3D views.
- Display field probes.
- Transition between visualization configurations.
- Save presentation states.
- Restore previous states.
- Capture deterministic screenshots.

Audit all eight existing demos, A–H.

Preserve their functionality.

Identify which new visualization techniques materially improve each existing demonstration.

Prepare the foundation for new demos:

- Electric Bell.
- Energy-Focusing Metamaterial.
- Architected Matter.
- Experimental Calibration and Validation.
- Energy Accounting.
- Resonant Pendulum.

Do not fabricate missing physics to complete these demos.

---

# PART XIX — GUI INTEGRATION

Create a coherent visualization workspace.

The user should not need to open a separate application to use advanced visualization capabilities.

Provide:

- Visualization layer manager.
- Rendering technique selector.
- Physical quantity selector.
- Color-map editor.
- Transfer-function editor.
- Probe tools.
- Time controls.
- Slice controls.
- Camera controls.
- Comparison controls.
- Visualization preset browser.

Avoid overcrowding the primary workspace.

Use contextual panels and expandable controls.

Provide useful defaults.

New visualization features must be discoverable without overwhelming existing users.

---

# PART XX — TESTING AND SCIENTIFIC VALIDATION

Every visualization method must be tested against known mathematical or geometric cases.

## 20.1 Data model tests

Test:

- Scalar datasets.
- Vector datasets.
- Tensor datasets.
- Complex datasets.
- Particle datasets.
- Mesh datasets.
- Time-dependent datasets.
- Uncertainty metadata.
- Unit conversions.
- Coordinate transformations.

## 20.2 Algorithm tests

Test:

- Isosurface extraction.
- Volume sampling.
- Interpolation.
- Streamline integration.
- Pathline integration.
- Tensor eigendecomposition.
- Phase mapping.
- LIC.
- Contour generation.
- Field probing.
- Temporal interpolation.

## 20.3 Rendering tests

Test:

- Color mapping.
- Transparency.
- Multiple layers.
- Volume rendering.
- Particle rendering.
- Vector glyphs.
- Deformation.
- Camera behavior.
- Large datasets.
- GPU fallback.

## 20.4 Scientific correctness

Visualization must not alter simulation results.

Verify:

- Correct physical units.
- Correct coordinate systems.
- Correct field magnitudes.
- Correct phase handling.
- Correct tensor transformations.
- Correct interpolation behavior.
- Correct temporal alignment.

Exaggerated visualization must be clearly distinguished from physical scale.

## 20.5 GUI testing

Add automated GUI coverage for:

- Creating layers.
- Editing layer properties.
- Switching visualization techniques.
- Using probes.
- Changing time.
- Comparing simulations.
- Saving and restoring configurations.
- Loading existing demos.

## 20.6 Performance benchmarks

Create benchmark datasets with increasing complexity.

Measure:

- Rendering time.
- Memory usage.
- Frame rate.
- GPU utilization where available.
- Dataset loading.
- Interaction latency.

Document tested hardware and dataset dimensions.

Do not claim million-particle or large-volume performance without actual benchmark evidence.

---

# PART XXI — DOCUMENTATION

Update:

- Architecture documentation.
- Visualization API documentation.
- Physics-to-visualization data contracts.
- Visualization technique reference.
- Color-map documentation.
- Units and coordinate-system documentation.
- Performance guidance.
- GUI user documentation.
- Demo Studio documentation.
- Example projects.

Create a visualization catalog showing:

1. Technique.
2. Supported data types.
3. Appropriate physical applications.
4. Limitations.
5. Performance characteristics.
6. Example usage.

Provide screenshots for the new visualization techniques.

Ensure screenshots are generated from actual application output.

---

# PART XXII — IMPLEMENTATION STRATEGY

This is a substantial milestone.

Use the existing request-management framework.

Break implementation into independently verifiable requests.

Suggested implementation order:

1. Architectural audit and unified data model.
2. Scalar fields and color mapping.
3. Vector fields and glyphs.
4. Volume rendering and density clouds.
5. Particle visualization.
6. Streamlines, pathlines, streaklines and LIC.
7. Isosurfaces and cross-sections.
8. Tensor visualization.
9. Complex fields and wavefront visualization.
10. Structural deformation and material visualization.
11. Phase-space and spectral visualization.
12. Uncertainty and sensitivity visualization.
13. Energy-flow visualization.
14. Interactive probes and linked views.
15. Visualization layer manager.
16. Visualization presets and multidimensional encoding.
17. GPU optimization and diagnostics.
18. Serialization and reproducibility.
19. Demo Studio integration.
20. GUI integration.
21. Documentation and comprehensive audit.

Parallelize where useful.

Assign clear ownership of shared interfaces and rendering resources.

Do not allow parallel agents to independently redesign the common data model.

Integrate continuously.

---

# COMPLETION REQUIREMENTS

Every completed request must pass the appropriate T2 verification tier.

This includes:

- Core tests.
- GUI tests.
- CMake build.
- CTest.
- Relevant audits.
- Completion gate.

Commit and push completed work according to project conventions.

Do not leave untracked implementation changes.

Preserve existing application functionality.

Update:

- IMPLEMENTATION_STATUS.md.
- Architecture documentation.
- ADR records.
- WORK records.
- VER evidence.

Do not describe an architectural placeholder as a functioning visualization technique.

For each technique, explicitly record whether it is:

1. Implemented and verified.
2. Implemented with limitations.
3. Architecturally prepared.
4. Not implemented.

---

# FINAL ACCEPTANCE CRITERIA

The milestone is complete when:

- A unified scientific visualization data model exists.
- Scalar, vector, tensor, complex, particle, mesh and volumetric datasets are supported.
- Multiple visualization techniques can be combined in one viewport.
- Volumetric cloud and smoke rendering works.
- Particle rendering is GPU accelerated.
- Vector glyphs and streamlines work.
- LIC is operational.
- Isosurfaces and cross-sections work.
- Tensor glyphs preserve mathematical meaning.
- Complex phase and magnitude can be visualized simultaneously.
- Wavefronts and interference patterns can be explored.
- Structural deformation is visualized correctly.
- Material architectures and graded properties can be displayed.
- Phase-space and spectral visualizations are operational.
- Uncertainty, sensitivity and residual visualizations are supported.
- Energy-flow visualizations integrate with the energy ledger.
- Field probes and linked views work.
- Visualization layers can be saved and restored.
- Presets are operational.
- Demo Studio uses the new visualization engine.
- All eight existing demos continue to work.
- New GUI workflows are tested.
- Performance is measured and documented.
- Documentation and evidence are complete.

# THE VISION

RESONANT should become an environment where the user can look inside a physical system and understand what is happening.

A user should be able to see:

- Waves moving through a structure.
- Fields interacting in three dimensions.
- Energy concentrating in particular regions.
- Particles moving through physical fields.
- Stress propagating through layered materials.
- Anisotropic properties changing with direction.
- Resonant modes emerging.
- Energy converting between physical domains.
- Uncertainty revealing where a model is insufficient.
- Experimental observations compared directly against predictions.

The same scientific dataset should be explorable through multiple mathematically appropriate visual representations.

A researcher should be able to use the same engine for rigorous numerical investigation that a presenter uses to communicate a remarkable physical phenomenon.

**Scientific accuracy is non-negotiable. Visual quality is a first-class engineering requirement.**

Build the visualization infrastructure that will allow RESONANT to show the physical world in ways that are both scientifically meaningful and visually extraordinary.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement, evolve, milestone, must become
  - evidence: 'Implement' [head]; 'milestone' [head]; 'evolve' [head]; 'must become' [head]; 'objective' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this as a prompt and process in order' (sent while REQ-CHAT-20261128-002, the Prompt 27 process change, was in progress). Queued after the Prompt 27 phase requests REQ-CHAT-20261128-001..011. Processed as the prompt's 21 implementation steps, each its own request; this one carries the full statement and step 1 (Part I audit, Part II unified data model). Overlap: Prompt 27's phase 7 (REQ-CHAT-20261128-008, 3D visualization) comes first in order and builds its visualization as the first

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this as a prompt and process in order' (sent while REQ-CHAT-20261128-002, the Prompt 27 process change, was in progress). Queued after the Prompt 27 phase requests REQ-CHAT-20261128-001..011. Processed as the prompt's 21 implementation steps, each its own request; this one carries the full statement and step 1 (Part I audit, Part II unified data model). Overlap: Prompt 27's phase 7 (REQ-CHAT-20261128-008, 3D visualization) comes first in order and builds its visualization as the first slice of this unified data model, so that nothing is done twice.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000068
- Evidence: pending
