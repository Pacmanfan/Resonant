# S. A Material That Changes Its Mind - presenter notes

Numerical simulation throughout: say so when asked; nothing is measured.

## Steps

1. **Open EPEWL-1: a plate with 14 x 12 piezoelectric patches** - Can a solid change how it guides a wave when an electrical control changes - without changing what it is made of? This demonstration follows one plate from a fixed material to a programmed one, and every number in it is calculated.
2. **The Field-Programmable Materials Studio**
3. **1. A conventional fixed-property material: every patch short-circuited** - First, a conventional material: the aluminium plate with its piezoelectric patches short-circuited. Their stiffness is the material's own constants; nothing is programmed.
4. **The flexural wave through the fixed material** - A plane flexural wave at 20 kilohertz crosses the plate from the left. The energy density behind the patches is nearly uniform: a fixed material passes the wave as it came.
5. **2. The field-responsive regions: a piezoelectric layer whose electrodes are closed by a circuit** - Each patch is a field-responsive region. Its mechanism is stated: a circuit across its electrodes sets how much of the layer's electromechanical coupling stiffens it. That is an effective change; the material's own constants never change.
6. **The mechanism, its relation and its kind of change**
7. **3. Electrode layout: one addressable cell with its electrodes on both faces** - Every cell is electrically addressable through an electrode on each face. Here one cell is driven by a voltage channel, its top electrode at 150 volts and its bottom grounded.
8. **The electrodes by channel**
9. **4. The applied electrical control: the solved potential and field** - The potential and the field are solved, not assumed: a coupled electrical and mechanical problem of the piezoelectric solid gives the field in every element, including its fringe at the electrode edges.
10. **The lens configuration saved as a commanded state** - Now the electrical control of the whole region: each cell's circuit is a capacitance chosen by a lens law, from a short circuit on the centre line to nearly open at the edges. The application saves it as a commanded state of the material.
11. **5. The internal material state and 6. the constitutive properties it gives** - From the commanded state the mechanism computes each cell's properties, and the plate's wave field is solved again with them.
12. **The material state: each cell's shunt capacitance** - Each cell holds its circuit: farads of capacitance, small at the edges, large on the axis. This is the material's internal state - commanded, bound to the material's revision.
13. **The constitutive-property distribution: the shunted modulus** - The state becomes a stiffness map: the edge cells are stiffer, so the wave travels faster there. A gradient of a few per cent - the most this mechanism offers.
14. **7. Elastic-wave propagation through the programmed material** - The flexural wave through the programmed plate: the wavefronts bend towards the slower centre.
15. **8. The changed energy distribution** - Behind the patches the energy now gathers on the axis: the plate focuses the wave it used to pass.
16. **What the programmed material changed: the field minus the baseline's**
17. **9. A second control configuration, 10. the quantitative comparison and 11. the energy: EPEWL-1** - The reference application EPEWL-1 calculates it all: the baseline, the centred lens, a second configuration with its axis moved 30 millimetres, where each focus lies, the energy it gathers and what the control costs.
18. **The foci against the baseline, across the plate** - The energy across each focus against the baseline's on the same plate. The centred lens gathers almost twice the baseline's energy density; moving the axis moved the focus - computed, not drawn.
19. **9. The second configuration as a commanded state** - The second electrical configuration is saved the same way, with the lens axis moved 30 millimetres across the region.
20. **The second configuration's field** - The same plate, the same wave, another electrical configuration: the state map shifts, and so does the focus.
21. **A different energy distribution from a different control**
22. **11. Energy and operating limits of the voltage-driven cell** - The control's energy and its limits: the driven cell's supplied energy equals what its body stores, and its voltage lies at the top of the material's validated range. A capacitive shunt, by contrast, takes no power to hold.
23. **The supplied energy and the envelope's classes**
24. **Calibration, uncertainty and status: nothing here is measured** - And the honest part: the material is uncalibrated and the values are illustrative. This is a numerical simulation; no sample was measured.
25. **The validation status**
26. **Write the reference application's study into the run folder** - The study, with every number it calculated and its limitations, is written next to the run's manifest.
27. **Write the workspace, its states and their validation into the run folder**
28. **A material that changed its mind - by a calculated amount, with stated limits.** - The material's constants never changed; its electrical state did, and the wave followed. That is what the physics supports here, and what it does not is stated beside every result.
