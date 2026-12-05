# Engineered Wave Structures

**Requirements:** `docs/requirements/metamaterials.md` RES-META-013 and later.
**Decision:** ADR-000241. **Audit:** `docs/architecture/ENGINEERED_WAVE_STRUCTURE_AUDIT.md`.

An engineered wave structure is a structure whose geometry, periodicity and
material distribution are chosen to control a wave. This document describes
how Resonant represents one. What each part can do today, and with which
limits, is in `IMPLEMENTATION_STATUS.md` ("Engineered wave structures").

## The description (`src/core/metastructure`)

The description holds structure only: no property values and no physics. A
wave domain resolves the material references into its own properties and
applies its own equations.

### Lattice (`WaveLattice.h`)

One to three translation vectors. Named kinds: chain, square, rectangular,
triangular, hexagonal (the honeycomb: the triangular translations with two
sites per cell), cubic; and custom vectors. A lattice gives:

- the length, area or volume of its cell;
- its reciprocal vectors, with `a_i . b_j = 2 pi delta_ij`;
- fractional coordinates and the reduction of a point into the cell;
- the rotations about the normal that map it onto itself.

### Unit cell (`UnitCell.h`)

- **Background:** the matrix material.
- **Regions:** a shape (circle or sphere, rectangle, ellipse, polygon, layer
  between two fractional positions, ring with an optional opening), a role
  (inclusion, void, channel, cavity, layer, wall, resonator), a material
  reference and a treatment (`material`, `rigid`, `pressure-release`). Where
  regions overlap, the later one is used, and the validation says so.
- **Periodic images:** a point is reduced into the cell first; a region that
  crosses the cell's edge is seen through its images in the neighbouring
  cells. This is the periodic boundary relationship of the description.
- **Embedded resonators:** lumped resonators at points, with the physical
  parameters of their kind (`mass-spring`: mass, stiffness; `helmholtz`:
  cavity volume, neck area, neck length; `membrane`: mass, stiffness, area;
  `side-branch`: length, area). They are data here; whether and how a solver
  couples them is the solver's statement.
- **Interfaces:** between two regions (or a region and the matrix) with a
  condition (`continuous`, `rigid`, `impedance`, `sliding`, `spring`), its
  parameters and an optional material.
- **Orientation:** the content of the cell turned about the cell's centre;
  the lattice stays, so turned cells still tile.
