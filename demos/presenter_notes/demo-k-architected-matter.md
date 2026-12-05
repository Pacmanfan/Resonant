# K. Architected Matter: presenter notes

Every number is computed during the run. Say so, and say that it is a simulation: AP-1 is a design, nothing of it has been built or measured. The material values are handbook values; the process limits and the joints' strengths are illustrative.

## Steps

1. **Open AP-1, the architected sandwich panel** (`open-project`): This is an aluminium sandwich panel twenty centimetres long and twelve millimetres thick. Its behaviour does not come from aluminium alone: it comes from how the material is organized inside it.
2. **The Matter panel beside the viewport** (`workspace`)
3. **Scene 1 - the material and its architecture** (`show`): The panel is described as an architecture: regions of material, each with its constituents, its process and its role. Two skins carry the bending, a lattice core keeps them apart, and a piezoelectric skin senses strain.
4. **Its three-dimensional body** (`run`): This is the panel as the solver builds it: one body, meshed in quadratic elements, the same body every analysis of this demonstration solves.
5. **The whole panel** (`camera`)
6. **Capture** (`capture`)
7. **Scene 2 - its regions and layers** (`show`): Through its thickness the panel is four layers: a one-millimetre lower skin, a ten-millimetre lattice core, a one-millimetre upper skin and a fifth of a millimetre of PZT on top.
8. **The layer boundaries on the body** (`run`): The lines where one layer meets the next run around the body. The core is not solid aluminium: inside it is a lattice.
9. **Close to its edge** (`camera`)
10. **Capture** (`capture`)
11. **The lattice inside the core** (`run`): The core is a cubic lattice of aluminium struts in two-and-a-half-millimetre cells, printed by powder-bed fusion. Here is one cell and a block of them, voxel by voxel: strut or void.
12. **A clean layer stack** (`layers`)
13. **The phases of the representative block** (`layers`): Struts and void. The struts shown are the thinnest of the core, those at its mid-plane.
14. **The visualization workspace** (`workspace`)
15. **The block of cells** (`camera`)
16. **Capture** (`capture`)
17. **The Matter panel beside the viewport** (`workspace`)
18. **A clean layer stack** (`layers`)
19. **Scene 3 - its interfaces** (`run`): Where the layers meet, each interface has its own model. The skins are brazed to the lattice, with a stated strength and a thermal contact resistance; the sensor sits on a compliant epoxy bond line.
20. **The corner of the panel** (`camera`)
21. **Capture** (`capture`)
22. **What the interfaces do through the thickness** (`run`): Calculated through the thickness with the interfaces as they are: the compliant bond line makes the stack softer than the same layers perfectly bonded, and the result says by how much.
23. **Capture** (`capture`)
24. **Scene 4 - the graded core** (`run`): The lattice is graded. Its struts thicken towards the skins: the solid fraction falls from twelve per cent at each skin to six per cent at the mid-plane, so the density changes through the core.
25. **The core's density on its own colour range** (`run`): On a colour range that spans the core alone, the grading shows: densest next to each skin, lightest at the mid-plane.
26. **A clean layer stack** (`layers`)
27. **The core's density** (`layers`)
28. **The visualization workspace** (`workspace`)
29. **Close to its edge** (`camera`)
30. **The lightest elements, at the mid-plane of the core, are below its mean density** (`verify`)
31. **Capture** (`capture`)
32. **Its stiffness through the thickness** (`run`): The stiffness follows the density, but faster: for an open-cell lattice, Young's modulus grows with the square of the solid fraction.
33. **A clean layer stack** (`layers`)
34. **The core's stiffness** (`layers`)
35. **Capture** (`capture`)
36. **Scene 5 - the physical model** (`run`): The model: linear elasticity in twenty-node elements, the graded core in sublayers, the lattice as an effective open-cell material, the interfaces as declared. Every assumption is listed with the result.
37. **Capture** (`capture`)
38. **A clean layer stack** (`layers`)
39. **The cell it replaces** (`layers`)
40. **The effective conductivity of the lattice as a tensor glyph** (`layers`): At the scale of the panel the lattice is replaced by an effective material. Its conductivity is a tensor: for this cubic cell it is the same in every direction, and the glyph is a sphere.
41. **The cell** (`camera`)
42. **Capture** (`capture`)
43. **Where the effective material is valid** (`run`): An effective material is valid only when the cells are small against the part. The core holds four cells across its thickness: marginal, half of them at a skin. The finer lattice would put ten across.
44. **The core holds between four and ten cells across its thickness** (`verify`)
45. **Capture** (`capture`)
46. **A clean layer stack** (`layers`)
47. **Back to the body** (`workspace`)
48. **Scene 6 - the structural response** (`run`): Now a load: fifty kilopascals of pressure on the sensing face, the panel clamped at both ends. The skins carry the bending; the core carries the shear between them.
49. **The whole panel** (`camera`)
50. **Capture** (`capture`)
51. **Its deformation** (`run`): The panel bends, most at its centre. The largest displacement is about a seventh of a millimetre.
52. **Capture** (`capture`)
53. **The static solution in numbers** (`run`): The same solution in the Analyze tab: the largest displacement, the highest stress, the compliance and the joints' failure index.
54. **The largest displacement is a fraction of a millimetre** (`verify`)
55. **Scene 7 - the thermal response** (`run`): Now heat: one face at one hundred degrees Celsius, the other at twenty. The temperature falls almost entirely across the core, and it jumps at each brazed joint.
56. **Close to its edge** (`camera`)
57. **Capture** (`capture`)
58. **The conduction in numbers** (`run`): The conduction in numbers: the heat flux through the panel and the temperature jump at each interface.
59. **Each brazed joint takes a jump of a few kelvin** (`verify`): Each brazed joint takes a jump of nearly six kelvin: the heat flux times the joint's contact resistance.
60. **Scene 8 - where the stress concentrates** (`run`): The strain energy gathers at the clamped ends, in the skins, and at the joints between the skins and the core.
61. **The clamped end** (`camera`)
62. **Capture** (`capture`)
63. **The highest von Mises stress, in the skins, is far below the yield strength of the alloy** (`verify`)
64. **The most loaded joint stays below the initiation of failure** (`verify`): The most loaded joint is the lower braze, between the lower skin and the core. Its failure index is a little over a quarter: the joint holds this load with a margin, according to the strengths the project states.
65. **Scene 9 - can it be made?** (`run`): Can it be made? The printer states its limits: struts of at least four tenths of a millimetre, overhangs no flatter than forty-five degrees unless bridged. The thinnest strut of AP-1, at the mid-plane, is just above that limit.
66. **Capture** (`capture`)
67. **A finer lattice that cannot be made** (`run`): A finer lattice, with one-millimetre cells, would put ten cells across the core, so the core would behave like a continuum. But its struts would be less than a quarter of a millimetre thick, and the printer cannot make them.
68. **Where the fine lattice is too thin** (`run`): The fine cell, voxel by voxel, against the smallest feature the printer can make.
69. **A clean layer stack** (`layers`)
70. **The voxels thinner than the printer makes** (`layers`): Every strut of the fine cell is thinner than the smallest feature the printer makes.
71. **The visualization workspace** (`workspace`)
72. **The fine cell** (`camera`)
73. **Capture** (`capture`)
74. **Scene 10 - the alternatives compared** (`run`): Three architectures side by side: AP-1, the same panel with a uniform core of the same mass, and the fine lattice. No single score is formed: each line is a calculated quantity.
75. **The graded panel has the mass of the uniform one** (`verify`)
76. **The uniform core of the same mass bends less than AP-1 (0.14 mm)** (`verify`): With the same mass, the uniform core is the stiffer one: grading the core costs shear stiffness. The graded core conducts less heat. The fine lattice behaves like AP-1 at the scale of the panel, but cannot be made.
77. **The comparison** (`workspace`)
78. **Capture** (`capture`)
79. **The engineering conclusion** (`pause`): The same aluminium, organized differently, behaves differently. Every number shown was calculated here; none was measured.

