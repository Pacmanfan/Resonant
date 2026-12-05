# The Electric Bell demonstration

*Strike a bell, and follow its sound into electricity.*

Demonstration I of Demo Studio (`demo-i-electric-bell`), its example project
(`examples/conversion/electric-bell.resonant`) and the presentation behind it.
Requirements: `docs/requirements/electric_bell_demonstration.md` (RES-BELLDEMO-001..010).
Decisions: ADR-000251, ADR-000255. Requests: REQ-CHAT-20261128-070, -071, -048. The
physics: `docs/physics/ELECTRIC_BELL.md` (the chain, the struck hand bell, the
Helmholtz resonator).

A hand bell is struck by its clapper. Its sound, calculated from the bell's own
vibrating surface, reaches a Helmholtz resonator in a wall; the resonator's cavity
drives a piezoelectric cantilever, which feeds a resistor. Every number on the
screen and in the narration is calculated by the application in the run; the
narration's numbers are checked against the calculation while the demonstration
runs (a step whose narration states a number the run did not give fails), and the
bell's sound is heard as it was calculated.

## Start it

- **In the application:** Tools ▸ **THE ELECTRIC BELL**, or Demo Studio ▸ *I. The
  Electric Bell*.
- **From the command line:** `resonant --run-demo demo-i-electric-bell` runs it
  unattended (add `--demo-output <folder>`; `--demo-video` records it with its
  narration and the bell's sound, `DEMO_STANDARD.md`).
- **By hand:** open the example; the chain's system is in the project extension
  `electricBell` (`docs/physics/ELECTRIC_BELL.md`, "Parameters by path"); the bell
  is the illustrative reference hand bell (`coupling::HandBell::reference`).

The calculation starts in the background as soon as the project is opened, in two
parts: the bell's modes and the clapper's strike (38 s in a development run on a
loaded machine: the bell's converged mesh, REQ-CHAT-20261130-020), then the ringing -
a full-wave run of the air for each kept partial, again on a coarser grid for the
uncertainty - the resonator, the chain it drives and the readings (155 s in the same
run; the ringing reuses the first part's modes). Both depend on the machine's load. The system and the
strike are narrated while the second part runs; the step that needs it waits for it
with the state on screen. A configuration opened again in the same session shows
the same calculation and says so. Opening another project, stopping the
demonstration or closing the window cancels the calculation: both parts stop within
a fraction of a second, since every long part of it (the eigensolve, the full-wave
time stepping, the synthesis, the chains) asks its job whether to stop
(REQ-CHAT-20261204-009).

## What it shows

| Scene | Shown | From |
|---|---|---|
| 1. The system | the hand bell with its clapper and handle, the wall, the resonator, the cantilever, the load; the fidelity of every stage | the definitions |
| 2. The strike | the clapper reaching the lip at its stated speed (the bell cut away along the plane through its axis and the strike point), the Hertz contact force in time, the bell's deformation after the contact, drawn larger (factor on screen); where the clapper's energy goes | `coupling::strikeHandBell`; the ringing's `displacementAt` |
| 3. The ringing | the partials with their nodal diameters n and circles m, each shape in motion at its struck amplitude (its own factor on screen); the bell's sound at a listener, played; each tone's level in time | the ringing's modes and partials; `writeHandBellSound`; `struckBellToneEnvelope` |
| 4. The sound | the pressure on a slice through the bell's axis and the resonator's mouth, each point silent until the sound arrives; the pressure at the mouth in time; every radiated number with its grid uncertainty | the ringing's `fieldAt` and face pressure (full-wave per partial) |
| 5. The resonator | neck, cavity and the cantilever in its back wall, cut away; the pressure at the mouth and in the cavity; its tuning, Q and its gain with the cantilever acting back | the ringing's `helmholtz` (the resonator and the cantilever solved together, two-way) |
| 6. The cantilever | the beam deflection after the strike (drawn at the crest of each cycle), the cavity's pressure, the coupled pair's response per pascal at the mouth with the bell's partials marked | the coupled chain (`coupling::solveCavityChain`, `cavityChainHarmonic`); the readings on the cantilever as driven |
| 7. The piezoelectric layer | the section at the root with the strain, the potential and field across the layer, the charge along the electrode | reconstructed from the chain's state (`coupling::bellBeamProfile`) |
| 8. The electrical output | voltage and power in the resistor after the strike, the energy delivered | the chain's samples |
| 9. Energy accounting | the ledger of one strike, stage by stage with each stage's share; the chain's ledger filling with its residual | the ringing's ledger; the chain's energies |
| 10. Exploration | the same strike fed to the cantilever without the resonator, to the given cantilever not retuned, and with ten times the load; power and efficiency against the load at the prime | each chain solved in the run; the load sweep |
| 11. Conclusion | the strike, the prime, the sound, the resonator, the cantilever, the useful energy, the conversion, the residuals, the fidelity; then the limitations | the record above |

The overlay always shows the chain with the scene's stages lit and the model's
statement: the bell's shell modes of an illustrative bronze profile with assumed
damping, the sound by a full-wave run per partial with its grid uncertainty, the
lumped resonator, the reduced-order cantilever, and where the result comes from.

## What was calculated (the reference configuration)

An illustrative bronze hand bell, 100 mm across the lip, struck by a 7.1 g steel
clapper at 1 m/s, hanging with its lip 120 mm above the wall and its axis 120 mm
beside the mouth; four seconds of ringing (the run's report `electric-bell-report.json`
carries every value):

| Quantity | Value |
|---|---|
| the strike: contact, largest force, the clapper's rebound | 45.1 µs, 454 N, 0.56 m/s |
| the clapper's energy; into the bell | 3.53 mJ; 2.41 mJ (68 %) |
| the partials in the sound (n, m) | 278 Hz (1, 0), 772 Hz (2, 0), 2105 Hz (3, 0) |
| the prime; the cantilever retuned to it | 772.2 Hz; 16.3 mm (from 30 mm) |
| largest pressure at the mouth / at the listener | 1.05 Pa ± 12 % / 561 mPa ± 14 % |
| sound radiated over the ringing; heat in the bronze | 36.8 µJ ± 23 %; 2.37 mJ |
| the resonator: neck, cavity | 10 mm × 10 mm; 30 mm across, 33.3 mm deep |
| tuned to (empty), Q; gain empty / with the cantilever | 771.1 Hz, Q 38.0; 75 / 4.4 |
| the coupled pair's resonances | 740 Hz and 804 Hz |
| sound's work at the mouth: re-radiated, viscous, on the cantilever | 22.6 nJ: 1.19 nJ, 1.78 nJ, 19.6 nJ |
| largest tip deflection, voltage, load power | 590 nm, 57.5 mV, 91.7 nW |
| energy into the load (of the work on the cantilever); of the clapper's | 9.49 nJ (48.4 %); 0.00027 % |
| the same strike without the resonator / not retuned / ten times the load | 481 pJ / 131 pJ / 1.33 nJ into the load |

These are computed values of an illustrative design, not measurements. They were
recomputed on the bell's converged mesh (REQ-CHAT-20261130-020); on the first, coarse
mesh the prime read 793 Hz.

## How it is checked

| What | How |
|---|---|
| The readings are the ringing's own | `BellDemonstration.TheStruckBellsReadingsAreTheRingingsOwn`: the preview's modes and strike, the bell's frame, the chain as driven, the finely sampled chain (the same work and load energy), the peaks, the field's onset, every comparison balanced, the envelopes at the listener |
| The bell's surface and the clapper | `BellDemonstration.TheBellsSurfaceIsTheBoundaryOfItsMesh` (closed, facing outwards); `BellDemonstration.TheClapperFollowsTheStrikesRecord` |
| The narration | every `says` of the sequence agrees with the run (`ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`); a wrong or unknown number fails its step (`ElectricBellDemo.ANarrationThatStatesAnotherNumberFailsItsStep`) |
| The picture | `ElectricBellDemo.TheStrikeIsDrawnFromTheCalculation`, `ElectricBellDemo.ThePresentationDrawsTheCalculatedState`: the clapper and the bell from the strike's record and the ringing at the stated factor, the field silent before the strike ends and then the ringing's own, the beam at the crest of the chain's cycle |
| The sound | `ElectricBellDemo.TheBellsComputedSoundIsWrittenAndNamedComputed`: the WAV is written, exported with its SHA-256, played by a later step and named computed in the manifest; a computed sound the run did not write fails its step |
| The run | `expect`: the strike's energy balance, every chain's balance, the radiated numbers' uncertainty present, the finely sampled chain the ringing's own |

## Presentation

- **Framing.** Each scene's subject is framed by an eased camera move: the bell cut
  away from the side for the strike, the whole bell for its modes, the slice
  through the bell and the mouth from the side for the sound, the resonator and
  the cantilever through the cut in the wall.
- **Clocks.** The strike clock (time from the clapper's first touch, slow motion,
  the overlay states how much a second of playback shows), the ringing clock (the
  bell in its true motion, slow motion), the run clock (two seconds after the
  strike, the bell and the beam drawn at the crest of each cycle, never aliased),
  the mode clock (a partial's cycles).
- **Callouts and scales.** Each scene shows one large key number with what it is;
  every number carries its unit; signed quantities use diverging colour scales
  centred on zero with their range and unit; the bell's colour scale is clipped
  beyond its stated range.
- **The sound.** After "Listen", the bell's sound at the listener plays (and again
  at the end): live through the audio player, in a recording in the sound track.
- **The recording.** `resonant --run-demo demo-i-electric-bell --demo-video
  --window-size 1920x1080` (DEMO_STANDARD.md). Each narrated segment lasts as long
  as its synthesized line.

## Limitations

- An illustrative bronze hand-bell profile (no particular bell is copied); every
  mode's damping ratio is assumed (3 × 10⁻⁴), not measured.
- The bell's sound is the sum of its six most strongly struck partials, each
  radiated by its own full-wave run (lightly damped, separated modes); the others
  ring silently in this sum. The radiated numbers carry the change between two
  grid resolutions as their uncertainty.
- One-way air coupling: the air does not act back on the bell.
- The Helmholtz resonator is a lumped model, solved together with the cantilever
  (the cantilever's swept volume loads the cavity); its cavity and the cantilever in
  its back wall are drawn from the resonator's definition.
- Reduced-order cantilever: one lumped bending mode with a lumped transducer and
  circuit. Strain, field and charge along the beam are reconstructions from the
  lumped state.
- Linear piezoelectricity without dielectric loss; equipotential electrodes; the
  clapper's rod and pivot, the handle's look, the leads and the resistor are
  schematic.
- Handbook constants of an illustrative design (PZT-5A batches differ by 10-20 %);
  nothing was measured, and no measurement is shown.
- The volume display is blended over the frame and is not hidden by objects in
  front of it.
