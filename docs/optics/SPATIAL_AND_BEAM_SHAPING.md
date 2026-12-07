# Focal patterns, light in three dimensions, and beam shaping

**Status:** current (REQ-CHAT-20261206-005, Sculpting Light phase 4). Requirements
`RES-COPT-025..030`, with `RES-COPT-003` and `RES-COPT-019`
(`docs/requirements/computational_optics.md`); decision ADR-000336; the architecture in
`docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md`. It builds on inverse design
(`docs/optics/INVERSE_DESIGN.md`) and the engine (`docs/optics/OPTICAL_ENGINE.md`).

Phase 4 designs light for engineering rather than for pictures:
- focal points and illumination patterns on a plane (demonstration F);
- light concentrated at places in three dimensions (demonstration G);
- a laser beam reshaped into uniform fields, measured as an illumination engineer would
  (demonstration H).

Every result is a forward simulation of the designed element by the same tracer as every
other result. The design's internal model is never shown as the result.

The code is in `src/core/optics`:

| Unit | Does |
|---|---|
| `TargetDistribution` | the geometric generators: focal points, grids of points, rings, rectangles, discs, lines, regions of their own intensities, explicit masks |
| `Fluence` | volumes (voxel grids of fluence rate and energy density) and focal probes, accumulated by the tracer |
| `SpatialDesign` | a design whose target is a set of parts in space: points, focal lines, curves of points, planes; tiles, joining, the evaluation in three dimensions (demonstration G) |
| `OpticalAnalysis` | spot metrics, beam metrics, sensitivity sweeps, comparisons on one scale |
| `SurfaceDesign` | `constructSurfaceToPoints`: a surface that sends each node's light to its own point in space |
| `ImageFile` | `writeHeatmapPng`: a perceptually uniform heat map (viridis) for irradiance and energy density |

## Distributions without pictures (F)

### The generators

A target distribution is made from a JSON specification
(`src/core/optics/TargetDistribution.h`). Besides text, images and SVG drawings, these
need no picture at all:

| Kind | Specification | Makes |
|---|---|---|
| `points` | `{"points": [{"position": [x, y], "power": 1, "radius": m}]}` | Gaussian spots, each with its own position, relative power and 1/e² radius; the peak of a spot of power P and radius r is P/r² before the whole is scaled |
| `grid` | `{"rows", "columns", "center", "pitch": [px, py], "radius", "power"}` | a grid of equal spots |
| `shapes` | `ring`, `rectangle`, `disc`, `polygon`, `line`, `gaussian`, gradients | filled shapes, each with a `value`, painted in order |

A specification may give `"mask": {"shapes": [...]}`: the cells meant to be lit, whatever
their level. Without it the lit cells are those at or above half the peak, so a region
meant to receive 30 % of the peak would count as dark. The mask matters to the metrics:
the power in the mask, the beam metrics, and the contrast.

### Spot metrics

For a `points` or `grid` target, `analyseSpots` measures each spot on the forward
simulation's irradiance:
- the power within the spot's radius, and its fraction of the power on the target;
- the spot's share: its relative power over the sum of all the spots';
- the centroid of the light within twice the radius, and its distance from the spot;
- the rms radius about the centroid, and the peak irradiance.

A Gaussian spot holds 1 − e⁻² = 86.5 % of its power within its 1/e² radius, and its rms
radius is r/√2. A perfect spot of share s therefore shows a fraction of 0.865 s.

### Demonstration F

`examples/optics/f-focal-patterns.json`: a collimated 550 nm beam through a
100 × 100 × 5 mm PMMA plate, onto a 120 mm screen 0.5 m away. Seven named targets;
`selected` chooses one. Measured at standard fidelity (10⁶ rays, 128² target and transport
cells, 129² surface nodes, seed 1, 16 threads). NCC is the flat plate → the designed one.

