# Field-Programmable Matter Engineering: architecture

**Requirements:** `docs/requirements/field_programmable_matter.md` (RES-FPM).
**Decision:** ADR-000287. **Request:** REQ-CHAT-20261129-005 (Prompt 41).
**Knowledge:** `docs/materials/FIELD_MATERIAL_INTERACTIONS.md` (the physics,
record by record). **Literature:** `docs/materials/FIELD_PROGRAMMABLE_MATTER_LITERATURE.md`.
**Status:** current. This page is architecture and research direction:
**Resonant does not perform field-programmable fabrication.** Each capability
below carries its status, and nothing here is working functionality unless its
status says implemented.

## 1. The discipline

Field-programmable matter engineering is the study and design of processes in
which external physical fields - acoustic, optical, electric, magnetic,
thermal, mechanical - arrange, orient, compact, transform, bond and consolidate
matter, so that the position, orientation, internal organization, density,
interfaces and final properties of a material are engineered rather than only
its outer shape.

Its founding rule: **every process names its physical mechanism**. A field
that positions particles does not thereby compact them; one that aligns them
does not bond them; one that heats a resin does not thereby control its
polymerization; a temporary arrangement is not a stable structure; a visible
concentration of particles is not a mechanically coherent object.

The discipline sits beside two existing ones and shares their vocabulary:

| | Field-programmable matter (this page) | Field-programmable constitutive materials (`FPCM_ARCHITECTURE.md`, ADR-000279) | Programmable structures (`PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md`, ADR-000258) |
|---|---|---|---|
| Question | how fields **make** a material or object | how a field **changes the response** of a material in service | how an assembly **changes its configuration** |
| What changes | particle positions, orientations, packing, contacts, bonds, chemical state: the making of matter | the constitutive state of a continuum (intrinsic, effective, geometric change) | connectivity and arrangement of components |
| Result | a consolidated material (a matter architecture with its lineage), or a temporary arrangement that is reported as temporary | a material state held while its control acts (or latched) | a configuration |

What FPM reuses from FPCM: the control-input kinds (electric potential, electric
field, magnetic field, temperature, stress, current), electrodes on a
programmable region as the data of electric-field synthesis, the operating
envelope's levels (validated, documented, outside known limits, physically
unsupported), the change kinds, and reversible versus irreversible state
variables. What it does not take from FPCM: a fabricated material is not a
field-responsive material; once consolidated it is an ordinary matter
architecture, which FPCM may later reference like any other.

A field-made particle arrangement is a material state, not a configuration of
an assembly: this discipline adds no mechanism kind to programmable structures
(ADR-000287). A programmable structure's `material` mechanism may later name a
fabrication process model as its model, once that model exists.

## 2. The audit: what exists and what is reused

Read from the sources, their tests and `IMPLEMENTATION_STATUS.md` on
2026-11-30 (REQ-CHAT-20261129-005).

