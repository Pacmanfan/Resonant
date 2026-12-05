# The universal scientific visualization engine (RES-VIS)

**Owner of:** the scientific visualization data model (`src/core/visualization`),
the mapping of every physics result onto it (`src/core/coupling/VisualizationAdapters`),
and the visualization techniques, layers, presets, probes and views built on it
(Prompt 28, milestone 28).

**Requests:** REQ-CHAT-20261128-012 (the umbrella: Part I, the audit, and Part
II, the unified data model; RES-VIS-001..012), REQ-CHAT-20261128-013 (Part III,
scalar fields; RES-VIS-013..018), REQ-CHAT-20261128-014 (Part VI, sections 6.1 and 6.2, vector glyphs; RES-VIS-019..021), REQ-CHAT-20261128-015 (Part IV, volumes; RES-VIS-022..025), REQ-CHAT-20261128-016 (Part V, particles; RES-VIS-026..029), REQ-CHAT-20261128-017 (Part VI, sections 6.3-6.7, flow lines and LIC; RES-VIS-030..034), REQ-CHAT-20261128-018 (Part III, section 3.4, isosurfaces; RES-VIS-035..037), REQ-CHAT-20261128-019 (Part VII, tensors; RES-VIS-038..041), REQ-CHAT-20261128-020 (Part VIII, waves and phase; RES-VIS-042..046), REQ-CHAT-20261128-021 (Part IX, structures and materials; RES-VIS-047..051), REQ-CHAT-20261128-022 (Part X, sections 10.1-10.4, analytical views; RES-VIS-052..056), REQ-CHAT-20261128-023 (Part X, sections 10.5-10.7, uncertainty, sensitivity and residuals; RES-VIS-057..060), REQ-CHAT-20261128-024 (Part XI, energy flow; RES-VIS-061..064), REQ-CHAT-20261128-025 (Part XII, interactive exploration; RES-VIS-065..070), REQ-CHAT-20261128-026 (Part XIII, the layer manager; RES-VIS-071..073), REQ-CHAT-20261128-027 (Parts XIV and XV, presets and encodings; RES-VIS-074..077), REQ-CHAT-20261128-028 (Part XVI, GPU performance and rendering infrastructure; RES-VIS-078..080), REQ-CHAT-20261128-029 (Part XVII, configuration and reproducibility; RES-VIS-081..083), REQ-CHAT-20261128-030 (Part XVIII, Demo Studio integration; RES-VIS-084..086), REQ-CHAT-20261128-031 (Part XIX, GUI integration; RES-VIS-087..089), REQ-CHAT-20261128-032 (Parts XX and XXI, testing, validation and documentation; RES-VIS-090..092).
The prompt is complete.
**Decisions:** ADR-000248 (the data model), ADR-000253 (scalar fields), ADR-000254 (vector glyphs), ADR-000256 (volumes), ADR-000257 (particles), ADR-000260 (flow lines and LIC), ADR-000261 (isosurfaces), ADR-000262 (tensors), ADR-000263 (waves and phase), ADR-000264 (structures and materials), ADR-000265 (analytical views), ADR-000266 (uncertainty and residuals), ADR-000267 (energy flow), ADR-000268 (interactive exploration), ADR-000269 (the layer stack), ADR-000270 (presets and encodings), ADR-000271 (GPU performance), ADR-000272 (configurations), ADR-000273 (the workspace and the Demo Studio), ADR-000274 (the visualization dock), ADR-000275 (validation and documentation); ADR-000315 (multiscale labels; architecture views as datasets).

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
a dataset that leaves one silently empty is invalid. A dataset that belongs to
a multiscale description says whether it resolves the internal architecture
(`resolved`) or stands for it (`homogenized`) and which scale it describes
(component, representative, cell, local); legends say so, and any other value
is refused (REQ-CHAT-20261128-110, RES-FAM-054).
*Verification:* `VisualizationModel.UnitsMustParseAndMissingFactsMustBeDeclared`; `ArchitectureVisualization.AnEffectiveTensorKeepsItsPrincipalAxesAndItsDirectionalValues`.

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

## Scalar fields (Part III; REQ-CHAT-20261128-013, ADR-000253)

### RES-VIS-013 — Colour maps that say what they are for

Colour maps are data (`visualization/ColorMap`): stops from 0 to 1, linear in
sRGB between them, of one kind - sequential, diverging, cyclic (wrapping, the
last stop the colour of the first) or qualitative (one colour per index). The
built-in maps state their design and source: viridis (perceptually uniform,
readable in grey and with the common colour-vision deficiencies; the render
layers' palette), grey (OKLab lightness only), blue-white-red (the render
layers' diverging endpoints), blue-orange (OKLab arms of equal lightness about
a white centre), the phase circle (an isoluminant OKLab hue circle with equal
hue steps, for phases), the render layers' hue wheel, and ten categorical
colours. Custom maps are read from JSON and refused when their stops do not
increase, leave 0..1, or a cyclic map does not close; a built-in id cannot be
redefined. A phase reads with a cyclic map, a signed field with a diverging
one, categories with the qualitative one by default.
*Verification:* `VisualizationScalar.BuiltInMapsAreValidAndSayWhatTheyAreFor`,
`VisualizationScalar.ThePerceptualMapsHaveThePropertiesTheyClaim`,
`VisualizationScalar.CustomMapsRoundTripAndBadDefinitionsAreRefused`.

### RES-VIS-014 — Colour scales

