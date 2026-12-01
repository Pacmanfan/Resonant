# Field-programmable matter engineering (RES-FPM)

**Owner of:** `RES-FPM-001..013`

**Request:** REQ-CHAT-20261129-005 (Prompt 41: field-programmable matter
engineering - architecture, scientific foundations and the research framework;
implementation is not its objective).
**Decision:** ADR-000287. **Architecture:**
`docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md`.
**Knowledge:** `docs/materials/FIELD_MATERIAL_INTERACTIONS.md`.
**Literature:** `docs/materials/FIELD_PROGRAMMABLE_MATTER_LITERATURE.md`.

**Builds on:** `fpcm.md` (field-programmable constitutive materials, RES-FPCM),
`programmable_structures.md` (RES-PGM), `architected_matter.md` (matter,
manufacturing processes and records, RES-FAM), `material_state.md` (RES-DMS),
the acoustic, electromagnetic, thermal and mechanical requirements of the
solvers it names, the accounting and coupled-engine requirements (RES-ACC,
RES-CEME), and the reference-results registry (RES-REL-006).

These requirements govern the architecture and the documentation of the
discipline and every later implementation in it. They state no capability that
Resonant has: what exists is listed with its status in the architecture
(section 14), and **Resonant does not perform field-programmable fabrication**.
Verification of this request is by documentation review and the documentation
audits (`scripts/doc_integrity.py`, `scripts/drift_detect.py`); the later
implementations are verified by their own tests and reference results.

### RES-FPM-001 — The discipline and the audit before it

Field-programmable matter engineering is a discipline of Resonant, recorded in
`docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md`: the founding
principle (position, orientation, internal organization, density, interfaces,
bonding and final properties of matter can be engineered through controlled
interactions with external fields), its relation to field-programmable
constitutive materials and to programmable structures, and the audit of what
exists, with each capability's status. Existing infrastructure is reused, not
duplicated: fields from the existing solvers, state in `materialstate`,
results in `matter`, processes in `matter/Manufacturing`, couplings and energy
in `multiphysics` and `accounting`, evidence in `laboratory`.

### RES-FPM-002 — Operations are distinct

The operations transport, positioning, orientation, concentration and
packing, contact formation, compaction and densification, bonding, thermal
transformation and sintering, polymerization and crosslinking, and
consolidation and characterization are distinct. A process states which
operation each of its mechanisms performs; an operation is attributed to a
mechanism only where the mechanism's knowledge record says it can perform it.
Positioning is not compaction, alignment is not bonding, heating is not
controlled polymerization, a temporary arrangement is not a stable structure,
and a visible concentration of particles is not a mechanically coherent object.

### RES-FPM-003 — The external-field taxonomy and the source-to-result chain

The field families acoustic, optical (UV, visible, near and mid infrared),
electric, magnetic, thermal and mechanical, with the sub-mechanisms of the
knowledge page, and the extension points plasma, flow and shear,
reaction-diffusion and centrifugal (documented, not modelled), are the
taxonomy. A field enters a process through the chain field source, field
distribution, material interaction, physical response, material-state change,
observable result. A source states its family, geometry and frame, boundary
conditions, drive (frequency, amplitude or intensity, phase, polarization or
orientation, time program) and limits; a distribution is prescribed (with its
origin) or calculated by a named solver, with its gradients, time dependence,
validity and uncertainty. Field data use the existing coupled-engine and
visualization representations.

### RES-FPM-004 — Field-material interactions are calculated couplings

An interaction names the field family and distribution, the material
properties it needs (with unit, provenance and uncertainty), the coupling
mechanism, the resulting force or torque, energy deposition, heat or reaction
rate calculated from that mechanism, the material response, its validity
conditions and the uncertainty. A field intensity is never used as a force; a
material lacking the coupling property feels no force; a uniform field gives
no net dielectrophoretic or magnetophoretic force; orientation is not
translation; photothermal heating is not photochemical activation; outside its
validity an interaction is refused or reported as unsupported (the operating
envelope levels of RES-FPCM).

### RES-FPM-005 — Field synthesis and inverse field design

Shaping fields by their sources is an explicit future capability for the
acoustic, electric, magnetic and optical families: arrays and holograms;
electrode arrays with independent potentials and phase-controlled AC; coil
arrays, electromagnets, permanent-magnet geometries and soft magnetic
structures; focused, multiple and holographic beams. Inverse design states its
target (distribution, orientation, dose, density) and runs through the
existing optimization frameworks; a desired field is never assumed realizable,
and every design reports the source limits, boundary conditions, power,
heating, stability, resolution and the achieved field against the target.

