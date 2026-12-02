# The Electric Bell — coupled acoustic, mechanical, piezoelectric and electrical conversion

**Owner of:** `RES-BELL-001..034`
**Source:** REQ-CHAT-20261128-057 (Prompt 30, "The Electric Bell"; its parts are REQ-CHAT-20261128-058..073); the struck hand bell: REQ-CHAT-20261129-006; its Helmholtz resonator: REQ-CHAT-20261129-009, two-way since -011
**Refines:** `energy_conversion.md` (RES-CONV-001 stages and ledgers, RES-CONV-002 piezoelectric continua, RES-CONV-006 the duct chain), `architected_matter.md` RES-FAM-012 (the lumped cantilever), `coupled_engine.md` RES-CEME-013 (coupling models)
**Decisions:** ADR-000242, ADR-000247
**Documents:** `docs/physics/ELECTRIC_BELL.md`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

The Electric Bell follows energy along one path:

acoustic source → acoustic field → mechanical resonator → piezoelectric
transducer → electrical circuit → useful electrical output.

It extends the existing conversion stages, ledger, piezoelectric models and
coupling catalog. It adds no second ledger and no separate multiphysics
framework.

### RES-BELL-001 — The audit before the model

Before anything is implemented, an architecture report states, from the code:
- the physical models, couplings, geometry representations, material
  properties, accounting interfaces and visualization data sources that
  exist and are reused;
- the models and couplings that are missing;
- the numerical limitations of what exists;
- the prerequisite milestones that are incomplete, and the compatible
  foundation each later step may add.

The report is `docs/physics/ELECTRIC_BELL.md`, "Audit". A later step that
finds the report wrong corrects it.
*Verification:* review; `DemoScenarios.*` keeps the scenario's readiness in
step with the catalogs.

### RES-BELL-002 — A parameterized system

The system is one definition holding every part in SI units:
1. the acoustic source: model (monopole, dipole, plane wave), waveform
   (harmonic, tone burst, sweep), frequency, amplitude, phase, duration,
   position and direction;
2. the propagation region: the fluid's density, speed of sound, attenuation
   and ambient pressure, with air as the reference;
3. the mechanical resonator: a layered cantilever with its dimensions, each
   layer's thickness, modulus, Poisson ratio, density and loss factor, a tip
   mass and a damping ratio;
4. its mounting: a rigid baffle or a small sealed housing, which decides the
   pressure its face meets;
5. the piezoelectric transducer layers: d31, permittivity and poling;
6. their electrodes: the span along the length;
7. the connection of two layers: series or parallel;
8. the load: open, short, resistive, capacitive, resistive-capacitive;
9. optionally a rectifier with a storage capacitor.

The definition has one JSON form that it survives unchanged. Every numeric
parameter is read and changed by its path, and a change returns a new
definition: geometry and physical parameters change without rewriting the
model.

What the models cannot represent is refused with the reason:
- a source whose own dynamics would be modelled (the source is prescribed,
  and the definition says so);
- a resonator open to the sound on both faces;
- a source behind the shielded face or nearer than the resonator is long;
- a beam too thick for bending theory;
- incomplete circuits and unknown models.
*Verification:* `ElectricBell.TheReferenceSystemIsValidAndSurvivesItsJsonForm`, `-ParametersAreReadAndChangedByPath`, `-WhatTheModelsCannotRepresentIsRefused`.

### RES-BELL-003 — A reference configuration and its fidelity label

A reference configuration exists that is simple enough to check by hand:
a monopole in air, half a metre in front of a baffled brass / PZT-5A
unimorph cantilever driving a resistor. Its drive frequency is the
unimorph's short-circuit resonance and its load is matched to the
transducer's capacitance; both follow from the definition.

From the definition alone the system reports the resonator's lumped
properties (mass, stiffness, damping, coupling, capacitance, short- and
open-circuit frequencies), its areas, the acoustic geometry, its
assumptions and the pathways outside its accounting boundary.

Every result names its model fidelity: reduced-order, modal, spatially
resolved, or fully coupled spatial multiphysics. Each of the first three
states what it does not solve. The last is used only when every domain and
every coupling is resolved in space.
*Verification:* `ElectricBell.TheReferenceResonatorMatchesTheBeamClosedForm`, `-TheFidelityLabelsAreDistinctAndOnlyTheLastClaimsEverything`.

### RES-BELL-004 — Prescribed acoustic excitation

The source is a monopole, a dipole or a plane wave. Its strength is the
free-field pressure amplitude at 1 m (for the plane wave, its amplitude). It
has a frequency, a phase, a position and a direction, and one of three
waveforms:
- **harmonic:** switched on at t = 0 and left on;
- **tone burst:** the same, switched off after its duration;
- **sweep:** a linear frequency sweep over its duration.

In the frequency domain the pressure and the particle velocity are exact for
all three models, with the medium's attenuation as a complex wavenumber. In
time the pressure is the waveform delayed by the travel time; a dipole adds
its near-field term. A transient in an attenuating medium is refused, because
an attenuation has no single delay.

The source is prescribed, and every result says so: its own dynamics are not
modelled and the structure does not act back on it.
*Verification:* `AcousticExcitation.AMonopoleSpreadsSphericallyAndCarriesItsPower`, `-ADipoleRadiatesAThirdOfTheMonopolesPowerThroughEverySphere`, `-TheParticleVelocityIsTheGradientOfThePressure`, `-WaveformsAreHarmonicBurstsAndSweeps`, `-ATransientArrivesAfterItsTravelTimeAndSettlesToTheHarmonicField`.

