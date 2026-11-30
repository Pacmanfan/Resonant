# The Programmable-Structure Configuration Model

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-002..008
**Decision:** ADR-000258
**Code:** `src/core/programmable` (`ProgrammableStructure.h`, `StructureDesign.h`, `Configurations.h`, `Serialization.h`)
**Tests:** `tests/core/test_programmable_structure.cpp`
**Status:** current (stage 1 of Prompt 35)

This document describes the data model of programmable structures: what a
structure is made of, what a configuration is, how configurations are
versioned, saved, restored and compared, and how they are stored. It holds no
physics; the mechanical, acoustic and control analyses of later stages read
it.

## Design definition

| Item | Holds | Physical meaning |
|---|---|---|
| Component | id, name, kind, frame, shape, mass properties, material assignment, material states, parameters with units (a parameter may follow a joint: value + gain q), stow mechanism, scene object, creating revision | a physical part that keeps its identity wherever it moves |
| Joint | id, kind (fixed, revolute, prismatic), parent (component or `ground`), child, anchor frame, axis, limits, mechanism | the relative motion a child can make: rotation by q rad about the axis, translation by q m along it |
| Connection | id, two ends (components or `ground`), attachment points, states, mechanism | how two parts are joined in each of its states |
| Connection state | name, engagement, stiffness, rotational stiffness, damping, meaning | disconnected; contact (unilateral, stiffness 0 = rigid contact); compliant (spring-damper); rigid; controlled (an actuator's force) |
| Mechanism | id, kind (actuator, manual, material), actuator model, parameters, description | what causes a change: a modelled actuator, an operator's hand (idealized), a stimulus that changes a material state |
| Sensor | id, quantity, target, unit, noise | what can be observed of the structure |

A component's frame is in its parent joint's frame when a joint moves it, in
the world frame otherwise. Shapes are centred on the frame origin; capsules
and cylinders lie along the local x axis. Frames are rigid (scale 1).

Materials are referenced, never copied: `source` is `library` (a material of
the project's library), `architecture` (a matter architecture) or
`metastructure` (a unit cell), with the referenced revision.

## Configurations

A **configuration state** sets:

* the coordinate q of every movable joint (rad for revolute, m for prismatic),
  within its limits;
* the state of every connection that has more than one;
* the material state of every component that has material states;
* the set of stowed components (only those with a stow mechanism).

A **configuration** is a saved state with an id, a name, its intent (the
engineering objective, never a result) and the design revision it was saved
for. The **current state** is the state the structure is in now; it may or
may not equal a saved configuration (`currentConfiguration` names the one it
equals, if any).

World poses follow the joint tree from the ground:

    world(child) = world(parent) * anchor * motion(q) * frame

Closed kinematic loops are not part of the tree; they are constraints
(`JOINTS_AND_CONNECTIONS.md`). The persistent document is at schema version 2
(constraints, contact allowances, the envelope, connection rest lengths),
migrated from version 1.

## Revisions

| Key | Covers | Changes when |
|---|---|---|
| structure revision | an integer | any design edit (with a history record) |
| design key | components, joints, connections, mechanisms, sensors | the design changes |
| geometry revision of a state | shapes, frames, joints, joint coordinates, stowed components | something moves or is stowed |
| material revision of a state | material assignments, material states | a material state changes |
| topology revision of a state | connections and their states | a connection is switched |

Keys are FNV-1a 64 content keys (`optimization::contentKey`, 16 hex digits)
of canonical documents: equal keys mean the same physical arrangement. Names
are not part of any key.

A design edit never rewrites a saved configuration. A configuration that no
longer fits the design (a joint added or removed, a state renamed) is
**stale**: `staleConfigurations` reports it with the reason and it cannot be
restored. When an edit adds a movable joint, a switchable connection or
material states, the current state takes the new item's default (the end of
the joint's range nearest zero, the first state), and the history says so.

## Comparison

`compareStates` and `compareConfigurations` list the physical differences:

| Category | Item | Magnitude |
|---|---|---|
| `joint` | a joint whose coordinate changed | the change (rad or m) |
| `displacement` | a component whose frame origin moved | the distance (m) |
| `rotation` | a component that turned | the angle (rad) |
| `connection` | a connection between components that switched | the engagement before and after |
| `boundary` | a connection to the ground that switched | the engagement before and after |
| `material` | a component whose material state changed | - |
| `service` | a component stowed or put back in service | - |

Each difference names its mechanisms: the joint's, the connection's, the
material state's or the stow mechanism; for a displacement, the mechanisms of
the moved joints on the chain to the ground. A joint, connection, material or
service change that no mechanism causes is listed in `unexplained`.

## State changes

Every change of the current state is recorded: from and to (configuration
ids, empty when the state is not saved), cause, design revision, the geometry
and topology revisions before and after, and the fidelity:

* `idealized` - the structure is placed in the state; the path is not
  modelled (every change made by the designer);
* `kinematic`, `dynamic` - recorded by a performed transition with its path
  (`RECONFIGURATION_MECHANICS.md`); `quasi-static` is reserved and not produced.

## Persistence

```json
{
  "format": "resonant.programmable-structure",
  "schemaVersion": 4,
  "id": "gate-demo", "name": "...", "revision": 13,
  "components": [{"id": "gate", "kind": "rigid-body", "frame": {...}, "shape": {...},
                  "mass": {...}, "material": {...}, "materialStates": [], "parameters": {},
                  "stowMechanism": "", "createdIn": 7}],
  "joints": [{"id": "gate-slide", "kind": "prismatic", "parent": "channel", "child": "gate",
              "anchor": {...}, "axis": [0, 1, 0], "lower": 0, "upper": 0.1,
              "mechanism": "gate-actuator"}],
  "connections": [...], "mechanisms": [...], "sensors": [...],
  "configurations": [{"id": "open", "intent": "...", "state": {...}, "structureRevision": 14}],
  "current": {"joints": {...}, "connections": {...}, "materialStates": {...}, "stowed": []},
  "currentConfiguration": "open",
  "transitions": [...], "history": [...], "retiredIds": [...]
}
```

The schema version is brought forward by the project's migration mechanism
(`migrateDocument`: version 1 -> 2 adds the constraints, allowances, envelope and
rest lengths; 2 -> 3 the joints' friction and damping; 3 -> 4 parameters driven
by a joint coordinate). A newer
schema is refused; a document that breaks the design rules is refused with the
reasons. A project stores its structures in the extension `programmable`
(format `resonant.programmable-structures`, version 1).

## Limitations (stage 1)

* Kinematics of joint trees; closed loops, contact and interference checks
  are in `JOINTS_AND_CONNECTIONS.md` (stage 2). Saved configurations and the
  current state must be physical configurations (`checkConfiguration`).
* Actuators, transition paths, timing and energy are in
  `RECONFIGURATION_MECHANICS.md` (stage 3); the document is at schema version 3
  (joint friction and damping).
* No analysis reads a configuration yet: structural, wave, control and energy
  results come with stages 4 to 7. There is no workspace, service or API yet
  (stage 8).
