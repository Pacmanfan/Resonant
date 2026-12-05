# Metamaterials and Engineered Effective Properties

**Owner of:** `RES-META-001..035`
**Source:** REQ-CHAT-20261126-019 (Prompt 21, "Metamaterials and Engineered Effective Properties"); REQ-CHAT-20261128-074 (Prompt 31, "Energy-focusing metamaterials and geometric wave-field engineering": RES-META-013 and later); REQ-CHAT-20261128-091 (Prompt 31, Part X: Demonstration J's nine scenes, RES-META-034); REQ-CHAT-20261128-090 (Prompt 31, 9.2: the starter-structure library, RES-META-012; defect states and guided bands as a setting of the band-structure analysis, RES-META-024, -026); REQ-CHAT-20261204-006 (the layered band search: bands that meet where a gap closes, RES-META-018, -021)
**Refines:** `shape_function_energy.md` RES-SFE-005 (effective properties derived and labelled); `functional_structures.md` RES-FUNC-010 (periodic cells); `resonance.md` RES-RSN-004 (lumped networks)
**Decisions:** ADR-000223 (builds on ADR-000221, ADR-000222, ADR-000220); ADR-000241 (engineered wave structures)
**Documents:** `docs/materials/METAMATERIAL_ARCHITECTURE.md`, `docs/materials/EFFECTIVE_PROPERTIES.md`, `docs/physics/HOMOGENIZATION_AND_VALIDITY.md`, `docs/physics/METAMATERIAL_VALIDATION.md`, `docs/physics/ENGINEERED_WAVE_STRUCTURE_VALIDATION.md` (validation and acceptance of Prompt 31), `docs/materials/METAMATERIALS_AND_ENGINEERED_STRUCTURES.md` (updated)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

### RES-META-001 — Metamaterials are structured assemblies, not materials with exotic values

A metamaterial is a functional structure whose analysis computes effective
behavior from constituent materials, unit-cell geometry and organization. No
effective value (negative or otherwise) is entered by hand; every one is a
model result with its method, validity and derivation.
*Verification:* `MetamaterialExamples.*`, `MetamaterialServices.*`.

### RES-META-002 — Distinct, traceable representations

Constituent materials, microstructure (unit-cell geometry), the periodic
structure, the effective material and an equivalent (reduced) model are
reported separately; an effective material names the structure and the
geometry and material keys it was derived from.
*Verification:* `MetamaterialServices.EffectiveMaterialsKeepTheirDerivation`.

### RES-META-003 — Bloch–Floquet analysis

Dispersion and band structures with the Brillouin-zone wavenumber, gaps and
their attenuation, for lumped lattices (numerical Bloch eigenproblems of a
unit cell with phase-shifted couplings, checked against closed forms),
acoustic ducts (cell transfer matrices) and layered electromagnetic cells at
oblique incidence (TE and TM).
*Verification:* `Bloch.*`, `LocallyResonantLattice.*`, `ResonatorDuct.*`, `ObliqueLayers.*`.

### RES-META-004 — Effective electromagnetic parameters by retrieval

ε and μ of a finite slab retrieved from its reflection and transmission (the
impedance and index method) with branch tracking by phase continuity,
passivity checks and flags where retrieval is unstable or the slab is not
local (a/λ, Fabry–Pérot zeros of the denominator).
*Verification:* `Retrieval.*`.

### RES-META-005 — Anisotropic layered homogenization

A layered medium's quasi-static uniaxial permittivity (ε_∥ arithmetic, ε_⊥
harmonic) and the explicit multilayer at oblique incidence (TE and TM) are
compared; the difference is quantified and grows with a/λ; TE does not see
ε_⊥, TM does.
*Verification:* `ObliqueLayers.*`, `MetamaterialExamples.LayeredAnisotropy*`.

### RES-META-006 — Resonant mechanical lattice

A mass-in-mass lattice: the closed-form dispersion, the locally resonant gap,
the effective dynamic mass m_eff(ω) = m₁ + m₂ω₂²/(ω₂² − ω²) (negative in the
gap, derived), and a finite chain's transmission decaying at the predicted
attenuation.
*Verification:* `LocallyResonantLattice.*`, `MetamaterialExamples.MassInMass*`.

### RES-META-007 — Resonant acoustic duct

A duct loaded periodically by Helmholtz side branches: Bloch dispersion from
the cell transfer matrix, the hybridization gap at the resonators and the
Bragg gap, the effective bulk modulus (negative above the resonance), and a
finite array's transmission against the attenuation.
*Verification:* `ResonatorDuct.*`, `MetamaterialExamples.ResonatorDuct*`.

### RES-META-008 — Split-ring resonators (circuit model)

A split-ring array as a quasi-static circuit (inductance of the ring, gap
and surface capacitance, ohmic loss): resonance, Lorentzian effective
permeability with its filling factor and the band where Re μ < 0, causality
(Kramers–Kronig) and passivity checks; labelled as an approximation that is
not compared with a full-wave calculation.
*Verification:* `SplitRing.*`.

### RES-META-009 — Thermal effective conductivity

A layered medium's effective conductivity tensor (series and parallel),
checked against the finite-volume conduction solver on the explicit layers.
*Verification:* `LayeredConductivity.*`.

### RES-META-010 — Validity of homogenization

Every effective result states its method, its validity (scale separation
a/λ or a/L, frequency range), whether it is frequency-dependent, and the
difference between the effective and the explicit model where both are
computed; effective values are reported only inside their validity.
*Verification:* `MetamaterialExamples.*`, `Retrieval.*`.

### RES-META-011 — Effective materials in the library and the coupled engine

An analysis's effective material can be saved into the project's library
(one undoable step) with provenance `homogenized`, frequency tables for
dispersive values, and its derivation in the source; the Coupled
Energy–Matter Engine uses it like any material, and a homogenized region
reproduces the explicit layered system within the stated tolerance.
*Verification:* `MetamaterialServices.*`.

