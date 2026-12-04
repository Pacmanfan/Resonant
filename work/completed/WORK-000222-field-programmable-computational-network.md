# WORK-000222: Field-programmable computational networks, programmable operations and adaptive physical computing

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-5-field-programmable-computati-req-chat-20261128-166.md
**Requirements:** RES-PHC-082, RES-PHC-083, RES-PHC-084, RES-PHC-085, RES-PHC-086, RES-PHC-087, RES-PHC-081
**Decision:** ADR-000314
**Evidence:** VER-000225
**Test-Suites:** core

## Scope

Prompt 37 sections 5, 10 and 12 (REQ-CHAT-20261128-166): integrate the field-programmable
constitutive materials into the computational architecture - what a network's materials can change,
the complete mapping control -> material state -> constitutive -> network response, programmable
operations with calculated outcomes and a feasibility assessment before optimization, configuration
comparison and reproducible switching, and adaptive physical computing (passive, active,
computational) with a digital controller labelled hybrid.

### Audit: what already existed

- control -> state -> constitutive -> element parameter: `coupling/ComputingMaterialState`,
  `coupling/ComputingProgrammable` (RES-PHC-057, -060); the network-response stage was named in the
  stage list but not reported.
- Local stiffness / effective stiffness through electromechanical coupling, resonance shift: shunted
  strips (RES-PHC-060, -061); damping via a resistive shunt in transfer relationships (RES-PHC-061).
- Configuration comparison (`compare`, RES-PHC-022), transitions (`transition`, RES-PHC-023),
  operations on programmed devices (RES-PHC-063), structural realizability (`computing::realizability`),
  inverse design's structural feasibility at binding (RES-PHC-064).
- Adaptive systems: `control::Sensor`, `control::ResonanceTracker`, the three adaptation kinds
  (ADR-000244) - for energy harvesters (`coupling/AdaptiveLoop`), not for computing networks.

### Added

- `coupling/ComputingReconfiguration`: `programmableChanges` (the ten changes of section 5 computed
  with ranges, anisotropy and orientation stated unsupported), `networkResponseStage`,
  `classifyResponse`, `operationProfile` (twelve parts, calculated outcomes per configuration,
  feasibility verdict), `switchConfigurations` (reproducibility, cells, energy, transient),
  `switchedCells`, `largestResponse`.
- `coupling/ComputingAdaptive`: `runAdaptiveComputing` (sensing, tracking, nearest-peak selection
  among material states, switching with parametric work, lock, settling, overhead, latency,
  stability criteria, fixed comparison, hybrid records).
- Request kinds `programmability`, `operation-profile`, `switching`, `adaptive`; `program` reports
  the network-response stage and the mapping; Studio modules A and C offer them; panel templates.

## Implementation

- `src/core/coupling/ComputingReconfiguration.{h,cpp}` (new): sections 5 and 10.
- `src/core/coupling/ComputingAdaptive.{h,cpp}` (new): section 12.
- `src/core/coupling/ComputingRequests.{h,cpp}`: four kinds; the network stage of `program`.
- `src/core/coupling/ComputingStudio.cpp`: modules A (operation-profile) and C (programmability,
  switching, adaptive).
- `src/app/PhysicalComputingPanel.cpp`: request templates of the four kinds.
- `proto/resonant/v1/computing/physical_computing_service.proto`: the kinds listed in the comment
  (no schema change); `docs/reference/PROTOBUF_API.md` regenerated.

## Tests

- `tests/core/test_computing_reconfiguration.cpp` (new, 5 cases): the ranges against the shunt law's
  closed forms (stiffness, effective coupling, loss-factor maximum, wave impedance, resonance shift,
  2 x 2 coupling coefficient); the network stage against the receptance peak; response classes from
  the asymptotes (receptance flat/-40, mobility +20/-20); realized weights against the inverted
  dynamic stiffness; feasibility verdicts inside/outside the reach; switching reproducibility and the
  transient's steady amplitude against the phasor.
- `tests/core/test_computing_adaptive.cpp` (new, 3 cases): selection against the closed-form peaks,
  parametric work 1/2 dk x^2, settling against the free-decay bound from the state at the switch,
  stability criteria, hybrid label; a run without a controller; refusals.
- `tests/core/test_computing_requests.cpp`: the kind count (20) and a fixed device's programmability.

**Test-Run:** 20261204T052133-1030154 (t2, all scope: PASS, 15 groups)
**Test-Run:** 20261204T060907-1318473 (t2 on the tree merged with master after the commit, all scope: PASS, 14 groups)

## Regression impact and documentation

- Additive: new modules and kinds; `program` gains two fields (`network`, `mapping`). The Studio's
  module coverage test reads the new kinds. No schema change.
- Docs: `docs/requirements/physical_computing.md` (RES-PHC-082..087, RES-PHC-081 status), ADR-000314,
  `docs/computing/FIELD_PROGRAMMABLE_NETWORKS.md`, `docs/computing/ADAPTIVE_COMPUTING.md` (new),
  `FIDELITY_AND_LIMITATIONS.md` (completion criteria), `API_AND_MCP.md`, `PHYSICAL_COMPUTING_STUDIO.md`,
  `PROGRAMMED_NETWORKS.md`, the programmable architecture doc, `IMPLEMENTATION_STATUS.md`,
  `docs/README.md`, help `concepts.physical-computing`.
- Stated limitations: anisotropy, orientation and the material's own coupling are not states of the
  implemented mechanisms; a resistive shunt's damping only in transfer relationships; the reach of
  states computed for filters only; switching transients and adaptive runs for mechanical lumped
  networks only; ideal switch with a stated energy; stability by stated criteria; MCP reaches the
  kinds through `run_physical_computing` (python/resonant_api/mcp.py is held by another request and
  was not changed).

## Traceability

REQ-CHAT-20261128-166 -> RES-PHC-082, RES-PHC-083, RES-PHC-084, RES-PHC-085, RES-PHC-086, RES-PHC-087, RES-PHC-081 -> WORK-000222 -> evidence (pending)

## Transitions

- 2026-12-04T09:11:55.684072+00:00 created in active by agent-dev-20261204040314-2ad69d
- 2026-12-04T10:44:49.208641+00:00 active -> completed by agent-dev-20261204040314-2ad69d
