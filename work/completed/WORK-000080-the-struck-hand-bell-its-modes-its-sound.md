# WORK-000080: The struck hand bell: its modes, its sound from its own surface, the chain it drives

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-29-i-would-have-expected-to-see-a-req-chat-20261129-006.md
**Requirements:** RES-BELL-024, RES-BELL-025, RES-BELL-026, RES-BELL-027
**Evidence:** VER-000078
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T142737-1883232

## Scope

The owner's reaction to Demonstration I: "I would have expected to see an
actual bell being struck. This is not what we agreed on." The Electric Bell
must start from a real bell: geometry, struck, ringing in its calculated
modes, radiating from its own surface, its sound driving the resonator,
transducer and load.

## Resolution

Owner's decisions (relayed by the lead, 2026-11-29):
1. The bell is a hand bell struck by its clapper.
2. The bell's computed ringing must be heard in the demonstration -
   computed, labelled, nothing recorded or invented.
The demonstration itself is integrated by REQ-CHAT-20261128-048 (p30-demo);
this request delivers the physics and the interface it builds on.

## Implementation

- **`src/core/coupling/HandBell.{h,cpp}`** (new):
  - `HandBell`: the definition (illustrative profile, bronze, clapper,
    strike, damping, mesh) with `reference()`, JSON;
  - `handBellBody`, `handBellModes`: the shell of revolution on the layered
    solid's 20-node elements, clamped at the crown; the modes classified by
    kind, nodal diameters and circles, degenerate partners, the strike
    point's participation;
  - `strikeHandBell`: the Hertz contact of the clapper through the modal
    bell (fourth-order Runge-Kutta to separation), force in time, energies;
  - `ringHandBell`: the bell hung beside the resonator's face, its kept
    partials' sound by the full-wave solver (transfers to the face and a
    listener, optional field grid, radiated power two ways), the pressures
    in time as their sum, the cantilever retuned to the prime and driven by
    the face's pressure, the ledger from the strike to the load,
    `displacementAt` and `fieldAt` for the views;
  - the radiated numbers' uncertainty: every partial run again on a grid
    1.4 times coarser, the change stated (the grid resolves the bell's
    radius by at least six cells, as the helper's sphere and dipole checks
    require);
  - `writeHandBellSound`: the listener's pressure as a 16-bit WAV, its full
    scale stated.
- **`src/core/coupling/SurfaceRadiation.{h,cpp}`** (new, drafted by the
  helper agent Rowan, adopted): a vibrating surface's sound at one
  frequency by the full-wave solver - the body rigid on the grid, the
  surface's volume velocity injected next to it, an optional rigid wall,
  the lock-in over whole periods, the power through a box and from the
  surface.
- **`src/core/coupling/ElectricBellResponse.{h,cpp}`:** `BellPressureInput`
  and a `solveBellTransient` driven by a given blocked pressure; the
  pathways and ratios that belong to a prescribed source are not claimed
  then.

## Tests

- `tests/core/test_hand_bell.cpp` (new), four cases: the revolved mesh
  against a thin ring's closed form; the bell's modes classified and
  converged; the strike against the rigid-wall Hertz time with its energy
  balance; the ringing heard at the listener at its partials' frequency,
  silent at the face until the sound arrives, driving the verified chain,
  with the ledger, the motion and the WAV file.
- `tests/core/test_surface_radiation.cpp` (new): a pulsating sphere against
  the closed form (amplitude, phase, power), an oscillating sphere's dipole
  null, a monopole doubled on a rigid wall, a thin shell reported and bad
  input refused.
- `tests/core/test_bell_response.cpp`: a plane wave's sampled blocked
  pressure drives the chain as the source does.
- `tests/core/test_reference_results.cpp`: `conversion.hand-bell`,
  `conversion.surface-radiation`.
- The t2 run is linked below.

## Regression impact and documentation

- New files; the chain's existing solutions are unchanged (the driven
  variant is a separate entry).
- `docs/requirements/electric_bell.md` (RES-BELL-024..027),
  `docs/physics/ELECTRIC_BELL.md` ("The struck hand bell"),
  `docs/verification/REFERENCE_RESULTS.md`, `docs/demos/DEMO_SCENARIOS.md`,
  `demos/scenarios/electric-bell.json` (the bell's modes and its sound are
  available), `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- The profile and the bronze constants are illustrative; no measured bell
  exists and none is implied.
- The damping ratio is assumed; the crown is clamped rigidly by the handle.
- The coupling is one-way; the sound is a sum of lightly damped partials,
  the strike's own transient is not resolved in it.
- The bell's wall is at least one grid cell thick in the full-wave runs;
  the radiated numbers carry the change between two resolutions as their
  uncertainty (about 15 to 20 % for the reference).

## Traceability

REQ-CHAT-20261129-006 -> RES-BELL-024, RES-BELL-025, RES-BELL-026, RES-BELL-027 -> WORK-000080 -> evidence (pending)

## Transitions

- 2026-11-29T19:12:29.591219+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T19:40:08.809802+00:00 active -> completed by agent-dev-20261128212938-380e63
