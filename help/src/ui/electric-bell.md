---
id: ui.electric-bell
title: The Electric Bell: from sound to electricity
category: User Interface Reference
order: 125
status: available
summary: Follow a sound into an electrical circuit - the source's field, a resonating piezoelectric cantilever, the voltage and power in a load and the energy ledger, every number calculated while you watch.
keywords: [electric bell, demonstration, energy conversion, piezoelectric, cantilever, harvester, energy ledger, efficiency, acoustic field]
related: [ui.demo-studio, ui.viewport]
---

**Tools > THE ELECTRIC BELL** starts Demonstration I. A tone source half a metre
above a rigid wall drives a 30 mm cantilever set flush into the wall; a
piezoelectric layer on the cantilever feeds a resistor. The demonstration
follows the energy through every stage and accounts for all of it.

Everything you see is calculated by the application in the run, from the
Electric Bell system stored in the project
(`examples/conversion/electric-bell.resonant`). The numbers the narration says
are checked against the calculation while it runs.

## What happens when you start it

1. The example opens. Its calculation starts in the background at once and takes
   well under a second: nothing waits on a progress bar.
2. The system, with the model's fidelity on screen.
3. The source switches on: its pressure wave spreads, is reflected by the wall,
   and doubles the pressure on the cantilever's face.
4. The cantilever resonates. Its deflection is drawn larger than calculated, by
   the factor on screen; its frequency response, its build-up from rest and its
   bending modes follow.
5. The piezoelectric layer: the strain, the potential and field across the layer,
   the charge along the electrode, and how the circuit acts back on the resonance.
6. The voltage, current and power in the resistor.
7. Where the energy goes: into heat, back into sound, and into the load, in the
   steady state and from rest.
8. Two other operating conditions, and why the most power and the best
   efficiency need different loads.
9. The conclusion and the limitations.

## What it does not show

- The bell itself: the source is a prescribed tone, its shell is not modelled.
- A Helmholtz resonator: none is part of this chain.
- The air around the cantilever: the field is the source's, with the wall's
  reflection; the cantilever's own sound is accounted for, not drawn.

Walk it step by step, with Back and Pause, or record it, from
[Demo Studio](demo-studio.md).
