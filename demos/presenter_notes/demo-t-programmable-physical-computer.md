# T. The Programmable Physical Computer: presenter notes

Every curve is computed during the run by the application's models of a design: nothing was built or measured. Say so. The two-cavity network of the first part is not PAPN-1; PAPN-1 follows at the end, in its own full-wave geometry. Its two full-wave runs take about half a minute each with a CUDA device; without one, the Studio uses the recorded runs of the same configurations and says so.

## Steps

1. **Open the programmable two-cavity network** (`open-project`): Can a material that changes its stiffness on command change what a network of air cavities computes? This demonstration follows one computation through a small acoustic network whose coupling is programmed by a piezoelectric material.
2. **The Physical Computing Studio** (`workspace`)
3. **1. A computational task** (`pause`): First the task, stated without any device: a band-pass filter, its centre, its bandwidth and how close the result must be.
4. **2. A physical acoustic network** (`camera`): An open Helmholtz resonator, driven by a loudspeaker at its mouth, and a closed cavity, joined by a rigid piston in the wall between them. The piston rides on a suspension of two thin piezoelectric strips. Microphones read both cavities.
5. **The network as the model sees it** (`run`): In the model the neck and the piston are masses of air and metal, the cavities and the suspension are springs; the strips' stiffness comes from their material state.
6. **3. Input information: a value on the loudspeaker** (`run`): The information: the value 0.8, carried by the loudspeaker's pressure amplitude on a carrier at the band's centre.
7. **The encoded drive at the mouth** (`show`): This is the waveform the encoding makes of the value at the mouth.
8. **4. Wave excitation** (`run`): The excitation that drives the network: a tone at the band's centre on the loudspeaker.
9. **The excitation signal** (`show`): The drive the network receives.
10. **5. Material-state programming: both strips open-circuited** (`run`): Now the material. Each strip's electrodes are left open, so its charge cannot flow and the layer resists stretching more. Its state, its modulus and the suspension's stiffness follow, stage by stage.
11. **The electrical control and material state of each strip** (`show`): The control of each strip: an open shunt across its electrodes. A passive shunt applies no field; it sets the electrical boundary of the layer.
12. **The constitutive response of each strip** (`show`): Each strip's effective modulus, computed from its state: the open circuit stiffens it.
13. **The programmed suspension** (`show`): The two strips together give the piston's suspension its stiffness.
14. **6. Wave propagation and interaction** (`run`): How the loudspeaker's pressure reaches the closed cavity: through the resonator's neck and the piston, whose mass and programmed suspension resonate together. The transfer shows a sharp band where they do.
15. **The transfer from the mouth to the closed cavity** (`show`): The response of the closed cavity per pascal at the mouth: one narrow band, set by the piston and its suspension.
16. **7. Physical computation: the band-pass filter in the open state** (`run`): The operation itself: the network filters, and the result is compared with the band-pass the task asks for.
17. **The realized filter against the requested band-pass** (`show`): The realized band against the second-order band-pass of the requested centre and bandwidth.
18. **8. Output measurement: tones read from the cavity's pressure** (`show`): Tones below, at and above the band were sent through the network in time; each is read from the closed cavity's pressure record after the network has settled.
19. **9. Decoding and 10. the digital reference: the tones against the digital band-pass** (`show`): Decoding reads each tone's amplitude from the record. The digital reference is the band-pass of the same tones computed numerically: the centre tone passes, the others are rejected, in both.
20. **10. The difference from the digital reference across the band** (`show`): The difference between the realized filter and the digital reference, frequency by frequency.
21. **11. A change in physical configuration: both strips short-circuited** (`run`): Now the strips' electrodes are short-circuited. Nothing moves and nothing is rebuilt: only the electrical connection changes, and with it the material's stiffness.
22. **The new material state of each strip** (`show`): The short circuit lets the charge flow, and each strip's modulus falls by the piezoelectric coupling.
23. **12. A different resulting operation** (`run`): The same network, the same loudspeaker, the same request: the band the closed cavity receives has moved down. The network now selects a different band, and no longer the one the task asks for.
24. **The short-circuited network's band against the requested one** (`show`): The realized band now sits below the requested one: the material state chose the operation.
25. **Its error against the requested band** (`show`): Against the requested band the error is now large: the short-circuited network performs a different filter.
26. **Three material states compared on one operation** (`run`): Both strips open, one open and one shorted, both shorted: three material states of one structure, three bands, one of which the task asks for.
27. **The band each material state selects** (`show`): Each material state's band centre: the strips' shunts step the band down.
28. **Which state realizes the requested operation** (`show`): Against the stated tolerance, only the state that the task was designed for realizes it.
29. **13. Accuracy, uncertainty and energy** (`run`): Finally the analysis: the accuracy of each state against the reference, the spread under manufacturing tolerances of the piston, the energy inside a stated system boundary, and the numerical integrity of each model.
30. **What computed, and what did not** (`pause`): A material state changed what an acoustic network computes. Everything you saw is computed and labelled so; this network is a design, not hardware.
31. **The network again** (`camera`)
32. **Write the material programming of both states into the run folder** (`export`): The results, with the design's content key and every configuration's material state, are written next to the run's manifest.
33. **Write the benchmark into the run folder** (`export`)
34. **14. PAPN-1, the reference application: two programmed pistons in a network of five cavities** (`open-project`): Now PAPN-1, the reference network of this programme: two open resonators driven by loudspeakers, three closed cavities, two necks, and two pistons whose suspensions are strips of the same shunted material.
35. **PAPN-1 from above** (`camera`)
36. **Hide the drawn network so that the field plane through the necks can be seen** (`project-action`)
37. **Hide r1's mouth: it stands above the plane through the necks** (`project-action`)
38. **Hide r2's mouth: it stands above the plane through the necks** (`project-action`)
39. **PAPN-1's own geometry in the full-wave solver, every strip open** (`run`): Its own geometry in the full-wave solver: every cell of air, every wall, and each piston a disk of cells on its suspension. A tone at the open state's band plays at mouth one.
40. **The field through the cavities and pistons, strips open** (`show`): With the strips open, piston one's band holds the tone: the piston rings with it. The field shows the tone filling resonator one and the cavity its neck feeds; the combining cavity is too quiet for this colour scale, and its pressure follows in its own view.
41. **Piston one's motion, strips open** (`show`): Piston one's displacement in the full wave: it builds up through the tone and rings on after it.
42. **The combining cavity: full wave and lumped network, strips open** (`show`): The combining cavity's pressure from the full wave, solid, and from the lumped network driven by the same source, dashed.
43. **The same geometry with every strip short-circuited** (`run`): Now every strip short-circuited, and the same tone again. Only the electrical connection of the strips has changed.
44. **The field through the cavities and pistons, strips shorted** (`show`): Shorted, the strips are softer and the piston's band lies below the tone: the piston follows it far less. Near the source the field looks the same; the difference is in the piston and the combining cavity, shown next.
45. **Piston one's motion, strips shorted** (`show`): Piston one's displacement, on the same scale of time: driven off its band, it moves far less.
46. **The combining cavity: full wave and lumped network, strips shorted** (`show`): And the combining cavity, full wave against the lumped network: the material state selected the band in the network's own geometry too.
47. **Show the drawn network again** (`project-action`)
48. **Show r1's mouth again** (`project-action`)
49. **Show r2's mouth again** (`project-action`)
50. **PAPN-1 again** (`camera`)
51. **A material state chose the band an acoustic network computes, in the lumped network and in PAPN-1's own full-wave geometry; every result is simulated and labelled so.** (`pause`)
