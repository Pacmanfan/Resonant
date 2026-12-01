# WORK-000146: Sensitivity and uncertainty of engineered structures: tolerances and robust ranges

**Test-Run:** 20261130T190110-4048698
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-7-6-sensitivity-and-uncertaint-req-chat-20261128-087.md
**Requirements:** RES-META-029
**Decision:** ADR-000241
**Evidence:** VER-000155
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part VII section 7.6: sensitivity to geometry tolerances, material uncertainty, frequency variation, damping and manufacturing variation, shown as robust-performance ranges; step 14 of its implementation order.

## Implementation

- `src/core/coupling/EngineeredStructureAnalyses.{h,cpp}`: `engineeredToleranceStudy` (tolerances with a distribution and a required source on free parameters, description parameters, material properties and numeric settings; each alone at the two ends of its band; all together in Latin-hypercube samples from the optimization framework's generator; ranges, means and standard deviations per metric; invalid samples counted) and the analysis setting `materialOverrides`, which a study uses to vary a material and which the result marks as an override.
- `docs/requirements/metamaterials.md` RES-META-029; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Sensitivity and uncertainty); status row.

## Tests

- `tests/core/test_structure_tolerance.cpp` (new, 3 tests): `StructureTolerance.LocalSensitivitiesFollowTheScalingLawsAndRangesBracketTheNominal` (every frequency scales with the air's sound speed: 0.5 % gives 0.5 %; ranges bracket the nominal; seeds), `.InvalidSamplesAreCountedAndTolerancesWithoutASourceAreRefused`, `.MaterialOverridesAreSaidInTheResultAndFrequencyIsATolerableSetting`.

## Regression impact and documentation

- A new optional analysis setting; analyses without it are unchanged.
- Limits stated: a core function, not yet in the panel or the services; independent tolerances only.

## Traceability

REQ-CHAT-20261128-087 -> RES-META-029 -> WORK-000146 -> evidence (pending)

## Transitions

- 2026-11-30T08:33:52.089891+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-12-01T00:01:25.051245+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
