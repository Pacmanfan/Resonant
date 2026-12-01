# WORK-000157: Full-wave RAPN-1 and Demo R: computing with waves

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-16-demo-studio-integration-cre-req-chat-20261128-152.md
**Requirements:** RES-PHC-048, RES-PHC-049, RES-PHC-050, RES-PHC-051, RES-PHC-052
**Decision:** ADR-000259
**Evidence:** VER-000164
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T190056-4041609

## Scope

Prompt 36, stage 10 of 10: section 16 (Demo R), the full-wave model of RAPN-1 that Demo R's
wave field needs (agreed with the lead: the field is RAPN-1's own, not a stand-in), and sections
19, 20 and 22 (tests, documentation and governance, completion).

## Implementation

- **`src/core/coupling/ComputingFullWave.{h,cpp}`** (new): layout, grid, run, comparison, modes,
  grid study, frames, base64.
- **`src/core/coupling/ComputingActions.{h,cpp}`** (new): `computing.network-visibility`.
- **Requests, views, service**: kind `full-wave`, cavity and benchmark views, recorded runs.
- **App**: field playback in the Studio's controller and panel, the viewport connection, Demo
  Studio's `computing.request` run and `computing` show.
- **Demo R**: sequence, profile, presenter notes, manifest, catalog.
- **Recorded runs**: `examples/computing/data/rapn-1-full-wave-*.json`, written by
  `tools/computing/record_full_wave.py` on a CUDA device.

## Tests

- `ComputingFullWave.*` (layout, short run against the lumped network, plugs and sleeves, the
  example's scene, the grid study and encoding, recorded runs).
- `PhysicalComputingPanelTest.AFullWaveFieldIsShownInTheViewportInStepWithThePlot`;
  `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` runs Demo R.

## Regression impact and documentation

- **Regression impact.** One more request kind, workflow action and demonstration; the lumped
  Helmholtz backend gains an inviscid option (off by default); benchmark results keep their repeats.
- **Limitations:** an inviscid, staircased full-wave model; a tree of couplings only; nothing
  measured.
- **Documentation.** `docs/computing/RAPN_1_FULL_WAVE.md`, `DEMO_R.md`, `API_AND_MCP.md`,
  `FIDELITY_AND_LIMITATIONS.md`, `VALIDATION_PROCEDURES.md` (new); RES-PHC-048..052; the
  architecture's status, `DEMO_CATALOG.md`, the help page, the coverage report.

## Traceability

REQ-CHAT-20261128-152 -> RES-PHC-048, RES-PHC-049, RES-PHC-050, RES-PHC-051, RES-PHC-052 -> WORK-000157 -> evidence (pending)

## Transitions

- 2026-11-30T09:14:41.651533+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-12-01T00:04:11.341443+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
