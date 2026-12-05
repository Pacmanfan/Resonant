# WORK-000260: Inverse design of trapping fields

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-inverse-design-of-trapping-fie-req-chat-20261130-017.md
**Requirements:** RES-VMF-034, RES-VMF-047, RES-VMF-048, RES-VMF-049
**Decision:** ADR-000293
**Evidence:** VER-000265
**Test-Suites:** core
**Test-Run:** 20261205T073054-3384602 (t2, affected suites, PASS)

## Scope

Prompt 40 stage 7: an optimization adapter that designs the arrays' drive (amplitudes, the frequency where
allowed, the phases) for target trap positions, through the Gor'kov potential and the simulated assembly.
- multiobjective runs: assembly time, position error, energy, stability and collisions;
- infeasible targets reported with their binding limit;
- the optimizer never assigns particle positions.

It builds on stage 5's `designDrive`; no second design path.

## Implementation

- `src/core/coupling/TrappingOptimization.h/.cpp` (new), the adapter `acoustic.trapping`:
  - `TrappingDesignProblem` (the configuration: two opposed arrays, the medium, the particle, the targets, the
    tolerance, the frequency range, the start, the program);
  - `trappingFeasibility` (resolution, region, validity, trap force with the amplitude needed);
  - the variables (`array/<i>/amplitude`, `frequency`);
  - the models `trapping.gorkov` and `trapping.assembly` with their quantities;
  - the required constraints `targets.feasible` and `trap.held`;
  - the template `acoustic.trapping.amplitudes`.
- `src/core/coupling/OptimizationRegistry.cpp`: registers the adapter and its template.

## Tests

- `tests/core/test_trapping_optimization.cpp` (new, 3 tests):
  - the variables, with no position; the designed drive's traps, its power recomputed from the drive, the
    square law in the amplitude, the frequency only with a range;
  - the template's NSGA-II front (power against stiffness), checked by the assembly at both ends; an NSGA-II run
    on the assembly (time against energy, error constrained);
  - every binding limit, with its values; a run over infeasible targets finds no feasible candidate;
    configurations that cannot be stated are refused.
- `tests/core/test_optimization_domains.cpp`: the trapping template among the templates' adapters.
- `tests/app/test_optimization_ui.cpp`: the Optimization Studio offers templates of six adapters, the trapping field's among them
  (the first t2 run, 20261205T071905-3331628, failed on the old count of five; everything else passed).

## Regression impact and documentation

- The registry gains an adapter and a template; existing adapters are unchanged.
- Documentation:
  - `docs/physics/TRAPPING_INVERSE_DESIGN.md` (new); `docs/optimization/DOMAIN_OPTIMIZATION_ADAPTERS.md`;
  - `docs/requirements/matter_fabricator.md` (RES-VMF-047..049); `docs/requirements/requirements.txt`;
  - `docs/README.md`;
  - `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` (section 5, status);
  - `docs/physics/ACOUSTIC_ASSEMBLY.md` (limits);
  - `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CHAT-20261130-017 -> RES-VMF-034, RES-VMF-047, RES-VMF-048, RES-VMF-049 -> WORK-000260 -> evidence (pending)

## Transitions

- 2026-12-05T12:17:43.334280+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T12:37:44.670238+00:00 active -> completed by agent-dev-20261204224355-fd84e4