| Target | NCC | Measured on the screen | Sag, max slope | Time |
|---|---|---|---|---|
| `single-focus` (4 mm spot) | 0.04 → 0.996 | 85.4 % within 4 mm (a perfect spot: 86.5 %); rms radius 2.65 mm (2.83 mm); centroid on the spot | 9.3 mm, 0.25 | 14 s |
| `focal-points` (four, powers 1, 0.5, 0.75, 1, one of 6 mm) | 0.08 → 0.985 | each spot 89–93 % of a perfect spot's fraction; the 0.5 spot gets 0.52 of the first's power; centroids within 0.06 mm | 3.8 mm, 0.15 | 11 s |
| `grid` (3 × 3, 30 mm pitch) | 0.12 → 0.986 | on average 80 % of each spot's share within its radius (93 % of a perfect spot's); centroids within 0.09 mm | 1.5 mm, 0.08 | 10 s |
| `ring` (r = 40 mm, 8 mm wide) | 0.26 → 0.843 | 87 % of the light on the ring; brightest at its inner edge | 1.7 mm, 0.09 | 10 s |
| `rectangle` (70 × 45 mm) | 0.36 → 0.959 | 93 % in the rectangle | 4.1 mm, 0.12 | 10 s |
| `line` (90 × 6 mm) | 0.14 → 0.938 | 82 % on the line | 4.1 mm, 0.16 | 13 s |
| `regions` (1.0, 0.6 and 0.3 of the peak) | 0.32 → 0.965 | 91 % in the three regions | 9.4 mm, 0.19 | 9 s |

The plate's two faces reflect 7.6 % of the light (Fresnel); the ledger shows it. The
tests design all seven at preview fidelity (`OpticsSpatialGenerators.*`).

Two shapes are harder than the rest, for reasons in the transport, not in the tracer:
- **The ring.** Its lit set has a hole, so it is not convex. The optimal transport from a
  square beam to it is then discontinuous: the beam must be cut around the hole
  (Caffarelli, 1992). A continuous surface can only approximate a cut. Light gathers at
  the ring's inner edge, and a faint haze crosses the hole. In the grid and the focal
  points, the same cuts show as faint lines joining the spots.
- **An oblique line.** The same 90 × 6 mm line at 24° to the beam's sides reaches only
  NCC 0.63 (82 % → 65 % on the line): the transport solver stalls on shearing a square
  into a thin oblique strip. A line along a side of the beam, as in a line scanner, is
  reached well, so that is the example. Rotating the element turns the line.

## Energy in a volume

A volume in a scene is an axis-aligned box of voxels. The tracer adds every ray
segment's power times its length to each voxel the segment crosses (the track-length
estimator; Lux and Koblinger, 1991), walked voxel by voxel (Amanatides and Woo, 1987).
Each voxel gives:
- the fluence rate Φ = Σ P·L / V, in W/m²: the power crossing a small sphere at that
  place, per area of its cross-section, whatever the direction;
- the energy density u = Σ P·L·n / (c·V), in J/m³: the light's energy present per
  volume, time-averaged;
- its sampling error.

These are not irradiance. Irradiance is the power crossing a unit area of a surface, and
it depends on how the surface is turned. Fluence rate does not. A collimated beam
crossing a plane square on has the same irradiance on that plane and fluence rate in the
volume (`OpticsSpatialVolume.TheFluenceOfACollimatedBeamIsItsIrradiance`). Light
crossing from several directions at once has a fluence rate above the irradiance on any
plane. Each quantity is shown under its own name and unit.

A probe is a point with a radius. It receives the power of each ray branch that passes
within its radius, once per branch. Probes measure a focus precisely where the voxels
are coarse: a slowly converging beam fills one voxel over a long stretch of its axis, so
voxels resolve a focus across the beam far better than along it.

Writers give each volume as slices along x, y and z, as maximum projections, and as a
legacy VTK file of the energy density for volume rendering elsewhere.

## Light in three dimensions (G)

### The specification

A spatial design (`resonant.spatial-design`, `src/core/optics/SpatialDesign.h`) has a
caustic design's source, element and settings. In place of one screen, it has parts:
- `point`: a position in space;
- `line`: a focal line between two points;
- `curve`: points on an arc or a helix;
- `plane`: a plane at any depth with its own distribution.

Each part has a weight.

### The method

One smooth surface cannot send light to several unrelated places at several depths at
once. So the element's aperture is shared among the parts, in tiles whose areas are in
proportion to the weights. The tiles lie in rows, as many rows as keep them closest to
square, with each part's tile on the side of the element nearest to it. Each tile is
designed toward its own part:
- **a point:** every node of the tile sends its light to the point (a lens zone,
  `constructSurfaceToPoints`);
- **a line:** the tile's nodes along its longer side send their light to successive
  points of the line, so equal lengths of the line receive equal areas of the tile. This
  is the geometric-optics counterpart of an axicon's focal line;
