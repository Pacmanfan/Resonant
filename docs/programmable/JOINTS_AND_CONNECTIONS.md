# Joints, Connections, Constraints and Interference

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-009..014
**Decision:** ADR-000258
**Code:** `src/core/programmable` (`LoopClosure.h`, `Interference.h`, `ConfigurationCheck.h`, `Connectivity.h`), `src/core/coupling/ProgrammableNetworks.h`
**Tests:** `tests/core/test_programmable_geometry.cpp`
**Status:** current (stage 2 of Prompt 35)

## Joints and the joint tree

| Joint | Motion of the child in the joint frame | Coordinate |
|---|---|---|
| fixed | none | - |
| revolute | rotation by q about the axis through the frame origin | q, rad |
| prismatic | translation by q along the axis | q, m |

World pose: `world(child) = world(parent) * anchor * motion(q) * frame`. Each
component has at most one parent joint; a component without one is placed in
the world frame (placed, not attached - a joint or a connection to the ground
attaches it).

| Mechanism in the prompt | Expressed as |
|---|---|
| hinged components, rotating elements, variable-angle members | revolute joints |
| sliding, telescoping, repositionable resonators, adjustable apertures | prismatic joints |
| foldable structures, adjustable linkages, deployable lattices | joint trees closed by constraints |
| reconfigurable boundaries | connections to the ground with switchable states |

## Constraints

| Kind | Equations | Unit | Physical use |
|---|---|---|---|
| coincident | pA - pB = 0 (3) | m | a pin closing a loop |
| distance | \|pA - pB\| - d = 0 (1) | m | a rigid link without a body |
| point-on-line | (I - u u^T)(pA - pB) = 0 (2) | m | a slider in a guide |
| angle | atan2(\|uA x uB\|, uA . uB) - theta = 0 (1); theta = 0: uA x uB = 0 (2) | rad | a set angle, parallel axes |
| contact | nB . (pA - pB) - gap >= 0 | m | a stop: checked, never forced |

`closeLoops` keeps the driven joints at the configuration's coordinates and
solves the passive ones by Levenberg-Marquardt (central-difference Jacobian,
steps clamped to the joint limits). It reports `closed`, the largest residual,
`unknowns`, `equations` (independent equations as stated), `rank` of the
Jacobian at the solution, `mobility = unknowns - rank` and `redundant =
equations - rank`. The planar four-bar has two unknowns, three equations and
rank two: mobility 0 with the crank driven, one redundant (out-of-plane)
equation. A loop that cannot close within the limits is reported with its
residual.

References in the tests: the Freudenstein equation of the four-bar,
`K1 cos t4 - K2 cos t2 + K3 = cos(t2 - t4)`, `K1 = d/a`, `K2 = d/c`,
`K3 = (a^2 - b^2 + c^2 + d^2) / (2 a c)`, both assembly branches; the
slider-crank `x = a cos t + sqrt(b^2 - a^2 sin^2 t)`.

## Interference

Shapes are convex: box, sphere, capsule, cylinder (capsule and cylinder along
the local x axis). `shapeDistance` runs GJK on the support functions, with a
sphere as a point and a capsule as a segment plus their radius; the result is
exact for boxes, spheres and capsules and converges for cylinders. An
intersection is reported with distance 0; no penetration depth is computed.

Checked pairs: every two components with a shape, except a joint's parent and
child and the pairs in the design's contact allowances (shapes designed to
touch or nest). Reported: intersections, pairs closer than the clearance,
components outside the envelope.

## Configuration validity

`checkConfiguration` lists every reason a state is not a physical
configuration: the state rules, unsatisfied constraints, connection integrity
and interference.

| Engagement | Integrity rule |
|---|---|
| rigid, controlled | the attachment points at the rest length (within 1 um by default): a pin in its hole |
| contact | the points touching at the rest length |
| compliant | none; the extension from the rest length is reported |
| disconnected | none |

A configuration that fails is refused by `defineConfiguration`,
`saveConfiguration` and `setCurrentState`.

## Paths

`checkPath` follows waypoints: joint coordinates linear between them,
discrete changes at them. Each sample is a full validity check (closure from
the previous sample, joint limits, interference). The continuous method then
verifies each interval between samples by conservative advancement: with `M`
the bound on the motion of both components of a pair over the interval (the
sum over the moved joints of |dq| times 1 for a prismatic joint, or a bound on
the distance from a revolute joint's axis to the component's points - the
chain's offsets, prismatic strokes and the component's radius), a pair with
distances d0 and d1 at the ends cannot come within the clearance if
`(d0 + d1 - M) / 2` exceeds it; otherwise the interval is bisected, down to a
resolution (1 um), below which a remaining doubt is reported as a violation.

Statements with every result: `certified` (every interval verified); for
closed loops, the passive joints are assumed to move monotonically between
samples; a loop that arrives in another assembly mode than the waypoint is a
violation; the discrete method says a collision between samples can be missed.

## Connectivity

| Item | Edge | Active | Bonded |
|---|---|---|---|
| fixed joint | yes | always | yes |
| revolute, prismatic joint | yes | always | no |
| connection, disconnected | yes | no | no |
| connection, contact / compliant / controlled | yes | yes | no |
| connection, rigid | yes | yes | yes |

Metrics: connected components, components detached from the ground, degree,
independent loops (cycle rank E - V + C), bridges, algebraic connectivity (the
second-smallest eigenvalue of the unweighted Laplacian; 2(1 - cos(pi/n)) for a
path of n nodes), shortest chain, edge-disjoint chains (Menger, unit-capacity
maximum flow). Graph connectivity is neither stiffness nor transmission.

## Switching a connection

| From -> to | Effect |
|---|---|
| any -> rigid; disconnected -> rigid contact, closing | perfectly plastic impact: impulse mu v, loss mu v^2 / 2, momentum kept |
| compliant (extended x) -> disconnected or rigid | k x^2 / 2 released into the bodies' motion |
| disconnected -> compliant (extended x) | k x^2 / 2 supplied by the switching mechanism |
| rigid -> disconnected | nothing instantaneous |
| any -> controlled | the actuator's force from then on |

A spring that stays loaded when a latch locks is modelled as a separate
connection in parallel with the latch.

## Lumped resonator networks

`coupling::lumpedNetwork(structure, state, direction)` maps a configuration to
the oscillator module's network along one direction: masses are coordinates;
rigid connections, fixed and revolute joints and prismatic joints across the
direction join coordinates; prismatic joints along it are free relative
motions; compliant connections are springs and dampers; contact and
controlled connections are refused (non-linear or actuated). Rotations are not
coordinates of this model.

## Limitations

* No penetration depth, no continuous collision for closed loops beyond the
  monotone assumption, no contact dynamics.
* Hinges to arbitrary axes of the lumped network are not represented (one
  direction only).
* Variable coupling strength is a set of discrete states; a stiffness that
  varies continuously with a mechanism's coordinate is not modelled.
