# Request: LumaForge phase 5 - physical geometry generation: positive optical geometry, neg

**Request ID:** REQ-CHAT-20261206-017
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:29:36-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge phase 5 - physical geometry generation: positive optical geometry, negative mold geometry, the direct negative-mold workflow, the positive-master workflow, mesh validation and export.

It is one phase of the LumaForge prompt (REQ-CHAT-20261206-012, recorded whole there; ADR-000337; docs/requirements/lumaforge.md RES-LUMA-001..023; docs/architecture/LUMAFORGE_ARCHITECTURE.md, whose section 9 gives the plan by phase). LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing tracer, material catalogue, source model, target reader or caustic solver. The phase passes its own completion gate with tests, evidence and documentation. It builds on phase 2 (an assembly with a freeform face) and adds the shared subsystem src/core/fabrication (ADR-000337 decision 5): solids in double precision through geometry::NamedSolid, the traceability report, mesh validation including self-intersections, and STL (binary and ASCII), OBJ, PLY, 3MF (through src/core/archive) and STEP (geometry/StepWriter) export; Stage 6 of the guided workflow.

The prompt's text for this phase and the sections it implements:

## Phase 5 — Geometry generation

Implement:

- Positive optical geometry.
- Negative mold geometry.
- Direct negative-mold workflow.
- Positive-master workflow.
- Mesh validation.
- Export.

### Stage 6 — Prepare your physical object

The user selects one of two fabrication workflows.

**Workflow 1: Direct negative mold**

1. Generate the negative mold geometry.
2. Add necessary mold structure.
3. Validate the mold mesh.
4. Export the printable geometry.

**Workflow 2: Positive master and secondary mold**

1. Generate positive master geometry.
2. Prepare the master for the chosen mold workflow.
3. Generate any necessary mold geometry or reference geometry.
4. Validate and export the geometry.

The optical design remains authoritative.

Manufacturing geometry must always be derived from the optical geometry.

Provide an export summary and warnings about geometric and optical surface quality.

Physical manufacturing is not the primary focus of this implementation. The application should generate geometry and support the two workflows, but detailed manufacturing process engineering, procurement, and physical laboratory procedures are separate future work.

# 12. PHYSICAL GEOMETRY GENERATION

Implement the geometry generation system as a separate subsystem.

It consumes a validated optical assembly and generates derived physical geometry.

Support both workflows.

## Workflow A — Direct negative mold

Generate a negative representation of the optical geometry.

Provide:

- Mold cavity geometry.
- Mold base.
- Optional walls.
- Alignment features.
- Registration geometry.
- Pouring and venting provisions.
- Mesh validation.
- Export.

## Workflow B — Positive master followed by mold

Generate:

- Positive master geometry.
- Optional master support geometry.
- Reference geometry for secondary mold creation.
- Optional registration features.
- Mesh validation.
- Export.

Keep the physical optical surface geometrically traceable to the authoritative optical design.

Do not introduce unreported changes to the optical surface during mold generation.

Provide warnings for:

- Open meshes.
- Non-manifold geometry.
- Self-intersections.
- Excessive mesh density.
- Insufficient geometric resolution.
- Unsupported surface geometry.
- Potentially problematic mold features.

Clearly distinguish geometric quality from expected optical surface quality.

A valid STL is not necessarily an optically adequate surface.

Support export formats appropriate to the geometry backend, including STL, 3MF, OBJ, PLY, and STEP where supported.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: phase 5
  - evidence: 'phase 5' [head]; 'implements' [body]; 'phase 2' [body]; 'adds' [body]; 'implements' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 5 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 5 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000287
- Evidence: pending