### RES-META-012 — Examples, services and clients

Example projects for the mass-in-mass lattice, the resonator duct, the
layered anisotropic medium, the split-ring array and the layered thermal
medium; the analyses through `FunctionalStructureService`; effective
materials saved through the services, Python and MCP; the panel offers it.

The starter structures of engineered acoustic waves (Prompt 31, 9.2) are a
library of eight: a simple periodic medium (a sonic crystal), a layered
structure (a Bragg mirror and its periodic medium), a Helmholtz-resonator
array, a membrane-resonator array, a graded structure (a chirped stack and
its uniform reference), a periodic structure with a point defect, a focusing
structure (EFM-1, RES-META-032) and a waveguide (a line defect).
`examples/wave_structures/catalog.json` states for each its project and
structure, physical principle, model fidelity (one of the six classes),
applicable frequency range with its basis, assumptions, expected behaviour,
validation reference, the tests that verify it, and its classification. A
structure is called a metamaterial only where it shows a defensible
engineered-wave phenomenon: a stop band at a resonance of a sub-wavelength
cell far below the Bragg frequency, or an effective index set by
sub-wavelength cells. The others are named phononic crystals, Bragg mirrors,
defects and waveguides. Every structure's analysis runs, and its expected
behaviour is checked against closed forms where they exist.
*Verification:* `MetamaterialExamples.*`, `MetamaterialServices.*`, `python/tests/test_metamaterial_api.py`, `FunctionalPanel.*`; `WaveStructureLibrary.*` (`tests/core/test_wave_structure_library.cpp`).

## Engineered wave structures (Prompt 31)

The requirements below extend this document for structures designed to control
a wave: unit cells, finite periodic and graded assemblies, their dispersion,
the propagation of waves through them and the energy they concentrate. The
audit that precedes them is `docs/architecture/ENGINEERED_WAVE_STRUCTURE_AUDIT.md`.

### RES-META-013 — Audit and reuse before engineered wave structures

The work on engineered wave structures starts from a recorded audit of the
wave solvers, the acoustic and elastic models, the geometry and material
representations, periodic support, boundary conditions, frequency-domain,
transient and eigenvalue capabilities, the optimization framework and the
field display, each with what is reused and what is missing. No second
geometry engine, material database, optimization engine or visualization
framework is introduced; a missing prerequisite is added as the smallest
reusable foundation, in the module that owns it, and the dependency is
recorded.
*Verification:* `docs/architecture/ENGINEERED_WAVE_STRUCTURE_AUDIT.md`; `tools/check_layering.py`; `scripts/doc_integrity.py`.

### RES-META-014 — One periodic-structure description, physics by domain, stated fidelity

There is one description of unit cells, lattices and finite assemblies and one
description of reciprocal paths, band structures and gaps, shared by every
wave domain; it contains no physics. Each domain supplies its own equations
and constitutive relations for it (acoustics first; an elastic or
electromagnetic domain later implements the same interfaces and is not forced
into the acoustic solver). Every result names its fidelity as one of:
analytical unit-cell model, reduced-order model, modal model,
frequency-domain spatial model, transient spatial model, fully coupled
multiphysics model, with its assumptions and limits. Each capability of the
milestone is reported as fully implemented, implemented with limitations,
partially implemented, prepared for future work or not implemented; a
capability whose interface exists without its physics is never reported as
implemented.
*Verification:* `tools/check_layering.py` (the shared description includes no physics domain); `IMPLEMENTATION_STATUS.md` ("Engineered wave structures"); `docs/architecture/ENGINEERED_WAVE_STRUCTURE_AUDIT.md` (ownership table).

### RES-META-015 — First-class unit cells

A unit cell is described by its lattice (chain, square, rectangular,
triangular, hexagonal, cubic or custom translation vectors: a cell is not
assumed rectangular), a background material and shaped regions (circles and
spheres, rectangles, ellipses, polygons, layers, open or closed rings) with a
role (inclusion, void, channel, cavity, layer, wall, resonator), a material
reference and a treatment; lumped resonators embedded at points with the
physical parameters of their kind; interfaces between regions with a
condition; an orientation of its content; and manufacturing limits. The
lattice gives its reciprocal vectors and the rotations that map it onto
itself. Periodic boundary relationships follow from the translations: a
point is reduced into the cell, and a region that crosses the cell's edge is
seen through its periodic images. The cell reports its fill and void
fractions, exposes its geometry as design parameters by key with SI units,
states only the symmetry its description has, and its validation finds what
cannot be built: a region wider than its cell, a wall or a feature below the
manufacturing limits, unknown resonator kinds and missing parameters,
interfaces naming unknown regions. It holds material references, never
property values, and no physics.
*Verification:* `WaveLattice.*`, `UnitCell.*` (`tests/core/test_metastructure_model.cpp`).

### RES-META-016 — Finite assemblies, defects and grading

Unit cells are assembled into finite structures of counted cells in one, two
or three directions, with defects (missing, modified and replaced cells),
parameters graded along a direction (linear, power law, per-cell table;
optionally symmetric about the middle), cell lengths graded along their own
translation (the cells still tile; a length graded across another translation
and a single cell of another length are refused), and explicitly placed cells
for structures that are not periodic. A finite assembly has ends: a point
outside it belongs to no cell. The description says whether it stands for the
finite structure or for the infinite periodic approximation, and the two are
never confused. Every resolved cell is validated, and a finding names the
cell. Counts and grading values are design parameters like the cell's own.
Cells and assemblies round-trip through JSON without loss.
*Verification:* `CellAssembly.*` (`tests/core/test_metastructure_model.cpp`).

### RES-META-017 — Material assignment by level, with provenance and uncertainty