A colour scale maps a real scalar to the map's 0..1: a linear, logarithmic
(non-positive values are not drawn) or symmetric (about zero) scaling, an
automatic range from the valid, finite values of the data (positive values only
for a logarithmic scale) or a fixed one (values beyond it take the end
colours), continuous or in discrete bands (each band one colour, its centre's),
thresholds below and above which nothing is drawn, and an opacity. A cyclic map
wraps instead of clamping. A vector, tensor or complex dataset is refused: a
real scalar is derived first. Ticks are nice values (1, 2, 2.5, 5 times a power
of ten; decades on a logarithmic scale) written with the precision their step
needs.
*Verification:* `VisualizationScalar.ScalesNormalizeLinearlyLogarithmicallyAndSymmetrically`,
`VisualizationScalar.AutomaticRangesReadOnlyValidValues`,
`VisualizationScalar.TicksAreNiceAndWrittenWithTheirStep`.

### RES-VIS-015 — Legends with units, ranges and what changes the reading

Every colour-mapped display has a legend (`visualization::Legend`, drawn by
the application's `ColorLegendWidget`): the quantity and its unit, the numeric
minimum and maximum, ticks at their values, exactly the colours the render
layer uses (or one swatch and name per category), and notes for everything
that changes how the colours are read - thresholds, masked samples and why, a
logarithmic, symmetric or cyclic scale, discrete bands, a fixed range,
opacity, provenance other than computed, the derivation of a derived quantity,
a constant field. Colours never replace the numbers: the ticks are the scale's
values.
*Verification:* `VisualizationScalar.LegendsStateQuantityUnitRangeTicksAndWhatChangesTheReading`,
`ColorLegend.TheBarShowsTheLegendsColoursTicksAndNotes`.

### RES-VIS-016 — Contour lines and filled contours

Contour lines at levels given or chosen automatically (nice levels strictly
inside the range; decades for a logarithmic scale), with labels (level and
unit) at anchors a stated distance apart, and filled bands between levels, on
planar grids (marching squares; a saddle resolved by the bilinear centre
value) and on triangle and quadrilateral surface meshes. Lines of a linear
field are its exact level lines; bands of a linear field have exact areas.
Cells with a masked sample are skipped and counted. Cell-constant data (whose
level sets are cell faces), complex values and volumes (isosurfaces, Part III.4)
are refused with the reason. Moving thresholds are new levels: the extraction
is recomputed.
*Verification:* `VisualizationScalar.TheContoursOfALinearFieldAreItsExactLevelLines`,
`VisualizationScalar.ACircleIsContouredToSecondOrderAndASaddleByTheCentreValue`,
`VisualizationScalar.FilledBandsPartitionTheDomainWithTheExactAreasOfALinearField`,
`VisualizationScalar.ContoursSkipMaskedCellsAndRefuseWhatHasNoLevelLines`.

### RES-VIS-017 — Density maps

The density of a particle population on the cells of a grid: the count, or
the sum of a scalar attribute (mass, charge, energy), in each cell divided by
its volume - or, on a planar grid, by its area for a column density or by area
times a stated slab thickness - as a derived, cell-constant dataset (a
histogram by nearest-grid-point assignment, not a smoothed estimate).
Particles outside the grid or the slab are counted and reported, never pushed
into edge cells. Density fields that a solver computes (energy density,
intensity, charge density, material properties) are shown as any scalar
field: a heat map is a colour-mapped grid with the data's own interpolation.
*Verification:* `VisualizationScalar.DensityMapsCountParticlesPerCellAndSayWhatTheyLeftOut`.

### RES-VIS-018 — A render layer for colour-mapped scalar fields

`render::ScalarFieldLayer` draws a real scalar dataset of the data model on a
planar grid or a triangle / quadrilateral surface mesh through a resolved
colour scale, with contour lines over it. Values are interpolated, never
colours: the fragment's value comes from the grid texture (filtered linearly
for linear point data, nearest for nearest point data and for cells), from the
triangle's vertices, or bilinearly from a quadrilateral's corners, and is
mapped by the scale (scaling, bands, thresholds, opacity) through the map's
256-entry table. Masked samples, and with linear filtering fragments next to
them, are not drawn. A change of scale or map uploads only the table; a new
frame of the same grid replaces only the values.
*Verification:* `ScalarFieldRender.*` (tests/app/test_scalar_field_render.cpp).


## Vector fields (Part VI, sections 6.1 and 6.2; REQ-CHAT-20261128-014, ADR-000254)

### RES-VIS-019 — Vector glyphs with a stated length scale

`visualization::vectorGlyphs` places one oriented glyph per sampled point of a
real vector dataset: arrows, cones, lines (a hedgehog plot), camera-facing
ribbons, or axes drawn both ways for directions whose sign means nothing.
Lengths are proportional to the magnitude with a stated scale (metres of glyph
per unit of the quantity, written into the notes as "a glyph 1 m long is ...";
automatic: the largest glyph as long as the spacing between glyphs), or fixed
(direction only, said so); normalization divides by the largest magnitude shown
and says so. Density is a stride over the samples or a resampling grid read by
the data's own interpolation; size (width), colour (by magnitude, by another
real scalar read at the glyph, or one colour) and opacity are set per glyph
set. Masked points, points without a value, zero vectors and vectors below a
minimum are left out and counted, never drawn as something.
*Verification:* `VisualizationVectors.GlyphsPointAlongTheFieldAndAreAsLongAsTheStatedScale`,
`VisualizationVectors.SamplingByStrideOrResamplingReadsTheDataByItsInterpolation`,
`VisualizationVectors.MaskedNormalizedAndDirectionOnlyGlyphsSayWhatTheyAre`,
`VisualizationVectors.GlyphsCanBeColouredByAnotherQuantity`.

### RES-VIS-020 — Glyphs show only what the data contains

A principal direction (sign arbitrary) is refused as arrows, cones, lines or
ribbons and drawn as axes. A complex (harmonic) vector field is refused until
an instant is chosen (the instantaneous value at a phase, or a part), since a
phasor has no single direction.
*Verification:* `VisualizationVectors.PrincipalDirectionsAreAxesAndPhasorsNeedAnInstant`.

### RES-VIS-021 — An instanced glyph layer; several fields at once

`render::GlyphLayer` draws a glyph set with GPU instancing (one small mesh per
shape, one draw for all glyphs, placed, turned and stretched in the vertex
shader from base, direction, length and colour value), coloured through a
colour scale's table or one colour, opaque or blended. Every layer has its own
glyphs and style, so several vector fields - electric and magnetic fields,
velocity and acceleration, principal directions and displacement - are drawn
together and configured independently; hiding one leaves the others. A scale
change uploads only the colour table.
*Verification:* `GlyphRender.*` (tests/app/test_glyph_render.cpp).


## Volumes (Part IV; REQ-CHAT-20261128-015, ADR-000256)

### RES-VIS-022 — Transfer functions

