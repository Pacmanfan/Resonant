# ADR-000294: Programmable physical computing — the material configuration as references from the computing model to the field-programmable materials

**Status:** ACCEPTED
**Date:** 2026-11-30
**Type:** architecture
**Requirements:** `docs/requirements/physical_computing.md` RES-PHC-053..056 (the stages REQ-CHAT-20261128-164..172 add to it)
**Request:** REQ-CHAT-20261128-163
**Builds on:** ADR-000259 (physical information processing), ADR-000279 (field-programmable constitutive materials), ADR-000258 (programmable structures), ADR-000228 (content-keyed revisions)

## Context

Prompt 37 asks for computing networks whose physical transfer behaviour is changed by controlled
local material states, with every stage of control input -> material state -> constitutive
response -> network response computed or explicitly approximated. Prompt 36 left two systems
that each hold half of it: the physical computing model (`src/core/computing`, ADR-000259), whose
devices have fixed parameters, and the field-programmable materials (`src/core/fpcm`,
ADR-000279), whose regions have addressable cells, channels, state snapshots and mechanisms with
constitutive adapters in `src/core/coupling`. The audit is in
`docs/architecture/PROGRAMMABLE_PHYSICAL_COMPUTING_ARCHITECTURE.md`.

## Decisions

1. **One computing model, extended.** A device gains programmable elements (a network parameter
   bound to cells of a programmable region through a geometry); a configuration gains its
   material state (channel values, a shunt, or a commanded snapshot). The computing module may
   include the fpcm data module - both hold no physics - and still includes no physics domain or
   coupling (`tools/check_layering.py`).
2. **References, never copies.** The material configuration names regions, channels and
   snapshots by id and records the revision of each material it was made for; a changed material
   makes it stale, and that is reported (`checkMaterialReferences`), not reinterpreted.
3. **A programmed parameter is computed.** Neither the device nor a configuration states it: it
   is computed from the configuration's material state by the programmed-network stage
   (REQ-CHAT-20261128-165) in `src/core/coupling`, through the mechanism's constitutive adapter
   (`coupling/FpcmMechanisms`) and the element's geometry. Until that stage executes a geometry,
   the backends refuse a programmed device; nothing is substituted.
4. **The catalog says what can be programmed.** A new section, programmable geometries, states
   for each geometry the constitutive property it needs and the parameters it can determine; only
   a mechanism the fpcm catalogue marks implemented and that changes that property programs a
   network.
5. **The material state is part of the configuration's identity.** It is in the configuration's
   content key, so two material states are two reproducible configurations, and every cell of
   every element has a setting in every configuration.
6. **A transfer relationship is a result.** H(omega; q, c) carries its configuration's key and a
   computation record: computed or measured, never written and never labelled measured when it
   was computed.

## Consequences

- A configuration of a programmable device is reproducible from its document and the project's
  materials at the recorded revisions.
- Programmed devices run only once REQ-CHAT-20261128-165 executes their geometry; the catalog
  states this.
- Mechanisms that are interfaces in the fpcm catalogue (dielectric elastomers, magnetostriction,
  anisotropy, phase change, ...) cannot program a network until their physics exists.
