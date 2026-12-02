# WORK-000172: Programmable physical computing: the audit and the model (Prompt 37, stage 1)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-37-programmable-wave-fi-req-chat-20261128-163.md
**Requirements:** RES-PHC-053, RES-PHC-054, RES-PHC-055, RES-PHC-056
**Decision:** ADR-000294
**Evidence:** VER-000176
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261202T115808-3918624

## Scope

Prompt 37, stage 1 of 10 (REQ-CHAT-20261128-163): the audit of programmable physical computing and the
architecture that extends Prompt 36's physical computing with the field-programmable constitutive
materials (ADR-000294).

## Implementation

- **`computing/PhysicalComputing.h`**, **`ComputingDesign`**, **`ComputingCatalog`**: programmable elements
  on a device (target, parameter, region, cells, geometry, material revision), material-state
  settings on a configuration, the material layer, the catalog section of programmable geometries
  (`axial-strip`, specified), the transfer-relationship record; `checkMaterialReferences` against
  the project's field-programmable materials with staleness by revision.
- **Backends**: a device with programmable elements is refused until its stage executes it.

## Tests

- `ProgrammableComputingModel.*` (`tests/core/test_programmable_computing_model.cpp`, shared fixture
  `tests/core/ProgrammableComputingFixture.h`); `PhysicalComputingModel.*` with the eleventh layer.

## Regression impact and documentation

- **Regression impact.** Designs without programmable elements read, validate and key as before; the layer count grows to eleven.
- **Limitations:** references and records only: no programmed element is computed in this stage.
- **Documentation.** `docs/architecture/PROGRAMMABLE_PHYSICAL_COMPUTING_ARCHITECTURE.md` (new); RES-PHC-053..056; ADR-000294; the README's
  physical-computing lines consolidated into one.

## Traceability

REQ-CHAT-20261128-163 -> RES-PHC-053, RES-PHC-054, RES-PHC-055, RES-PHC-056 -> WORK-000172 -> evidence (pending)

## Transitions

- 2026-12-01T00:07:16.553857+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-12-02T17:15:46.244463+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