A transfer function (`visualization/TransferFunction`) gives a volume's colour
and opacity over the normalized value of a colour scale: a piecewise-linear
opacity curve with a gamma for a nonlinear rise, a density threshold, a
contrast, a brightness (emission) and a gradient response, and an extinction
per metre so that the appearance does not depend on the sampling step. It is
saved and read as JSON; invalid curves are refused.
*Verification:* `VisualizationVolume.TheOpacityCurveIsPiecewiseLinearWithItsThresholdContrastAndGamma`,
`VisualizationVolume.OpacityIsPerMetreSoTheStepDoesNotChangeTheTransmission`,
`VisualizationVolume.TransferFunctionsRoundTripThroughJson`.

### RES-VIS-023 — Appearances that stay data-driven

Seven appearance presets - soft cloud, dense smoke, fine mist, luminous energy,
transparent density, high-contrast scientific, multilayer - are transfer
functions on the data's own range: they never rescale, move or invent density.
*Verification:* `VisualizationVolume.PresetsAreAppearancesOfTheSameData`.

### RES-VIS-024 — Volume rendering with transfer functions and clipping

The volume layer (`render::VolumeLayer`, the Living Wave Engine's ray marcher)
draws a real scalar dataset of the data model on a three-dimensional grid
through a transfer function (emission-absorption, opacity per metre, optional
gradient response), and clips the volume and its slices by a box and by up to
six arbitrarily oriented planes (orthogonal clipping, cropping and region
isolation alike). Without a transfer function the existing display is
unchanged.
*Verification:* `VolumeRender.AUniformMediumHasTheEmissionAbsorptionColourOfItsExtinctionPerMetre`,
`VolumeRender.ClippingPlanesAndBoxesRemoveWhatTheyCut`,
`VolumeRender.WithoutATransferFunctionTheExistingDisplayIsUnchanged`.

### RES-VIS-025 — Volume performance without copies

Packed single-precision datasets are uploaded from the dataset's own memory
(no copy of the volume); other types and masked data are converted once and
say so; a grid larger than the GPU's 3D-texture limit is shown at a stated
level of detail; the steps follow the data's resolution when not set (adaptive
sampling); empty-space skipping steps over bricks of 8^3 samples that the
transfer function makes transparent without changing the picture; the layer
reports the GPU memory it holds. Progressive refinement is not implemented.
*Verification:* `VolumeRender.EmptySpaceSkippingDoesNotChangeThePicture`,
`VolumeRender.AUniformMediumHasTheEmissionAbsorptionColourOfItsExtinctionPerMetre` (pointer identity).


## Particles (Part V; REQ-CHAT-20261128-016, ADR-000257)

### RES-VIS-026 — The instant shown is a recorded one unless interpolation is allowed

A particle view (`visualization::particleView`) shows the population at a
recorded frame (the one at or before the time asked, the time shown stated),
or between two frames by linear interpolation only when the dataset allows it
(linear interpolation and particles that keep their identity). Reverse
playback and scrubbing read earlier frames.
*Verification:* `VisualizationParticles.TheInstantShownIsARecordedFrameUnlessInterpolationIsAllowed`.

### RES-VIS-027 — Encodings by attribute

Colour by any scalar attribute, the magnitude of a vector attribute or the
species (categories); size by an attribute with a stated scale; opacity by
the local number density (with the rule stated); direction from a vector
attribute (particles at rest have none and are counted); trails from the
recorded positions of earlier frames (only for particles that keep their
identity); a display limit keeps every n-th particle and says so. Simulated
particles and visualization tracers are told apart in the view.
*Verification:* `VisualizationParticles.EncodingsMapAttributesWithTheirUnits`,
`VisualizationParticles.OpacityByDensityTrailsAndTheDisplayLimit`.

### RES-VIS-028 — A GPU particle renderer without an object per particle

`render::ParticleLayer` draws a view as one instanced draw: sphere impostors
written at their true depth, flat discs, screen-sized points or streaks along
the direction; colour through the scale's table (or the categories' colours),
per-particle radius and opacity, fading trails; directional and custom glyph
shapes through the glyph layer (`render::particleGlyphs`). The GPU time of the
draw is measured with timer queries (read a frame later, never stalling).
200 000 particles are one draw; how long it takes is measured on the GPU it
runs on, never claimed beyond what was measured (the benchmarks are Part XVI's).
*Verification:* `ParticleRender.*` (tests/app/test_particle_render.cpp).

### RES-VIS-029 — Inspection and selection

Every attribute of one particle with its unit and labels (`inspectParticle`),
and the front-most particle within a tolerance of a ray (`pickParticle`).
*Verification:* `VisualizationParticles.InspectionReadsEveryAttributeAndARayPicksTheFrontParticle`.


## Flow lines and LIC (Part VI, sections 6.3-6.7; REQ-CHAT-20261128-017, ADR-000260)

### RES-VIS-030 — Streamlines

Streamlines of a real vector field (`visualization::streamlines`) are tangent
curves dx/ds = v / |v| integrated in arc length forward, backward or both ways
from seed points, seed grids or the cells of a region, by fourth-order
Runge-Kutta at a fixed step or by the Dormand-Prince 5(4) pair at a stated
position tolerance, read through the data's own interpolation and mask. Each
line ends with its reason - it left the data, reached data without a value,
stagnated below a minimum speed, reached the maximum length, steps or time, or
needed a step too small. Along it the time of flight is recorded and named
what it is: the time of a massless tracer in a steady velocity field, or only
a parameter otherwise.
A set may have a point budget over all its lines (`FlowOptions::maximumPoints`):
the seeds share it evenly, a line ends at its share (with that reason), and
when there are more seeds than the budget gives lines of 16 points, every n-th
seed is traced; a budgeted line is exactly the beginning of the line the field
gives, and the set states what it left out. Seeds over a whole dataset
(`seedsAcross`) are every n-th sample with the stride raised to keep within a
line budget, listed only once the stride is known, so the work of a streamline
layer is bounded whatever the dataset's size (REQ-CHAT-20261203-003: a layer
seeded over a whole two-dimensional intensity field had no budget and hung the
application).
*Verification:* `VisualizationFlow.TheStreamlinesOfARigidRotationAreCirclesWithTheirTimeOfFlight`,
`VisualizationFlow.AUniformFieldGivesStraightLinesThatStopAtTheBoundaryBothWays`,
`VisualizationFlow.AStreamlineSetKeepsWithinItsBudgetsWhateverTheFieldsSizeAndSaysWhatItLeftOut`.

