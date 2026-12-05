# K. Architected Matter: presenter notes

Every number is computed during the run. Say so, and say that it is a simulation: AP-1 is a design, nothing of it has been built or measured. The material values are handbook values; the process limits and the joints' strengths are illustrative. The witness coupon's runs in scene 9 are synthetic: the model generated them with a stated joint resistance, and the files say so. Present the calibration and the validation as the method, not as evidence about a real joint.

## Steps

1. **Open AP-1, the architected sandwich panel** (`open-project`): This is an aluminium sandwich panel twenty centimetres long and twelve millimetres thick. Its behaviour does not come from aluminium alone: it comes from how the material is organized inside it.
2. **The Matter panel beside the viewport** (`workspace`)
3. **Scene 1 - the material and its architecture** (`show`): The panel is described as an architecture: regions of material, each with its constituents, its process and its role. Two skins carry the bending, a lattice core keeps them apart, and a piezoelectric skin senses strain.
4. **Its three-dimensional body** (`run`): This is the panel as the solver builds it: one body, meshed in quadratic elements, the same body every analysis of this demonstration solves.
5. **The whole panel** (`camera`)
6. **Capture** (`capture`)
7. **Scene 2 - inside the material: layers, lattice and grading** (`show`): Through its thickness the panel is four layers: a one-millimetre lower skin, a ten-millimetre lattice core, a one-millimetre upper skin and a fifth of a millimetre of PZT on top.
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
19. **The graded core** (`run`): The lattice is graded. Its struts thicken towards the skins: the solid fraction falls from twelve per cent at each skin to six per cent at the mid-plane, so the density changes through the core.
20. **The core's density on its own colour range** (`run`): On a colour range that spans the core alone, the grading shows: densest next to each skin, lightest at the mid-plane.
21. **A clean layer stack** (`layers`)
22. **The core's density** (`layers`)
23. **The visualization workspace** (`workspace`)
24. **Close to its edge** (`camera`)
25. **The lightest elements, at the mid-plane of the core, are below its mean density** (`verify`)
26. **Capture** (`capture`)
27. **Its stiffness through the thickness** (`run`): The stiffness follows the density, but faster: for an open-cell lattice, Young's modulus grows with the square of the solid fraction.
28. **A clean layer stack** (`layers`)
29. **The core's stiffness** (`layers`)
30. **Capture** (`capture`)
31. **A clean layer stack** (`layers`)
32. **The visualization workspace** (`workspace`)
33. **Scene 3 - one cell of the lattice** (`layers`): One cell of the core, resolved voxel by voxel: a cube with a strut along each of its edges, aluminium and air.
34. **One cell** (`camera`)
35. **Capture** (`capture`)
36. **What the cell is made of** (`run`): Its parameters: a cube two and a half millimetres on a side, struts four tenths of a millimetre thick, aligned with the panel's axes. One solid phase and air; the strut surface is their only interface.
37. **The nominal strut spans at least the four voxels the voxel model requires** (`verify`): The strut spans just the four voxels the model needs. On average the solid is thinner than that, so the cell's geometry is resolved, but the fields inside a strut are only indicative.
38. **The solid fills about six per cent of the cell, the fraction at the mid-plane** (`verify`): Aluminium fills about six per cent of this cell. The grading changes the strut, not the cell: towards the skins the same cube holds struts half as thick again.
39. **Capture** (`capture`)
40. **A clean layer stack** (`layers`)
41. **Back to the body** (`workspace`)
42. **Scene 4 - how it behaves: its structural response** (`run`): Now a load: fifty kilopascals of pressure on the sensing face, the panel clamped at both ends. The skins carry the bending; the core carries the shear between them.
43. **The whole panel** (`camera`)
44. **Capture** (`capture`)
45. **Its deformation** (`run`): The panel bends, most at its centre. The largest displacement is about a seventh of a millimetre.
46. **Capture** (`capture`)
47. **The static solution in numbers** (`run`): The same solution in the Analyze tab: the largest displacement, the highest stress, the compliance and the joints' failure index.
48. **The largest displacement is a fraction of a millimetre** (`verify`)
49. **Its thermal response** (`run`): Now heat: one face at one hundred degrees Celsius, the other at twenty. The temperature falls almost entirely across the core, and it jumps at each brazed joint.
50. **Close to its edge** (`camera`)
51. **Capture** (`capture`)
52. **The conduction in numbers** (`run`): The conduction in numbers: the heat flux through the panel and the temperature jump at each interface.
53. **Scene 5 - the model: resolved and homogenized** (`run`): The model: linear elasticity in twenty-node elements, the graded core in sublayers, the lattice as an effective open-cell material, the interfaces as declared. Every assumption is listed with the result.
54. **Capture** (`capture`)
55. **The visualization workspace** (`workspace`)
56. **A clean layer stack** (`layers`)
57. **The cell it replaces** (`layers`)
58. **The effective conductivity of the lattice as a tensor glyph** (`layers`): At the scale of the panel the lattice is replaced by an effective material. Its conductivity is a tensor: for this cubic cell it is the same in every direction, and the glyph is a sphere.
59. **The cell** (`camera`)
60. **Capture** (`capture`)
61. **Where the effective material is valid** (`run`): An effective material is valid only when the cells are small against the part. The core holds four cells across its thickness: marginal, half of them at a skin. The finer lattice would put ten across.
62. **The core holds between four and ten cells across its thickness** (`verify`)
63. **Capture** (`capture`)
64. **Resolved blocks of cells against the homogenized material** (`run`): Resolved, one cell conducts heat anywhere between a tenth of a watt and seven watts per metre kelvin, depending only on how its faces are held. Two cells narrow that range.
65. **The homogenized conductivity of the lattice cell** (`verify`)
66. **Two resolved cells still span more than the homogenized value itself** (`verify`): The homogenized value is the limit of many cells. With four cells across this core, the resolved structure and the effective material differ: that is what marginal means.
67. **Capture** (`capture`)
68. **The Matter panel beside the viewport** (`workspace`)
69. **A clean layer stack** (`layers`)
70. **Scene 6 - the interfaces** (`run`): Where the layers meet, each interface has its own model. The skins are brazed to the lattice, with a stated strength and a thermal contact resistance; the sensor sits on a compliant epoxy bond line.
71. **The corner of the panel** (`camera`)
72. **Capture** (`capture`)
73. **What the interfaces do through the thickness** (`run`): Calculated through the thickness with the interfaces as they are: the compliant bond line makes the stack softer than the same layers perfectly bonded, and the result says by how much.
74. **Capture** (`capture`)
75. **Where the stress concentrates** (`run`): The strain energy gathers at the clamped ends, in the skins, and at the joints between the skins and the core.
76. **The clamped end** (`camera`)
77. **Capture** (`capture`)
78. **The highest von Mises stress, in the skins, is far below the yield strength of the alloy** (`verify`)
79. **The most loaded joint stays below the initiation of failure** (`verify`): The most loaded joint is the lower braze, between the lower skin and the core. Its failure index is a little over a quarter: the joint holds this load with a margin, according to the strengths the project states.
80. **Each brazed joint takes a jump of a few kelvin** (`verify`): Each brazed joint takes a jump of nearly six kelvin: the heat flux times the joint's contact resistance.
81. **Scene 7 - can it be made?** (`run`): Can it be made? The printer states its limits: struts of at least four tenths of a millimetre, overhangs no flatter than forty-five degrees unless bridged. The thinnest strut of AP-1, at the mid-plane, is just above that limit.
82. **Capture** (`capture`)
83. **A finer lattice that cannot be made** (`run`): A finer lattice, with one-millimetre cells, would put ten cells across the core, so the core would behave like a continuum. But its struts would be less than a quarter of a millimetre thick, and the printer cannot make them.
84. **Where the fine lattice is too thin** (`run`): The fine cell, voxel by voxel, against the smallest feature the printer can make.
85. **A clean layer stack** (`layers`)
86. **The voxels thinner than the printer makes** (`layers`): Every strut of the fine cell is thinner than the smallest feature the printer makes.
87. **The visualization workspace** (`workspace`)
88. **The fine cell** (`camera`)
89. **Capture** (`capture`)
90. **The Optimization panel** (`workspace`)
91. **Scene 8 - the trade-off: an optimization** (`run`): Two goals compete: a lighter panel and a stiffer one. The optimizer varies both skins and the grading of the core, and every candidate must stay printable.
92. **The candidates** (`show`): There is no single best design: each candidate on the front is lighter or stiffer than every other, never both. Choosing among them is an engineering decision.
93. **Capture** (`capture`)
94. **Three architectures compared** (`run`): Three architectures side by side: AP-1, the same panel with a uniform core of the same mass, and the fine lattice. No single score is formed: each line is a calculated quantity.
95. **The graded panel has the mass of the uniform one** (`verify`)
96. **The uniform core of the same mass bends less than AP-1 (0.14 mm)** (`verify`): With the same mass, the uniform core is the stiffer one: grading the core costs shear stiffness. The graded core conducts less heat. The fine lattice behaves like AP-1 at the scale of the panel, but cannot be made.
97. **The comparison** (`workspace`)
98. **Capture** (`capture`)
99. **The Laboratory panel** (`workspace`)
100. **Scene 9 - the witness coupon** (`show`): A witness coupon, printed and brazed with the panel: the lower skin on a block of the core. Heated through its thickness, it tests one brazed joint.
101. **The calibration run** (`run`): The first run: the temperature drop across the coupon at five heat fluxes. These data are synthetic, made by the model, and labelled so.
102. **The data** (`show`)
103. **The prediction with the recorded joint** (`run`): With the joint resistance the project records, the model predicts too small a drop: the difference is larger than the stated uncertainty.
104. **Calibrating the joint** (`run`): Calibration estimates the one parameter this test determines, the lower joint's contact resistance, with its standard error. The data identify it.
105. **An independent run** (`run`): Validation needs data the calibration did not see: a second run, at other heat fluxes.
106. **Validation** (`run`): With the calibrated joint, the model predicts the independent run within its uncertainty. Calibration and validation are separate records.
107. **The calibrated prediction against the independent run** (`run`): Point by point, the calibrated prediction falls within the uncertainty of the run it never saw.
108. **A calibrated revision of AP-1** (`run`): The calibrated joint becomes a new revision of the architecture, with its uncertainty and its evidence; the original is kept. The upper joint keeps its record.
109. **Capture** (`capture`)
110. **The Matter panel** (`workspace`)
111. **Scene 10 - the engineering conclusion** (`run`): Where the work stands, read from the project with its evidence. One step stays open: no property of the resolved cell was transferred to the panel, whose core is the open-cell material.
112. **Capture** (`capture`)
113. **The engineering conclusion** (`pause`): The same aluminium, organized differently, behaves differently. Every value here was calculated in this run; the coupon data are synthetic.

