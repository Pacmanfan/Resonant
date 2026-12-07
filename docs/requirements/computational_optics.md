# Computational optics — Sculpting Light

**Owner of:** `RES-COPT-001..033`
**Source:** REQ-CHAT-20261206-001 (the "Sculpting Light" prompt: eight computational optics demonstrations). Its phases, REQ-CHAT-20261206-002..010, extend this document.
**Decisions:** ADR-000336
**Documents:** `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` (audit, architecture, plan); `docs/optics/OPTICAL_ENGINE.md` (the engine, phase 1); `docs/optics/INVERSE_DESIGN.md` (inverse design and demonstrations A–C, phase 2); `docs/optics/MULTI_CONDITION_AND_SPECTRAL.md` (several illuminations, wavelength-dependent optics and demonstrations D–E, phase 3); `docs/optics/SPATIAL_AND_BEAM_SHAPING.md` (distributions without pictures, energy in volumes, spatial targets, beam metrics, sensitivity and demonstrations F–H, phase 4)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

Resonant traces light from stated sources through refracting and reflecting surfaces
onto targets. It designs the surfaces that put the light where it is wanted, measures
the result and draws what it calculated. Eight demonstrations, Sculpting Light A–H,
show the capability.

### RES-COPT-001 — The audit before the engine

Before the engine is implemented, a report states, from the code and its tests:
- what the application has that the optics reuse;
- what must be extended;
- what is missing;
- the names that suggest more than is implemented.

The report gives the architecture and the plan by phase. A later phase that finds it
wrong corrects it.
*Verification:* review of `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md`.

### RES-COPT-002 — A physics domain of its own

Computational optics is the domain `src/core/optics`. It has no Qt, no OpenGL and no
other physics domain. Its mappings onto visualization, optimization and accounting
are in `src/core/coupling`. The RESONANT application, its Demo Studio and its
automation interface reach it only through `OpticsService`. There is no
demonstration-only computation path.
*Verification:* review; `tools/check_layering.py` (the optical domain includes no other domain and none includes it; REQ-CHAT-20261206-002).

### RES-COPT-003 — Geometric optics, stated

The engine models geometric optics of incoherent light with stated wavelengths:
- refraction and reflection;
- Fresnel coefficients averaged over s and p polarization;
- total internal reflection;
- absorption by Beer–Lambert;
- complex indices for metals.

Nothing presents a result as diffraction, interference, coherent colour mixing or
polarization transport. The energy density of a ray concentration in a volume is not
presented as a three-dimensional image. Every result carries the statement of its
model.
*Verification:* `OpticsInterface.*` against closed forms; `OpticsTracer.EveryResultStatesItsModelFidelitySeedAndUncertainty` (REQ-CHAT-20261206-002).

### RES-COPT-004 — Forward simulation, inverse design, analysis, visualization

These are four separate capabilities, each reusable outside the demonstrations:
- **Forward simulation** takes a scene and gives rays, irradiance, fluence and the
  energy ledger. It never reads a desired distribution.
- **Inverse design** takes a scene, a target distribution and an objective, and gives
  a surface. Its last step is a forward simulation by the same tracer, and its report
  compares the two.
- **Analysis** computes metrics from forward results.
- **Visualization** draws only what a result holds.

*Verification:* review; `OpticsDemonstrations.ARefractiveTypographyProjectsAReadableResonant` (the design ends with the forward trace and compares the two; REQ-CHAT-20261206-003).

### RES-COPT-005 — Calculated, never drawn

Every projected pattern, image, focal point and intensity distribution shown by the
application, a demonstration or a video comes from the tracer. A target is shown only
labelled as the target, beside the calculated result. A capability that cannot be
implemented to the physical standard is reported as a limitation, never approximated
by a picture.
*Verification:* review; the demonstrations' tests (REQ-CHAT-20261206-007) and the video's check (REQ-CHAT-20261206-009).

### RES-COPT-006 — Every result states how it was obtained

A forward result or a design report states:
- the source, the materials with their provenance, and the wavelengths;
- the fidelity: ray count, grid resolution and design iterations;
- the seed;
- the sampling uncertainty of its irradiance;
- its energy ledger: incident, reflected, transmitted, absorbed, on target, off target
  and escaped, closed to the incident power within the stated sampling error.

The same configuration and seed give the same result for any number of threads.
*Verification:* `OpticsTracer.TheLedgerClosesWithAbsorptionMetalAndTruncation`, `OpticsTracer.TheResultIsTheSameForAnyNumberOfThreads`, `OpticsTracer.EveryResultStatesItsModelFidelitySeedAndUncertainty` (REQ-CHAT-20261206-002).

### RES-COPT-007 — Optical materials in the library

The material library has an optical property set: refractive index and extinction
coefficient as tables over frequency, each with provenance and the wavelength range it
holds for. The reference catalogue gives published dispersion data for:
- air, water, fused silica, borosilicate glass, an optical glass;
- PMMA, polycarbonate, sapphire;
- aluminium, polished stainless steel, gold.

