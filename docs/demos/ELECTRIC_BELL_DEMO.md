# The Electric Bell demonstration

*Follow a sound into electricity.*

Demonstration I of Demo Studio (`demo-i-electric-bell`), its example project
(`examples/conversion/electric-bell.resonant`) and the presentation behind it.
Requirements: `docs/requirements/electric_bell_demonstration.md` (RES-BELLDEMO-001..006).
Decision: ADR-000251. Requests: REQ-CHAT-20261128-070, -071. The physics:
`docs/physics/ELECTRIC_BELL.md`.

Every number on the screen and in the narration is calculated by the application
in the run, from the project's Electric Bell system. The narration's numbers are
checked against the calculation while the demonstration runs: a step whose
narration states a number the run did not give fails.

## Start it

- **In the application:** Tools ▸ **THE ELECTRIC BELL**, or Demo Studio ▸ *I. The
  Electric Bell*.
- **From the command line:** `resonant --run-demo demo-i-electric-bell` runs it
  unattended (add `--demo-output <folder>`; `--demo-video` records it with its
  narration, `DEMO_STANDARD.md`).
- **By hand:** open the example; the bell's system is in the project extension
  `electricBell` (`docs/physics/ELECTRIC_BELL.md`, "Parameters by path").

The calculation takes well under a second. It starts in the background as soon as
the project is opened, so the demonstration never waits for it.

## What it shows

| Scene | Shown | From |
|---|---|---|
| 1. The system | source, baffle, resonator (brass and PZT-5A), electrodes, load; the model fidelity | the system's definition |
| 2. Acoustic excitation | the pressure from the switch-on as a volume with a slice through the source and the resonator: the wavefront, its reflection at the baffle; then the steady field; the incident pressure at the face against time | `coupling::bellPressureSnapshot` (the source and its image in the rigid baffle); the chain's transient input |
| 3. Mechanical response | the deflection (drawn larger, factor on screen), the frequency response with the load, open and shorted, the response from rest (drawn at the crest of each cycle), the three bending modes of the modal model | the chain solved at each frequency and in time; `bellModalModel` |
| 4. Piezoelectric conversion | the bending strain on the beam, the section at the root with the potential and field across the layer, the charge generated along the electrode; the two-way coupling (the resonance moves from short to open circuit) | reconstructed from the chain's state (`coupling::bellBeamProfile`) |
| 5. Electrical output | voltage, current, instantaneous and average power in the resistor; the leads and the resistor drawn as a schematic | the steady state; the response from rest |
| 6. Energy accounting | where the power goes in the steady state (band widths to scale); the ledger filling from rest with its residual | the chain's stage balances; `bellEnergyDiagnostics` |
| 7. Parameter exploration | the reference against 5 % below the drive and ten times the load, with the differences; power and efficiency against the load | each condition solved; the load sweep |
| 8. Conclusion | input and useful energy and power, efficiency with its definition, resonant frequencies, output power, the balance residual, the fidelity; then the limitations | the record above |

