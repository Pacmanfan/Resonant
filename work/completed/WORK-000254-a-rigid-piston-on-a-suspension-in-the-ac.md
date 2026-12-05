# WORK-000254: A rigid piston on a suspension in the acoustic FDTD solver, and PAPN-1 full-wave in Demonstration T

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-fdtd-lumped-piston-boundary-le-req-chat-20261130-008.md
**Requirements:** RES-FULLWAVE-020, RES-PHC-048, RES-PHC-050
**Decision:** ADR-000332
**Evidence:** VER-000259
**Test-Suites:** core, app
**Test-Run:** 20261205T033332-2556638 (t2, all suites, PASS)

## Scope

The request asks for a rigid piston on a mass-spring-damper suspension in the acoustic FDTD
solver, on the CPU and CUDA backends, driven by the pressure difference across it. It must be
validated before anything uses it: (a) against a closed form, (b) by its energy balance, (c) CUDA
against the CPU, and (d) with the change across grids stated as the uncertainty. Demo T then shows
PAPN-1's own full-wave field in both material states, with labelled recorded runs for machines
without CUDA.

Requirements: RES-FULLWAVE-020 (new: the solver capability and its validation); RES-PHC-048..050
and RES-PHC-080 extended (the full-wave layout with pistons and volume-given cavities, the pistons'
traces and view, PAPN-1's recorded runs, Demo T's PAPN-1 scenes). Decision: ADR-000332.

## Implementation

- **The piston boundary.** `src/core/fdtd/FdtdGrid.h/.cpp`: `GridPiston`, `PistonState`,
  `addPiston` with every refusal and the stability limit, `advancePistons` after the velocities,
  `finishPistons` after the pressures. The ledgers are `work`, `kinetic`, `spring`, `dissipated` and
  `fieldWork`. Energy boxes and pistons are refused together.
- **CUDA.** `src/core/fdtd/FdtdDevice.h/.cu`, `FdtdDeviceStub.cpp`: two single-thread kernels per
  piston in the CPU's order, without fused multiply-add, and `fdtdCudaPistonState`.
- **Runs.** `src/core/fdtd/FdtdRun.h/.cpp`: a problem's pistons, and each piston's traces and final
  state in the output, on both steppers.
- **The full-wave layout.** `src/core/coupling/ComputingFullWave.h/.cpp` (format version 2):
  - acoustic cavities given by their volume;
  - piston bores with the disk rasterized at the middle, the programmed stiffness resolved before the
    run, and bores too coarse refused;
  - the disk's area and the bores' air in the staircase and in the grid-geometry lumped network;
  - piston traces and ledgers in the result (`pistons`), and an assumption in the record;
  - a tone burst reports that its spectrum is the driven response instead of matching modes.
- **The Studio.** `src/core/coupling/ComputingViews.cpp` adds the view `piston-<id>` (displacement
  in µm over time in ms). `src/app/PhysicalComputingPanel.cpp` marks the frame shown on it, as on a
  cavity's view.
- **PAPN-1's scene.** `tools/computing/make_papn1.py` asks for the full-wave layout of the final
  design and draws every cavity, mouth, neck, piston bore, disk and strip where it lies. Each node
  and coupling names its object. The "no full-wave layout" limitation is replaced. The example
  `examples/computing/papn-1.resonant` is regenerated.
- **Recorded runs.** `tools/computing/record_full_wave.py --sequence` records the full-wave request
  of any demonstration's sequence. It wrote `examples/computing/data/papn-1-full-wave-open.json` and
  `-short.json` (CUDA, 24 s each).
- **Demo T.** The sequence gets stage 14, ten steps: open PAPN-1, top view, then for each of the open
  and short states the full-wave run, the field played through the necks, `piston-p1` and
  `cavity-c2`. The interpretation and conclusion texts are updated. The profile gets a new
  description, expected outcome, datasets, limitations, story and duration (11 min). The presenter
  notes, `DEMO_CATALOG.md` and `DEMONSTRATION_COVERAGE.md` are regenerated.

## Tests

