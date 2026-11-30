# WORK-000138: Design and inverse design of engineered structures with the optimization framework

**Test-Run:** 20261130T032500-1081080
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vii-design-and-inverse-de-req-chat-20261128-086.md
**Requirements:** RES-META-028
**Decision:** ADR-000241
**Evidence:** VER-000135
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part VII sections 7.1 to 7.5 (design objectives, design variables, objective functions, multi-objective trade-offs, inverse design), step 13 of its implementation order, using the existing optimization architecture and no separate engine.

## Implementation

- No new optimization code: the analyses of the engineered structures (`acoustic.periodic-bands`, `acoustic.structure-transmission`, `acoustic.structure-focusing`, `acoustic.effective-properties`) are functional analyses, so the adapter of functional structures (`coupling/FunctionalAdapter`) already offers their free parameters as design variables and their metrics and constraint values as quantities. This request verifies that route end to end and documents it.
- `docs/requirements/metamaterials.md` RES-META-028; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Design and inverse design); status row.

## Tests

- `tests/core/test_metastructure_optimization.cpp` (new, 4 tests): `MetastructureOptimization.TheStructuresParametersAreVariablesAndItsMetricsAreObjectives` (a derived parameter is no variable; an impossible design is an invalid design), `.AGapIsWidenedWithinBoundsAndTheManufacturingConstraint` (the wall constraint stops the rods; violating candidates kept and marked), `.InverseDesignOfAGapsCentreFollowsTheScalingLaw` (a gap centred at 9 kHz; the lattice constant against the 1 / a law), `.GapWidthAgainstMaterialUsageGivesAFrontNotOneAnswer`.

## Regression impact and documentation

- Tests and documentation only.
- Not offered, and stated: material assignment and defect placement as categorical variables; strength constraints (acoustic fluids carry no stress model); adjoint gradients. Design revisions are preserved by the framework's own candidate promotion (RES-OPT), unchanged.

## Traceability

REQ-CHAT-20261128-086 -> RES-META-028 -> WORK-000138 -> evidence (pending)

## Transitions

- 2026-11-30T07:57:36.527500+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-30T08:33:28.519694+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