### RES-VIS-031 — Pathlines and streaklines, kept apart from streamlines

Pathlines (`pathlines`) integrate dx/dt = v(x, t) through a time series of a
velocity (unit m/s), reading it linearly in time between frames; streaklines
(`streaklines`) are the particles released from a point at successive times
seen at one instant. Both refuse a single frame (that gives streamlines) and a
field that is not a velocity.
*Verification:* `VisualizationFlow.PathlinesIntegrateATimeDependentFlowAndDifferFromStreaklines`.

### RES-VIS-032 — Animated flow

Tracers moved along streamlines by their time of flight
(`streamlineTracers`) form a tracer population (simulated = false, naming the
field they follow), drawn by the particle renderer; the time-of-flight rule and
the re-entry at the line's start are stated.
*Verification:* `VisualizationFlow.TracersMoveAlongStreamlinesByTheirTimeOfFlight`.

### RES-VIS-033 — Line integral convolution

LIC of a planar vector field (`lineIntegralConvolution`): seeded white noise
convolved along the field's in-plane direction (second-order steps) with a box
kernel of stated half-length, or a phase-shifted periodic Hann kernel for
animated LIC; a contrast stretch; texels where the field has no value or no
in-plane direction are masked. The result is a dimensionless derived dataset
that says it is a texture of direction, drawn like any scalar (colour-mapped,
overlaid). For volumes, LIC is computed on slices.
*Verification:* `VisualizationFlow.TheLicTextureIsCorrelatedAlongTheFieldAndNotAcrossIt`.

### RES-VIS-034 — Flow lines drawn

Streamlines, pathlines and streaklines are drawn as polylines in the line
layer, coloured through a colour scale by speed or time of flight.
*Verification:* `FlowRender.*`.


## Isosurfaces and cross-sections (Part III.4; REQ-CHAT-20261128-018, ADR-000261)

### RES-VIS-035 — Isosurfaces by marching tetrahedra

Isosurfaces of a real scalar on a three-dimensional grid
(`visualization::isosurfaces`) at one or several levels (nested surfaces,
independent thresholds, one surface per frame of a series): every cell split
into six tetrahedra along its main diagonal, so the surface is the exact,
crack-free level set of the piecewise-linear interpolant; shared vertices,
triangles oriented from the values above the level to those below, shading
normals from the data's gradient; the geometry is never smoothed. Cells with a
masked sample are left out and counted; nearest-sample, cell-constant and
sample-only data are refused with what the data holds between its samples, by
the one rule the layer check asks too (`isosurfaceSource`, RES-VIS-072).
*Verification:* `VisualizationIsosurfaces.TheLevelSetOfALinearFieldIsItsExactPlane`,
`VisualizationIsosurfaces.ASphereIsClosedOrientedAndFoundToSecondOrder`,
`VisualizationIsosurfaces.MaskedCellsAreLeftOutAndWhatHasNoLevelSetIsRefused`.

### RES-VIS-036 — Cross-sections and values on surfaces

A cross-section reads a dataset on a planar grid of points by its own
interpolation (masked where it has no value, never extrapolated), and another
dataset can be read on an isosurface's vertices to colour it; both are derived
datasets drawn like any other.
*Verification:* `VisualizationIsosurfaces.CrossSectionsAndValuesOnASurfaceReadTheDataByItsInterpolation`.

### RES-VIS-037 — Isosurfaces drawn, opaque or translucent

Isosurfaces are drawn by the mesh layer with their shading normals, in one
colour each (opaque or translucent, nested surfaces seen through each other)
or coloured by a dataset read on them through the scalar-field layer.
*Verification:* `IsosurfaceRender.*`.


## Tensors (Part VII; REQ-CHAT-20261128-019, ADR-000262)

### RES-VIS-038 — Invariants as named derivations

The invariants I1 (trace), I2 ((I1^2 - tr T^2) / 2) and I3 (determinant) in the
quantity's unit to the k-th power, and the norm of the deviator, join the
derived quantities (von Mises, principal values and directions, trace): each a
named derivation, invariant under rotation.
*Verification:* `VisualizationTensors.InvariantsOfADiagonalTensorAndTheirInvarianceUnderRotation`.

### RES-VIS-039 — Tensor glyphs that keep the signs

Tensor glyphs (`visualization::tensorGlyphs`) at sampled points (stride,
minimum fraction) of a real symmetric tensor field: ellipsoids or three
principal axes along the eigenvectors (a right-handed frame in the dataset's
frame), half-axes |lambda| x a stated scale, the signed principal values kept
(tension and compression drawn apart by the colour of the normal component
n^T T n on the glyph, never folded into a magnitude).
*Verification:* `VisualizationTensors.GlyphAxesFollowTheEigenvectorsAndKeepTheSigns`.

### RES-VIS-040 — Material anisotropy

Directional surfaces of material tensors: n^T K n over all directions for
second-order properties (conductivity, permittivity, permeability, diffusion),
and the directional Young's modulus 1 / (a^T S a) of a 6 x 6 stiffness in a
stated Voigt order; unstable (not positive definite) stiffnesses refused.
*Verification:* `VisualizationTensors.TheDirectionalPropertyOfAConductivityPeaksAtItsPrincipalValues`,
`VisualizationTensors.TheDirectionalYoungsModulusOfIsotropicAndCubicSolids`.

### RES-VIS-041 — Tensor glyphs drawn

`render::TensorGlyphLayer` draws ellipsoids and principal-axis glyphs with
instancing, each placed and shaped from its centre, axes and radii, coloured
by the signed normal component through a diverging map.
*Verification:* `TensorGlyphRender.*`.


## Waves and phase (Part VIII; REQ-CHAT-20261128-020, ADR-000263)

### RES-VIS-042 — Phase by hue, magnitude by brightness, amplitude by opacity