| Capability | Exists | Where | Status for this discipline |
|---|---|---|---|
| Acoustic fields: sources, arrays (linear, planar, circular, spherical, custom), free-field superposition, focusing, least-squares inverse design for point targets | yes | `src/core/acoustics` (`FieldEvaluator`, `FreeFieldModel`, `Focusing`, `InverseDesign`); RES-ACOUSTIC; ADR-000207..209 | **implemented** as field sources and distributions; no scattering by objects in the free-field model |
| Full-wave acoustics with per-cell density and sound speed | yes | `src/core/fdtd`; RES-FULLWAVE | **implemented** (3D partial; monopole emitters) |
| Acoustic radiation force (Gor'kov), contrast factor, streaming, trapping, levitation | partly | the Gor'kov force and trap stiffness on small spheres with their contrast factors (`docs/physics/ACOUSTIC_RADIATION_FORCE.md`, RES-VMF-030..033) | **implemented** for small spheres in the free field (Prompt 40 stage 4a, REQ-CHAT-20261130-013); streaming, trapping dynamics and levitation **planned** (stages 4b, 5) |
| Particle dynamics in external fields, trajectories, discrete elements | no (molecular dynamics only) | `visualization/ParticleDataset` (data), `atomistic/MolecularDynamics`, `dynamics/Integrators` | **planned** (Prompt 40); the dataset and integrators are reused |
| Full-wave electromagnetics, layered media with absorbed power | yes | `electromagnetics/Yee`, `LayeredMedia`; RES-EM; ADR-000211 | **implemented**; not a particle force |
| Electrostatics | inside piezoelectric bodies only | `mechanics/PiezoelectricSolid`, `coupling/FpcmElectrostatics`; RES-FPCM-010..012 | **partial**: no solver for arbitrary dielectrics |
| Dielectrophoresis, electrophoresis, electrorheology, electrodeposition | no (electrorheology is an FPCM catalogue entry) | `fpcm/Mechanisms` | **research-only** |
| Magnetostatics, coils and magnets as sources, magnetic force and torque on particles | no | `electromagnetics/Hysteresis` (Preisach), `mechanics/Magnetostrictive` (lumped), `conversion/Transduction` | **research-only** |
| Radiation pressure on planar layers | yes | `electromagnetics/RadiationForce`; RES-ACC-009; ADR-000226 | **implemented**, narrow: not a force on particles |
| Optical trapping, laser sources, photopolymerization, cure depth | no | "vat photopolymerization" is a process kind label (`matter/Manufacturing`) | **research-only** |
| Heat conduction with sources, phase change | yes | `thermal/HeatConduction` (RES-CEME-010), `thermal/PhaseChange` (RES-DMS-007) | **implemented**; EM absorption is coupled in, acoustic absorption heating is planned; no cure kinetics, no sintering |
| Contact, friction, plasticity | partly | Hertz contact (`coupling/HandBell`), Coulomb penalty contact (`LayeredSolid`), J2 plasticity (`materialstate`) | **partial**: no powder, compaction or sintering model |
| Material state | yes | `materialstate` (reversible, irreversible and history variables, trial-commit); RES-DMS; ADR-000225 | **implemented**; the home of process state variables |
| Architected matter, microstructure, orientation, property fields, lineage | yes | `src/core/matter`, `multiscale/Representation`; RES-FAM; ADR-000228 | **implemented**; the home of a consolidated result |
| Manufacturing processes: kinds, constraints, process-induced state, manufacturing records | yes | `matter/Manufacturing` (`describeProcess`, `validateProcesses`); RES-FAM-015/047/048 | **implemented** as stated constraints; no process simulation |
| Coupled engine and energy ledgers | yes | `multiphysics` (`Orchestrator`, `Ledger`), `accounting`; RES-CEME, RES-ACC; ADR-000220, ADR-000226 | **implemented**; force couplings (acoustic pressure, Lorentz, radiation pressure) are registered as planned |
| Field-programmable constitutive materials | yes | `src/core/fpcm`, `coupling/Fpcm*`; RES-FPCM; ADR-000279 | **partial** (piezoelectric mechanisms) |
| Programmable structures | yes | `src/core/programmable`; RES-PGM; ADR-000258 | **implemented**, no field mechanisms |
| Visualization of fields and particles | yes | `visualization` (`FieldDataset`, `ParticleDataset`, glyphs, flow lines); RES-VIS | **implemented** (data model and views) |
| Laboratory (studies, imports, calibration, error budgets), experiments (hardware abstraction) | yes | `laboratory`, `experiments`; RES-LAB, RES-EXP | **implemented**; the home of measured evidence |
| Optimization and inverse design | yes | `optimization`, `coupling/OptimizationRegistry`; RES-OPT | **implemented** frameworks; no field-synthesis adapter for electric or magnetic sources |
| Demo Studio, automation API, MCP | yes | `demo`, `services`, `automation_api`, `python/resonant_api/mcp.py` | **implemented** frameworks; nothing of this discipline exposed |
| Literature registry | no | inline author-year text only | **architecturally represented** by the library page (documentation) |
| Numerical reference registry | yes | `tests/core/test_reference_results.cpp`, `docs/verification/REFERENCE_RESULTS.md`; RES-REL-006 | **implemented**; every future solver of this discipline registers there |

Nothing in this discipline duplicates these: fields come from the existing
solvers, state lives in `materialstate`, results in `matter`, processes in
`matter/Manufacturing`, couplings and energy in `multiphysics` and
`accounting`, evidence in `laboratory`.

## 3. Operations

The ten operations (RES-FPM-002) are distinct and are never substituted for
one another:

| # | Operation | Typical mechanisms (knowledge record) | Leaves the material |
|---|---|---|---|
| O1 | transport | streaming (A2), electrophoresis (F1), magnetophoresis (G1), thermophoresis (H1), radiation pressure (B1) | moved |
| O2 | positioning and spatial organization | acoustic radiation force (A1), dielectrophoresis (F2), optical gradient force (B1), magnetophoresis (G1) | arranged, temporarily |
| O3 | orientation and alignment | magnetic torque (G2), electro-orientation (F2), acoustic torque (A3) | aligned, temporarily |
| O4 | concentration and packing | A1, F2, G1, sedimentation | packed, temporarily |
| O5 | contact formation | compaction (E1), vibration (E2) | in contact (not bonded) |
| O6 | compaction and densification | sustained pressure (E1), vibration-assisted (E2) | denser (a green compact) |
| O7 | chemical or physical bonding | cure of a matrix (C1), cold or ultrasonic welding (E2), electrodeposition (F3) | bonded |
| O8 | thermal transformation and sintering | heating (D2, B3, G3), sintering (E3) | transformed |
| O9 | polymerization and crosslinking | photopolymerization (C1-C3), thermal cure (D2) | solidified matrix |
| O10 | consolidation and characterization | the sum of a retaining mechanism and its measurement | a consolidated object, measured |

An operation is assigned to a mechanism only where its knowledge record says
the mechanism can perform it.

## 4. The external-field taxonomy

The families and their sub-mechanisms are recorded with their physics in the
knowledge page; the architecture keeps one entry per family:

| Family | Sub-mechanisms (knowledge record) | Manipulates | Transforms |
|---|---|---|---|
| acoustic | standing and travelling waves, radiation force (A1), streaming (A2), levitation, trapping, holography and arrays (A3), surface and bulk waves, droplets, cavitation (A5), assembly fixed by curing (A4) | yes | only through heating or cavitation |
| optical | gradient and scattering forces (B1); UV, visible, NIR and mid-IR transformation (B2); laser heating, sintering, melting (B3); photopolymerization (C1-C3) | yes (single particles) | yes |
| electric | electrophoresis (F1), dielectrophoresis and orientation (F2), electrostatics, electrohydrodynamics, electrodeposition, electrorheology (F3) | yes | electrodeposition |
| magnetic | magnetophoresis (G1), torque, alignment, chaining, magnetorheology (G2), induction and magnetic heating (G3) | yes | through heating |
| thermal | conduction and sources, thermal cure, phase change (D2), thermophoresis (H1), sintering (E3) | thermophoresis | yes |
| mechanical and vibrational | static and dynamic compression, shear, contact, friction heating, ultrasonic welding and consolidation, vibration-assisted compaction (E1, E2) | rearrangement | densification, bonding |
| extension points | plasma, flow and shear, reaction-diffusion, centrifugal (J) | documented only | documented only |

Sustained compressive stress and oscillatory acoustic pressure are separate
entries: the time-averaged acoustic stress is of the order of the acoustic
energy density, five to seven orders of magnitude below compaction pressures
(knowledge record A6, calculated there).

## 5. External field source and field distribution model

A field enters a process through one chain (RES-FPM-003):

```
field source -> field distribution -> material interaction -> physical response
             -> material-state change -> observable result
```

**Source**: family; geometry (transducer, electrode, coil, magnet, beam,
heater, die and horn) with its frame; boundary conditions; drive (frequency,
amplitude or intensity, phase, polarization or orientation, waveform and time
program); limits (power, voltage, current, temperature, duty).

**Distribution**: either prescribed (a stated field with its source of truth:
measured, analytical, imported) or calculated by a named solver; always with
its spatial extent, gradients where forces depend on them, time dependence and
the solver's own validity and uncertainty.

What exists for each family:

| Family | Sources that exist | Distribution calculated by | Missing |
|---|---|---|---|
| acoustic | transducers and arrays (`acoustics`), FDTD emitters | `acoustics` (free field), `fdtd` (heterogeneous media) | scattering by objects in the free field |
| electric | electrodes on piezoelectric regions (`fpcm`) | `PiezoelectricSolid` (inside piezoelectric bodies) | electrostatics in arbitrary dielectrics and fluids; AC quasi-statics with conductivity |
| magnetic | a coil in the lumped magnetostrictive model | none | magnetostatics with coils, magnets and soft magnetic parts |
| optical | plane waves on layered media | `LayeredMedia` (planar) | beams, focusing, scattering by particles |
| thermal | heat sources and boundaries | `thermal/HeatConduction` | sources from acoustic absorption (planned coupling), reaction heat |
| mechanical | loads and supports | `mechanics` structural solvers | granular media, die compaction |

Fields are exchanged through the existing coupled-engine data (`FieldData`,
`Transfer`) and shown through the visualization data model (`FieldDataset`).
No second field representation is introduced.

## 6. Field-material interaction model

Every interaction is a physically meaningful coupling, never an abstract
instruction to move or transform matter (RES-FPM-004). An interaction record
names: the field family and distribution; the material properties it needs
(each a sourced value with unit, provenance and uncertainty, as
`matter::SourcedValue`); the coupling mechanism (a knowledge record); the
resulting force or torque, energy deposition, heat generation or reaction rate,
each calculated from the mechanism's equations; the material response; the
validity conditions with their present values; and the uncertainty.

Rules:
- A field strength is never used as a force: the force is calculated through
  the coupling (contrast factor, Clausius-Mossotti factor, susceptibility
  difference, polarizability), and a material without the property feels
  nothing.
- A uniform field gives no net dielectrophoretic or magnetophoretic force; it
  can still align and chain.
- Orientation is not translation; heating is not photochemical activation.
- The validity of each record is evaluated, not assumed: outside its range the
  interaction is refused or reported as unsupported, using the FPCM operating
  envelope's levels.

## 7. Field synthesis and inverse design

Field synthesis - shaping a field by its sources - is an explicit future
capability for every family (RES-FPM-005):

| Family | Means | What exists | Smallest future step |
|---|---|---|---|
| acoustic | arrays with independent phases, holograms, reflectors, cavities | arrays, focusing, least-squares inverse design for point pressure targets | an adapter that designs for Gor'kov-potential targets (trap positions and stiffness), and phase-only designs |
| electric | electrode arrays, independent potentials, phase-controlled AC, shaped electrodes | electrodes and potentials on piezoelectric regions | an electrostatic (and quasi-static AC) solver for dielectric and conductive media, then `|E|^2` gradient targets |
| magnetic | coil arrays, electromagnets, permanent-magnet geometries, soft magnetic structures | none | a magnetostatic solver with coils and magnets, then `grad(B^2)` and torque targets |
| optical | focused and multiple beams, interference, spatial light modulators, holographic fields | layered media only | a scalar beam and focusing model for cure-dose distributions |

Inverse design states its target (a particle distribution, an orientation
field, a cure-dose distribution, a density) and is solved through the existing
optimization frameworks (`optimization`, `coupling/OptimizationRegistry`).
A target field is not assumed realizable: every design reports the sources'
limits (aperture, element count, power, voltage, current, heating), the
boundary conditions, stability and the achieved field against the target.

## 8. Multi-field coordination model

A **field program** coordinates several fields (RES-FPM-006):
- its steps are sequential or simultaneous, each with its fields, their drives
  as functions of time, and its start and end conditions;
- synchronization relates the steps of different fields (a cure starts after
  the acoustic pattern has settled; a vibration is applied while a pressure is
  held);
- feedback adjusts a drive from a measured or simulated quantity, through the
  existing control module (`src/core/control`) when that is implemented for a
  process;
- for every pair of fields that act together the program states their
  coupling: computed (coupled engine), approximated with a stated validity, or
  neglected with a justification. Independently valid models are not assumed
  valid together (knowledge section I).

Energy is accounted per field and per step - input, stored, useful work,
dissipation and the residual of the balance - in the existing accounting
ledger, never in a second ledger.

## 9. Material-state transformation model

The state of matter in a process is a set of state variables in
`materialstate` (RES-FPM-007), at the level the model resolves (particle, cell,
region): feedstock identity; particle position, orientation, velocity and
temperature; contacts; packing fraction, porosity, local density; local
composition and concentration; surface chemistry; electrical, magnetic, optical
and mechanical properties; binder state; degree of polymerization and of
crosslinking; sintering and bonding state; and the consolidated material.

Each variable is reversible (held only while a field acts: an acoustic pattern,
a magnetorheological chain) or irreversible (a cure, a bond, a sintered neck).
A transition from temporary to permanent is a named retaining mechanism with
its model; without one, a process result is reported as a temporary
arrangement. A consolidated object states the mechanism that keeps its shape
after the fields are removed, and becomes a matter architecture with its
lineage (the process, its parameters and its records).

## 10. Fabrication process and consolidation model

There is one fabrication and consolidation architecture, this frame; a
milestone that fabricates (Prompt 40, REQ-CHAT-20261129-004, the first) adds no
second one. Its record is the **fabrication record** (RES-FPM-011), the
frame's process description, with four parts whose names and meaning are the
stable interface every implementation uses:

| Part | Holds | Rule |
|---|---|---|
| **feedstock** | the particles (material, size distribution, density, shape, the coupling properties of each field used: acoustic contrast factors, permittivity, susceptibility, absorption) and the carrier (fluid, gas or none), each value with unit, provenance and uncertainty | the coupling properties are those the interactions need (section 6); a missing property refuses the interaction |
| **field program** | the steps of section 8: sources, fields, drives in time, synchronization; per step the operation it performs (O1-O10) and its computed results (trajectories, positions against targets, contacts) | each result names the model that computed it and its validity; energy per field and step goes to the accounting ledger |
| **consolidation** | the retaining mechanism, its conditions, energy and time | "none modelled" until a mechanism has a model; never a label alone |
| **final structure** | geometry, material distribution, porosity and density where computed, measured properties, provenance | without a modelled retaining mechanism the result is a **temporary arrangement held by the field**; its stability after the fields are removed is calculated (the time to leave its tolerance under gravity, buoyancy and drag), not asserted |

Every value of the record carries its evidence origin (stated, simulated or
measured; section 13). Process state lives in `materialstate`, with the
temporary arrangement as reversible variables; a result that a modelled
mechanism consolidates becomes a matter architecture with its lineage.

Placement follows the layering rule. A field program's family-specific content
(acoustic sources and trajectories, for example) is computed and kept by the
coupling adapter that produces it, in `src/core/coupling`, and the record
refers to it; the record's own parts are physics-free. Processes are described
in `matter/Manufacturing` (kinds, constraints, process-induced state,
records): a field-assisted process kind is added there only together with a
model of its consolidation (RES-FPM-011), so that no label implies a
capability; until then the record lives with the milestone that computes its
field program.

The first implementation is the acoustic assembly of Prompt 40
(REQ-CHAT-20261130-016, `docs/physics/FABRICATION_RECORD.md`):
- `coupling/FabricationRecord`: the four parts, every value with its evidence
  origin, and the process state as a `materialstate` record whose positions are
  reversible;
- `coupling/FieldRemoval`: the stability after removal;
- `fabricationRecord` in `coupling/AcousticAssembly`: the adapter that fills the
  record.

The consolidation is "none modelled", and every named mechanism is refused.

## 11. The reference experiments

Both experiments share the process, material, field, evidence and reporting
architecture and keep their own physics (RES-FPM-012).

### VME-1: acoustic polymer assembly and UV consolidation

| Step | Physics (record) | What Resonant computes today | Missing |
|---|---|---|---|
| 1. characterized particle feedstock | contrast factors, size distribution | material values with provenance (`matter`, `materials`) | particle feedstock records |
| 2. carrier medium (liquid resin) | density, sound speed, viscosity, absorption | material values | temperature and conversion dependence |
| 3. acoustic manipulation | A1, A3 | the pressure and velocity fields (`acoustics`, `fdtd`); the radiation force on small spheres (`coupling::RadiationForceModel`) | particle dynamics and trapping (planned, Prompt 40 stages 4b, 5) |
| 4. 3D organization, trajectories | A1, A2 | nothing (data model `ParticleDataset` only) | particle dynamics with drag (planned, Prompt 40) |
| 5. local packing and contacts | A1 at high concentration | nothing | secondary forces, packing metrics |
| 6. photoinitiator activation | C1 (wavelength, irradiance, absorption, penetration depth) | absorption in planar layers only | a cure-dose model |
| 7. polymerization or crosslinking | C1 (kinetics, oxygen inhibition, shrinkage), D1, D2 | heat conduction | cure kinetics, shrinkage, the change of the acoustic medium |
| 8. final structure characterization | measured geometry, particle positions, mechanical integrity | laboratory imports and studies | measured datasets of such structures |

Documented quantities: particle distribution, acoustic field, trajectories,
local packing, photoinitiator absorption, wavelength, irradiance, exposure
time, cure depth, oxygen inhibition, conversion, cure shrinkage, final
geometry, mechanical integrity. Extensions: visible-light, NIR (two-photon,
upconversion) and other curing routes, each with its named mechanism (table B2
of the knowledge page). Status: **research-only**.

### VME-2: ultrasonic powder compaction and consolidation

| Step | Physics (record) | What Resonant computes today | Missing |
|---|---|---|---|
| 1-2. powder feedstock, size and shape distributions | - | material values | powder descriptions |
| 3. die geometry | - | geometry, structural meshes | - |
| 4. static pressure | E1 | structural statics of the die | the powder's response |
| 5. controlled vibration | E2 | harmonic response of horn and die (`mechanics`) | transfer of vibration into a powder |
| 6-8. rearrangement, contacts, deformation, densification | E1, E2 | Hertz contact, friction, J2 plasticity exist as pieces | a discrete-element or continuum compaction model |
| 9. optional sintering | E3 | heat conduction | sintering kinetics |
| 10. characterization | density distribution, microstructure, properties | laboratory | measured datasets |

Documented quantities: applied pressure, vibration frequency and amplitude,
contact mechanics, friction, particle deformation, porosity evolution, density
distribution, temperature, sintering conditions, microstructure, mechanical
properties. VME-2 is a dry, solid-contact process: it is never modelled as
acoustic manipulation in a liquid (knowledge record A6). Status:
**research-only**.

## 12. Scientific knowledge and evidence library

The knowledge page holds one record per mechanism with the fields of
RES-FPM-008; the literature page holds the verified references (RES-FPM-009),
with the verification of the request's ten starting references (two were
mislabelled journals, one a wrong PubMed id; all are recorded with what they
resolve to). Neither is read by code; the smallest future registry is described
on the literature page (RES-FPM-010).

