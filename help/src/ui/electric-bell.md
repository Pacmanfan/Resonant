---
id: ui.electric-bell
title: The Electric Bell: from a struck bell to electricity
category: User Interface Reference
order: 125
status: available
summary: Strike a hand bell and follow its sound into an electrical circuit - the clapper's blow, the bell's modes, its ringing (heard, as calculated), its sound leaving it, a Helmholtz resonator, a piezoelectric cantilever, the energy in a load and the ledger from the clapper to the load.
keywords: [electric bell, hand bell, clapper, bell modes, demonstration, energy conversion, Helmholtz resonator, piezoelectric, cantilever, harvester, energy ledger, computed sound]
related: [ui.demo-studio, ui.viewport]
---

**Tools > THE ELECTRIC BELL** starts Demonstration I. A small bronze hand bell
hangs above a wall and is struck by its clapper. In the wall, a Helmholtz
resonator tuned to the bell's prime; in its cavity, a piezoelectric cantilever
wired to a resistor. The demonstration follows the energy from the clapper's
blow to the resistor and accounts for all of it.

![The clapper's strike: the bell's wall displacement and the calculated contact force](../images/screenshots/electric-bell-strike.png)

Everything you see and hear is calculated by the application in the run, from
the Electric Bell system stored in the project
(`examples/conversion/electric-bell.resonant`) and an illustrative hand bell.
The numbers the narration says are checked against the calculation while it
runs.

## What happens when you start it

1. The example opens. The bell's modes and the clapper's strike are calculated
   first, in tens of seconds (the bell's finely meshed shell); the bell's sound
   (a full-wave calculation of the air for each partial) takes longer and runs
   in the background while the first scenes are shown.
2. The system, with the fidelity of every stage on screen.
3. The strike, in slow motion: the clapper meets the lip (the bell cut away to
   show it), the contact force, the bell's deformation drawn larger by the
   factor on screen.
4. The ringing: the bell's partials with their nodal diameters and circles, each
   shape in motion, then the bell's sound at a listener, played as calculated,
   and how each partial decays.
5. The sound leaving the bell's surface, on a slice through the bell and the
   resonator's mouth, with the uncertainty of the radiated numbers.
6. The Helmholtz resonator, cut away: how it answers the bell.
7. The cantilever in the resonator's cavity, the piezoelectric layer, the voltage
   and the energy in the resistor.
8. Where the clapper's energy goes, stage by stage, and the same strike fed to
   other designs (no resonator, a cantilever not tuned to the bell, a heavier
   load).
9. The conclusion and the limitations.

## The bell's sound

The sound you hear is the pressure the calculation gives at a listener point,
written in the run folder as `hand-bell-listener.wav` (normalized to its peak).
It is not a recording: the run manifest names it a computed sound. In a live
walk-through it is played through the audio player; in a recording it is in the
sound track.

## What it does not claim

- The bell is illustrative (no particular bell is copied) and its damping is
  assumed.
- The air does not act back on the bell; the resonator is a lumped model and the
  cantilever a reduced-order one.
- The radiated numbers carry the change between two grid resolutions as their
  uncertainty; it is on screen with each of them.

Walk it step by step, with Back and Pause, or record it, from
[Demo Studio](demo-studio.md).