- **Symmetry:** found by comparing the region map with its image under each
  operation the lattice allows (mirrors, inversion, C3, C4, C6 about the
  cell's centre). Only what the description has is reported.

### Design parameters

Every editable number has a key and an SI unit:

| Key | Meaning |
|---|---|
| `lattice.a`, `lattice.b` | lengths of the translations; a square, triangular, hexagonal or cubic cell keeps its shape |
| `region/<id>/radius`, `innerRadius`, `openingAngle`, `rotation`, `width`, `height`, `from`, `to`, `x`, `y`, `z` | the region's shape and position |
| `resonator/<id>/<parameter>` | a resonator's physical parameter |
| `interface/<id>/<parameter>` | an interface parameter |
| `orientation`, `thickness` | of the cell |
| `counts.1..3` | cells along each translation (assembly) |
| `grading/<n>/start`, `end`, `exponent` | a grading's values (assembly) |

Changing a lattice length keeps each region at its fractional position; a
region's size is its own parameter.

### Validity and manufacturing

The validation reports errors and warnings with a code. Errors include a
region wider than its cell (it would overlap its own image), a feature below
`manufacturing.minimumFeature`, a wall to the region's own periodic image
below `manufacturing.minimumWall`, unknown resonator kinds, missing
resonator parameters, and interfaces that name unknown regions. The wall
check does not measure the gap between two different regions.

### Assembly (`CellAssembly.h`)

A finite arrangement of counted cells, with:

- **defects:** a missing cell (all matrix), a modified cell (parameter
  values), a replaced cell (another cell on the same lattice);
- **gradings:** a parameter that varies with the cell index along one
  translation: linear, power law or a table with one value per cell,
  optionally symmetric about the middle;
- **graded cell lengths:** `lattice.a` graded along the first translation
  (or `lattice.b` along the second) stretches each cell along its own
  translation, so the cells still tile. Grading a length across another
  translation, or changing the length of a single cell, is refused;
- **placed cells:** cells at explicit positions, for structures that are not
  periodic. They lie on top of the periodic arrangement.

A finite assembly has ends: a point outside it belongs to no cell.
`periodicity` states whether the description stands for the finite structure
or for the infinite periodic approximation, in which only the cell matters.
A Bloch analysis treats the cell as infinitely repeated and says so; a
propagation analysis uses the finite structure.

`Assembly::resolve()` works every cell out once (gradings, then defects) and
answers "which cell, which region, which material" for a point. That is what
solvers and displays query.

## Materials (`CellAssembly.h`, `src/core/acoustics/StructureMaterials.h`)

A structure refers to materials of the project's library by id (or name) and
never copies their values. A reference can be given at five levels:

| Level | Reaches |
|---|---|
| `cell` | the background (matrix) of the cells |
| `region` | the region with the given id |
| `inclusion` | the regions of role inclusion or resonator (one by id, or all) |
| `layer` | the regions of role layer (one by id, or all) |
| `interface` | the interface with the given id |

Each assignment applies to every cell or to one cell. Assignments are applied
in order, after gradings and defects, on top of the references the cell
already has: a later assignment wins.

The acoustic domain resolves the references
(`acoustics::resolveStructureMaterials`). For each material it gives the
density, the speed of sound and the attenuation at a stated frequency, and:

- **provenance:** of each value, and the least certain one among them
  (measured, manufacturer, database, literature, fitted, computed,
  homogenized, theoretical, surrogate, illustrative, in that order);
- **uncertainty:** the standard uncertainty of each value where the library
  states one, propagated to the impedance `Z = rho c` and the bulk modulus
  `K = rho c^2` as independent first-order terms;
- **frequency dependence:** a value with a frequency table is read at the
  stated frequency. A time-domain run uses that one value for every frequency
  of its signal, and the result says so. A value used outside its stated
  range or outside its table is flagged;
- **uses:** which material is used at which level, and in how many cells.

Limits, stated in every result:

- acoustic properties are isotropic scalars; an anisotropic material is not
  represented;
- interface materials are listed for traceability; the acoustic solvers apply
  continuity of pressure and normal velocity and model no interface layer;
- a region with treatment `rigid` or `pressure-release` carries no material
  properties.

An unknown reference, a material without acoustic density and sound speed,
and a region with neither a material nor a treatment are refused, with the
place where they are used.

## Acoustic models (`src/core/acoustics`, `src/core/fdtd`)

The acoustic domain is the first to apply its equations to the description.
The models start from the equations of a heterogeneous medium; the
homogeneous wave equation is not applied to a structure.

### In time and space: the full-wave solver (`fdtd/StructureGrid.h`)

The solver steps

    rho dv/dt = -grad p
    dp/dt     = -K div v - gamma p + K q,      K = rho c^2

on a staggered grid with one material per cell. A face uses the mean density
of its two cells, which keeps the pressure and the normal velocity continuous
across an interface. Nothing is added to the equations for a structure:

- `rasterizeStructure` writes an assembly into the grid. A cell takes the
  material at its centre; regions with treatment `rigid` or
  `pressure-release` become the solver's own cell kinds. The report gives the
  cells per material, the number of cells across the smallest feature (with a
  warning below about four) and what the grid does not hold.
- `applyMediumField` sets a box of cells from a property field (density,
  speed of sound, attenuation as functions of position): exactly when the
  field has few distinct values, otherwise in a stated number of levels. A
  level takes the mean density and the mean compressibility of its cells, and
  the largest deviation of a cell from its field value is reported.

Fidelity: transient spatial model. Limits: stepped geometry; at most 255
materials in a grid; solids as fluids (no shear waves); embedded lumped
resonators and interface conditions other than continuity are not written
into the grid by these functions and are listed as not represented;
validated in two dimensions.

### In frequency: layered fluids (`acoustics/LayeredAcoustics.h`)

Each layer obeys the Helmholtz equation with its own wavenumber
`k = w/c - j alpha`; at an interface the pressure and the normal particle
velocity are continuous. The state `(p, v)` is carried through a layer of
thickness `d` by

    | cos(kx d)         j Z sin(kx d) |
    | j sin(kx d) / Z   cos(kx d)     |,     Z = rho w / kx,

with `kx = sqrt(k^2 - ky^2)` at oblique incidence. From the product of the
layers' matrices follow the reflection and transmission between two
half-spaces, the reflected, transmitted and absorbed power fractions, the
Bloch wavenumber of the repeated cell, `cos(q a) = (M11 + M22) / 2`, and its
stop bands.

Fidelity: analytical unit-cell model. Limits: plane waves; ideal fluids with
the stated attenuation; a solid layer is a fluid with its longitudinal speed,
which is exact at normal incidence only.

### Bloch waves of a periodic fluid (`acoustics/BlochAcoustics.h`, `metastructure/Dispersion.h`)

For a cell repeated without end, a wave of the linear equations can be
written as `p(x + a) = p(x) exp(i k.a)` for every lattice translation `a`
(Bloch-Floquet), with the Bloch wavevector `k`. The equation is that of a
heterogeneous fluid,

    div( (1/rho) grad p ) + (w^2 / K) p = 0,

with the density inside the divergence: this is what keeps the pressure and
the normal velocity continuous at an interface. Writing
`p = sum_G p_G exp(i (k+G).x)` over the reciprocal lattice gives, for each
`k`, the Hermitian generalized eigenproblem

    sum_G' s(G - G') (k+G).(k+G') p_G' = w^2 sum_G' e(G - G') p_G',