The catalogue cites each source. A project material's optical values can be edited
like any other property.
*Verification:* `OpticsMaterials.*`, `OpticsInterface.MetalReflectanceFromTheComplexIndex` (REQ-CHAT-20261206-002).

### RES-COPT-008 — The eight demonstrations as a series

The prompt's demonstrations A–H are Demo Studio's "Sculpting Light A–H":
- `demo-optics-a-refractive-typography`
- `demo-optics-b-grayscale-caustics`
- `demo-optics-c-reflective-caustics`
- `demo-optics-d-angular-multiplexing`
- `demo-optics-e-chromatic-caustics`
- `demo-optics-f-focal-patterns`
- `demo-optics-g-volumetric-caustics`
- `demo-optics-h-beam-shaping`

The existing demonstrations A–W keep their letters. Each optics demonstration:
- runs on its own;
- can be restored to its original configuration;
- can be run again, including its inverse design;
- runs through the GUI and the automation interface by the same service;
- checks its numbers against stated ranges (its profile's `verification`), and keeps a preview
  of the result it shows.

They are named "Optics A. ..." to "Optics H. ...". Their run kinds (`optics.scene`,
`optics.design`, `optics.forward`, `optics.analysis`, `optics.view`) drive the Optical
Engineering workspace's own buttons (RES-COPT-033). The capability `computational-optics` of
the coverage registry counts them as evidence.

*Verification:* `DemoStudioTest.*` (every bundled demonstration run end to end with its
checks); `OpticsPanelTest.*`; `OpticsService.ASceneReplacedByAnEditedDocumentKeepsItsOrigin`
(REQ-CHAT-20261206-007, `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md`).

### RES-COPT-009 — Manufacturing is out of scope

Fabrication planning, suppliers, procurement and the construction of devices are not
part of this capability. Designed geometry exports through the existing STL, OBJ and
STEP writers. A design's objective may bound slope, sag, curvature and deformation:
this is the interface for manufacturing constraints, and it is all there is.
*Verification:* review; `OpticsDemonstrations.SlopeAndSagLimitsAreAppliedAndReportedAndADesignCanBeCancelled` (REQ-CHAT-20261206-003).

### RES-COPT-010 — Phases as requests, earlier results kept

The work is done in the prompt's phases, each its own request
(REQ-CHAT-20261206-002..010), in the order of the plan. A phase:
- keeps every earlier demonstration and test passing;
- corrects the architecture document where it was wrong;
- states its limitations.

The last phase checks the prompt's definition of done criterion by criterion. Each
criterion gets its evidence, or its limitation is stated.
*Verification:* review; REQ-CHAT-20261206-010.

### RES-COPT-011 — Light sources

A source has a power in watts, a spectrum and an angular distribution. None is assumed
monochromatic, coherent or infinitely small unless it is defined so. The kinds:
- directional (an aperture, uniform or Gaussian);
- sun (the solar disc's angular size);
- point (a cone, isotropic by default);
- extended (an emitting area, cos^m);
- spotlight (cos^m within a cone);
- LED (a small cos^m emitter with a white-LED spectrum);
- laser (a Gaussian beam whose divergence follows from its waist and M²).

Any of them is multispectral when its spectrum has several lines or a band. A source
states its model with every result. The samples of ray i depend only on the seed and i.
*Verification:* `OpticsSources.*` (REQ-CHAT-20261206-002).

### RES-COPT-012 — Surfaces, elements and the scene

The surfaces are:
- planes and sphere caps (exact intersections);
- freeform height fields (C¹ bicubic interpolation; a march and bisection through the
  bounds of the interpolated surface, which rises between its nodes above the highest
  one);
- triangle meshes under a bounding-volume hierarchy.

A plate, lens, mirror, surface or absorber is a set of boundaries, each a surface with
a medium on either side. A plate's edges end where its faces meet them, so the plate is
closed: no light is lost through it, at any shape of its faces. A medium is a catalogue entry, a library material or a
constant. Targets record irradiance on a grid or per triangle. A scene is saved as
`resonant.optical-scene` version 1. A scene that cannot be traced is refused with the
reason: an unknown medium, faces that cross, a lens face smaller than its aperture, no
source.
*Verification:* `OpticsSurfaces.*`, `OpticsTracer.ScenesRoundTripThroughJsonAndBadOnesAreRefused` (REQ-CHAT-20261206-002); `OpticsSurfaces.ARayFindsAHeightFieldWhereItRisesAboveItsHighestNode`, `OpticsSurfaces.APlanesProfileBoundsItsApertureLikeAPlatesWallMeetsItsFaces`, and no lost power in every design of `OpticsInverse.*` and `OpticsDemonstrations.*` (REQ-CHAT-20261206-003).

### RES-COPT-013 — One forward tracer

The tracer is non-sequential. At every boundary it splits a ray into reflected and
transmitted power by the Fresnel coefficients, reflects totally beyond the critical
angle, and absorbs at metals and along paths in absorbing media. A branch is dropped
when its power falls below a stated fraction of its emitted ray's, or past a stated
number of events. Its power is counted as truncated. Rays are traced in parallel, in
blocks fixed by the ray count and merged in order. The same scene and seed give a
bit-identical result for any number of threads. A trace runs as a cancellable job with
progress.
*Verification:* `OpticsTracer.AFlatPlateTransmitsWhatTheIncoherentSumOfItsReflectionsGives`, `OpticsTracer.TotalInternalReflectionReflectsEverything`, `OpticsTracer.APlanoConvexLensFocusesAtItsBackFocalLength`, `OpticsTracer.TheResultIsTheSameForAnyNumberOfThreads`, `OpticsTracer.ATraceRunsAsACancellableJob` (REQ-CHAT-20261206-002).

### RES-COPT-014 — Irradiance and the ledger

Irradiance is power per area on the target's actual surface (W/m²). It is kept per cell
with the sum of squared ray powers, so every cell has its relative standard error, and
it is split by wavelength band on request. The ledger accounts for every emitted watt:
- on each target;
- absorbed in each medium;
- absorbed at each surface;
- escaped forward or backward;
- truncated;
- lost to inconsistent geometry.

It closes to the emitted power to rounding. Each boundary's incident, reflected,
transmitted and absorbed flows are kept beside it.
*Verification:* `OpticsTracer.AUniformBeamLightsTheScreenUniformly`, `OpticsTracer.APointSourceFollowsTheInverseSquareAndCosineCubedLaws`, `OpticsTracer.TheLedgerClosesWithAbsorptionMetalAndTruncation` (REQ-CHAT-20261206-002).

### RES-COPT-015 — Fidelity presets

Three presets set the ray count, the target and design grids and the design
iterations:
- preview: 10⁵ rays, 64²;
- standard: 10⁶ rays, 128²;
- high: 8 × 10⁶ rays, 256².

A scene may give its own numbers. No preset changes the physics, and a result states
its preset and its numbers.
*Verification:* `OpticsTracer.ScenesRoundTripThroughJsonAndBadOnesAreRefused`, `OpticsTracer.EveryResultStatesItsModelFidelitySeedAndUncertainty` (REQ-CHAT-20261206-002).

### RES-COPT-016 — Target distributions

A design aims at a target distribution: a relative irradiance on the target's grid,
peak 1, with a mask of its bright cells (at least half the peak). It is made from:
- text, in the built-in stroke font (light, regular, bold, black; lines centred) or a
  named TrueType font;
- a picture (PNG, JPEG and the other formats stb_image reads), as linear luminance or
  one channel;
- an SVG drawing: paths with every command, rectangles, circles, ellipses, polygons,
  polylines, lines, groups and transforms, filled (non-zero or even-odd) or stroked.
  What it does not read (text, gradients, clipping) is counted and reported;
- shapes painted in order: rectangles, discs, rings, polygons, lines, Gaussian spots,
  linear and radial gradients, checkers;
- Gaussian points of given power, or a grid of values.

The content is placed in a region of the target with a margin, contained or stretched.
It is then processed in a stated order: invert, gamma, threshold, blur, floor,
background. A specification that names an unknown kind, an unreadable file or font,
or gives a dark target is refused with the reason.
*Verification:* `OpticsTargets.*` (REQ-CHAT-20261206-003).

### RES-COPT-017 — The transport map

Which part of the element's aperture lights which part of the target is the L2-optimal
transport map from the source's irradiance on the aperture to the target distribution.
It is computed by the back-and-forth method (gradient ascent on the dual Kantorovich
functional in the H¹ metric, one Neumann Poisson solve a step). Being the gradient of
a convex function, it is what a smooth surface can produce. The map states its L1
error, its iterations and whether it converged.
*Verification:* `OpticsInverse.ThePoissonSolverInvertsTheGridLaplacianWithZeroFluxEdges`, `OpticsInverse.TheTransportMapPutsTheSourcesPowerWhereTheTargetWantsIt` (REQ-CHAT-20261206-003).

### RES-COPT-018 — Refractive and reflective surfaces

From the map, each node of a freeform height field gets the normal that sends its ray
to its target point:
- by the vector form of Snell's law (a refracting face of a plate, the light entering
  the flat back face);
- or by the law of reflection (a mirror).

The heights are integrated from the normals in the least-squares sense, alternating
with the rays' exit points until they agree. A slope limit is applied to the wanted
normals, and the integrated surface's slope is measured against it. A sag limit is
checked. Both are reported as met or not. Nodes that no refraction can serve are
counted and reported.
*Verification:* `OpticsInverse.SnellsLawInVectorFormRefractsAndReflectsTotally`, `OpticsInverse.AUniformTargetGivesAUniformlyLitScreenByRefractionAndByReflection`, `OpticsDemonstrations.SlopeAndSagLimitsAreAppliedAndReportedAndADesignCanBeCancelled` (REQ-CHAT-20261206-003).

### RES-COPT-019 — Forward validation and the design report

A design traces the flat element and the designed element with the forward tracer
(RES-COPT-013). Up to a stated number of correction rounds then multiply the
distribution given to the transport by the ratio of target to result. Each round is
traced, and the best by a stated weighted score is kept. The report
(`resonant.design-report` version 1) gives:
- the method, the target, the source and its model;
- the element before and after (sag, slope, thickness);
- each forward trace with its energy ledger;
- the comparison with the target: normalized cross-correlation, RMSE, PSNR, SSIM, the
  share of power in the target's bright cells, and contrast;
- the efficiency and the improvement over the flat element;
- the convergence of every round;
- the sampling, the constraints, the settings and the time;
- its limitations.

The comparison scales the result to the target's total, so it measures the
distribution and not the power. A design runs with progress and can be cancelled. Its
pictures (target, flat, designed, difference, surface) and its report can be written
to a folder.
*Verification:* `OpticsDemonstrations.ARefractiveTypographyProjectsAReadableResonant`, `OpticsTargets.ComparisonMetricsMeasureTheDistributionNotItsScale`, `OpticsDemonstrations.SlopeAndSagLimitsAreAppliedAndReportedAndADesignCanBeCancelled` (REQ-CHAT-20261206-003).

### RES-COPT-020 — Demonstrations A, B and C: the designs

The computations of Sculpting Light A–C are example specifications in
`examples/optics`, designed and validated by the tests:
- **A, refractive typography.** Sunlight through a PMMA plate writes RESONANT readably
  on a screen 0.5 m away. A sun tilted by 2° moves the word by L·tan(2°) and keeps it
  readable.
- **B, grayscale caustics.** A public-domain portrait, a logo drawn in SVG and an
  abstract image of several grey levels are reproduced. The result follows the levels.
  Its power stays within the ledger. Grayscale is compared with a binary target, a
  coarse grid with a fine one, and few rays with many.
- **C, reflective caustics.** A metal mirror lit at 20° writes a word, a symbol and a
  pattern. The coating's absorption is in the ledger. Aluminium, stainless steel and
  gold are compared in power and colour. The same word made by a lens and by a mirror
  is compared in slope.

Their Demo Studio demonstrations, views and interaction are phase 5
(REQ-CHAT-20261206-007).
*Verification:* `OpticsDemonstrations.*` (REQ-CHAT-20261206-003).

### RES-COPT-021 — One element, several illuminations

A multi-condition design (`resonant.multi-condition-design` version 1) names one element,
one screen and several illumination conditions. Each condition has its own source and
target picture, and a weight. The element's aperture is divided into bands, one per
condition, with widths in proportion to the weights. Each band is designed for its
condition. Under condition k, band k draws picture k on the screen. The other bands,
designed for other light, throw their pictures aside.

The optimization is joint. Every round traces the one assembled element under every
condition. Each condition's error against its target, cross-talk included, corrects its
band. The round with the best weighted score is kept. The design reports, for every
condition:
- its picture;
- the normalized cross-correlation of that picture with every target (the separation
  matrix), beside the targets' own similarity;
- its efficiency;
- for a collimated or sun source, the share of its light on the screen that comes from
  its own band.

The transition between consecutive conditions is traced at intermediate illuminations,
on the screen and on a wider view. The bound on resolvable cells, Δtan θ / (2α) for a
source of angular radius α, is reported for every pair of neighbouring conditions.
Nothing is swapped: every picture is the one element traced under that light. With
`joint: false` each band is corrected alone, for comparison.
*Verification:* `OpticsMultiCondition.*` (REQ-CHAT-20261206-004).

### RES-COPT-022 — Chromatic analysis

A designed element is traced at each of several wavelengths. Its medium's dispersion
n(λ) refracts each wavelength by its own Snell's law. For each wavelength the analysis
gives:
- the picture under the design's source and its comparison with the target;
- the efficiency;
- the centroid and rms size of the image of a collimated beam, on a detector large
  enough that nothing is clipped.

The sizes against the reference wavelength's are the chromatic scale. Their spread is
the lateral colour, and the largest distance between centroids is the centroid spread.
Both are checked against a prediction by Snell's law alone, which does not use the
tracer. The medium's Abbe number is reported. A mirror has no chromatic scale. A study
(`chromatic` block of a caustic design) repeats the design and the analysis for
variants of the design, each a JSON merge patch (medium, screen size, position).
*Verification:* `OpticsSpectral.APrismDispersesAsSellmeierPredicts`, `OpticsSpectral.LateralColourFollowsTheAbbeNumberAndItsPrediction`, `OpticsSpectral.AMirrorHasNoLateralColour`, `OpticsSpectral.TheScreensSizeAndPositionChangeTheColourSeparation` (REQ-CHAT-20261206-004).

### RES-COPT-023 — Multispectral simulation and colour

A source with a broad spectrum traces each ray at its own wavelength. A target records
the power in stated wavelength bands beside the total, and the bands sum to it.
Colour is calculated from the spectrum:
- CIE 1931 colour matching (a published analytic fit);
- XYZ to linear sRGB (D65);
- colours outside the gamut desaturated, never clipped;
- white balanced to the source.

A picture under white light is the bands' colours summed per cell. A picture from
monochromatic channels uses each channel's wavelength.
*Verification:* `OpticsSpectral.ColourMatchingGivesTheHuesOfSpectralLines`, `OpticsSpectral.BandPowersSumToTheTotalAndSpreadAsAPrismSpectrum`, `OpticsSpectral.WhiteLightKeepsTheDesignAndShowsItsColourFringes` (REQ-CHAT-20261206-004).

### RES-COPT-024 — Demonstrations D and E: the designs

The computations of Sculpting Light D and E are example specifications in
`examples/optics`, designed and validated by the tests:
- **D, angular multiplexing.** One aluminium mirror shows RESONANT, a symbol and LIGHT
  for the sun at three positions 15° (one hour) apart. Each picture matches its own
  target best. The transition is traced, and the achievable separation is documented.
- **E, chromatic and multispectral caustics.** A PMMA plate's logo is traced in red,
  green and blue and in sunlight. The lateral colour is measured against Snell's law
  for four media, against the screen's size, and with the picture deflected sideways.
  The geometries that reduce the separation are named. Wavelength-selective targets
  are explored, and the result is stated with its limit. No diffraction is claimed.

Their Demo Studio demonstrations are phase 5 (REQ-CHAT-20261206-007).
*Verification:* `OpticsMultiCondition.TheMirrorShowsEachConditionsOwnPicture`, `OpticsSpectral.*` (REQ-CHAT-20261206-004).

### RES-COPT-025 — Distributions without pictures

A target is a distribution of light, not necessarily a picture. Geometric generators make
one without image or text processing:
- focal points with independent positions, powers and spot sizes;
- grids of points;
- rings, rectangles, discs and lines;
- several regions with their own intensities;
- spatial masks that say which cells are meant to be lit.

The inverse design takes them like any other distribution. For point targets, a spot
analysis gives each spot's power within its radius, as a fraction of the power that
arrives; its centroid error; its rms radius; and its peak.
*Verification:* `OpticsSpatial.GeneratorsMakeDistributionsWithoutPictures`,
`OpticsSpatial.FocalPatternsAreDesignedAndValidated` (REQ-CHAT-20261206-005).

### RES-COPT-026 — Energy in a volume

A scene may hold volumes: axis-aligned boxes divided into voxels. The tracer accumulates in
each voxel the power times the path length of every ray segment that crosses it (the
track-length estimator). It counts a segment's power as it decays along the segment in an
absorbing medium. Each voxel gives:
- the fluence rate Φ = Σ P·L / V, in W/m²;
- the energy density u = Σ P·L·n / (c·V), in J/m³;
- its sampling uncertainty.

These are time-averaged quantities of incoherent light: the energy present in the volume.
They are not the irradiance on a surface, which is the power crossing a unit area of that
surface. Each is shown under its own name and unit.

A scene may also hold focal probes, each a point with a radius. A probe receives the power of
every ray branch that passes within its radius.

Volumes and probes are deterministic, like the rest of the trace. Slices along the three axes
and maximum projections are made from the voxels. A concentration of rays in a volume is
reported as such, never as a three-dimensional image (RES-COPT-003).
*Verification:* `OpticsSpatial.TheFluenceOfACollimatedBeamIsItsIrradiance`,
`OpticsSpatial.ALensConcentratesEnergyAtItsFocus`, `OpticsSpatial.ProbesCountThePowerThatPasses`.

### RES-COPT-027 — Spatial targets

A design target may lie in three dimensions. It is a set of parts, each with a weight:
- points;
- focal lines between two points in space;
- curves of points (arcs and helices);
- planes at any depth, each with its own distribution.

The element's aperture is shared among the parts in tiles, with areas in proportion to the
weights. Each tile is designed toward its own part:
- a lens zone aimed at a point;
- a zone that spreads its light along a line;
- a caustic design for its plane.

The tiles' height fields are joined with constant offsets that match them across their
seams. The steps that remain are reported.

The forward simulation evaluates the result in three dimensions:
- the probes' power at each point;
- the energy density's peak near each point, and its distance from the point;
- the irradiance on each plane against that plane's distribution;
- the volume's slices.
*Verification:* `OpticsSpatial.PointsAtSeveralDepthsAreReached`,
`OpticsSpatial.AFocalLineIsConcentratedAlongItsLength`,
`OpticsSpatial.TwoPlanesReceiveTheirOwnDistributions`.

### RES-COPT-028 — Beam metrics

The analysis of a beam on a target region gives the following. The region is the
distribution's mask, optionally inset by whole cells at its edge.
- the mean irradiance (W/m²);
- the uniformity: 1 − σ/μ, the minimum over the maximum, and the minimum over the mean;
- the RMS and maximum deviation from the target's shape, scaled to the region's power;
- the optical efficiency: the power in the region over the power emitted;
- the power outside the region on the target, and the power that missed the target;
- the sampling noise of the cells as if their rays were independent, an upper bound on what
  the ray count leaves unresolved.

The uniformity is the irradiance's own spread over the evaluated cells, whatever the target's
shape; the deviation measures the distance from the target's shape. The unmodified beam (the
flat element) is analysed in the same way as the optimized output.
*Verification:* `OpticsBeam.AUniformBeamMeasuresUniform`, `OpticsBeam.BeamMetricsAddUp`,
`OpticsBeam.TheShapedBeamIsMoreUniformThanTheUnmodifiedBeam`.

