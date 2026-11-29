# ADR-000251: The Electric Bell demonstration: one calculation, one presentation controller, checked narration

**Status:** ACCEPTED
**Date:** 2026-11-29
**Requirements:** `docs/requirements/electric_bell_demonstration.md` RES-BELLDEMO-001..006
**Request:** REQ-CHAT-20261128-070 (Prompt 30, Part VIII); REQ-CHAT-20261128-071 (Part VIII.3)
**Builds on:**
- ADR-000242, ADR-000247 (the bell's definition, chain and accounting boundary);
- ADR-000245 (the Living Wave Engine: volume layer, camera paths, the `animate` action);
- ADR-000246 (the demonstration standard: narration, live walk-through, recording).

## Context

The bell's physics is complete through its energy accounting (REQ-CHAT-20261128-057..063):
a prescribed source's field and blocked pressure on a baffled face, a lumped or
modal cantilever, the piezoelectric coupling, a load network, solutions in the
frequency domain and in time, and the ledger with its diagnostics. Part VIII asks
for a flagship demonstration of eight scenes on top of it, with volumetric
pressure, structural, piezoelectric, electrical and energy views, two operating
conditions compared, and a conclusion that invents nothing. The owner asked for
the pace of the Living Wave Engine's faster cut and no waiting on a progress bar.

What does not exist: a spatially resolved solution of the chain (REQ-CHAT-20261128-065,
later), the bell's visualization datasets (REQ-CHAT-20261128-068, later), a
Helmholtz resonator in the chain (in no request), a solved bell shell.

## Decision

1. **One calculation in core.** `coupling::computeBellDemonstration` gathers every
   reading the demonstration shows from the bell's own functions (the chain at the
   drive at two fidelities, the frequency responses, the load sweep, the response
   from rest, operating conditions, modes, energy diagnostics). It solves nothing
   of its own; a test compares its readings with direct calls. It takes well under
   a second and runs as a background job started by the first narrated step.
2. **Display readings in core, tested.** `coupling::bellBeamProfile` reconstructs the
   deflection, strain, field and generated charge along the beam from the chain's
   state with the model's bending-layer constants; the charge over the electrode is
   checked against θ q. The pressure field is `coupling::bellPressureSnapshot` and
   `coupling::bellPressureField` of REQ-CHAT-20261128-065 (`coupling/ElectricBellSpatial`),
   so there is one field sampler.
3. **One presentation controller in the application.** `BellPresentationController`
   draws the scenes into the viewport (the volume layer, a scalar mesh for the beam,
   presentation solids for the baffle, the source and the schematic load, an
   overlay of numbers, plots, the energy flow and the conclusion) and plays
   segments on three stated clocks with eased camera moves. It follows the wall
   clock, which is the recording's clock. The viewport gains presentation solids
   that are drawn while the scene is hidden.
4. **One Demo Studio action, `bell`**, beside `animate`, and a launcher in Tools.
5. **Narrated numbers are checked at run time** (`says`): a narration cannot state a
   number the run did not calculate; the step fails and names both.
6. **What is not modelled is said on screen** in every scene: a prescribed tone, no
   Helmholtz resonator, the air not solved around the resonator.

## Consequences

- The demonstration is an ordinary project: another bell configuration in a
  project's `electricBell` extension is presented the same way, and its numbers
  are those of that configuration (narration that states numbers would then fail,
  by design, until it is rewritten).
- When the spatially resolved model and the visualization datasets land, the
  presentation can show them as a further fidelity without changing this design.
- A generic presentation framework shared with the Living Wave Engine is not built
  here: the two controllers share the render layers and camera paths, and their
  common part can be extracted when a third presentation needs it.

## Alternatives considered

- **Extending `WaveAnimationController`.** It is built around full-wave runs and
  their recorded snapshots; the bell's field is analytical and its other views are
  structural and electrical. Rejected.
- **Panels instead of a viewport presentation** (the accounting and mechanics
  panels). Rejected for the presentation: the request asks for cinematic camera
  moves and synchronized views; the panels remain for working by hand.
- **Numbers in the narration filled in at run time.** The narration is synthesized
  before the run starts (and cached by its text), so it must be known in advance;
  checking it at run time keeps it honest instead.
- **Showing a Helmholtz stage.** Not modelled; it would show a missing stage as
  working. Stated as a limitation.