### RES-BELL-005 — The acoustic environment

The medium has a density, a speed of sound, an attenuation and an ambient
pressure, and its characteristic impedance follows. Air at 20 °C is the
reference; water and the acoustic module's media convert with a stated
ambient pressure.

The boundary conditions are those of the mounting:
- a rigid baffle, on which the blocked pressure is twice the incident one;
- a small sealed housing, on which it is the incident pressure;
- a free field in front of the face.

The ambient pressure bounds the linear model: a blocked pressure above 1 %
of it is reported as doubtful.
*Verification:* `ElectricBell.TheSourceModelMediumAndMountingChangeTheLoadAsTheyShould`.

### RES-BELL-006 — Sound pressure loads the structure, and the structure radiates

The coupling `acoustic.pressure-to-structure` is implemented for a flat
rectangular face whose back is shielded.
- **Load:** the traction is −p n with the blocked pressure. The generalized
  force of a mode is the pressure integrated over the face with the mode's
  shape, in amplitude and phase. The integration converges and is tested
  against closed forms.
- **Declared approximation:** the uniform-pressure force is reported beside
  the integrated one, with the field's non-uniformity over the face. It is
  never used in place of the integral.
- **Radiation:** a face short against the wavelength radiates as a simple
  source. Its radiation resistance is added to the structure's damping, so
  the coupling is two-way in the energy it carries.
- **Reciprocity:** load and radiation together give a matched resonator the
  largest absorption cross-section of a simple source, λ²/2π in a baffle and
  λ²/4π in free space.
- **In time:** the generalized force follows the waveform's arrival at each
  point of the face.

Refused or reported:
- a face open on both sides, a source behind the face;
- the radiation of a face that is not short against the wavelength
  (k L > 1), which is then reported as unknown;
- the fluid's added mass, which is estimated and not applied.

The coupling is listed in the catalog as implemented outside the engine
("external"): the coupled engine has no acoustic participant and still
refuses a system that names it.
*Verification:* `AcousticLoading.AUniformPressureGivesTheClosedFormGeneralizedForce`, `-AnObliqueWaveIsIntegratedWithItsPhaseAlongTheFace`, `-APointSourceLoadsTheFaceUnevenlyWhenNearAndLikeAPlaneWaveWhenFar`, `-AMatchedResonatorAbsorbsTheLargestCrossSectionOfASimpleSource`, `-TheTransientForceSettlesToTheHarmonicOne`, `ElectricBell.TheReferenceSourceLoadsTheFaceAsCalculatedByHand`, `-ThePressureLoadCouplingIsInTheCatalogAsImplementedOutsideTheEngine`.

### RES-BELL-007 — The mechanical resonator's modes

