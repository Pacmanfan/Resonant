# Demo U - A Cooperative Physical Network

**Status:** available (REQ-CHAT-20261128-179, RES-DPS-041, ADR-000319). Prompt 38, section 17.
**Sequence:** `demos/sequences/demo-u-cooperative-physical-network.json` (20 steps)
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

## Limitations

- A numerical simulation of illustrative values; CAN-1 has not been built.
- Latency, synchronization, the material states and the fault are shown from CAN-1's table, not replayed
  epoch by epoch.
