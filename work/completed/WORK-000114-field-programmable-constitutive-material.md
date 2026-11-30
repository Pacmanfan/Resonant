# WORK-000114: Field-programmable constitutive materials: the audit, the architecture and the material-state foundation

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-36-field-programmable-c-req-chat-20261128-153.md
**Requirements:** RES-FPCM-001, RES-FPCM-002, RES-FPCM-003, RES-FPCM-004, RES-FPCM-005, RES-FPCM-006
**Decision:** ADR-000279
**Evidence:** VER-000118
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T021005-272681

## Scope

Prompt 36 (the second: field-programmable constitutive materials), stage 1 -
sections 1-3: the audit of the existing infrastructure before the model, the
architecture of the Field-Programmable Constitutive Material System, and the
material-state foundation. The stages REQ-CHAT-20261128-154..162 follow.

## Implementation

- **`docs/architecture/FPCM_ARCHITECTURE.md`** (new): the audit (what exists, what
  it is reused for, what was not found), the dependency map, the change kinds, the
  mechanisms the current solvers can carry and those that need new physics, the
  data model and the stages.
- **`src/core/fpcm/FieldProgrammableMaterial.{h,cpp}`** (new, a data module: no
  physics domain, no coupling): field-responsive materials (a referenced material,
  a mechanism, state variables, control inputs, parameters with provenance and
  uncertainty, a transition law, an operating envelope, a calibration profile; a
  content revision), programmable regions with addressable cells and electrodes,
  control channels with limits, commanded/actual/measured state snapshots bound to
  a material revision and a model configuration (stale ones reported), the
  operating envelope's classification, the project extension `fpcm`.
- **`src/core/fpcm/Mechanisms.{h,cpp}`** (new): the mechanisms catalogue - every
  family of Prompt 36 with its mechanism, controls, state, property changes (kind
  and physical relation), required solvers, existing infrastructure and what is
  missing; all "interface" at this stage.
- `tools/check_layering.py`: `src/core/fpcm` joins the data modules.

## Tests

- `tests/core/test_fpcm_architecture.cpp` (new): creation, serialization (also
  through the project), the revision following the definition and not the state,
  stale snapshots; refusals (an unknown mechanism, a control the mechanism has no
  relation for, cells, unknown state variables, missing revision, electrodes
  outside, channel limits beyond the hard limits, transition parameters, nested
  ranges); the envelope's four classes; the catalogue's honesty and change kinds.
- The t2 run is linked below.

## Regression impact and documentation

- New module and files only; the layering check gains one data module.
- `docs/requirements/fpcm.md` (RES-FPCM-001..006, new), the ADR,
  `docs/README.md`, `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- No mechanism is implemented at this stage: the catalogue's entries are
  interfaces, each naming what is missing (REQ-154 implements the first).
- Addressable cells are a regular grid over a rectangular region; other layouts
  come with the electrode architecture (REQ-155) and the property fields (REQ-157).

## Traceability

REQ-CHAT-20261128-153 -> RES-FPCM-001, RES-FPCM-002, RES-FPCM-003, RES-FPCM-004, RES-FPCM-005, RES-FPCM-006 -> WORK-000114 -> evidence (pending)

## Transitions

- 2026-11-30T06:04:43.364594+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-30T07:20:45.952032+00:00 active -> completed by agent-dev-20261128212938-380e63