The resonator's bending modes are computed from its layers: natural
frequencies, mode shapes, modal masses and stiffnesses, by Rayleigh-Ritz on
the Euler-Bernoulli energies with a polynomial basis. Supported:
- a rigidly clamped root, or a root held by a rotational spring of a stated
  stiffness (the mounting's compliance);
- a tip mass;
- any number of layers, through the section's bending stiffness and mass.

Each mode is scaled to unit tip deflection, so that its coordinate is a
deflection in metres. The frequencies are upper bounds that converge from
above as the basis grows, and the modes' static compliances sum to the
beam's tip compliance: both are tested.
*Verification:* `BeamModes.AClampedFreeBeamHasTheEulerBernoulliFrequenciesAndShapes`, `-TheBasisAndTheModalSumConverge`, `-ATipMassAndASoftSupportLowerTheFrequencyByTheClosedForms`.

### RES-BELL-008 — A modal piezoelectric resonator

The lumped single-mode cantilever is extended to several modes from the same
specification. Each mode has its own coupling coefficient, from the mode's
slope across the electrode. The first mode replaces the lumped model's static
shape and removes its 1.5 % frequency error. Higher modes show what one mode
cannot: further resonances, and the charge an electrode loses when it spans
a strain node.

The lumped model stays the reduced-order reference; a result says which of
the two computed it.
*Verification:* `ModalHarvester.TheFirstModeCorrectsTheLumpedModelAndHigherModesAppear`, `-AnElectrodeAcrossAStrainNodeLosesChargeToCancellation`, `ElectricBell.TheResonatorsModesFollowFromTheDefinition`.

### RES-BELL-009 — The piezoelectric constitutive model and the electrodes

The transducer follows the stress-charge relations T = c^E S − e^T E,
D = e S + ε^S E, with anisotropic tensors in the material axes, the 3-axis
being the poling axis. The strain-charge form describes the same material,
and the two convert into each other exactly.

- **Materials:** PZT-5A, PZT-5H and PZT-4 are tabulated as full tensors with
  their provenance. They differ by more than a factor of two in d31, and
  nothing assumes common coefficients. A transducer takes its constants, and
  its layer the modulus, Poisson ratio and density, from the chosen material.
- **A bending layer:** it is in uniaxial stress with the field across its
  thickness. The reduction Y = 1/s11^E, e31* = d31/s11^E,
  ε33* = ε33^T − d31²/s11^E follows exactly, and is not the laterally clamped
  tensor's c11^E, e31 and ε33^S. A material that is not transversely
  isotropic about its poling axis is refused until its cut is stated.
- **Direct and converse effect:** one coefficient serves both. The charge per
  newton on shorted electrodes equals the deflection per volt.
- **Electrical boundary conditions:** open and short circuit differ. An open
  transducer is stiffer by 1 + k² and shows a voltage; a shorted one shows a
  charge and no voltage.
- **Electrodes and poling:** the electrode's span sets the capacitance and
  the coupling. Reversing the poling reverses the voltage. Two layers in
  series or in parallel add when poled oppositely and cancel when poled
  alike; the wiring convention is stated.
*Verification:* `PiezoelectricMaterials.TheCatalogConvertsToThePublishedStressChargeTables`, `-TheStressChargeAndStrainChargeFormsAgree`, `-ABendingLayerUsesTheUniaxialReductionNotTheClampedTensor`, `-TheTransducerTakesItsConstantsFromTheChosenMaterial`, `-DirectAndConverseEffectsAreReciprocalAndTheElectricalBoundaryMatters`, `-PolingAndConnectionDecideWhetherTwoLayersAddOrCancel`.

### RES-BELL-010 — The electrical load

The transducer's terminals connect to a load network:
- open circuit and short circuit;
- a resistor, a capacitor, a resistor and capacitor in parallel;
- a diode bridge into a storage capacitor with a resistor across it, the
  diodes ideal apart from a constant forward drop.

In the frequency domain a linear load is its admittance; voltage, current,
charge, average and peak power, reactive power and stored energy follow. In
time the load is integrated with the transducer's own capacitance as a
current source's. The rectifier switches between blocked and conducting
states and is available in time only; asked for a harmonic solution it is
refused.

Every load reports the energy the source delivered against the resistor,
the diodes and the stored energy. An inductive load, diode capacitance and
lead resistance are not modelled.
*Verification:* `LoadCircuit.LinearLoadsFollowTheirAdmittance`, `-AStepChargesTheCapacitanceExponentially`, `-ARectifierSettlesAtTheClassicalVoltage`.

### RES-BELL-011 — A reusable transduction system

The coupling between a resonant structure and a circuit is one set of
equations, solved for any mechanism that fits it:

M q̈ + D q̇ + K q + G e = f(t),  E ė + A e = Gᵀ q̇.

A piezoelectric transducer has the terminal voltage as its electrical state;
a moving-coil generator has the coil current. Both are built and solved by
the same code, and a further mechanism needs only its matrices. The damping
is split into the structure's own and the radiation into the medium, the
electrical loss into the useful load and other loss, so that every solution
reports its energy by pathway.

The coupling is two-way: the electrical state acts on the structure through
the same coefficient that drives the circuit. The load therefore changes
the resonance and the damping, which a one-way model cannot show.
*Verification:* `Transduction.ASingleModeMatchesItsClosedFormAndBalancesItsPowers`, `-TheElectricalLoadActsBackOnTheStructure`, `-AMovingCoilGeneratorIsTheSameSystemWithACurrentState`.

### RES-BELL-012 — The coupled response of the chain

The chain is solved from the source's field to the load:
- **frequency domain:** the generalized forces from the pressure on the
  face, the modes, the coupling and a linear load, in one solve;
- **time domain:** the same system integrated from rest for a harmonic,
  burst or swept source, with a linear load or the rectifier.

Two fidelities exist and every result names its own: reduced-order (the
lumped mode) and modal (several modes). A spatially resolved or fully
coupled spatial solution of the whole chain is refused as not existing.

The result gives the pressure on the face, the forces, the tip motion, the
largest bending strain, voltage, current and charge, the powers and stored
energies, with its assumptions, warnings and what lies outside its boundary.
*Verification:* `ElectricBellResponse.TheReferenceMatchesTheChainWrittenOutByHand`, `-OpenAndShortCircuitDifferAndBoundTheLoadedResponse`, `-PowerPeaksInLoadAndFrequencyAndTheBestEfficiencyIsElsewhere`, `-TheModalSolutionAddsHigherResonancesAndConvergesWithItsModes`, `-TheTransientRingsUpToTheHarmonicSolutionWithAClosedLedger`, `-ABurstRingsDownAndASweepFindsTheResonance`.

### RES-BELL-013 — Numerical stability and convergence

- **Time step:** a step that does not resolve the fastest mode or the
  fastest electrical time constant is refused with the limit.
- **Solver convergence:** the harmonic solve reports its relative residual
  and is refused above its tolerance; a singular system is refused.
- **Coupling convergence:** a partitioned iteration between the structure
  and the circuit is a second formulation of the same problem. Where it
  converges it reproduces the direct solve; where the coupling is strong
  against the damping it diverges, the divergence is detected and the
  result refused, and relaxation recovers the solution.
- **Energy-balance monitoring:** every transient carries its work, losses
  and stored energy as separately integrated quantities. A balance outside
  its tolerance marks the result as not verified; the numbers are not
  adjusted.
*Verification:* `Transduction.TheTransientSettlesToTheHarmonicSolutionAndItsBalanceConvergesWithTheStep`, `-AFreeDecayFollowsTheDampedOscillator`, `-ARectifierChargesItsStorageFromTheCoupledSystem`, `-APartitionedIterationAgreesWhenItConvergesAndIsRefusedWhenItDoesNot`, `ElectricBellAccounting.ARectifierStoresEnergyAndTheLedgerSaysHowWellItCloses`.

### RES-BELL-014 — Energy pathways in the one ledger

The chain's energy is accounted for in the existing conversion stages and
ledger (`conversion/ConversionStage`, `accounting`), not in a second ledger.
The accounting boundary is the resonator with its transducer and circuit.

Every pathway Part V.1 names is reported with its domain, its role in the
balance, its value and how it is computed, or why it lies outside the
boundary:

| Domain | Pathway | Role |
|---|---|---|
| acoustic | the source's radiated power | outside (a reference value) |
| acoustic | incident sound on the face | outside (a reference value) |
| acoustic | work of the blocked sound pressure on the moving face | input |
| acoustic | reflection by the face held still; reflections from a room | outside (not computed) |
| acoustic | sound re-radiated by the moving face | outgoing |
| acoustic | transmission through the face | outside (the back is shielded) |
| acoustic | absorption in the medium | outside (lowers the incident pressure) |
| acoustic | acoustic energy into mechanical motion | internal |
| mechanical | kinetic and elastic strain energy | stored |
| mechanical | structural damping | dissipated |
| mechanical | transfer into the piezoelectric coupling | internal |
| electrical | field energy of the transducer's capacitance | stored |
| electrical | capacitive storage in the load | stored |
| electrical | diode dissipation (leads and electrodes ideal) | dissipated |
| electrical | power in the load resistor | useful |
| electrical | energy delivered to the storage capacitor | stored |
| electrical | dielectric and piezoelectric loss | outside (not modelled) |

A pathway the model does not compute has no value and the role "outside".
Internal transfers join stages and are never counted as inputs or outputs of
the whole. Every stage's balance comes from independently computed terms,
and every join is checked. For a transient the cumulative terms are given
in time and the chain holds the energies over the run, with the stored
energy as a change. When the face's radiation cannot be computed the
acoustic stage is reported as incomplete, never as verified.

The accounting studies run the bell as a source (kind `electric-bell`: a
system of the project by id, or inline; harmonic or transient;
reduced-order or modal), and the result carries the solution and its
diagnostics. A project keeps its bell systems in its extension
`electricBell`.
*Verification:* `ElectricBellAccounting.EveryEnergyPathwayIsAccountedForAndTheChainIsVerified`, `-EveryRequestedPathwayHasItsPlaceOrIsOutsideTheBoundary`, `-TheLedgerCarriesTheChainAndATransientsTermsInTime`, `-TheAccountingStudiesRunTheBellAsASource`, `-AProjectKeepsItsBellSystems`, `ElectricBellResponse.TheTransientRingsUpToTheHarmonicSolutionWithAClosedLedger`.

### RES-BELL-015 — Efficiencies with their denominators, and balance diagnostics

For the complete modelled system

E_in = E_stored + E_useful + E_dissipated + E_outgoing + E_residual

with E_in the sound's work on the face, E_stored the change of the energy
held (zero over a period of a steady state), E_useful the energy in the load
resistor, E_dissipated structural damping and diode loss, E_outgoing the
re-radiated sound, and E_residual what the numerical solution leaves over.

No efficiency is reported without its numerator, denominator, interval and
boundary. Four ratios are given:
- conversion efficiency: load power over the power the sound delivers to
  the face;
- transduction efficiency: load power over the power absorbed (delivered
  minus re-radiated);
- capture ratio: load power over incident intensity times face area, marked
  as not an efficiency because a resonant absorber may exceed one;
- fraction of the source's radiated power.

Instantaneous power (in time, for a transient), average and peak power and
the energy over a stated interval (a period of the steady state, or the run)
are separate quantities. The most powerful and the most efficient operating
points differ, and both are found.

Diagnostics: the five terms of the balance; the absolute and relative
residual; the largest imbalance over a run; the residual in time; the energy
each domain holds and each domain's own balance, whose residuals add up to
the whole's; the coupling transfer residuals (each join of the chain, what
one stage passes on against what the next receives, and the structure to
circuit transfer). Tolerances follow the formulation: rounding for the
harmonic solution, the fourth-order step error for linear transients, the
switching resolution for the rectifier. A balance outside its tolerance is a
failed verification and is shown as one; the numbers are not renormalized.
*Verification:* `ElectricBellAccounting.DiagnosticsGiveTheBalancesTermsAndTheToleranceWithItsReason`, `-EveryRequestedPathwayHasItsPlaceOrIsOutsideTheBoundary`, `-ARectifierStoresEnergyAndTheLedgerSaysHowWellItCloses`, `-EveryEnergyPathwayIsAccountedForAndTheChainIsVerified`, `ElectricBellResponse.PowerPeaksInLoadAndFrequencyAndTheBestEfficiencyIsElsewhere`.


