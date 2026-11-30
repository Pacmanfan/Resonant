# WORK-000143: RAPN-1, the reference study of physical computing

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-15-reference-application-a-rec-req-chat-20261128-150.md
**Requirements:** RES-PHC-040, RES-PHC-041, RES-PHC-042
**Decision:** ADR-000259
**Evidence:** VER-000148
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T041216-1547478,20261130T033309-1159331

## Scope

Prompt 36, stage 8 of 10: section 15 (the reference application RAPN-1).

## Implementation

- **`examples/computing/rapn-1.resonant`** (new): the RAPN-1 design and the cavities for orientation.
- **`src/core/coupling/ComputingReferenceStudy.{h,cpp}`** (new): the study; the request kind
  `study` in `ComputingRequests.cpp`.

## Tests

- `ComputingReferenceStudy.RapnRunsItsOperationsOnItsConfigurationsFromACleanProject`: from the
  example file, nine runs, the configuration effects, the best cancellation, the checks, the
  measurement, the answers, reproducibility. The example is loaded by `Examples.*`.

## Regression impact and documentation

- **Regression impact.** One more example project; one more request kind.
- **Limitations:** lumped acoustic model; illustrative dimensions; not built or measured; no
  full-wave model of the geometry.
- **Documentation.** `docs/computing/RAPN_1_REFERENCE_STUDY.md` (new); RES-PHC-040..042;
  `examples/README.md`; the manifests.

## Traceability

REQ-CHAT-20261128-150 -> RES-PHC-040, RES-PHC-041, RES-PHC-042 -> WORK-000143 -> evidence (pending)

## Transitions

- 2026-11-30T08:00:19.185489+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-30T09:13:38.132092+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
