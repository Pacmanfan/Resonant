# WORK-000118: Add manufacturing process descriptions with their constraints, and the process-induced state

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vii-manufacturing-aware-a-req-chat-20261128-103.md
**Requirements:** RES-FAM-047, RES-FAM-048
**Decision:** ADR-000243
**Evidence:** VER-000123
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261130T024507-640414

## Scope

Add manufacturing process descriptions with their constraints, and the process-induced state

## Implementation

- **Process kinds:** material extrusion, vat photopolymerization, casting,
  composite layup and a user-defined process join the earlier kinds. Each
  kind lists the constraints it can state; they are not the same for all.
- **Constraint catalogue** (matter/Manufacturing): sizes (feature, wall,
  strut, layer), the overhang limit, the bridge length, supports, enclosed
  voids, tool access, surface finish, repeatability, dimensional tolerance,
  material and substrate classes, layer orientations, the kinds of feature a
  process makes. The build direction is a process parameter.
- **A description is read** as stated, not stated (not assessed, never
  assumed) or wrong.
  - Errors of the validation: a value of the wrong type or sign, an overhang
    limit beyond a right angle, a zero build direction.
  - A key that is no constraint is kept and warned about, so that a typing
    error does not go unchecked.
- **Process-induced state** (coupling/MatterManufacturing, evaluation
  `process-state`): each effect is simulated (with the model named),
  measured, metadata or not known.
  - Simulated: the thermal-mismatch stress at an interface and the curvature
    of the free stack on cooling from the process temperature.
  - Porosity, anisotropy, microstructural and property variation are metadata
    or measurements. There is no process simulation, and the report says so.

## Tests

- **Tests:** MatterProcesses (3).

## Regression impact and documentation

- **Docs:** RES-FAM-047, -048, MANUFACTURING_AWARENESS.md, status.

## Traceability

REQ-CHAT-20261128-103 -> RES-FAM-047, RES-FAM-048 -> WORK-000118 -> evidence (pending)

## Transitions

- 2026-11-30T06:25:15.810769+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-30T07:46:20.039428+00:00 active -> completed by agent-dev-20261128213103-dd8d61
