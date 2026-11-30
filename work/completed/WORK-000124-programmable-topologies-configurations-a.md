# WORK-000124: Programmable topologies: configurations as physical graphs, transitions, programmable structures

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-7-programmable-computational-t-req-chat-20261128-146.md
**Requirements:** RES-PHC-021, RES-PHC-022, RES-PHC-023, RES-PHC-024
**Decision:** ADR-000259
**Evidence:** VER-000130
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T025624-786132,20261130T023502-541219

## Scope

Prompt 36, stage 4 of 10: section 7 (programmable computational topologies), with the
programmable structures of Prompt 35 stage 1 (REQ-CHAT-20261128-133).

## Implementation

- **`src/core/coupling/ComputingTopology.{h,cpp}`** (new): the physical graph, the comparison
  of configurations, transitions on the tunable network with an actuator, and configurations
  from a programmable structure's saved configurations.
- `PhysicalComputing.h`, `ComputingDesign.cpp`: a coupling's physicalRef.

## Tests

- `ComputingTopology.*` (4) in `tests/core/test_computing_topology.cpp`: the graph and the
  model's coupling coefficient against its closed form, configurations compared on one
  operation, a transition's ledger, actuator energy, settling and measurement time, and a
  programmable structure's configurations mapped and transitioned.

## Regression impact and documentation

- **Regression impact.** New files; the design document accepts a coupling's physicalRef.
- **Limitations:** transitions for mechanical lumped networks only; no tunable mass; the
  actuator acts open loop; rigid, contact and controlled connection states are refused.
- **Documentation.** `docs/computing/PROGRAMMABLE_TOPOLOGIES.md` (new); RES-PHC-021..024; the
  manifests.

## Traceability

REQ-CHAT-20261128-146 -> RES-PHC-021, RES-PHC-022, RES-PHC-023, RES-PHC-024 -> WORK-000124 -> evidence (pending)

## Transitions

- 2026-11-30T07:03:46.570275+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-30T07:58:10.843790+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