Materials are assigned to an engineered wave structure at cell level (the
background of a cell), region level, inclusion level, layer level and
interface level, for every cell or for one cell; assignments are applied in
order on top of the cell's own references, so a later one wins. A structure
holds references to the project's material library and never copies values.
A wave domain resolves them into its own properties: the acoustic view gives
density, speed of sound and attenuation at a stated frequency with, for each
value, its provenance and its standard uncertainty where the library states
one, the least certain provenance among the values used, and uncertainties
propagated to the impedance and the bulk modulus. Frequency-dependent values
are read at the stated frequency, and the result says that a time-domain run
uses that one value across its bandwidth and when a value is used outside
its stated range or its table. What the acoustic solvers cannot represent is
said in the result, never approximated silently: anisotropic properties (the
acoustic properties are isotropic scalars) and interface layers (interface
materials are listed for traceability; the solvers apply continuity). An
unknown reference, a material without acoustic properties and a region
without material or treatment are refused, naming where they are used.
*Verification:* `StructureMaterials.*` (`tests/core/test_metastructure_materials.cpp`).

### RES-META-018 — Acoustic models of engineered structures, with stated fidelity

The acoustic models of an engineered structure start from the equations of
the medium they are applied to, not from the homogeneous wave equation:

* **Heterogeneous fluids.** Density, bulk modulus (or speed of sound),
  impedance and attenuation vary in space. In the time domain the full-wave
  solver steps `rho dv/dt = -grad p`, `dp/dt = -K div v - gamma p` with one
  material per cell, the mean density on a face keeping pressure and normal
  velocity continuous at interfaces; a structure (an assembly of unit cells)
  is written into its grid, and a continuous property field is represented
  exactly or in a stated number of levels with the largest deviation
  reported.
* **Layered fluids in the frequency domain.** Each layer obeys the Helmholtz
  equation with its own wavenumber; pressure and normal particle velocity are
  continuous at interfaces. Reflection, transmission and absorbed power of a
  stack between two half-spaces at normal and oblique incidence (including
  beyond the critical angle), and the Bloch wavenumber and stop bands of a
  repeated cell. The band search of the repeated cell finds every root of
  `cos(q a) = rhs(f)`, including the double root where a gap closes and two
  bands meet (rhs touches +-1 and turns back: the zone centre of an exact
  quarter-wave stack) and a gap narrower than its frequency scan: it cuts the
  relation at the extrema of rhs, refined to rounding, into pieces on which
  rhs is monotone, and an extremum within the rounding of +-1 is a gap that
  closes, not a stop band (REQ-CHAT-20261204-006).
* **Sources and boundaries** are those of the full-wave solver: volume
  velocity sources, rigid, pressure-release, impedance and absorbing faces.
* **Limits, stated with every result:** a structure is stepped at the cell
  size, and the number of cells across its smallest feature is reported; a
  solid is a fluid with its density and longitudinal speed (no shear waves:
  there is no elastic metamaterial field solver, and none is claimed);
  embedded lumped resonators and interface conditions other than continuity
  are listed as not represented where a model does not hold them.
* **Fidelity.** Every result names one of the six classes of RES-META-014
  with the assumptions of that class.

The two formulations are checked against each other on the same structure:
the transmission of a periodic stack from the full-wave solver against the
transfer matrices, in pass bands and inside the stop band.
*Verification:* `LayeredAcoustics.*`, `StructureGrid.*`, `Fidelity.*` (`tests/core/test_structure_acoustics.cpp`); `ReferenceResults.*`.

### RES-META-019 — Bloch–Floquet analysis of periodic fluids

For a unit cell repeated without end, the Bloch waves
`p(x + a) = p(x) exp(i k.a)` of the heterogeneous acoustic equation
`div((1/rho) grad p) + (w^2/K) p = 0` are computed for any lattice in one,
two or three dimensions by a plane-wave expansion over the reciprocal
lattice, a Hermitian generalized eigenproblem at each wavevector. The
formulation and its assumptions are stated with every result: the infinite
periodic cell (a finite structure approaches it away from its ends), fluids
without loss or flow, properties independent of frequency, solids as fluids.
The discretization is stated and its error measured: in two and three
dimensions the Galerkin form, whose frequencies are upper bounds that fall as
the basis grows; in one dimension the inverse rule for the density; the
largest relative change of the reported frequencies against a coarser
truncation is part of the result, with a warning when it is large (light
inclusions in a heavy fluid converge slowly). Rigid and pressure-release
regions, embedded lumped resonators and interface conditions other than
continuity are refused, not approximated; attenuation is ignored and the
result says so. Reciprocal paths and band structures are data shared by every
wave domain (`src/core/metastructure/Dispersion.h`), with the usual
high-symmetry path of each lattice kind and custom paths.
Validated against: a homogeneous cell (the empty lattice, exact); the layered
dispersion relation (closed form); the quasi-static mixing rule for long
waves; reference frequencies computed by another program with analytical
Fourier coefficients; mass-spring chains' closed forms through the shared
band-structure data.
*Verification:* `Dispersion.*`, `AcousticBloch.*` (`tests/core/test_acoustic_bloch.cpp`).

### RES-META-020 — Band gaps, complete and directional

Gaps are found from a band structure as frequency intervals without a
propagating mode at any sampled wavevector, each with its lower and upper
edge, where on the path the edges lie, its width and its width relative to
its centre. A gap is reported as complete on the path, or as directional with
the segment it holds on; a gap seen along one direction only is never
reported as complete. Whether the path bounds the irreducible zone of the
lattice is stated, and a gap can be checked over the whole Brillouin zone.
The eigenvalue convergence of the band structure accompanies the gaps.
*Verification:* `Dispersion.GapsOfLumpedLatticesFollowTheirClosedForms`, `AcousticBloch.LayeredCellFollowsTheClosedFormDispersionRelation`, `AcousticBloch.CompleteAndDirectionalGapsAreToldApartAndHoldOverTheWholeZone`.

### RES-META-021 — Dispersion curves, band display data and mode inspection