The complex-field layer draws a phase-and-magnitude view of harmonic phasors:
hue from the phase through a cyclic map (the isoluminant phase circle),
brightness from the magnitude over a stated scale, and optionally opacity from
the amplitude; the phase reference can be shifted (a phase offset) and the
wrapping to (-pi, pi] is the data model's. Its legend states all three.
*Verification:* `WaveRender.PhaseAndMagnitudeAreDrawnTogether`.

### RES-VIS-043 — Wavefronts and phase fronts

Wavefronts at an instant are the zero crossings of the instantaneous field
Re{P e^{j omega t}} - contour lines on a plane, isosurfaces in a volume - so
every phase front is drawn where the solver's phasors put it, reflected,
refracted and diffracted waves included; amplitude envelopes are the
magnitude.
*Verification:* `VisualizationWaves.WavefrontsAreTheZeroCrossingsOfTheInstantaneousField`.

### RES-VIS-044 — Interference, standing waves, nodes and antinodes

The superposition of fields at one frequency and the interference factor
|sum P_i|^2 / sum |P_i|^2 (1: none, above: constructive, below: destructive;
refused for different frequencies); a standing-wave profile along a path with
its nodes, antinodes and standing-wave ratio.
*Verification:* `VisualizationWaves.CounterPropagatingWavesInterfereWithNodesWhereTheClosedFormSaysSo`.

### RES-VIS-045 — Phase and group velocity, never one from the other

The local wave vector k = -grad(arg P) = -Im(grad P / P) under e^{+j omega t}
(without unwrapping) and the phase speed omega / |k|; the group speed only from
the field at two frequencies ((omega_b - omega_a) / (|k_b| - |k_a|)), refused
from one.
*Verification:* `VisualizationWaves.ThePlaneWavesLocalWaveVectorAndPhaseSpeed`.

### RES-VIS-046 — Propagation animation from the data

A frequency-domain animation is the instantaneous field at phases over one
period (a time series with its times); several frequency components are
superposed in time from their own phasors; a time-domain record (the full-wave
solver's snapshots) plays as it was recorded.
*Verification:* `VisualizationWaves.AnimationAndSuperpositionInTimeUseEachComponentsOwnPhasors`.


## Structures and materials (Part IX; REQ-CHAT-20261128-021, ADR-000264)

### RES-VIS-047 — The outer surface of solids carries their fields unchanged

The outer surface of a solid mesh (tetrahedra, hexahedra, 20-node hexahedra;
the faces of one cell only, outward) on the same points, so point values are
drawn on it without a copy, cell values go to their cell's triangles and
regions follow.
*Verification:* `VisualizationStructures.TheOuterSurfaceHasOnlyTheOuterFacesAndCarriesFieldsUnchanged`.

### RES-VIS-048 — Deformation with the exaggeration stated

The geometry moved by a displacement (static, an instant of a transient, a mode
or a harmonic response at a phase) times a scale; any scale other than 1 is an
exaggeration and is stated with the largest true displacement; a mode's
arbitrary amplitude is said so; the reference shape stays drawn. A
displacement that is not a length is refused.
*Verification:* `VisualizationStructures.DeformationStatesItsExaggerationAndTheTrueDisplacement`.

### RES-VIS-049 — Stress and strain on structures

Stress and strain fields of the structural results are drawn as contours on
the (deformed) surface, as named scalar derivations (von Mises, a principal
value, a component), as tensor glyphs, and on cross-sections, from the element
values the solver computed (cell-constant: never averaged to the nodes).
*Verification:* `StructureRender.*`, `VisualizationAdapters.TheLayeredSolidsDisplacementAndStressAreWrappedAndAgreeWithTheSolver`.

### RES-VIS-050 — Layers, interfaces and graded properties

Region maps (layers, coatings, grains) as categorical cell datasets, interfaces
and layer boundaries as geometry features, graded properties as property
fields, the layered solid's interface states (bonded, slipping, open,
debonded) and failure indices where the solver models them.
*Verification:* `VisualizationAdapters.LayeredInterfacesShowTheirStates`.

### RES-VIS-051 — Microstructure, atomistic and continuum apart

Grains, inclusions, pores and phases are regions of a kind; atoms are a
simulated particle population that says it is an atomistic representation;
a continuum field never presents itself as resolving them.
*Verification:* `VisualizationStructures.RegionKindsAndRepresentationsAreStated`.


## Analytical views (Part X; REQ-CHAT-20261128-022, ADR-000265)

### RES-VIS-052 — Phase-space trajectories

Phase portraits from two or three recorded series on one time axis, one
trajectory per initial condition, with direction marks; Poincare sections
(crossings of a plane, interpolated between samples) with their return times
and a periodic-orbit test; rest points only as named estimates from a
trajectory's phase-space speed.
*Verification:* `VisualizationAnalytical.AHarmonicOscillatorsPortraitIsACircleThatReturnsEveryPeriod`.

### RES-VIS-053 — Spectrograms

