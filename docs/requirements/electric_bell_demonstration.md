# The Electric Bell demonstration (RES-BELLDEMO)

**Owner of:** Demo Studio's flagship multiphysics energy-conversion demonstration
"The Electric Bell" (`demo-i-electric-bell`): its calculation of everything it
shows, its presentation in the viewport, the check of the numbers its narration
states, and its example project.

**Requests:** REQ-CHAT-20261128-070 (Prompt 30, Part VIII: the demonstration,
RES-BELLDEMO-001..006), REQ-CHAT-20261128-071 (Part VIII.3: presentation quality,
RES-BELLDEMO-007). **Decision:** ADR-000251.

**Builds on:** `electric_bell.md` (the bell's definition, chain, ledger and
fidelity labels, RES-BELL), `automation.md` (Demo Studio and the demonstration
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
- signed quantities (pressure, deflection, strain, potential) use diverging colour
  scales centred on zero, with their range and unit beside them;
- each narrated step lasts as long as its narration (the segment lengths follow the
  synthesized voice), at about three minutes for the whole;
- it is recorded with one command into a narrated video (RES-DEMO-014), and the
  kept recording's run manifest states its build, steps, voice and numbers.
*Verification:* `ElectricBellDemo.*`; the recording's run manifest (step times,
narration durations, video length).
