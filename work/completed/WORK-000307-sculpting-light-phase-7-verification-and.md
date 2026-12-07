# WORK-000307: Sculpting Light phase 7: verification and completion

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-sculpting-light-phase-7-verifi-req-chat-20261206-010.md
**Requirements:** RES-COPT-036
**Evidence:** VER-000312
**Test-Suites:** core
**Test-Run:** 20261207T042010-1937270

## Scope

PART XIII of the Sculpting Light prompt: regression tests, numerical validation, performance
testing, documentation, API, demonstration and video verification, and the definition of done
(24 criteria) checked against what the phases delivered. A criterion not met to the required
physical standard is stated as a limitation.

## Implementation

- `tests/core/test_optics_convergence.cpp` (new): the numerical convergence of the tracer, the
  Poisson solver, the transport map and the design loop. The perf lane's
  `OpticsBenchmark.DISABLED_BenchmarkTheTracerAndTheEightDesigns` times the tracer and each
  example's design at standard fidelity through `coupling::runOptics`. Both build systems glob the
  test sources, so no project file changes.
- `docs/requirements/computational_optics.md`: RES-COPT-036; `requirements.txt` row.
- `docs/optics/VERIFICATION.md` (new): the 24 criteria mapped to requirements, tests and evidence;
  the convergence numbers, the benchmark, the regression run, the nine videos re-checked (ffprobe
  and the published checksums), and the limitations.
- `docs/optics/OPTICAL_ENGINE.md`: the convergence row; a stale limitation ("not yet reachable
  from the application or the automation interface") corrected.
- `docs/optics/INVERSE_DESIGN.md`: the convergence rows.
- `IMPLEMENTATION_STATUS.md`: rows for PART IX (REQ-008), the flagship (REQ-009) and this phase.
- `docs/README.md`: the verification document.

## Tests

- `OpticsConvergence.TheIrradianceConvergesToTheClosedFormAsTheRaysIncrease`: a lamp's cos^3 law
  over a screen, 50 000 to 3.2 million rays, error N^-0.76 down to 0.4%, the stated error larger
  than the error made.
- `OpticsConvergence.ThePoissonSolverIsSecondOrderInTheGridSpacing`: h^2.00 from 16 to 128 cells.
- `OpticsConvergence.TheTransportMapConvergesInItsIterationsAndUnderRefinement`: the residual to
  its floor (about 0.03), the dual rising, the map converging as cells^-1.04.
- `OpticsConvergence.ADesignDoesNotGetWorseWithMoreCorrectionsOrAFinerGrid`: A's NCC 0.887 with
  no round, 0.900 with two, 0.522 on a 24-cell grid.
- The benchmark (perf lane), the t3 run (every suite, the CMake build included), the Python suite,
  and the videos' ffprobe and checksum checks.

## Regression impact and documentation

- Tests and documentation only; no engine behaviour changed.
- t3 `20261207T034850-1820348`: every group PASS but cmake/build_and_ctest, which failed with
  "No space left on device" at link (BLOCKED / ENVIRONMENTAL: the machine's disk was full).
  t3 `20261207T042010-1937270`: cmake/build_and_ctest PASS with `RESONANT_CMAKE_DEBUG_FLAGS="-g0 -O1"`
  (the script's own option for a track's worktree), the other groups cached from the first run.
- Found: the transport map's `converged` flag is false at most grid sizes although the residual is
  at its floor (the iteration stops on the residual's plateau before the dual's strict criterion).
  Stated in `VERIFICATION.md`; the engine is unchanged.

## Traceability

REQ-CHAT-20261206-010 -> RES-COPT-036 -> WORK-000307 -> VER-000312

## Transitions

- 2026-12-07T08:44:45.422827+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T09:50:04.574365+00:00 active -> completed by agent-dev-20261204224355-fd84e4
