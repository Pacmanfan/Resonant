---
id: ui.energy-ledger-demo
title: Demonstration M: The Energy Ledger
category: User Interface Reference
order: 132
status: available
summary: Where a microwave beam's energy goes when it heats a food layer - the inputs, the energy stored in the wave's fields and as heat, the energy flowing (arrows and tracers at the energy's own speed), its conversion into heat, the heat lost to the air, the ledger as a flow diagram, input against output over time, and every residual and junction within its tolerance. Simulation-based.
keywords: [demonstration, energy ledger, accounting, Demo Studio, Poynting vector, energy density, energy velocity, microwave heating, Sankey, conservation, junctions]
related: [concepts.accounting, ui.demo-studio]
---

**Demo Studio > M. The Energy Ledger** runs the demonstration on the example
`examples/accounting/e-microwave-absorption.resonant`. From the command line,
run `resonant --run-demo demo-m-energy-ledger`; add `--demo-video` to record it.

The demonstration is **simulation-based**. Every number on the screen is
calculated in the run, and nothing is measured. The captions and the narration
state no numbers: read them from the Accounting panel and the viewport.

The steps:
1. **The system:** a food layer in a plane microwave wave, seen edge-on.
2. **The inputs:** the heating's ledger over five minutes; the incident wave is
   its only input.
3. **Stored energy:** the energy the wave holds in its fields, in space; the
   heat the food stores, over time.
4. **Energy transfer:** the wave's net energy flow as arrows, and tracers moving
   at the speed the energy itself travels, slowed down billions of times.
5. **Conversion:** where, and how strongly, the food turns the wave's energy
   into heat.
6. **Dissipation:** the temperature, and the heat flowing to both faces and
   leaving by convection.
7. **The ledger:** the flow diagram, each band as wide as its amount.
8. **Input against output:** the input against the output plus the stored
   energy, over time.
9. **Residuals:** the conservation checks, and every junction of the steady
   state within its tolerance.

The Accounting panel shows the same things for any study:
- **Junctions** lists each junction with what one side gives and the other
  receives.
- **Show in space** puts the energy of a layered system in a plane wave in the
  viewport.
- **Over time** offers the input against the output plus the stored energy.

The run folder holds the run's manifest and the screenshots.