- `tests/core/test_fdtd_piston.cpp` (new, 6 tests):
  - duct transmission against T = 1/(1 + Z_m/(2Hρc)), worst |ΔT| 0.0075 at 2 mm;
  - two cavities: 268.08 Hz against the lumped 268.67 Hz;
  - the piston's and the field's ledgers to about 1e-14 of the field's energy, with and without
    damping;
  - CUDA identical to the CPU;
  - the grid study: errors 0.0150, 0.0075 and 0.0037, change 0.0038;
  - the refusals.
- `tests/core/test_computing_full_wave.cpp`:
  - `ACavityGivenByItsVolumeAndAPistonAreLaidOut`;
  - `AProgrammedPistonPathRunsFullWaveInBothMaterialStates` (Demo T's network, both states: the
    grid-geometry RMS against the lumped network, ledgers, the view, stiffness ordering);
  - `PapnOneIsDrawnWhereTheFullWaveModelLaysItOut`.
- `tests/app/test_physical_computing_panel.cpp`:
  - `EveryShippedRecordedRunBelongsToItsExampleAsItIsNow`: every recorded run a demonstration falls back
    on (RAPN-1 A and C, PAPN-1 open and short) is accepted for its example as it is now;
  - `PapnOnesRecordedFullWaveShowsItsPistonsInStepWithTheField`.
  PAPN-1's recorded run must belong to the example's design as it is now. It checks the planes, 300
  frames, the piston and cavity views, the marker on `piston-p1`, and the pistons' ledgers.
- Run by hand before t2:
  - core: `ComputingReferenceStudy.Papn*` (4) and `Demo*` (108);
  - app: `PhysicalComputingPanelTest.*` (6) and
    `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults/demo_t_programmable_physical_computer`
    (67 s, with the two CUDA runs).

## Regression impact and documentation

- **Code paths.** The FDTD step gains two calls that return at once without pistons, so RAPN-1's
  runs and every other FDTD use are unchanged.
- **Recorded runs.** The full-wave format version is 2, but the RAPN-1 recorded runs are still
  accepted: the check is the design key and the configuration.
- **Demo T's case.** The `gui-demos` case for Demo T takes about a minute longer with a CUDA device.
- **EXPECTED / PRE-EXISTING, fixed here.** The new guard test found Demo R's recorded runs
  (`examples/computing/data/rapn-1-full-wave-A.json`, `-C.json`, recorded 2026-11-30) refused as "of
  another revision of the design". Since Prompt 37's stage 1 and 2 commits of 2026-12-02 (5ffee56c,
  1bd1ea77) changed the design's serialization, RAPN-1's content key is d1753e3ae027daa2, not the
  recorded 43d0757226e3f886. On a machine without a CUDA device, Demo R's full-wave steps would have
  failed. Both runs were recorded again from Demo R's requests (7.4 s each on the GPU, 2026-12-05), and
  the dates in Demo R's profile were updated. RAPN-1's 1 mm and 1.5 mm reference runs carry the old key
  as well. No demonstration falls back on them, and their numbers in `RAPN_1_FULL_WAVE.md` are
  unchanged, so they were not recorded again.
- **Documentation:**
  - new: `docs/computing/PAPN_1_FULL_WAVE.md`;
  - updated: `docs/computing/PAPN_1.md`, `DEMO_T.md`, `FIDELITY_AND_LIMITATIONS.md`,
    `VALIDATION_PROCEDURES.md`, `API_AND_MCP.md`, `docs/README.md`, `examples/README.md`,
    `IMPLEMENTATION_STATUS.md`, `help/src/core-concepts/physical-computing.md`,
    `docs/requirements/full_wave_acoustics.md`, `docs/requirements/physical_computing.md`,
    `docs/requirements/requirements.txt`;
  - ADR-000332, with its rows in `DECISIONS.md` and `docs/decisions/decisions.txt`.

## Traceability

REQ-CHAT-20261130-008 -> RES-FULLWAVE-020, RES-PHC-048, RES-PHC-050 -> WORK-000254 -> evidence (pending)

## Transitions

- 2026-12-05T08:00:02.025715+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T08:42:47.445917+00:00 active -> completed by agent-dev-20261204224355-fd84e4
