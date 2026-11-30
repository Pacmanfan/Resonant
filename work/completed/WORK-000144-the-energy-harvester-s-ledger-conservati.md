# WORK-000144: The energy harvester's ledger, conservation diagnostics, useful band and arrays

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-8-complete-energy-accounting-t-req-chat-20261128-117.md
**Requirements:** RES-REH-024, RES-REH-025, RES-REH-026, RES-REH-027, RES-REH-028, RES-REH-029
**Decision:** ADR-000276
**Evidence:** VER-000140
**Test-Suites:** core
**Test-Run:** 20261130T034104-1229641

## Scope

Prompt 33 stage 4 (sections 10, 10.1, 10.2, 11, 11.1): the device's complete
energy ledger in the accounting framework, efficiencies defined by their
boundary, conservation diagnostics that decide whether a result may be
presented, the useful operating band, and arrays of devices in one wall coupled
through their sound.

## Implementation

- **`src/core/coupling/HarvesterAccounting.{h,cpp}`** (new):
  - **`harvesterLedger`** (a steady state's rate ledger, a run's interval
    ledger), built from the chain (`conversion::chainLedger`):
    - one source, the incident sound's work at the inflow surface;
    - each stage a body, each join an internal transfer counted once;
    - the losses to the surroundings, the useful output.
  - **`harvesterDiagnostics`**, each check with its value, tolerance and
    where the tolerance comes from:
    - the imbalance, absolute and normalized;
    - missing pathways and double counting;
    - inconsistent intervals and units;
    - negative dissipation and numerical stability.

    A result that fails one is not presentable.
- **`src/core/coupling/HarvesterArrays.{h,cpp}`** (new): rows and columns of a
  device's copies in one rigid wall, coupled through the half-space mutual
  radiation impedance of their apertures (Z_ij = j omega rho e^{-jkd} / 2 pi d),
  each copy's chain balanced. The interaction factor is the array's power over
  the copies' isolated power.
- **The useful band:** `harvesterBandwidth` in `coupling/HarvesterComparison`
  (landed with REQ-CHAT-20261128-116's comparison), with its threshold and
  basis.

## Tests

- `tests/core/test_harvester_accounting.cpp` (5 cases):
  - the ledger has one input and every transfer once;
  - a failing check stops the result being presented;
  - the useful band states its threshold, and both coupled modes count;
  - close apertures shadow each other and distant ones do not (the
    interaction factor rising to 1 with the spacing);
  - an array refuses what it cannot represent.
- t2 20261130T034104-1229641 PASS (core 1505 cases in four shards, app/gui 203 with the demonstrations, audits, layering), with REQ-CHAT-20261128-118's code applied in the same tree (ADR-000277).

## Regression impact and documentation

- New files only.
- Documentation:
  - `docs/requirements/energy_harvester.md` (RES-REH-024..029);
  - `docs/physics/ENERGY_HARVESTER.md` (the stage's section, the limits);
  - `requirements.txt`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Arrays of identical copies in one rigid wall, coupled through their sound
  only (no structural coupling).
- The steady state only.
- The diagnostics judge the reduced-order result against its own stated
  tolerances, not against experiment.

## Traceability

REQ-CHAT-20261128-117 -> RES-REH-024, RES-REH-025, RES-REH-026, RES-REH-027, RES-REH-028, RES-REH-029 -> WORK-000144 -> evidence (pending)

## Transitions

- 2026-11-30T08:12:36.503780+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-30T08:49:56.552741+00:00 active -> completed by agent-dev-20261128230417-d19bcd
