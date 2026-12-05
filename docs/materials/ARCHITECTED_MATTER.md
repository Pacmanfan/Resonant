# Functionally Architected Matter

**Status:** current (REQ-CHAT-20261127-001, RES-FAM-001..020, ADR-000228).

The organization of matter is an engineering variable. An *architecture* records
how the matter of one or more scene objects is organized. The existing solvers
predict what that organization does, each only within what it declares it can
represent.

| Document | Covers |
|---|---|
| this one | the specification, the data model, the workflow, what is not done |
| [ARCHITECTED_MATTER_AUDIT.md](ARCHITECTED_MATTER_AUDIT.md) | what existed and what is reused |
| [INTERFACE_ENGINEERING.md](INTERFACE_ENGINEERING.md) | interfaces, their models and derived quantities |
| [ARCHITECTED_MATTER_INTEGRATION.md](ARCHITECTED_MATTER_INTEGRATION.md) | multiscale, the coupled engine, inverse design, the laboratory |
| [MANUFACTURING_AWARENESS.md](MANUFACTURING_AWARENESS.md) | processes, constraints, residual stress, records |
| [SOLVER_CAPABILITY_MATRIX.md](SOLVER_CAPABILITY_MATRIX.md) | what each analysis represents and refuses |
| [ARCHITECTED_MATTER_VALIDATION.md](ARCHITECTED_MATTER_VALIDATION.md) | benchmarks, tests, performance; the scientific validation of Part XV, item by item |
| [ARCHITECTED_MATTER_ROADMAP.md](ARCHITECTED_MATTER_ROADMAP.md) | the phases that remain |

## The data model

```text
Architecture (extension "matter", format resonant.matter; revision = SHA-256 of the content)
 |- objects ............ scene objects it describes
 |- regions[] .......... FunctionalRegion: object, extent (object | layer | subvolume), role,
 |    |                  materialId (library) | composition (constituents, fractions, method)
 |    |                  phases[], microstructure (crystal, grains, porosity, texture -> multiscale
 |    |                  representation), orientation (Bunge ZXZ), anisotropic sets (elastic,
 |    |                  thermal, expansion, piezoelectric + poling), stated properties,
 |    |                  operating conditions, limits, process, functions
 |- stacks[] ........... Stack: object, axis, length, width
 |    '- layers[] ...... Layer: region, thickness (+uncertainty), in-plane angle, pattern
 |                       (uniform | segmented | periodic | inclusions)
 |- interfaces[] ....... Interface: two regions, models[] (perfect, perfect-bonding,
 |                       finite-stiffness, cohesive-zone, frictional-contact,
 |                       thermal- and electrical-contact-resistance, dielectric,
 |                       charge-transfer, diffusive, reactive) with sourced parameters,
 |                       adhesion, residual stress, preparation
 |- fields[] ........... PropertyField: region, "domain.key" or "fraction:<constituent>",
 |                       constant | linear | power-law | exponential | table, realizable or idealized
 |- functions[] ........ Function: kind, regions, targets, stages[] (from, to, mechanism)
 |- adaptive ........... static | passive-adaptive | externally-controlled | reconfigurable,
 |                       control input, states, reversibility (declared)
 |- processes[] ........ Process: kind, parameters, constraints (stated, with their source)
 |- records[] .......... ManufacturingRecord: batch, process, sequence, inspections,
 |                       measured datasets (laboratory), measured properties
 |- features[] ......... Feature: host region, kind (inclusion | void | channel | lattice |
 |                       cellular | resonator | reinforcement | coating), material or substance,
 |                       shape with sourced dimensions (or the unit cell / geometry that
 |                       defines it), volume fraction or count, distribution, orientation
 '- history[] .......... RevisionRecord: the revision it came from, the reason, the basis,
                         the evidence and what changed (not part of the content revision)
```

Relationships to the rest of Resonant:

```text
scene object <-- region.object, stack.object         library material <-- region.materialId, constituent
multiscale representation <-- microstructure          material-state study <-- phase, adaptive state
laboratory study --> link "matter-architecture"       physical system <-- stackToPhysicalSystem
optimization problem --> adapter "matter"             accounting ledger <-- pathway stages
```

Every value that is not a library value carries its provenance:
- measured, manufacturer or literature;
- first-principles, simulation or estimated;
- assumed, or one of the library's own words.

The validation rejects:
- dangling references and fractions that do not sum to one;
- non-positive thicknesses and interfaces between regions that do not touch;
- a piezoelectric set without its poling;
- an externally controlled class without its input.

It warns about consecutive layers without an interface: nothing is assumed about one.

## Property classes and resolution

Every analysis reads a region's property through one resolution:
1. a field;
2. a value stated on the region;
3. the composition's effective value by its stated method;
4. the library material.

Anything else is missing, and never substituted. Effective values come only from
a named method, with the rigorous bounds (Hashin–Shtrikman, Wiener,
Voigt–Reuss) and the method's validity (`matter/Mixing`). The thermal
expansion is Turner's uniform-strain estimate; for two phases its bounds are
Levin's exact range, the volume average (uniform stress) and Turner itself.

## Workflow

**Design from function (Direction A).**
- **Mechanisms** lists, for an input and an output domain, the direct
  mechanisms and the two-stage cascades. Each is marked as implemented by an
  analysis, implemented by the coupled engine (with its own status), or not
  implemented. Each also lists the regions and library materials that have
  what it needs.

**Explore an existing architecture (Direction B).**
- **What can it do?** lists the analyses each stack admits and those that
  refuse it, with the reasons. It lists the pathways and what is missing.
- It computes risks with their numbers:
  - thermal mismatch against the interface strength;
  - a transduction layer near the neutral surface;
  - dielectric loss and leakage;
  - a missing electrode;
  - the manufacturing violations;
  - the frequency against its target.
- Findings (from records and computations) are kept apart from hypotheses.

In the **Matter** panel an engineer:
- creates or opens an architecture;
- inspects its regions and stacks (drawn as an idealized model, thicknesses to
  scale, interfaces styled by their model);
- runs an analysis and reads its assumptions and warnings;
- checks manufacturability and explores;
- duplicates it as an alternative, compares the alternatives side by side,
  and sends a stack to the coupled engine;
- saves and reopens without loss (`MatterArchitecture.EveryExampleRoundTripsWithoutLossAndValidates`).

## Tensor material fields

Besides the scalar property fields along one axis, an architecture holds
`materialFields`: tensor-valued fields of a region, with their frame,
component basis, form (analytic or sampled) and source (analytic, measured,
imported, computed). They are read by the analyses that declare
`tensor-field` and refused by the others (`MATERIAL_FIELDS.md`,
REQ-CHAT-20261128-006). Atomistic results reach them as computed fields
(`../architecture/ATOMISTIC_INTEGRATION.md`).

## Manufacturing-aware design (REQ-CHAT-20261128-007)

The optimizer's architecture adapter weighs competing objectives:
- the conversion efficiency of the lumped or the 3D harvester (`piezoelectric-solid`);
- stiffness, mass, thermal and electrical performance;
- reliability: interface failure index and built-in stress margins.

It keeps the feasible Pareto front.

The stated manufacturing constraints are required of every problem by default.
Designs that break them stay visible in the record as infeasible, and are never
relaxed silently (`MANUFACTURING_AWARENESS.md`, ADR-000236). The processes'
repeatability gives the uncertain thicknesses of robust optimization. A
power-law material field's exponent is a design variable.

## 3D view, CAD export and editing (REQ-CHAT-20261128-008)

- **3D View tab:** a stack is drawn on its 3D body. It shows regions, layer
  boundaries, interfaces and material directions, and one field with its
  unit, range and sampling (`MATTER_VISUALIZATION.md`).
- **CAD:** the regions export as STEP faceted solids or STL, and the export
  states what the format does not carry (`CAD_EXPORT.md`).