Frequency against wavevector is available as an analysis of a functional
structure (`acoustic.periodic-bands`): one-dimensional dispersion and
two-dimensional reciprocal-space paths, the usual high-symmetry path of the
lattice kind or a custom path, with two models that are compared on layered
cells - the plane-wave expansion (modal) and the closed-form layered
relation (analytical). The result carries what a band diagram needs: one
curve per band over the path's distance, the node positions and labels, the
gaps of the whole path and the directional gaps with their extent, the
eigenfrequencies at a chosen point of the path, the long-wave speed, the
convergence, and the statement whether the path bounds the irreducible zone.
The structure's description is stored in the analysis settings, so design
parameters of the functional structure drive the cell, and studies,
optimization, services, Python and MCP apply unchanged. A point of a curve
can be chosen and its mode inspected: the complex pressure on the cell, the
share of the pressure and of the potential energy in the background and in
each region next to their share of the cell, the participation ratio, the
group velocity, the parity under the mirror that keeps the wavevector, and a
classification - extended, concentrated (in a region), flat band,
antisymmetric (deaf) - that is given only where these numbers support it and
is "unclassified" otherwise, always with its evidence. An assembly's
gradings and defects are not part of a Bloch analysis, and the result says so.
The layered model returns every band asked for, also where two of them meet
because a gap closes: they share the frequency of the touching extremum, and
the gap list leaves the closed gap out (REQ-CHAT-20261204-006; checked on an
exact quarter-wave cell against its closed-form bands, with the plane-wave
expansion as a second model).
*Verification:* `PeriodicBandsAnalysis.*`, `BlochModes.*` (`tests/core/test_periodic_bands_analysis.cpp`); `ReferenceResults.*`.

### RES-META-022 — Local resonators coupled to the acoustic field

A lumped resonator - an acoustic mass in series with a resistance and a
compliance - is attached to a cell of the full-wave grid and exchanges volume
with it: `M dU/dt + R U + q / C = p_cell`, `dq/dt = U`, and the cell loses
the volume the resonator takes. A Helmholtz resonator (`M = rho l / S`,
`C = V / (rho c^2)`), a mass on a spring or a membrane acting on an area
(`M = m / S^2`, `C = S^2 / k`, `R = d / S^2`) are taken from the unit cell's
description with their physical parameters, for every cell of an assembly;
in two dimensions per metre along the invariant direction, from the cell's
thickness. The resonant response is the solution of these equations with the
field: no attenuation notch is placed in a response, and the resonance
moves with the cavity, the neck, the mass and the stiffness as the equations
say. The resonator is stepped with the same leapfrog as the field: without
resistance the energy of field and resonator together is conserved, and with
resistance the dissipated energy accounts for the difference. A resonator
the time step cannot follow, a resonator in a cell that is not fluid, a side
branch (a tube is not a lumped element: it is built as geometry) and a
two-dimensional run without the cell's thickness are refused with the
reason. Geometry-resolved resonators (cavities with necks, open rings) are
ordinary rigid regions of the cell and need nothing more.
Validated against the side-branch closed form `T = |2 Zb / (2 Zb + Zd)|^2`,
against the transfer-matrix product of a periodic array (its hybridization
gap), and by the energy of field and resonator.
*Verification:* `LumpedResonator.*` (`tests/core/test_structure_resonators.cpp`).

### RES-META-023 — Waves through finite structures: reflected, transmitted and the remainder

The propagation of a wave through a finite engineered structure is computed
in the full-wave solver: a plane-wave pulse is sent onto the structure in a
duct whose rigid walls stand at the structure's edges, with absorbing ends,
and the same run is made without the structure. The incident, reflected
(the difference of the two runs in front of the structure) and transmitted
plane-wave amplitudes give the reflected and transmitted power fractions as
spectra; their remainder `1 - R - T` is reported separately and is not
called absorption: below the cut-off of the duct's first cross mode it is
what the materials and resonators absorbed plus the energy still in the
structure at the end of the run (reported); above it, it also holds other
scattering orders. When the cell is mirror-symmetric about the walls the
duct stands for a structure that repeats without end across it, and the
result says which case holds. The stop band of a finite periodic structure
is shown to be reflection (not loss) and to deepen with the number of cells;
the cells' lumped resonators act in the experiment. Stated limits: two
dimensions; lattices whose translations lie along the axes; the cells per
wavelength asked for are never lowered; the fastest material sets the time
step, with a warning when that makes the run long.
Validated against the transfer matrices of a periodic stack and of an
attenuating layer, and against the Bloch analysis of the cell of a sonic
crystal (transmission where the cell has a band, none where it has a gap).
*Verification:* `StructurePropagation.*` (`tests/core/test_structure_propagation.cpp`).

### RES-META-024 — Focusing, redirecting and guiding structures, with the field computed

A focusing structure is designed from stated relations and then computed,
never assumed to work. Design relations give a starting geometry: the index
of long waves across rigid rods on a square lattice (Rayleigh's closed form,
checked against the Bloch analysis), a graded-index lens with a hyperbolic
secant profile and its paraxial back focal distance, and a flat
(phase-gradient) lens from the phase relation of a thin lens, refused with
the numbers when the rods cannot provide the index range a focus needs. The
focusing experiment takes the engineer's statement - the source (a line of
sources for a plane wave, or a point source) and its location, the operating
frequency, the target region (its position is the working distance, its size
the desired focus) and a reference region - writes the structure into the
full-wave grid, steps the field until it is steady and takes its complex
amplitude at the operating frequency; the same run without the structure is
the reference. The result gives the computed focus (which lies short of the
ray focus for a lens a few wavelengths wide, and is about a wavelength
across), the focusing measures of both runs, the gain of the target's mean
energy density over the reference run, and a steadiness measure with a
warning when the field was not steady. Focusing by lens- and
reflector-shaped bodies (geometric focusing) is that of the wave-manipulator
requirements (`wave_manipulators.md`) and is not repeated here; focusing by
resonant structures is not offered, because no resonant focusing structure
has been validated.

