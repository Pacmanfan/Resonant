# WORK-000128: Electrodes, potentials and the solved control field

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-6-electrical-control-field-and-req-chat-20261128-155.md
**Requirements:** RES-FPCM-010, RES-FPCM-011, RES-FPCM-012
**Evidence:** VER-000142
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T035359-1354032

## Scope

Prompt 36b, stage 3 - section 6 (electrical control field and electrode
architecture): electrodes, channels, potentials and the electric field solved from
the electrical boundary-value problem with the existing piezoelectric solid.

## Implementation

- **`src/core/coupling/FpcmElectrostatics.{h,cpp}`** (new): a programmable region of
  a piezoelectric material built as a flat layered body (optional substrate, the
  piezoelectric layer), its electrodes as face segments wired to driven terminals
  and the ground; the coupled static solution of mechanics/PiezoelectricSolid; per
  cell the mean, minimum and maximum field beside the reduced-order V / t; the
  channels' charges and supplied energy checked against the stored energy; the
  envelope classes of the channels and the largest field; the field as an actual
  state snapshot.

## Tests

- `tests/core/test_fpcm_electrostatics.cpp` (new): full electrodes give the uniform
  field (2 %) and the energy closes (1e-6); a segmented electrode's field under it
  and its decay beyond (under 5 % two cells away), its edge concentration; two
  channels superpose; the envelope flags a voltage outside the validated range; an
  unknown channel is refused; the snapshot validates in the workspace.
- The t2 run is linked below.

## Regression impact and documentation

- Additive.
- `docs/requirements/fpcm.md` (RES-FPCM-010..012), the architecture page,
  `IMPLEMENTATION_STATUS.md`, the manifest.

## Limitations

- The potential exists only in the piezoelectric layer: other dielectric layers and
  the surrounding air carry none; electrodes are surfaces without thickness.
- Static (quasi-static) fields; no free charge, no breakdown physics (the envelope
  states the limits).
- Rectangular electrodes on the top and bottom faces of a flat region.

## Traceability

REQ-CHAT-20261128-155 -> RES-FPCM-010, RES-FPCM-011, RES-FPCM-012 -> WORK-000128 -> evidence (pending)

## Transitions

- 2026-11-30T07:22:17.379465+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-30T08:54:35.843369+00:00 active -> completed by agent-dev-20261128212938-380e63