- **Editor:** it edits regions, stacks, interfaces, fields, functions and
  processes. Each Apply is one described, undoable revision, and library
  materials are never changed (`MATTER_EDITOR.md`).

## Features, origins and revisions (REQ-CHAT-20261128-095)

**Features** are the elements inside a region (`matter/ArchitectureElements`,
RES-FAM-030):

| Kind | Shapes | Material |
|---|---|---|
| inclusion, embedded resonator | sphere, ellipsoid, cylinder, box, custom | required |
| void | the same | none: a void with a material is refused |
| channel | cylinder, box, custom | optional: an unnamed one is said to be empty |
| lattice, cellular zone | strut network, sheet network, custom | required |
| reinforcement | cylinder, sphere, ellipsoid, box, layer, custom | required |
| coating | layer | required |

A shape needs its dimensions, in metres, each a sourced value. A custom shape
names the unit cell or the geometry that defines it, with its revision.

A feature's volume fraction has one of three bases:
- **stated:** the feature's own value, with its provenance;
- **computed:** the number of bodies times one body's volume, over the host
  region's volume (known for a sub-volume region, or for a layer of a stack
  with a stated in-plane extent);
- **unknown:** neither is available. Nothing is assumed: a lattice's
  relative density is not read from its kind.

The `elements` evaluation lists each region's features, their fractions with
the basis, the smallest size and what is left for the host. It is a report of
geometry and assignment. It is not an effective property: that comes from the
composition's method (`matter/Mixing`), from an RVE derivation, or from an
analysis that resolves the features.

**Origins** (RES-FAM-031). A value keeps its provenance, unit, uncertainty and
conditions (temperature, frequency, orientation, state). `calibrated` joins the
provenance words. The `origins` evaluation lists every value of the regions,
microstructures, interfaces, features and fields, and counts those that state
no provenance. They are listed as unstated, never given one.

**Revisions** (RES-FAM-032). `DeriveArchitectureRevision` makes a new record
from a source and a changed document:

```text
arch-plate  (original, revision 4c1f...)
   '- arch-plate-cal1   calibrated   from arch-plate@4c1f...   basis: calibration cal-3
        '- arch-plate-opt1   optimized   from arch-plate-cal1@9a02...   basis: run run-7
```

- A calibrated, optimized or derived revision must name its basis.
- The record lists what changed, element by element.
- The history does not change the content revision.
- The source is never replaced: `SetArchitecture` refuses to change an
  architecture that another one was derived from.

Editing a design that nothing derives from stays an ordinary undoable change.

## Hierarchy and user-defined architecture (REQ-CHAT-20261128-096)

An architecture may state its **level** and refer to the lower-level
descriptions it is built from (`matter/Hierarchy`, RES-FAM-033):

```text
assembly
  '- component        arch-panel            (level: component)
       |- ref-core   -> architecture cell-core      (unit-cell; used in region "core", 8 x 8 x 2 cells)
       |    '- ref-al -> material mat-al6061        (constituent)
       |- ref-skin   -> representation rve-weave    (microstructure; a multiscale RVE)
       '- ref-frame  -> geometry ex-frame           (parametric; pinned to its content key)
```

- A reference holds an id and, optionally, the revision it was made against.
  It is never a copy. The same unit cell can be used by several regions and
  several components, and it is still one definition.
- Levels descend: a component may refer to a unit cell, not the reverse.
  Cycles are refused.
- The `hierarchy` evaluation resolves the tree. It gives each target's
  current revision, flags a pinned reference whose target has changed
  (stale), counts the distinct definitions, and lists where the architecture
  itself is used.
- The **deep revision** changes when the architecture or anything below it
  changes. The architecture's own content revision changes only with its own
  content.
- An architecture that others refer to cannot be deleted.

**User-defined geometry** (RES-FAM-034). A reference records how the geometry
it stands for is constructed, with its source and revision:

| Construction | What is referred to | Revision |
|---|---|---|
| parametric | a scene object's engineering geometry | the content key of its kind and parameters |
| imported | a file | the checksum the reference records |
| procedural | a generated representation (a seeded RVE) or a unit cell | the representation's revision |
| unit-cell assembly | a lower-level cell, with the number of cells in three directions | the cell's revision |
| spatial assignment | regions with their own extent and material | the architecture's own |
| Boolean construction | an operation and its operands | recorded only |

Resonant has no solid Boolean operations. A Boolean construction is recorded
with its operands, and the validation says that the resulting solid is not
computed. A wave-structure unit cell is named, not looked up: the
wave-structure analyses resolve it (`METAMATERIAL_ARCHITECTURE.md`).

## Architectural families (REQ-CHAT-20261128-097)

A family is a reusable starting point for the internal geometry of a material
(`matter/Families`, RES-FAM-035..038). It is geometry: each family says which
points of its cubic cell are solid, and everything else follows from that.

| Family | Topology | Parameters | Relative density | Behaviour |
|---|---|---|---|---|
| cubic | struts along the cell edges | cell size, strut diameter | exact: 3 pi (r/a)^2 - 8 sqrt(2) (r/a)^3 | along an edge stretch-dominated, in shear bending-dominated |
| octet-truss | struts between face-centred-cubic neighbours | the same | first order: 12 sqrt(2) pi (r/a)^2; counted on the cell | stretch-dominated |
| tetrahedral | struts with the connectivity of diamond | the same | first order: 4 sqrt(3) pi (r/a)^2; counted | bending-dominated |
| gyroid, diamond, primitive | a sheet about a triply periodic level set | cell size, wall thickness | first order: 3.0915, 3.8378, 2.3451 t/a; counted | stretch-dominated |
| closed-cell-cubic | walls on the cell faces | the same | exact: 1 - (1 - t/a)^3 | stretch-dominated |
| custom-implicit | solid where a sampled field is below a level | cell size, the samples | counted on the samples | not stated |

- **Counting.** Where the closed form is not exact, the relative density is
  counted on a low-discrepancy sequence of points of the cell, with the
  count's own error. A regular grid would be biased for struts and walls that
  lie along the cell's axes.
- **First-order forms overestimate.** They count the volume where struts meet
  several times: by 9 % for an octet lattice with a strut diameter of 6 % of
  the cell, and by 17 % at 12 %. Design values use the count.
- **Relations.** Each family lists its own relations (relative stiffness or
  conductivity against relative density), with the direction, the validity and
  the source. They are not interchangeable: a sheet lattice conducts about
  twice as well as a strut lattice of the same density. A family without a
  defensible relation states none.
- **Hybrids and gradings.** Several families in one cell give their union. A
  parameter may vary from cell to cell, and the density of each cell follows.
- **To an RVE.** A cell is written as a voxel RVE of the multiscale model,
  where the derivations homogenize it (`../physics/RVE_HOMOGENIZATION.md`). A
  voxel model has its own resolution: the report states the density the voxels
  actually have.

A feature that names a family takes its fraction from the family (basis
`family`), and the `families` evaluation compares it with a stated one.

**Composites.** A unidirectional lamina is estimated from its fibre and
matrix: the rule of mixtures for E1 and nu12, Halpin–Tsai for E2, G12 and for
E1 of discontinuous fibres. The `lamina` evaluation reads the two constituents
of a region's composition from the library and returns the in-plane
orthotropic set, marked `estimated`. The 1 axis is the fibre direction: the
layer's in-plane angle turns it in lamination theory. Particle composites use
the estimators with bounds (`matter/Mixing`); laminates are stacks.

**Declared functions.** The `functions` evaluation says of each declared
function whether it is measurable (a target, and an analysis that gives the
metric), stated (a target nothing here measures: acoustic absorption has no
analysis of a stack), an intent, or only a label. The validation warns about
labels. No performance is inferred from a function's name.

## Graded and anisotropic fields (REQ-CHAT-20261128-098)

**Grading functions** (`matter/PropertyField`, RES-FAM-039). A property field
is a function of the normalized position s along its axis:

| Kind | Definition |
|---|---|
| constant, linear, power-law, exponential, table | as before (RES-FAM-007) |
| polynomial | c0 + c1 s + c2 s^2 + ... |
| steps | layered grading: piecewise constant from each start |
| expression | a user-defined function of s: `50 * exp(s)` |
| combined | the sum or the product of several fields |

With the measure `distance`, s is replaced by the normalized distance from the
nearest end of the axis: 0 at both surfaces and 1 in the middle. A profile
then follows the boundary of its region (a skin and a core).

Means in parallel and in series are integrated piece by piece between jumps
and kinks. Every stack analysis reads these fields as it read the others.
Radial and directional gradings of tensors are the frames of the material
fields (`MATERIAL_FIELDS.md`).

What can be graded: density, stiffness, conductivities, permittivity,
permeability, the loss factor, the porosity (`microstructure.porosity`),
constituent fractions (`fraction:<constituent>`) and the material orientation
(`orientation.angle`, the in-plane turn through a layer, in rad).

**Anisotropy** (`materials/TensorAnalysis`, RES-FAM-040):
- principal values and directions of a symmetric tensor;
- rotation of second-order tensors and of the 6x6 stiffness;
- the symmetry class of a stiffness in its own basis, from isotropic (2
  constants) to triclinic (21). A material turned away from the basis shows
  less symmetry there, and the result says that its axes are not searched for.

The `anisotropy` evaluation reports a region in the stack's frame. An
orientation field makes a layer helicoidal: turned by half a turn, an
orthotropic ply becomes isotropic in its plane, with the moduli of the
laminate invariants.

**Consistency** (RES-FAM-041). A refusal states the numerical finding and its
physical meaning:

```text
the stiffness has the eigenvalue -3.5e+11 Pa for the strain mode (0.5774, 0.5774, 0.5774, 0, 0, 0):
that strain would store no or negative energy, so the material would deform without resistance
```

Checked: tensor symmetry and positive definiteness; in-plane elastic
constants; the physical range of a field's property; a field's unit against
the property's dimension; orientations; and continuity where a field requires
it. Nothing is repaired.

## How interfaces respond (REQ-CHAT-20261128-099)

The analysis `interface-response` loads a stack through its thickness with a
uniform normal and shear stress, layers and interfaces in series
(`mechanics/InterfaceResponse`, RES-MECH-023, RES-FAM-042):

| Interface model | In the series model |
|---|---|
| perfect, perfect bonding | no displacement jump (an explicit idealization) |
| finite stiffness | a spring layer: jumps sigma / k_n and tau / k_s |
| sliding | carries pressure, no shear: the stack carries no shear |
| frictional contact | no tension; shear up to mu p: sticking below, slipping above |
| cohesive zone | bonded; the initiation index (max(sigma, 0) / N)^2 + (tau / S)^2 is reported, nothing evolves |
| interfacial damping | the loss factor of a finite-stiffness interface: k (1 + i eta) |

What it reports:
- the series stiffness beside the same stack with every interface perfect, as
  a ratio, and in words when the interfaces are not perfect bonds;
- at each interface, the displacement jump, the stored energy, the energy
  dissipated per cycle and its share of the stack's stored energy;
- the loss factor from the complex series compliance, with its first-order
  form (the strain-energy method) for comparison;
- the contact state under the stated stresses;
- each interface parameter with its provenance and uncertainty, and the
  uncertainty of the stack's stiffness that follows from the interfaces';
- the stored energy of an interface over its adhesion energy, when one is
  stated.

It is one-dimensional. Edge effects, bending and non-uniform contact pressure
are the three-dimensional solid's (`layered-solid`,
`../mechanics/LAYERED_SOLIDS.md`), which reports tractions, states and
initiation indices point by point. Thermal and electrical contact resistances
are solved by the `thermal`, `electrical` and `layered-solid-thermal`
analyses, with their temperature and potential jumps
(`INTERFACE_ENGINEERING.md`). The 3D material view draws each interface with
its models.

An analysis that does not represent a further model of an interface says so:
the modal analyses warn that they do not include an interface's damping.