Where a wave goes is measured on the computed field (section 5.4). The
experiment's line of sources sends a plane wave at a stated angle (each
source delayed by its position along the line). The angular spectrum of a
field along a line - its plane-wave decomposition, the power through the
line per radian, the dominant direction, mean, spread, evanescent share and
the line's resolution - gives the incident direction (the reference run on
a line in front of the structure), the reflected direction (the run with
the structure minus the reference run, on the same line) and the
transmitted direction (behind the structure). The local energy flow is the
time-averaged intensity of the field, with its mean direction and
coherence over a region. In a fluid the energy flows along the wavefront
normal at every point, and the result says so; the two directions part
inside an anisotropic periodic structure, whose Bloch wave of a given
wavefront direction carries its energy along the group velocity: both are
given, with the energy velocity of the mode's field as a second
formulation.

Waves guided along a line defect of a crystal are computed where the model
holds (section 5.5): a row of a crystal with a complete gap emptied, as a
supercell of the plane-wave Bloch model (with more harmonics across the
supercell than along it). The guided bands inside the gap give the guided
modes' dispersion and group velocity, their share in the channel, their
decay into the cladding and their parity; the splitting of a guided band
across the supercell gives the coupling of adjacent guides, which falls by
a constant factor for every two rows of cladding. Not offered, and said:
leakage through a finite cladding and propagation loss (the Bloch model is
infinite and lossless), guides that are not straight rows. The
band-structure analysis offers the guided bands as its `defect` setting
(kind `line`, with the rows, the emptied rows, the harmonics and the
wavevectors): the bands as curves and modes, their range, share, decay and
parity as metrics.
*Verification:* `GradedIndexDesign.*`, `StructureFocusing.*` (`tests/core/test_structure_focusing.cpp`); `FocusMetrics.*` (`tests/core/test_focus_metrics.cpp`); `WaveDirections.*` (`tests/core/test_wave_directions.cpp`); `WaveRedirection.*` (`tests/core/test_wave_redirection.cpp`); `Waveguides.*` (`tests/core/test_waveguides.cpp`).

### RES-META-025 — Energy verification of full-wave runs on finite structures

The full-wave solver audits the energy of any box of its region step by
step: the work of the sources inside, the energy that left through each
face, the energy absorbed by the attenuation of the fluids inside, the
energy taken by lumped resonators inside and the energy stored, in the
discrete form that follows from the scheme itself, so that the balance
closes to rounding and its residual is a measure of the implementation, not
of the discretization. For a finite structure the plane-wave experiment
audits the box between its measuring planes and states where the incident
energy of the pulse went: reflected, transmitted (in every scattering
order), absorbed by materials, taken by resonators (stored and dissipated),
still stored at the end, with the residual reported. Apparent attenuation is
never booked as absorption by default: a stop band shows as reflected
energy, an attenuating layer as absorbed energy, a resonator's loss in the
resonator. The one assumption of the split into incident and reflected
energy - that the incident energy is that of the empty duct - is stated. The
audit is available as a ledger of the accounting framework (entities,
exchanges, holdings, numerical residual) and through the analysis
`acoustic.structure-transmission`. Verified against the closed-form flux of
a plane wave and against the spectra of the same experiment.
*Verification:* `EnergyAudit.*`, `StructureEnergy.*` (`tests/core/test_structure_energy.cpp`); `StructureTransmissionAnalysis.*` (`tests/core/test_structure_transmission_analysis.cpp`); `DemoScenarios.*`.

### RES-META-026 — Quantitative measures of focusing and localization, each defined

Focusing is measured on a computed map of the time-averaged acoustic energy
density `w = |p|^2 / (4 K) + rho |v|^2 / 4` (with `v = -grad p / (j w rho)`)
and on regions the user states and can inspect: the peak and its refined
position, the full widths at half maximum along x and y (with a flag when
the map ends before the half level), the integral and the mean of `w` over
the target region, the mean over the reference region, the concentration
ratio (target mean over reference mean), the peak ratio, the offset of the
focus from the target, the gain over the run without the structure, the
energy-density map itself (the spatial distribution) and, over several
frequencies, the range around the best frequency in which the gain stays
above half its largest value. Every measure has a written mathematical
definition that is part of the result. The analysis
`acoustic.structure-focusing` computes them for a functional structure, with
the regions, the source and the frequency in its settings; a measure is
refused, not guessed, when a region holds no cell or the reference holds no
energy. Verified on fields with known answers and on the graded-index lens.

