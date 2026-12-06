# Demo T: The Programmable Physical Computer

**Status:** current (REQ-CHAT-20261128-172, REQ-AUTO-20261206-007, RES-PHC-080, ADR-000307; PAPN-1's full-wave scenes:
REQ-CHAT-20261130-008, ADR-000332). Sequence
`demos/sequences/demo-t-programmable-physical-computer.json`, profile
`demos/profiles/demo-t-programmable-physical-computer.json`, presenter notes
`demos/presenter_notes/demo-t-programmable-physical-computer.md`, project
`examples/computing/programmable-cavities.resonant`, then `examples/computing/papn-1.resonant` with its recorded
full-wave runs `examples/computing/data/papn-1-full-wave-open.json` and `-short.json`.

A material state programs what an acoustic network computes. The network is a design with
illustrative dimensions: an open Helmholtz resonator driven by a loudspeaker at its mouth and a closed
cavity, joined by a rigid piston in the wall between them whose suspension is two thin strips of a
shunted PZT-5A layer (the project's field-programmable materials). Whether each strip's electrodes are
open or short-circuited sets the layer's effective modulus, the suspension's stiffness and so the
narrow band the piston passes into the closed cavity. Every number and curve is computed during the
run; the texts carry none. Nothing is built or measured.

PAPN-1, the reference application of programmable computing (REQ-CHAT-20261128-171, `PAPN_1.md`), is a
separate and larger design run by its own study. Its suspensions reuse the two-cavity network's
material. The demonstration ends with PAPN-1's own geometry in the full-wave solver, in both material
states (stage 14). Its operations, configurations and tolerances belong to the study.

## The stages

| Stage | Steps | Shown |
|---|---|---|
| 1. A computational task | `task` | a band-pass filter with a stated centre, bandwidth and precision |
| 2. A physical acoustic network | `network`, `topology` | the two cavities, the piston and the strips in the 3D view; the network as the model sees it |
| 3. Input information | `input`, `input-wave` | the value 0.8 as the loudspeaker's amplitude on a carrier at the band's centre |
| 4. Wave excitation | `excite`, `excite-wave` | the tone that drives the mouth |
| 5. Material-state programming | `program`, `material-state`, `constitutive`, `elements` | each strip's open shunt, its effective modulus and the suspension's stiffness, stage by stage |
| 6. Wave propagation and interaction | `propagate`, `propagate-view` | the transfer from the mouth to the closed cavity: one band where the piston and its suspension resonate |
| 7. Physical computation | `compute`, `compute-view` | the band-pass filter realized against the requested one |
| 8. Output measurement | `measure` | tones below, at and above the band sent through the network in time and read from the cavity's pressure record |
| 9. Decoding | `decode` | each tone's amplitude read from the record |
| 10. Digital reference comparison | `decode`, `error` | the digital band-pass of the same tones; the difference across the band |
| 11. A change in physical configuration | `reprogram`, `reprogram-state` | both strips short-circuited: their modulus falls |
| 12. A different resulting operation | `recompute`, `recompute-view`, `recompute-error`, `compare`, `compare-view`, `compare-precision` | the band moves down: the network now selects another band; three material states compared, and which realizes the requested filter |
| 13. Accuracy, uncertainty and energy | `analysis` | the benchmark of the three states: accuracy against the reference, Monte Carlo over the piston's tolerances, energy inside a stated boundary, each model's numerical integrity |
| 14. PAPN-1 in the full-wave solver | `papn`, `papn-network`, `papn-hide`, `papn-hide-mouth-1`, `papn-hide-mouth-2`, `papn-open-field`, `papn-open-play`, `papn-open-piston`, `papn-open-cavity`, `papn-short-field`, `papn-short-play`, `papn-short-piston`, `papn-short-cavity`, `papn-show`, `papn-show-mouth-1`, `papn-show-mouth-2`, `papn-overview` | PAPN-1's cavities, necks and pistons where the full-wave model lays them out, then hidden (with the two mouths above the plane, and the grid) so that the field through the necks is seen. A 296 Hz tone at mouth 1, every strip open, then every strip shorted, each run played from its first frame. The field shows the tone in resonator 1 and the cavity its neck feeds; piston 1's displacement and the combining cavity c2 from the full wave and the lumped network show the difference: open, c2 reaches 3.6 times the shorted pressure (`PAPN_1_FULL_WAVE.md`), too quiet for the field's colour scale in either state. The device is shown again for the conclusion |

The run writes the comparison of the three states and the benchmark into the run folder, next to its
artifact manifest, before PAPN-1's scenes. PAPN-1's two full-wave runs take about 25 s each on a CUDA
device. Without one, the Studio reads the recorded runs of the same configurations and says so.

## What is computed, and how

| Item | Computed by | Label |
|---|---|---|
| encoding, excitation | `computing::encode`, `excitationSignals` | synthetic (a drive) |
| material state, constitutive response, stiffness | `programConfiguration` (`coupling/FpcmMechanisms` at material points, axial strips) | reduced-order |
| transfer, filter, signal test | the Helmholtz network backend through `resolveMaterialConfiguration` and `programmedTransfer` | reduced-order (lumped) |
| digital reference | `computing::References` (second-order band-pass) | reference (digital) |
| benchmark, integrity | `runBenchmark` with the materials, `checkNumericalIntegrity` | as their records state |

## Limitations

- Lumped acoustics: the cavities, neck and piston are small against the wavelength; the piston is rigid,
  its suspension quasi-static strips (their first longitudinal resonance is reported, far above the band).
- The two-cavity network's propagation is the lumped network's transfer: its wave field is not shown.
  PAPN-1's is (stage 14): inviscid, with walls staircased at 2 mm and each piston a rigid disk of cells on
  a lumped suspension whose stiffness is set before the run (ADR-000332).
- The strips are shunt-controlled: a passive shunt applies no field, so no control field is solved.
- The microphones are the readout's sensor models; the measurement step reads the integrated record of
  the model, not a sensor.