### RES-COPT-029 — Sensitivity and comparison

A designed element can be traced again with one parameter changed:
- the source's direction, angular extent or position;
- the projection distance;
- the optic's relief, scaled;
- its refractive index;
- the wavelength;
- the ray count.

Each value gives the result's metrics, against the target and as a beam. Results can be
compared on one scale: the same peak for every picture, and their metrics side by side.
*Verification:* `OpticsBeam.SensitivitySweepsChangeOneParameter`,
`OpticsBeam.ComparisonsShareOneScale`.

### RES-COPT-030 — Demonstrations F, G and H: the designs

The computations of Sculpting Light F, G and H are example specifications in
`examples/optics`, designed and validated by the tests:
- **F, focal points and illumination patterns.** Several focal points, a ring, a rectangle,
  a line, a grid of points and separated regions are designed by inverse design and validated
  by forward simulation. At least three of them are tested.
- **G, three-dimensional caustics.** A plate concentrates light at points at several depths,
  along a focal line and at two planes with their own distributions. At least one non-planar
  target is evaluated in the volume.
- **H, precision beam shaping.** A Gaussian laser beam is shaped into a uniform rectangle, a
  uniform disc, a ring, a line, several uniform regions and a custom distribution. Each is
  measured against the unmodified beam.

Their Demo Studio demonstrations are phase 5 (REQ-CHAT-20261206-007).
*Verification:* `OpticsSpatial.*`, `OpticsBeam.*` (REQ-CHAT-20261206-005).