The short-time Fourier transform of a uniformly sampled series with a stated
window (the dsp module's), frame length and overlap: the one-sided peak
amplitude of a sinusoid at a bin centre on a time-frequency grid, with the bin
spacing, resolution and frame step stated; frames with masked samples masked.
*Verification:* `VisualizationAnalytical.ASpectrogramShowsTheSinusoidsAmplitudeInItsBin`.

### RES-VIS-054 — Wavelet scalograms

The continuous wavelet transform (Morlet, omega0 = 6) at log-spaced scales
labelled by the wavelet's centre frequency, normalized so a cosine reads its
amplitude, with the edge region outside the cone of influence masked.
*Verification:* `VisualizationAnalytical.AScalogramFindsTheCosinesAmplitudeAtItsScale`.

### RES-VIS-055 — Modal comparison

The modal assurance criterion between two mode sets (simulation and
measurement, before and after), invariant to the scaling and phase of a shape;
mode shapes animate through the deformation (RES-VIS-048) with their frequency
labels.
*Verification:* `VisualizationAnalytical.TheModalAssuranceCriterionOfOrthogonalModesIsTheIdentity`.

### RES-VIS-056 — Analytical plots drawn

Phase portraits, spectrograms, scalograms and MAC matrices are drawn by the
application's plot and scalar-field views with their axes and units.
*Verification:* `AnalyticalRender.*`.


## Uncertainty, sensitivity and residuals (Part X.5-X.7; REQ-CHAT-20261128-023, ADR-000266)

### RES-VIS-057 — Uncertainty shown by source, never conflated

The per-sample standard uncertainty of the categories asked for
(measurement, model, parameter, numerical) as a dataset in the quantity's unit;
categories combine only when asked, by root-sum-square assumed uncorrelated and
said so; a dataset that states no uncertainty of a category shows none and says
why.
*Verification:* `VisualizationUncertainty.CategoriesAreKeptApartAndCombinedOnlyWhenAsked`.

### RES-VIS-058 — Bands, relative uncertainty and opacity

Confidence bands value +- k u for a stated coverage factor, the relative
uncertainty u / |value| (masked at zero values) and an opacity from it for
spatial confidence maps and uncertainty volumes.
*Verification:* the same test.

### RES-VIS-059 — Sensitivities and influence rankings

Local sensitivity maps by central differences of two runs at parameter +-
delta, in the output's unit per parameter unit or normalized (dimensionless,
masked where the output is zero), and rankings of parameters by a stated
influence measure.
*Verification:* `VisualizationUncertainty.SensitivitiesAreCentralDifferencesAndInfluencesAreRanked`.

### RES-VIS-060 — Residuals without dividing by zero

Measured minus predicted at the measured samples (the prediction read by its
own interpolation, units converted), relative residuals masked where the
measurement is below a stated floor, normalized residuals from both stated
uncertainties, with the RMS, the largest and the count compared.
*Verification:* `VisualizationUncertainty.ResidualsAreFormedAtTheMeasuredSamplesWithoutDividingByZero`.


## Energy flow (Part XI; REQ-CHAT-20261128-024, ADR-000267)

### RES-VIS-061 — Spatial energy flux from the fields

The time-averaged Poynting vector 1/2 Re(E x H*) of electromagnetic phasors
(Re(E x H*) for RMS phasors), the time-averaged acoustic intensity 1/2 Re(p v*)
and energy density |p|^2 / (4 rho c^2) + rho |v|^2 / 4 of pressure phasors with
the velocity from the linear momentum equation (the density and sound speed
stated, the model named as an assumption of the derivation), as vector and
scalar datasets drawn by glyphs, streamlines, volumes and colour maps.
*Verification:* `VisualizationEnergy.ThePoyntingVectorOfAPlaneWave`,
`VisualizationEnergy.TheAcousticIntensityAndEnergyDensityOfAPlaneWave`.

### RES-VIS-062 — System energy flow from the accounting

An energy pathway from an accounting report: stages (members and outside
entities, with their domains) in columns along the chain of transfers, bands of
widths proportional to the calculated amounts (input, internal, output,
dissipated), what each stage receives, passes on, stores and dissipates, and the
unaccounted residual; nothing is drawn the report does not contain.
*Verification:* `VisualizationEnergy.ThePathwayOfAnAccountingReport`.

### RES-VIS-063 — Multiphysics pathways

Conversion stages across domains (acoustic, mechanical, piezoelectric,
electrical) are stages of the same pathway with the energies the accounting
computed for them; a report per instant gives the pathway in time.
*Verification:* `VisualizationEnergy.TheBellsConversionChainIsOnePathway`.

### RES-VIS-064 — Conservation shown with its status

Initial, final, transferred, dissipated and stored energy and the conservation
residual with the report's balance status, as numbers next to the drawing.
*Verification:* `VisualizationEnergy.ThePathwayOfAnAccountingReport`.


## Interactive exploration (Part XII; REQ-CHAT-20261128-025, ADR-000268)

### RES-VIS-065 — A universal probe

One position (and time) read in every dataset shown: coordinates, units,
scalar values, vector and tensor components with their labels, magnitude and
phase of complex values, the instant read (a recorded frame, or interpolated in
time when asked, and said so), the stated uncertainty and the data source; a
dataset without a value there says why.
*Verification:* `VisualizationExploration.AProbeReadsEveryDatasetWithItsUnitsAndSource`.

### RES-VIS-066 — Profiles along paths

A dataset sampled along straight lines, polylines and paths on surfaces at a
step, at a time, by the data's interpolation; points without a value counted.
*Verification:* the same test.

### RES-VIS-067 — Linked views

One shared state - time, frequency, selection, probe position - with
listeners: every view linked to it is told of each change.
*Verification:* `VisualizationExploration.LinkedViewsAndTheTimelineStayInStep`.

### RES-VIS-068 — A universal timeline

Play, pause, stop, reverse, step forward and backward (to the recorded
instants), scrub, speed, loop and bookmarks, advanced deterministically by the
playback time given, driving every linked view.
*Verification:* the same test.

### RES-VIS-069 — Comparisons

The difference of two datasets (two runs, before and after optimization or
calibration, simulation and measurement): the second read on the first's
samples by its own interpolation and converted to the first's unit, masked
where either has no value; two series instant by instant when recorded at the
same instants (refused otherwise); overlays are two layers of one stack.
*Verification:* `VisualizationExploration.DifferencesAndMeasurementsAgreeWithClosedForms`.

### RES-VIS-070 — Measurement tools in physical units

Distance, angle, planar polygon area, the volume enclosed by a closed triangle
surface, and the line integral (f dl, F . dl), surface flux and volume integral
of a field where they are defined.
*Verification:* the same test.


## The layer manager (Part XIII; REQ-CHAT-20261128-026, ADR-000269)

### RES-VIS-071 — A layer stack over one dataset registry

What a viewport shows is an ordered stack of layers, each one technique on one
dataset of a shared registry, with visibility, a quantity (a named derivation),
colour scale, opacity, glyph scale, sampling density, contour levels, time
source and quality; several layers read the same registered dataset, never a
copy of it.
*Verification:* `VisualizationScene.LayersAreOrderedHiddenAndResolvedFromOneDataset`.

### RES-VIS-072 — Techniques checked against the data