with `s` and `e` the Fourier coefficients of `1/rho` and `1/K` over the cell,
truncated to `N` harmonics per translation.

What the truncation does, and how the error is measured:

- **Two and three dimensions:** the Galerkin method on plane waves. Every
  frequency is an upper bound that falls toward the exact value as `N`
  grows; for discontinuous properties the error falls as `1/N`. It is small
  for heavy inclusions in a light fluid (rods in air) and largest for light
  inclusions in a heavy fluid (bubbles in water), where a warning is given.
- **One dimension:** the inverse rule (the inverse of the coefficient matrix
  of `rho`), which converges far faster for layers.
- **Convergence:** each band structure carries the largest relative change
  of its frequencies at the path's nodes against a coarser truncation.

Assumptions, stated with every result: the infinite periodic cell; fluids
without loss or flow; properties independent of frequency; solids as fluids.
Refused, not approximated: rigid and pressure-release regions, embedded
lumped resonators, interface conditions other than continuity. Attenuation
is ignored, and the result says so. Fidelity: modal model.

**Paths.** `highSymmetryPath` gives the usual path of each lattice kind:

| Lattice | Path |
|---|---|
| chain | G - X |
| square | G - X - M - G |
| rectangular | G - X - S - Y - G |
| triangular, hexagonal | G - M - K - G, with `K = (2 b1 + b2) / 3` |
| cubic | G - X - M - G - R - X |
| custom | G - A - C - B - G: a path, not known to bound the irreducible zone |

A custom path is a list of labelled nodes in reduced coordinates.

**Gaps.** `findBandGaps` reports the intervals without a mode at any sampled
wavevector of the path: lower and upper edge, where they lie, width, and
width relative to the centre. `findDirectionalGaps` does the same along one
segment, and `partialGaps` lists the directional gaps that are not gaps of
the whole path. A gap seen along one direction only is never reported as
complete. `pathBoundsIrreducibleZone` says whether the path is the usual
boundary of the lattice kind's irreducible zone, and `zoneGrid` gives
wavevectors over the whole zone for a direct check.

A band gap is a property of the infinite periodic cell. In a finite
structure it appears as a band of low transmission whose depth grows with
the number of cells.

### Dispersion curves and modes as an analysis (`coupling/EngineeredStructureAnalyses.h`, `acoustics/BlochModes.h`)

The analysis `acoustic.periodic-bands` computes the band structure of a
functional structure whose settings hold the description:

| Setting | Meaning |
|---|---|
| `cell` or `structure` | a unit cell, or an assembly (its base cell is analysed) |
| `parameters` | `{ "<structure key>": <number or parameter id> }`: design parameters of the functional structure that drive the geometry, e.g. `"region/inclusion/radius": "r"` |
| `harmonics`, `bands`, `pointsPerSegment` | the truncation, the number of bands, the path sampling |
| `path` | a custom reciprocal path (nodes with labels and reduced coordinates); default: the lattice's high-symmetry path |
| `mode` | `{ "point": <node label or point index>, "band": <n>, "gridSize": <n> }`: the mode to inspect |
| `materialFrequencyHz` | where frequency-dependent material values are read |

Models: `acoustic.bloch.plane-wave` (modal) and, for one-dimensional cells of
layers, `acoustic.bloch.layered-transfer-matrix` (analytical: the roots of
`cos(q a) = (M11 + M22) / 2`). The two are compared in the tests.

The result holds one curve per band over the distance along the path, the
gaps of the whole path (`details.gaps`), the directional gaps that are not
gaps of the whole path (`details.directionalGaps`), whether the path bounds
the irreducible zone, the eigenfrequencies at the chosen point (`modes`), the
long-wave speed along the first translation, and the convergence. A Bloch
analysis is of the cell repeated without end: gradings, defects and placed
cells of an assembly are not in it, and a warning says so.

**Mode inspection.** For the chosen point and band the report gives the
complex pressure on a grid of the cell (largest magnitude one), and:

- the share of `|p|^2` and of the potential energy `|p|^2 / K` in the
  background and in each region, next to the share of the cell they cover;
- the participation ratio `(mean |p|^2)^2 / mean |p|^4` (1 for a uniform
  magnitude, small for a concentrated mode) and the point of largest `|p|`;
- the group velocity along the wavevector, by a centred difference of the
  band, and its ratio to the long-wave speed;
- the parity under the mirror that keeps the wavevector, when the cell has
  that mirror. An antisymmetric mode cannot be excited by a plane wave
  travelling along the wavevector (a "deaf" band): it appears in the band
  structure and not in a normal-incidence transmission.

The classification states only what these numbers support: `extended`
(participation above 0.5), `concentrated` or `concentrated in <region>`
(participation below 0.25, or a region holding more than 60 % of `|p|^2` and
more than twice its share of the cell), `flat band` (group velocity below
5 % of the long-wave speed away from the zone centre), `antisymmetric
(deaf)`. Otherwise the mode is `unclassified`. The evidence is listed with
every statement.

