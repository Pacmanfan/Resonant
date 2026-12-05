# Functionally Architected Matter

**Owner of:** `RES-FAM-001..055`
**Source:** REQ-CHAT-20261127-001 (the foundational architecture prompt "Functionally Architected Matter and Emergent Physical Systems")
**Refines:** `multiscale.md` RES-MSC-001..014 (lineage, homogenization), `metamaterials.md` RES-META-001..012 (effective properties), `coupled_engine.md` RES-CEME-001..016 (physical systems), `material_state.md` RES-DMS-001..014, `optimization.md` RES-OPT-001..025, `laboratory.md` RES-LAB-001..018, `accounting.md` RES-ACC-001..016
**Decisions:** ADR-000228 (builds on ADR-000220, ADR-000224, ADR-000225, ADR-000226, ADR-000227); ADR-000243 (architected-material engineering); ADR-000315 (the internal architecture through the visualization engine)
**Documents:** `docs/materials/ARCHITECTED_MATTER.md`, `docs/materials/ARCHITECTED_MATTER_AUDIT.md`, `docs/materials/INTERFACE_ENGINEERING.md`, `docs/materials/ARCHITECTED_MATTER_INTEGRATION.md`, `docs/materials/MANUFACTURING_AWARENESS.md`, `docs/materials/SOLVER_CAPABILITY_MATRIX.md`, `docs/materials/ARCHITECTED_MATTER_VALIDATION.md`, `docs/materials/ARCHITECTED_MATTER_ROADMAP.md`, `docs/materials/ARCHITECTED_MATTER_WORKSPACE.md`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

The organization of matter is a design variable. An architecture says how the
matter of one or more scene objects is organized; the solvers predict what that
organization does. Nothing here replaces the material library, the scene, the
multiscale lineage, the coupled engine, the optimizer or the laboratory.

### RES-FAM-001 — Audit and reuse

The architecture builds on the existing material library, scene objects,
multiscale representations and lineage, effective materials, the coupled engine,
material-state studies, the optimizer, the laboratory and accounting. It creates
no second material, geometry, solver, optimization or experiment infrastructure,
and projects without an architecture are unchanged.
*Verification:* `docs/materials/ARCHITECTED_MATTER_AUDIT.md`; `tools/check_layering.py`; `MatterArchitecture.ProjectsWithoutAnArchitectureAreUnchanged`.

### RES-FAM-002 — The canonical architecture

An architecture is a hierarchical record. It holds:
- its objects (scene objects);
- functional regions;
- layer stacks of ordered layers;
- interfaces between regions;
- property fields;
- intended functions and transformation pathways;
- the adaptive class and states;
- the manufacturing processes, constraints and records;
- provenance.

Each element has a stable identity, units are SI, and coordinate frames are
named. Validation reports dangling references, fractions that do not sum to one,
non-positive thicknesses, and interfaces between regions that do not touch. The
architecture is serialized to the project extension `matter` and reloads without
loss, and its revision is a content fingerprint.
*Verification:* `MatterArchitecture.*`.

### RES-FAM-003 — Composition and phases

A region's composition lists its constituents:
- each constituent is a library material, or a named substance with a
  formula and a material class;
- each has a fraction (volume, mass or atomic) with its uncertainty.

Its phases have:
- an identity, a material, a fraction and a spatial distribution;
- the conditions (temperature, pressure, field) under which they are stable;
- optionally, a link to a material-state study.

Atomic-level composition is never required. A bulk material is a valid
composition of one constituent.
*Verification:* `MatterArchitecture.CompositionPhasesAndMicrostructure`.

### RES-FAM-004 — Microstructure, orientation and anisotropy

A region may describe its microstructure:
- crystal structure and lattice parameters;
- grain size and its distribution, texture, porosity;
- defects, inclusions and domains;
- a link to a multiscale representation.

