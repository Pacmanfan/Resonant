# WORK-000083: The struck bell: a Helmholtz resonator between the bell and the cantilever

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-29-should-the-struck-bell-demo-in-req-chat-20261129-009.md
**Requirements:** RES-BELL-028
**Evidence:** VER-000080
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T145238-2107504

## Scope

Owner's decision 3 for the struck hand bell (REQ-CHAT-20261129-006): include a
Helmholtz resonator between the bell and the cantilever, tuned to a bell
partial (bell -> sound -> Helmholtz resonator -> piezoelectric cantilever ->
load). The decision reached REQ-006 after it had been published, so this
request carries it (REQ-CHAT-20261129-007 was a duplicate and is rejected).

## Resolution

Owner's answer (relayed by the lead): "Yes, include it (bell -> sound ->
Helmholtz resonator -> piezoelectric cantilever -> load)." Design approved by
the lead: the mouth flush in the wall, the cantilever in the cavity's back
wall, the lumped Helmholtz model in time, tuned to the prime, one-way coupling
stated, the ledger through the resonator.

## Implementation

- **`src/core/coupling/HandBell.{h,cpp}`:**
  - `HandBellHelmholtz`, `tunedHelmholtz`: the resonator of
    `manipulators/Helmholtz` (neck 5 mm x 10 mm, cavity 15 mm in radius, its
    length found for the partial), integrated in time from the bell's
    blocked pressure at the mouth by fourth-order Runge-Kutta; the cavity's
    pressure, the gain at the partial, the sound's work at the mouth, the
    re-radiation, the neck's viscous loss, the stored energy and the
    residual; the cantilever's static volume compliance against the
    cavity's;
  - `ringHandBell`: the resonator between the face's pressure and the chain
    (options `helmholtz`, `helmholtzSpec`); the cantilever's face radiates
    into the cavity, so its radiation into air is off; the ledger's
    resonator terms;
  - for the demonstration (Pine's asks): `chainSystem` (the system as
    solved), the bell's frame (`origin`, `rotation`), `fieldAt` with each
    grid point's onset at its travel time, `fieldFrame`/`fieldDelay`,
    `threads`, `HandBellStrike::clapperVelocityOut`; the field grid's probes
    only on the main grid of the resolution check.

## Tests

- `tests/core/test_hand_bell.cpp`: the ringing case checks the resonator
  (its resonance at the prime, the cavity's pressure against half the gain
  times the mouth's, the energy balance at the mouth, the compliance ratio,
  the stated cavity drive); a new case shows the load receiving more than
  fifty times less without the resonator, its chain then verified with the
  face's radiation; the strike case checks the clapper's rebound velocity.
- The t2 run is linked below.

## Regression impact and documentation

- Additive: `ringHandBell` gains the resonator (on by default) and fields;
  nothing else changes.
- `docs/requirements/electric_bell.md` (RES-BELL-028),
  `docs/physics/ELECTRIC_BELL.md` ("The Helmholtz resonator"),
  `demos/scenarios/electric-bell.json` (the Helmholtz stage available),
  `docs/demos/DEMO_SCENARIOS.md`, `IMPLEMENTATION_STATUS.md`, the requirement
  manifest.

## Limitations

- Lumped: the neck and the cavity small against the wavelength; the losses
  at the tuned frequency (narrow band).
- One-way: the cantilever's motion does not load the cavity (its static
  volume compliance is 0.8 % of the cavity's; near its own resonance the
  drive is overstated). The chain's acoustic stage has no radiation term
  inside the cavity and is not marked verified, though its balance closes.

## Traceability

REQ-CHAT-20261129-009 -> RES-BELL-028 -> WORK-000083 -> evidence (pending)

## Transitions

- 2026-11-29T19:49:59.281938+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T20:06:02.759331+00:00 active -> completed by agent-dev-20261128212938-380e63