The overlay always shows the chain with the scene's stages lit and the model's
statement: reduced-order, a prescribed tone (the bell's shell is not modelled), the
air not solved around the resonator, no Helmholtz resonator in the chain.

## What was calculated (the reference configuration)

Reduced-order, at the drive of 224 Hz into 36 kΩ (the run's report
`electric-bell-report.json` carries every value):

| Quantity | Value |
|---|---|
| incident / blocked pressure at the face | 2.00 Pa (97.0 dB) / 4.00 Pa |
| arrival of the sound at the face | 1.457 ms |
| tip amplitude, largest strain | 19.8 µm, 1.48 × 10⁻⁵ |
| short- / open-circuit resonance; load power peaks at | 224.2 Hz / 229.3 Hz; 226.8 Hz |
| modal model's first three modes | 221.0, 1385, 3877 Hz |
| terminal voltage, load current | 0.457 V, 12.7 µA |
| field across the layer | 2.28 kV/m |
| sound's work on the face; heat; radiated; load | 5.41 µW; 2.51 µW; 5.4 nW; 2.90 µW |
| conversion efficiency (load / work on the face, steady state) | 53.6 % |
| over the response from rest (0.571 s): work, useful, efficiency | 3.00 µJ, 1.56 µJ, 52.0 % |
| balance residual from rest (relative) | 1.1 × 10⁻⁸ |
| 5 % below the drive: load power, efficiency | 0.416 µW, 54.8 % |
| ten times the load: load power, efficiency | 0.495 µW, 18.5 % |
| most power / best efficiency at the drive | about 13.6 kΩ (3.66 µW) / about 36.9 kΩ, on the sweep grid |
| modal model (three modes) at the same drive | 3.88 µW in the load (+34 %) |

These are computed values of an illustrative design, not measurements. The modal
check shows that the fidelity matters here: the lumped model's resonance lies
1.4 % above the modal model's first mode, and the drive was chosen at the lumped
one.

## How it is checked

| What | How |
|---|---|
| The readings are the chain's own solutions | `BellDemonstration.EveryReadingIsTheChainsOwnSolution`: drive, modal check and conditions against direct solutions; open and short peaks at the lumped resonances; the response from rest settles onto the steady state |
| The reconstruction along the beam | `BellDemonstration.TheReconstructedChargeIsTheModelsCoupling`: the charge from the reconstructed strain, by quadrature, equals θ q (closed-form slope difference), lumped and modal, full and partial electrodes; `BellDemonstration.TheProfileFollowsTheModel` |
| The field | `BellDemonstrationField.TheFieldOnTheFaceIsTheBlockedPressure`: on the face, harmonic and from switch-on; nothing before the sound arrives or behind the baffle |
| The narration | every `says` of the sequence agrees with the run (`ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`); a wrong or unknown number fails its step (`ElectricBellDemo.ANarrationThatStatesAnotherNumberFailsItsStep`) |
| The picture | `ElectricBellDemo.ThePresentationDrawsTheCalculatedState`: the field is zero before the sound arrives, the beam is drawn at the stated exaggeration of the calculated deflection |
| The run | `expect`: every balance of the chain and of each condition within tolerance, the diagnostics within theirs, the response from rest settled |

## Presentation (REQ-CHAT-20261128-071)

- **Framing.** Each scene's subject is framed by an eased camera move: the field from
  the side (the cut through the source and the resonator faces the camera), the
  beam from its side in the transducer scenes so that its bending and the strain
  through the layers show, the load from behind the root.
- **Transitions.** A changed scene's panels fade in over half a second; the field fades
  in and out over a segment; the steady state runs at one slow-motion rate (a period
  in three seconds) with its phase continuous from step to step.
- **Callouts.** Each scene shows one large key number with what it is (the blocked
  pressure, the tip amplitude, the voltage, the average power, the efficiency, the
  change of power with the operating point, the two best loads); every number on
  screen carries its unit.
- **Colour scales.** Signed quantities (pressure, deflection, strain, potential) on
  diverging scales centred on zero, with their range and unit beside them.
- **Pacing.** Each narrated segment lasts as long as its synthesized line (measured in
  the owner's voice), about three minutes in all; no capture interrupts the flow.
- **The recording.** `resonant --run-demo demo-i-electric-bell --presenter
  --window-size 1920x1080 --demo-video` (DEMO_STANDARD.md). The window is captured
  on the wall clock, so a busy machine gives fewer distinct frames, not a faster or
  slower video.

## Clocks and display

- **Field clock:** simulated time after the source is switched on; the overlay says
  how much a second of playback shows (about 1 ms).
- **Cycle clock:** the steady harmonic state, two cycles in about nine seconds.
- **Run clock:** time from rest over the whole response; the beam is drawn at the
  crest of each cycle, because the motion itself is too fast to draw without
  aliasing.
- The presentation follows the wall clock, which is the recording's clock.
  `RESONANT_WAVE_PLAYBACK_SCALE` plays the segments faster (tests, rehearsals); no
  result and no simulated time shown changes.
- Colours: the pressure on a diverging scale to ± the blocked pressure (clipped; the
  source's near field is brighter); deflection and strain on the mesh's
  blue-white-red scale to ± their amplitudes.

## Limitations

- The source is prescribed: a tone of a given level. The bell's shell, its modes and
  its own radiation are not modelled.
- No Helmholtz resonator is part of the modelled chain.
- The air is not solved around the resonator: the field shown is the source's with
  its image in a rigid infinite baffle. The face's radiation back is in the chain's
  ledger (5.4 nW), not in the picture.
- Reduced-order: one lumped bending mode with a lumped transducer and circuit; the
  modal model appears for the modes and as a check. A spatially resolved model of
  the resonator is REQ-CHAT-20261128-065.
- Strain, field and charge along the beam are reconstructions from the lumped state.
- Linear piezoelectricity without dielectric loss; equipotential electrodes; the
  leads and the resistor are schematic.
- Handbook constants of an illustrative design (PZT-5A batches differ by 10-20 %);
  nothing was measured, and no measurement is shown.
- The volume display is blended over the frame and is not hidden by objects in
  front of it.