## Explicit microstructure (REQ-CHAT-20261128-100)

The `microstructure` evaluation resolves the internal geometry of a feature
or a region directly, as a voxel model, and says what that model resolves
(`multiscale/Resolution`, `coupling/MatterMicrostructure`; RES-MSC-018,
RES-FAM-043).

| Reported | Meaning |
|---|---|
| resolved dimensions | the size of the cell the voxels fill |
| mesh resolution | the voxel edges |
| phase thickness | the mean, over a phase's voxels, of the shortest chord through each voxel; also in voxels |
| under-resolved share | the share of a phase's voxels thinner than the requirement |
| interfaces | the pairs of phases in contact, with the area of voxel faces between them |
| nominal feature | the feature's smallest stated dimension, in voxels |
| local fields | on request: per phase the mean gradient and flux of steady conduction, the largest flux, where and in which phase |
| limitations | what a voxel model cannot show |

A phase is resolved when it is at least four voxels thick (the number is an
option and is stated in the report). A model with a thinner phase is
**under-resolved**: the report says so, names the phase, and its local fields
carry the warning. It is never called resolved.

```text
core-lattice, cubic, struts 0.8 mm in a 4 mm cell
  10 voxels per cell:  2.0 voxels across a strut   -> not resolved
  40 voxels per cell:  8.0 voxels across a strut   -> resolved; flux concentrated in the struts
```

Local fields are sampled per voxel and are piecewise trilinear. The field
inside a conducting sphere lies above the exact value and approaches it as the
voxels shrink: 14 % above with 6 voxels across the sphere, 4 % with 18. A peak
at a re-entrant corner does not converge.

An empty phase has no conductivity: state `voidConductivity` (still air:
0.026 W/(m K)), or the solve is refused. Layered bodies are resolved in three
dimensions by the `layered-solid` analyses, with their own mesh.

## Effective properties of a cell (REQ-CHAT-20261128-101)

The `homogenize` evaluation replaces the geometry of a feature's or a
region's cell by an effective property (RES-FAM-044). Its result is marked
homogenized and holds nothing inside the cell.

| Property | Method | Result |
|---|---|---|
| elastic | the derivation `rve.elastic-stiffness`: six unit strains on the periodic voxel cell, trilinear finite elements (`mechanics/ElasticHomogenization`, RES-MECH-024, RES-MSC-019) | the 6x6 stiffness, its symmetry class, engineering constants, the isotropic (Hill) average, density, long-wavelength wave speeds and impedances |
| thermal | the potential homogenization of the same cell (RES-MSC-006) | the conductivity tensor and its principal values |
| electrical conductivity, static permittivity | the multiscale derivations of a stored RVE | tensors |

- **Tensors stay tensors.** A laminate comes out transversely isotropic with
  five constants, a cubic cell cubic with three. A scalar is a named component
  or the isotropic average, with the warning that it discards the anisotropy.
- **Reference.** A laminate's effective stiffness is the exact Backus average;
  the solver matches it to 1e-6.
- **Reliability is stated:** the resolution of the voxel model, the change
  with the voxel size (generated RVEs), the energy consistency, and, with an
  empty phase, the change when its stated small stiffness is ten times larger.
- **A family's relation beside the computed value.** For the cubic lattice
  with struts of a quarter of the cell, E / Es along an edge is computed within
  a third of the first-order relation rho / 3: the struts are not slender.
- **Waves are quasi-static.** The speeds follow from the stiffness and the
  density. They hold for wavelengths much longer than the cell and far below
  its first resonance; the scale-separation report decides.

Not provided: effective magnetic permeability, and dynamic effective
properties of an explicit cell.

## Validity and the multiscale transfer (REQ-CHAT-20261128-102)

**Is the homogenized description valid here?** The `scale-separation`
evaluation holds each ratio against stated thresholds
(`matter/ScaleSeparation`, RES-FAM-045):