## The story

- **Problem:** Two panels of the same aluminium and the same mass can behave differently: the organization inside decides.
- **Configure:** AP-1: two brazed skins on a printed cubic lattice core graded through its thickness, with a PZT sensing skin bonded on top (the example project), and two alternatives of it.
- **Calculate:** The three-dimensional layered solid under pressure and between two temperatures, the resolved cell and blocks of cells against the homogenized material, the through-thickness response with the interfaces, the manufacturability report, an optimization of the skins and the grading, the calibration and validation of a brazed joint on a witness coupon, and the comparison of three architectures.
- **Meaning:** The skins carry the bending, the core the shear and the heat; the joints hold with a margin; the grading trades stiffness for insulation; the finer lattice cannot be printed.
- **Inspect:** The 3D material view with its layer boundaries, interfaces and fields; the lattice and its cell in the visualization workspace; the Explore, Manufacture, Compare and Workspace tabs; the Optimization panel's candidates; the Laboratory panel's study, data, calibration and validation.
- **Value:** An architecture is analysed and its alternatives compared before anything is made.
- **Assumptions:** Linear elasticity, steady conduction, an effective lattice core, declared interface models, stated process limits; the coupon data synthetic, not measured.

## Limitations

- the core is an effective open-cell material (Gibson-Ashby) in sublayers of constant properties: the panel analyses do not resolve the struts; the cell is resolved only in its own voxel model, whose results depend on the voxel size: at 24 voxels per edge the nominal strut spans the four voxels required but the solid's mean thickness is below that, so fields inside the struts are indicative
- linear elasticity and steady conduction; the joints' failure index is an initiation criterion, with no damage evolution; the optimization uses lamination theory (no transverse shear)
- the piezoelectric skin counts with its stiffness and mass only: its coupling is not modelled in these analyses
- handbook material values, illustrative process limits and interface strengths: not those of a built panel
- the coupon runs are synthetic, generated by the model with a stated joint resistance and labelled so: the correlation shows the method, it is not experimental evidence; the upper joint is not calibrated