### RES-COPT-031 — One service, one funnel

`OpticsService` (`src/core/services/OpticsServices.cpp`) is the only way above the core to the
optical engine. Every client calls it: the automation API, the Python client, the MCP tools, and
the Optical Engineering workspace and Demo Studio of phase 5. It runs every operation through one
funnel, `coupling/OpticsOperations`, which takes the engine's own JSON documents and runs the
engine's own functions; there is no demonstration-only path.

- **Documents.**
  - The kinds are:
    - an optical scene (`resonant.optical-scene`);
    - a caustic design;
    - a chromatic study (a caustic design with `chromatic`);
    - a multi-condition design;
    - a spatial design.
  - A request names its document inline (with the folder its relative files are read from), as
    an example configuration, as a scene the project keeps, or as a file. Naming a file needs the
    files permission.
  - The request may override the document's fidelity and ray count.
- **The project keeps scenes and designs** by name, in the project extension `optics`, each with
  the folder its files are read from. Storing a document, setting one of its members (a source,
  a material, an element or surface, a target, a target distribution, the settings) and
  deleting one are undoable changes. Each is validated by the engine before it is kept; a
  document the engine refuses is not kept.
- **Operations.**
  - `validate`;
  - `forward`, a forward simulation: irradiance maps, the energy ledger, probes and volumes;
  - `design`, the inverse design of each design kind, validated by forward simulation;
  - `analysis`, beam-shaping and spot metrics;
  - `sensitivity`, a sweep of one of the eight parameters;
  - `compare`, several results on one scale and against a target.

  Each runs now or as a job. A job reports its progress, can be cancelled and works on the
  project as it was when it started.
