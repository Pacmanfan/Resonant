# The universal scientific visualization engine (RES-VIS)

**Owner of:** the scientific visualization data model (`src/core/visualization`),
the mapping of every physics result onto it (`src/core/coupling/VisualizationAdapters`),
and the visualization techniques, layers, presets, probes and views built on it
(Prompt 28, milestone 28).

**Requests:** REQ-CHAT-20261128-012 (the umbrella: Part I, the audit, and Part
II, the unified data model; RES-VIS-001..012). The prompt's further parts are
REQ-CHAT-20261128-013..032, each extending this document.
**Decision:** ADR-000248.

**Builds on:** `application_foundation.md` (the viewport and its render layers),
`living_wave_engine.md` (the volume layer and camera paths), `accounting.md`
(dimensions and units), `experiments.md` and `laboratory.md` (measurement
records and uncertainty), `architected_matter.md` (the material view).

The rule behind every requirement here: **a picture shows what the data
contains and says what it is.** The data model never invents a physical fact
that the source did not state; what is not known is declared unknown, with
the reason.

### RES-VIS-001 — Audit before the engine

The rendering, the data each solver produces, where values are copied, what
runs on the GPU and what on the CPU, and the limits of memory and precision are
audited against the code before anything is built
(`docs/visualization/VISUALIZATION_AUDIT.md`), with the reuse each later part
of the prompt makes of what exists.
*Verification:* the audit; `scripts/doc_integrity.py`.

### RES-VIS-002 — One data model, independent of rendering and physics

Every visualization dataset is described by one model in
`src/core/visualization`: no Qt, no OpenGL, no physics domain, no coupling,
nothing of the experiments or the laboratory. Results are mapped onto it only
in `src/core/coupling` (RES-VIS-012). Rendering techniques consume the model;
they never reach into a solver's result types.
*Verification:* `tools/check_layering.py`.

### RES-VIS-003 — Metadata on every dataset; nothing invented

Every dataset states its source solver and result, its physical quantity (an
id, a name and a unit that parses into SI dimensions, or the stated labels `dB`
and `FS`), its coordinate frame, its time description (static with what the
state stands for; a series with what its times count from; harmonic with its
frequency, phase convention and whether magnitudes are peak or RMS values),
its sampling resolution, how values between samples may be read, the
precision it was computed in, its provenance (computed, measured, synthetic,
derived, imported), its uncertainty by source (measurement, model, parameter,
numerical - never merged), its assumptions and its derivation. The facts that
may be missing - source solver, source result, uncertainty, resolution,
computed precision - are either stated or declared unknown with the reason;
a dataset that leaves one silently empty is invalid.
*Verification:* `VisualizationModel.UnitsMustParseAndMissingFactsMustBeDeclared`.

### RES-VIS-004 — Geometry with its connectivity

Datasets live on point sets, structured grids, cell meshes or sampled
(non-spatial) axes. A structured grid uses the solvers' convention (sample
(iu, iv, iw) at index iu + nu (iv + nv iw), unsampled axes allowed), so a
solver's array is used as it is. A mesh keeps its cells and their types
(vertices, lines, triangles, quadrilaterals, tetrahedra, 8- and 20-node
hexahedra in the node order of the structural model) and a region per cell;
regions (material, layer) and features (layer boundaries, interfaces,
outlines, directions) belong to the geometry, so every field on it shares
them. Inconsistent connectivity, regions and dependent grid axes are refused.
*Verification:* `VisualizationModel.GridsUseTheSolversIndexConventionAndMeshesKeepTheirConnectivity`.

### RES-VIS-005 — Fields: association, rank, symmetry, complex values, time, mask

