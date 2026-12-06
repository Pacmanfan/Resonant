# Demo U - A Cooperative Physical Network

**Status:** available (REQ-CHAT-20261128-179, REQ-AUTO-20261206-006, RES-DPS-041, ADR-000319). Prompt 38, section 17.
**Sequence:** `demos/sequences/demo-u-cooperative-physical-network.json` (21 steps)
**Profile:** `demos/profiles/demo-u-cooperative-physical-network.json`
**Presenter notes:** `demos/presenter_notes/demo-u-cooperative-physical-network.md`
**Project:** `examples/distributed/can-1.resonant`

The transition from isolated nodes to coordinated behaviour, on CAN-1's own runs: the map of the
network, one node inspected, the field of independent operation, CAN-1's experiments with their table,
the coordinated field, the local information of a node, latency and synchronization, the membranes'
material state, a failing node and its recovery, the energy statement, and the network-level analysis.
It uses the Demo Studio's runner, the studio's own evaluations (`run` with `what: distributed.evaluate`,
`show` with `panel: distributed`, a `section`, a `node` or a `dataset`) and writes CAN-1's study beside
its run manifest. It claims only what CAN-1's runs calculate.

## In the viewport

The independent and coordinated fields are the pressure magnitude on the plane around the nodes, seen
from above the nodes towards the target (the small box two metres beyond them):

- **One colour scale for both.** Its top is the most the four nodes can make at the target together (the
  coherent optimum). Independently (CAN-1's experiment A: the four drivers at their maximum, phase zero,
  the target's pilot silent) the target lies in the dark, at 4.8 % of that power; coordinated, a bright
  beam reaches it. Next to the nodes the field is stronger than the scale, and saturates.
- **The membranes' stiffness** is drawn on a small cube around each material port, coloured by its
  value, with the field under it dimmed; nothing is interpolated between the nodes.

Until REQ-AUTO-20261206-006 the video showed only grey boxes: the plane's samples covered a fortieth of
it at its corner, the membranes' values at points were refused by the colour map, and the plane, at the
nodes' mean height, hid the target, the monitor, N1 and the coordinator under it. With the field drawn,
the "independent" drive also ran the target's own pilot loudspeaker, which lit the target, and each field
scaled to the cells next to the nodes, where a focus two metres away was not seen.

## Limitations

- A numerical simulation of illustrative values; CAN-1 has not been built.
- Latency, synchronization, the material states and the fault are shown from CAN-1's table, not replayed
  epoch by epoch.
