# Demonstration M - The Energy Ledger: presenter notes

*Where a microwave beam's energy goes when it heats food, and how every joule is accounted for.*

Everything on screen is calculated by the application in this run from the
example's definition. It is a **simulation**: nothing is measured. The
narration states no numbers; read them from the Accounting panel. Each
qualitative claim the narration makes is checked by its step.

| Step | Show | Say |
|---|---|---|
| 1. The system | The food layer edge-on; the Accounting panel | A plane wave from below; the food converts part of it to heat and is cooled on both faces. |
| 2. The inputs | The heating's flow diagram | One input: the incident wave. Everything else is where it goes. |
| 3. Stored energy | The energy density on the plane; the stored heat over time | The wave stores energy in its fields; the food stores heat. In front of the food the total is uniform: the electric and magnetic energies swap. |
| 4. Energy transfer | Arrows of the Poynting vector; the tracers playing | The arrows are the flow; the dots move at the energy's own speed, slowed down by billions: slower in the food, light speed behind it. |
| 5. Conversion | The converted power per volume | Dielectric loss: the field working against the food's polar molecules. |
| 6. Dissipation | The temperature and the heat flux arrows | Heat flows from the warm middle to both faces and leaves by convection. |
| 7. The ledger | The flow diagram | Reflected, transmitted, convected, stored: band widths are the calculated amounts. |
| 8. Input against output | The input against the output plus the storage | The two curves lie on top of each other. |
| 9. Residuals | The checks; the junctions | Within the solvers' stated numerical errors; each junction on its own. |

Things to point out:
- About 70 % of the beam is reflected, about 6 % passes through, and about
  24 % becomes heat, at the steady state.
- The energy velocity in front of the food is c (1 - R) / (1 + R): the energy
  is there, but most of it goes back.
- The residual is not a loss. It is numerical, and it lies within what the
  solvers state.

Run it unattended: `resonant --run-demo demo-m-energy-ledger` (add
`--demo-output <folder>`, and `--demo-video` to record it).