## 13. Experimental validation framework

Evidence has three origins, never mixed (RES-FPM-013): **stated** (a value or
claim from a reference, with the reference), **simulated** (a Resonant
calculation, with its model, version and validity), **measured** (a
laboratory dataset, with instrument, calibration and uncertainty, through
`laboratory` and `experiments`). A process result is validated only by
measurement against a stated or simulated prediction, with an error budget
(`laboratory`). A simulation snapshot that looks stable is not evidence of
mechanical stability; sintering, bonding or consolidation is never claimed
without a model of its mechanism and a measurement. No experimental result is
invented, and proposed processes are not presented as demonstrated.

Every future solver of the discipline gets an independently calculated
reference test in the numerical reference registry (RES-REL-006); for example,
the radiation force in a one-dimensional standing wave has a closed form
(knowledge record A1).

## 14. Status

| Capability | Status |
|---|---|
| The discipline, operations, taxonomy, interaction, state, coordination, process and validation models | architecturally represented (this page; RES-FPM-001..013) |
| Acoustic field sources and distributions | implemented (reused) |
| Heat conduction, phase change | implemented (reused) |
| Material state, matter architectures, manufacturing descriptions and records, lineage | implemented (reused) |
| Coupled engine and energy ledgers | implemented (reused); the force couplings are planned |
| Electrostatics | partial (piezoelectric bodies only) |
| Acoustic radiation force and particle dynamics | implemented, Level 2 (Prompt 40 stages 4a, 4b, 5: `docs/physics/PARTICLE_DYNAMICS.md`, `docs/physics/ACOUSTIC_ASSEMBLY.md`) |
| The fabrication record, stability after field removal | implemented for acoustic assembly (Prompt 40 stage 6, `docs/physics/FABRICATION_RECORD.md`); consolidation none modelled |
| Electric and magnetic field synthesis | planned (needs the solvers of section 5) |
| Dielectrophoresis, electrophoresis, magnetophoresis, magnetic torque | research-only |
| Optical trapping, photopolymerization, cure depth, two-photon, upconversion | research-only |
| Powder compaction, ultrasonic consolidation, sintering | research-only |
| VME-1, VME-2 | research-only |
| Any field-programmable fabrication result | not physically or numerically validated |