- **Results.**
  - The session keeps every result. Its latest six runs it also keeps in full, so that analysis,
    sensitivity and the engine's own outputs can follow, and the latest design of each kept
    scene too (REQ-CHAT-20261206-009).
  - A result document (`resonant.optics-result`) carries:
    - the engine's report;
    - the irradiance maps (power per cell, W, with the cell area);
    - the designed geometry (heights in metres on the node grid);
    - the designed scene, a scene document that traces the designed element.
  - Export writes JSON, the maps and heights as CSV, the element as a closed solid (STL and OBJ)
    and the engine's own outputs. Export needs the files permission.
- **The eight Sculpting Light configurations** are examples in `examples/optics`. The catalog
  lists them, and the same operations run them by id.

*Verification:* `OpticsOperations.*`, `OpticsService.*` (REQ-CHAT-20261206-006).

### RES-COPT-032 — The automation interface

`OpticsService` in `proto/resonant/v1/optics/optics_service.proto` exposes every operation of
RES-COPT-031. Its handlers are in `src/automation_api`, and the Python client and the MCP tools
offer it at their levels:

| Level | Tools |
|---|---|
| read | the catalog, scenes, evaluation, results, the workspace's views (`GetOpticsView`) |
| modify | storing and editing scenes |
| execute | jobs |
| files | export |