### Local resonators (`fdtd/FdtdGrid.h`, `fdtd/StructureGrid.h`)

A resonant inclusion can enter the full-wave solver in two ways.

**As geometry.** A cavity with a neck, an open ring, a side channel are
rigid regions of the unit cell; the solver computes their response like that
of any other body. Nothing is added.

**As a lumped resonator coupled to a cell.** An acoustic mass `M` in series
with a resistance `R` and a compliance `C`, driven by the pressure of the
cell it is attached to:

    M dU/dt + R U + q / C = p_cell,      dq/dt = U,
    dp_cell/dt = ... - K U / V_cell,

with `U` the volume velocity into the resonator. `U` is stepped with the
velocities and `q` with the pressure, the same leapfrog as the field, so the
pair exchanges energy without drift; the resistance is taken with the mean
of the old and the new flow.

| Kind in the cell | Lumped values |
|---|---|
| `helmholtz` | `M = rho l / S` (neck length `l`, end corrections included by the user; neck area `S`), `C = V / (rho c^2)` |
| `mass-spring`, `membrane` | on an area `S`: `M = m / S^2`, `C = S^2 / k`, `R = d / S^2` |
| `side-branch` | refused: a tube is not a lumped element; build it as geometry |

A `lossFactor` adds `R = eta sqrt(M / C)`. In a two-dimensional run the
values are per metre along the invariant direction: the cell's `thickness`
is the spacing of the resonators along it and is required.
`structureResonators` takes the resonators of every cell of an assembly.

The response is the solution of these equations together with the field. No
notch is placed in a response: the resonance sits at `1 / (2 pi sqrt(M C))`
shifted by the coupling, and it moves when the cavity, the neck, the mass or
the stiffness change.

Refused with the reason: a resonator in a cell that is not fluid; a
resonator whose own frequency with the cell's stiffness the time step cannot
follow; the CUDA backend. Fidelity: reduced-order model coupled to a
transient spatial model. Valid while the resonator is small against the
wavelength.

### Waves through a finite structure (`fdtd/StructureExperiment.h`)

`planeWaveResponse` sends a plane-wave pulse onto a finite structure in the
full-wave solver. The set-up is a duct along x with absorbing ends whose
rigid side walls stand at the edges of the structure. A rigid wall is a
mirror: when the cell is mirror-symmetric about those planes the duct is
equivalent to a structure that repeats without end across it, at normal
incidence; otherwise it is that structure in a rigid duct. The result says
which (`mirrorWalls`).

Two runs on the same grid, with and without the structure, give at each
frequency:

| Quantity | From |
|---|---|
| incident | the pulse of the empty duct at the two measuring planes |
| reflected, `R` | (with) - (empty) in front of the structure, squared ratio to the incident |
| transmitted, `T` | (with) behind the structure, squared ratio to the incident |
| remainder | `1 - R - T` |

Each plane's pressure is averaged across the duct, which is the amplitude of
the plane-wave order. The remainder is not called absorption:

- below the cut-off of the duct's first cross mode, `c / (2 H)`, it is what
  the structure's materials and resonators absorbed, plus the energy still
  in the structure when the run ended (`residualEnergyFraction`, with a
  warning above 0.1 %);
- above the cut-off the structure can scatter into other orders, which the
  averages do not contain.

A stop band of a lossless periodic structure shows as `T` near zero with `R`
near one: reflection, not loss. Its depth grows with the number of cells.

A spectrum is only as fine as its record. The band edges of a long periodic
stack and lightly damped resonators ring long after the pulse; the
experiment bounds what its record misses from the decay of the record's last
two quarters (`recordLengthChange`, the geometric tail of a ring-down, in
power fractions), doubles an automatic duration (twice at most, said in
`durationBasis`) while the bound exceeds 0.01, and warns when a duration
that was set falls short. The time step is a fraction of the stability limit
(`timeStepFraction`, 0.9 by default) and the absorbing ends have a thickness
(`absorbingCells`, 20): with the cell size, they are what a convergence
study refines. The analysis `acoustic.structure-transmission` runs such a
study when its settings hold `"convergence": {"refine": "cellSize" |
"timeStep", "levels", "tolerance"}` and reports the change of every `R` and
`T` between the two finest levels, the observed order (two, for the cell and
for the time step) and whether the spectra converged, with a warning when
they did not (`docs/physics/ENGINEERED_WAVE_STRUCTURE_VALIDATION.md`).

Limits: two dimensions; lattices whose translations lie along x and y; the
cells per wavelength asked for are never lowered (the run is refused
instead); the fastest material sets the time step, so a stiff solid makes a
run long (a nearly rigid inclusion can be given the treatment `rigid`).
Fidelity: transient spatial model.

### Focusing (`acoustics/GradedIndexDesign.h`, `fdtd/FocusExperiment.h`, `acoustics/FocusMetrics.h`)

**Design relations** give a starting geometry. They do not say what the wave
does.