A layer is checked against what its dataset is: a colour map needs a scalar on
a plane or surface (complex phasors as they are are drawn as phase and
magnitude, RES-VIS-042), a volume a three-dimensional grid, glyphs and
streamlines a real vector, tensor glyphs a real symmetric tensor; every other
technique needs a quantity of phasors chosen first.
A volume or an isosurface is checked by the rule that draws it (`volumeSource`,
the volume layer's; `isosurfaceSource`, the extraction's): a layer the check
accepts is drawn, and one it refuses is refused for the reason the drawing
would give - an isosurface of a per-cell statistic (a full-wave run's peak
pressure or exposure, nearest-sample) is refused when it is added, saying why
and that it can be shown as a volume, instead of being accepted and drawing
nothing (REQ-CHAT-20261203-002).
*Verification:* `VisualizationScene.TechniquesAreCheckedAgainstTheDataAndTheStackRoundTrips`,
`VisualizationAdapters.TheLayerCheckAcceptsTheIsosurfacesTheExtractionDrawsAndRefusesTheRestForItsReason`,
`LayerStackRender.AnIsosurfaceOrVolumeTheCheckAcceptsIsDrawnAndOneItRefusesGivesTheCheckReason`.

### RES-VIS-073 — The stack drawn, saved and restored

`render::LayerStackRenderer` turns a stack and its registry into the render
layers (scalar field, contours, volume, isosurfaces, glyphs, streamlines,
particles, tensor glyphs) in the stack's order, a hair in front of a panel's own
display of the same result (never in front of a real object), with a volume's
extinction scaled to its size (stated) and signed volumes transparent at zero; the
stack saves and restores as `resonant.vis-layers` version 1.
*Verification:* `LayerStackRender.*`, the round trip in the test above.


## Presets and encodings (Parts XIV and XV; REQ-CHAT-20261128-027, ADR-000270)

### RES-VIS-074 — Personalities on the same infrastructure

Engineering (colour maps with labelled contours, arrows, geometry outlines,
numeric labels), cinematic (luminous volumes, field lines with moving tracers,
smooth camera, high-quality transparency), analytical (dense glyphs,
cross-sections, probes and linked plots) and material-science (region maps,
interfaces, anisotropy glyphs, property fields) presets build layer stacks of
the same techniques for the datasets they are given and list what they could
not show; a preset never adds a renderer and never changes data.
*Verification:* `VisualizationPresets.PersonalitiesBuildLayersFromTheSameTechniques`.

### RES-VIS-075 — Custom presets

A user's combination - the stack, its encodings and display settings - saves
and loads under a name (`resonant.vis-preset`).
*Verification:* `VisualizationPresets.EncodingsAreCheckedAndEveryOneHasALegend`.

### RES-VIS-076 — Multidimensional encodings

A layer maps quantities to hue, brightness, opacity, size, orientation,
length, texture, animation speed, trail persistence or surface deformation,
several at once; each channel is checked against the technique and the data
(orientation and deformation need a real vector; a phase is shown by hue only
with a cyclic map).
*Verification:* the same test.

### RES-VIS-077 — A legend for every encoding

Every encoding has a legend entry naming the channel, the quantity, its unit,
the map's kind and the scaling; colour maps remain the colour-blind-friendly
and cyclic set of RES-VIS-013, and the numbers stay available from the probe.
*Verification:* the same test.


## GPU performance and rendering infrastructure (Part XVI; REQ-CHAT-20261128-028, ADR-000271)

### RES-VIS-078 — The GPU draws the large data, from the data model's memory

Volumes, particles, glyphs, tensor glyphs, isosurfaces, surfaces and LIC
textures are drawn on the GPU (3D textures with ray marching, instanced
meshes, one draw per layer), from the data model's views without an
intermediate copy beyond the packing a buffer needs; a new frame of the same
geometry replaces values in place and a change of colour scale uploads only the
colour table. The audit of the graphics stack (OpenGL 4.5 Core through Qt, no
new dependency) and the measured costs are in
`docs/visualization/PERFORMANCE.md`.
*Verification:* `GpuPerformance.LargePopulationsAreOneDrawWithinTheirBudgets`,
`ScalarFieldRender.AScaleChangeUploadsOnlyTheTableAndContoursAreDrawnOverTheField`,
`GlyphRender.ManyGlyphsAreOneInstancedDrawAndAScaleChangeUploadsOnlyTheTable`.

### RES-VIS-079 — Diagnostics: frame rate, times, memory, dimensions, layers

The frame rate over a moving window, the CPU time of a frame, the GPU time from
timer queries (read a frame later, never stalling), the GPU memory where the
driver reports it, the process's resident memory, the data-preparation time,
each layer's dataset dimensions, items and GPU bytes, and the active layer
count are available as statistics and as one line of text; what a GPU does not
report is said, not shown as zero.
*Verification:* `VisualizationPerformance.TheFrameClockQualityAndFallbacksAreStated`,
`GpuPerformance.TheGpuTimeMemoryAndCapabilitiesAreReportedOrSaidMissing`.

### RES-VIS-080 — Budgets, level of detail and stated fallbacks

Budgets of particles, glyphs, voxels, triangles, streamline lines (1 000) and
points (200 000) and GPU bytes; above one, a view draws every n-th particle or
glyph, a volume sampled every n-th voxel on all axes, or streamlines from every
n-th sample cut at their share of the points, and the notice is part of the
layer's legend and of the diagnostics (shown once the layer is built for a
frame, and in the Demo Studio's screenshot result); draft,
normal and high quality state what they change; a feature the GPU lacks is a
capability with its fallback, stated. A lower-quality picture is never
substituted silently.
*Verification:* `VisualizationPerformance.DecimationKeepsWithinTheBudgetAndSaysSo`,
`GpuPerformance.LargePopulationsAreOneDrawWithinTheirBudgets`,
`LayerStackRender.StreamlinesOverAWholeLargeFieldKeepWithinTheBudgetAndSayWhatTheyLeaveOut`,
`VisualizationPanelTest.AStreamlineLayerThatLeavesLinesOutSaysSoInTheDiagnosticsAndTheScreenshot`.


## Configuration and reproducibility (Part XVII; REQ-CHAT-20261128-029, ADR-000272)

### RES-VIS-081 — Every view is one serializable configuration

