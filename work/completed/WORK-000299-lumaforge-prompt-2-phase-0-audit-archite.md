# WORK-000299: LumaForge Prompt 2 phase 0: audit, architecture and plan of computational optical engineering

**Test-Run:** 20261206T224904-200449

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-computation-req-chat-20261206-021.md
**Requirements:** RES-LUMA-024, RES-LUMA-025, RES-WOPT-001, RES-OFAB-001
**Decision:** ADR-000338
**Evidence:** VER-000304
**Test-Suites:** layering, scripts

## Scope

LumaForge Prompt 2 ("Computational Optical Design, Diffractive Engineering &
Microfabrication"), its Phase 0: the audit of the shared optical engine, LumaForge and the
fabrication code against the prompt, the architecture, the requirements and the plan by phase.
No code: phases 1-8 are REQ-CHAT-20261206-022..029.

Decisions (ADR-000338, recorded with its alternatives):
- Wave optics as new, separately named files of the shared engine `src/core/optics`, beside the
  tracer and sharing its materials, spectra and colour; LumaForge consumes it and implements no
  propagation of its own (the prompt's "two engines, one boundary" inside one engine).
- A Fourier transform of the core's own (`src/core/dsp`), any length, deterministic over the
  thread pool; no new dependency.
- The scalar thin-element model stated on every result, with its validity (`d/lambda`), and
  refusal or an unreliable mark when a numerical check fails.
- Inverse design with analytic gradients through the propagation; Gerchberg-Saxton first for
  holograms.
- Fabrication engineering in `src/core/fabrication` without physics (profiles, microrelief,
  export, replication, feasibility, jobs prepared and never executed, calibration); material
  profiles in `optics`; the optical coupling in LumaForge's model. No machine is driven.
- Project format 2 (kinds freeform, diffractive, hologram, hybrid) in phase 2, where the
  diffractive designs arrive; phase 1 reaches its demonstrations through LumaForge's own Demo
  Studio window (the prompt allows the reorganization).
- The 20 W 1064 nm fiber laser is one device profile among others, with nominal, demonstrated
  and unknown values kept apart.

## Implementation

- `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (new): the audit (what exists and is
  reused, what is missing, extended, isolated; what is too large for one increment), the
  discrepancies between the prompt and the repository, the two optical engines and their
  boundary, the wave engine's data model, numerical policy, validation references, inverse
  design, holograms, hybrid optics and structural colour, diffractive structures, fabrication,
  materials and characterization, the application (schema 2, creation choices, workflow and
  windows, visualizations, automation, the Demo Studio, documentation), testing, the plan by
  phase, what is left as interfaces, the needs from the shared engine and the risks.
- `docs/decisions/ADR-000338-wave-optics-and-optical-engineering-for-lumaforge.md` (new) and
  its row in `docs/decisions/decisions.txt`.
- `docs/requirements/wave_optics.md` (new, RES-WOPT-001..014),
  `docs/requirements/optical_fabrication.md` (new, RES-OFAB-001..010),
  `docs/requirements/lumaforge.md` (RES-LUMA-024..039 appended; header), and their rows in
  `docs/requirements/requirements.txt`.
- `docs/README.md`, `docs/architecture/README.md`, `IMPLEMENTATION_STATUS.md` (category 3:
  architecture only).

## Tests

- No code changes. The t2 run 20261206T224904-200449 (PASS) covers the documentation, drift, layering and repository audits
  over the new documents (linked below as **Test-Run:**).

## Regression impact and documentation

- Documentation only; nothing builds differently. The documents name the new files the phases
  add and the path requests the shared engine's owner receives (section 10.2).

## Traceability

REQ-CHAT-20261206-021 -> RES-LUMA-024, RES-LUMA-025, RES-WOPT-001, RES-OFAB-001 -> WORK-000299 -> evidence (pending)

## Transitions

- 2026-12-07T03:48:27.065354+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T03:49:31.046215+00:00 active -> completed by agent-dev-20261206131719-ff86ad
