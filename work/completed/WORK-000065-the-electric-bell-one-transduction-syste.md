# WORK-000065: The Electric Bell: one transduction system and the coupled chain, harmonic and transient

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-3-4-coupling-architecture-pref-req-chat-20261128-062.md
**Requirements:** RES-BELL-011, RES-BELL-012, RES-BELL-013
**Decision:** ADR-000247
**Evidence:** VER-000064
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T070250-2654639

## Scope

Prompt 30 (the Electric Bell), step 6 of 17: Parts III.4 (a reusable
coupling architecture), III.5 (coupling validation) and IV (the reduced-order
reference model, fidelity labels, numerical stability). The spatially
resolved model of IV.2 is REQ-CHAT-20261128-065.

## Implementation

- **`src/core/conversion/Transduction.{h,cpp}`** (new): one linear
  electromechanical system, M q'' + D q' + K q + G e = f and
  E e' + A e = G^T q', with the damping split into structural and radiated
  and the electrical loss into useful and other.
  - A direct harmonic solve with its residual checked.
  - A fourth-order Runge-Kutta transient with the energy integrals carried
    by the same rule, a time-step limit, and the rectifier as a nonlinear
    port.
  - A partitioned iteration between structure and circuit, with Aitken
    relaxation and its convergence history.
  - Builders for a piezoelectric transducer (voltage state) and a
    moving-coil generator (current state).
- **`src/core/coupling/ElectricBellResponse.{h,cpp}`** (new): the chain from
  the source's field to the load, harmonic and transient, at reduced-order
  or modal fidelity; the forces from the pressure on the face, the
  radiation matrix, tip motion, strain, voltage, current, charge, powers,
  stored energies; the chain in the existing conversion stages with its
  evaluation; ratios with their denominators; assumptions, warnings and
  what lies outside the boundary.
- **The decision:** one transduction system and one accounting boundary.

## Tests

- `tests/core/test_transduction.cpp` (new), seven cases: the single-mode
  closed form and its power balance; the load acting back on the structure
  (short, open, matched, capacitive); the moving-coil generator against its
  electrical damping; the transient settling to the harmonic solution with a
  balance of fourth order; the free decay; the rectifier on the coupled
  system; the partitioned iteration agreeing where it converges and refused
  where it diverges.
- `tests/core/test_bell_response.cpp` (new), seven cases: the reference
  against the chain written out by hand; open and short circuit; power
  against load and frequency, the best efficiency elsewhere; the modal
  solution, its truncation and what is refused; the transient ring-up; a
  burst and a sweep; a compliant support.
- `tests/core/test_reference_results.cpp`: `conversion.transduction` and
  `conversion.electric-bell`.
- The t2 run is linked below.

## Regression impact and documentation

- New files only. The scenario's stage "field drives resonator" becomes
  available.
- `docs/physics/ELECTRIC_BELL.md` ("The coupled chain"), the new ADR,
  `docs/verification/REFERENCE_RESULTS.md`, `docs/demos/DEMO_SCENARIOS.md`,
  `IMPLEMENTATION_STATUS.md`, the requirement and decision manifests.

## Limitations

- Linear structure and transducer; the rectifier is the only nonlinearity.
- Reduced-order or modal; a spatially resolved solution of the whole chain
  is refused.
- One damping ratio for all modes.
- Above k L = 1 the face's radiation is left out and the acoustic stage is
  reported as incomplete.
- A transient evaluates the radiation resistance at the source's centre
  frequency.
- The ledger through the accounting studies and the time-dependent
  diagnostics are REQ-CHAT-20261128-063.

## Traceability

REQ-CHAT-20261128-062 -> RES-BELL-011, RES-BELL-012, RES-BELL-013 -> WORK-000065 -> evidence (pending)

## Transitions

- 2026-11-29T12:00:44.757367+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T12:12:53.320300+00:00 active -> completed by agent-dev-20261128212938-380e63