### RES-BELL-016 — Analytical validation and numerical convergence on the user's design

A validation report is computed for any design, check by check, each with
its reference, the expected and computed value, the error, the tolerance and
a pass or fail:
- **analytical:** the forced response against the scalar closed form of one
  mode; the free decay of the damped resonator against the damped harmonic
  oscillator; the charge on shorted electrodes; the open-circuit voltage;
  the open- against the short-circuit resonance; the power in the resistor;
- **convergence:** time-step refinement (fourth order or better in the
  energy residual); the spatial resolution of the face's load (its
  quadrature refined); modal truncation; mesh refinement where the model has
  a mesh (the reduced-order and modal models have none, and say so);
- **conservation:** the balance of the steady state and of the transient,
  and of the rectifier where there is one.

A check that does not apply to a design (no resistor, no electrical state, an
attenuating medium for the transient, no mesh) is listed as not applicable
with the reason. The coupling convergence is the partitioned iteration of
RES-BELL-017. A failed check is reported as failed with its numbers.
*Verification:* `ElectricBellValidation.TheReferencePassesEveryCheckWithItsNumbers`, `-ChecksThatDoNotApplyAreNamedAndOtherDesignsAreValidatedToo`.

### RES-BELL-017 — Independent verification

Selected results are verified by a second formulation, never by the same
calculation run twice:
- the frequency-domain solution against the time-domain integration;
- the direct coupled solve against the partitioned iteration between
  structure and circuit;
