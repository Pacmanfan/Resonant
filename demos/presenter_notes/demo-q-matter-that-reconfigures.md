# Q. Matter That Reconfigures: presenter notes

Every number is computed during the run. Say so, and say that it is a simulation: nothing of PWS-1 has been built or measured.

## Steps

1. **Open PWS-1, the programmable acoustic wave structure** (`open-project`): Most materials and structures answer a wave in one way, fixed when they are made. This demonstration asks what changes when the structure itself can move.
2. **The Programmable Structures panel beside the scene** (`workspace`)
3. **Scene 1 - a static structure: a duct with a junction** (`show`): First, a conventional acoustic structure: a square duct with a junction, every part held still.
4. **Its wave response** (`show`): Sound enters on the left. Most of it leaves through the far end; the closed side branch reflects a share back.
5. **Scene 2 - architected matter: a periodic resonator cell and its stop band** (`show`): Architected matter changes the response through its internal geometry. A duct lined with side resonators every ten centimetres is a periodic medium: around the resonators' frequency it stops waves.
6. **Scene 3 - an adaptive resonator: the example of Demo P** (`open-project`): An adaptive resonator goes further: its dynamic properties are changed while it runs.
7. **The Adaptive Systems panel** (`workspace`)
8. **Its retuning loop** (`run`): A loop measures the excitation and retunes the resonator's stiffness to follow it.
9. **Its resonance follows the excitation** (`show`): Its resonance moves. But its shape, its connections and its wave paths stay what they were.
10. **Scene 4 - a programmable structure: back to PWS-1** (`open-project`): A programmable structure changes the structure itself.
11. **The Programmable Structures panel beside the scene** (`workspace`)
12. **Its components, joints and drives** (`show`): The structure has channels on a frame on rubber mounts, two steel gate plates on sliding joints with linear drives, and three side resonators behind solenoid covers.
13. **Its connection topology** (`show`): Every connection is a physical engagement: bolted, compliant on the mounts, or switched by a mechanism.
14. **Scene 5 - configuration A: the reference study is computed** (`run`): Now the reference study runs: every configuration, and every transition between them, computed from the models.
15. **Configuration A, direct transmission** (`show`): Configuration A: both gates set for a clear path to the far end, the resonators covered.
16. **Its wave response** (`show`): Here is what the plane-wave network computes for it: the share of the incident power reaching each exit, and the share reflected.
17. **Scene 6 - the physical transition from A to B** (`show`): To go from A to B, the solenoid covers open the three resonators. The planner sequences the actuators and the model returns the time and the energy it takes.
18. **Its energy, with the first-law check** (`show`): Every joule of the transition is in the ledger: what the supply gives, what the actuators do, what is lost.
19. **Scene 7 - configuration B, resonant attenuation** (`show`): Configuration B differs from A by the three open resonators: the comparison names each physical difference and the mechanism that makes it.
20. **Its wave response against A's** (`show`): Around the resonators' frequency the transmission to the far end falls. Away from it, B behaves like A.
21. **Scene 8 - the gates move: the transition from B to C** (`show`): To reach C, both gate plates slide: the drives push them along their guides against friction. Here they are half-way, a sample of the simulated motion.
22. **The end of the motion** (`show`): At the end of the stroke the through path is closed and the side path open. The time and energy are the simulation's.
23. **Configuration C, redirected propagation** (`show`): Configuration C: the same parts, rearranged, send the sound another way.
24. **Where the sound goes in each configuration** (`show`): Transmission to the side exit: in C the sound leaves through the side branch.
25. **Scene 9 - the configurations compared** (`show`): Side by side: transmission, reflection, the resonance, the closed gate plate's response, the holding power and the transitions' time and energy.
26. **The structural side** (`show`): A closed gate carries the pressure difference across it; the frame rings on its mounts when the gates move. Both are computed.
27. **Write the reference study into the run folder** (`export`): The complete study, with its manifest of models and settings, is written next to the run's record.
28. **Scene 10 - the engineering conclusion** (`pause`): One structure, three functions: the same channels, gates and resonators send the sound through, absorb it near the resonance or send it aside, because the structure was reconfigured. All of it was computed in this run; nothing was measured.

## The story

- **Problem:** A structure built for one acoustic function cannot do another.
- **Configure:** PWS-1: a waveguide on a frame with two sliding gates, three covered side resonators, drives and solenoids (the example project).
- **Calculate:** The wave response of each configuration, a periodic cell's stop band, the transitions' motion, time and energy, the closed plates' response and the mount transient.
- **Meaning:** The function follows the configuration: through, attenuated or redirected.
- **Inspect:** Transmission and reflection curves, the comparison of physical differences, the transition samples in the scene, the energy ledger and the study table.
- **Value:** One physical structure doing different jobs, with the cost and time of each change counted.
- **Assumptions:** Plane-wave duct network, lumped resonators, rigid-body transitions, stated actuator characteristics; simulated, not measured.

## Limitations

- plane waves below the channels' first cross mode, lumped Helmholtz resonators; a gate's opening is an orifice of equal area
- the covers are switches with a stated switch time and energy: their motion is not simulated
- rigid-body transitions along the planned motion; the frame's mount transient is one-way (it does not act back on the drives)
- illustrative dimensions and actuator characteristics, not those of a built device
- simulated data only: no measurement, not experimentally validated
