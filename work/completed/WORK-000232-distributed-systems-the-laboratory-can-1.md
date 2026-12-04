# WORK-000232: Distributed systems: the laboratory, CAN-1 and Demo U (Prompt 38 stage 7)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-15-experimental-laboratory-int-req-chat-20261128-179.md
**Requirements:** RES-DPS-038, RES-DPS-039, RES-DPS-040, RES-DPS-041
**Decision:** ADR-000319
**Evidence:** VER-000232
**Test-Suites:** core, app, audits
**Test-Run:** 20261204T065900-1636488, 20261204T071955-1770254, 20261204T075146-1927898

## Scope

Stage 7 of 8 of Prompt 38 (REQ-CHAT-20261128-179): sections 15 (Experimental Laboratory integration), 16
(CAN-1, the Cooperative Acoustic Network) and 17 (Demo U), on the stage 1-6 distributed module. The
laboratory is extended, not duplicated; synthetic campaigns are labelled synthetic and nothing is claimed
as experimentally validated (no distributed system has been built or measured).

Audit of the request's items against what existed:

- Existed: the network operator (fields, regions, energy), the coordination engine (architectures, laws,
  clocks with offset, drift and jitter, synchronization, channels with latency and loss, faults, detection,
  records), the optimization comparison of independent, centralized and decentralized strategies, the
  material chain and material coordination, the resilience analysis, the energy statement, the studio and
  its service, the laboratory's import, calibration and validation, the Demo Studio.
- Missing and added: any laboratory integration of distributed systems (association of records with nodes,
  interfaces and sensors; clock alignment from a shared event with its uncertainty, records never merged;
  node states against the coupled and isolated models; field points; channels against their models; the
  laboratory model `distributed.node-transfer` with port parameters, node positions and the sound speed;
  calibration into a new system revision; the link kind `distributed-system`; validation reports;
  synthetic campaigns); CAN-1 (a reusable study with experiments A-F and their measured outcomes, the
  example network); Demo U and the studio's CAN-1 study and Demo Studio actions; the focal-spot, sidelobe
  and concentration measures of a field map (from `acoustics::focusMetrics`).

## Implementation

- `src/core/coupling/DistributedLaboratory.{h,cpp}` (new), `src/core/coupling/DistributedCan1.{h,cpp}` (new).
- `src/core/coupling/DistributedOperations.cpp`: the evaluations `can1` and `laboratory`, the catalog's
  reference application and laboratory analyses.
- `src/core/coupling/LaboratoryModels.cpp`, `LaboratoryStudies.cpp`, `src/core/laboratory/Laboratory.cpp`,
  `src/core/services/LaboratoryServices.cpp`: the model, the link kind and its revision, the calibration
  applied as a new system revision.
- `src/app/DistributedPanel.{h,cpp}`, `src/app/forms/DistributedPanel.ui`: **CAN-1 study**, `runRequest`,
  `showSection`, `showDataset`; `src/app/DemoController.cpp`, `src/core/demo/Demo.cpp`, `DemoValidation.cpp`:
  the dock `distributed`, `show` with a section, node or dataset, the run kind `distributed.evaluate`.
- `examples/distributed/can-1.resonant` (new; its fpcm material `pzt-membrane`); Demo U (sequence, profile,
  notes, manifest).
- Requirements RES-DPS-038..041, ADR-000319, `docs/distributed/EXPERIMENTAL_VALIDATION.md`,
  `CAN_1_REFERENCE_STUDY.md`, `DEMO_U.md` (new); the studio and architecture documents, help, the demo catalog,
  coverage, status and indexes.

## Tests

- `tests/core/test_distributed_laboratory.cpp` (3 cases): association; offsets within three uncertainties
  of the campaign's truth; node states consistent once aligned and not before; the isolated model explaining
  less; channels consistent only with the offsets removed; field points; the four-section report with its
  synthetic statement; node N2 2 cm off found within 2 mm through the laboratory, validated on another run,
  kept as revision 2 beside the unchanged original.
- `tests/core/test_distributed_can1.cpp` (2 cases): every experiment computed; every field's energy balance;
  coordination above independent operation; material states chosen together no worse than alone;
  the fault detected and recovered from; unsynchronized efficiency equal to the coherence the offsets
  predict; independent operation equal to |sum A H| written out; options changing the study; refusals.
- `tests/app/test_distributed_panel.cpp` (`TheCan1StudyRunsInTheAnalysisSection`); Demo U in
  `tests/app/test_demo_studio.cpp`; `test_laboratory_services.cpp` (24 models), `test_reference_results.cpp`.

## Regression impact and documentation

Additive: two evaluations, one laboratory model and link kind, one calibration branch, a panel button and
two Demo Studio actions. Limitations stated in the requirements, the documents, every study result and
`IMPLEMENTATION_STATUS.md`. Open: the MCP tool rows of the distributed service (RES-DPS-037,
`python/resonant_api/mcp.py` held by another request).

## Traceability

REQ-CHAT-20261128-179 -> RES-DPS-038, RES-DPS-039, RES-DPS-040, RES-DPS-041 -> WORK-000232 -> evidence (pending)

## Transitions

- 2026-12-04T11:37:55.605518+00:00 created in active by agent-dev-20261204032950-359f9e
- 2026-12-04T12:20:12.302848+00:00 active -> completed by agent-dev-20261204032950-359f9e