### RES-FPM-006 — Multi-field coordination

A field program coordinates fields in sequential or simultaneous steps with
time-dependent drives, synchronization and, where implemented, feedback. For
every pair of fields acting together it states whether their coupling is
computed, approximated with a stated validity, or neglected with a
justification; independently valid models are not assumed valid together.
Energy is accounted per field and per step (input, stored, useful work,
dissipation, residual) in the existing accounting ledger.

### RES-FPM-007 — Material-state transformation

The state of matter in a process is a set of `materialstate` variables
(feedstock, particle position, orientation, velocity, temperature, contacts,
packing fraction, porosity, local density, composition and concentration,
surface chemistry, electrical, magnetic, optical and mechanical properties,
binder state, degree of polymerization and crosslinking, sintering and bonding
state, the consolidated material), each reversible or irreversible. A
temporary configuration becomes permanent only through a named retaining
mechanism with a model; a consolidated object states the mechanism that keeps
its shape after the fields are removed and becomes a matter architecture with
its lineage.

### RES-FPM-008 — Scientific knowledge records

`docs/materials/FIELD_MATERIAL_INTERACTIONS.md` holds one record per mechanism
with: the mechanism, its governing equations with every variable and its SI
unit, assumptions and scale, material requirements, field families and
couplings, numerical approaches, validity limits and failure modes, what
Resonant computes for it today (with its status), research gaps, and its
references. It distinguishes the UV, visible, near-infrared and mid-infrared
routes, photochemical from photothermal processes, radiation-force from
streaming-driven acoustic transport, and sustained compression from
oscillatory acoustic pressure.

### RES-FPM-009 — Verified literature

`docs/materials/FIELD_PROGRAMMABLE_MATTER_LITERATURE.md` holds the references
in subject collections (acoustic manipulation, optical manipulation,
photopolymerization, electric-field and magnetic-field manipulation,
field-assisted manufacturing, powder compaction and ultrasonic consolidation,
multi-field coupling, thermal). Every reference was checked against the
registry its DOI or PubMed id resolves through before it was registered, and
keeps its full title, all authors, publication, year, DOI and stable URL, its
kind, a summary of the registry's abstract (or the statement that none was
available, in which case it supports nothing beyond its title), and the concept
it bears on. Bibliographic information is never written from memory; a
reference whose metadata could not be verified is not registered; a mislabelled
reference is recorded with what it resolves to.

### RES-FPM-010 — The reference library's future registry

The library is documentation that no code reads. The smallest useful registry
- the same records as data, a test that each has a DOI or a stated reason, and
that every cited reference id exists - is recommended and not built; it is
added by its own request when code needs references.

### RES-FPM-011 — Fabrication processes and consolidation

There is one fabrication and consolidation architecture. Its fabrication
record has four parts, a stable interface for every milestone that fabricates:
the feedstock (particles and carrier with the coupling properties of each field
used), the field program (the steps of RES-FPM-006, each with the operation it
performs and its computed results, each result naming its model and validity),
the consolidation (retaining mechanism, conditions, energy, time; "none
modelled" until a mechanism has a model) and the final structure (geometry,
material distribution, porosity and density where computed, measured
properties, provenance). Without a modelled retaining mechanism the result is a
temporary arrangement held by the field, and its stability after the fields are
removed is calculated, not asserted. Every value carries its evidence origin
(RES-FPM-013). Family-specific field-program content is kept by the coupling
adapter that computes it; processes are described in `matter/Manufacturing`,
where a field-assisted process kind is added only together with a model of its
consolidation, so that no label implies a capability.

### RES-FPM-012 — The reference experiments VME-1 and VME-2

VME-1 (acoustic polymer assembly and UV consolidation) and VME-2 (ultrasonic
powder compaction and consolidation) are represented in the architecture with
their workflow steps, the physics of each step, what Resonant computes for it
today and what is missing, and the quantities to document. They share the
process, material, field, evidence and reporting architecture and keep their
own physics: VME-2 is a dry, solid-contact process and is never modelled as
acoustic manipulation in a liquid. Both are research-only.

### RES-FPM-013 — Evidence and model validity

Evidence is stated (from a reference), simulated (a Resonant model, with its
validity) or measured (a laboratory dataset with its calibration and
uncertainty), and the three are never mixed. A process result is validated
only by measurement against a prediction with an error budget. No experimental
result is invented; a proposed process is never presented as demonstrated; a
simulation snapshot that looks stable is not evidence of mechanical stability;
sintering, bonding or consolidation is never claimed without a model of its
mechanism; model validity and scale limits are stated. Every future solver of
the discipline has an independently calculated reference test in the numerical
reference registry.
