# WORK-000056: The Electric Bell: the resonator's bending modes and the modal piezoelectric cantilever

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-2-3-mechanical-resonator-imple-req-chat-20261128-059.md
**Requirements:** RES-BELL-007, RES-BELL-008
**Decision:** ADR-000242
**Evidence:** VER-000058
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T043720-1504037

## Scope

Prompt 30 (the Electric Bell), step 3 of 17: Part II.3, the mechanical
resonator's reference model.

## Implementation

- **`src/core/mechanics/BeamModes.{h,cpp}`** (new): bending modes of a
  uniform beam by Rayleigh-Ritz with a shifted-Legendre basis: a clamped or
  spring-held root, a tip mass; frequencies, shapes, modal masses and
  stiffnesses, each mode scaled to unit tip deflection.
- **`src/core/mechanics/ModalHarvester.{h,cpp}`** (new): the piezoelectric
  cantilever with several modes from the lumped model's own specification;
  each mode's coupling from its slope across the electrode. The lumped model
  is reused for capacitances, damping and the connection.
- **`src/core/coupling/ElectricBell.{h,cpp}`:** the support's rotational
  stiffness as a parameter of the resonator (0: clamped), `bellModalModel`.
  The lumped description states that it ignores a compliant support.

## Tests

- `tests/core/test_beam_modes.cpp` (new), five cases: the clamped-free
  frequencies and shapes against the characteristic equation solved by
  bisection; the modal mass m'L/4; convergence of the basis and of the modal
  compliance sum; a tip mass and a root spring against their characteristic
  equations; the modal harvester against the lumped one; the strain node of
  the second mode and the electrode's charge cancellation.
- `tests/core/test_electric_bell.cpp`: the bell's modes, a soft and a stiff
  support, a tip mass, the JSON form.
- The t2 run is linked below.

## Regression impact and documentation

- New files; the bell's definition gains one field with a default that
  leaves every existing system unchanged.
- `docs/physics/ELECTRIC_BELL.md` ("The mechanical resonator"),
  `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- Euler-Bernoulli bending of a uniform, narrow beam.
- A rotational root spring only; a point tip mass.
- One damping ratio for all modes.
- The lumped (reduced-order) model stays clamped.

## Traceability

REQ-CHAT-20261128-059 -> RES-BELL-007, RES-BELL-008 -> WORK-000056 -> evidence (pending)

## Transitions

- 2026-11-29T08:52:13.699394+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T09:48:03.350801+00:00 active -> completed by agent-dev-20261128212938-380e63
