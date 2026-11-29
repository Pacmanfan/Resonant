# ADR-000242: The Electric Bell as a configuration of general stages

**Status:** ACCEPTED
**Date:** 2026-11-28
**Requirements:** `docs/requirements/electric_bell.md` RES-BELL-001..003
**Request:** REQ-CHAT-20261128-057 (Prompt 30, Parts I and II)
**Builds on:**
- ADR-000233 (conversion stages in one ledger; piezoelectric continua; the duct chain);
- ADR-000228 (the lumped piezoelectric cantilever);
- ADR-000240 (the flagship scenarios and their readiness).

## Context

Prompt 30 asks for a flagship chain from an acoustic source to an electrical
load, with every energy pathway accounted for. The audit
(`docs/physics/ELECTRIC_BELL.md`) found that most stages exist separately:
- a lumped piezoelectric cantilever and a 3D piezoelectric continuum;
- conversion stages, chains and the accounting ledger;
- one acoustic-to-electrical chain, a plane wave in a duct closed by a plate;
- analytical acoustic sources and a full-wave solver.

What is missing is the path between them in a free field: the coupling
`acoustic.pressure-to-structure` is planned and refused, no source's field
loads a structure, and the cantilever knows base acceleration and a resistor
only. The scenario of ADR-000240 also names a bell's shell as the source,
which no model radiates from.

## Decision

1. **One definition, general stages** (`coupling/ElectricBell`).
   - The system is a source, a medium, a layered resonator with its mounting,
     transducer layers with electrodes, and a load network.
   - It lives in `src/core/coupling`, the only place that may join the
     acoustic, mechanical and electrical models.
   - It builds the existing lumped cantilever from its layers. It does not
     copy that model.
2. **The source is prescribed.**
   - Its strength is given. A struck bell's shell is not modelled, and a
     definition asking for modelled source dynamics is refused.
   - The name "bell" describes the tone, not a solved shell. The scenario
     file keeps the shell stages at "partial".
3. **The mounting is part of the definition.**
   - A strip open to the same field on both faces receives no net first-order
     load. The resonator is therefore baffled (blocked pressure 2 p) or covers
     a small sealed housing (p), and nothing else is accepted.
4. **Parameters by path.**
   - Every numeric parameter is read and changed through the JSON form's
     path. Sweeps, optimization and forms use this one mechanism.
   - A change returns a new, validated definition.
5. **Fidelity labels.**
   - Four labels: reduced-order, modal, spatially resolved, fully coupled
     spatial multiphysics. Each of the first three states what is not
     solved.
6. **Later steps extend, in order** (REQ-CHAT-20261128-058..073): the
   source's field and the load on the face; a multi-mode resonator; the
   constitutive reduction from tensor constants; load networks; the coupled
   solution; the ledger; validation; the spatially resolved model; studies;
   the workspace and the demonstration.

## Consequences

- The definition alone computes no response. Until the later steps land, the
  status lists the chain as defined, not solved.
- The existing duct chain (RES-CONV-006) stays as the plane-wave reference.
- A resonator other than a layered cantilever needs its own reduced model
  before the definition accepts it.

## Alternatives rejected

- **A bell-specific solver.** It could not serve other harvesters, and the
  request forbids it.
- **A free strip in the field.** Its net load is a diffraction effect of
  second order in k h, which no model here computes.
- **Modelling the bell's shell as the source now.** No curved-shell radiation
  model exists; presenting a prescribed source as a solved bell would
  misstate the physics.
