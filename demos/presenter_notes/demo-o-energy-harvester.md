# Demonstration O - The Resonant Energy Harvester: presenter notes

*From incident sound to useful electrical power, every part accounted for.*

Everything on screen is calculated by the application in this run from the
example's definition. It is a **simulation**: nothing is measured, and the
device is reported as unvalidated against experiment. The captions say where
each result comes from. The narration states no numbers; read them from the
workspace.

| Scene | Show | Say |
|---|---|---|
| 1. The energy source | Section 2: the incident level, the intensity, the wavelength, the available power | The power a small opening can draw follows from the wave, not from the device. |
| 2. The conventional resonator | The frequency response; the scene (pressure, velocity, intensity, the cutaway) | The neck's air and the cantilever are coupled: two peaks, neither at their own frequency. |
| 3. Engineered propagation | The quarter-wave channel's scene; the comparison with its gain factors | The channel concentrates the pressure; the comparison names the stage of each gain. |
| 4. Architected matter | Section 3 with the graded substrate; the material-science style; the comparison | The stiffness through the thickness moves the resonance. |
| 5. Mechanical resonance | The coupled natural frequencies; the cinematic style with the stated magnification | The deflection is magnified on screen, and the factor says by how much. |
| 6. Electromechanical conversion | The instant at a quarter period | Strain, charge, voltage and current at one instant, from one solution. |
| 7. The electrical load | The load sweep with its optimum | The resistor decides how much of the converted energy is delivered. |
| 8. Follow the energy | The chain's balances; the conservation diagnostics | Every stage and every join within its tolerance; the residual is stated. |
| 9. Optimization | The template problem, the run, the promoted best candidate, the comparison with the kept baseline | The optimizer stays inside the model's validity. |
| 10. Conclusion | The study's report in the run folder; the validation section | Calculated, not measured: unvalidated against experiment. |

Run it unattended: `resonant --run-demo demo-o-energy-harvester` (add
`--demo-output <folder>`, and `--demo-video` to record it).
