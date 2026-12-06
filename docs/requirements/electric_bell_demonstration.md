# The Electric Bell demonstration (RES-BELLDEMO)

**Owner of:** Demo Studio's flagship multiphysics energy-conversion demonstration
"The Electric Bell" (`demo-i-electric-bell`): its calculation of everything it
shows, its presentation in the viewport, the check of the numbers its narration
states, and its example project.

**Requests:** REQ-CHAT-20261128-070 (Prompt 30, Part VIII: the demonstration,
RES-BELLDEMO-001..006), REQ-CHAT-20261128-071 (Part VIII.3: presentation quality,
RES-BELLDEMO-007), REQ-CHAT-20261128-048 (Demonstration I with the struck hand
bell, RES-BELLDEMO-008..010), REQ-CHAT-20261204-009 (a cancelled calculation stops
within a fraction of a second, RES-BELLDEMO-010). **Decisions:** ADR-000251, ADR-000255.

**Builds on:** `electric_bell.md` (the bell's definition, chain, ledger and
fidelity labels, RES-BELL; the struck hand bell of REQ-CHAT-20261129-006), `automation.md` (Demo Studio and the demonstration
standard, RES-DEMO), `living_wave_engine.md` (the volume layer and camera paths,
RES-LWE). It adds no physics: every number is a reading of the bell's models.

The rule behind every requirement here: **what the demonstration shows and says
is what the application calculated in the run**, and where the picture is not the
model (an exaggerated deflection, a schematic resistor), the screen says so.

### RES-BELLDEMO-001 — The demonstration and its scenes

Demo Studio offers "I. The Electric Bell" (category: multiphysics energy
conversion; objective: the conversion of acoustic energy into mechanical and then
electrical energy by a piezoelectric transducer). It opens
`examples/conversion/electric-bell.resonant`, whose project extension
`electricBell` holds the reference system, and presents, in this order:
1. the complete system (source, baffle, resonator, transducer, load) with its
   model fidelity;
2. the acoustic excitation: the source switched on, its pressure field as a volume
   with a slice, the wavefront and its reflection at the baffle, the pressure on
   the face;
3. the mechanical response: the deflection, the frequency response, the response
   from rest, the bending modes, the natural and the excitation frequency;
4. the piezoelectric conversion: the strain, the potential and field across the
   layer, the charge generated along the electrode, the two-way coupling;
5. the electrical output: voltage, current, instantaneous and average power;
6. the energy accounting: the steady state's flows and the ledger filling in time,
   with stored energy, useful output and the dissipative and outgoing pathways;
7. the parameter exploration: two operating conditions against the reference with
   their numerical differences, and the load sweep;
8. the engineering conclusion: input energy, useful electrical energy, conversion
   efficiency with its definition, resonant frequency, output power, the
   energy-balance residual, the model fidelity and the important limitations.
*Verification:* `ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`,
`DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`,
`Demo.EveryBundledDemonstrationLoadsAndTellsItsStory`.

### RES-BELLDEMO-002 — One calculation of everything shown

Everything the demonstration shows comes from one calculation of the project's
system (`coupling::computeBellDemonstration`): the chain at the drive at the
system's fidelity and at the modal fidelity; the frequency response with the
system's load, open and short circuited; the load sweep at the drive with the
loads of the most power and of the best efficiency (they need not coincide);
the response from rest with every energy term; the operating conditions that
differ from the reference by their drive or load; the bending modes; and the
ledger's energy diagnostics of the steady state and of the response from rest.
The demonstration's readings equal the chain's own solutions (no second solver).
It runs as a background job started by the first narrated step, so no step waits
on a progress display; a calculation that fails fails the step that needs it.
*Verification:* `BellDemonstration.EveryReadingIsTheChainsOwnSolution`,
`BellDemonstration.RefusesWhatItCannotShow`.

### RES-BELLDEMO-003 — An honest picture

- The pressure field is the prescribed source's with its image in the rigid
  baffle (`coupling::bellPressureSnapshot`, RES-BELL-019), from the switch-on
  (wavefront) or in the steady state; the screen says that the air is not solved
  around the resonator.
- The deflection is drawn larger than calculated by one stated factor; every
  number is the calculated one.
