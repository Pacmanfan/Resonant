# WORK-000132: Add the manufacturability report of internal geometry, question by question

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-7-3-manufacturability-analysis-req-chat-20261128-104.md
**Requirements:** RES-FAM-049
**Decision:** ADR-000243
**Evidence:** VER-000152
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261130T190025-4031941

## Scope

Add the manufacturability report of internal geometry, question by question

## Implementation

- **matter/Manufacturability:** each feature against the process of its
  region.
  - geometry: whether the process makes this kind of feature;
  - feature size: struts, walls and bodies against the minimum sizes;
  - support: strut inclinations against the overhang limit, struts in a layer
    against the bridge length, the nearly flat share of a sheet's area, cell
    walls in a layer, enclosed voids that cannot be emptied;
  - access: channels against the tool and its reach; features without a tool
    path;
  - orientation: the support question for seven build directions;
  - deviation: the tolerance on a dimension and its effect on the solid
    fraction;
  - layers: the existing layer check, unchanged.
- Each answer is satisfied, violated, not assessed or not applicable. A
  question the descriptions do not answer is not assessed, and valid geometry
  alone is never reported feasible.
- **matter/Families:** the strut directions of each family with their
  inclination from the layers, the flat area share of sheets and walls, and
  whether a family encloses voids.
- **Evaluation `manufacturability`.**
- **Reference geometries:** the octet truss along z has 8 struts in the layer
  and 16 at 45 degrees; the cubic lattice along the body diagonal and the
  tetrahedral lattice along z stand at asin(1/sqrt 3); a third of closed
  cubic cell walls lie in a layer. Valid and invalid cases for each question.

## Tests

- **Tests:** MatterManufacturability (4), MatterServices (+1).
- **Batch (ADR-000277):** 104, 105 and 106 were applied together; the heavy groups (core, gui, gui-demos, layering) ran once for the three in run 20261130T120300-336180 and passed there (that run failed only at audits/drift, on a duplicate request id on master since fixed). The linked run reuses them as cached and runs the audits.

## Regression impact and documentation

- **Docs:** RES-FAM-049, MANUFACTURING_AWARENESS.md, status.

## Traceability

REQ-CHAT-20261128-104 -> RES-FAM-049 -> WORK-000132 -> evidence (pending)

## Transitions

- 2026-11-30T07:47:07.141391+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-12-01T00:01:06.628899+00:00 active -> completed by agent-dev-20261128213103-dd8d61