- *Index of rods.* Long waves across rigid rods of fill fraction `f` on a
  square lattice: `K_eff = K0 / (1 - f)` and, from Rayleigh's solution for a
  square array, `rho0 / rho_eff = 1 - 2 f / (1 + f - 0.305827 f^4 - 0.013362 f^8)`,
  so `n(f) = sqrt((1 - f) rho_eff / rho0)`. For small `f` this is the mixing
  rule `sqrt(1 + f)`; at `f = 0.64` the mixing rule is 6 % low. Checked
  against the Bloch analysis of dense rods.
- *Graded index.* `n(y) = n0 sech(alpha y)`; paraxial rays through a slab of
  thickness `d` meet the axis at the back focal distance
  `1 / (n0 alpha tan(alpha d))`.
- *Phase gradient (flat lens).* `n(y) = n0 - (sqrt(F^2 + y^2) - F) / t` for a
  focus at `F` behind a slab of thickness `t`. Refused, with the numbers,
  when the rods cannot provide the index range.

Both are ray arguments, valid while the wavelength is long against the
lattice constant (the design states `c0 / (4 a)`).

**The focusing experiment** (`focusingResponse`) computes the field. The
engineer states the source (a line of equal sources for a plane wave, or a
point source) and where it is, the operating frequency, the target region
and a reference region. The structure is written into the full-wave grid,
open on all sides; the field is stepped until it is steady, and its complex
amplitude at the operating frequency is taken from the last periods. The
same run without the structure is the reference structure of the comparison.

The result holds the steady fields and energy-density maps of both runs,
their focusing measures, the gain (target mean with the structure over
target mean without it), and the steadiness of the grid's energy over the
last tenth of the run, with a warning above 5 %.

What the tests show for a lens of 8 x 21 rods three wavelengths wide: the
focus is on the axis, behind the lens, short of the ray focus, and about a
wavelength across. The ray estimate is a starting point for the target; the
computed field decides.

Geometric focusing by lens- and reflector-shaped bodies is the subject of
the wave-manipulator models. Resonant focusing is not offered.

### Where waves go (`acoustics/WaveDirections.h`, `fdtd/FocusExperiment.h`)

Directions are measured on the computed field.

- *Oblique incidence.* The focusing experiment's line of sources sends a
  plane wave at `incidenceAngle`: each source is delayed by
  `(y - y0) sin(angle) / c`.
- *Angular spectrum* of a field along a line (normal `n`, tangent `t`):
  `A(k_t) = sum w(s) p(s) exp(+j k_t s) ds` with a Hann window of unit
  mean square. A component with `|k_t| < k` travels at
  `theta = asin(k_t / k)` from the normal; one with `|k_t| > k` is
  evanescent. For waves crossing the line one way the power through it per
  radian is `|A(k sin theta)|^2 k^2 cos^2(theta) / (4 pi w rho)`, so a plane
  wave of amplitude `P` at `theta0` gives `|P|^2 L cos(theta0) / (2 rho c)`.
  The dominant direction is the peak of `|A(k_t)|^2`; the mean and spread
  are power-weighted; a line of length `L` resolves about `lambda / L`.
- *Incident, reflected, transmitted* (`redirection`): the reference run on
  a line in front of the structure; the run with the structure minus the
  reference run on the same line (travelling back); the run with the
  structure on a line behind it. The shares are powers through the lines'
  spans, not reflectance and transmittance.
- *Energy flow* (`energyFlow`): the mean time-averaged intensity over a
  region, its direction, and its coherence `|mean I| / mean |I|`.
- *Wavefront and energy.* In a fluid `I = -|p|^2 grad(phase) / (2 w rho)`:
  energy flows along the wavefront normal at every point. Inside an
  anisotropic periodic structure the two part: `blochDirection` gives, for
  a wavefront direction and a frequency, the Bloch wavevector, the phase
  speed and the group velocity `2 pi grad_k f` with its direction, and the
  energy velocity of the mode's field (mean intensity over mean energy
  density) as a second formulation of the same velocity.

What the tests show: a rigid wall reflects an oblique wave at the mirror
angle and a slab of a faster fluid bends it by Snell's law inside and
passes it on in its first direction (both within 0.12 degrees); in a
rectangular lattice of rods the energy leaves the wavefront normal by 10 to
13 degrees toward the rows, as the long-wave ellipse of the crystal says.

### Guided waves (`acoustics/Waveguides.h`)

