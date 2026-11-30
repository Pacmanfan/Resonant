# WORK-000142: The Physical Computing Studio: stored designs, requests, jobs, views, the API and MCP

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-12-physical-information-proces-req-chat-20261128-149.md
**Requirements:** RES-PHC-036, RES-PHC-037, RES-PHC-038, RES-PHC-039
**Decision:** ADR-000259
**Evidence:** VER-000147
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T040753-1483284,20261130T033309-1159331

## Scope

Prompt 36, stage 7 of 10: sections 12 (Physical Computing Studio), 13 (visualization) and
14 (automation, API and MCP).

## Implementation

- **`src/core/coupling/ComputingRequests.{h,cpp}`**, **`ComputingViews.{h,cpp}`** (new): requests,
  views, pipeline, the wave field as a visualization dataset.
- **`PhysicalComputingService`** (`Services.h`, `PhysicalComputingServices.cpp`): designs, runs,
  jobs, results, views; the contract, handlers, MCP tools and the regenerated reference.
- **`src/app/PhysicalComputing{Controller,Panel}`**, `forms/PhysicalComputingPanel.ui` (new), the
  main window's dock; the help page `concepts.physical-computing` and its coverage row.

## Tests

- `ComputingRequests.*` (2) and `PhysicalComputingService.DesignsAreKeptRequestsRunAndJobsFinish`
  in `tests/core/test_computing_requests.cpp`.
- `PhysicalComputingPanelTest.*` (2) in `tests/app/test_physical_computing_panel.cpp`.
- `python/tests/test_physical_computing_api.py` (through `PythonApi.*`).

## Regression impact and documentation

- **Regression impact.** One more dock in the main window; the service and the contract gain
  methods (additions only).
- **Limitations:** the design is edited as JSON; runs in the GUI thread; the field is a plane at
  one frequency; a job reports progress only at its end.
- **Documentation.** `docs/computing/PHYSICAL_COMPUTING_STUDIO.md` (new), the help page,
  RES-PHC-036..039, the protobuf reference, the coverage report, the manifests.

## Traceability

REQ-CHAT-20261128-149 -> RES-PHC-036, RES-PHC-037, RES-PHC-038, RES-PHC-039 -> WORK-000142 -> evidence (pending)

## Transitions

- 2026-11-30T07:59:56.698621+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-30T09:13:31.391855+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
