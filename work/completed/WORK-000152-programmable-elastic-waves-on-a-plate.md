# WORK-000152: Programmable elastic waves on a plate

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-8-programmable-elastic-wave-en-req-chat-20261128-158.md
**Requirements:** RES-FPCM-020, RES-FPCM-021, RES-FPCM-022, RES-FPCM-023
**Evidence:** VER-000160
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T190107-4046743

## Scope

Prompt 36b, stage 6 - sections 8 and 9: programmable elastic waves - the wave field
of a structure with addressable patches, how their electrical state changes
propagation, and quantitative objectives (energy in a target, suppression, the
location of the largest energy density).

## Implementation

- **`src/core/coupling/FpcmWaves.{h,cpp}`** (new): the plate (substrate, region
  placement, element size, absorbing border), each patch cell's laminate with the
  shunted patch's dilatational stiffening and its loss, the Kirchhoff-plate model
  with per-element equivalent materials, a line or point source, the direct
  harmonic solution, the kinetic energy by element and over targets, the power
  balance, and the comparison of two fields.

## Tests

- `tests/core/test_fpcm_waves.cpp` (new): on a bare plate the elements per
  wavelength, the power balance (1e-6) and the solved wavenumber (5 %); open
  patches stiffer than shorted ones at equal mass, the optimal resistance's loss
  factor, a resistive band's suppression behind it with the power still balanced;
  a half-open configuration bending the wave towards the slower half; the
  prestress mechanism refused.
- The t2 run is linked below.

## Regression impact and documentation

- Additive.
- `docs/requirements/fpcm.md` (RES-FPCM-020..023), the architecture page,
  `IMPLEMENTATION_STATUS.md`, the manifest.

## Limitations

- Kirchhoff plates (thin; no shear deformation or rotary inertia), equivalent
  isotropic cells (the laminate's D11, D12), perfect bonding, no electrode mass.
- The absorbing border reflects a little; the comparisons are on the same plate.
- No geometric stiffness: the converse-strain (prestress) mechanism's effect on
  flexural waves is not computed.
- All plate and patch values are illustrative.

## Traceability

REQ-CHAT-20261128-158 -> RES-FPCM-020, RES-FPCM-021, RES-FPCM-022, RES-FPCM-023 -> WORK-000152 -> evidence (pending)

## Transitions

- 2026-11-30T08:55:35.889584+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-30T16:52:20.329303+00:00 active -> verification by agent-dev-20261128212938-380e63: master merged (the duplicate WORK-000114 row removed); the batch is re-applied and re-verified
- 2026-11-30T16:52:21.359519+00:00 verification -> active by agent-dev-20261128212938-380e63: re-applied on merged master; awaiting its t2
- 2026-12-01T00:01:37.784946+00:00 active -> completed by agent-dev-20261128212938-380e63