- **a plane:** a complete caustic design of the tile for that plane and distribution, with
  its own forward-validated corrections.

The tiles' reliefs are joined on one node grid, twice as fine as one design's. Each tile
is raised by a constant chosen by least squares so that the reliefs best agree across
every seam. The steps that remain are reported: a lens zone aimed at 300 mm and one aimed
at 600 mm have different sags, and no constant removes the difference.

The joined element is then traced in three dimensions:
- the planes become detectors that light passes through, so a far plane still receives
  its light;
- each point has a probe, plus probes a quarter of its throw before and after it along its
  beam;
- each line has seven probes along it;
- a volume around the parts records the energy density.

### What the result means

A part receives a concentration of rays. It is measured as:
- the power through its probe;
- that power against the probes before and after it, which says the light is
  concentrated at that depth;
- the energy density across the beam in its own depth slice;
- for a plane, the irradiance against its distribution.

Several concentrations at several depths are not a three-dimensional image. Between
them and beyond them the same light is spread out, and it would light anything placed
there (RES-COPT-003).

### Demonstration G

`examples/optics/g-volumetric-caustics.json`: a collimated 550 nm beam through a
100 × 100 × 5 mm PMMA plate. The parts:
- three focal points at 300, 450 and 600 mm;
- a focal line along the axis from 350 to 550 mm;
- five points on a helix (radius 10 mm, one turn over 120 mm);
- a 40 mm ring on a plane at 350 mm, and a 40 mm cross on a plane at 600 mm.

Measured at standard fidelity: a 257² joined relief and a 32 × 30 × 96 volume (4.4 mm
voxels), in 18 s.

| Part | Share of the aperture | Measured |
|---|---|---|
| points at 300, 450, 600 mm | 8.7 % each | 86–87 % of each tile's power through a 2 mm probe at the point, against 20–22 % a quarter of the throw before and after it; the energy-density peak of its slice within 2.4 mm of the point, 40–82 times the volume's mean |
| focal line, 350–550 mm | 13 % | every one of seven probes along it receives light (the least 49 % of the most, at its near end); energy density along it 36 times the volume's mean |
| helix, five points | 3.5 % each | 80–82 % of each tile's power at its point, against 36–55 % before and after (their tiles are small, so their beams stay narrow); peaks within 2.5 mm |
| ring at 350 mm | 22 % | NCC 0.83 against its own distribution |
| cross at 600 mm | 22 % | NCC 0.93 against its own distribution |

The relief's sag is 8.9 mm. The seams keep steps of 1.7 mm rms and 5.2 mm at most, where
lens zones of different depths meet. The ledger closes to 3 × 10⁻¹³ of the emitted power.
The tests (`OpticsSpatial.*`) design G at preview fidelity and check each kind of part.

## Beam shaping (H)

### The metrics

`analyseBeam` measures a forward simulation's irradiance on a target region: the
distribution's mask, inset by whole cells at its edge, because the edge cells of any real
beam are partly lit. It gives:
- the mean, minimum and maximum irradiance, in W/m²;
- the uniformity 1 − σ/μ (never below 0), the minimum over the maximum and the minimum
  over the mean. These measure the light's own spread over the region, whatever the
  target's shape;
- the rms and maximum deviation from the target's shape: (E − T′)/mean(T′), with T′ the
  target scaled to the region's power. These measure the distance from what was wanted,
  and they are the measure for a field that is not meant to be uniform;
- the optical efficiency: the power in the region over the power emitted;
- the power on the target outside the region, and the power that missed the target;
- the sampling noise: each cell's relative error as if its rays were independent,
  1/√rays. It is an upper bound: emission is a low-discrepancy sequence, whose error is
  usually far smaller.

The unmodified beam (the flat element, traced in the same run) is measured the same way.

### Demonstration H

`examples/optics/h-beam-shaping.json`: a 532 nm Gaussian laser beam (1/e² radius 15 mm,
M² = 1) through a 50 × 50 × 4 mm fused-silica plate, onto a 100 mm work plane 0.4 m away.
Measured at standard fidelity. The values are the unmodified beam → the shaped beam.

