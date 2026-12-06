# WORK-000280: Sculpting Light: the audit, architecture and plan of computational optics

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-major-implementation-prompt-ei-req-chat-20261206-001.md
**Requirements:** RES-COPT-001, RES-COPT-002, RES-COPT-003, RES-COPT-004, RES-COPT-005, RES-COPT-006, RES-COPT-007, RES-COPT-008, RES-COPT-009, RES-COPT-010
**Decision:** ADR-000336
**Evidence:** VER-000286

## Scope

The owner pasted the "Sculpting Light" prompt (eight computational optics demonstrations) on
2026-12-06 at about 16:49 UTC with "add this prompt and execute". The prompt is recorded whole
in this request; its PART XII phases are the requests REQ-CHAT-20261206-002..010, in its order
(core engine; inverse design with A, B, C; D, E; F, G, H; the automation API; the workspace and
Demo Studio; the scientific documentation; the flagship video; verification). This request is
PART I (the audit, the architecture and implementation plan before modifying the project) and
records PART XIII's definition of done as the last phase's acceptance.

## Implementation

- `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` (new): the audit read from the code
  (no tracer for light; `geometry/TriangleMesh` intersection is a linear scan for picking;
  `manipulators/ReflectorSurface` traces one specular bounce of sound; `electromagnetics/OpticalResonator`
  is paraxial; the material library, jobs, the deterministic thread pool, the optimization
  framework, the visualization data model, the services and automation pattern and Demo Studio
  are reusable; the core cannot read fonts, images or SVG); the domain `src/core/optics` and the
  prompt's abstractions mapped onto it; forward simulation, inverse design, analysis and
  visualization kept apart with one tracer; the `Optical` material domain; sampling,
  determinism and fidelity; the inverse-design stages with their literature; the service,
  automation, workspace and demonstration layers; the plan by request; the risks stated in
  advance (D's separation, E's single-material dispersion, G's ray concentration, caustic
  singularities).
- ADR-000336 (new): the decision and its alternatives (extending the acoustic reflector model,
  optics inside electromagnetics, a rendering ray-tracing library, GUI-only text, exact power
  diagrams everywhere).
- `docs/requirements/computational_optics.md` (new): RES-COPT-001..010.
- Rows in `docs/requirements/requirements.txt`, `docs/decisions/decisions.txt`, `DECISIONS.md`,
  `docs/README.md`, `docs/architecture/README.md` and a section in `IMPLEMENTATION_STATUS.md`
  (category 3: architecture only, no optics code yet).
- Naming decision (made without asking, per the owner's standing instruction not to ask
  questions): the prompt's demonstrations A-H become "Sculpting Light A-H"
  (`demo-optics-a-...` to `demo-optics-h-...`), because the existing demonstrations already use
  the letters A-W.

## Tests

- Documentation only: no code changes. The t2 run below runs the documentation, drift and
  manifest checks the change selects.

**Test-Run:** 20261206T115848-1627748

## Regression impact and documentation

- No behaviour changes. The documents are indexed from `docs/README.md` and
  `docs/architecture/README.md`.

## Traceability

REQ-CHAT-20261206-001 -> RES-COPT-001, RES-COPT-002, RES-COPT-003, RES-COPT-004, RES-COPT-005, RES-COPT-006, RES-COPT-007, RES-COPT-008, RES-COPT-009, RES-COPT-010 -> WORK-000280 -> evidence (pending)

## Transitions

- 2026-12-06T16:58:30.826715+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T16:59:14.135685+00:00 active -> completed by agent-dev-20261204224355-fd84e4
