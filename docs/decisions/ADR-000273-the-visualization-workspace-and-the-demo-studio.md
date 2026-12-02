# ADR-000273: One visualization workspace in the application, driven by the Demo Studio's `layers` action

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-030 (Prompt 28, Part XVIII)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-084..086.

**Builds on:** the layer stack and its renderer (RES-VIS-071..073), presets (RES-VIS-074..077),
configurations (RES-VIS-081..083), the Demo Studio, the Living Wave Engine's camera paths.

## Context

The Demo Studio is operational and tested and must not be rebuilt. Demonstrations must be
able to select layers, change techniques, animate fields, move the camera, keep plots and
3D views in step, probe, transition between configurations, save and restore states and
capture deterministic screenshots.

## Decision

1. **One workspace per window** (`VisualizationWorkspace`): the registry, the stack (drawn
   by one `LayerStackRenderer` added to the viewport's renderer), the time, probes and
   states. The dock (Part XIX) and the Demo Studio edit the same object.
2. **One new Demo Studio action, `layers`,** with operations for everything above; the
   existing actions (`camera`, `animate`, `capture`) keep their roles. Replaying a step
   (going back) re-applies a `layers` step, since it only changes the view.
3. **Results enter through the adapters** (`importResults`): the displayed acoustic field,
   the latest full-wave and electromagnetic results, wrapped, never copied.
4. **States are visualization configurations** (`capture` / `restore`): a state that needs a
   dataset the workspace lacks is refused with the list, not shown with another result.
5. **Screenshots carry a digest** of the pixels, so determinism is checked, not assumed.

## Consequences

- A transition step completes the camera path at once in unattended runs; recordings use
  the existing `animate` / `camera` pacing.
- Existing demonstrations are unchanged; improving them is recorded, not done here.
- The engine keeps one owner (ADR-000296): `layers` is added through the documented action
  interface with its own controller, like the bell's action, agreed with the Prompt 29 track;
  no schema, run-state or timeline change is made here.