A row of a crystal with its inclusions removed guides waves at frequencies
inside the crystal's complete gap. `guidedModes` builds the supercell
(`rows` cells across, the channel's rows emptied; `lineDefectSupercell`),
narrows the host's complete gap to where the crystal's own supercell has no
state at the same truncation, and reports every supercell band inside it:
its dispersion `f(k_x)` and group velocity, its share of `|p|^2` in the
channel next to the channel's share of the area, the decay of `|p|^2` half
way to the next guide, its parity about the channel, and the splitting
across the supercell's `k_y` - the coupling of adjacent guides, which the
tests show falling by a factor of about 4.5 for every two rows of cladding.
Leakage through a finite cladding and propagation loss are not modelled.

### Energy of a full-wave run (`fdtd/FdtdGrid.h`, `fdtd/StructureExperiment.h`)

The solver audits the energy of a box of cells step by step. The audit is
the discrete form of

    d/dt (energy in the box) = work of the sources inside
                               - flux out through the box's faces
                               - power absorbed by the fluids inside
                               - power taken by lumped resonators inside,

derived from the scheme: with `P = (p(t) + p(t + dt)) / 2` the pressure of
the cell inside a face and `v` the face's normal velocity at `t + dt/2`, the
energy leaving through the face in one step is exactly `dt * area * v * P`,
when the energy of the box is the potential energy of its cells plus the
kinetic energy of the faces between two of its cells. Absorption and source
work have equally exact per-cell forms. The balance therefore closes to
rounding (relative residuals near 1e-15 in the tests), and a residual above
that points at an error, not at the grid.

For a finite structure the plane-wave experiment audits the box between its
two measuring planes, in the run with the structure and in the run of the
empty duct:

| Term | From |
|---|---|
| incident | what entered the empty duct's box through its front face |
| reflected | incident minus the net inflow through the front face with the structure |
| transmitted | what left through the rear face, in every scattering order |
| absorbed | the attenuation of the fluids in the box |
| into resonators | what the lumped resonators took: stored plus dissipated |
| stored | the field energy in the box when the run ended |
| residual | what the audit leaves unexplained |

`incident = reflected + transmitted + absorbed + into resonators + stored`
up to the residual. The split of the front face's flux into incident and
reflected energy takes the incident energy from the empty duct: that is the
one assumption of the table, and it is stated with the result.

Apparent attenuation is not booked as absorption by default. A stop band of
a lossless structure shows as reflected energy; an attenuating layer as
absorbed energy; the loss of a resonator's resistance in the resonator.

The audit is also given as a ledger of the accounting framework and through
the analysis `acoustic.structure-transmission`.

### Measures of focusing (`acoustics/FocusMetrics.h`)

Every measure is defined on a map of the time-averaged acoustic energy
density and on regions that are part of the result.

| Measure | Definition |
|---|---|
| energy density `w` | `|p|^2 / (4 K) + rho |v|^2 / 4`, with `v = -grad p / (j w rho)` (J/m^3) |
| peak | the largest `w` over the search region |
| focal position | the peak's position, refined by a parabola through the peak cell and its neighbours along x and y |
| target integral | the sum of `w` over the cells whose centres lie in the target, times the cell area (J/m in two dimensions) |
| target mean | the target integral over the area of those cells |
| reference mean | the same mean over the reference region |
| concentration ratio | target mean / reference mean |
| peak ratio | peak / reference mean |
| spot width (x, y) | full width at half maximum of `w` along the lines through the peak cell; flagged when `w` does not fall below half inside the map |
| focal offset | focal position minus the target's centre |
| gain | target mean with the structure / target mean of the run without it |
| operating range | the frequencies around the best one at which the gain stays at or above half its largest value |

A measure is refused when its region holds no cell of the field, or when the
reference region holds no energy (a ratio would not be defined).

The analysis `acoustic.structure-focusing` computes the measures for a
functional structure. Its settings hold the structure, the frequency, the
computed region, the source and the two regions; its result holds the
measures, their definitions, the regions, the energy-density map, and the
localization measures of that map.

### Localization (`acoustics/Localization.h`, `fdtd/CavityExperiment.h`)

| Measure | Definition |
|---|---|
| participation ratio | `PR = (sum w)^2 / (N sum w^2)` over the map's `N` cells: 1 when uniform; a Gaussian spot of width `sigma` gives `4 pi sigma^2 / S` |
| localization region | the cells connected to the peak cell (sharing a side) where `w >= fraction * peak` (one half by default) |
| equivalent radius | `sqrt(region area / pi)` |
| region share | the sum of `w` in the region over its sum over the map |

**Defect states** (`defectStates`): an `n x n` supercell of the crystal
with its centre cell emptied (`pointDefectSupercell`), in the plane-wave
Bloch model with `n` times the harmonics along each translation. Its states
inside the host's complete gap - narrowed to where the crystal's own
supercell has no state at the same truncation - are defect states; each is
given with its frequency, the share of `|p|^2` in the defect's cell, the
mean `|p|^2` in the supercell's outer ring of cells over that in the
defect's cell, the measures above, and its spread over the supercell's G, X
and M, which is the coupling of neighbouring defects.

**Ring-down** (`cavityRingdown`): a Gaussian pulse covering the band of
interest is sent from a point inside a finite structure in an open region;
after the pulse has passed, the matrix pencil identifies what rings at the
probe - frequency, decay rate, quality factor and their spread. For a
defect in a finite crystal the decay is the energy leaking through the
crystal's outer cells, so the quality factor grows with every row of
cladding.

### Effective properties (`coupling/EngineeredStructureAnalyses.h`)

A periodic structure can be described as an effective fluid only where the
wave cannot resolve its cells. The analysis `acoustic.effective-properties`
offers two methods and says for each where it holds.

**Long-wave homogenization** (`acoustic.effective.long-wave`). The parts of a
cell share the pressure of a long wave, so the compressibility of the cell is
the mean of theirs: `1 / K_eff = mean(1 / K)`. The density follows from the
speed of the lowest Bloch band along each translation,
`rho_eff = K_eff / c^2`: it depends on the direction in general (a tensor). A
square lattice of circular rods is isotropic for long waves; a rectangular
one is not, and both components are reported. Validity: wavelengths up to a
stated scale ratio `a / lambda_eff` (0.1 by default), with the relative
change of the phase speed at the top of that range as the measure of the
error. A long-wave limit has positive properties by construction.

**Retrieval** (`acoustic.effective.retrieval`). The complex reflection and
transmission of a slab of `N` cells, referenced to its faces, give its index
and impedance relative to the surrounding fluid, and from them
`rho_eff / rho0 = n z` and `K_eff / K0 = z / n`, as functions of frequency.
The retrieval is the one already used for electromagnetic slabs (the scalar
wave problem is the same, with `p` for `E` and `v` for `H`), with its branch
tracking by phase continuity and its flags: not passive, ill-conditioned,
not local. The slab's response comes from transfer matrices of a chain of
layers, with lumped resonators as shunts on a duct of stated cross-section.
The difference between the retrievals from `N` and `2N` cells is the stated
uncertainty: a material would not depend on the slab's thickness.

**Negative values.** The retrieval lists the intervals in which the real
part of the retrieved density or bulk modulus is negative. They are negative
*retrieved effective* parameters of the slab. They are not negative local
constitutive properties of any constituent, and they are never inferred from
the slope of a dispersion curve. For the resonator-loaded duct the retrieved
bulk modulus is negative between the resonance and `f0 sqrt(1 + V / (S a))`,
as the closed form says.

**What every result states:** the method, the frequency interval, the
validity assumptions, the geometry it applies to (the cell, repeated), the
uncertainty and the limitations. An effective material
(`details.effectiveMaterial`) is offered only inside the validity range, and
none when no range is found; negative values are reported and not stored.

### Design and inverse design

An engineered structure is optimized with the optimization framework
(`docs/requirements/optimization.md`) through the adapter of functional
structures. Nothing is added to the framework.

- **Design variables:** the free parameters of the functional structure.
  They drive the description through the analysis setting `parameters`
  (`{"lattice.a": "a", "region/inclusion/radius": "r"}`), so any parameter
  key of a cell or an assembly can be a variable: cell dimensions, lattice
  spacing, inclusion geometry, resonator values, grading values, counts,
  orientation. A derived parameter is an expression of others
  (`r = ratio * a`).
- **Constraints:** expressions of the parameters (a wall of at least 3 mm:
  `a - 2 * r >= 0.003`) and limits on metrics. Candidates that violate a
  constraint are kept and marked.
- **Objectives:** metrics of the analyses, each defined in the catalogue:
  `gap.relativeWidth`, `gap.centre`, `transmission.mean`,
  `transmission.meanLoss`, `focus.gain`, `focus.concentrationRatio`,
  `effective.index`, `cell.fillFraction` (material usage), and the others.
- **Inverse design:** the desired behaviour as a target objective, for
  example a gap centred at 9 kHz. The test checks the result against the
  scaling law (all frequencies scale with `1 / a` at a fixed radius ratio).
- **Several objectives** give a set of non-dominated designs (gap width
  against material usage); no single best is named.

A design that cannot exist (rods wider than their cell) is reported as an
invalid design, not evaluated to a number.

### Sensitivity and uncertainty (`coupling::engineeredToleranceStudy`)

A result at nominal values is one number. A tolerance study shows the range
that the stated tolerances allow.

| Target | Meaning |
|---|---|
| `parameter:<id>` | a free parameter of the functional structure |
| `structure:<key>` | a parameter of the description (a cell or assembly key) |
| `material:<reference>/<property>` | density, soundSpeed or attenuation of a material, as an override |
| `setting:<name>` | a numeric analysis setting, for example `frequencyHz` |

Each tolerance has a half-width (absolute or relative), a distribution
(a uniform band, or normal with the half-width as standard deviation,
clipped at three), and a source. A tolerance without a source is refused: a
number without an origin is not a tolerance.

The study reports:

- the nominal result;
- for each tolerance alone, every metric at the two ends of its band, the
  change and the relative change (the local sensitivity);
- over Latin-hypercube samples of all tolerances together, each metric's
  smallest, largest and mean value and its standard deviation;
- the number of samples that gave no valid design, with the first reason.
  The ranges are then those of the valid samples only, and the notes say so.

Tolerances are treated as independent. The same seed gives the same study.

A material value changed through `materialOverrides` (by a study or by
hand) is marked in the result as an override, not library data.

Robust optimization (mean, mean plus k sigma, worst case over common
samples) is that of the optimization framework and reaches these structures
through the same adapter.

### Display (`fdtd/StructureDisplay.h`)

No second visualization system is built. The results are turned into what
the application already shows, always from solver values.

| What | How it is shown today |
|---|---|
| steady pressure field of a focusing experiment, with and without the structure | `fieldResultOf` gives an acoustic field result (complex pressure at the solver's cell centres); the existing field display shows magnitude, phase, instantaneous pressure and decibels, and the existing field comparison compares the two |
| band structure, transmission and reflection spectra, effective-property spectra, energy density along and across the focus, gain against frequency | curves of the analyses, plotted by the Functional Structures panel |
| band gaps, path nodes, inspected mode (field on the cell, shares, parity) | data of the analysis result |
| engineered against reference, two frequencies, two revisions | `compareMaps`: difference and ratio maps on the same grid, with the largest increase and decrease, means and totals |
| incident, reflected, transmitted, absorbed, stored energy | a ledger of the accounting framework, for the existing energy-flow view |
| unit-cell boundaries, regions, inclusions, voids, defects, graded cells, resonators | `structureOutline`: shapes in world coordinates with role, material, treatment and the cell they belong to |

### In the visualization engine (`coupling/EngineeredStructureVisualization.h`)

The same results are datasets of the engine (`visualization/FieldDataset.h`),
each with its quantity, unit, time character, provenance and assumptions:

| Dataset | What it holds |
|---|---|
| `focusPressureDataset` | the steady complex pressure (harmonic, `e^{+j w t}`, peak), wrapped without a copy; with or without the structure |
| `focusEnergyDataset` | the time-averaged energy density |
| `focusIntensityDataset` | the time-averaged intensity as a vector field: the engine's glyphs draw it |
| `focusMaterialDataset` | the material of each cell, by name |
| `focusPropagationDataset` | `Re(P e^{j w t})` at instants of one period: the animated propagation; its zero contours are the wavefronts |
| `focusGainDataset` | the energy density over the reference run's, masked where the reference holds no energy |
| `focusDisplacementTracers` | fluid particles displaced by `grad p / (w^2 rho)`, magnified (by a stated factor) |
| `blochModeDataset` | a Bloch mode's pressure on its cell |

The tracers are flagged as visualization tracers, not simulated particles,
and `tracerLegend` gives the words a display shows with them: they show how
the fluid oscillates; they do not carry or represent the acoustic energy.

Not available, and stated instead of imitated: a band-diagram view with
shaded gaps and clickable modes; interactive placement of the target region
in the viewport; linked side-by-side comparison views; a panel that opens a
focusing experiment's datasets in the viewport by itself.

### The design workspace

The workspace is the existing application; nothing is duplicated.

| Need | Provided by |
|---|---|
| geometry, unit cell, materials, periodicity | the structure's description in the analysis settings of a functional structure, with references to the project's material library |
| source, boundaries, solver configuration | the settings of the transmission and focusing analyses |
| dispersion, propagation, effective properties | the four analyses, run from the Functional Structures panel |
| optimization | the Optimization Studio through the functional-structure adapter |
| visualization, results | the panel's metrics, curves and modes; the existing field display through `fieldResultOf` |
| project and revisions | the project file and its revision model, unchanged |
| automation | the workflow actions `functional.define` and `functional.analyze`, the services, Python, MCP |

The guided workflow `acoustic.metamaterial-design` runs a whole design on
computed numbers and fails, with the reason, at the step where a structure
does not do what it is designed for. The help page
`help/src/optimization/engineered-wave-structures.md` maps the twelve steps
of the guided workflow to where each is done.

Not available: a graphical unit-cell editor, periodic-assembly controls and
a dedicated dock. The description is edited as text.

### Elastic waves

Not implemented for engineered structures. The mechanical domain has
structural elements (beams, plates, membranes, solids) and the Bloch bands of
a one-dimensional periodic rod. There is no elastodynamic field solver for
two- or three-dimensional phononic structures, and no result of this work
claims one. The description (`src/core/metastructure`) and the dispersion
data are domain independent, so an elastic solver can use them unchanged.

### Fidelity classes (`metastructure/Fidelity.h`)

| Class | Used by |
|---|---|
| analytical unit-cell model | layered transfer matrices; the resonator-loaded duct; the mass-in-mass lattice |
| reduced-order model | lumped resonators; the split-ring circuit |
| modal model | Bloch eigenproblems; structural modes |
| frequency-domain spatial model | the steady field of a full-wave run at one frequency |
| transient spatial model | the full-wave solver |
| fully coupled multiphysics model | the Coupled Energy-Matter Engine |

## Where a structure lives in a project

A structure is a functional structure of the project (ADR-000221): its
description is stored with the analysis that computes its behaviour, so the
project file, revisions, undo, studies, services, Python and MCP apply
unchanged. There is no separate file format.
