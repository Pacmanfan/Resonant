# ADR-000258: Programmable structures — a physics-free description module, the design kept apart from the configuration, a mechanism for every variable, content-keyed configurations

**Status:** ACCEPTED
**Date:** 2026-11-29
**Type:** architecture
**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-001..008 (the stages REQ-CHAT-20261128-134..142 add to it)
**Request:** REQ-CHAT-20261128-133
**Builds on:** ADR-000205 (layers and domains), ADR-000214 (optimization content keys), ADR-000228 and ADR-000243 (architected matter), ADR-000241 (engineered wave structures), ADR-000244 (adaptive systems: dynamics and control)

## Context

Prompt 35 asks for structures whose geometry, connectivity, material state and
mechanical configuration can be deliberately changed - with a mechanism, a
transition, an energy cost and a calculated consequence for every change. The
audit (`docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md`) found no
joints, kinematics, switchable connections or interference checks anywhere in
the application; an `Adaptive` record of matter architectures with named states
that nothing reads; frame, plate and solid finite elements without releases,
discrete springs or geometric stiffness; no duct network; actuator models with
one output quantity and no efficiency; and project extensions with their own
formats as the place for new resources.

## Decisions

1. **A description module without physics** (`src/core/programmable`):
   components, joints, connections with states, mechanisms, sensors,
   configuration states, saved configurations, transition records, the design
   history and retired ids; design edits and their rules; forward kinematics of
   the joint tree (geometry, not physics); content keys; comparison;
   serialization. It includes no physics domain and no coupling
   (`tools/check_layering.py`); the physics of a configuration is applied by the
   domains in `src/core/coupling`, as for metastructures (ADR-000241).
2. **Design and state are different things.** The design (what the structure
   is made of) carries an integer revision bumped by every validated edit with a
   history record; the state (where the joints are, which connections are
   engaged, which material states, what is stowed) never bumps it. Saved
   configurations are never rewritten by a design edit: one that no longer fits
   is stale, reported with the reason, and cannot be restored.
3. **Every configuration variable is tied to a mechanism.** Joints name the
   mechanism that drives them, switchable connections the one that switches
   them, material states the stimulus that puts the material in them, stowable
   components the one that takes them out of service. Comparisons name the
   mechanism of every difference and list changes that no mechanism causes as
   unexplained. Mechanism kinds: actuator (modelled in stage 3 with the control
   module's actuator models), manual (idealized), material (stated, not
   modelled). Further kinds - external fields (Prompts 40, 41) - are added as
   mechanism kinds without changing configurations.
4. **Connection states are physical engagements.** Disconnected, contact,
   compliant, rigid, controlled, with rules on their parameters (a rigid state
   has no stiffness - the engagement is its meaning; a compliant one must have
   one; a controlled one needs an actuator). A boundary condition is a
   connection to the ground.
5. **Three content-keyed revisions per state** (geometry, material, topology)
   with `optimization::contentKey`, so results can say which kind of change they
   depend on, and geometric, topological and material-state changes stay apart.
6. **No teleporting.** Every change of the current state is recorded with its
   fidelity; a change made by the designer is idealized (placed, not moved).
   Kinematic, quasi-static and dynamic transitions are recorded by the
   transition analyses of stage 3.
7. **Identity is permanent.** Ids never change and are never reused (removal
   retires them); components record the revision that created them.
8. **Persistence** as the project extension `programmable`, each structure a
   versioned document whose schema is brought forward by the project's
   `migrateDocument`; newer schemas and invalid structures are refused.

## Consequences

* The later stages read one description: the frame models, duct networks,
  dispersion, transition mechanics, ledgers, datasets and the workspace are
  built from the same structure and configuration, never from copies.
* Closed kinematic loops are constraints (stage 2), not second parent joints;
  until then a structure is a joint tree.
* The description cannot express a change without a mechanism as anything but
  unexplained, so an analysis cannot present a parameter change as a
  reconfiguration.

## Alternatives considered

* **Configurations as scene-object visibility** (as `fdtd/WaveExperiment`):
  rejected - visibility has no mechanism, no motion and no identity of moving
  parts.
* **Extending the matter `Adaptive` record**: rejected as the home - an
  architecture describes a material's organization, not joints, connections and
  moving components; components reference architectures instead.
* **Configurations as parameter sets of functional structures**: rejected - a
  parameter set has no joint tree, connection states or mechanisms; the content
  key of functional dependencies is reused.
