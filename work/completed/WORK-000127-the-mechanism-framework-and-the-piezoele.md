# WORK-000127: The mechanism framework and the piezoelectric mechanisms

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-electrically-responsive-mate-req-chat-20261128-154.md
**Requirements:** RES-FPCM-007, RES-FPCM-008, RES-FPCM-009
**Evidence:** VER-000141
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T034502-1270105

## Scope

Prompt 36b, stage 2 - section 4 (electrically responsive material families): the
mechanism framework and the first physically defensible mechanisms, using the
existing piezoelectric infrastructure; the other families stay honest interfaces.

## Implementation

- **`src/core/coupling/FpcmMechanisms.{h,cpp}`** (new): the evaluation of a cell -
  the converse piezoelectric strain (geometric) and restrained prestress
  (effective) with the reduced-order field V / t; a shunted layer's complex
  effective modulus from open to short circuit, and its loss factor with a
  resistance; the envelope class of every control; the constants of the
  referenced tabulated material (mechanics/PiezoelectricMaterials' 31-mode
  reduction), replaced by the material's own parameters with their provenance.
- **`src/core/fpcm/Mechanisms.cpp`**: the two mechanisms marked implemented with
  their validity; the shunt's damping change listed.

## Tests

- `tests/core/test_fpcm_mechanisms.cpp` (new): the closed forms of the converse
  strain and prestress, linearity and sign, the envelope's classes and warnings,
  the material's own parameter replacing the tabulated one; the shunt's open,
  short and halfway values, the capacitance's monotonic effect, the resistive
  loss factor against its closed form over four decades and its maximum, the
  negative capacitance refused; the catalogue and the evaluators agree, an
  interface is refused with what it misses.
- The t2 run is linked below.

## Regression impact and documentation

- Additive.
- `docs/requirements/fpcm.md` (RES-FPCM-007..009), `docs/architecture/FPCM_ARCHITECTURE.md`
  (the mechanisms table), `IMPLEMENTATION_STATUS.md`, the manifest.

## Limitations

- Material-point relations: no structure is solved yet (the coupling to plates
  and the solved field follow, REQ-155..158).
- The field is uniform across the layer between full face electrodes until the
  solved potential replaces it (REQ-155).
- Linear about the poled state; ferroelectric switching, electroactive polymers,
  liquid crystals and electrorheological fluids remain interfaces.

## Traceability

REQ-CHAT-20261128-154 -> RES-FPCM-007, RES-FPCM-008, RES-FPCM-009 -> WORK-000127 -> evidence (pending)

## Transitions

- 2026-11-30T07:22:05.422850+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-30T08:54:16.051721+00:00 active -> completed by agent-dev-20261128212938-380e63
