# WORK-000134: State the multiphysics coverage of architectures: coupled, one-way or not modeled

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-viii-multiphysics-of-arch-req-chat-20261128-106.md
**Requirements:** RES-FAM-051
**Decision:** ADR-000243
**Evidence:** VER-000158
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261130T190028-4033894

## Scope

State the multiphysics coverage of architectures: coupled, one-way or not modeled

## Implementation

- **Coverage** (coupling/MatterMultiphysics): 38 behaviours in six groups,
  each with its analyses, metrics and evaluation. For two domains: coupled,
  one-way, independent or not modeled. A behaviour another subsystem provides
  names it. The `multiphysics` evaluation gives the list for a stack with the
  reasons an analysis refuses it.
- **Buckling:** the laminate analysis gives Euler's load per width of the
  stack as a wide column, for four end conditions.
- **Thermal storage:** the thermal analysis gives the heat capacity per area
  when every layer states density and specific heat.
- **Electrostatics:** the microstructure evaluation solves the field in a cell
  of insulating phases and gives the field concentration; an empty phase is
  vacuum, and a conducting phase is warned about.

## Tests

- **Tests:** MatterMultiphysics (3): every named analysis and metric exists;
  the coverage of the bonded converter; closed forms for buckling, heat
  capacity and the series field.
- **Batch (ADR-000277):** 104, 105 and 106 were applied together; the heavy groups (core, gui, gui-demos, layering) ran once for the three in run 20261130T120300-336180 and passed there (that run failed only at audits/drift, on a duplicate request id on master since fixed). The linked run reuses them as cached and runs the audits.

## Regression impact and documentation

- **Docs:** RES-FAM-051, ARCHITECTED_MATTER.md, status.

## Traceability

REQ-CHAT-20261128-106 -> RES-FAM-051 -> WORK-000134 -> evidence (pending)

## Transitions

- 2026-11-30T07:47:11.096055+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-12-01T00:01:37.495611+00:00 active -> completed by agent-dev-20261128213103-dd8d61