A visualization configuration (`visualization/Configuration`,
`resonant.vis-configuration`) holds the datasets it shows by reference (registry
id, source solver and result, quantity and unit), the layer stack with each
layer's technique, quantity, colour mapping, opacity, sampling, levels, time
source and quality, the encodings and transfer functions by layer, the camera
(target, distance, orientation, field of view), probe locations, slice planes,
the time position and playback settings with bookmarks, display options and
rendering parameters.
*Verification:* `VisualizationConfiguration.AConfigurationSavesAndReadsBackToTheSameDocument`.

### RES-VIS-082 — Reproducible, or the difference said

A saved configuration reads back to the same document; restoring it against a
registry refuses, with the list, every dataset that is missing or comes from
another solver or is another quantity or unit - never showing another result in
its place - and shows a dataset that is another run of the same simulation and
says so.
*Verification:* the same test.

### RES-VIS-083 — Versioned and migrated; presets imported and exported

The configuration carries its version; an older version is migrated with the
migration recorded in the configuration, a newer one is refused; presets are
imported and exported as `resonant.vis-preset` (RES-VIS-075).
*Verification:* `VisualizationConfiguration.OlderDocumentsAreMigratedAndNewerOnesRefused`.


## Demo Studio integration (Part XVIII; REQ-CHAT-20261128-030, ADR-000273)

### RES-VIS-084 — Demonstrations drive the visualization workspace

The application has one visualization workspace (`VisualizationWorkspace`): a dataset
registry fed from the results it holds through the adapters, a layer stack drawn in the
main viewport, the scene's time, probes and presentation states. The Demo Studio drives
it through one action, `layers`: import the results, add, update, hide, move and remove
layers, change a layer's technique (refused with the reason when it does not fit),
apply a preset, set the time (fields animate through it), probe a position (the readings
are the step's result) - without rebuilding the Demo Studio.
*Verification:* `VisualizationDemo.ADemonstrationDrivesLayersProbesStatesAndDeterministicScreenshots`.

### RES-VIS-085 — Presentation states, transitions and deterministic screenshots

A demonstration saves and restores presentation states (layers, camera, time, probes)
and transitions to one (the layers at once, the camera along the Living Wave Engine's
eased camera path); a screenshot step returns the SHA-256 of the viewport's pixels, so
the same state gives the same digest and a demonstration can check what it showed.
*Verification:* the same test.

### RES-VIS-086 — The existing demonstrations audited and preserved

Demonstrations A to H run unchanged; `docs/visualization/DEMOS.md` records for each the
techniques that would materially improve it, from results it already calculates, and
for each planned demonstration (Electric Bell, Energy-Focusing Metamaterial, Architected
Matter, Experimental Calibration and Validation, Energy Accounting, Resonant Pendulum)
what the visualization already provides and which physics or results are still missing -
none fabricated.
*Verification:* `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`.


## GUI integration (Part XIX; REQ-CHAT-20261128-031, ADR-000274)

### RES-VIS-087 — One visualization dock over the workspace

The **Visualization** dock (Panels > Visualization; closed until opened, so the existing
workspace is unchanged) edits the application's visualization workspace with expandable
sections: the layer manager (visibility, order, add with a fitting default technique and
quantity, remove), the rendering technique and physical quantity selectors, the colour-map
editor (map, scaling, automatic or fixed range, bands, threshold, opacity), the transfer
function of volumes, glyph scale and density, time source and quality - each shown only
where it applies - and the reason a layer is not drawn.
*Verification:* `VisualizationPanelTest.LayersAreCreatedEditedSwitchedProbedTimedComparedAndRestored`.

### RES-VIS-088 — Probe, time, slice, camera and comparison controls

A probe that reads every dataset shown with units and sources; time controls over the
recorded instants (step, play at a stated speed, loop, scrub); slices of volumes as new
colour-mapped layers; the standard camera views; the difference of two datasets as a new
dataset and diverging layer.
*Verification:* the same test.

### RES-VIS-089 — Presets, states, diagnostics, discoverable

The preset browser (personalities with what they could not show), presentation states
saved and restored, and exported to and imported from files, diagnostics (datasets, layers, drawn, GPU frame time, problems); the
dock has its help topic (`ui.visualization-workspace`) reached by context help, and a
demonstration's layers appear in it.
*Verification:* `VisualizationPanelTest.ADemonstrationsLayersAppearInTheDock`, the help build.


## Testing, validation and documentation (Parts XX and XXI; REQ-CHAT-20261128-032, ADR-000275)

### RES-VIS-090 — Every method against a known case

Every visualization method is tested against a known mathematical or geometric case
through the code the application runs - the data model, the render layers on the real
OpenGL pipeline, the application's widgets - and `docs/visualization/VALIDATION.md` maps
each item of the data-model, algorithm, rendering and scientific-correctness lists to
the test cases that verify it; visualization never alters simulation results (the
adapters wrap the solvers' memory, derivations are new datasets) and exaggeration is
always distinguished from physical scale.
*Verification:* the test cases named in `docs/visualization/VALIDATION.md`.

### RES-VIS-091 — GUI coverage

Automated GUI tests create layers, edit their properties, switch techniques, probe,
change the time, compare runs, save and restore configurations, and run the existing
demonstrations.
*Verification:* `VisualizationPanelTest.*`, `VisualizationDemo.*`,
`DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`.

### RES-VIS-092 — Benchmarks with their hardware; documentation from the application

Benchmark datasets of increasing size (planar fields, volumes, particle populations,
glyph sets) measure preparation, first-frame and steady frame times, frame rate, GPU time,
GPU bytes, resident memory and the latency of a colour-scale change on the machine they
run on; the results are recorded with the hardware and dataset dimensions in
`docs/visualization/PERFORMANCE.md`, and no performance is claimed beyond them. The
documentation (architecture, API, data contracts, techniques catalog, colour maps, units
and frames, performance, the dock's help, the Demo Studio, examples) is current, and its
screenshots are captured from the running application.
*Verification:* `VisualizationBenchmark.DatasetsOfIncreasingSize` (run with
`RESONANT_VIS_BENCHMARK=1`), the help build's screenshot check.