A field dataset holds values at the points or in the cells of its geometry:
scalars, vectors (three components in the dataset's frame) or second-order
tensors (six symmetric components in a stated order, or nine), real or
complex, in one frame (static, harmonic) or a series of frames at increasing
instants, with an optional validity mask that says what an invalid value
means, and optional category names for index fields (materials). A tensor
keeps its storage order and its shear convention (engineering strain stores
twice the tensor component) and is rebuilt from its labels. Cell values are
cell-constant: a dataset that would interpolate them is invalid; values at the
nodes of 20-node hexahedra follow the element's shape functions.
*Verification:* `VisualizationModel.TensorsKeepTheirStorageOrderSymmetryAndShearConvention`,
`VisualizationModel.CellValuesAreNeverInterpolatedAndQuadraticElementsNeedTheirShapeFunctions`.

### RES-VIS-006 — Values wrap the solver's memory

Values are typed, strided views (single or double precision, real or complex,
8-bit and 32-bit integers) that keep their memory alive through a shared
owner, so a dataset can read a solver's storage in place: interleaved arrays,
one array per component, a member of an array of structures. A view that holds
a copy says so. The precision a solver stored is kept; derived values are
stored in the precision of their source.
*Verification:* `VisualizationModel.ViewsWrapForeignMemoryWithoutCopyingAndReadStridedMembers`;
pointer identity in every `VisualizationAdapters.*` test.

### RES-VIS-007 — Particle populations

A particle dataset holds positions at one or more instants and attributes
(velocity, acceleration, mass, charge, energy, temperature, material, species
or any other quantity with its unit and layout), constant or per frame, and
says whether the particles are simulated (their motion is physics) or
visualization tracers (they follow a named field and have no dynamics of their
own), and whether every particle keeps its identity from frame to frame.
*Verification:* `VisualizationModel.ParticlesSayWhetherTheyAreSimulatedOrTracers`.

### RES-VIS-008 — Derived quantities are named derivations

Magnitude (the phasor norm for complex vectors, said so), real and imaginary
parts, phase wrapped to (-pi, pi] (refused for real data, masked at zero
amplitude), unwrapping along a path, the instantaneous value Re{X e^{j phi}}
under the stated convention (refused under another), a stored component, the
von Mises equivalent of a stress, principal values and directions of a real
symmetric tensor (directions masked where a principal value is repeated), the
trace, and levels in dB with a stated reference and kind (root-power or power;
zero values masked, never clamped). Each result is a new dataset with provenance
`derived`, its quantity named for what it is, the source and the operation in
its derivation and its uncertainty declared not propagated. A tensor is never
reduced to a scalar except by one of these.
*Verification:* `VisualizationModel.PhaseIsWrappedToTheHalfOpenIntervalAndUnwrapsAlongAPath`,
`VisualizationModel.ComplexDerivationsFollowTheStatedConvention`,
`VisualizationModel.VonMisesOfUniaxialStressAndPureShearAndOnlyForAStress`,
`VisualizationModel.LevelsUseTheirReferenceAndMaskWhatHasNoLevel`.

### RES-VIS-009 — Frame transforms of vectors and tensors

A rigid transform (a proper rotation and a translation; reflections and
stretches refused) expresses a dataset in another named frame: positions move,
vectors rotate (R v), tensors rotate (R T R^T, an engineering-shear strain as
the tensor strain), scalars are kept without a copy; the transform is recorded.
*Verification:* `VisualizationModel.PrincipalValuesTraceAndVonMisesAreInvariantUnderARotation`,
`VisualizationModel.AnEngineeringShearStrainRotatesAsTheTensorStrain`.

### RES-VIS-010 — Sampling honours the interpolation

A dataset read at a position follows its stated interpolation: none (values
only at samples), nearest, linear (trilinear on grids; the linear shape
functions of lines, triangles, tetrahedra, quadrilaterals and hexahedra),
cell-constant (the containing cell's value, never blended with a neighbour) or
the element's own shape functions (quadratic 20-node hexahedra). A sample says
whether the position is in the domain, whether a value exists there, which
samples and weights made it and why not; masked samples are never blended in.
*Verification:* `VisualizationModel.GridSamplingHonoursTheInterpolationAndTheMask`,
`VisualizationModel.MeshSamplingUsesTheCellsShapeFunctions`,
`VisualizationModel.AxisDatasetsHaveValuesOnlyWhereTheyWereSampled`.

### RES-VIS-011 — Validation and a versioned JSON form

Every dataset validates as a whole (metadata, geometry, layout, values per
frame and component, time against frames, interpolation against association,
mask, categories, per-sample uncertainty). The JSON form
(`resonant.vis-dataset`, version 1) writes everything, every value in its
stored type, non-finite values by name; reading it back gives the same values
bit for bit and the same document; a newer version is refused with the reason.
*Verification:* `VisualizationModel.DatasetsRoundTripThroughJsonBitForBit`.

### RES-VIS-012 — Adapters for the existing results

`src/core/coupling/VisualizationAdapters` maps: the acoustic pressure phasors
(masked near sources); the full-wave snapshots as a time series, the per-cell
peak and exposure, the harmonic field and the material map; the
electromagnetic E and H phasor fields (masked where the radiator models do not
apply); the layered solid's 20-node mesh with one region per layer, its nodal
displacement and its element-centre stress tensors; the material view's field
with its regions, layer boundaries, interfaces and directions; measurement
records (time series, spectra, power spectra, transfer functions, sweeps) on
their axis with the uncertainty budget by source and per-sample uncertainty;
the atoms of a structure and a molecular-dynamics trajectory (recorded on
request, `MdSettings::trajectoryEvery`) as simulated particles. Each wraps the
result's memory where its layout allows and states what it copies; each
dataset validates, and the values read through it agree with independent
values (closed form, the module's own derived quantities, the run's own
energy).
*Verification:* `VisualizationAdapters.*` (tests/core/test_visualization_adapters.cpp).