| Field | Uniformity | Min/max | RMS deviation | Efficiency | Outside the region | Time |
|---|---|---|---|---|---|---|
| `uniform-rectangle` (60 × 40 mm) | 0 → 0.980 | 0 → 0.86 | 1.53 → 0.020 | 0.926 → 0.927 | 0.4 % | 15 s |
| `uniform-disc` (r = 30 mm) | 0 → 0.970 | 0 → 0.79 | 1.66 → 0.030 | 0.932 → 0.924 | 0.7 % | 15 s |
| `ring` (r = 35 mm, 10 mm wide) | 0 → 0.731 | 0 → 0.37 | 1.27 → 0.27 | 0.004 → 0.848 | 8.3 % | 13 s |
| `line` (80 × 6 mm) | 0 → 0.538 | 0 → 0.12 | 1.45 → 0.46 | 0.301 → 0.798 | 13 % | 12 s |
| `regions` (three rectangles) | 0 → 0.830 | 0 → 0.12 | 3.02 → 0.17 | 0.110 → 0.835 | 9.6 % | 12 s |
| `custom` (a ramp, 30 % → 100 %) | not a uniform field | — | 2.02 → 0.022 | 0.932 → 0.929 | 0.3 % | 18 s |

The plate's two faces reflect 6.9 % (Fresnel), which is the power that misses the work
plane. The Gaussian's peak is several times the target level and its edges fall to
nothing, so its uniformity over the region is below zero, shown as 0.

- The rectangle and the disc are the classic tasks of a refractive beam shaper (Dickey,
  2014). Over the region inset by one 0.8 mm cell, the rectangle is uniform to 2 % rms.
  The flat plate already puts the beam inside these regions: what it lacks is
  uniformity, not efficiency.
- The ring and the line are harder. The ring has a hole: the transport is discontinuous,
  as in F. The line is 6 mm across, eight cells: its uniformity is set by the few cells
  across it, whose edge cells the inset removes only in part.
- The regions are lit at one level each, uniform to 0.83, but a few cells inside them stay
  dim, so their minimum over maximum is low.

The tests (`OpticsBeam.*`) design all six at preview fidelity. They check that each
uniform field is far more uniform than the unmodified beam, and that the ramp follows
its shape.

### Sensitivity

`sweepSensitivity` traces a designed element again with one parameter changed and
everything else as designed:
- `direction`: degrees, the source turned about the element's up axis;
- `angular-extent`: radians; a sun's angular radius or a laser's divergence;
- `position`: metres, the source moved along the element's up axis;
- `distance`: metres, the target moved along the line from the element;
- `relief`: the designed heights scaled (1 is the design, 0 the flat plate);
- `index`: the element's refractive index;
- `wavelength`: metres, monochromatic light;
- `rays`: the number of rays.

Each value gives the image metrics against the target, the beam metrics and the
efficiency. H's rectangle at standard fidelity:

| Parameter | Values | Uniformity | RMS deviation | Efficiency |
|---|---|---|---|---|
| `relief` (scale) | 0 / 0.5 / 0.9 / 1 / 1.1 | 0.000 / 0.313 / 0.802 / 0.980 / 0.890 | 1.528 / 0.687 / 0.198 / 0.020 / 0.110 | 0.926 / 0.925 / 0.927 / 0.927 / 0.897 |
| `direction` (°) | 0 / 0.5 / 1 / 2 | 0.980 / 0.771 / 0.635 / 0.426 | 0.020 / 0.229 / 0.365 / 0.574 | 0.927 / 0.875 / 0.804 / 0.647 |
| `position` (mm) | 0 / 2 / 5 | 0.980 / 0.750 / 0.358 | 0.020 / 0.250 / 0.642 | 0.927 / 0.926 / 0.919 |
| `distance` (m) | 0.3 / 0.35 / 0.4 / 0.45 / 0.5 | 0.602 / 0.763 / 0.980 / 0.923 / 0.925 | 0.398 / 0.237 / 0.020 / 0.077 / 0.075 | 0.927 / 0.927 / 0.927 / 0.888 / 0.820 |
| `angular-extent` (mrad) | 0 / 2 / 5 / 10 | 0.980 / 0.957 / 0.924 / 0.886 | 0.020 / 0.043 / 0.076 / 0.114 | 0.927 / 0.923 / 0.908 / 0.876 |
| `index` (n) | 1.44 / 1.46 / 1.48 | 0.897 / 0.979 / 0.954 | 0.103 / 0.021 / 0.046 | 0.932 / 0.927 / 0.917 |
| `wavelength` (nm) | 450 / 532 / 650 | 0.971 / 0.980 / 0.973 | 0.029 / 0.020 / 0.027 | 0.926 / 0.927 / 0.928 |
| `rays` | 10⁴ / 10⁵ / 10⁶ | 0.600 / 0.925 / 0.980 | 0.400 / 0.075 / 0.020 | 0.927 / 0.927 / 0.927 |

