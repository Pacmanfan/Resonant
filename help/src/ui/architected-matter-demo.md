---
id: ui.architected-matter-demo
title: Demonstration K: Architected Matter
category: User Interface Reference
order: 130
status: available
summary: Watch how the internal organization of a material decides its behaviour - an aluminium sandwich panel with a printed lattice core graded through its thickness and a bonded piezoelectric skin, from its regions, layers, interfaces and graded fields to its structural and thermal response, its stress concentrations, what the printer can make, and two alternative architectures. Simulation-based.
keywords: [demonstration, architected matter, lattice, sandwich panel, graded core, functionally graded, interfaces, braze, manufacturability, powder-bed fusion, scale separation, homogenization, Demo Studio]
related: [ui.demo-studio, concepts.architected-matter, ui.visualization-workspace]
---

**Demo Studio > K. Architected Matter** runs the demonstration on the
example `examples/matter/k-architected-panel.resonant` (AP-1). From the
command line, run `resonant --run-demo demo-k-architected-matter`; add
`--demo-video` to record it.

The demonstration is **simulation-based**. Every number is calculated in the
run by the **Matter** panel and its services, from handbook material values
and stated, illustrative process limits and joint strengths. Nothing of AP-1
has been built or measured.

AP-1 is a panel 200 mm by 100 mm and 12.2 mm thick: two 1 mm aluminium skins
vacuum brazed to a 10 mm cubic lattice core printed by powder-bed fusion, with
a 0.2 mm PZT-5A sensing skin bonded on top by an epoxy bond line. The
lattice's solid fraction is 0.12 at each skin and 0.06 at the mid-plane.

The scenes:
1. **The material:** the architecture's regions and the three-dimensional
   body the solver builds.
2. **Regions and layers:** the stack, the layer boundaries on the body, and
   the lattice cell and a block of cells, voxel by voxel, in the
   visualization workspace.
3. **Interfaces:** the brazed joints and the bond line, outlined and coloured
   by their model, and the through-thickness response with them.
4. **Graded fields:** density and Young's modulus through the core.
5. **The physical model:** the layered solid's modes and assumptions, the
   lattice's effective conductivity as a tensor glyph, and the scale
   separation in the **Explore** tab (four cells across the core: marginal).
6. **Structural response:** von Mises stress and displacement under 50 kPa,
   clamped at both ends.
7. **Thermal response:** steady conduction between 100 and 20 degrees
   Celsius; the jump at each braze is the heat flux times its contact
   resistance.
8. **Stress concentrations:** the strain-energy density, and the joints'
   failure index (below one: no initiation).
9. **Manufacturing:** the full manufacturability report in the
   **Manufacture** tab. AP-1 is feasible; a finer lattice with 1 mm cells
   is not, and its too-thin struts are mapped.
10. **Alternatives:** AP-1, a uniform core of the same mass and the finer
    lattice in the **Compare** tab, each line a calculated quantity, with no
    single score.

**Limitations.** The panel analyses treat the core as an effective
open-cell material in sublayers; they do not resolve the struts. The
piezoelectric skin counts with its stiffness and mass only. The joints'
failure index is an initiation criterion. The demonstration has no measured
panel to compare with, so it shows no experimental correlation.
