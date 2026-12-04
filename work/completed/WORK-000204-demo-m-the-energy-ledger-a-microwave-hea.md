# WORK-000204: Demo M: The Energy Ledger, a microwave-heated layer's energy in space and in the books

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-10-5-new-demonstration-m-the-e-req-chat-20261128-052.md
**Requirements:** RES-ACC-017
**Decision:** ADR-000301
**Evidence:** VER-000207
**Test-Suites:** core, app

## Scope

Demo M: The Energy Ledger (REQ-CHAT-20261128-052, Prompt 29 step 20): make energy transformations understandable in
nine steps - the system, its inputs, stored energy, transfer, conversion, dissipation, the ledger, input against
output, conservation residuals - with spatial energy-density maps, energy flux vectors, animated flow, Sankey
diagrams and numerical energy panels, on the example `examples/accounting/e-microwave-absorption.resonant`. The
ledger closes within its stated numerical errors and every junction is checked. Simulation-based: nothing measured.

## Implementation

- `src/core/coupling/EnergyLedgerScene.{h,cpp}`: `energyScene` - a layered slab in a plane wave on the plane through
  the slab: the electromagnetic energy density, the converted power density, the energy velocity S / w (from the exact
  layered solution), the coupled run's temperature and conducted heat flux (inside the slab), the Poynting vector and
  the heat flux as arrows on grids of their own with their scales, tracers along the Poynting vector at the energy
  velocity, the powers, the features a narration relies on (density and velocity ratios, the heat flux towards each
  face, the fractions), and the local checks of the four junctions space resolves; `accountingJunctions` - every
  internal transfer of a result's ledger and each participant's own balance, read, not recomputed.
- `src/app/EnergyFlowPresenter.{h,cpp}`: the scene's datasets in the visualization workspace as ordinary layers (a
  map, arrows, tracers), the tracers' playback on the wall clock or a recording's frames, the slow-down stated.
- `src/app/AccountingPanel.{h,cpp}`, `forms/AccountingPanel.ui`, `AccountingController.{h,cpp}`: the Junctions tab
  (with the scene's local checks), "input against output and stored" over time, "Show in space", the study run, a
  tab and a series by name; `EnergyFlowView.cpp`: band labels kept apart, a member's stored energy under its box.
- `src/app/MainWindow.{h,cpp}`: `energyFlow()`, `showEnergyScene()`, "Show in space" wired.
- `src/app/DemoController.{h,cpp}`: `run` with `what: accounting.run` (a job; the energy check's status, the inputs,
  the junctions), `accounting.scene` (map, vectors, tracers, framing, expectations into the result),
  `accounting.flow`; `show` with `panel: accounting` (tab, study, family, series).
- Demo M: `demos/profiles|sequences|presenter_notes/demo-m-energy-ledger.*` (two numerical checks), the manifest, the
  standard tour (an optional stop after L).
- Docs: `docs/requirements/accounting.md` RES-ACC-017, ADR-000301, `docs/demos/ENERGY_LEDGER_DEMO.md`, help
  `ui.energy-ledger-demo` and `concepts.accounting`, `DEMO_CATALOG.md`, `DEMO_STUDIO_GAP_REPORT.md`,
  `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `tools/help/coverage.py` and `DOCUMENTATION_COVERAGE.md`.

## Tests

- `tests/core/test_energy_ledger_scene.cpp` `EnergyLedgerScene.*`: the microwave layer's six datasets valid, the powers
  against the accounting study's, every local junction within its tolerance; independent closed forms - behind the
  slab the energy moves at the speed of light and w = S / c, in front of it the total energy density of the standing
  wave is uniform and the energy velocity is c (1 - R) / (1 + R); nowhere faster than light; heat flux towards both
  faces; the tracers' loop; the junctions of the accounting result (one transfer, two participants, all within; a
  doctored transfer reported); refusals.
- `tests/app/test_accounting_panel.cpp` `AccountingPanelTest.JunctionsInputAgainstOutputAndTheEnergyInSpace`.
- `tests/app/test_energy_ledger_demo.cpp` `EnergyLedgerDemo.*`: Demo M from a clean state, every step done, captions
  with provenance and no number, the ledger verified with the incident wave its only input, every local check and
  junction within, the playback's slow-down, both profile checks; failing steps (another input, an unknown study, an
  expectation not met, tracers before a scene, an unknown map, operation or tab).
- Existing: `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`, `DemoNarration.*`, `Demo.*`,
  `DemoTours.*`.

**Test-Run:** 20261203T221552-2484384

The t2 run after merging master (Demo N, Demo J's recording check): PASS, every group (core 1743 cases in four shards,
app/gui 228, app/gui-demos 18 with DemoStudioTest running Demo M, audits, layering; the scripts groups reused from an
earlier passing run on the same inputs). The run before that merge, 20261203T215757-2374550, also passed.

## Regression impact and documentation

- The Accounting panel's Run button calls the same operation as before (now `runStudy`); the flow view draws the same
  bands with labels moved apart. DemoController and MainWindow: new branches only (Demos J and N edit the same files in
  other hunks).
- Documentation listed under Implementation; the coverage report regenerated.

## Traceability

REQ-CHAT-20261128-052 -> RES-ACC-017 -> WORK-000204 -> evidence (pending)

## Transitions

- 2026-12-04T02:43:11.005894+00:00 created in active by agent-dev-20261203201215-e173db
- 2026-12-04T03:30:40.856693+00:00 active -> completed by agent-dev-20261203201215-e173db