## 15. Future implementation, smallest steps first

Each step is its own request with requirements, a model, a reference test and
evidence; none is begun here.

1. The acoustic radiation force on small spheres from the existing pressure
   and velocity fields (Gor'kov, with the viscous correction where it applies),
   refused outside `a << lambda`; reference test: the 1D standing-wave closed
   form. (Prompt 40.)
2. Particle trajectories under radiation force, drag, gravity and buoyancy,
   written as a `ParticleDataset`. (Prompt 40.)
3. A cure-dose evaluation for vat photopolymerization in `matter/Manufacturing`
   (Beer-Lambert attenuation and the working curve, parameters stated per
   resin), reported as the process-induced state "cure depth" with its basis.
4. An electrostatic and AC quasi-static solver for dielectric and conductive
   media (extending the electrode data of FPCM), then the dielectrophoretic
   force.
5. A magnetostatic solver with coils and permanent magnets, then the
   magnetophoretic force and the magnetic torque.
6. Powder compaction: fitted relations first (stated as fitted), discrete
   elements only with a validated contact law.
7. The machine-readable literature registry of the literature page.

## 16. Dependency map

```
 matter, materials, materialstate, manufacturing   (data: feedstock, state, process, result)
            |
 acoustics, fdtd, electromagnetics, thermal, mechanics   (field distributions; existing solvers)
            |
 coupling adapters (future: radiation force, dielectrophoresis, magnetophoresis, cure dose)
            |
 multiphysics (coupled programs, ledgers), accounting (energy)
            |
 optimization (field synthesis, inverse design)   laboratory, experiments (evidence)
            |
 visualization (fields, particles)  ->  services / automation  ->  app, Demo Studio
```

The physics domains do not include each other; a cross-domain force is an
adapter in `src/core/coupling` (the layering rule, `tools/check_layering.py`).
