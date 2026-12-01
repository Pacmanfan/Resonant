# WORK-000164: Vibrational Matter Fabricator stage 1: audit, fidelity levels, models and stage plan

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-29-prompt-40-the-vibrational-matt-req-chat-20261129-004.md
**Requirements:** RES-VMF-001, RES-VMF-002, RES-VMF-003, RES-VMF-004, RES-VMF-005, RES-VMF-006, RES-VMF-007, RES-VMF-008, RES-VMF-009, RES-VMF-010
**Decision:** ADR-000293
**Evidence:** VER-000163
**Test-Run:** 20261130T190140-4066836

## Scope

Stage 1 of Prompt 40 (its implementation sequence, "Stage 1 - Physical foundation"): audit the existing
solvers from the sources and tests, select the physical models, define the three fidelity levels, establish
the reference studies (Chladni plates, the singing bowl, the acoustic matter sculptor, VMA-1), place the
fabrication question in the one fabrication architecture of Prompt 41 (ADR-000287, coordinated with its
owner), and plan the stages as separate requests. Documentation only: no capability is added.

## Implementation

- `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` (new): the audit (19 areas, what exists, what each
  demonstration uses, what is missing), the fidelity levels per phenomenon, the models (plates of any
  outline, grain transport, bowl wall and water, Gor'kov radiation force with its validity and 1-D closed
  form, particle dynamics, trapping fields, assembly and VMA-1, inverse design, fabrication in Prompt 41's
  frame), visualization, studio and Demo W, module placement, stage plan, status, literature named.
- `docs/requirements/matter_fabricator.md` (new): RES-VMF-001..010, the rules every stage follows.
- `docs/decisions/ADR-000293-vibrational-matter-fabricator.md` (new) and its rows in
  `docs/decisions/decisions.txt` and `DECISIONS.md`.
- Index rows: `docs/requirements/requirements.txt`, `docs/README.md`, `docs/architecture/README.md`;
  the status section in `IMPLEMENTATION_STATUS.md` (nothing computed yet; what is missing and deferred).

## Tests

- No code changed, so no unit test is added; the t2 run (20261130T190140-4066836, PASS: devsys/structure,
  audits/drift, audits/doc_integrity, audits/invariants, layering/rules) covers the documentation audits. Each later stage adds its
  reference tests (RES-VMF-005).

## Regression impact and documentation

- Documentation only; nothing reads these files. The architecture records that Demo W calculates when it
  runs (the demonstration rule) and that droplets are Level 3, so neither is promised by this stage.

## Traceability

REQ-CHAT-20261129-004 -> RES-VMF-001, RES-VMF-002, RES-VMF-003, RES-VMF-004, RES-VMF-005, RES-VMF-006, RES-VMF-007, RES-VMF-008, RES-VMF-009, RES-VMF-010 -> WORK-000164 -> evidence (pending)

## Transitions

- 2026-11-30T20:06:22.259793+00:00 created in active by agent-dev-20261130145216-3b60d4
- 2026-12-01T00:02:24.620754+00:00 active -> completed by agent-dev-20261130145216-3b60d4
