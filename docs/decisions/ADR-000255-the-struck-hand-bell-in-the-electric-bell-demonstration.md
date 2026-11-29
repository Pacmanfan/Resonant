# ADR-000255: The struck hand bell in the Electric Bell demonstration, and computed sounds

**Status:** ACCEPTED
**Date:** 2026-11-29
**Requirements:** `docs/requirements/electric_bell_demonstration.md` RES-BELLDEMO-008..010
**Request:** REQ-CHAT-20261128-048 (Demonstration I: "Introduce the bell geometry ...")
**Builds on:**
- ADR-000251 (the Electric Bell demonstration: one calculation, one presentation
  controller, checked narration);
- REQ-CHAT-20261129-006 (the struck hand bell: `coupling/HandBell`, its modes, the
  clapper's strike, its sound radiated from its own surface, the chain driven by it);
- ADR-000246 (the demonstration standard: narration, live walk-through, recording).

## Context

Demonstration I as landed by REQ-CHAT-20261128-070/-071 starts from a prescribed tone
half a metre above the wall; the bell itself is not modelled. The owner watched it and
rejected it: "I would have expected to see an actual bell being struck. This is not
what we agreed on." He decided (2026-11-29):

1. the bell is a hand bell struck by its clapper;
2. the bell's computed ringing must be heard, in the live demonstration and in the
   video (computed: nothing recorded or invented);
3. a Helmholtz resonator tuned to a partial of the bell sits between the bell and the
   cantilever: bell, sound, Helmholtz resonator, piezoelectric cantilever, load.

REQ-CHAT-20261129-006 supplies the physics of the struck bell: an illustrative bronze
shell of revolution meshed with 20-node elements, its modes classified by nodal
diameters n and circles m, the Hertz contact of the clapper, the ringing as a sum of
partials each radiated by a full-wave run, a second, coarser run per partial whose
change is the stated uncertainty, the cantilever retuned to the prime and driven by
the bell's pressure on its face, the ledger from the strike to the load, and a WAV of
the pressure at a listener. Its calculation takes tens of seconds (one full-wave run
per partial and resolution); the prescribed-tone chain took well under a second.

The demonstration standard knows supplied sounds only: a WAV inside the resources,
labelled, named supplied in the manifest, mixed into recordings and not played live.

## Decision

1. **The struck bell is the source.** The demonstration's first scenes are the bell's:
   the system with the bell and its clapper, the strike, the ringing, the sound leaving
   the bell, the resonator; the conversion scenes of ADR-000251 stay and are driven by
   the bell's computed sound. Nothing of the prescribed tone is shown as the bell.
2. **One calculation, in two parts, in core.** `coupling::computeStruckBellDemonstration`
   (in `coupling/BellDemonstration`) gathers what the bell's scenes show from
   `coupling/HandBell`: first the modes and the strike (seconds), then the ringing with
   its field on the display's grid, the chain driven by it and the chain's readings on
   the system as driven. It solves nothing of its own; a test compares its readings
   with the ringing's record. The presentation controller runs both parts as one
   background job started when the project opens; a step that needs the second part
   waits for it with the state on screen, and the sequence places that wait after the
   scenes that need only the first.
3. **Display readings in core, tested.** The bell's surface is the boundary of its
   20-node mesh, deformed by the ringing's own `displacementAt`; the clapper's travel is
   the strike's record (its speed at contact, the indentation, the rebound speed from
   the energy it keeps); the field is the partials' transfers on the grid, each point
   starting at its travel time as the ringing's probes do. What is drawn larger than
   calculated (the bell's deformation, the indentation) carries its factor on screen;
   what is schematic (the clapper's rod, the handle, the leads) is labelled so.
4. **A computed sound.** A step's sound may be a WAV that the demonstration's own
   calculation wrote into the run folder in this run. The manifest names it
   `computed`, with what computed it, the step that wrote it and its SHA-256; it is mixed into the recording like a supplied
   sound and played in a live walk-through. A computed sound that is missing fails its
   step: it is never left out silently, and it is never a supplied file.
5. **The Helmholtz resonator is shown from its definition, or its absence is stated.**
   When the chain holds a resonator, its scene shows its geometry, its tuning and its
   gain at the partial from the chain's record (the resonator and the cantilever solved
   together, two-way, since REQ-CHAT-20261129-011); while it does not, the overlay and the
   limitations say that the chain has no resonator. Nothing is drawn that the chain
   does not contain.

## Consequences

- The demonstration needs tens of seconds of background calculation; the sequence
  narrates the system and the strike first, so the recording does not open on a wait.
- Every radiated number on screen carries the ringing's stated uncertainty.
- The demonstration standard (RES-DEMO-017) gains a second kind of sound; recordings
  and live runs play the bell's computed ringing.
- Narrated numbers are checked against the run as before (RES-BELLDEMO-004); they now
  include the bell's numbers.

## Alternatives considered

- **A cached ringing loaded from a file.** Faster to start, but the owner asked for the
  ringing computed in the run; a cache would also need its own provenance. Rejected.
- **Showing the bell's modes and strike, but keeping the prescribed tone for the sound.**
  The owner's point is that the bell's own sound drives the chain. Rejected.
- **Synthesizing a bell sound from the partials' frequencies alone.** Not the computed
  pressure at the listener; it would be invented. Rejected.
