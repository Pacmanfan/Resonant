# WORK-000086: The Helmholtz resonator and the cantilever solved together, two-way

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-29-the-helmholtz-resonator-s-junc-req-chat-20261129-011.md
**Requirements:** RES-BELL-028
**Evidence:** VER-000082
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T154623-2576966

## Scope

BUG (HIGH), found by the demonstration track: the Helmholtz resonator of
REQ-CHAT-20261129-009 drove the cantilever with its cavity's pressure but the
cantilever's swept volume never loaded the cavity (one-way). With the
reference struck bell the cantilever took about 7 times more energy than the
sound delivered at the mouth: the junction created energy. The static
compliance ratio (0.8 %) hid it; near the common resonance the cantilever's
dynamic compliance is about its quality factor times larger. Required: the
cavity and the cantilever two-way, and a junction test that the energy
entering each stage equals what leaves the previous one.

## Implementation

- **`src/core/coupling/HandBell.{h,cpp}`:**
  - `solveCavityChain`: the neck, the cavity, the reduced-order cantilever
    and the linear load in one system, integrated by fourth-order
    Runge-Kutta from the bell's blocked pressure at the mouth (linear
    between its samples), the energies carried along by the same rule:
    M X'' + R X' + p_c = p_mouth, p_c = (X + a q) / C,
    m q'' + c q' + k q + theta V = -a p_c, E V' + A V = theta q';
  - the chain's report has three stages, helmholtz-resonator -> resonator
    -> transducer-and-circuit; each join compares two numbers computed
    independently (what a stage passes on from its own balance, what the
    next one receives from its own terms), so a one-way junction fails it;
  - `cavityChainHarmonic`: the same equations steady at one frequency (the
    load's power per squared mouth pressure, the cavity's gain);
  - `tunedCavityForLoad`: the cavity's length that gives the load the most
    power at the partial with the cantilever acting back (the default);
  - `HandBellHelmholtz` gains `workOnBeam` and `coupledGain`; its residual
    is the resonator's own balance including the work on the face;
  - `ringHandBell` uses the coupled solve; `faceWork` is the work on the
    cantilever's face; a rectifier load is refused in this path.

## Tests

- `tests/core/test_hand_bell.cpp`:
  - the ringing case checks each junction (mouth work = re-radiated +
    viscous + stored + work on the face; the work on the face = the
    cantilever's damping + store + transferred; transferred = load +
    circuit loss + store, each to 1e-6), the load below the mouth work,
    both chain links joined, the coupled gain far below the empty cavity's;
  - a new case drives the coupled pair with a steady tone at the
    cantilever's frequency and off it and compares the load's power and the
    cavity's pressure with the steady solution (1 % and 2 %), and checks
    that a rectifier is refused;
  - the case without the resonator now expects more than five times less.
- The t2 run is linked below.

## Regression impact and documentation

- `ringHandBell`'s resonator numbers change (they were wrong); its fields
  are kept and two are added.
- `docs/requirements/electric_bell.md` (RES-BELL-028 two-way),
  `docs/physics/ELECTRIC_BELL.md` ("The Helmholtz resonator", corrected
  numbers), `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- Lumped resonator (neck and cavity small against the wavelength), its
  resistances at its own resonance; the cantilever reduced-order (its
  static shape); the load linear.
- The resonator's re-radiation does not change the bell's sound at the
  mouth (the bell is far).
- The cantilever stays tuned to the prime alone and the cavity is chosen
  for it; the two coupled resonances (about 760 and 830 Hz) give the load
  more power than the prime between them, so a joint retuning would gain
  more; it is not done here.

## Traceability

REQ-CHAT-20261129-011 -> RES-BELL-028 -> WORK-000086 -> evidence (pending)

## Transitions

- 2026-11-29T20:21:25.878104+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T20:59:10.729805+00:00 active -> completed by agent-dev-20261128212938-380e63
