# ADR-000308: Visualization choreography

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-038 (Prompt 29 step 6, "PART V - Visualization
Choreography", integrated with Milestone 28)
**Requirement:** RES-DEMO-026 (`docs/requirements/automation.md`)
**Builds on:** ADR-000273 (the visualization workspace and the `layers`
action), ADR-000296 (one owner of the engine), ADR-000305 (camera
choreography), ADR-000306 (presentation sequences)

## Context

The audit (`docs/demos/DEMO_STUDIO_GAP_REPORT.md`, section 5) found:
"What a demonstration cannot do with them today: add, remove or hide a layer,
or change a colour map, threshold or opacity from a step". Milestone 28 then
added the `layers` action. It changes the layer stack at once, applies
presets, sets the scene time, probes, and saves and restores states with a
camera transition.

The request asks for more:

- changes made over time during execution;
- coordinated multitechnique scenes;
- synchronized views that share the correct simulation time and data
  source;
- spotlights on physical phenomena;
- comparison sequences between two states.

## Decision

1. **Five operations are added to the `layers` step; the workspace's own
   stay as they are.** `animate`, `ensemble`, `sync`, `spotlight` and
   `compare` are handled by the demonstration engine. Their planning and
   checks are pure functions in `src/core/demo/VisualizationChoreography`.
   That module is demonstration infrastructure: it reads the visualization
   data model and includes no physics domain.
2. **A layer transition changes display settings, never data.**
   `planLayerTween` refuses a change of dataset or derived quantity.
   - Continuous settings are interpolated: opacity, a fixed range,
     thresholds, the scale's opacity, sizes, density as a whole stride,
     levels, a harmonic field's phase, and a fixed time.
   - Discrete settings switch at the end: colour map, scaling, technique,
     quality, an automatic range.
   - Hiding fades out and then hides; showing appears transparent and fades
     in.
   - A smooth change of a discrete setting is the step's picture dissolve
     (ADR-000306), so no colour map is ever blended into a false one.
   - `LayerAnimator` applies each intermediate layer through the
     workspace's `updateLayer`, so every frame passes the layer stack's
     checks. It runs on the wall clock, or frame by frame on the frame
     clock, like the camera director.
3. **A spotlight is a set of layer transitions.** The layers kept are shown.
   Each other visible layer is dimmed or faded out and hidden. The stack as
   the first spotlight found it is kept, and `off` returns to it.
4. **Synchronized views are checked, not assumed.** `sync` sets the
   workspace's single time. It then reports, for every visible layer, the
   frame at or before that time and the source result its dataset states. It
   fails when a series has no frame there or the sources differ, so a
   presentation cannot show two runs, or two times, as one moment. Probes
   at points record readouts with their values, units, sources and times.
5. **An ensemble is atomic.** Several layers are checked against their data
   first and then added together; if one fails, none is added.
6. **A comparison blends pictures of two saved states.** The first state's
   window picture is taken, and the second state is restored. The
   transition overlay then dissolves or wipes from one picture to the other
   with their names. The second state is exactly what is shown at the end.

## Consequences

- Demonstrations can sequence layers, focus on phenomena and compare
  results smoothly and reproducibly. What every step changed is in its
  result.
- `sync` covers the workspace's layers and probes. Other panels with plots
  (analysis, accounting, laboratory) and the presentation controllers keep
  their own clocks. That is stated, and the check does not claim them.
- Colour maps and techniques switch at the end of a transition (or under a
  picture dissolve). A gradual colour-map morph would show colours that
  belong to neither map, and is not offered.
