# ADR-000279: Field-programmable constitutive materials — a physics-free data module that references materials, a mechanism for every change and its kind, state bound to the material revision, an envelope that extrapolates nothing

**Status:** ACCEPTED
**Date:** 2026-11-30
**Type:** architecture
**Requirements:** `docs/requirements/fpcm.md` RES-FPCM-001..006 (the stages REQ-CHAT-20261128-154..162 add to it)
**Request:** REQ-CHAT-20261128-153
**Builds on:** ADR-000205 (layers and domains), ADR-000225 (dynamic material state), ADR-000228 (architected matter), ADR-000244 (adaptive systems: tuning mechanisms), ADR-000258 (programmable structures)

## Context

Prompt 36 (the second of that number) asks for materials whose state - and through
it their constitutive response - is changed deliberately by an applied field, laid
out in addressable regions, coupled to the existing mechanical and wave physics,
optimized, measured and demonstrated. The audit
(`docs/architecture/FPCM_ARCHITECTURE.md`) found the ingredients spread over the
application: library materials and architected-matter regions with sourced values,
property fields and an `Adaptive` class; state variables and point states of the
dynamic material state; a piezoelectric solid that solves the potential between
electrodes; tuning mechanisms that change a mode's stiffness by preload and by a
shunt; Kirchhoff plates with harmonic and transient analyses. It found no
representation that ties a material to a field-dependent mechanism, no electrodes
or control channels outside the electric bell, no record of commanded versus actual
state, and no operating envelope.

## Decisions

1. **A data module without physics** (`src/core/fpcm`), like matter, material state
   and programmable structures: field-responsive materials, the mechanisms
   catalogue, programmable regions with addressable cells and electrodes, control
   channels, state snapshots, operating envelopes, the project extension `fpcm`. It
   includes no physics domain and no coupling; the mechanisms' equations live in
   the domains and their adapters in `src/core/coupling`.
2. **References, never copies.** A field-responsive material names the library
   material or architecture region it is, with the revision it was taken at, and
   reuses `matter::SourcedValue` for its parameters and `materialstate` for its
   state variables and point states.
3. **A mechanism for every change, with its kind.** A control input is accepted only
   when the material's mechanism has a relation for it; every property change of a
   mechanism is intrinsic, effective, geometric or configuration, with its relation.
   The catalogue marks a mechanism implemented only when its equations and adapter
   exist and are tested.
4. **State bound to the definition.** A snapshot is commanded, actual or measured,
   holds one point per addressable cell, and names the material's content revision
   (a digest of its definition) and the model configuration; a snapshot of another
   revision is reported stale.
5. **An envelope that extrapolates nothing.** Validated, documented and hard ranges,
   nested; a quantity without a stated range is unsupported.
6. **Configuration changes stay in programmable structures.** Connectivity and
   arrangement are Prompt 35's; a field-programmable material can become the model
   of a programmable structure's material mechanism later, by reference.

## Consequences

- The stages add mechanisms, electrode fields, couplings, property fields, wave
  evaluations, inverse design, the Studio, EPEWL-1, the laboratory and Demo S on
  this record without changing its meaning.
- Mechanisms without physics remain listed as interfaces with what they miss; no
  demonstration may use them as if they were implemented.
