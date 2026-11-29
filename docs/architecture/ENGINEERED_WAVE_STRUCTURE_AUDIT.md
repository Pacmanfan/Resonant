# Engineered Wave Structures: Architecture Audit

**Request:** REQ-CHAT-20261128-074 (Prompt 31, Part I). **Requirements:**
`docs/requirements/metamaterials.md` RES-META-013, RES-META-014.
**Decision:** ADR-000241. **Date:** 2026-11-28.

This is the audit made before the work on energy-focusing metamaterials. It
records what exists, what is reused, what is missing and which module owns
each addition. It describes the state at the time of the audit; the current
state of each capability is in `IMPLEMENTATION_STATUS.md` ("Engineered wave
structures").

## 1. What exists

### Wave-equation solvers

| Solver | Module | Kind | Notes |
|---|---|---|---|
| Acoustic FDTD, staggered grid (`acoustic.fdtd.staggered`) | `src/core/fdtd` | transient spatial, 2D and 3D | second order; per-cell density, sound speed and attenuation; rigid and pressure-release cells; rigid, pressure-release, impedance and absorbing (PML) faces. Validated in 2D against closed forms (reflection, transmission, refraction, attenuation); 3D validated for a point source only |
| Acoustic free-field and image-source propagation | `src/core/acoustics` | analytical, frequency domain | monopole and piston sources in a homogeneous medium |
| Kirchhoff reflector and lens models | `src/core/manipulators` | analytical / reduced | passive focusing by lenses and reflectors |
| Horns, Helmholtz resonators, the resonator-loaded duct | `src/core/manipulators` | analytical (plane-wave transfer matrices) | lumped resonators, plane waves |
| Structural finite elements (frame, plate, membrane, hexahedral solid, layered 3D solids) | `src/core/mechanics` | modal, harmonic, transient (Newmark), static | own sparse solvers |
| Periodic rod, longitudinal Bloch bands | `src/core/mechanics/Bloch` | modal, Bloch-periodic finite elements | against the layered-medium dispersion relation |
| Lumped lattices, Bloch eigenproblem with phase-shifted links | `src/core/oscillators/BlochLattice` | reduced-order | monatomic, diatomic, mass-in-mass closed forms |
| Electromagnetic layered media (normal and oblique), Yee FDTD cavities | `src/core/electromagnetics` | analytical / transient | retrieval of effective parameters from a slab |

### Acoustic propagation models

Free-field superposition, image sources, the Kirchhoff models and the FDTD
solver. The FDTD solver is the only one that resolves a heterogeneous medium
in space. There is no frequency-domain spatial (Helmholtz) solver, no finite
or boundary elements and no acoustic eigenmode solver.

### Elastic wave models

Structural elements (beams, plates, membranes, solids) with modal, harmonic
and transient analyses, and the one-dimensional periodic rod. Solids in the
acoustic FDTD are fluids with the solid's density and sound speed: no shear
waves. There is no elastodynamic field solver for two- or three-dimensional
phononic crystals.

### Geometry

Parametric geometry kinds registered as data (`src/core/geometry`: box,
cylinder, sphere, cone, ellipsoid, disc, plane; the manipulator kinds: lenses,
reflectors, horns, Helmholtz resonators, waveguides; `rod.periodic`), a solid
model that answers "is this point inside" (`geometry/SolidModel`), triangle
meshes with checks, STEP (faceted) and STL export. The FDTD solver builds its
cells from each kind's own definition.

### Periodic geometry

Only inside individual models: the periodic rod's two-segment cell, the lumped
lattice's cell, the duct's resonator spacing, the layered electromagnetic
cell, and the lattice vectors of the atomistic crystal (`src/core/atomistic`).
There is no shared unit cell, lattice or finite periodic assembly, no
two-dimensional lattice outside the atomistic module, and no defect or
grading description.

### Material properties

The project's material library (`src/core/materials`: properties with
provenance and uncertainty, frequency tables, tensor material fields), the
acoustic medium, elastic and electromagnetic material views, effective
materials with their derivation (`functional/EffectiveMaterial`), and the
architected-matter description with spatial property fields
(`src/core/matter`). The FDTD cell material holds a density, a sound speed and
a frequency-independent attenuation; it is isotropic and non-dispersive.

### Boundary conditions

FDTD: rigid, pressure release, locally reacting impedance and absorbing
layers on each face. Periodic and Bloch-periodic faces do not exist in the
FDTD solver. Bloch-periodic conditions exist in the rod's finite-element cell
and in the lumped lattice.

### Frequency-domain capabilities

Analytical acoustic fields; plane-wave transfer matrices (ducts, horns,
resonators, electromagnetic layers); harmonic structural analysis; the
steady-state complex field extracted from an FDTD run with a continuous
source.

### Transient capabilities

Acoustic FDTD; Newmark structural analysis; lumped networks; the coupled
engine's evolutions.

### Eigenvalue solvers

`mechanics/Eigensolver` (dense generalized symmetric, and shift-invert
Lanczos with backward errors) for real symmetric problems; Eigen's dense
Hermitian solvers, used by the Bloch rod and the lumped lattice.

### Optimization

