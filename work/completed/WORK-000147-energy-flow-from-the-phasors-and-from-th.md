# WORK-000147: Energy flow from the phasors and from the accounting

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xi-energy-flow-visualizat-req-chat-20261128-024.md
**Requirements:** RES-VIS-061, RES-VIS-062, RES-VIS-063, RES-VIS-064
**Decision:** ADR-000267
**Evidence:** VER-000138
**Test-Suites:** core
**Test-Run:** 20261130T034525-1275660 20261130T033129-1144748

## Scope

Prompt 28, Part XI (step 13 of 21): energy flux, acoustic intensity, the Poynting
vector, power flow, energy density, absorption and losses as fields; system energy
pathways through stages (acoustic, mechanical, piezoelectric, electrical) with what each
receives, passes on, stores and dissipates; conservation with its residual, from the
existing energy accounting.

## Implementation

- `src/core/visualization/EnergyFlow`: `poyntingVector` (1/2 Re{E x H*}, RMS stated),
  `acousticIntensity` (1/2 Re{p v*}, v from the pressure gradient), `acousticEnergyDensity`,
  `energyPathway` (stages with domains and columns, bands by role proportional to the
  reported amounts, the balance with its residual and status) from an accounting report's
  JSON - visualization computes no energy of its own.

## Tests

- `tests/core/test_visualization_energy.cpp` (4): the Poynting vector of a plane wave
  (|E|^2 / 2 eta along k); the acoustic intensity and energy density of a plane wave; the
  pathway of an accounting report (columns, roles, amounts, stored and dissipated energy,
  an unbalanced report's residual kept); the Electric Bell's conversion chain is one
  pathway with its stages in order.

## Regression impact and documentation

- New files only (core, tests).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-061..064), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-024 -> RES-VIS-061, RES-VIS-062, RES-VIS-063, RES-VIS-064 -> WORK-000147 -> evidence (pending)

## Transitions

- 2026-11-30T08:45:23.546971+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T08:45:34.259059+00:00 active -> completed by agent-dev-20261129101237-91b41e
