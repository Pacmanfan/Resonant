# WORK-000140: Uncertainty, sensitivity and residuals kept apart by source

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-10-5-uncertainty-visualization-req-chat-20261128-023.md
**Requirements:** RES-VIS-057, RES-VIS-058, RES-VIS-059, RES-VIS-060
**Decision:** ADR-000266
**Evidence:** VER-000137
**Test-Suites:** core
**Test-Run:** 20261130T033129-1144748

## Scope

Prompt 28, Part X, sections 10.5-10.7 (step 12 of 21): measurement, model, parameter
and numerical uncertainty shown separately (confidence bands, error bars, spatial
confidence maps, uncertainty volumes, uncertainty-weighted opacity), sensitivity maps and
parameter-influence rankings, and residuals between measured and predicted quantities.

## Implementation

- `src/core/visualization/UncertaintyDisplay`: `standardUncertainty` (categories apart,
  combined only when asked, root-sum-square stated), `uncertaintyBand` (value +- k u),
  `relativeUncertainty` (masked at zero), `uncertaintyOpacity`, `localSensitivity` (central
  differences, absolute or normalized), `rankInfluence`, `residuals` (at the measured
  samples in the measurement's unit, relative residuals masked below a floor, normalized
  residuals from both stated uncertainties, RMS, largest, count).

## Tests

- `tests/core/test_visualization_uncertainty.cpp` (3): categories kept apart and combined
  only when asked (with bands, relative uncertainty and opacity); sensitivities are central
  differences and influences are ranked; residuals are formed at the measured samples
  without dividing by zero.

## Regression impact and documentation

- New files only (core, tests).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-057..060), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-023 -> RES-VIS-057, RES-VIS-058, RES-VIS-059, RES-VIS-060 -> WORK-000140 -> evidence (pending)

## Transitions

- 2026-11-30T07:58:29.947335+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T08:45:17.147054+00:00 active -> completed by agent-dev-20261129101237-91b41e
