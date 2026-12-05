# WORK-000240: The struck bell's background jobs stop within a fraction of a second of a cancellation

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-04-cancelling-the-struck-bell-cal-req-chat-20261204-009.md
**Requirements:** RES-BELLDEMO-010, RES-MECH-006
**Test-Run:** 20261204T225646-533496, 20261204T231324-729174
**Decision:** ADR-000255
**Evidence:** VER-000244
**Test-Suites:** core, app

## Scope

Cancelling the struck bell's calculation did not stop it promptly.
`BellPresentationController::cancel()` asked its preview and ringing jobs to
stop, but each job ended only when its current part ended: 28 s and 86 s after
`cancel()` (found by track p30-demo while testing REQ-CHAT-20261128-056). So
stopping Demonstration I early left the jobs running, a window closed meanwhile
blocked in the job join, and 056's per-demo stop and restart test skipped
Demonstration I's restart. Now the calculation asks its job whether to stop
inside every long part, and a cancelled job ends at its next check.

## Implementation

- `src/core/simulation/JobPart.h` (new): a part of a job's calculation. It
  passes the job's cancellation request through unchanged and maps the part's
  progress onto the job's range. With no job it never stops and reports
  nothing, so the same code runs outside a job.
- `src/core/mechanics/SparseLdlt.h/.cpp` (new): Eigen's simplicial LDL^T written
  out step by step, so the modal solve's one sparse factorization can be
  stopped between rows. Its factors and solutions are Eigen's bit for bit.
- `src/core/mechanics/Eigensolver.cpp`, `Analyses.cpp`, `LayeredSolid.cpp/.h`:
  the eigensolve checks between factorization rows, at every Lanczos step and
  between the modes' post-processing. A cancelled solve fails with "cancelled".
- `src/core/coupling/HandBell.cpp/.h`, `BellDemonstration.cpp/.h`,
  `SurfaceRadiation.cpp/.h`: the strike's time stepping, each partial's
  full-wave runs (placing the bell on the grid and every time step, on both
  grids), the synthesis, the chains and the readings take the job's context
  and check it.
- `src/app/BellPresentationController.cpp`: the preview and ringing jobs pass
  their context in and report cancelled. The ringing reuses the preview's
  completed modes (handed over under a mutex, because the jobs may run on
  different worker threads), so the bell's modes are solved once.
- `tests/app/test_demo_regression.cpp`: Demonstration I's restart is no longer
  skipped (056's skip named this request). After the second stop, no
  calculation is left running 10 s later.
- Documentation: RES-BELLDEMO-010 (`docs/requirements/electric_bell_demonstration.md`),
  RES-MECH-006 (`docs/requirements/mechanics.md`), `docs/demos/ELECTRIC_BELL_DEMO.md`,
  `docs/demos/DEMO_REGRESSION_TESTING.md`, `IMPLEMENTATION_STATUS.md`.

## Tests

- `tests/core/test_bell_cancellation.cpp` (new):
  - `MechanicalSparseLdlt.IsEigensSimplicialLdltBitForBit`: on the hand bell's
    shifted stiffness and on an indefinite matrix.
  - `MechanicalSparseLdlt.StopsAtTheRowAfterACancellation`.
  - `StruckBellCancellation.EveryPartStopsAtItsNextCheck`: cancelled at the
    middle check of every part, the calculation does nothing more. Measured by
    the calculation's own checks, not by a clock.
- `tests/app/test_electric_bell_demo.cpp`:
  - `CancellingTheBellsModesEndsTheJobsWithinAFractionOfASecond`
  - `CancellingTheFullWaveRunEndsTheJobWithinAFractionOfASecond`
  - `ClosingTheWindowDuringTheCalculationDoesNotWaitForIt`
- `tests/app/test_demo_regression.cpp`:
  `EveryDemonstrationStopsRestartsAndGivesTheLayoutBack/DemoIElectricBell`,
  now with the restart.
- t2 20261204T122511-3364104 passed on the fix before master was merged
  (core 1906 cases, app/gui 271, gui-demos 42). The run on the merged tree with
  the restart re-enabled is linked below.

## Regression impact and documentation

The bell's results do not change: the cancellation checks only read the job's
flag, and the factorization is Eigen's bit for bit. The eigensolver is shared
with every mechanics analysis, whose suites run in core/unit. Checking with no
context costs nothing measurable. The documentation is listed above.

## Traceability

REQ-CHAT-20261204-009 -> RES-BELLDEMO-010, RES-MECH-006 -> WORK-000240 -> evidence (pending)

## Transitions

- 2026-12-04T16:35:25.522623+00:00 created in active by agent-dev-20261204112546-872eb1
- 2026-12-05T04:10:09.072093+00:00 active -> completed by agent-dev-20261204112546-872eb1