Documents and results travel as `google.protobuf.Struct` in the engine's own JSON form, and a
member's value as `google.protobuf.Value`. Progress and cancellation go through `JobService`. A
call without the permission it needs is refused.

There are eleven RPCs and eleven MCP tools.

*Verification:* `python/tests/test_optics_api.py` (against the headless host);
`AutomationApi.TheDispatcherImplementsExactlyTheContractsMethods`; the schema and documentation
checks (REQ-CHAT-20261206-006).

### RES-COPT-033 — The Optical Engineering workspace

The application's Optical Engineering workspace (a panel, `app/OpticsPanel`, with
`app/OpticsController`) works through `OpticsService` only. It computes no optics itself; what it
shows, the service computed.

- **Configurations.**
  - Any of the eight Sculpting Light configurations, or any document, is kept in the project as
    a named scene.
  - Restoring a configuration keeps the example's original document again under its name. An
    edited document kept under a name the project already keeps keeps that scene's origin, so a
    configuration can be restored after any edit.
  - Every change is one undoable step of the project.
- **Scene editor.** The document's members (sources, the element or elements, the media and
  materials, the target, the targets, the settings) are listed. Each one is edited as the
  engine's own JSON and kept only when the engine accepts it.
- **Target editor.** A target distribution is made from text, an image file, an SVG file, a
  geometric pattern or shape, or the engine's own definition. Its intensity processing is set
  (floor, gamma, inversion). One of several named targets is selected, and a design's conditions
  and spatial targets are listed and edited.
