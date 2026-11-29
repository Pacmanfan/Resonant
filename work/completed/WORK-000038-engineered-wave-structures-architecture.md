# WORK-000038: Engineered wave structures: architecture audit and physical requirements

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-31-energy-focusing-meta-req-chat-20261128-074.md
**Requirements:** RES-META-013, RES-META-014
**Decision:** ADR-000241
**Evidence:** VER-000040
**Test-Run:** 20261128T213237-1747985
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part I (the architecture audit) and the ownership rules of Parts XII and XIV, as step 1 of the prompt's implementation order. The remaining parts are the requests REQ-CHAT-20261128-075 to -093.

## Implementation

- `docs/architecture/ENGINEERED_WAVE_STRUCTURE_AUDIT.md` (new): the wave solvers, acoustic and elastic models, geometry, periodic support, materials, boundary conditions, frequency-domain, transient and eigenvalue capabilities, optimization, field display, demonstrations and accounting as they are; what is missing with the smallest foundation and its owner; what is reused; the ownership table of the shared interfaces.
- `docs/requirements/metamaterials.md`: RES-META-013 (audit and reuse) and RES-META-014 (one periodic description, physics by domain, six fidelity classes, five capability states).
- ADR-000241: `src/core/metastructure` owns the periodic description without physics; acoustics first; integration in coupling; the plane-wave expansion chosen over Bloch-periodic FDTD faces.
- Index lines in `DECISIONS.md`, `docs/decisions/decisions.txt`, `docs/requirements/requirements.txt`, `docs/README.md`, `docs/architecture/README.md`; a new section in `IMPLEMENTATION_STATUS.md`.

## Tests

- No code changed. The documentation audits (doc integrity, drift, invariants), the layering check and the CMake build with CTest ran in the linked t2 run; the core suite was unchanged (cached).

## Regression impact and documentation

- Documentation only. The audit states the condition at its date and points to `IMPLEMENTATION_STATUS.md` for the current one.

## Traceability

REQ-CHAT-20261128-074 -> RES-META-013, RES-META-014 -> WORK-000038 -> evidence (pending)

## Transitions

- 2026-11-29T02:32:33.714167+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-29T02:37:27.774798+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
