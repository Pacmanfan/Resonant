# WORK-000074: The Electric Bell: the resonator resolved in space and the source's field on a grid

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-2-spatially-resolved-model-w-req-chat-20261128-065.md
**Requirements:** RES-BELL-018, RES-BELL-019
**Evidence:** VER-000069
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T120541-597039

## Scope

Prompt 30 (the Electric Bell), step 9 of 17: Part IV.2, the spatially
resolved model where the existing architecture supports it.

## Implementation

- **`src/core/mechanics/PiezoelectricSolid.{h,cpp}`:** `PiezoElementField`
  and the results' `elements` - strain, stress, electric field, electric
  displacement and polarization at each element's centre - and the harmonic
  result's nodal `potential`. The solutions themselves are unchanged.
- **`src/core/coupling/ElectricBellSpatial.{h,cpp}`** (new), on the existing
  piezoelectric finite elements and acoustic field grids.
  - `bellSpatialModel`: the resonator as a layered three-dimensional
    piezoelectric body with its electrodes, terminals and clamp, from the
    system's definition; refusals for what the elements cannot represent.
  - `bellSpatialModes`: short- and open-circuit modes and the coupling.
  - `solveBellSpatial`: the driven solution under the source's blocked
    pressure - displacement at every node, terminal voltage, current,
    charge, powers and their balance, the potential and the element fields -
    and the same fields of a static open-circuit solution under the same
    pressure amplitude; the body's frame in the scene (`bellSpatialFrame`).
  - `bellPressureField`: the source's field on a grid with the baffle's
    image, as an acoustic field result; `bellPressureSnapshot`: the field at
    an instant from switch-on (the wavefront, then the steady field).
- The load is a uniform pressure; the field's non-uniformity is reported and
  a strongly varying field is refused. The label is "spatially resolved".

## Tests

- `tests/core/test_bell_spatial.cpp` (new), seven cases: the finite-element
  modes between the narrow-beam values and the plate bounds; the driven
  solution's balance and its agreement with the reduced-order model at the
  same place in its own resonance; static stress and deflection against the
  beam formulas; the fields against the terminals (the field through the
  layer against the voltage, the displacement over the electrode against the
  charge, an open electrode's vanishing net flux), the strain's sign across
  the neutral axis and the frame; refusals; the field against source plus
  image; the instant's field against the wavefront and the steady phasor.
- `tests/core/test_reference_results.cpp`: `conversion.electric-bell-spatial`.
- The t2 run is linked below.

## Regression impact and documentation

- The piezoelectric results gain fields; their solutions are unchanged.
- `docs/physics/ELECTRIC_BELL.md` ("The spatially resolved model", with the
  measured narrow-beam error of the reduced models),
  `docs/verification/REFERENCE_RESULTS.md`, `IMPLEMENTATION_STATUS.md`, the
  requirement manifest.

## Limitations

- The air is not solved around the structure; no radiation; a uniform
  pressure on the face.
- One transducer layer with a tabulated tensor; a resistor, open or short.
- The element fields are evaluated at the elements' centres; sums over them
  carry the midpoint rule's error (5 % for the electrode's flux with twelve
  elements along the beam).
- A fully coupled spatial solution does not exist and is not claimed.

## Traceability

REQ-CHAT-20261128-065 -> RES-BELL-018, RES-BELL-019 -> WORK-000074 -> evidence (pending)

## Transitions

- 2026-11-29T16:42:13.043582+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T17:17:33.675374+00:00 active -> completed by agent-dev-20261128212938-380e63
