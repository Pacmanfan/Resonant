# WORK-000145: Distributed physical systems: the audit and the network foundation (Prompt 38 stage 1)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-38-distributed-physical-req-chat-20261128-173.md
**Requirements:** RES-DPS-001, RES-DPS-002, RES-DPS-003, RES-DPS-004, RES-DPS-005, RES-DPS-006, RES-DPS-007
**Decision:** ADR-000281
**Evidence:** VER-000144
**Test-Suites:** core, audits
**Test-Run:** 20261130T035337-1349876

## Scope

Stage 1 of 8 of Prompt 38 (REQ-CHAT-20261128-173, distributed physical intelligence and
cooperative wave systems): the audit, the dependency map, the node and network description
with physical coupling kept apart from information exchange, and its persistence. The stages
REQ-CHAT-20261128-174..180 follow in order on the same track.

## Implementation

- `docs/architecture/DISTRIBUTED_ARCHITECTURE.md` (new): the audit (what is reused for
  what, what is extended, what is new, partial or not yet possible), the dependency map, the
  data model and the stages. A read-only subagent did the survey of the code; the findings
  were checked against the headers before use.
- `src/core/distributed/DistributedSystem.{h,cpp}` (new), a description module under the
  physics-free layering rule:
  - nodes: identity, kind, position, interfaces (a message port is domain information),
    boundary conditions, fidelity, solver dependencies, references by kind and id to what
    they are made of, state values carrying their origin, local control declarations;
  - physical couplings: mechanism, endpoints, direction, a model of the catalogue
    (`couplingModels()`, each naming the existing solver that computes it, with status
    available or interface) carrying exactly its parameters in units of their dimension;
  - information channels: message kinds, transport (digital, acoustic, mechanical, hybrid),
    the couplings a wave-mediated signal travels through, latency, bandwidth, loss;
  - regions, measurable objectives (`objectiveMetrics()` with units);
  - `relation`, `physicalNeighbours`, `informationSources`, `unresolvedReferences`;
  - the project extension `distributed` (schema 1), refusing a newer schema and storing
    only a workspace that validates.
- Reused rather than redefined: `computing::Quantity`, `Identity`, `Provenance`;
  `foundation/Dimensions` for units; programmable structures, fpcm regions and materials and
  matter architectures are referenced and resolved, never copied.
- `tools/check_layering.py`: `distributed` joins the physics-free modules.
- Requirements `docs/requirements/distributed_physical_systems.md` (RES-DPS-001..007),
  ADR-000281, rows in `requirements.txt`, `decisions.txt`, `DECISIONS.md`, `docs/README.md`,
  `IMPLEMENTATION_STATUS.md` (categories 2-3: data and catalogue only).

## Tests

- `tests/core/test_distributed_architecture.cpp` (new, 6 cases): a four-node network
  validates and round-trips through the project; simulated, measured and estimated values
  stay separate; an invalid workspace is refused and stores nothing; a newer schema is
  refused; the four relations are distinguished; a digital channel naming a coupling, a
  wave-mediated channel without one, through the wrong mechanism or not joining its ends,
  and a channel to a node without a message port are refused; an unknown model, a free
  "gain" parameter, a missing parameter, a wrong-dimension unit, a wrong-domain interface
  and a mechanism mismatch are refused; the catalogue names an implementation, limits and
  status for each model and its units parse; local policies name only the node's own
  sensors and actuators; objectives must be measurable; references resolve against the
  project, and computing devices are reported as not checkable.

## Regression impact and documentation

- **Impact.** A new module and a new extension key. Nothing existing reads or changes: the
  layering rule gains one directory; no existing type, file format or service changes.
- **Documentation.** The architecture document, the requirement file, ADR-000281, the
  indexes and `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CHAT-20261128-173 -> RES-DPS-001..007 -> ADR-000281 -> WORK-000145 -> VER-000144

## Transitions

- 2026-11-30T08:25:37.791250+00:00 created in active by agent-dev-20261129232431-8704f6
- 2026-11-30T08:58:58.136699+00:00 active -> completed by agent-dev-20261129232431-8704f6
