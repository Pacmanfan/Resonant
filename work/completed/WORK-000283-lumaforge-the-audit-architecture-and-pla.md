# WORK-000283: LumaForge: the audit, architecture and plan of the standalone computational optics application

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-major-project-implementation-p-req-chat-20261206-012.md
**Requirements:** RES-LUMA-001, RES-LUMA-002, RES-LUMA-003, RES-LUMA-004, RES-LUMA-005, RES-LUMA-006, RES-LUMA-007, RES-LUMA-008, RES-LUMA-009, RES-LUMA-010, RES-LUMA-011, RES-LUMA-012, RES-LUMA-013, RES-LUMA-014, RES-LUMA-015, RES-LUMA-016, RES-LUMA-017, RES-LUMA-018, RES-LUMA-019, RES-LUMA-020, RES-LUMA-021, RES-LUMA-022, RES-LUMA-023
**Decision:** ADR-000337
**Evidence:** VER-000288

## Scope

The owner pasted the LumaForge prompt ("LumaForge — Computational Optical Design by RESONANT.
Shape Light. Create Form.", 26 sections) on 2026-12-06 and asked for it to be added and
worked on at once by a separate agent beside the lead. The prompt is recorded whole in this
request. This request is its section 23 Phase 0: the audit of the codebase and the
architecture proposal and implementation plan, before any LumaForge code. Its phases 1–8 are
the requests REQ-CHAT-20261206-013..020, created here in the prompt's order, each with that
phase's text and the prompt sections it implements.

Decisions made without asking (the owner's standing instruction not to block on questions):
- LumaForge is its own executable `lumaforge` with a Qt-free model library and a Qt Widgets
  application library under `src/lumaforge/`. It depends on the core and the renderer only,
  never on `src/app`.
- It consumes the shared optical engine (ADR-000336, merged at 127b7a0f during this request)
  through the engine's functions with its own `LumaForgeService`, because
  `services::OpticsService` serves RESONANT projects through a RESONANT `Session`. The lead
  was asked (MSG-ed578dc341) to word RES-COPT-002 as "the RESONANT application".
- Targets are read by the engine's readers (REQ-003), as ADR-000336 decision 6 requires.
  LumaForge adds only its Qt-free adjustment pipeline.
- Reusable additions go to shared libraries: `src/core/archive` (stored ZIP, no new
  dependency), `src/core/fabrication`, `optics/OpticalAssembly` (a new file).
- The project is a `.lumaforge` ZIP package (a folder of the same layout is accepted); the
  examples ship as folders and open as untitled copies.

## Implementation

- `docs/architecture/LUMAFORGE_ARCHITECTURE.md` (new): the audit read from the code (the
  shared optical engine, renderer, colour maps, jobs, optimization, serialization with
  migrations and logging are reusable; nothing derives solids or molds from an optical
  surface, there is no self-intersection check, no binary STL, PLY or 3MF writer and no ZIP
  container in C++; the RESONANT GUI components and automation dispatcher are bound to the
  RESONANT application); the targets and one-way dependencies; consuming the engine; the
  data model (the prompt's fifteen abstractions mapped onto engine types and LumaForge
  types); the `.lumaforge` package; windows, the six-stage guided workflow, progressive
  disclosure, the capability matrix, identity, visualization and computation; physical
  geometry in `src/core/fabrication`; the service and automation; testing; the plan by
  request with dependencies on the lead's requests; risks stated in advance.
- ADR-000337 (new): the decision and its alternatives (a workspace inside RESONANT, a
  separate repository, a private tracer, linking `resonant_app`, Qt's private zip writer or
  zlib, a one-file JSON project, QML).
- `docs/requirements/lumaforge.md` (new): RES-LUMA-001..023.
- Rows in `docs/requirements/requirements.txt`, `docs/decisions/decisions.txt`, `DECISIONS.md`,
  `docs/README.md`, `docs/architecture/README.md`, and a LumaForge section in
  `IMPLEMENTATION_STATUS.md` (category 3: architecture only).
- The phase requests REQ-CHAT-20261206-013..020 in `requests/inbox/` (created by
  `scripts/create_request.py` in the main checkout).

## Tests

- Documentation only: no code changes. The t2 run below runs the documentation, drift,
  layering and manifest checks the change selects.

**Test-Run:** 20261206T133031-1946686

## Regression impact and documentation

- No behaviour changes. The documents are indexed from `docs/README.md` and
  `docs/architecture/README.md`.

## Traceability

REQ-CHAT-20261206-012 -> RES-LUMA-001, RES-LUMA-002, RES-LUMA-003, RES-LUMA-004, RES-LUMA-005, RES-LUMA-006, RES-LUMA-007, RES-LUMA-008, RES-LUMA-009, RES-LUMA-010, RES-LUMA-011, RES-LUMA-012, RES-LUMA-013, RES-LUMA-014, RES-LUMA-015, RES-LUMA-016, RES-LUMA-017, RES-LUMA-018, RES-LUMA-019, RES-LUMA-020, RES-LUMA-021, RES-LUMA-022, RES-LUMA-023 -> WORK-000283 -> evidence (pending)

## Transitions

- 2026-12-06T18:29:59.111779+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-06T18:31:04.463234+00:00 active -> completed by agent-dev-20261206131719-ff86ad
