---
id: concepts.distributed-systems
title: Distributed Physical Systems
category: Core Concepts
order: 42
status: available
summary: Networks of separated physical nodes that act on each other through physical couplings and talk through information channels - edited on a map, inspected node by node, operated epoch by epoch with faults and changes while they run, analysed, and shown in the visualization engine.
keywords: [distributed, network, node, coupling, channel, message, coordination, phase conjugation, fault, resilience, synchronization, focusing, energy ledger, automation]
related: [concepts.programmable-structures, concepts.adaptive-systems, concepts.accounting, ui.visualization-workspace]
---

A distributed physical system is a set of separated **nodes** - emitters,
sensor stations, resonators, controllers - that act on each other through
**physical couplings** (sound travelling through the air between them, a duct,
a spring) and exchange **messages** through **information channels** (a radio
link, or a signal sent through the wave field itself). The **Distributed
Systems** panel (**Panels > Distributed Systems**) builds such networks,
inspects them, runs them and shows what they do.

Everything here is a **simulation** on stated models: the sound between the
nodes is computed from point sources in a free medium, nothing reflects from
walls, and every control epoch is a steady state. Nothing is measured.

## Two relations, never mixed

A coupling carries power and takes time to travel; a channel carries messages
and has a latency. The panel keeps them apart everywhere:

* on the map, couplings are **solid lines** and channels **dashed arrows**;
* in the inspector and the analysis they are separate sections;
* in the viewport they are separate datasets, in watts and seconds.

## Building a network

On the **Network** tab:

* **Add node** places a node with an acoustic aperture, a message port, a
  pressure sensor and a sound source of a given strength.
* Drag a node on the map, or use **Move selected here**, to move it. Every
  change is one step you can undo.
* **Couple physically** joins two nodes by a model from the catalogue: the
  coupling is computed by physics, never typed in as a gain.
* **Add information channel** lets one node send messages to another.
* Set the medium, a node's clock, and the coordination (who decides, and which
  node's sensor measures the shared objective).
* **Any edit** applies any edit of the catalogue as text, with a template: a
  sensor's noise and drift, an actuator's limits, a controller's law, a
  resonator behind an aperture, objectives and regions.

The filters show only the physical or only the information relation, one kind
of node, or the neighbourhood of the selected node.

## Inspecting a node

Click a node. The **Inspector** shows the node in the network:

* its neighbours and its role;
* what it is made of, its ports and their models;
* its sensors (true, measured and estimated values kept apart), its actuators;
* its controller, its channels with their message counts;
* its couplings with their delay and power;
* its energy balance and how faithfully each part is modelled.

## Running the network

On the **Operation** tab, choose the frequency, the control epoch, the planned
duration and the pilot period:

1. **Initialize**, then **Step** through epochs, or **Start** to run them one
   after another. **Pause**, **Resume**, **Stop**, **Reset** as you need.
2. While it runs or is paused, **introduce a fault** (a dead sensor, a failed
   actuator, a lost link, a degraded coupling, ...), **change the medium**, or
   **reconfigure** a node to another operating state. Each acts from the next
   epoch.

Two clocks are shown apart:

* the **simulated time** - the physical time of the network;
* the **wall-clock time** the computer took to compute it, with the ratio
  between the two.

The plot shows the objective converging towards the best the nodes could do.

**Compare operating strategies** runs variants of the system and of the run and
measures each the same way: efficiency, control energy, communication energy,
messages and detections.

Changes to the network itself act at the next **Initialize**.

## Analysis and visualization

**Analysis** answers network-level questions from one solved state:

* connectivity, physical and informational;
* coupling strength, signal paths and delays;
* node health and synchronization;
* energy transfer, the objective's performance;
* which nodes the objective cannot do without.

**Visualization** computes the datasets of the run or of a steady state:

* the network;
* the pressure, particle velocity, intensity and interference on a plane;
* the material state;
* the control series on one shared time axis;
* the energy of every node and coupling, with the network's energy pathway.

**Show in viewport** puts one in the main view; **Plot series** plots a series.

## Automation

The same operations are available from Python through the automation
interface (**DistributedSystemService**): editing systems, evaluating them,
operating their networks, and exporting a study that can be replayed to
reproduce every number. MCP tools for AI assistants are not offered yet.

Open `examples/distributed/cooperative-focusing.resonant` to start: four
emitters focus a tone on a target station by answering its pilot, under a
supervisor, beside a passive resonator.