- the load and the radiation, computed separately, against the absorption
  cross-section they must give together;
- the lumped resonator against the Euler-Bernoulli closed form, and the
  modal resonator against the beam's characteristic equations.

Each solver, model and coupling the milestone adds names its reference in
the registry of independent references. No measurement of a real device
exists; none is implied, and any reference dataset made from the model is
labelled synthetic.
*Verification:* `ElectricBellValidation.TheReferencePassesEveryCheckWithItsNumbers`, `ReferenceResults.EverySolverAnalysisModelAndCouplingHasAnIndependentReference`.


### RES-BELL-018 — The resonator resolved in space

The resonator is also solved as a three-dimensional piezoelectric body by the
existing finite-element formulation: displacement at every node of every
layer, the electric potential in the transducer layer, electrodes as
equipotential faces, and the load on the terminals, solved together.
- **Modes:** short- and open-circuit frequencies and the coupling they imply.
- **Driven solution:** the displacement field, the electric potential at
  every node, the terminal voltage, current and charge, and the powers with
  their balance, under the source's blocked pressure.
- **Fields at every element:** strain and stress in every layer; electric
  field, electric displacement and polarization (D − ε₀E) in the transducer
  layer; as amplitudes of the driven solution, and for a static solution
  with open electrodes under the same pressure amplitude. The fields agree
  with the terminals: the electric field through the transducer integrates
  to the terminal voltage, the electric displacement over the electrode to
  the terminal charge.
- **Geometry:** the body's frame is the resonator's: x along the beam from
  the clamped root, y across, z along the exposed face's normal from the
  shielded back face. The frame is reported with the result and places the
  body in the scene, where the source and its field are. A partial electrode
  is carried into the body.

The load is a uniform pressure, the blocked pressure at the middle of the
face. This is declared; the field's non-uniformity is reported and a field
that varies by more than a stated limit is refused. The air is not solved
around the structure and the face's radiation is not in this solution, so
the result is labelled spatially resolved, never fully coupled spatial
multiphysics.

Refused: a transducer material without a tabulated tensor, a bimorph, a
capacitive load or rectifier, a compliant support, a tip mass.
*Verification:* `ElectricBellSpatial.TheFiniteElementModesLieBetweenTheNarrowBeamAndThePlateBounds`, `-TheDrivenSolutionBalancesAndAgreesWithTheReducedOrderModel`, `-TheStaticStressAndPotentialFollowTheBeamFormulas`, `-TheFieldsInTheLayersAgreeWithTheTerminalsAndTheFrame`, `-WhatTheFiniteElementModelCannotRepresentIsRefused`.

### RES-BELL-019 — The source's field in space

The prescribed source's sound pressure is sampled on a grid as an acoustic
field result, with the image source of a baffle. Points behind the mounting
plane are marked as not calculated. The field is that of the source; the
resonator does not scatter or radiate into it, and the result says so.
*Verification:* `ElectricBellSpatial.TheSourcesFieldIsSampledInSpaceWithTheBafflesImage`.

### RES-BELL-020 — Parameter sweeps

Any numeric parameter of the system is swept by its path: the drive
frequency, the resonator's dimensions, a layer's thickness, the electrode's
span, the load resistance and capacitance, the damping, the fluid. The
transducer's material is swept by name. Every point gives the design's
figures of merit: tip deflection, voltage, current, load power, input power,
conversion efficiency, capture ratio, strain and stress, resonances,
coupling, mass and piezoelectric volume.

A sweep either keeps the drive frequency fixed or re-tunes it to each
design's power resonance, and says which. A value the definition refuses
becomes an invalid point with its reason, and the sweep continues. The point
of highest power and the point of highest efficiency are both marked; they
are not assumed to coincide.
*Verification:* `ElectricBellStudies.TheMetricsOfTheReferenceAreThoseOfItsSolution`, `-ALoadSweepHasDifferentOptimaForPowerAndEfficiency`, `-SweepsOfGeometryDampingFrequencyAndMaterial`.

### RES-BELL-021 — Resonance exploration

The frequency response gives the tip deflection, voltage, load power,
efficiency and phase over a range, with the displacement resonance, the
power resonance, the peak power, the half-power bandwidth and the quality
factor. The exploration computes it with the terminals open, shorted and
loaded: the two limits of the resonance and where the load puts it. A range
that does not contain a resonance reports none.
*Verification:* `ElectricBellStudies.TheFrequencyResponseGivesResonanceBandwidthAndPhase`.

### RES-BELL-022 — Design revisions and their comparison

A revision holds a design, its solver settings, its results, the revision it
came from and its provenance (original, manual edit, sweep, optimization). A
project keeps its bell systems and revisions through save and load. A kept
revision is never overwritten. A revision's results are recomputed when it
is read: a stored number is never trusted over the model.