| Criterion | Ratio | Satisfied | Violated | When violated |
|---|---|---|---|---|
| wavelength | lambda / a | 10 and above | below 4 | the wave resolves the cell (first Bragg condition at lambda = 2a) |
| component | L / a | 10 and above | below 4 | too few cells for a representative interior |
| resonance | f / f_res | up to 0.3 | above 0.7 | effective properties depend on frequency and may change sign |
| grading | L_g / a | 10 and above | below 3 | the properties change over one cell |
| contrast | max / min | up to 100 | (marginal above) | connectivity sets the property; sensitive to resolution |
| anisotropy | max / min | information | | a scalar would discard it |
| periodicity | | periodic | (marginal otherwise) | defects and localized modes are not in the cell |

Between the two thresholds a criterion is marginal. A missing input makes its
criterion not assessed, and the validity not established. The thresholds are
conventions, printed with each result. What they mean in numbers: for a
steel-epoxy layered cell the quasi-static wave speed is 1.2 % off the exact
Bloch wave at lambda / a = 10, 3.7 % at 6, 10 % at 4 and 38 % at 3, the error
growing as (a / lambda)^2 (`MatterValidation.*`, `ARCHITECTED_MATTER_VALIDATION.md`).

**How much does a finite number of cells matter?** The `finite-cells`
evaluation solves N x N x N cells under the uniform-gradient and the
uniform-flux boundary conditions. The finite block conducts between the two,
whatever surrounds it; the gap closes as the count grows.

**The transfer** (`transfer`, `transfers`; RES-FAM-046):

```text
1 feature "pores": closed cubic cells, 50 um, in the top coat      a detailed model
2-3 homogenize (thermal)        -> conductivity tensor               solved and derived
4 scale-separation              -> marginal: six cells across        validity where it is used
5 transfer -> DeriveArchitectureRevision                             a computed, homogenized field
                                                                     of the region, in a new revision
6 layered-solid-thermal reads the field                              the component analysis
7 microstructure with the gradient found in the coat                 back to the cell: local flux
```

- The plan changes nothing. It is accepted by deriving a revision; the source
  architecture keeps its own content.
- The transfer record keeps the mapping: source, method, the key of the
  detailed model, region, fields, validity, reliability.
- A changed detailed model makes the transfer stale (`transfers`).
- An invalid homogenization is not transferred unless that is accepted
  explicitly.
- Inside a region that holds an effective description nothing local is known.
  Step 7 is the way back.

See also [MANUFACTURING_AWARENESS.md](MANUFACTURING_AWARENESS.md): process descriptions,
the manufacturability report and the process-induced state (REQ-CHAT-20261128-103, -104).

## Architecture as a design variable (REQ-CHAT-20261128-105)

The optimizer's `matter` adapter designs the internal geometry
(`coupling/MatterAdapter`, RES-FAM-050).

| Variable | Binding |
|---|---|
| a feature's cell size, strut diameter, wall thickness, radius | `matter/feature/<id>/dimension/<key>` |
| the solid fraction of a feature of a family | `matter/feature/<id>/relativeDensity` |
| the unit-cell topology (the family, among stated choices) | `matter/feature/<id>/family` |
| the fraction of one of a region's two constituents | `matter/region/<id>/fraction/<constituent>` |
| layer thickness, angle, electrode coverage; material; interface parameters; grading exponent | as before |

| Quantity | From |
|---|---|
| `cell.<feature>.relativeDensity` | the family's geometry (exact closed form, or counted) |
| `cell.<feature>.E1`, `.E2`, `.E3`, `.G12`, `.density` | the elastic homogenization of the voxelized cell |
| `cell.<feature>.k11`, `.k22`, `.k33` | the potential homogenization of the same cell |
| `manufacturing.violations`, `.unassessed`, `.feasible` | the manufacturability report of the internal geometry and the layers |
| the stack analyses' metrics | as before |

- **Partly filled voxels.** In a design search the cell is homogenized with
  the voxels cut by a strut or a wall partly filled, in 32 levels. A property
  then follows a dimension continuously. With whole voxels it changes in steps
  of one voxel, and a search stalls on the plateaus.