- Strain, field and charge along the beam are reconstructed from the chain's state
  with the bending-layer constants of the model, and the reconstructed charge over
  the electrode equals the model's θ q.
- The leads and the resistor are drawn as a schematic and labelled so.
- The model fidelity and its limits are on screen in every scene: a prescribed tone
  (the bell's shell is not modelled), no Helmholtz resonator in the chain, the air
  not solved around the resonator.
- Every clock is stated: the simulated time after the switch-on and how much a
  second of playback shows; the phase of the steady state; the time from rest, the
  beam then drawn at the crest of each cycle (stroboscopically), never aliased.
*Verification:* `BellDemonstration.TheReconstructedChargeIsTheModelsCoupling`,
`BellDemonstration.TheProfileFollowsTheModel`, `BellDemonstrationField.TheFieldOnTheFaceIsTheBlockedPressure`,
`ElectricBellDemo.ThePresentationDrawsTheCalculatedState`.

### RES-BELLDEMO-004 — Narrated numbers are checked

A `bell` step may list the numbers its narration states (`says`: a quantity of the
record, the stated value, its unit and significant digits). The step fails when
the run calculated something that does not round to the stated value, naming both.
*Verification:* `ElectricBellDemo.ANarrationThatStatesAnotherNumberFailsItsStep`.

### RES-BELLDEMO-005 — Demo Studio, the menu and the record

- The action `bell` (operations prepare, await, show, play, export, expect, close)
  drives the presentation; Back shows a `show` step again.
- **Tools > THE ELECTRIC BELL** starts the demonstration.
- `export` writes the demonstration's report (the configuration, every result
  shown, the display's scales) into the run folder with its SHA-256.
- `expect` checks the calculation: every stage balance and join of the chain and of
  each operating condition within tolerance, the ledger's diagnostics within
  their tolerance, and the response from rest settled onto the steady state.
- It is walked live and recorded as every demonstration (RES-DEMO-013..016) and is
  a stop of the standard tour.
*Verification:* `ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`,
`DemoTours.TheBundledTourWalksEveryBundledDemonstration`.

### RES-BELLDEMO-006 — The pace

The demonstration lasts about three minutes at the pace of the Living Wave
Engine's faster cut: each narrated step holds for its narration, the presentation
follows the wall clock (the recording's clock), and nothing waits on a
calculation (REQ-CHAT-20261128-071 extends this requirement for the recording).
*Verification:* the run manifest of the recording (step times and narration
durations); `ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`.

### RES-BELLDEMO-007 — Presentation quality and the recording

The demonstration is fit to be shown as a recording in a technical presentation:
- camera moves are eased between framed poses, and every subject a scene speaks of
  is in frame and not covered by a panel;
- a changed scene's panels fade in; the field fades in and out; the steady state is
  shown at one slow-motion rate, its phase continuous from step to step;
- every plot's cursor follows the clock of the picture;
- each scene carries one large, readable key number with what it is, and every
  number on screen has its unit;
- no text runs under other text or off the view: the header (title, chain,
  the model's fidelity and the status) keeps left of the instruments' table,
  the chain going on in a second row and the lines wrapping in that width,
  and a label near an edge is moved inside the view with its leader
  (REQ-CHAT-20261205-002: at 1920 x 1080 the model's line ran under the
  table, the chain's last stage was hidden behind it and the strike's label
  was cut off at the left edge);
- signed quantities (pressure, deflection, strain, potential) use diverging colour
  scales centred on zero, with their range and unit beside them;
- each narrated step lasts as long as its narration (the segment lengths follow the
  synthesized voice), at about three minutes for the whole;
- it is recorded with one command into a narrated video (RES-DEMO-014), and the
  kept recording's run manifest states its build, steps, voice and numbers.
*Verification:* `ElectricBellDemo.*` (the layout:
`ElectricBellDemo.NoTextRunsUnderTheInstrumentsOrOffTheView`); the recording's
run manifest (step times, narration durations, video length).

### RES-BELLDEMO-008 — A bell that is struck

The owner rejected a demonstration that starts from a prescribed tone ("I would
have expected to see an actual bell being struck") and decided (2026-11-29): the
bell is a **hand bell struck by its clapper**; its **computed ringing is heard**;
a **Helmholtz resonator** tuned to a partial of the bell sits between the bell and
the cantilever. The demonstration starts from the struck bell
(`coupling::ringHandBell`, REQ-CHAT-20261129-006) and shows, in this order:
1. the system: the hand bell and its clapper, the resonator, the cantilever, the
   load, and the model fidelity of each stage;
2. the strike: the clapper reaching the lip at its stated speed, the Hertz contact
   force in time, the bell's computed deformation after the contact (drawn larger
   by a factor stated on screen), and where the clapper's energy goes;
3. the ringing: the bell's partials with their nodal diameters n and nodal circles
   m and their frequencies, each mode's shape in motion, and the decay;
4. the sound leaving the bell's own surface: the full-wave field of the partials,
   each beginning at its travel time from the bell, with the grid uncertainty
   stated beside every radiated number;
5. the Helmholtz resonator answering the bell and its gain at the partial it is
   tuned to (when the chain contains one; until then the screen says it does not);
6. the cantilever answering the bell's sound, then the conversion scenes
   (piezoelectric layer, electrical output, energy ledger, exploration,
   conclusion), all driven by the bell's computed sound, the ledger running from
   the clapper's energy to the energy in the load.
*Verification:* `BellDemonstration.TheStruckBellsReadingsAreTheRingingsOwn`,
`ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`,
`ElectricBellDemo.TheStrikeIsDrawnFromTheCalculation`.

### RES-BELLDEMO-009 — The bell is heard

The pressure the struck bell's partials give at the listener is written as a WAV
file into the run folder (`coupling::writeHandBellSound`: 16-bit, normalized to its
peak, the scale stated) and is played in the demonstration: live in Demo Studio
and in the recording's sound track. The run manifest names it a **computed** sound
(application output of this run, RES-DEMO-017), never a supplied recording, with
what computed it and its scale; nothing is recorded or invented.
*Verification:* `ElectricBellDemo.TheBellsComputedSoundIsWrittenAndNamedComputed`,
`DemoNarration.AStepMayPlayASoundItsDemonstrationComputed`.

### RES-BELLDEMO-010 — One calculation of the struck bell, in the background

The struck bell is calculated once per project state as a background job started
when the project opens: the bell's modes and the strike first (the first scenes
need nothing else), then the ringing with its full-wave radiation, its field on the
display's grid and the chain driven by it, and the chain's readings on the system
as it was driven (the retuned cantilever: frequency response per pascal, the load
sweep, and the comparison of the untuned cantilever fed the same sound). Every
reading equals the ringing's own record (no second solver), the uncertainty of the
radiated numbers is the ringing's two-resolution change, and a step that needs a
part not yet calculated waits for it with the state on screen. The ringing starts
from the preview's modes when the preview is calculated by then, so the bell's modes
are solved once.

A cancellation (another project opened, the demonstration stopped, the window
closed) stops both jobs within a fraction of a second (REQ-CHAT-20261204-009): the
calculation asks its job whether to stop inside every long part - the eigensolve
(between the rows of its sparse factorization, at every Lanczos step, between the
modes' post-processing), the strike's time stepping, each partial's full-wave runs
(while the bell is placed on the grid and at every time step, on both grids), the
sound's synthesis, the chains' time stepping and between the readings' solves - and a
cancelled calculation ends at the next check, records nothing and reports the job
cancelled. Each job's progress names the part it is in. The longest stretches left
without a check are the bell's stiffness assembly before the eigensolve and the
cantilever's transient without the resonator (each well under a second).
*Verification:* `BellDemonstration.TheStruckBellsReadingsAreTheRingingsOwn`,
`ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`;
the cancellation: `StruckBellCancellation.EveryPartStopsAtItsNextCheck` (cancelled at
the middle check of every part, the calculation does nothing more),
`ElectricBellDemo.CancellingTheBellsModesEndsTheJobsWithinAFractionOfASecond`,
`ElectricBellDemo.CancellingTheFullWaveRunEndsTheJobWithinAFractionOfASecond`,
`ElectricBellDemo.ClosingTheWindowDuringTheCalculationDoesNotWaitForIt` (each job's
end measured on the job's own clock, under a second after the cancellation), and
`DemoRegressionTest.EveryDemonstrationStopsRestartsAndGivesTheLayoutBack/DemoIElectricBell`
(Demonstration I stopped, restarted and stopped again).
