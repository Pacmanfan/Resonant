# WORK-000148: Interactive exploration: probes, profiles, linked state, the timeline, comparisons and measurements

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xii-interactive-scientifi-req-chat-20261128-025.md
**Requirements:** RES-VIS-065, RES-VIS-066, RES-VIS-067, RES-VIS-068, RES-VIS-069, RES-VIS-070
**Decision:** ADR-000268
**Evidence:** VER-000139
**Test-Suites:** core
**Test-Run:** 20261130T034538-1279471 20261130T033129-1144748

## Scope

Prompt 28, Part XII (step 14 of 21): a universal probe (coordinates, values, vector
and tensor components, magnitude and phase, units, timestamps, uncertainty, data source),
line profiles, linked views, a universal timeline (play, pause, reverse, step, scrub,
speed, loop, bookmarks), comparisons of runs and of simulation with measurement, and
measurement tools (distance, angle, area, volume, flux, line and surface integrals).

## Implementation

- `src/core/visualization/Exploration`: `probe`, `profileAlong`, `atTime`, `LinkedState`,
  `Timeline`, `difference` (on the first's samples, in its unit; series instant by
  instant), `distance`, `angle`, `polygonArea`, `enclosedVolume`, `lineIntegral`,
  `surfaceIntegral`, `volumeIntegral`.

## Tests

- `tests/core/test_visualization_exploration.cpp` (3): a probe reads every dataset with its
  units and source (and profiles along paths); linked views and the timeline stay in step;
  differences (also instant by instant, different instants refused) and measurements agree
  with closed forms.

## Regression impact and documentation

- New files only (core, tests).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-065..070), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-025 -> RES-VIS-065, RES-VIS-066, RES-VIS-067, RES-VIS-068, RES-VIS-069, RES-VIS-070 -> WORK-000148 -> evidence (pending)

## Transitions

- 2026-11-30T08:45:36.096098+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T08:45:46.279722+00:00 active -> completed by agent-dev-20261129101237-91b41e