`src/core/optimization`: variables, objectives, constraints, sweeps and
sampling, Nelder-Mead, L-BFGS-B, differential evolution, NSGA-II, Bayesian
optimization, Pareto fronts, sensitivities, surrogates, robust optimization
under uncertain parameters, multi-fidelity, candidates and promotion as a
revision. Domains expose themselves through adapters registered in
`src/core/coupling/OptimizationRegistry`. Functional structures are optimized
through `coupling/FunctionalAdapter`.

### Field display

Field planes with pressure magnitude, phase and instantaneous pressure,
recorded instants with a slider, probe signals and spectra, plots of analysis
curves in the Functional Structures panel, energy-flow diagrams of ledgers.
There are no isosurfaces, no volume rendering, no vector glyphs of intensity
and no linked comparison views. The visualization data model of Prompt 28
(`src/core/visualization`) is being built by its own requests at the time of
this audit.

### Demonstrations

Demo Studio (`src/core/demo`, `demos/`): profiles, sequences of steps with
captions and provenance, run manifests, exports, screenshots and fixed-rate
frames. The flagship scenario `demos/scenarios/energy-focusing-metamaterial.json`
is "partly ready": it lacks a periodic or graded metamaterial in the
full-wave solver and an energy ledger for full-wave fields.

### Energy accounting

`src/core/accounting` (ledger, control volumes, conservation checks) with
adapters in `coupling/AccountingAdapters`. The FDTD solver reports the total
acoustic energy of its grid over time. It records no energy flux through a
surface and no energy by region, and it has no ledger.

### Existing metamaterial analyses

Five effective-medium analyses of functional structures (RES-META-003..010):
the mass-in-mass lattice, the resonator-loaded duct, the layered
electromagnetic medium, the split-ring array (circuit model) and the layered
thermal medium. All are one-dimensional or lumped.

## 2. What is missing for this milestone

| Missing | Smallest reusable foundation | Owner |
|---|---|---|
| A shared unit cell, lattice and finite assembly with defects and grading | a domain-independent description | `src/core/metastructure` (new) |
| Reciprocal lattices, high-symmetry paths, band structures and gaps as data | part of the same description | `src/core/metastructure` |
| Bloch waves of an acoustic continuum in one and two dimensions | a plane-wave expansion of the heterogeneous acoustic equation, and the layered-medium transfer matrix | `src/core/acoustics` |
| An engineered structure in the full-wave solver | rasterization of an assembly into the FDTD grid's cell materials | `src/core/fdtd` |
| Reflected, transmitted, absorbed and stored energy of a full-wave run | energy flux through planes and energy by region, recorded by the run; a ledger | `src/core/fdtd` (recording), `src/core/coupling` (ledger adapter) |
| Focusing metrics with stated regions | definitions on a computed field | `src/core/acoustics` |
| Acoustic effective properties by retrieval and by long-wave limits | reflection and transmission of an acoustic slab; the retrieval | `src/core/acoustics` |
| Analyses, optimization quantities, accounting, examples | registered like the existing ones | `src/core/coupling` |

Not added by this milestone, and stated where a result would need them: an
elastodynamic field solver (shear waves, two- and three-dimensional elastic
band structures), a frequency-domain spatial solver, Bloch-periodic faces in
the FDTD solver, anisotropic or dispersive cell materials, three-dimensional
band structures, and isosurface or volume rendering.

## 3. What is reused

| Need | Reused |
|---|---|
| Structures in the project, parameters, studies, services, Python, MCP, the panel | functional structures and their analyses (`src/core/functional`, ADR-000221) |
| Effective materials with validity and derivation | `functional/EffectiveMaterial` (ADR-000223) |
| Material data, provenance, uncertainty | the project's material library |
| Full-wave propagation | the acoustic FDTD solver; its grid already takes one material per cell |
| Lumped and one-dimensional references | `oscillators/BlochLattice`, `manipulators/ResonatorDuct`, `mechanics/Bloch` |
| Optimization, sensitivity, robust ranges, Pareto fronts | `src/core/optimization` through adapters |
| Ledgers and conservation checks | `src/core/accounting` |
| Demonstrations | Demo Studio |
| Field display | the existing field planes, recorded instants and plots; the Prompt 28 data model where it exists |

## 4. Ownership of shared interfaces

One description each, so that no two parts of the work build competing ones:

| Interface | Owner | Users |
|---|---|---|
| Unit cell, lattice, assembly, defects, grading, design parameters | `src/core/metastructure` | every domain |
| Reciprocal path, band structure, band gap | `src/core/metastructure` | every domain's Bloch solver, the analyses, the display |
| Acoustic Bloch solvers, slab reflection and transmission, retrieval, focusing metrics | `src/core/acoustics` | the analyses |
| Assembly to FDTD grid; flux and regional energy | `src/core/fdtd` | the analyses, the ledger adapter |
| Analyses, optimization quantities, ledger adapter | `src/core/coupling` | services, panels, Python |

`src/core/metastructure` includes no physics domain (`tools/check_layering.py`).

## 5. Fidelity names

Every result of this work names one of: analytical unit-cell model,
reduced-order model, modal model, frequency-domain spatial model, transient
spatial model, fully coupled multiphysics model (RES-META-014), in addition
to the model's own `fidelity` field of the analysis catalogue.
