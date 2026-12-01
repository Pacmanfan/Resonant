# ADR-000296: Demo Studio evolution - one owner of the engine, the existing system extended

**Status:** ACCEPTED
**Date:** 2026-12-01
**Request:** REQ-CHAT-20261128-033 (Prompt 29, step 1: the audit)
**Requirements:** RES-DEMO-021 (`docs/requirements/automation.md`)
**Builds on:** ADR-000215 (Demo Studio), ADR-000246 (the demonstration
standard), ADR-000252 (deterministic recording), ADR-000280 (video export)

## Context

Prompt 29 extends Demo Studio into a presentation and video-production system
in 24 steps (REQ-CHAT-20261128-034..056 after this audit). Steps 8-11
(recording, the frame clock, video export, narration) and 16 (Demonstration I)
are done. The audit (`docs/demos/DEMO_STUDIO_GAP_REPORT.md`) found a working
runner with event-based waiting, manifests, presenter mode, narration and
recording, and these gaps: no explicit run state, profile camera and
visualization fields parsed and never applied, an instant camera step, no
timeline, no visualization control from steps, no authoring, a strict version 1
schema without migration, no coverage registry, and Demo G outside the
laboratory. The request warns against several agents modifying the same
execution engine independently.

## Decision

1. **Extend, never replace.** Every step builds on `src/core/demo` (formats),
   `src/app/DemoController` (the engine) and Demo Studio; demonstrations A-I,
   P, R and V keep running unchanged until a step upgrades them, and their
   tests are never weakened.
2. **One owner of the engine.** The demonstration schema, the execution engine
   and the timeline are changed by one track at a time: the Prompt 29 track
   processes steps 2-24 in order. Other tracks add demonstrations through the
   documented action interface and their own controllers (as the bell, the
   adaptive resonator, computing with waves and the Living Wave Engine do), and
   ask the owner for engine changes.
3. **Order and grouping.** Steps 2+3, 6+7, 13+14 and 22+23 share one
   verification run each (ADR-000277 batching); every other step, including
   each new demonstration J-N, has its own. The umbrella request closes with
   this audit; its acceptance list is checked item by item in step 24
   (REQ-CHAT-20261128-056).
4. **Honesty carries through.** A demonstration concept that needs physics that
   does not exist is listed as such (gap report section 6) and is implemented
   only to the extent the physics supports, with the boundary stated in the
   demonstration itself.

## Consequences

- No two agents change `DemoController` at once; later steps can rely on the
  schema they inherit.
- The gap report is the reference each step's request cites for what it adds
  and what stays out.
- Steps that touch shared visualization code (step 6 with the layer stack of
  Prompt 28) coordinate with that code's owner before changing it.