The comparison of two revisions lists the parameters that differ (numeric
and not), the solver settings that differ, and every result of both.
*Verification:* `ElectricBellStudies.RevisionsKeepTheOriginalAndTheComparisonListsWhatChanged`, `-AProjectKeepsItsSystemsAndRevisionsThroughSaveAndLoad`.

### RES-BELL-023 — Optimization of the design

The bell is a design in the existing optimization framework, through an
adapter registered with the others.
- **Variables:** the drive frequency, the resonator's dimensions, each
  layer's thickness and properties, the damping, the electrode's span, the
  load. The transducer's material is a categorical variable over tabulated
  ceramics. The source's place and strength, the fluid and signs are not
  design variables.
- **Quantities:** load power, conversion efficiency, capture ratio, voltage,
  current, tip deflection, strain and stress, drive and resonance
  frequencies, coupling, mass, piezoelectric volume, and on request the
  half-power bandwidth and quality factor.
- **Operating point:** each design is evaluated at its own power resonance,
  or at the system's stated drive frequency.
- **Trade-offs:** several objectives give a Pareto front; nothing is folded
  into one score. The most powerful and the most efficient load are found
  separately and differ.
- **Manufacturing limits:** a stated minimum layer thickness, maximum length,
  strain and mass become a constraint every problem must hold. In report
  mode a violating design is evaluated and flagged. Relaxing the limits
  silently is refused.
- **Provenance:** every candidate records the model, the adapter and the
  design snapshot. A chosen design is written into a project and kept as a
  revision that names the optimization it came from.

An optimized design is a prediction of the model, and every evaluation says
so.
*Verification:* `ElectricBellOptimization.TheAdapterOffersTheDesignAndItsFiguresOfMerit`, `-TheMostPowerfulAndTheMostEfficientLoadDiffer`, `-PowerAgainstMassGivesAParetoFront`, `-StatedLimitsAreRequiredAndTheMaterialIsAChoice`.

### RES-BELL-024 — A hand bell and its modes

The Electric Bell starts from a real bell: a hand bell, a bronze shell of
revolution held at its crown by the handle. Its profile is illustrative (about
100 mm across the lip, the wall thickening towards the lip) and its constants
typical of bell metal (E = 100 GPa, ν = 0.34, ρ = 8600 kg/m³); both are
labelled as such, and no particular bell is copied. The shell is meshed with
the layered solid's 20-node elements (a surface of revolution) and its modes
come from the finite-element eigenproblem. Each mode is classified by its
kind (bending, torsional, axial), its nodal diameters n and nodal circles m,
and degenerate pairs are kept as pairs. The meshing and the eigensolver are
checked against a thin ring's closed form, and the bell's modes against mesh
refinement.

The reference bell's mesh is converged for every mode that is quoted from it
(REQ-CHAT-20261130-020): the rocking pair (1, 0), the prime (2, 0), the
torsional and the axial mode and the (3, 0) pair lie within 0.5 % of a mesh
refined around the circumference and along the meridian, and every degenerate
pair is complete. The rocking pair and the axial mode are set by the crown's
clamp, idealized as rigid; they converge only with a meridian graded towards
the clamp, so the layered solid takes a ratio of consecutive element lengths
along u (`LayeredBody::gradingU`, uniform by default). The reference mesh has
48 elements around, 2 through the wall and 20 along the meridian, graded at
0.85 (`HandBell::gradingAlong`, `mesh.grading` in its JSON). Every number
quoted from the bell - the partials, the strike, the retuned cantilever and
resonator, the demonstration's narration and the documents - is computed on
this mesh. Tests that quote no number from the mesh may use a coarser one.
*Verification:* `HandBell.TheRevolvedMeshRingsLikeAThinRing`, `-TheReferenceBellsModesAreClassifiedAndConverge`, `HandBellMesh.TheReferenceMeshIsWithinHalfAPercentOfAFinerOne`, `LayeredSolid.AGradedMeshShortensItsElementsGeometricallyAndKeepsTheBeamsAnswer`.

### RES-BELL-025 — The clapper's strike

The clapper, a steel ball, strikes the inside of the lip at a stated speed.
The Hertz contact force F = K d^(3/2) acts between the ball and the bell's
modal motion until they separate; the bell then rings freely with a stated
modal damping, labelled as assumed. The contact force in time, its duration
and peak, and the energies are reported: the clapper's kinetic energy in, its
rebound energy, the energy left in the bell and the residual. Against a
nearly rigid bell the contact time is Hertz's for a ball on a rigid wall.
*Verification:* `HandBell.TheClappersStrikeFollowsHertzAndItsEnergyIsAccountedFor`.

### RES-BELL-026 — The bell's sound from its own surface

