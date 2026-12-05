# WORK-000230: Nonlinear physical processing: nonlinear networks characterized on the existing dynamics, a register of operations, nonlinear programmable processing

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-8-nonlinear-physical-processin-req-chat-20261128-169.md
**Requirements:** RES-PHC-088, RES-PHC-089, RES-PHC-090, RES-PHC-091, RES-PHC-092, RES-PHC-093, RES-PHC-081
**Decision:** ADR-000318
**Evidence:** VER-000230
**Test-Suites:** core

## Scope

Prompt 37 section 8 (REQ-CHAT-20261128-169): nonlinear physical processing on the existing nonlinear
dynamics, supported only where the model is established, with every operation's task, implementation,
reference and validation, deterministic operation told from chaos, and no capability claimed from
complexity.

### Audit: what already existed

- `coupling/ComputingNonlinear` (Prompt 36, RES-PHC-031..035): polynomial-spring networks; threshold and
  hysteretic memory as operations against digital references; stable states and barriers, the
  quasi-static loop, the pulse threshold and its sensitivities, noise, basins (initial states), chaos by
  the largest Lyapunov exponent - for bistable elements.
- `oscillators/NonlinearResponse` (stepped-sine sweeps, jumps, hysteresis, continuation),
  `oscillators/Nonlinear` (Duffing harmonic balance, backbone), `oscillators::steadyState`,
  `oscillators::integrate` - the adaptive systems' dynamics, not reachable from physical computing.
- Programmed devices already resolved for `characterize` (ADR-000304), but nothing showed a material state
  changing a nonlinear operation.

### Added

- `coupling/ComputingNonlinearResponse`: frequency response (sweeps up/down, jumps, hysteresis, peak
  shift, the linearized response, the Duffing harmonic balance as reference), nonlinear transfer and the
  linear operating range, coupled modes (shift, share), coexistence (initial-condition dependence),
  noise tolerance and repeatability, sensitivity, chaos; `nonlinearOperations()` (the register).
- The request kind `nonlinear-response` (on the resolved network of a programmed design), Studio module E,
  panel template.
- Nonlinear programmable processing verified: strips in parallel with a snap-through element.

## Implementation

- `src/core/coupling/ComputingNonlinearResponse.{h,cpp}` (new).
- `src/core/coupling/ComputingRequests.{h,cpp}`: the kind `nonlinear-response`.
- `src/core/coupling/ComputingStudio.cpp` (module E), `src/app/PhysicalComputingPanel.cpp` (template).
- `proto/resonant/v1/computing/physical_computing_service.proto`: the kind listed in the comment (no schema
  change); `docs/reference/PROTOBUF_API.md` regenerated.

## Tests

- `tests/core/test_computing_nonlinear_response.cpp` (new, 4 cases): the sweeps' jumps at the ends of
  the harmonic balance's three-amplitude band, sweep points against the single harmonic-balance
  amplitude, coexisting responses against the lowest and highest stable roots, noise tolerance, a
  negative Lyapunov exponent; the transfer's linear gain and every rising point against the harmonic
  balance, the operating range, the sensitivity to the cubic coefficient against the harmonic balance
  differentiated; coupled resonators' linearized modes, peaks and shares, the request path and the
  register; a programmed bistable element's switching force against 2|k1|/3 sqrt(|k1|/3k3) in each
  material state and a pulse that switches it in one state only.
- `tests/core/test_computing_requests.cpp`: the kind count (21).

**Test-Run:** 20261204T064101-1533736 (t2, affected scope: PASS, 14 groups)
**Test-Run:** 20261204T085931-2281201 (t2 on the tree merged with master after the commit, affected scope: PASS; an earlier run on it crashed only in another request's FpcmLaboratory case - REQ-CRASH-20261204-001, a use after reallocation in calibratedFpcmRevision found with valgrind; the new suites are clean under valgrind)

## Regression impact and documentation

- Additive: a new module and one request kind; no schema change.
- Docs: `docs/requirements/physical_computing.md` (RES-PHC-088..093, RES-PHC-081 status), ADR-000318,
  `docs/computing/NONLINEAR_COMPUTING.md`, `FIDELITY_AND_LIMITATIONS.md` (completion criteria and
  operations), `API_AND_MCP.md`, `PHYSICAL_COMPUTING_STUDIO.md`, the programmable architecture doc,
  `IMPLEMENTATION_STATUS.md`, help `concepts.physical-computing`.
- Stated limitations: only threshold and hysteretic memory are operations; polynomial restoring forces;
  attracting responses only (no isolated branches); the harmonic balance as reference for one
  coordinate with a cubic spring; internal resonances and nonlinear normal modes not analysed; MCP
  reaches the kind through `run_physical_computing` (python/resonant_api/mcp.py unchanged).

## Traceability

REQ-CHAT-20261128-169 -> RES-PHC-088, RES-PHC-089, RES-PHC-090, RES-PHC-091, RES-PHC-092, RES-PHC-093, RES-PHC-081 -> WORK-000230 -> evidence (pending)

## Transitions

- 2026-12-04T11:36:47.232396+00:00 created in active by agent-dev-20261204040314-2ad69d
- 2026-12-04T12:03:00.864569+00:00 active -> completed by agent-dev-20261204040314-2ad69d