## The story

- **Problem:** Two panels of the same aluminium and the same mass can behave differently: the organization inside decides.
- **Configure:** AP-1: two brazed skins on a printed cubic lattice core graded through its thickness, with a PZT sensing skin bonded on top (the example project), and two alternatives of it.
- **Calculate:** The three-dimensional layered solid under pressure and between two temperatures, the through-thickness response with the interfaces, the manufacturability of the lattice and of the layers, and the comparison of the three architectures.
- **Meaning:** The skins carry the bending, the core the shear and the heat; the joints hold with a margin; the grading trades stiffness for insulation; the finer lattice cannot be printed.
- **Inspect:** The 3D material view with its layer boundaries, interfaces and fields, the lattice in the visualization workspace, the Manufacture and Compare tabs.
- **Value:** An architecture is analysed and its alternatives compared before anything is made.
- **Assumptions:** Linear elasticity, steady conduction, an effective lattice core, declared interface models, stated process limits; simulated, not measured.

## Limitations

- the core is an effective open-cell material (Gibson-Ashby) in sublayers of constant properties: the panel analyses do not resolve the struts; the cell is resolved only in its own voxel model
- linear elasticity and steady conduction; the joints' failure index is an initiation criterion, with no damage evolution
- the piezoelectric skin counts with its stiffness and mass only: its coupling is not modelled in these analyses
- handbook material values, illustrative process limits and interface strengths: not those of a built panel
- simulated data only: no measurement, not experimentally validated
