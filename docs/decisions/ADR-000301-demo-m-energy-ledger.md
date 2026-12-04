# ADR-000301: Demonstration M - the energy ledger of a microwave-heated layer, in space and in the books, every junction checked

**Status:** ACCEPTED
**Date:** 2026-12-03
**Requirements:** `docs/requirements/accounting.md` RES-ACC-017
**Request:** REQ-CHAT-20261128-052 (Prompt 29, step 20: Demonstration M, The Energy Ledger)
**Builds on:**
- ADR-000226 (unified accounting: the ledger, conservation checks, numerical
  error that is not loss);
- ADR-000267 (energy-flow visualization: the Poynting vector, intensity and
  pathways from ledgers);
- ADR-000273 (the visualization workspace and its layers);
- ADR-000296 (other tracks add demonstrations through the documented action
  interface).

## Context

The request asks to make energy transformations understandable in nine steps:
the system, its inputs, stored energy, transfer, conversion, dissipation, the
ledger, input against output, and the conservation residuals. It names five
views: spatial energy-density maps, energy flux vectors, animated flow, Sankey
diagrams and numerical energy panels. The lead added two conditions: the
ledger must close within its stated numerical errors, and every junction must
be checked.

The accounting (RES-ACC-001..016) already keeps ledgers with conservation
checks, histories and a flow diagram whose band widths are the amounts. Its
microwave example couples an exact layered wave solution to heat conduction,
which is a real conversion between two solvers, and its heating study closes
within the solvers' numerical errors. Three things were missing:
- views of energy in space (the visualization's energy-flow functions had no
  caller);
- a per-junction view of the books;
- Demo Studio steps for the accounting.

## Decision

1. **The microwave-heated food layer.** It has one input (the incident wave),
   two kinds of storage (the wave's field and heat), a conversion between two
   solvers, a loss to the outside (convection), and a heating study with
   histories. Demonstrations I and O already tell the acoustic-to-electric
   chain.
2. **The energy in space is computed, never drawn.**
   `coupling::energyScene` takes the exact layered solution and the coupled
   run, and gives datasets on the plane through the slab:
   - the energy density, the converted power density and the Poynting vector;
   - the energy velocity S / w;
   - the temperature and the conducted heat flux.

   It also gives tracers moving at the energy velocity along the Poynting
   vector, and the local checks of each junction that space resolves (reported
   apart from the global ledger, RES-ACC-012). It renders nothing itself: an
   application presenter (`EnergyFlowPresenter`) registers the datasets with
   the visualization workspace and adds ordinary layers.
3. **Junctions are read from the result.** `coupling::accountingJunctions`
   lists every internal transfer (what the source gave, what the destination
   received) and, for a coupled system, each participant's own balance. It
   recomputes nothing. The Accounting panel shows them in a Junctions tab with
   the scene's local checks.
4. **Animated flow on the run's clock.** The tracers loop once per slowest
   crossing (about two nanoseconds), played over a stated number of seconds on
   screen, and the slow-down is stated. While a recording runs, the playback
   follows the recording's own frames, so the same configuration gives the same
   frames.
5. **Steps that check what they say.** The Demo Studio actions are:
   - `accounting.run` (a job; the energy check's status, the inputs and the
     junctions it names);
   - `accounting.scene` (fails unless every local check closes, or when an
     expected feature of the result is outside its stated range);
   - `accounting.flow`;
   - `show` with `panel: accounting`.

   Every qualitative claim in the narration is one of these checks. No caption
   or narration states a number.

## Consequences

- Any accounting study whose source is a layered system in a plane wave can be
  shown in space from the panel's **Show in space**. Other systems are refused
  with the reason.
- The plane is drawn just in front of the slab's object. A plane wave on an
  infinitely wide slab varies only through the depth, so the picture repeats
  across the width, and the datasets say so.
- The total electromagnetic energy density of the standing wave in front of
  the slab is uniform, because the electric and magnetic energies exchange.
  The demonstration therefore never claims a standing pattern in it. The
  tests check this uniformity and the energy velocity c (1 - R) / (1 + R) as
  closed forms.
