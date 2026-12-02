# WORK-000188: The Lanczos eigensolver returns every member of a degenerate cluster

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-11-30-the-lanczos-eigensolver-misses-req-chat-20261130-021.md
**Requirements:** RES-MECH-006
**Decision:** ADR-000210
**Evidence:** VER-000179
**Test-Suites:** core
**Test-Run:** 20261202T120426-4000826

## Scope

REQ-CHAT-20261130-021 (BUG): the shift-invert Lanczos solver (`mechanics::lowestEigenpairs`, used by `solveModal` and `solveLayeredModal`) could return fewer members of a degenerate cluster than the model has - 4 of the 6 rigid-body modes of a free hemisphere (12 x 64 x 1 Solid20), one member of each n-pair of a free open cylinder (12 x 96 x 1) - silently, while the next distinct eigenvalues filled the count. Root cause: a single Krylov space from one start vector holds one direction per distinct eigenvalue; the extra members only appear through rounding. Fix: every member within the requested count, or a stated note when the restart limit may leave a cluster incomplete.

## Implementation

- `src/core/mechanics/Eigensolver.cpp`: the Lanczos run became a routine whose Krylov basis is kept M-orthogonal to locked vectors (deflation). After the first run converges, deflated restarts from fresh vectors of the same fixed-seed generator (reproducible), on the same factorization, add every eigenvalue below the largest accepted one with a residual within the tolerance, keep the lowest `count`, and repeat until a restart finds none (at most 12; the method text says so if the limit stopped them). A run whose Krylov space becomes invariant returns at once instead of enlarging the basis from the same start. The method text states the restarts and the members they added. API unchanged.
- `src/core/mechanics/Eigensolver.h`: the header comment describes the restarts.

## Tests

- `tests/core/test_eigensolver_clusters.cpp` (new, 4 tests): iterative against dense on a degenerate simply supported square plate (14 modes, 1e-8, the returned set M-orthonormal to 1e-8, the method text naming the restarts); the free hemisphere 12 x 64 returns all 6 rigid modes and the n = 2 pair (the solver before the fix returned 4); the free open cylinder 12 x 96 returns 6 rigid modes and every elastic mode paired (before: 5 rigid and unpaired modes); every n > 0 mode of the hand bell reference has its partner. References: the dense solver (an independent method), the six rigid modes of a free body, the pairs implied by axial symmetry. Run in the t2 linked as **Test-Run:**.

## Regression impact and documentation

- Every iterative modal solve (above 1200 free dofs) now runs at least one more Lanczos run on the same factorization: 1.6 to 2.1 times the solve time before the fix on the free hemispheres and cylinders measured (scratch comparison under a loaded machine). Results that were complete are unchanged; results that missed cluster members now contain them, so mode lists of free or symmetric bodies can shift by the added members. The whole core suite passed with the fix (t2 below).
- Docs: RES-MECH-006 extended (`docs/requirements/mechanics.md`, manifest row), `docs/mechanics/MODAL_ANALYSIS.md`, `docs/mechanics/MECHANICAL_VALIDATION.md` (four rows), `help/src/mechanics/modal.md`, the status row in `IMPLEMENTATION_STATUS.md`. No ADR: no architectural change (the solver of ADR-000210 keeps its interface). No new solver, so no new reference-registry entry; the dense agreement test is the independent check.

## Traceability

REQ-CHAT-20261130-021 -> RES-MECH-006 -> WORK-000188 -> VER-000179

## Transitions

- 2026-12-02T16:42:00.667156+00:00 created in active by agent-dev-20261130145216-3b60d4
- 2026-12-02T17:19:15.188494+00:00 active -> completed by agent-dev-20261130145216-3b60d4