- **Not converged, and said so.** At the coarse resolution a search can
  afford, the cell's values rank designs; the evaluation warns when the voxel
  model does not resolve the feature. A design is confirmed by the
  `homogenize` and `microstructure` evaluations at a resolution that does.
- **Manufacturing** is required of every problem (mode `constrain`), now
  including the internal geometry: a strut below the process minimum is a
  violation. Questions the process descriptions do not answer are counted,
  and a design with any is not feasible.
- **Inverse design.** A target on an effective property is a constraint, the
  least material the objective: "the lightest cubic cell of 2 GPa along its
  struts". The result is the prediction of the search that was run. It is not
  a global optimum and not a validated design.
- **Robust runs.** The dimensional tolerance a process states makes a
  feature's strut or wall an uncertain parameter (`featureTolerances`).

Not design variables: the placement of defects, and cell topology beyond the
choice of a family.

## Multiphysics: what is coupled and what is not (REQ-CHAT-20261128-106)

The `multiphysics` evaluation lists every behaviour with the analysis that
gives it and, for a stack, whether that analysis accepts it (RES-FAM-051).

| Group | Available from an architecture | Not from an architecture |
|---|---|---|
| Structural | stiffness, stresses and failure indices, deformation, strain fields, Euler buckling of the stack, modes, harmonic response of the piezoelectric analyses, natural frequency and loss factor for isolation | local and post-buckling; a transmissibility curve; general transients |
| Thermal | conduction, temperature profile with interface jumps, expansion and mismatch stress of a uniform temperature change, contact resistance, heat capacity per area | latent heat (the material-state studies) |
| Acoustic and wave | normal-incidence transmission at interfaces; long-wavelength speeds of a homogenized cell | resonant inclusions, localization, dispersion, focusing: the wave-structure analyses |
| Electrical | series resistance, capacitance, leakage; the field concentration in a cell of insulating phases | charge distributions |
| Energy transformation | layered piezoelectric conversion | piezoelectric cellular structures; thermoelectric and acoustic harvesting: conversion stages |
| Coupled | piezoelectric (two-way); thermomechanical (one-way, uniform temperature change) | acoustic-structural interaction |

- **Coupled** means both domains are solved together. **One-way** means one
  drives the other. Everything else is analyzed independently, and the
  conduction analysis's temperature field is not passed to the mechanics.
- A perfectly bonded laminate carries the mismatch stress; a compliant or
  sliding interface does not relax it in this model.

## Known limitations

These are also listed in ADR-000228 and `IMPLEMENTATION_STATUS.md`.

**Structures:**
- Layered bodies are analyzed in three dimensions by the `layered-solid`
  analyses (REQ-CHAT-20261128-004, `../mechanics/LAYERED_SOLIDS.md`). The
  surface may be flat, cylindrical, spherical or a surface of revolution (a
  bell's profile), with explicit interfaces. They are linear, without damage
  evolution or contact in debonded regions. A cohesive zone, a segmented layer
  and an in-plane orthotropic set are refused there.
- Piezoelectric conversion is a lumped single-mode cantilever model. The
  coupled engine's piezoelectric coupling stays planned.

**Physics not modeled:**
- thermoelectric, magnetostrictive, photovoltaic, triboelectric, induction and
  chemical conversion;
- finite-stiffness, cohesive (beyond a bonded criterion), frictional,
  diffusive, reactive and charge-transfer interfaces (recorded and refused).

**Fields and anisotropy:**
- Fields vary along one axis.
- Anisotropy is used by lamination theory and through-thickness conduction
  only.

**Features:**
- Features are records with geometry. No stack analysis resolves them: an
  analysis uses the host region's material or composition.
- A network's relative density and a feature's effect on a property are not
  derived here (the architectural families and the RVE derivations do that).
- A feature's position and the overlap of bodies are not checked.

**Not delivered:**
- microstructure generation beyond the multiscale RVEs;
- CAD export of architectures;
- a 3D viewport rendering of fields;
- machine-learned discovery.
