# WORK-000096: Physical information processing: the audit, the computing data model and its service

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-36-wave-field-computing-req-chat-20261128-143.md
**Requirements:** RES-PHC-001, RES-PHC-002, RES-PHC-003, RES-PHC-004, RES-PHC-005, RES-PHC-006
**Decision:** ADR-000259
**Evidence:** VER-000101
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T225441-2315601

## Scope

Prompt 36 (wave-field computing and physical information processing), stage 1 of 10:
sections 1 (architectural reconnaissance) and 2 (foundational architecture), with the
fidelity labels of section 18 and the first methods of the service of section 14. The
prompt's other sections are the requests REQ-CHAT-20261128-144..152; the overlap with
Prompt 37 (REQ-CHAT-20261128-163..172) is recorded so that it extends this architecture.

## Implementation

- **`docs/architecture/PHYSICAL_COMPUTING_ARCHITECTURE.md`** (new): the audit, made by
  reading the sources and their tests (each row names its code and a test), the
  capability and dependency map (reusable, extended, missing, new solver), the
  architecture, how the sections are delivered, and the overlaps with Prompts 35 and 37.
- **`src/core/computing`** (new, no physics): `PhysicalComputing.h` (the five computation
  classes, the data labels, the ten layers, quantities, provenance, identity, every
  abstraction of section 2, the computation record and its rules), `ComputingCatalog.h`
  (every kind with its parameters, SI units, ranges and status; parameters normalized and
  converted or refused), `ComputingDesign.h` (the strict, versioned JSON document;
  validation against the catalog and itself; content keys and revisions; effective
  parameters of a configuration; realizability; the layer map; an example design).
- **`PhysicalComputingService`** (`src/core/services/PhysicalComputingServices.cpp`,
  `Services.h`, `ProjectServices.cpp`): Describe and Validate; the contract
  `proto/resonant/v1/computing/physical_computing_service.proto`, the handlers, the MCP
  tools, the regenerated `docs/reference/PROTOBUF_API.md`.
- **`tools/check_layering.py`**: the computing module includes no physics domain, no
  lumped network, no coupling and nothing of the experiment framework.

## Tests

- `PhysicalComputingModel.*` (11) and `PhysicalComputingService.DescribesTheCatalogAndValidatesADesign`
  in `tests/core/test_physical_computing_model.cpp`: the classes and labels; a record
  that claims more than its class allows is refused; round trip and normalization with
  unit conversion; the task apart from the device and realizability; parameters with
  units; every reference resolves and every encoding is declared; a graph edge is not a
  wave path; content keys and chained revisions; strict versioned documents; the catalog
  states what runs and its units parse; the example fills every layer.
- `python/tests/test_physical_computing_api.py` (through `PythonApi.*`): the service against
  a headless host and the MCP tools.

## Regression impact and documentation

- **Regression impact.** One new module and one new service; the `Services` aggregate and
  the dispatcher gain a member; nothing existing changes behaviour.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the documents.** A description
  only: no backend executes a design at this stage and every catalog kind is "specified"
  with the request that executes it; designs are not stored in the project yet; only
  version 1 of the format exists.
- **Documentation.** `docs/requirements/physical_computing.md` (RES-PHC-001..006),
  ADR-000259, the architecture document, `requirements.txt`, `decisions.txt`,
  `DECISIONS.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `docs/architecture/README.md`.

## Traceability

REQ-CHAT-20261128-143 -> RES-PHC-001, RES-PHC-002, RES-PHC-003, RES-PHC-004, RES-PHC-005, RES-PHC-006 -> WORK-000096 -> evidence (pending)

## Transitions

- 2026-11-30T00:03:32.563665+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-30T04:22:07.383603+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