Localization is measured, never inferred from a picture (section 5.6). On
any computed map of a density - the energy density of a field, `|p|^2` of
a mode - the measures are the peak and its position, the participation
ratio `(sum w)^2 / (N sum w^2)`, and the localization region: the cells
connected to the peak where the density is at least a stated fraction
(half by default) of it, with its area, the radius of the disc of the same
area, its share of the total and its centroid. They are verified on a
Gaussian spot, whose values are closed forms, and the focusing analysis
reports them for its computed field. Defect states of a crystal with a
complete gap are computed as the states of a point-defect supercell inside
the gap (the host's gap narrowed by the crystal's own supercell at the same
truncation): frequency, the share of `|p|^2` in the defect's cell, its
decay toward the supercell's edge, the measures above, and the spread over
the supercell's wavevectors that is the coupling of neighbouring defects. A
local resonance of a finite structure is computed in the full-wave solver
by its ring-down: frequency, decay rate and quality factor from the matrix
pencil. The quality factor of a defect in a finite crystal grows with the
cladding, through which its energy leaks; the supercell, an infinite
crystal, cannot show this, and the two formulations' frequencies are
compared with their stated discretization errors. Standing-wave
localization in a computed field is measured with the same measures. The
band-structure analysis offers the defect states as its `defect` setting
(kind `point`, with the supercell's size and harmonics): the states as
modes, their frequency, share, decay and spread as metrics.
*Verification:* `FocusMetrics.*` (`tests/core/test_focus_metrics.cpp`); `StructureFocusingAnalysis.*` (`tests/core/test_structure_focusing_analysis.cpp`); `Localization.*` (`tests/core/test_localization.cpp`); `WaveStructureLibrary.APointDefectHoldsAStateAndALineDefectGuidesInsideTheGap`.

### RES-META-027 — Effective acoustic properties, where a homogenized description is valid

The analysis `acoustic.effective-properties` gives the effective density,
bulk modulus, impedance and sound speed of a periodic acoustic structure by
two methods, each stated with its assumptions. *Long-wave homogenization:*
the bulk modulus from the mean compressibility of the cell and the density
from the speed of the lowest Bloch band along each translation, so that the
direction dependence of the density is reported (a square lattice of circles
is isotropic, a rectangular one is not); valid for wavelengths long against
the cell, up to a stated scale ratio, with the deviation of the phase speed
at the top of the range as its measure. *Retrieval:* frequency-dependent
complex density and bulk modulus from the complex reflection and
transmission of a slab of N cells (transfer matrices of a chain of layers
with lumped resonators as shunts), by the impedance-and-index retrieval with
branch tracking already used for electromagnetic slabs; real and imaginary
parts, magnitude and phase are given as curves; the difference between the
retrievals from N and 2N cells is the stated uncertainty; points where the
slab is not passive, not local or ill-conditioned are flagged. Intervals of
negative retrieved density or bulk modulus are listed and labelled as
negative retrieved effective parameters of the slab - not negative local
constitutive properties, and never inferred from the slope of a dispersion
curve. Every result carries its method, frequency interval, validity
assumptions, applicable geometry, uncertainty and limitations, and an
effective material is offered only inside the validity range (none when no
range is found); negative values are reported, not stored. Not every
periodic structure has a local effective medium, and the result says where
this one stops having one.
Validated against: a homogeneous slab (the retrieval returns its values);
thickness-weighted means for layers; Rayleigh's closed form for rods; the
closed form of the resonator-loaded duct (negative modulus between the
resonance and `f0 sqrt(1 + V / (S a))`).
*Verification:* `AcousticRetrieval.*`, `EffectiveProperties.*` (`tests/core/test_effective_acoustics.cpp`); `ReferenceResults.*`.

### RES-META-028 — Design and inverse design with the existing optimization framework

Engineered wave structures are designed with the optimization framework of
`optimization.md`, through the adapter of functional structures; no second
optimization engine exists. Design variables are the free parameters of the
functional structure, which drive the structure's description through the
analysis settings (cell dimensions, lattice spacing, inclusion geometry,
resonator parameters, grading values, counts, orientation) with their bounds;
derived parameters and manufacturing constraints are expressions of them.
Objective quantities are the metrics of the analyses, each a defined
physical quantity: band-gap edges, width and centre
(`acoustic.periodic-bands`), transmitted and reflected power and
transmission loss (`acoustic.structure-transmission`), gain, concentration
ratio and target energy (`acoustic.structure-focusing`), effective
properties (`acoustic.effective-properties`), and the cell's fill fraction
as material usage. Inverse design states the desired behaviour as a target
objective (a gap centred at a frequency, a transmission level, a focal
measure). Several objectives give a set of non-dominated designs, and no
single best is named. A design that cannot exist is an invalid design, not a
number; candidates that violate a constraint are kept and marked.
Verified by widening a gap within bounds and a wall constraint, by the
inverse design of a gap's centre against the scaling law of the lattice
constant, and by a front between gap width and material usage.
*Verification:* `MetastructureOptimization.*` (`tests/core/test_metastructure_optimization.cpp`).

### RES-META-029 — Sensitivity and uncertainty: robust ranges instead of one ideal number

A tolerance study of an engineered structure's analysis takes tolerances on
geometry (parameters of the functional structure or of the description),
material (density, sound speed or attenuation of a material, applied as a
stated override), analysis settings (frequency, damping and loss values,
boundary-related settings where the analysis has them) and manufacturing
variation, each with a distribution (uniform band or normal) and a source;
a tolerance without a source is refused. It reports the nominal result; for
each tolerance alone, every metric at the two ends of its band (the local
sensitivity, absolute and relative); and, over Latin-hypercube samples of
all tolerances together, each metric's smallest, largest and mean value and
its standard deviation, so that a result is shown as a range. Samples that
give no valid design are counted and reported, not hidden; the same seed
gives the same study. Material values overridden by the analysis settings
are said in the result to be overrides, not library data. Robust
optimization under uncertain parameters is that of the optimization
framework (RES-OPT, robust settings) and applies to these structures
through the same adapter.
Verified against the scaling of every frequency with the fluid's sound
speed, and by the signs of the geometric sensitivities.
*Verification:* `StructureTolerance.*` (`tests/core/test_structure_tolerance.cpp`).

### RES-META-030 — Engineered structures in the existing displays and the visualization engine

No second visualization system is built for engineered wave structures. Their
results are turned into the data the application already shows, always from
solver values: the steady field of a focusing experiment as an acoustic
field result (complex pressure at the solver's cell centres, with frequency,
medium and assumptions), which the existing field display shows as
magnitude, phase, instantaneous pressure and decibels and which the existing
field comparison takes like any other field, for the run with the structure
and for the run without it; band structures, transmission spectra,
effective-property spectra and energy-density lines as curves of the
analyses, plotted by the Functional Structures panel; band gaps, path nodes
and inspected modes as data of the result; difference and ratio maps of two
maps on the same grid with their extremes and totals, for comparing an
engineered structure with its reference, two frequencies or two revisions;
the incident, reflected, transmitted, absorbed and stored energy as a ledger
for the existing energy-flow view; and the outline of a structure (cells,
regions with role, material and treatment, defects, graded cells, placed
cells, resonators) for inspection and overlays. Views that do not exist are
named as missing, with the data that would feed them: a band diagram view
with shaded gaps and clickable modes, interactive placement of the target
region in the viewport, and linked side-by-side comparison views. Nothing
here competes with the visualization engine of Prompt 28.

The results also enter that data model as datasets of the visualization
engine, with quantity, unit, time character, provenance, resolution and
assumptions, so that its colour maps, contours, density maps, glyphs and
particle layers take them like any other field: the steady pressure of a
focusing experiment (a harmonic phasor wrapped without a copy, with and
without the structure), the time-averaged energy density, the intensity as
a vector field (the engine's glyphs draw it), the cells' materials, the
instantaneous pressure over one period (the animated propagation, whose
zero contours are the wavefronts), the energy density over the reference
run's (the comparison with the reference structure, masked where the
reference holds no energy), and a Bloch mode on its cell. Particle tracers
are offered where their meaning is physical: fluid particles at rest
positions in the fluid, displaced by the computed particle displacement
`grad p / (w^2 rho)` (magnified, and saying by how much), flagged as
visualization tracers and shown with a legend that says they show the
fluid's oscillation and do not carry or represent the energy. Each is
checked on a plane wave, whose values are closed forms.
*Verification:* `StructureDisplay.*` (`tests/core/test_structure_display.cpp`); `StructureVisualization.*` (`tests/core/test_structure_visualization.cpp`).

### RES-META-031 — The design workspace is the existing application; a guided workflow

Engineered wave structures are designed in the existing application, with
its project and revision model and without duplicated geometry, material,
optimization or visualization interfaces: a structure is a functional
structure, the Functional Structures panel runs its analyses and shows
their metrics, curves, modes, assumptions and warnings, the material
library supplies its materials, the Optimization Studio optimizes it, and
the services, Python and MCP reach it like any other functional structure.
The workflow engine gains two actions, `functional.define` (add or replace
a functional structure) and `functional.analyze` (run its analysis and
return its metrics, model and fidelity), and the built-in guided workflow
`acoustic.metamaterial-design`, which takes a design from the unit cell and
its band gap through a finite slab with its energy balance to a focusing
lens, and fails with the reason at the step where a structure does not do
what it is designed for. The in-application help has a page that maps the
twelve steps of the guided workflow to where each is done. The description
of a structure is edited as text in the analysis settings: a graphical
unit-cell editor and a dedicated dock do not exist and are stated as
missing.
*Verification:* `MetamaterialWorkflow.*` (`tests/core/test_metamaterial_workflow.cpp`); the help build (links and front matter of `help/src/optimization/engineered-wave-structures.md`).

### RES-META-035 — Scientific validation of engineered wave structures, numerical convergence and failure reporting

Request REQ-CHAT-20261128-093 (Prompt 31 step 20, sections 11, 12, 13 and
the final acceptance criteria). The validation of the milestone is a
maintained catalogue, `docs/physics/ENGINEERED_WAVE_STRUCTURE_VALIDATION.md`,
that maps every analytical benchmark asked for (homogeneous and plane-wave
propagation, reflection at an impedance interface, transmission through
layered media, one-dimensional periodic systems, simple resonant inclusions,
analytical band structures), every convergence study, the energy, dispersion
and focusing verifications, the independent cross-checks and the failure
reports to the automated test that performs it, with its independent
reference (a closed form, a published or separately computed value, or a
second formulation - never a second run of the same algorithm) and its
tolerance; it lists the shared interfaces that let other wave domains
supply their own physics, maps the testing sections to their tests, and
states each of the twenty-four acceptance criteria as fully implemented,
implemented with limitations, partially implemented, prepared for future
work or not implemented, with its grounds.

Numerical convergence of the full-wave experiments on finite structures is
measured, not assumed: under mesh refinement the reflected and transmitted
power of a periodic stack approach the transfer matrices at the scheme's
second order; at a fixed cell the time step, a fraction of the stability
limit the plane-wave experiment accepts in (0, 1], converges at second order
to the semi-discrete solution, so that the cell size sets the remaining
error; the absorbing ends do not set the result (their residual reflection
is what a lossless structure's remainder holds, falling as they thicken).
The frequency resolution of a spectrum is that of its record: the
experiment bounds what its record misses from the decay of the last two
windows of the record (the geometric tail of a ring-down) and reports it;
an automatic duration is doubled, twice at most, while that bound exceeds
0.01 of R or T, and a duration that was set is kept with a warning. The
analysis `acoustic.structure-transmission` offers a convergence study of its
full-wave model (`settings.convergence`: refine the cell size or the time
step, two to four levels, a tolerance on R and T): the change of every R and
T between the two finest levels, the observed order, and whether the
spectra converged, as metrics and details; the reported spectra stay those
of the settings. A study that does not converge, or cannot be completed, is
a warning with the quantity and its change - never hidden, and never
replaced by a nearby result. Invalid boundary conditions (an impedance face
without a positive impedance, an absorbing layer outside its range, a time
step beyond the limit), inadequate discretization (fewer cells per
wavelength than asked for, features under four cells) and unsupported
physical assumptions (three-dimensional or oblique lattices in the duct,
rigid regions and resonators in the plane-wave Bloch model) are refused or
reported with the reason.
*Verification:* `StructureConvergence.*`, `ValidationFailures.*` (`tests/core/test_structure_convergence.cpp`); the catalogue's references (`docs/physics/ENGINEERED_WAVE_STRUCTURE_VALIDATION.md`); `scripts/doc_integrity.py`.

## Demonstration J, the energy-focusing metamaterial (Prompt 29 step 17)

Request REQ-CHAT-20261128-049; decision ADR-000298; the study and the
demonstration: `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`.

### RES-META-032 — EFM-1, a resolved graded-index rod lens and its reference geometry

The example project `examples/metamaterials/f-energy-focusing-lens.resonant`
holds EFM-1: a flat slab of 21 rows of 8 aluminium rods in air on a square
lattice of 10 mm, whose rod radius falls from the axis to the edges so that
the long-wave effective index follows n0 sech(alpha y)
(`acoustics::designSechRodLens`, Rayleigh's form for rigid rods), at 5 kHz,
where a cell is a seventh of the wavelength and below the design's
long-wave limit c0 / (4 a). Its reference geometry is the same slab with
every rod of one radius and the same total cross-section: the same mean
filling and index without the gradient. The project holds, as functional
structures, the band structure of the axis cell (`acoustic.periodic-bands`;
the rod as a dense fluid, which the plane-wave expansion needs), and the
two-dimensional steady focusing experiments of the lens and of the
reference slab (`acoustic.structure-focusing`, each with its run without
the structure, the frequency a free parameter); and, as its wave
experiment, the same two slabs with the rods resolved as rigid bodies of
finite height, crossed by a burst from a plane of emitters in three
dimensions on one grid of 1.25 mm cells. The rods of the scene match the
design to rounding and the two slabs have the same total cross-section.
The classification is stated with its grounds: the lens is a
gradient-index metamaterial in the effective-medium sense (sub-wavelength
cells, flat faces, the focusing set by the graded filling); it is not a
locally resonant or negative-index metamaterial; the weak concentration of
the uniform slab, from its finite width, is ordinary diffraction and is
called so.
*Verification:* `EnergyFocusingMetamaterial.*` (`tests/core/test_energy_focusing_metamaterial.cpp`).

### RES-META-033 — Focusing experiments with their energy distribution in the visualization workspace

A focusing experiment of a functional structure can be run with its whole
result kept (`coupling::runStructureFocusing`: the same set-up as the
analysis, the steady fields with and without the structure, the material
map, the design): the application registers its datasets (pressure,
energy density, intensity, materials, propagation over one period, gain
over the run without the structure, displacement tracers, and the
reference run's pressure, energy density and intensity) in the
visualization workspace under a name, so wavefronts, streamlines, tracers,
density maps and energy-density maps show them. The time-averaged power
through the four sides of a rectangle (`fdtd::powerBox`) is computed from
the discrete intensity Im(p_a conj(p_b)) / (2 omega rho dx) across cell
faces, which a steady lossless field conserves: around a structure of
rigid rods the power in balances the power out to the field's steadiness,
for the run with and without the structure, and the shares leaving through
each side give the energy's distribution. The visualization workspace
imports the wave experiment's three-dimensional results per configuration
(peak pressure, exposure, snapshots, materials) so volumes show them, and
isosurfaces where the data are interpolated (the snapshots; the per-cell
statistics are not interpolated, as their adapters declare).
*Verification:* `FocusPowerBox.*`, `EnergyFocusingMetamaterial.*` (`tests/core/test_energy_focusing_metamaterial.cpp`); `EnergyFocusingDemo.*` (`tests/app/test_energy_focusing_demo.cpp`).

### RES-META-034 — Demonstration J in Demo Studio

Demo Studio's demonstration `demo-j-energy-focusing-metamaterial` shows,
in order: the structure; its internal geometry; its material architecture
(the graded radii, the cell's band structure, the material map); an
incoming wave; its propagation through the structure; focusing and
interference; the comparison with the reference geometry; the energy
distribution; a parameter change (the frequency, swept); and the
comparison results. It uses volumes of the three-dimensional run's
pressure, peak pressure and exposure, isosurfaces of its instantaneous
pressure, wavefronts, displacement tracers labelled as tracers, intensity
streamlines, cross-sections, density maps and energy-density maps, each
where its data support it. Its run steps
`structure.analyze`, `structure.sweep`, `metamaterial.focus` and
`metamaterial.compare` operate the Functional Structures panel and the
visualization workspace; every number is computed in the run, no caption
or explanatory narration holds a number, and the profile's numerical
criteria check the two-dimensional gains, the power balances and the
three-dimensional runs' comparability and passivity. It runs from a clean
state to completion in the tests (the three-dimensional runs at the
documented reduced frequency there).
Run through Demo Studio as a recording on the frame clock
(REQ-CHAT-20261128-092), it is verified against the run's own records,
never the wall clock: every presentation step done and in the picture in
order; each camera step's pose exact, in the picture and in the run's
keyframes, and each animated segment's camera on its eased path frame by
frame, at the same fraction of the segment as the simulated time the frame
shows, that time advancing at the segment's stated tempo; the picture
changing at the visualization transitions; every verification value equal
to the step result it read and the comparison's ratios and file equal to the
focusing runs' numbers; both slabs compared in the plane and side by side in
three dimensions; every capture written at its stated size, listed and
distinct; the video assembled from the frames and checked when ffmpeg is
present; and the reproduction manifest naming the sequence, profile and
project by their SHA-256, the clock, the camera keyframes, the visualization
settings, the solvers, the timing and every export by its digest.

Part X of Prompt 31 (REQ-CHAT-20261128-091) states the demonstration as
nine scenes; the same sequence meets them (the mapping in
`docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`). It adds the focal
position, the peak and mean energy density in the target and the
concentration ratio as values computed in the run; the lens's energy
density minus its reference geometry's as a map
(`coupling::focusEnergyDifferenceDataset`, the run `metamaterial.difference`)
with both structures' gains and concentration ratios; one geometry
parameter changed (the rod radius on the axis, a design parameter of
`efm-lens`) with the experiment repeated and its gain and focus shown before
and after; and a conclusion with the structure, operating frequency, focal
position, concentration, operating range, power balance, validation and
limits. What is not modelled is said: no rod resonates, no local
resonance takes part. No optimization is run in the demonstration.
*Verification:* `EnergyFocusingDemo.*` (`tests/app/test_energy_focusing_demo.cpp`, among them `EnergyFocusingDemo.DemoJThroughDemoStudioRecordsItsStepsCameraResultsComparisonScreenshotsVideoAndManifest`); `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`; `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly`.
