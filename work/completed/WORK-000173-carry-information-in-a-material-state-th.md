# WORK-000173: Carry information in a material state: the material stage and its encoding (Prompt 37, stage 2)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-3-information-encoding-impleme-req-chat-20261128-164.md
**Requirements:** RES-PHC-057, RES-PHC-058, RES-PHC-059
**Decision:** ADR-000294
**Evidence:** VER-000177
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261202T121404-4104088

## Scope

Prompt 37, stage 2 of 10 (REQ-CHAT-20261128-164): the material stage of a cell and material-state encoding.

## Implementation

- **`coupling/ComputingMaterialState.{h,cpp}`** (new): `materialCell` (the commanded control and
  shunt of a cell from its setting), `cellResponse` through the field-programmable mechanisms,
  `propertyValue`; `MaterialSupport`, `MaterialEncodingSpec`, encoding and decoding of a value
  through the constitutive property, the round trip with accuracy, uncertainty and resolution.
- **Catalog**: the `material-state` encoding implemented; the design validates its support.

## Tests

- `ComputingMaterialState.*`; the reference-results registry row for `encodings.material-state`.

## Regression impact and documentation

- **Regression impact.** One more implemented encoding; other encodings unchanged.
- **Limitations:** quasi-static cells at material points; the readout uncertainty is the encoding's stated one.
- **Documentation.** `docs/computing/MATERIAL_STATE_ENCODING.md` (new); RES-PHC-057..059; the registry row.

## Traceability

REQ-CHAT-20261128-164 -> RES-PHC-057, RES-PHC-058, RES-PHC-059 -> WORK-000173 -> evidence (pending)

## Transitions

- 2026-12-01T00:07:39.660875+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-12-02T17:16:28.308065+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
