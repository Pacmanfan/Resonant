# WORK-000094: Programmable structures stage 1: audit, design definition, configurations, identity

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-35-programmable-matter--req-chat-20261128-133.md
**Requirements:** RES-PGM-001, RES-PGM-002, RES-PGM-003, RES-PGM-004, RES-PGM-005, RES-PGM-006, RES-PGM-007, RES-PGM-008
**Decision:** ADR-000258
**Evidence:** VER-000092
**Test-Suites:** core, layering, audits
**Test-Run:** 20261129T194019-474124

## Scope

REQ-CHAT-20261128-133, stage 1 of 10 of Prompt 35 (programmable matter and reconfigurable
wave structures): the architectural reconnaissance (section 2), the programmable physical
configuration as a reusable data model (section 3: design definition and current
configuration, the versioned configuration model, transitions recorded, never teleported),
component identity (section 4.1) and versioned serialization (section 24).

## Implementation

- Audit: `docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md` - eighteen areas read in
  the sources and tests (architected matter, metastructures, adaptive systems, lumped and
  nonlinear dynamics, structural mechanics, meshing and revisions, material state, graded
  materials, interfaces, acoustics and FDTD, piezoelectric models, actuators, optimization,
  laboratory, visualization, Demo Studio, persistence, manufacturing and CAD), the missing
  capabilities and the stage that builds each, the architecture.
- `src/core/programmable/ProgrammableStructure.{h,cpp}`: components (kind, rigid frame, shape,
  mass properties, referenced material, material states with their mechanism, parameters with
  units, stow mechanism, creating revision), joints (fixed, revolute, prismatic), connections
  with states whose engagement is the physical meaning (disconnected, contact, compliant,
  rigid, controlled), mechanisms (actuator, manual, material), sensors, configuration states,
  configurations, transition records, design history, retired ids.
- `src/core/programmable/StructureDesign.{h,cpp}`: the design and state rules; edits that
  validate first, refuse without changing anything, bump the revision and record the history;
  generated ids that skip used and retired ids; removal refused while the design uses an item;
  stale configurations reported, never rewritten.
- `src/core/programmable/Configurations.{h,cpp}`: forward kinematics of the joint tree,
  content-keyed geometry, material and topology revisions (`optimization::contentKey`), save,
  define, remove, restore, set the current state (recorded as an idealized transition caused
  by the designer), comparison by physical differences with their mechanisms and the
  unexplained ones.
- `src/core/programmable/Serialization.{h,cpp}`: the versioned document (schema history through
  the project's `migrateDocument`; newer schemas and invalid structures refused) and the
  project extension `programmable`.
- `tools/check_layering.py`: `src/core/programmable` includes no physics domain and no coupling.

## Tests

- Core: `ProgrammableStructure.*` (12 cases): the design from components, joints, connections
  and mechanisms with one revision per edit; twelve kinds of invalid edits refused without
  change (two parent joints, a cycle, unknown references, a compliant state without stiffness,
  a switchable connection without mechanism, a controlled state without an actuator, a rigid
  state with a stiffness, a unit that does not parse, a scaled frame, a material state without
  mechanism, the ground as an id, a joint driven by a material mechanism) and removals of used
  items; identity through motion, retired ids never reused, replacement keeping provenance;
  forward kinematics against hand-computed poses (a prismatic slide, a revolute cover turned by
  90 degrees, a two-level chain); invalid states; save, restore and comparison (joint change,
  displacement equal to the stroke, rotation of pi/2, the cover's chord of 2 cm * sqrt 2,
  connection and boundary engagements, material and service changes, each with its
  mechanism); an unexplained passive-joint change; revisions keyed by what changed; stale
  configurations after a design edit; the record of state changes; the document round trip
  and refusals; project save and load.
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- A new module; no existing code changes behaviour. `tools/check_layering.py` gains one module
  in the domain-independent list.
- Documentation: `docs/requirements/programmable_structures.md` (RES-PGM-001..008), ADR-000258,
  `docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md`,
  `docs/programmable/CONFIGURATION_MODEL.md`, `docs/requirements/requirements.txt`,
  `docs/decisions/decisions.txt`, `DECISIONS.md`, `docs/README.md`,
  `docs/architecture/roadmap.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Joint trees only: closed loops, contact and interference checks are stage 2.
- Mechanisms and sensors are described, not modelled; transitions so far are idealized.
- No analysis reads a configuration yet, and there is no service, API or workspace yet
  (stages 4 to 8). All stated in `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CHAT-20261128-133 -> RES-PGM-001, RES-PGM-002, RES-PGM-003, RES-PGM-004, RES-PGM-005, RES-PGM-006, RES-PGM-007, RES-PGM-008 -> WORK-000094 -> evidence (pending)

## Transitions

- 2026-11-29T23:05:57.712900+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-30T00:58:43.748105+00:00 active -> completed by agent-dev-20261129104852-c8369e