The microstructure is recorded with its provenance. A property that depends on
it comes from a derivation, a measurement or a stated source, never from a
lookup. A region may carry an orientation (Euler angles in its stack's frame),
and anisotropic property sets:
- orthotropic elastic constants;
- principal conductivities;
- piezoelectric coefficients, with their poling direction.

Solvers that cannot use anisotropy refuse such regions.
*Verification:* `MatterArchitecture.CompositionPhasesAndMicrostructure`, `MatterAnalyses.OrientationRotatesTheProperties`.

### RES-FAM-005 — Functional regions

A functional region is bound to a scene object. It occupies the whole object, a
layer of a stack, or a sub-volume in the object's frame. It names:
- its role and the material source: a library material, an effective
  material derived from its composition, or a graded field;
- composition, phases, microstructure, orientation and anisotropic
  properties;
- operating conditions and the manufacturing process;
- property uncertainty and intended functions.

A single object may hold several regions.
*Verification:* `MatterArchitecture.AMultimaterialStructureWithRegions`.

### RES-FAM-006 — Layer stacks and patterns

A stack lies on an object along a named axis of its frame. Its layers are
ordered, and each has a region, a thickness and an in-plane orientation. Each
pair of consecutive layers has an interface (perfect only when declared). A
layer may be patterned: uniform, segmented (electrodes with their coverage and
gaps), periodic (period and fill) or with inclusions. A solver uses a pattern
only where it has a model for it, and refuses it otherwise.
*Verification:* `MatterArchitecture.StacksLayersAndPatterns`, `MatterAnalyses.UnsupportedFeaturesAreRefused`.

### RES-FAM-007 — Spatial property fields

A property may vary in space along an axis of a frame:
- constant, linear, power-law, exponential or tabulated;
- with its unit and its bounds;
- marked idealized (a mathematical distribution) or realizable (measured or
  manufactured, with the process).

Fields are evaluated, averaged in series and in parallel, and discretized into
sublayers with the error of the discretization.
*Verification:* `MatterFields.*`.

### RES-FAM-008 — Property classes and effective properties

Properties are distinguished as:
- intrinsic (a constituent);
- interface;
- effective (a combination, with its method);
- geometry-dependent;
- frequency-, temperature- or state-dependent.

An effective property of a composition is given only by a method that applies
(Voigt, Reuss and Hill; Hashin–Shtrikman bounds; Maxwell Garnett for dilute
inclusions; Gibson–Ashby scaling for cellular solids), together with the
rigorous bounds, the method's validity and its assumptions. An unqualified
average is never given. Missing constituent properties are reported, never
substituted.
*Verification:* `MatterMixing.*`.

### RES-FAM-009 — Interfaces

An interface joins two regions. Its models are:
- perfect bonding;
- finite stiffness (normal and shear);
- cohesive zone (strength, fracture energy);
- frictional contact;
- thermal contact resistance;
- electrical contact resistance;
- dielectric, charge-transfer, diffusive or reactive interfaces.

Each parameter has a unit, a provenance and an uncertainty. An interface may also
record:
- its adhesion energy and residual stress;
- its defects and chemical compatibility;
- its preparation.

Derived quantities are reported with the formula they come from:
- normal-incidence acoustic transmission across the interface;
- the thermal-mismatch stress and curvature of the joined layers;
- the temperature jump under a heat flux.

No interface is assumed perfect: one without a model is reported as undefined.
*Verification:* `MatterInterfaces.*`.

### RES-FAM-010 — Solver capability declarations

Every analysis that consumes architectures declares:
- the physics, material models and interface models it supports;
- its dimensionality, scales and couplings;
- its nonlinearities and numerical limitations;
- its inputs and outputs.

An architecture is checked against the declaration before it is run. What the
analysis cannot represent is refused with the reason, never silently dropped
or approximated. A field that can be expressed in a solver's input does not
imply that the solver supports it.
*Verification:* `MatterAnalyses.UnsupportedFeaturesAreRefused`; `docs/materials/SOLVER_CAPABILITY_MATRIX.md`.

### RES-FAM-011 — Physical analyses of stacks

A stack is analyzed by:
- **classical lamination theory:** the extension, coupling and bending
  matrices, effective in-plane moduli, the neutral surface, reduced bending
  stiffness, and thermal curvature and ply stresses;
- **through-thickness conduction:** series resistances with contact
  resistances, effective conductivities, the temperature profile with its jumps;
- **through-thickness electrical analysis:** series resistance with contact
  resistances, and the dielectric capacitance;
- **the layered electromagnetic solver:** reflection, transmission and
  absorption against frequency;
- **plate and beam modes:** the modes of the coated and of the bare structure.

Each result carries its assumptions and validity, and a change of architecture
changes the prediction as the physics says.
*Verification:* `MatterAnalyses.*`, `MatterMechanics.*`.

### RES-FAM-012 — Energy transformation pathways

A function may declare a pathway of stages, each with:
- the input and output domains;
- the mechanism and the regions it acts in.

Each stage is matched to an implemented model, or reported as not modeled. An
evaluated stage reports:
- input, useful output, stored energy and dissipated power;
- conversion efficiency;
- uncertainty and operating conditions.

Its balance is checked by the accounting framework. A chain's efficiency is
given only when every stage is evaluated. Resonance is one mechanism among
others, and no stage may create energy.
*Verification:* `MatterPathways.*`.

### RES-FAM-013 — Coupled-engine integration

A stack becomes a physical system of the coupled engine:
- a layered slab with one region per layer, bound to the stack's object;
- graded layers as sublayers with constant laws carrying the field's values;
- effective properties as laws carrying the method;
- thermal contact resistances on the thermal participant's interfaces.

The engine runs it. Features the engine cannot represent are refused.
*Verification:* `MatterCoupling.*`.

### RES-FAM-014 — Inverse design

The optimizer's architecture adapter exposes design variables:
- layer thicknesses and material choices per region;
- interface parameters, in-plane orientations, electrode coverage.

Its quantities come from the stack analyses (stiffness, mass, frequencies,
thermal resistance, harvested power, absorption) and from the manufacturing
check. An architecture that cannot be manufactured is rejected or constrained,
by choice. Several objectives give a Pareto set whose trade-offs are reported,
and an optimized architecture is marked not validated.
*Verification:* `MatterOptimization.*`.

### RES-FAM-015 — Manufacturing awareness

Each region names its process (additive, deposition, lamination, bonding,
sintering, machining and others). The architecture states each process's
constraints:
- minimum and maximum layer thickness and minimum feature size;
- process temperature and compatible material classes;
- roughness and residual-stress limits.

The check reports violations, unassessable items (a missing limit) and the
thermal-mismatch stress built in at the process temperature. Manufacturing
records keep:
- batch, composition, process and parameters;
- deposition conditions and heat treatment;
- layer sequence, interface preparation and post-processing;
- inspections and measured properties (linked to laboratory datasets).

A theoretical architecture is never presented as manufacturable.
*Verification:* `MatterManufacturing.*`.

### RES-FAM-016 — Adaptive architectures and material state

An architecture has a class:
- static;
- passive adaptive;
- externally controlled (naming the control input);
- actively reconfigurable.

It names its states, each with the operating condition it holds in and an
optional material-state study. Reversibility is declared, never assumed.
*Verification:* `MatterArchitecture.AdaptiveClassesAndStates`.

### RES-FAM-017 — Exploration and evidence

**Direction B (an existing architecture: what can it do).** The exploration
lists:
- the applicable analyses and the implemented pathways;
- the missing properties;
- the risks, each computed with its numbers:
  - thermal-expansion mismatch stress against the interface strength;
  - a transduction layer near the neutral surface;
  - dielectric loss;
  - electrical leakage or short paths;
  - delamination;
  - manufacturing incompatibility.

**Direction A (a desired transformation).** The mechanisms between the input
and output domains are listed with:
- their implementation status;
- the properties they need;
- which regions and library materials have them.

In both directions, findings (from records and computations) are kept apart
from hypotheses, which are marked. The result is deterministic and changes
nothing.
*Verification:* `MatterExploration.*`.

### RES-FAM-018 — Experimental integration

An architecture can be a laboratory model link, with its revision. A laboratory
model predicts stack metrics, so that measurements calibrate layer and interface
parameters (validated on independent data by the laboratory's rules).
Manufacturing records reference measured datasets.
*Verification:* `MatterCoupling.InterfaceResistanceCalibratedFromMeasurements`.

### RES-FAM-019 — Services, clients, panel and examples

The MatterService provides:
- architectures and their validation;
- capabilities and compatibility checks;
- analyses and effective properties;
- interfaces and manufacturing checks;
- exploration, mechanisms and pathways;
- physical systems, comparisons of alternatives, manufacturing records and
  reports.

It is available through the automation API, Python and MCP. The Matter panel
shows regions, the layer stack (labelled as an idealized model, to scale in
thickness), interfaces, analyses, manufacturability and exploration. Each view
states whether it shows data, a computed result, an idealized model or a
schematic. Examples cover the benchmark architectures.
*Verification:* `MatterServices.*`, `python/tests/test_matter_api.py`, `MatterPanelTest.*`, `MatterExamples.*`.

### RES-FAM-020 — Benchmarks

The benchmarks are:
- a homogeneous material, a multilayer, a graded material and a
  multimaterial 3D structure, with orientation, interfaces and provenance,
  each surviving a round trip;
- the laminate against closed forms: the bilayer bending stiffness, the
  Timoshenko bimetal curvature, and cross-ply moduli;
- the series thermal resistance with a contact resistance, and the
  logarithmic formula of a linearly graded conductivity;
- the power-law graded plate against its integrals;
- the coated cantilever against the Euler–Bernoulli frequency;
- the piezoelectric unimorph:
  - the short- and open-circuit frequencies;
  - the optimum load;
  - the energy balance;
  - the in-plane orientation of an anisotropic film;
- an optimization variable that moves a result in the expected direction,
  competing objectives kept apart, and an infeasible architecture identified.

**Scientific validation (Part XV, REQ-CHAT-20261128-113).** Every item of the
geometry, material, multiscale, interface, manufacturing, experimental and
visualization validation is mapped to its test and to the independent
reference its expectation is computed from; a round trip or a comparison of
the code with itself is called structural, and a check weaker than a
benchmark is stated as such. Added benchmarks: the 6 x 6 stiffness rotation
against the fourth-order transformation, its invariants and the closed-form
off-axis modulus; an off-axis ply's transformed reduced stiffness; the
two-phase Hashin-Shtrikman bulk and shear bounds; Levin's exact relation for
the thermal expansion of two phases (Turner's estimate is its uniform-strain
end, and the estimate's bounds are that range); Hashin's composite cylinders
for the lamina's shear modulus; the exact Bloch wave of a layered cell
against the quasi-static homogenized one, the error growing as (a/lambda)^2,
measured at the scale-separation thresholds; contact resistances in series
through a stack; the calibration's least-squares estimate and validation
residuals in closed form. An interface model without a parameter it declares is
refused by every analysis with the parameter named.
*Verification:* `docs/materials/ARCHITECTED_MATTER_VALIDATION.md`; `MatterValidation.*` (`tests/core/test_matter_validation.cpp`).

### RES-FAM-021 — Tensor-valued material fields

A region's density, elastic stiffness, thermal and electrical conductivity,
permittivity, piezoelectric coupling or magnetic permeability may vary in
space as a material field. Each field states:
- its coordinate system (Cartesian, cylindrical, spherical);
- its tensor representation and the basis of its components;
- its form and its source (analytic, measured, imported, computed).

Analytic fields blend two tensors along a coordinate. Sampled fields
interpolate convexly within their support and are never extrapolated.
Invalid tensors are refused. The three-dimensional analyses read the fields
element by element; an analysis that does not read them refuses the stack
with the reason.
*Verification:* `MaterialFields.*`, `MatterAnalyses.MaterialFieldsReachTheThreeDimensionalSolidAndOnlyIt`.

### RES-FAM-022 — Manufacturing constraints: substrates, aspect ratios, tolerances, margins

Besides layer thickness, feature size, material classes, process temperature,
size and residual stress, the manufacturing check reports what follows, from
the processes' stated values only:
- **Substrate:** a process applied onto a layer whose material class it does
  not take (`substrateClasses`, checked against the layer below; a missing
  class is not assessed).
- **Aspect ratio:** a feature taller than the process allows for its width,
  for sub-volume regions and for patterned lines and gaps (`maxAspectRatio`).
- **Tolerance:** a stated thickness tolerance tighter than the process's
  repeatability (the relative standard deviation of what it makes). This is a
  violation: the tolerance cannot be met.

It also gives the built-in stress's margins: the smallest limit / |stress|
against the processes' limits and against the cohesive interfaces' strength.
It lists each layer's process tolerance, with its source.
*Verification:* `MatterManufacturing.SubstrateAspectRatioAndTheMarginsOfTheBuiltInStress`, `MatterManufacturing.ThicknessFeatureMaterialAndSequenceViolations`, `MatterManufacturing.TheTolerancesOfAStackAreTheProcessesStatedRepeatability`.

### RES-FAM-023 — Manufacturing-aware multi-objective design

The architecture adapter never relaxes the stated manufacturing constraints
silently. In the default mode `constrain`, it requires that a design break
none of them (RES-OPT-026): an infeasible design is evaluated and kept, marked
infeasible, and is never on the Pareto front. Mode `reject` makes it an invalid
design. Mode `report` evaluates without enforcing, and the adapter and every
violating evaluation say so. `ignore` is refused.

The adapter offers as quantities:
- the stack analyses' metrics: conversion efficiency, stiffness, mass, thermal
  and electrical performance, interface failure indices;
- manufacturing feasibility, its violations and the built-in stress's margins.

A power-law material field's exponent is a design variable. The processes'
repeatability gives the uncertain thicknesses of robust optimization. The
Pareto front and every candidate are saved and reloaded with the run.
*Verification:* `MatterOptimization.*`.

### RES-FAM-024 — The three-dimensional piezoelectric harvester of a stack

The analysis `piezoelectric-solid` solves a stack as the three-dimensional
piezoelectric continuum:
- electrodes on both faces of each piezoelectric layer, driving one resistive
  load in parallel;
- a harmonic base excitation along the stack's normal.

It reports the load power, the conversion efficiency, the input and damping
power, the voltage, the capacitance, the short- and open-circuit frequencies,
the coupling k² and the energy-balance residual.

Its piezoelectric constants are the region's tensor material fields
(piezoelectric.e, electromagnetic.permittivity as eps^S, mechanical.stiffness
as c^E). A piezoelectric region without them is refused with what is missing,
and a graded piezoelectric layer is refused. Without a stated loss it warns
that the efficiency is 1 by construction.
*Verification:* `MatterPiezoelectricSolid.*`; `MatterPanelTest.TheThreeDimensionalHarvesterIsOfferedAndSaysWhatItNeeds`.

### RES-FAM-025 — Three-dimensional material visualization

A stack's material view is drawn on the body the 3D analyses solve. It shows:
- each region's closed surface;
- layer boundaries;
- each declared interface with its models;
- material directions (oriented layers, tensor conductivities);
- one field on the surface: density, modulus, conductivity, von Mises stress,
  equivalent strain, strain-energy density, displacement, temperature or the
  piezoelectric electric field.

Every field states its unit, range, solver and sampling: per element, drawn
flat on each element, or per node. Nothing is interpolated beyond the
solver's resolution. A field no solver here computes for a stack (the
magnetic field) is refused with the reason. Each layer of the view is
switched on its own. The view is available through the service
(`GetMaterialView`) and in the Matter panel's 3D View tab.
*Verification:* `MatterVisualization.*`; `MatterPanelTest.TheThreeDimensionalViewShowsAFieldWithItsUnitRangeAndSampling`; `MatterApiTests.test_the_material_view_and_cad_export`.

### RES-FAM-026 — CAD export of a stack

A stack's regions export as closed solids:
- STEP (ISO 10303-21, AP214): one product per region, each a faceted B-rep
  with planar triangular faces, in metres;
- ASCII STL: one solid per region.

Region boundaries survive as the solids' own surfaces. The export states
what does not survive: materials, fields, anisotropy, interfaces and their
models, processes, functions, colours and exact curvature.
*Verification:* `MatterVisualization.StepAndStlCarryClosedNamedSolids`, `MatterVisualization.TheServiceExportsTheStacksRegionsAsSolids`; `MatterPanelTest.TheStackExportsAsStepAndStlSolids`.

### RES-FAM-027 — The Matter editor

The Matter panel edits an architecture's regions (the library material they
refer to, class, process), layer stacks, interface parameters, material
fields, function assignments and manufacturing processes.

Each Apply is one revision: undoable, in the audit trail, and described by
its changes. Applying nothing changes nothing. A library material is never
changed. A changed interface value needs its source. An edit the validation
refuses is shown, and nothing is applied.
*Verification:* `MatterEditorTest.*`.


### RES-FAM-028 — Architected-material engineering: the audit, the scope and one implementation per abstraction

Milestone 32 (architected matter, multiscale material engineering and
experimental validation) extends this architecture. Before any of it is built,
an audit records, part by part:
- what the existing material, geometry, interface, homogenization, solver,
  manufacturing, optimization and laboratory subsystems already provide;
- what is missing, and what each missing capability depends on;
- which request of the milestone adds it, and to which existing module.

The milestone adds no second material, geometry, multiscale, optimization or
laboratory system. Each abstraction has one owner:
- the architecture record, `matter::Architecture`;
- tensor fields, `materials::MaterialField`;
- representations and derivations, `multiscale`;
- the laboratory's studies, calibrations and validations, `laboratory`.

A capability the audit finds already satisfied is not rebuilt: the request
that covers it names the tests and documents that show it, and adds only what
is missing.
*Verification:* `docs/materials/ARCHITECTED_MATERIAL_ENGINEERING_AUDIT.md`; `tools/check_layering.py`; `scripts/doc_integrity.py`.

### RES-FAM-029 — Resolved architecture and homogenized descriptions are kept apart

Every result on an architected material states which of the two it is:
- **resolved:** the internal geometry is in the solved model, and the result
  says at what resolution;
- **homogenized:** an effective description replaces the internal geometry,
  and the result carries the method and its validity.

A homogenized result never reports a local quantity inside the architecture it
replaced (a stress in a strut, a temperature jump at an interface of the cell).
A capability is reported in one of the five categories of
`IMPLEMENTATION_STATUS.md`; an interface, a record or a panel alone is category
3, never a working capability.
*Verification:* `docs/materials/ARCHITECTED_MATERIAL_ENGINEERING_AUDIT.md` (the categories of every part); the requests of the milestone add the tests of each rule they implement.

### RES-FAM-030 — Features: inclusions, voids, channels, lattices and the other elements of an architecture

Besides regions, layers and interfaces, an architecture holds **features**
inside a host region:
- inclusions, voids, channels;
- lattices and cellular zones;
- embedded resonators, reinforcements and coatings.

Each feature has a physical definition and a material assignment:
- **Definition:** a shape with the dimensions it needs (a sphere's radius, a
  cylinder's radius and length, a strut network's cell size and strut
  diameter), in metres, each with its provenance; or, for a custom shape, the
  unit cell or the source geometry (with its revision) that defines it.
- **Assignment:** a library material or a named substance. A void is void; a
  void with a material is refused (it is an inclusion). A channel may be empty,
  and is then said to be empty.

The volume fraction of a feature is the one it states, or is computed from
its number of bodies, their volume and the host region's volume; otherwise it
is unknown, and nothing is assumed. The features of a region never take more
than the region. A porosity stated by the microstructure and by the voids,
differently, is a warning.

A feature is geometry and assignment. What it does to a property is given by
an analysis or a derivation, never by its kind. Wave-periodic data (lattice
vectors, reciprocal paths) stays in the wave-structure description
(RES-META-014); a feature refers to such a unit cell by its id.
Architectures without features are stored exactly as before.
*Verification:* `MatterElements.AFeatureHasAPhysicalDefinitionAndAMaterialAssignment`, `MatterElements.EveryKindOfFeatureIsDescribedAndNothingIsAssumedAboutItsFraction`, `MatterElements.VoidsAreComparedWithTheStatedPorosity`, `MatterElements.ArchitecturesWithoutTheNewElementsAreUnchanged`.

### RES-FAM-031 — The origin and the conditions of every value

A value of an architecture states its origin: measured, manufacturer,
literature, calibrated, computed, homogenized, estimated or assumed (and the
library's other words). It keeps its unit and its uncertainty, and the
conditions it holds under:
- temperature (K) and frequency (Hz);
- the orientation it refers to;
- any other state, in words.

The origins of an architecture are listed in one report: every value of its
regions, microstructures, interfaces, features and fields. A value that states
no origin is listed as unstated; it is never given one. A missing property is
reported by the resolution (RES-FAM-008), never replaced by a default.
*Verification:* `MatterElements.ValuesKeepTheirOriginAndConditions`; `MatterServices.TheElementsOriginsAndHistoryOfAnArchitecture`.

### RES-FAM-032 — Revisions that never overwrite their source

A calibrated, optimized or otherwise derived architecture is a new record. It
names:
- the architecture and the content revision it came from;
- the reason (edited, alternative, calibrated, optimized, derived, as-built);
- what it rests on (the calibration, the optimization run, the derivation),
  required for a calibrated, optimized or derived revision;
- the evidence (datasets, validations), and what changed, element by element.

Its history starts with the original definition and grows by one record per
revision. The history is a record about the content: it does not change the
content revision. Deriving a revision is refused when:
- it would take its source's id;
- nothing differs;
- the reason is unknown, or the basis is missing.

An architecture that another one derives from is not replaced in place: a
change to it is refused with the revisions that depend on it.
*Verification:* `MatterElements.ARevisionNamesItsSourceAndNeverOverwritesIt`; `MatterServices.ARevisionIsDerivedAndItsSourceIsProtected`; `MatterApiTests.test_elements_origins_and_a_derived_revision`.

### RES-FAM-033 — Levels, and references that are never copies

An architecture may state the level it describes: constituent, microstructure,
unit cell, mesostructure, component or assembly. It may refer to the
lower-level descriptions it is built from. A reference holds the id of its
target and, optionally, the revision it was made against. It never holds a
copy: a unit cell is defined once, however many regions and components use it.

What can be referred to:
- another architecture of the project;
- a multiscale representation (a crystal, an RVE, an effective material);
- a unit cell of a wave structure (named; resolved by the wave-structure
  analyses, RES-META-015);
- a library material, which is the constituent level;
- a scene object's engineering geometry, or an imported file.

The validation refuses:
- a reference to nothing, or to something that does not exist;
- a reference that does not go to a lower level, when both levels are stated;
- a cycle, and a reference of an architecture to itself;
- a region the architecture does not define.

It warns about a reference pinned to a revision its target has left (stale).
The hierarchy of an architecture is reported as a tree: each reference
resolved to its target, with the level, the pinned and the current revision,
and the target's own references. Its deep revision changes when anything
below changes; its own content revision does not. Where a description is used
is reported too, and an architecture that others refer to is not deleted
under them. Architectures without a level or references are stored as before.
*Verification:* `MatterHierarchy.ALowerLevelIsReferencedAndNeverCopied`, `MatterHierarchy.AReferencePinnedToARevisionTheTargetHasLeftIsStale`, `MatterHierarchy.WhatDoesNotDescendIsRefused`, `MatterHierarchy.ArchitecturesWithoutAHierarchyAreUnchanged`; `MatterServices.AComponentRefersToItsUnitCellAndTheCellIsNotDeletedUnderIt`.

### RES-FAM-034 — User-defined architecture from the existing geometry tools

A reference says how the geometry it stands for is constructed, and keeps the
source and its revision:
- **parametric:** a scene object's engineering geometry. Its revision is the
  content key of the geometry's kind and parameters, so a changed parameter
  makes the reference stale.
- **imported:** a file, with its checksum as the recorded revision. A missing
  source is refused; a missing checksum is a warning.
- **procedural:** a generated representation (a seeded RVE) or a unit cell.
- **unit-cell assembly:** a lower-level cell with the number of cells in
  three directions.
- **spatial assignment:** regions with their own extent and material
  (RES-FAM-005).
- **Boolean construction:** recorded with its operation and operands.
  Resonant has no solid Boolean operations: the validation says that the
  resulting solid is not computed.

Users are not restricted to the architectural families.
*Verification:* `MatterHierarchy.ConstituentsGeometryAndTheConstructionsOfUserDefinedArchitecture`.

### RES-FAM-035 — Architectural families are geometry with their own parameters

A family is a reusable starting point for the internal geometry of a material.
It is not a restriction: user-defined geometry stays available (RES-FAM-034).
The families are:
- **strut lattices:** cubic, octet-truss and tetrahedral (the connectivity of
  diamond), with a cell size and a strut diameter;
- **sheet lattices:** gyroid, diamond and primitive, about a triply periodic
  level set, with a cell size and a wall thickness;
- **closed cells:** cubic cells with walls on their faces;
- **custom implicit surfaces:** solid where a sampled scalar field is below a
  level.

Each family defines which points of its cell are solid. From that follow:
- the relative density, by a closed form where one exists (stated as exact or
  as first order in the slenderness) and by a count on the cell otherwise, with
  the count's own error;
- the cell on a voxel grid, and as a voxel RVE of the multiscale model
  (RES-MSC-005);
- the union of several families in one cell (a hybrid lattice);
- the parameter value that reaches a relative density, refused when the
  family's description cannot reach it;
- the relative density of each cell of a graded lattice.

Parameters are checked: a missing or non-positive one, and struts or walls
too stout for the description, are refused with the limit.
*Verification:* `MatterFamilies.EveryFamilyOfTheRequestIsThereWithItsOwnParametersAndRelations`, `MatterFamilies.TheCubicLatticeMatchesItsExactClosedForm`, `MatterFamilies.StrutAndSheetLatticesApproachTheirFirstOrderFormsWhenSlender`, `MatterFamilies.TheCellSizeScalesTheGeometryAndADensityIsReachedThroughItsParameter`, `MatterFamilies.HybridsCustomSurfacesAndTheCellAsAnRve`.

### RES-FAM-036 — Families do not share one behaviour

Each family lists its own relations between the relative density and a
relative property, each with its direction, its validity and its source. A
relation is never borrowed from another family, and a family without a
defensible relation for a property has none: the tetrahedral lattice states no
stiffness relation. Whether a family is stretch- or bending-dominated, or
depends on the direction, is part of its description.

A feature that names a family takes its volume fraction from the family's
geometry (basis `family`). A stated fraction that disagrees with the geometry
is reported. A family whose shape or parameters do not fit the feature is
refused.
*Verification:* `MatterFamilies.ConductionThroughTheCellsFollowsEachFamilysOwnRelation` (the voxelized cells solved by the potential homogenization, independent of the relations), `MatterFamilies.AFeatureOfAFamilyTakesItsRelativeDensityFromIt`; `MatterServices.FamiliesFunctionsAndTheLaminaOfAComposition`.

### RES-FAM-037 — Composites keep the reinforcement's direction

A unidirectional lamina of aligned fibres in a matrix is estimated by:
- the rule of mixtures for E1 and nu12 of continuous fibres;
- Halpin–Tsai for E2 (shape factor 2) and G12 (shape factor 1), and for E1 of
  discontinuous fibres (shape factor twice the aspect ratio).

The estimate is given with its method, its validity and its assumptions. The
constituents' moduli come from the library; a missing one is refused, never
substituted. The lamina becomes a region's in-plane orthotropic set, with the
provenance `estimated`. Its 1 axis is the fibre direction: the region's
orientation and the layer's in-plane angle place it, and lamination theory
turns it (RES-FAM-011). Particle composites use the estimators with bounds of
RES-FAM-008, and laminates and multilayers are the stacks of RES-FAM-006.
*Verification:* `MatterFamilies.FibreCompositesKeepTheFibreDirectionAndReduceToTheirLimits`.

### RES-FAM-038 — A declared function has a measurable objective or a documented intent

Every kind of function names the physical quantity that measures it, and the
analyses' metrics that give it (none, where no analysis here measures it). A
declared function is reported as:
- **measurable:** it states a target, and an analysis gives a metric for it;
- **stated:** it states a target that no analysis here measures;
- **intent:** it states no target, only a documented design intent;
- **label:** neither. The validation warns, and no performance is inferred.

The kinds cover stiffness, flexibility, vibration isolation, acoustic
absorption, wave redirection, thermal insulation and conduction, electrical
conduction and insulation, energy storage, energy conversion and structural
health monitoring, beside the kinds of RES-FAM-012.
*Verification:* `MatterFamilies.ADeclaredFunctionIsAMeasurableObjectiveAnIntentOrOnlyALabel` (every named metric exists in the analyses' catalogue).

### RES-FAM-039 — Further grading functions

Beside the constant, linear, power-law, exponential and tabulated profiles of
RES-FAM-007, a property field may be:
- **polynomial:** coefficients of the powers of the position;
- **layered:** piecewise constant steps;
- **user-defined:** an expression of the position, in the expression language
  of the optimization framework;
- **combined:** the sum or the product of several fields of any kind;
- **geometry-driven:** any of them measured by the normalized distance from
  the nearest end of its axis, so that the profile follows the boundary.

Their means in parallel and in series are integrated piece by piece between
their jumps and kinks. Their extremes are found without assuming monotony.
Every analysis that reads a field reads these. Fields written before are
stored as before.

Radial and directional gradings of tensor properties are the frames of the
material fields (RES-FAM-021): cylindrical, spherical and the object's axes.
Density, stiffness, conductivities, permittivity, permeability, damping (the
loss factor), porosity, constituent fractions and the material orientation can
be graded.
*Verification:* `MatterGrading.PolynomialLayeredExpressionAndCombinedGradingsAgainstTheirIntegrals`, `MatterGrading.TheGradingsReachTheThroughThicknessAnalysis`; `MaterialFields.*` (frames).

### RES-FAM-040 — Orientation fields, principal directions and symmetry

- **Orientation field:** the in-plane turn of a region's material axes may
  vary through the thickness of its layer (`orientation.angle`, rad).
  Lamination theory turns each sublayer by it.
- **Principal directions:** a symmetric tensor's principal values and
  right-handed directions, with whether it is isotropic, transversely
  isotropic or orthotropic.
- **Rotation:** second-order tensors and the 6x6 stiffness (by the Bond
  transformation).
- **Symmetry class of a stiffness:** isotropic, cubic, transversely isotropic,
  tetragonal, orthotropic, monoclinic or triclinic, from the mirror planes and
  rotations it has along its own basis, with the number of independent
  constants. A symmetry whose axes are turned away from the basis is not
  searched for, and the result says so.

The anisotropy of a region is reported in the stack's frame: its orientation,
its sets' principal directions, and each tensor field at given points. Local
material directions are drawn by the 3D material view (RES-FAM-025).
*Verification:* `MatterGrading.AnOrientationFieldTurnsThePliesAndAHelicoidalLayerIsQuasiIsotropic` (against the laminate invariants), `TensorAnalysis.PrincipalDirectionsFollowTheRotationOfTheTensor`, `TensorAnalysis.TheSymmetryClassOfAStiffnessInItsBasis`; `MatterServices.TheAnisotropyOfARegionIsReported`.

### RES-FAM-041 — Physical consistency, with the reason for every refusal

The validation refuses, and never repairs:
- a tensor that is not symmetric where it must be, with the measure of the
  asymmetry and what the symmetry stands for;
- a tensor that is not positive definite, with the offending principal value,
  its direction or strain mode, and what it would mean;
- in-plane elastic constants that do not give a stable material, and a
  principal conductivity that is not positive;
- a field whose values leave the physical range of its property (a density, a
  modulus, a conductivity, a Poisson's ratio, a fraction, a porosity, a loss),
  with the value and the reason for the bound;
- a field whose unit is not of the property's dimension, or not the SI unit;
- an orientation that is not finite, and an orientation field along another
  axis than the thickness;
- a jump in a field that requires continuity, with where it is.
*Verification:* `MatterGrading.InconsistentFieldsAndSetsAreRefusedWithTheNumericalAndThePhysicalReason`, `TensorAnalysis.AnInvalidTensorIsRefusedWithTheNumericalFindingAndItsPhysicalMeaning`; `MaterialFields.*` (invalid tensor fields refused).

### RES-FAM-042 — Interfaces respond: stiffness, jumps, energy and dissipation

The analysis `interface-response` solves a stack through its thickness with
its interfaces as they are declared (RES-MECH-023):
- perfect and perfect bonding; finite stiffness; sliding; frictional contact;
- a cohesive zone, as bonded with its initiation index (nothing evolves);
- interfacial damping, a model kind of its own that accompanies a
  finite-stiffness model.

It reports every metric beside the same stack perfectly bonded, and says in
words when the interfaces are not perfect bonds. Each interface parameter it
used is listed with its provenance and uncertainty, and the uncertainty of the
interface stiffnesses is carried to the stack's stiffness. The stored energy
of an interface is compared with its adhesion energy when one is stated.

An analysis that does not represent a further model of an interface (the
damping beside a bonding model) says so. An interface without a mechanical
model is refused: none is assumed perfect.

Already provided, and unchanged: thermal and electrical contact resistance
with their jumps (RES-FAM-009, -011), tractions, states and initiation indices
in three dimensions (RES-MECH-020), interfaces and their models in the 3D
material view (RES-FAM-025).
*Verification:* `MatterInterfaceResponse.ACompliantInterfaceSoftensTheStackAndIsSaidNotToBeAPerfectBond`, `MatterInterfaceResponse.InterfacialDampingCohesiveInitiationAndContact`; `ReferenceResults` (the registry entry of `interface-response`).

### RES-FAM-043 — Explicit microstructure: resolved, or said not to be

The evaluation `microstructure` builds the explicit voxel model of a feature
(the cell of its family) or of a region (the voxel RVE its microstructure
names) and reports, marked as resolved fidelity (RES-FAM-029):
- the source of the voxels, the phases with their materials and fractions;
- the resolution report of RES-MSC-018;
- the feature's smallest stated dimension in voxels, and whether the model
  resolves it;
- on request, the local fields of steady conduction: per phase the mean
  gradient and flux, the largest flux with its position and phase, and the
  concentration against the mean flux, sampled per voxel.

A model that does not resolve a phase says so in its warnings, and its local
fields carry that warning. An empty phase has no conductivity of its own: the
solve is refused until one is stated. A region without an explicit
representation has nothing to resolve, and that is the answer. Resolved
three-dimensional layered bodies remain the `layered-solid` analyses
(RES-MECH-019), with their own mesh statement.
*Verification:* `MatterServices.AFeaturesMicrostructureIsResolvedOrSaidNotToBe`.

### RES-FAM-044 — Effective properties of an architecture's cells, as tensors

The evaluation `homogenize` derives effective properties of the explicit model
of a feature or region (RES-FAM-043):
- **elastic:** the derivation of RES-MSC-019: the 6x6 stiffness, its symmetry,
  engineering constants, density and wave speeds;
- **thermal:** the effective conductivity tensor with its principal values,
  by the potential homogenization (RES-MSC-006), with a stated conductivity
  for an empty phase.

The result is marked homogenized (RES-FAM-029) and carries the resolution of
the model it came from. For a feature of a family, the family's own relation
is given beside the computed value, with its validity (RES-FAM-036). Tensors
stay tensors: a scalar is given only as a named component or as the isotropic
average, with the warning that it discards the anisotropy.

Already provided and unchanged: effective electrical conductivity and static
permittivity of stored RVEs (RES-MSC-006), estimators with bounds for
compositions (RES-FAM-008). Not provided: effective magnetic permeability and
dynamic (frequency-dependent) effective properties of an explicit cell; wave
structures have their own analyses (RES-META-015, -016).
*Verification:* `MatterServices.AFeaturesCellIsHomogenizedAndComparedWithItsFamilysRelation`.

### RES-FAM-045 — The validity of every homogenized description

A homogenized description comes with an assessment of the separation of
scales it rests on. Each criterion gives its ratio, the thresholds it was held
against and a status (satisfied, marginal, violated, not assessed):
- the wavelength of the excitation over the cell size;
- the cells across the smallest dimension of the component;
- the excitation frequency over the first resonance of the cell;
- the grading length over the cell size;
- the contrast of the phases, and the anisotropy of the effective property
  (what a scalar would discard);
- whether the structure is the periodic one the cell stands for.

The verdict is the worst assessed criterion. A criterion whose input is not
known is not assessed, and says what is missing: the validity is then not
established. Classical local homogenization is not assumed valid near a
resonance of the cell or when the wave resolves the cell: both are reported
as invalid, with the reason. The thresholds are conventions and are stated
with the result. Every assessment says what an infinite periodic model leaves
out: boundary layers, a finite number of cells, surface effects, defects and
localized modes.

The cell size and the periodicity are read from the feature, and the
component size from its host region's extent where that gives one. Each input
states where it came from.

How far a finite block of cells is from the periodic medium is computed: the
apparent conductivity of N x N x N cells under the uniform-gradient and the
uniform-flux conditions, beside the periodic value, with the share of cells
at a surface.
*Verification:* `ScaleSeparation.*`; `MatterTransfer.TheValidityOfAHomogenizedCellWhereItIsUsed`, `MatterTransfer.AFiniteBlockOfCellsLiesBetweenItsTwoApparentValuesAndTheGapClosesWithTheCount`.

### RES-FAM-046 — The multiscale transfer, from the cell to the component and back

The transfer of an effective description to a region is a documented path:
1. a detailed model is defined (a feature's family cell, or a region's RVE);
2. it is solved at that scale;
3. effective properties are derived (RES-FAM-044);
4. their validity where they will be used and their reliability are assessed;
5. they are assigned to a region as computed material fields, with the
   provenance homogenized, in a new revision of the architecture
   (RES-FAM-032);
6. the component-scale analyses read those fields (RES-FAM-021);
7. a place of the component is returned to the detailed model: the
   macroscopic gradient found there is applied to the cell, and its local
   fields are given (RES-FAM-043).

The mapping is kept in a transfer record: the source, the property, the
method, the content key of the detailed model, the region, the fields that
hold what was assigned, the verdict of the validity assessment and a summary
of the result with its reliability. A transfer is current while the detailed
model is unchanged, and is reported stale otherwise.

A description whose validity assessment is invalid is not transferred, unless
that is explicitly accepted. The plan of a transfer changes nothing: it is
accepted by deriving a revision, and the source architecture stays as it was.
*Verification:* `MatterTransfer.FromACellToAnEffectiveRegionToAComponentAnalysisAndBack` (the three-dimensional conduction through the wall against the series sum with the transferred k_zz, and the cell's mean flux under the gradient found there); `MatterServices.AnEffectiveDescriptionIsTransferredOnlyAsAnAcceptedRevision`.

### RES-FAM-047 — Manufacturing process descriptions

The process kinds cover additive manufacturing (metal, polymer, ceramic,
multi-material), powder-bed fusion, material extrusion, vat
photopolymerization, directed-energy deposition, the deposition and patterning
processes, machining, casting, lamination, diffusion bonding, composite
fabrication and layup, sintering, heat treatment and a user-defined process
described only by what it states. Each kind lists the constraints it can
state; the kinds do not all take the same ones.

A process description may state, each value with its source:
- sizes: minimum feature size, wall thickness, strut diameter and layer
  thickness; maximum layer thickness, aspect ratio and dimension;
- building up: the overhang limit (the smallest inclination from the layers
  that needs no support), the bridge length, whether supports are allowed,
  whether enclosed voids can be emptied, and the build direction;
- tool access: the smallest tool and its reach;
- surface finish, repeatability and dimensional tolerance;
- compatibility: the material classes it makes, the classes it can be applied
  onto, the layer orientations it places, the kinds of feature it makes;
- its temperature and residual-stress limit.

A description is read as what it states, what its kind would have it state
and it does not (not assessed, never assumed), and what is wrong with it: a
value of the wrong type or sign, a build direction that is not one, and a key
that is no constraint (kept, warned about, never checked). No process is
assumed to make every material or geometry.
*Verification:* `MatterProcesses.EveryProcessOfTheRequestIsAKindWithTheConstraintsItCanState`, `MatterProcesses.ADescriptionIsReadAsStatedNotStatedOrWrong`.

### RES-FAM-048 — Process metadata is not a simulated process outcome

The process-induced state of an architecture lists every effect a process
leaves in the material, each marked:
- **simulated:** computed from a physical model, which is named;
- **measured:** from a manufacturing record;
- **metadata:** stated by a description, not computed;
- **not known:** neither.

Simulated here are the thermal-mismatch stress built in at an interface when
a layer made at its process temperature cools, and the curvature the same
mismatch gives the free stack (lamination theory). Porosity, anisotropy,
microstructural variation and property variation are metadata or
measurements. There is no process simulation, and the report says so.
*Verification:* `MatterProcesses.ProcessMetadataIsKeptApartFromSimulatedOutcomes`.

### RES-FAM-049 — Manufacturability, question by question

The manufacturability of an architecture's internal geometry is a structured
report. Each feature is held against the process of its region, and each
answer is satisfied, violated, not assessed or not applicable:
- **geometry:** whether the process makes this kind of feature at all;
- **feature size:** struts, walls and bodies against the minimum sizes, with
  the margin;
- **support:** for processes that build in layers, each strut direction's
  inclination from the layers against the overhang limit, struts lying in a
  layer against the bridge length, the share of a sheet's area that is nearly
  flat, cell walls that lie in a layer, and enclosed voids that cannot be
  emptied;
- **access:** channels against the smallest tool and its reach; features a
  cutting tool has no path into;
- **material:** a second material in one build;
- **orientation:** the support question for seven build directions, and
  whether the answer depends on the direction;
- **deviation:** what the process's tolerance does to the dimension and, for
  a family, to the solid fraction;
- **layers:** the layer check of RES-FAM-015 and -022, unchanged.

A question the process descriptions do not answer is not assessed. The design
is feasible only when no answer is violated and none is left not assessed:
valid geometry alone is never reported feasible. Supports that the process
allows but whose removal from inside a feature is not assessed leave the
question not assessed.
*Verification:* `MatterManufacturability.StrutDirectionsAgainstTheBuildDirection` (the families' strut inclinations in closed form), `-AValidLatticeIsFeasibleOnlyWhenEveryQuestionIsAnswered`, `-InvalidReferenceGeometriesAreViolations`, `-ToolAccessAndTheLayerCheckAreInTheSameReport`; `MatterServices.TheManufacturabilityReportAndTheProcessState`.

### RES-FAM-050 — Architecture as a design variable, manufacturing-aware

The optimizer's architecture adapter (RES-FAM-014, -023) takes the internal
geometry as design variables:
- a feature's dimensions: cell size, strut diameter, wall thickness, radius;
- the solid fraction of a feature of a family, which sets its strut diameter
  or wall thickness through the family's geometry;
- the unit-cell topology: the family, among stated choices;
- the volume fraction of one of a region's two constituents;
beside layer thicknesses, orientations, material choices, interface
parameters and a field's grading exponent.

Its quantities for a cell are the solid fraction (from the family's geometry),
the effective density, and engineering constants and conductivities of the
effective tensors, homogenized on a voxel model in which voxels cut by a
surface are partly filled. A property then follows a dimension continuously;
with whole voxels it would change in steps of one voxel and a search would
stall. The evaluation says when the voxel model does not resolve the feature:
its values then rank designs and are not converged.

The manufacturing quantities come from the manufacturability report of the
internal geometry and the layers together (RES-FAM-049): the violated answers,
the questions not assessed, and feasibility. The violations are required of
every problem by default, as before. Valid geometry is not thereby feasible.

An inverse design is a problem of this adapter: a target on an effective
property as a constraint, and the least material as the objective. Its result
is a prediction of the search that was run, not a validated design and not a
global optimum; every evaluation says so. The tolerance a process states for a
dimension gives the uncertain dimensions of a robust run: uniform within the
dimensional tolerance, or normal with the repeatability. A process that states
neither gives none.

Not design variables here: the placement of defects, and the topology of a
cell beyond the choice of a family.
*Verification:* `MatterCellDesign.TheInternalGeometryIsADesignVariableAndItsCellAQuantity`, `-TheSolidFractionAndTheTopologyAreVariablesToo`, `-AnInverseDesignMeetsItsTargetWithTheLeastMaterialAndIsCheckedByADirectSearch` (the optimizer's design against a bisection on the same model), `-TheProcessToleranceGivesTheUncertainDimensionsOfARobustRun`; `MatterOptimization.*` (unchanged).

### RES-FAM-051 — Multiphysics of an architecture: what is coupled, what is not

Every behaviour an architected material is analyzed for is listed with the
analysis that gives it (`coupling/MatterMultiphysics`): structural (stiffness,
strength, deformation, stress, strain, buckling, modes, dynamic response,
vibration isolation), thermal (conduction, temperature, expansion, gradients,
thermal stress, contact resistance, storage), acoustic and wave, electrical,
energy transformation, and coupled behaviour. For a behaviour of two domains
the list states how they are connected:
- **coupled:** both are solved together (the piezoelectric analyses);
- **one-way:** one drives the other, which does not act back (a uniform
  temperature change on the laminate);
- **independent:** analyzed separately, nothing exchanged;
- **not modeled:** no analysis here gives it. A behaviour another subsystem
  provides (wave structures, conversion stages, the coupled engine) names it
  and is not run from an architecture.

The `multiphysics` evaluation gives this list for a stack with, per behaviour,
whether its analyses accept the stack and the reasons they refuse it. A metric
or analysis the list names must exist.

Added with it, each against a closed form:
- the laminate's buckling load per width as a wide column, pi^2 D* / (K L)^2,
  for stated end conditions;
- the thermal analysis's heat capacity per area, sum rho c h, given only when
  every layer states density and specific heat;
- the electrostatic local field in a cell of insulating phases (an empty phase
  is vacuum) with the field concentration, by the periodic potential solver.
*Verification:* `MatterMultiphysics.EveryBehaviourNamesAnAnalysisThatExistsOrSaysThatNoneDoes`, `-TheCoverageOfAStackSaysWhatIsCoupledWhatIsOneWayAndWhatIsRefused`, `-BucklingHeatCapacityAndTheElectrostaticFieldInClosedForm`.

### RES-FAM-052 — Characterization of architected materials in the laboratory

The laboratory (RES-LAB) is the characterization environment of an
architecture; nothing of it is duplicated. Added to it:

- **Specimen record.** A study may hold its specimen's record
  (`laboratory::Specimen`): identifier, the material revision and the geometry
  revision it was made to, manufacturing process, build orientation,
  measurement method, instrument, calibration status (calibrated,
  uncalibrated, expired, unknown), environment, temperature, frequency,
  loading conditions and measurement uncertainty per quantity. Only the
  identifier is required. What is not stated is listed as not stated and is
  never filled in. It is written only when present.
- **Specimen against model** (`coupling/MatterCharacterization`). For each
  architecture a study links: whether the specimen's recorded revision is the
  model's current one (a changed model predicts a different material than the
  one measured), whether its process is one the architecture describes, and
  what a missing statement costs. An instrument that is not calibrated does not
  validate a model; without a stated uncertainty a verdict is "not assessable".
- **Measurement kinds.** Each kind of measurement the request names is listed
  with the laboratory model and metric it is compared with and whether that is
  supported, partial or not modeled. A named model or metric must exist.
- **Cell property model.** The laboratory model `matter.cell-property`
  predicts one effective property of a feature's cell (E1, E2, E3, G12,
  density, k11, k22, k33) by the homogenization of RES-FAM-044, with the
  feature's dimensions as parameters. Comparison, units check, residuals and
  uncertainty are the laboratory's own.
- **Measured geometry.** A study's deviations that name a dimension of the
  architecture (`feature.<id>.<dimension>`, `layer.<stack>.<layer>.thickness`)
  give the plan of an as-built revision: those dimensions with provenance
  `measured`, their source and uncertainty; everything else nominal. A unit
  that is not the dimension's is not converted and not applied. The plan
  changes nothing and is accepted by deriving a revision (RES-FAM-031).

The `characterization` evaluation of an architecture gives the measurement
kinds, the specimens of the studies that link it, and on request the as-built
plan.

Not modeled, and stated: a cell's stress-strain curve beyond its initial
slope; nonlinear force-displacement; acoustic absorption of a stack; the
analysis of microscopy images.
*Verification:* `MatterCharacterization.ASpecimenRecordIsValidatedKeptAndSaysWhatItDoesNotState`, `-EveryKindOfMeasurementNamesAModelThatExistsOrSaysThatNoneDoes`, `-TheCellPropertyModelIsTheHomogenizationAndComparesWithAMeasuredModulus`, `-TheSpecimenIsHeldAgainstTheModelItWasMadeTo`, `-MeasuredGeometryBecomesAnAsBuiltPlanAndNothingElseChanges`; `MatterServices.TheCharacterizationOfAnArchitecture`.

### RES-FAM-053 — Calibration of an architecture and the calibrated revision

The laboratory's calibration (RES-LAB-008..010) fits the parameters of an
architecture through its models `matter.stack-metric` and
`matter.cell-property`: layer thicknesses, interface model parameters
(contact resistance, stiffness, damping), values stated on regions (modulus,
conductivity, piezoelectric coefficients where stated), and a feature's
dimensions. Identifiability is the estimator's own and is reported per
parameter.

When a kept calibration is applied explicitly, a new architecture revision is
derived (RES-FAM-031); nothing else creates one:
- each identified parameter becomes the value, with provenance `calibrated`,
  its standard error as uncertainty and the calibration as its source;
- a parameter the data do not determine is not applied. It keeps the source's
  value and is listed with the reason. A calibration that is not identifiable
  as a whole, or not converged, is refused. Poorly identified parameters are
  applied only on request and are marked;
- a parameter estimated at a bound of its range is warned about;
- the revision's record holds the calibration, its method, the calibration
  datasets and the validation records with their datasets, kept apart;
- the source architecture, its values, the calibration record and the
  validation records are unchanged. The calibration record names the revision.

Calibration data are not validation data (RES-LAB-010): a validation with a
dataset the calibration used is refused, and a revision without an
independent validation is reported as calibrated, not validated.

Repeatability of repeated measurements is the sample statistic
(`laboratory::repeatability`): mean, standard deviation with n - 1, standard
uncertainty of the mean. Fewer than two values give none.

The `characterization` evaluation previews what applying a kept calibration
would revise and gives the repeatability of stated values.
*Verification:* `MatterCalibration.RepeatabilityIsTheSampleStatisticOfRepeatedMeasurements`, `-ParametersTheDataDoNotDetermineAreReportedAndNotApplied`, `-AnAcceptedCalibrationBecomesARevisionAndTheSourceStays` (import, calibrate, refuse the same data as validation, validate on a second run, preview, apply, history, undo; synthetic data labelled synthetic).

### RES-FAM-054 — The internal architecture and its fields in the visualization engine

Request REQ-CHAT-20261128-110 (Prompt 32 step 17, section XII); decision ADR-000315.
The internal architecture of a feature or region and what it does are shown
through the visualization engine of Prompt 28 (`visualization.md`), as its
datasets, built from the models that compute them
(`coupling/ArchitectureVisualization`); there is no second display system.
- **Architecture.** The voxel model of a feature (the cell of its family:
  lattices, cellular structures, inclusions, voids) or of a region's
  microstructure (composite regions, grains): the phase of every voxel with
  its role (host, the feature's kind, void), the voxels at an interface
  between phases, the c-axis of each grain (material orientation), and the
  periodic cell repeated (the representative architecture). One value per
  voxel, never smoothed. Layer stacks, graded layers and the stack's
  interfaces and directions are the stack view of RES-FAM-025; the view with
  one of its fields is available as a dataset of the engine as well (a view
  without a field is geometry, and is refused as a dataset with the reason).
- **Fields.** The local fields of steady conduction (temperature gradient,
  heat flux) and of electrostatics (electric field, electric displacement,
  electric energy density) through the voxel model, per voxel, over the cell
  and over a local region around the largest flux. Stress, strain,
  displacement, temperature and the piezoelectric field of a stack are those
  of the stack view and of the layered solid's adapters (RES-VIS-049).
- **Tensors.** The homogenized conductivity of the cell as a tensor dataset
  in the architecture's frame (principal directions, glyphs and ellipsoids
  are the engine's), and its directional values as a surface whose distance
  from its centre in each direction is the property in that direction.
- **Levels.** Component (the host region with the cell's effective tensor),
  representative architecture, cell and local region, each dataset labelled
  `resolved` or `homogenized` with its scale (RES-VIS-003), the levels listed
  with how the cell contributes to the component: the homogenization, its
  reliability and its scale-separation assessment (RES-FAM-045).
- **Manufacturing.** On the voxel model, against what the host region's
  process states (RES-FAM-047): the solid voxels whose local thickness (the
  largest inscribed ball, known to a voxel) is below the minimum feature size,
  with a class for those within one voxel of it; the overhangs with no solid
  in the layer below within the self-supporting angle along an axis-aligned
  build direction, the part's lowest layer on the plate; the build direction
  as a direction feature. A limit the process does not state, a minimum
  below four voxels or a build direction off the axes is reported not
  assessed with the reason. Process-induced effects are not shown as fields:
  no process simulation computes one.
- **Comparison with measurements.** A laboratory field comparison as four
  datasets on the measured points, one geometry so a probe or a selection
  reads the same point in each: the measured values (measured, nothing
  between the points), the prediction at those points (computed), the
  residual and the combined standard uncertainty (derived). Values
  reconstructed or interpolated between measurements are derived data and
  say so; they are never shown as measured.
The `visualization` evaluation of the architecture service lists the
datasets, the levels and the manufacturing checks and hands the datasets out
on request; the Matter panel's 3D View tab registers them in the
visualization workspace under `matter/`.
*Verification:* `ArchitectureVisualization.*` (`tests/core/test_architecture_visualization.cpp`: the laminate's local fields against the series and parallel closed forms, the effective tensor's principal and directional values, thin walls and overhangs counted by hand); `MatterPanelTest.TheLatticeCoreGoesToTheVisualizationWorkspaceWithEachLevelLabelled`.

### RES-FAM-055 — The Architected Matter workspace and its guided workflow

Request REQ-CHAT-20261128-111 (Prompt 32 step 18, section XIII). The work on
an architecture is one workspace in the existing application - the Matter
panel and its editor, the Laboratory, the Optimization Studio, the Material
Scales panel and the visualization workspace - with no second data model:
`coupling::architectureWorkspace` reads, for one architecture, the fifteen
parts of the work (architecture, geometry hierarchy, constituents,
interfaces, grading and orientation fields, physical properties, process,
solver selection, multiscale analysis, optimization, experimental data,
calibration, validation, visualization, revision history) and the fourteen
steps of the guided workflow (family, geometry, constituents, interfaces,
spatial fields, process, manufacturability, analyses, multiscale
calculations, optimization, measurements, calibration, validation against
independent measurements, a new revision) from the project itself: the
architecture, its manufacturability report, its transfers and their
staleness, the optimization problems bound to it, and the laboratory's
studies, kept calibrations and validations that name it. Each is `done`,
`attention` (done, with a finding: a missing material, a violated
manufacturability question, a stale transfer, a failed validation), `open`
or `not-applicable` (with the reason), with its evidence and where it is
done (a tab of the Matter panel or a dock, and the service call); the next
step not done is named. Reading it changes nothing and runs no analysis that
writes to the project.
The comparison of architectures (`MatterService.CompareArchitectures`, the
Compare tab) adds to the analyses' metrics the geometry (regions, features
by kind, families, layers, thickness, stated fractions), each region's
constituent and effective density, Young's modulus and thermal conductivity
(a graded region's: their mean through its thickness, RES-FAM-056), the
mass per area of the first stack (density times thickness, summed), the
uncertainty of the stated values (with and without one, the largest
relative) and the laboratory's agreement (studies, calibrations,
validations and how they ended); a value that cannot be formed is named,
not guessed, and no single score is formed.
The Matter panel shows the guide in its Workspace tab, opening the tab or
dock of a selected step, and the revision records with the revisions
derived from the architecture in its History tab; the evaluation
`workspace` of the architecture service gives the same to the API. The
workflow engine gains the actions `matter.workspace`,
`matter.manufacturability`, `matter.homogenize` and `matter.revise` (a
derived revision under the service's rules, one undoable change) and the
built-in guided review `matter.architecture-review`, which reads where the
steps stand, checks the manufacturability, homogenizes a feature's cell and
writes a report, failing with the reason where the architecture has a
structural error or the cell is not resolved. The laboratory steps (11-13)
are done in the Laboratory: their measurement files live in the store next
to a saved project, which a workflow does not hold.
*Verification:* `ArchitectureWorkspace.*` (`tests/core/test_architecture_workspace.cpp`: the steps read from the example and after a lattice and a derived revision; the mass per area against the hand sum; the comparison through the service; the guided review through the workflow engine, its homogenized value equal to the homogenization's); `MatterPanelTest.TheWorkspaceGuidesTheFourteenStepsAndKeepsTheHistory`.

### RES-FAM-056 — Demonstration K: architected matter

Request REQ-CHAT-20261128-050. Demo Studio has the demonstration
`demo-k-architected-matter` on the example `examples/matter/k-architected-panel.resonant`
(AP-1: two brazed aluminium skins on a printed cubic lattice core graded through its
thickness, a bonded PZT sensing skin, and two alternatives derived from it). In ten scenes
it shows, each through the Matter panel and with every number computed in the run: the
material and its regions; its layers on the three-dimensional body and the lattice cell
and a block of cells resolved voxel by voxel in the visualization workspace; its declared
interfaces and the through-thickness response with them; the graded density and stiffness
of the core; the physical model, the cell's homogenized conductivity as a tensor glyph and
the scale separation; the structural response under a stated pressure; steady conduction,
with each joint's temperature jump equal to the heat flux times its contact resistance;
the strain energy and the joints' failure index; the full manufacturability report, which
finds AP-1 feasible and the finer lattice infeasible with its too-thin struts mapped; and
the three architectures compared on the same loads at the same mass, with no single score.
Its numerical checks are `verify` steps; a refusal of a service fails its step.
The demonstration's steps are operations of the Matter panel (`run` with `matter.analyze`,
`matter.view`, `matter.visualize`, `matter.manufacturability`, `matter.compare`,
`matter.evaluate`). The panel's Analyze tab offers the through-thickness response with the
interfaces, its Explore tab writes out an evaluation (scale separation), and its Clear
takes the stack's body out of the viewport. The comparison and the Manufacture tab judge an
architecture by the full manufacturability report (internal geometry and layers), not by
the layers alone, and the comparison's effective properties and mass per area of a graded
region are their mean through its thickness. What the demonstration does not show
(experimental correlation, the unit-cell and multiscale scenes of REQ-CHAT-20261128-112) is
stated in its profile.
*Amended 2026-12-05 (REQ-CHAT-20261128-112, the flagship specification of the same demonstration, ADR-000330):*
the demonstration SHALL follow the ten scenes of Part XIV: (1) the material, its external geometry and
function; (2) inside it, its layers, the lattice and the graded core with their materials; (3) one unit
cell resolved, with its geometry, phases, interface, orientation and parameters (the explicit
microstructure, written out in the Explore tab); (4) its computed stress, displacement and temperature;
(5) the resolved architecture against the homogenized material: the homogenized tensor beside the cell,
resolved blocks of one and two cells between their uniform-flux and uniform-gradient values beside the
periodic value (the finite-cell study, written out in the Explore tab), and the scale-separation verdict;
(6) the interfaces with the joints' temperature jump, strain energy and failure index; (7) the
manufacturability report, the unconstrained finer lattice infeasible against the printable AP-1; (8) an
optimization of the two skin thicknesses and the core's grading exponent for mass against bending
stiffness of the structural sandwich (the stack `st-sandwich`; lamination theory does not represent the sensing
skin's bond line, which is left out and said so) with manufacturability a hard constraint (a Pareto set, no single score), and the three
architectures compared; (9) experimental correlation on a witness coupon (the stack `st-coupon`: the lower
skin brazed to a block of the core, one joint): two runs, labelled synthetic and generated by the model
with a stated contact resistance, the first calibrating the joint's contact resistance (identified, with
its standard error), the second, never seen by the calibration, validating it, as separate records, and the
calibration applied as a derived revision of AP-1 with the source unchanged; (10) the state of the work
(the architecture workspace) and a conclusion stating architecture, effective properties, performance,
manufacturing status, experimental agreement, uncertainty, model fidelity and limitations. The
optimization adapter SHALL offer the exponent of a power-law field of the architecture over a region of
the stack (a graded composition) as `matter/field/<id>/exponent`, as it does for a material property field.
The architecture workspace SHALL count the laboratory's "validated within uncertainty" as a passed
validation and "not validated" as a failed one (it counted only "validated", so a validated architecture
showed its validation step open).
*Verification (amendment):* `ArchitectedMatterDemo.TheUnitCellIsResolvedAndHoldsTheMidPlanesFraction`, `.ResolvedBlocksOfCellsBracketTheHomogenizedValue`, `.TheOptimizationTradesMassForStiffnessOverTheSkinsAndTheGrading`, `.TheWitnessCouponCalibratesTheLowerJointAndAnIndependentRunValidatesIt` (core; the workspace's validation step too); `ArchitectedMatterDemo.DemoKRunsFromACleanStateAndShowsEveryScene` (app: the ten scenes, twelve checks).

*Verification:* `ArchitectedMatterDemo.*` (`tests/core/test_architected_matter_demo.cpp`: the comparison, the averaged graded core, the joints' jump, the static solution and the most loaded joint, the scale separation and the manufacturability report on the example; `tests/app/test_architected_matter_demo.cpp`: the demonstration from a clean state in the real main window, every step done and every check met, and the matter steps' refusals); `MatterPanelTest.AStacksFieldGoesToTheVisualizationWorkspace`; `MatterServices.ComparisonsSystemsRecordsReportsAndLayerTables`; `MatterExamples.*`; `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly`; `DemoAssets.*`.
