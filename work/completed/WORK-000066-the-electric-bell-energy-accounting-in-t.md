# WORK-000066: The Electric Bell: energy accounting in the one ledger, in time, with diagnostics

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-v-energy-accounting-the-e-req-chat-20261128-063.md
**Requirements:** RES-BELL-014, RES-BELL-015
**Decision:** ADR-000247
**Evidence:** VER-000066
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T104006-3987488

## Scope

Prompt 30 (the Electric Bell), step 7 of 17: Part V, energy accounting.

## Implementation

The chain, its stage balances and the ratios came with the coupled solution
(REQ-CHAT-20261128-062). This request integrates them with the accounting
framework and adds the pathways, the time-dependent and the diagnostic parts.

- **`src/core/coupling/ElectricBellResponse.{h,cpp}`.**
  - `BellPathway` and the results' `pathways`: every pathway of Part V.1
    (acoustic, mechanical, electrical) with its role in the balance (input,
    stored, useful, dissipated, outgoing, internal) or named as outside the
    boundary with the reason; the electrical storage split into the
    transducer's field energy, the load's capacitor and the storage
    capacitor.
  - `bellLedger`: the chain's ledger for a steady state (powers) and for a
    transient (energies over the run), the latter with every cumulative
    term in time on its exchange, the stored energies as holdings with
    histories, and the balance's residual in time as a check.
  - `bellEnergyDiagnostics`: the five terms of the balance, the residual
    absolute and relative, the largest imbalance, the residual in time,
    each domain's held energy and own balance, the transfer residual at
    every join of the chain, the load's average, peak and instantaneous
    power and its energy over the stated interval, the conversion
    efficiency with its denominator, and the tolerance with its reason.
- **`src/core/coupling/AccountingStudies.{h,cpp}`:** the source kind
  `electric-bell` (a system of the project by id, or inline; harmonic or
  transient; reduced-order or modal), so that the accounting service runs,
  reclassifies, compares and exports the bell like any other source; the
  result carries the bell's solution and its diagnostics.
- **`src/core/coupling/ElectricBellWorkspace.{h,cpp}`** (new): the bell
  systems a project holds, in the project's extension "electricBell".
- **`demos/scenarios/electric-bell.json`:** the energy ledger's stage and
  the energy-accounting support are available.

## Tests

- `tests/core/test_bell_accounting.cpp` (new), seven cases: every pathway
  from its own formula and the verified chain; every requested pathway with
  its role or outside the boundary, the electrical storage split against
  C|V|^2, the domain residuals adding up to the whole's, the joins, the
  load's power; the rectifier's ledger and a failed balance reported as
  failed; the ledger through the framework's own conservation check with
  the internal transfers tracked separately, and a transient's terms in
  time; the diagnostics; the accounting studies running the bell by id and
  inline, with the diagnostics in the result; the project keeping its
  systems.
- `tests/core/test_accounting_services.cpp`: the number of source kinds is
  seven.
- The t2 run is linked below.

## Regression impact and documentation

- The accounting studies gain one source kind; the existing kinds are
  unchanged. The bell's results gain the list of pathways.
- `docs/requirements/electric_bell.md` (RES-BELL-014, -015; the
  verification of RES-BELL-013 names the rectifier case in its new place),
  `docs/physics/ELECTRIC_BELL.md` ("Energy accounting"),
  `docs/demos/DEMO_SCENARIOS.md`, `IMPLEMENTATION_STATUS.md`, the
  requirement manifest.

## Limitations

- The boundary is the resonator with its transducer and circuit: the
  source's power and the incident sound are references, not inputs.
- Reflection by the face held still, transmission, absorption in the medium
  and dielectric loss are named as outside the boundary and not computed.
- Momentum is not accounted for.
- The rectifier's balance closes to its switching resolution (1e-2).

## Traceability

REQ-CHAT-20261128-063 -> RES-BELL-014, RES-BELL-015 -> WORK-000066 -> evidence (pending)

## Transitions

- 2026-11-29T12:14:01.776749+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T15:58:23.613768+00:00 active -> completed by agent-dev-20261128212938-380e63