- The designed values (relief 1, no tilt, 0.4 m, n = 1.4607 at 532 nm) give the best
  field; each change away from them costs uniformity.
- The tightest tolerances are the beam's direction and its centring: a 0.5° tilt or a
  2 mm decentring (about an eighth of the beam's radius) brings the uniformity from 0.98 to
  about 0.75. A refractive beam shaper is aligned to its beam (Dickey, 2014).
- A longer throw keeps the field uniform but makes it larger: at 0.5 m the uniformity is
  still 0.93, while 18 % of the light falls outside the region. Uniformity alone does not
  see a wrong size; the efficiency does.
- The wavelength matters little: fused silica's index changes by about 0.009 between 450
  and 650 nm.
- At 10⁴ rays most of the spread is sampling noise; measuring a uniformity of 0.98 needs
  about 10⁶ rays. The noise bound (0.69, 0.20, 0.06) is larger than the spread it bounds.

### Comparisons on one scale

`compareOnOneScale` divides every picture by the largest cell of them all, so that equal
brightness means equal irradiance. `writeComparison` writes one heat map per result and
the numbers. Shown on its own scale, the shaped field and the unmodified Gaussian would
both look "full"; on one scale the Gaussian's peak sets the white, and the shaped field
shows its true, lower level (`OpticsBeam.ComparisonsShareOneScale`).

## Verification

| Test | Checks |
|---|---|
| `OpticsSpatialGenerators.GeneratorsMakeDistributionsWithoutPictures` | spots at their positions with their powers; nine maxima for a 3 × 3 grid; ring, rectangle and line areas; an explicit mask that keeps a dim region the automatic one drops |
| `OpticsSpatialGenerators.FocalPatternsAreDesignedAndValidated` | F's seven targets designed and traced: spot fractions, centroids, power ratios and rms radius; ring, rectangle, line and regions by NCC and the power in the mask |
| `OpticsSpatialVolume.*` | fluence rate P/A and energy density P/(A c) of a collimated beam in every voxel; n times the energy in a medium of index n; a biconvex lens's energy-density peak at f = R/(2(n − 1)); probes against P π r²/A; determinism |
| `OpticsSpatial.*` | G: points at three depths reached and concentrated at their depths; the helix's points reached; the focal line lit along its length; each plane matching its own distribution and not the other's |
| `OpticsBeamMetrics.AUniformBeamMeasuresUniform` | the metrics on constructed fields with known values (uniformity 1 and 0.5, min/max, deviation, noise, the inset) |
| `OpticsBeam.*` | H: the metrics add up with the ledger; six fields, each far more uniform than the unmodified beam (or, the ramp, close to its shape); the eight sensitivity parameters; comparisons on one scale |

## Limitations

- Geometric optics of incoherent light, as everywhere in the engine. A laser is traced as
  incoherent rays: no interference, no speckle and no diffraction. A real 50 mm shaper
  for a coherent beam would show speckle and edge diffraction that this model omits.
- The transport is discontinuous for targets that are not convex (rings, separated
  spots), and a continuous surface only approximates it. The solver also stalls on thin
  oblique strips.
- A spatial design shares its aperture: each part receives only its tile's light. Its
  tiles are joined with steps, which scatter some light. A mould or a lathe can make a
  stepped surface, as Fresnel lenses are made; a smooth casting cannot.
- Probes and voxels measure where rays concentrate, not an image in space.
- The sensitivity sweeps change one parameter at a time. They are not a tolerance
  analysis of combined errors.

## References

- J. Amanatides and A. Woo, "A fast voxel traversal algorithm for ray tracing",
  Eurographics 1987, pp. 3–10.
- I. Lux and L. Koblinger, *Monte Carlo Particle Transport Methods: Neutron and Photon
  Calculations*, CRC Press, 1991 (the track-length estimator).
- L. A. Caffarelli, "The regularity of mappings with a convex potential", *Journal of
  the American Mathematical Society* 5 (1992), pp. 99–104.
- F. M. Dickey (ed.), *Laser Beam Shaping: Theory and Techniques*, 2nd ed., CRC Press,
  2014.