- **Design editor.** The parameters of a design document are edited by name:
  - the surface geometry (the element's size and thickness, the surface's nodes);
  - the optical material (the element's medium or coating, from the reference catalogue and the
    project's optical materials);
  - the source (kind, power, wavelength and angle of incidence);
  - the target (its distance, orientation and size);
  - the sampling (fidelity, rays, target cells, iterations, corrections).
- **Solver controls.**
  - A design, a forward validation, an analysis or a sensitivity sweep runs as a job, with its
    progress, and it can be cancelled.
  - A design's convergence (score, correlation and efficiency per corrected iteration, and the
    transport solver's error per iteration) is plotted from its report.
  - The metrics of the latest result are listed.
- **Six visualization modes** of a result, built by `coupling/OpticsVisualization` from the
  run's own scene, trace and design, and shown in the application's viewport:
  - engineering (the layout to scale, the targets coloured by irradiance);
  - ray paths (coloured by wavelength or power);
  - surface geometry (the designed heights, exaggerated by a stated factor);
  - irradiance heat map (on each target, and in two dimensions with axes);
  - volumetric (energy density in the run's volumes, framed on them, its colour scale ending at the
    99th percentile of the lit voxels' density, so that concentrations show; REQ-CHAT-20261206-009);
  - cinematic presentation (the light on the screen in the colour of the source's spectrum,
    exposed and tone-mapped). The presentation is a display, not a measurement, and says so.

  A design run is shown at its final trace, or at its initial one when asked. A multi-condition
  design is shown under one of its conditions, and a chromatic study at its base case or one of
  its variants. The view's summary says what it shows by id (`shows`). An irradiance view faces
  its target from the side the light arrives from, with the target's up as the picture's up, so
  a picture designed on the target reads as designed and not mirrored. The other views but the
  surface view look at the scene obliquely from that side too, with the target's up towards the
  top of the picture (REQ-CHAT-20261206-009). A design's irradiance is shown beside the
  distribution the design was made for (the intended target: relative, peak 1, in the same frame
  and cells, named as what was asked and not a result).
- **Demonstrations.** Demo Studio's Optics A–H (RES-COPT-008) run through the panel's own
  buttons, so what a demonstration does can be repeated by hand.
- **The same views through the automation interface.** `GetOpticsView` returns a view's summary,
  its picture and its datasets in the visualization engine's JSON form (RES-COPT-032).

*Verification:* `OpticsVisualization.*`; `OpticsService.ASceneReplacedByAnEditedDocumentKeepsItsOrigin`;
`OpticsPanelTest.*`; `python/tests/test_optics_api.py` (`GetOpticsView`) (REQ-CHAT-20261206-007,
`docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md`).

### RES-COPT-034 — The scientific foundations, stated

`docs/optics/SCIENTIFIC_FOUNDATIONS.md` is the scientific reference of the domain. It covers
geometric optics, ray tracing, reflection, refraction, the Fresnel equations, caustic
formation, computational caustics, inverse optical design, optimal transport, irradiance
reconstruction, chromatic dispersion, multi-condition optimization, three-dimensional ray
distributions, beam shaping, numerical accuracy and the simulation's limitations. Each topic:
- is labelled as established physics, a published method, Resonant-specific or exploratory;
- states its assumptions and equations;
- cites the scientific literature it rests on (books and papers that exist, with their DOIs
  where they have one), and names the Resonant tests that check it.

A Resonant algorithm is never presented as a published method, and a published method is
cited where it is used.
*Verification:* review; `scripts/doc_integrity.py`; every cited test exists
(REQ-CHAT-20261206-008).

### RES-COPT-035 — The flagship presentation: Sculpting Light, eight optical experiments

Demo Studio's `demo-optics-flagship`, "Sculpting Light: Eight Optical Experiments", presents the
eight Sculpting Light configurations in one sequence. It opens the example project
`examples/optics/sculpting-light.resonant` and designs each configuration in the run.

- **Opening.** The plate of configuration A, the sun and the screen, then the word on the
  screen, with the title card "SCULPTING LIGHT", "Eight Computational Optics Experiments".
- **The eight experiments** in turn, each headed by its number and name. Each view is labelled
  as a forward simulation or an inverse design:
  - refractive typography (the solver, the flat plate's trace, the surface, the rays, the word);
  - the grayscale portrait;
  - the reflective caustic (the mirror, its rays and its word);
  - angular multiplexing (the same mirror under three positions of the sun);
  - chromatic caustics (the design wavelength, white light, fused silica and polycarbonate);
  - the focal points;
  - the three-dimensional caustic (its volume and rays);
  - beam shaping (the beam before and after, and its independent forward validation).
- **Closing.** A montage of the eight designs shown again (`optics.view` with `scene`: that
  scene's latest design in this session), then the title card "RESONANT", "Engineering the
  Geometry of Light", with the statement that every result shown is a simulation of an idealized
  scene: nothing was fabricated or measured.

Every picture is a view of a result the run computed. The titles and labels are text over those
views; no word or picture is composited onto a screen. A design's irradiance is shown beside the
target it was designed for (RES-COPT-033). The session keeps each kept scene's latest design in
full (RES-COPT-031), so the montage can show all eight. The profile checks the eight designs'
numbers with the criteria of the single demonstrations.

The video is made reproducibly by `tools/demo/record_videos.py --only demo-optics-flagship` (the
standard profile): 1920 × 1080, 30 frames per second, H.264 in MP4, narrated. Its length follows the narration (about four
minutes).

*Verification:* the flagship's run and its 22 checks; `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly`;
`DemoCoverage.TheBundledCoverageHasNoProblemAndItsReportIsCurrent`;
`OpticsPanelTest.ADesignRunsAsAJobAndEveryViewShowsItsResult` (the intended target, `scene`);
`OpticsVisualization.EveryViewOfADesignShowsTheRunsOwnNumbers` (the intended target, the lit side);
`OpticsService.EachKeptScenesLatestDesignStaysViewableAfterManyRuns`;
`DemoAnnotations.EveryKindIsCheckedAndKeptThroughItsFile` (the title card) (REQ-CHAT-20261206-009,
`docs/demos/DEMO_VIDEOS.md`).

### RES-COPT-036 — Verification: convergence, performance and the definition of done

The computational optics capability is verified as a whole against the prompt's definition of done
(its 24 criteria), each mapped to the requirement, tests and evidence that show it, in
`docs/optics/VERIFICATION.md`. A criterion that is not met to the required physical standard is
stated there as a limitation, not hidden.

- **Numerical convergence.** Each numerical method converges at the rate it should:
  - the forward tracer's irradiance converges to a closed form as the rays increase, at least
    as fast as Monte Carlo's 1/sqrt(N), and the error each result states per cell is not smaller
    than the error it makes;
  - the Neumann Poisson solver is second order in the grid spacing;
  - the transport map's residual falls to the push-forward estimate's sampling floor, its dual
    functional rises, and the map converges as its grid is refined;
  - an inverse design does not measure worse with more correction rounds, and a coarser transport
    grid measures worse.
- **Performance.** The perf lane's benchmark times the tracer (rays per second) and each of the
  eight inverse designs at standard fidelity through the operations funnel; the numbers measured
  are recorded with the evidence.
- **Regression.** The tiers' suites pass on the request's code, so existing capabilities stay
  intact.
- **Videos.** The flagship and the eight demonstration videos are checked with `ffprobe`
  (H.264, 1920 × 1080, 30 frames per second, AAC sound as long as the picture). The published
  copies match their checksums.

*Verification:* `OpticsConvergence.TheIrradianceConvergesToTheClosedFormAsTheRaysIncrease`,
`OpticsConvergence.ThePoissonSolverIsSecondOrderInTheGridSpacing`,
`OpticsConvergence.TheTransportMapConvergesInItsIterationsAndUnderRefinement`,
`OpticsConvergence.ADesignDoesNotGetWorseWithMoreCorrectionsOrAFinerGrid`,
`OpticsBenchmark.DISABLED_BenchmarkTheTracerAndTheEightDesigns` (perf lane); the t2 run and the
evidence of REQ-CHAT-20261206-010 (`docs/optics/VERIFICATION.md`).
