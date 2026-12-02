# ADR-000288: Field-programmable materials act on a distributed network only through their modelled chain

**Status:** ACCEPTED
**Date:** 2026-12-02
**Request:** REQ-CHAT-20261128-176 (Prompt 38, stage 4 of 8)
**Requirements:** RES-DPS-021..025 (`docs/requirements/distributed_physical_systems.md`)
**Builds on:** ADR-000279 (field-programmable constitutive materials), ADR-000283 (the network
operator), ADR-000286 (sensing, messages and coordination)
**Method:** `docs/physics/DISTRIBUTED_MATERIALS.md`

## Context

Stage 4 asks for material regions in the nodes of a distributed system, with independently
controlled constitutive states that are coordinated across the nodes. The chain must stay
explicit:

control input -> material internal state -> constitutive response -> network response

The request also asks for switching time, hysteresis, the energy of a state change, the control
energy, thermal effects, limits, reversibility, fatigue and uncertainty. Its principal question
is whether coordinated material states improve the network against independently chosen ones.

The existing pieces are:

- `src/core/fpcm`: field-responsive materials with a mechanism, a transition law, an operating
  envelope and parameters with their uncertainty (RES-FPCM-001..006);
- `coupling::evaluateMechanism`: the `piezoelectric.shunt-stiffness` mechanism, which gives a
  piezoelectric layer's effective modulus Y_eff from the shunt across its electrodes
  (RES-FPCM-009);
- `src/core/coupling/FpcmSwitching.h`: transitions by the material's law, with threshold and hysteresis
  laws refused because no mechanism with such a law has a model (RES-FPCM-014..016);
- the network operator with its port models (stage 2).

Missing: a port whose constitutive response comes from a material, and the network-level
comparison.

## Decision

1. **Two port models carry a material** (`portModels()`; a port names its material, and the
   description refuses a material on a port model that takes none, and a material port
   without one):
   - `mechanical.piezo-shunted`: a lumped coordinate on a structural spring and damper and a
     piezoelectric strip loaded along its length (31 mode), k_layer = Y_eff w t / L;
   - `acoustic.piezo-membrane`: a piston on such a strip,
     Z = (c + j w m + (k + k_layer) / (j w)) / S^2, with its radiation from the network.
2. **The material's state is its actual shunt.** A command reaches it only through the
   material's transition law. *Instantaneous* is labelled quasi-static. *First-order* relaxes
   the shunt's conductance and capacitance with tau. Threshold and hysteresis laws are refused,
   as `FpcmSwitching` refuses them.
3. **The constitutive link is the existing mechanism** (`coupling::evaluateMechanism`); no
   second piezoelectric model is written. The materials come from the project's fpcm workspace
   (`coupling::networkMaterials`).
4. **Every chain is reported link by link** (`coupling::materialChain`), with its costs and
   limits: the switching time, the bound 1/2 C^S V^2 of the switching loss, the shunt's power,
   the layer's voltage classified in the envelope, the reversibility of the law, and its
   assumptions and warnings.
5. **Uncertainty is propagated through the whole chain** (`coupling::objectiveSpread`): the
   material parameters that state an uncertainty are sampled, and the network is solved again
   for each sample.
6. **The research question is answered on the network** (`coupling::compareMaterialCoordination`):
   independent nodes each choose the state best for their own shunt, without knowing the
   others' choices; the cooperative choice is the joint state best for a network objective
   (exhaustive up to 4096 combinations, otherwise coordinate ascent, labelled as not
   guaranteed). Both are measured on the same network with the same objective.

## Consequences

- One mechanism executes in a network: a linear, passive shunt on a piezoelectric strip. The
  other fpcm mechanisms stay interfaces until they have models.
- Thermal effects, fatigue and degradation are not modelled, and every chain says so. The
  shunt's power goes to its circuit, outside the material.
- The cooperative choice is computed from the network model at one place. It is not executed
  through the stage-3 coordination engine: its laws are phase laws, and no material law
  exists there. A material failure (the shunt sticking open) is one of the engine's faults
  (stage 5).
- The studio, the service and MCP come with stage 6.
