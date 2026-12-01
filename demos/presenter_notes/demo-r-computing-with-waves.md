# R. Computing With Waves: presenter notes

Every curve and every field frame is computed during the run, or read from the recorded run of the same configuration when the machine has no CUDA device (the Studio says which). Say so, and say that RAPN-1 is a design: nothing was built or measured.

## Steps

1. **Open RAPN-1, the reference design of physical computing** (`open-project`): Can a few small cavities of air compute? This demonstration follows a calculation through a design of four coupled Helmholtz resonators, the reference network of this application.
2. **The Physical Computing Studio** (`workspace`)
3. **1. The computational problem** (`pause`): The problem first: three operations whose digital answers we know. The physics must produce them, and we must be able to say how well it does.
4. **2. The physical network** (`camera`): Four cavities joined by three narrow necks. Cavities one and four open through their own necks in a flat face, where loudspeakers drive them; microphones read cavities one, two and three.
5. **The face with the two mouths** (`camera`): Seen from the face: the two mouths. A plug can close the neck to cavity three; a sleeve can lengthen the neck to cavity two.
6. **The network as the model sees it: inertances and compliances** (`run`): In the model, every neck is a mass of air and every cavity a spring. The panel lists the network the design gives.
7. **3. The input information: two numbers as two tones** (`run`): The input information: two numbers, a and b, each encoded as the amplitude of a tone, one at mouth one and one at mouth four.
8. **Requested and realized weights** (`show`): The operation asks cavity two for a minus b. These are the weights it asks for, and the weights the network realizes at this frequency.
9. **Hide the drawn network so that the field planes inside it can be seen** (`project-action`)
10. **4. Wave excitation: the network's own geometry in the full-wave solver** (`run`): Now the network's own geometry in the full-wave solver: every cell of air, every rigid wall. A short pulse leaves a source just above mouth one.
11. **The pulse leaves the source** (`show`): Pressure above and below ambient is colour. The pulse spreads from the source and meets the face; the walls stay still.
12. **A section through the mouths** (`camera`)
13. **5. Propagation and interference** (`show`): Propagation and interference: the wave and its reflection from the face overlap above the mouths. Part of it enters mouth one; mouth four hears it later and weaker.
14. **Down onto the necks** (`camera`)
15. **6. Resonant interaction** (`show`): Resonant interaction: through the necks the cavities exchange air. Cavity one rings first, cavities two and three follow, each with its own phase.
16. **The full wave and the lumped network, at the frame shown** (`show`): The same moment in the lumped network: cavity two's pressure from the full wave, solid, and from the lumped network driven by the same source, dashed. The marker is the frame in the viewport.
17. **7. Physical transformation: the network as a band filter** (`run`): Physical transformation: as a filter, the network passes a band from mouth one to cavity two and rejects the rest.
18. **The band cavity 2 selects** (`show`)
19. **A different configuration: the sleeve lengthens neck 1-2** (`run`): A different configuration. The sleeve lengthens neck one-two, and the band moves down: the same input, a different physical response.
20. **The band moves** (`show`)
21. **The sleeve in the full-wave grid** (`run`): In the full-wave model the sleeve is part of the grid. Cavity two now rings more slowly.
22. **Cavity 2 with the sleeve** (`show`)
23. **8. Output measurement: through the cavity microphones** (`run`): Output measurement: the cancellation read through the cavity microphones, with their noise, quantization and bandwidth, in independent repeats.
24. **Each repeat's decoded value** (`show`): Each point is one measurement, decoded. They scatter around their mean by the microphones' noise.
25. **9. Decoding** (`run`): Decoding: the measured amplitude in cavity two becomes the number a minus b.
26. **10. Digital reference comparison: decoded against the digital reference** (`show`): Digital reference comparison: the same a minus b computed digitally, beside the physical result.
27. **11. Accuracy and uncertainty: the error of the physical result** (`show`): The difference is the physical computation's error, with the uncertainty the readout gives it.
28. **The reference study: every operation on every configuration, checked** (`run`): Across the whole task, the reference study runs every operation on every configuration, checks the lumped model against an independent model and the power balance, and answers its questions from these numbers.
29. **12. Physical interpretation** (`pause`): The interpretation: resonances store and exchange energy, and that is what computes here. And to be clear: all of this was simulated. The network is a design; nothing was built and nothing was measured.
30. **Show the drawn network again** (`project-action`)
31. **The network again** (`camera`)
32. **Write the reference study's result into the run folder** (`export`): The complete results, with the design's content key, are written next to the run's manifest.
33. **Write the full-wave run of configuration A into the run folder** (`export`)
34. **A physical network computed a band filter and a cancellation; the full-wave model checks the lumped one; every result is simulated and labelled so.** (`pause`)

## The story

- **problem**: Can a resonant acoustic network perform a band filter and a cancellation that a digital computer would otherwise do?
- **configure**: RAPN-1: four Helmholtz resonators, three necks, three configurations (all open, a plugged neck, a sleeved neck), loudspeaker inputs and microphone outputs, kept in the example project.
- **calculate**: The encoding, the lumped network's response, the full-wave field of the network's geometry, the readout's measurement and the decoding, the digital references.
- **meaning**: Resonances store and exchange energy; a filter is a resonance and a cancellation two paths in antiphase.
- **inspect**: Realized weights, the field on two planes, cavity pressures from both models, the band in two configurations, measured repeats, the error.
- **value**: A physical computation with its error, its uncertainty and an independent check of its model.
- **assumptions**: Lumped acoustics for the computation, linear inviscid full-wave acoustics for the field, modelled microphones; simulated, not measured.

## Limitations

- RAPN-1 is a design with illustrative dimensions: it has not been built, and nothing is measured; the microphones are models
- the full-wave solver is inviscid and its walls are staircased at 2 mm in the demonstration (the stated comparison uses the 1 mm reference run)
- without a CUDA device the full-wave runs are the recorded runs of the same configurations, labelled so
- the lumped network omits the cavities' own inertia and higher modes and the mutual radiation of the mouths