The ringing bell radiates from its own vibrating surface into the air. The
full-wave solver holds the bell as a rigid body on its grid and receives the
surface's normal velocity as volume-velocity sources in the fluid cells next
to both faces of the wall; a rigid wall carries the resonator's face. The
method is validated on a pulsating sphere (amplitude, phase and power against
the closed form), an oscillating sphere (the dipole's null) and a monopole on
a rigid wall (the doubling). For each kept partial a harmonic run gives the
complex transfer from its modal velocity to the pressure at the resonator's
face and at a listener, and the radiated power two ways (the flux through a
box around the bell and the surface's own work). Seconds of ringing are the
sum of the partials, each from the end of the contact and the travel time:
valid for lightly damped, separated modes, and stated. The grid resolves the
bell's radius by at least six cells (its multipole modes make the staircase
error first order in the cell size); every partial is run again on a grid 1.4
times coarser, and the change between the two resolutions is the stated
uncertainty of every radiated number - the pressure at the face and at the
listener (the RMS change of the signal) and the radiated energy. The listener's
pressure is written as audio (16-bit WAV, provenance computed, its full scale
stated in pascals). A face on the bell's axis hears only its n = 0 modes, so
the bell hangs beside the face.
*Verification:* `SurfaceRadiation.APulsatingSphereMatchesTheClosedFormInAmplitudePhaseAndPower`, `-AnOscillatingSphereRadiatesTheDipoleWithItsNullAtNinetyDegrees`, `-ARigidWallDoublesTheMonopoleStandingOnIt`, `-AShellThinnerThanACellIsReportedAndInvalidInputIsRefused`, `HandBell.TheStruckBellRingsHeardAtTheListenerAndDrivesTheChain`.

### RES-BELL-027 — The bell drives the chain

The bell's sound on the resonator's face drives the existing coupled
transient of the cantilever, transducer and load: a blocked pressure given in
time (uniform over the face, linear between samples) replaces the prescribed
source, and what belongs to a prescribed source (its power, the incident
sound, the capture ratio) is not claimed. The cantilever is retuned to the
bell's prime, the lowest (2,0) partial, and the change of length is stated.
The ledger runs from the strike to the load: the clapper's energy, the
energy left in the bell, what the bell radiates and what its damping takes,
the work of the sound on the face and the energy in the load. The coupling is
one-way: the air does not act back on the bell, and the resonator's
absorption is not taken from the bell's sound.
*Verification:* `ElectricBellResponse.AGivenPressureDrivesTheChainAsTheSourceWould`, `HandBell.TheStruckBellRingsHeardAtTheListenerAndDrivesTheChain`.

### RES-BELL-028 — A Helmholtz resonator between the bell and the cantilever

Owner's decision: the chain is bell → sound → Helmholtz resonator →
piezoelectric cantilever → load. The resonator's mouth is flush in the wall
where the cantilever's face was; its cylindrical cavity lies behind the wall,
and the cantilever forms part of the cavity's back wall. The existing lumped
model (`manipulators/Helmholtz`: end corrections, radiation and viscous
losses) and the cantilever are solved together in time from the bell's
blocked pressure at the mouth, two-way: the cavity's pressure follows the
net volume entering it, through the neck and swept by the cantilever's face,
and drives the cantilever (REQ-CHAT-20261129-011 corrected the first,
one-way junction, which created energy). By default the neck is 5 mm in
radius and 10 mm long, the cavity 15 mm in radius, its length the one that
gives the load the most power at the partial the cantilever is tuned to (the
bell's prime), the cantilever acting back. The ledger gains the sound's work
at the mouth, the resonator's re-radiation, the neck's viscous loss, its
stored energy and its work on the cantilever's face; the chain's report
checks every join between two numbers computed independently, and the load
never receives more than the sound delivered at the mouth. The cantilever is
reduced-order and the load linear: a rectifier is refused in this path.
*Verification:* `HandBell.TheStruckBellRingsHeardAtTheListenerAndDrivesTheChain`, `-WithoutTheHelmholtzResonatorTheLoadReceivesLess`, `-TheResonatorAndTheCantileverInTimeMatchTheSteadySolution`.

### RES-BELL-029 — The bell's data in the visualization engine

The bell's results reach the Milestone 28 visualization data model
(`src/core/visualization`) as datasets, each computed by the bell's own
solvers and stating its quantity, unit, frame, time, sampling,
interpolation, precision, provenance and assumptions; nothing is shown that
was not computed:
- **acoustic:** the prescribed source's pressure with the baffle's image as
  harmonic phasors on a grid (volume, isosurfaces, slices, wavefronts by
  phase), the pressure at instants from switch-on (the propagating front,
  then the steady field), the time-averaged intensity as vectors;
- **mechanical:** the resonator's undeformed mesh with its layers and the
  electrode's outline, the displacement at every node (the physical
  amplitude; a display that scales it says by how much), strain and stress
  per element, the time-averaged strain energy density, and the modal
  model's mode shapes on the same mesh (shapes, not amplitudes);
- **piezoelectric:** the electric potential at every node, the electric
  field, electric displacement and polarization in the transducer layer,
  the charge density on the electrode;
- **electrical:** voltage, current, instantaneous power, average power since
  switch-on and stored energy in time, and the load response (power and
  voltage against the load resistance);
- **energy:** the ledger's terms in time - the sound's work, the re-radiated
  sound, the structural and diode losses, the piezoelectric transfer, the
  useful energy, the stored energy and the balance residual.

For the struck hand bell (RES-BELL-024..028) a scene of its own: the bell
where it hangs, its ringing displacement at instants after the strike
(physical size), its partials' shapes, its sound around it at the same
instants (each point from its travel time), the pressure at the
resonator's mouth, in its cavity and at the listener in time, and the chain's
electrical and energy records; the radiated numbers carry their
two-resolution uncertainty.

The resonator's fields are computed in its body frame and carried into the
world frame by its rigid transform, so the source, the field and the
structure are in one place. A design the spatially resolved model cannot
represent is refused with the reason; its fields are never drawn from
another model.
*Verification:* `ElectricBellVisualization.EveryDomainIsComputedByTheBellsSolversOnOneTimeline`, `-DomainsCanBeIsolatedAndTheFrameFollowsTheSystem`, `-TheStruckBellsSceneShowsItsRingingItsSoundAndTheChain`.

### RES-BELL-030 — One coordinated scene

The datasets form one scene grouped by domain in the order of the chain
(acoustic, mechanical, piezoelectric, electrical, energy). Every harmonic
dataset shares the steady state's frequency and the e^{+jωt} convention, so
an animation at phase ωt shows them in step; every record shares the
transient's time axis from switch-on. A domain can be taken alone or all
together, and the scene's catalogue lists every dataset with its domain,
quantity, time, frame, provenance and the displays it suits. The model
fidelity of each part is stated: spatially resolved for the mechanical and
piezoelectric fields, reduced-order for the electrical and energy records.
*Verification:* `ElectricBellVisualization.EveryDomainIsComputedByTheBellsSolversOnOneTimeline`, `-DomainsCanBeIsolatedAndTheFrameFollowsTheSystem`.

### RES-BELL-031 — The Electric Bell in the interface

The bell is part of the existing application, not a separate one:
- **Service:** `ElectricBellService` gives the catalog (operations with
  their options, parameters by path, tabulated materials, circuits,
  fidelities, the reference system), the systems and revisions a project
  keeps, every evaluation by name (describe, parameters, acoustic load,
  modes, harmonic, transient, metrics, frequency response, resonance
  exploration, sweeps, validation, spatial, pressure field, ledger,
  comparison, scene; the struck hand bell's modes, strike and ringing
  with its Helmholtz resonator), and the undoable changes: storing and deleting a
  system, keeping a revision. An evaluation changes nothing in the project;
  a change by parameter path is applied to a copy. Every result names the
  fidelity that computed it.
- **Automation and MCP:** the same operations through the automation API
  and its Python client, at the read and modify levels.
- **Workspace panel (Panels > Electric Bell):** the project's systems and a
  guided setup of the reference; the main parameters (source frequency,
  amplitude and height, resonator length and width, layer thicknesses,
  piezoelectric material, electrode length, load and its elements), with
  the fluid, mounting, damping and poling in a folded advanced group;
  solver controls (analysis, model fidelity, modes, radiation, duration);
  the results with the efficiency's numerator and denominator; the energy
  pathways and the balance with its tolerance; the validation report; the
  visualization scene by domain. A change is applied as an undoable change
  of the project and the model is run again by the user.
- **Example:** `examples/conversion/electric-bell.resonant` holds the
  reference system.
*Verification:* `ElectricBellOperations.*`, `ElectricBellServices.*`, `ElectricBellPanelTest.TheGuidedSetupRunsTheReferenceAndARerunShowsAChange`, `-ValidationAndTheSceneByDomain`, `python/tests/test_electric_bell_api.py`.

### RES-BELL-032 — The bell's predictions in the laboratory

The bell is a laboratory model, `conversion.electric-bell`, of the existing
laboratory (no second framework): the steady harmonic response of a bell
system (one of the project's, by id, or inline, with changes by parameter path
for the measured setup) over the drive frequency - the terminal voltage, the
load current or power, or the tip displacement or velocity (peak amplitudes;
the power is the time average), from the reduced-order or modal chain. Its
parameters are physical properties by parameter path that a measurement can
inform: the modal damping ratio, the transducer's d31 and permittivity, the
layers' moduli and the tip mass; nothing else can be varied and there is no
correction factor. Imported measurements of frequency response, displacement,
voltage, current and output power are compared with the simulation through the
laboratory's comparisons, which report the residuals, the combined
uncertainty where the data state one, and the verdict; synthetic data are
labelled synthetic in every record.
*Verification:* `BellLaboratory.TheModelIsTheChainsHarmonicSolution`, `-SyntheticMeasurementsAreComparedCalibratedValidatedAndApplied`.

### RES-BELL-033 — Calibrating the bell

The bell's parameters are calibrated from measured data by the laboratory's
calibration, under its rules: the measured files are never changed; the
calibration keeps its provenance (data, method, estimates with their standard
errors); each parameter's identifiability is reported (parameters the data
cannot separate are not claimed); validation uses only data independent of
the calibration; and a calibration is applied only explicitly, as a new bell
system of the project with a kept revision that names the calibration - the
original system is unchanged and the change can be undone.
*Verification:* `BellLaboratory.SyntheticMeasurementsAreComparedCalibratedValidatedAndApplied`.

### RES-BELL-034 — Acceptance

The milestone is accepted criterion by criterion
(`docs/verification/ELECTRIC_BELL_ACCEPTANCE.md`): each acceptance criterion of
Prompt 30 names the requirement that owns it, the tests that verify it and its
status, and the limitations are listed with it. The acceptance tests exercise
the complete reference configuration from the acoustic excitation to the
electrical load over several frequencies and loads, in the frequency domain
and in time, with every stage balance and join verified; the electrical load's
action on the resonance; and the transient's approach to the steady state with
a closed ledger. A criterion the evidence does not meet is not marked met; the
demonstration video alone meets no criterion.
*Verification:* `BellAcceptance.TheReferenceChainIsVerifiedAcrossFrequenciesAndLoads`, `-TheElectricalLoadActsBackOnTheResonance`, `-TheTransientReachesTheHarmonicSolutionWithAClosedLedger`.
