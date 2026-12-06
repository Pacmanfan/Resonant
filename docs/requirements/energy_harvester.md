# The Resonant Energy Harvester (REH-1) — integrated wave-to-electrical conversion

**Owner of:** `RES-REH-001..045`
**Source:** REQ-CHAT-20261128-114 (Prompt 33, "Resonant Energy Harvester"; its stages are REQ-CHAT-20261128-115..122, which extend this document)
**Refines:** `electric_bell.md` (the source, the layered cantilever, the transducer, the load network and the ledger are its stages, RES-BELL-002..015, -024..028), `energy_conversion.md` RES-CONV-001 (stages and ledgers), `adaptive_systems.md` RES-ADS-023 (REH-1A's baseline), `resonance.md` RES-RSN-006 (the Helmholtz resonator)
**Decisions:** ADR-000276
**Documents:** `docs/architecture/ENERGY_HARVESTER_ARCHITECTURE.md` (audit, architecture map, capability matrix), `docs/physics/ENERGY_HARVESTER.md` (the device, REH-1, fidelity and the control volume)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

A harvester device captures energy from an incident sound wave and delivers it to
an electrical load. It is described as nine stages that can be replaced one at a
time, and it is solved by the models the application already has. It adds no
second acoustic, mechanical, piezoelectric or circuit model and no second ledger.

### RES-REH-001 — The audit before the device

Before the device is implemented, an architecture report states, from the code
and its tests:
- which existing services and data models the device reuses (the architecture
  map);
- a capability matrix with four categories: existing and reusable, existing but
  needing extension, missing and required, optional future capability;
- the names in the code that suggest more than is implemented.

The report is `docs/architecture/ENERGY_HARVESTER_ARCHITECTURE.md`. A later stage
that finds it wrong corrects it.
*Verification:* review; `EnergyHarvester.TheReferenceDeviceHasNineStagesAndSurvivesItsJsonForm` (the stages are the existing models').

### RES-REH-002 — A device of nine replaceable stages

A device is one definition, in SI units, of nine stages in the order energy
passes them:
1. the incident source and its medium (prescribed);
2. the collection: the resonator's face flush in a rigid baffle, over a small
   sealed housing, or behind a Helmholtz resonator whose neck opens in a rigid
   wall and whose cavity's back wall holds the cantilever;
3. an acoustic structure between the field and the collector (`none`);
4. the mechanical resonator (the layered cantilever);
5. the architecture of each resonator layer (`homogeneous`);
6. the piezoelectric transducer layers and their connection;
7. the electrical load;
8. power conditioning (`none`, or a diode bridge into a storage capacitor);
9. the measurement and accounting boundary.

The definition has one JSON form that it survives unchanged. Each stage has a
JSON form of its own. One stage is replaced without rebuilding the others, and
a replacement the device cannot take is refused with the reason while the
original stays as it was. Kinds that are not implemented are refused by name,
never approximated:
- an acoustic structure other than `none`;
- a layer architecture other than `homogeneous`;
- conditioning other than the rectifier into storage;
- a rectifier behind the Helmholtz resonator (its chain is solved with a linear
  load);
- a compliant support behind the Helmholtz resonator;
- a cantilever that does not fit in the cavity's back wall;
- a collector filled with another medium than the device's;
- an unflanged neck.
*Verification:* `EnergyHarvester.AStageIsReplacedWithoutRebuildingTheDevice`, `-WhatTheModelsCannotRepresentIsRefused`.

### RES-REH-003 — REH-1 and the basis of every value

The reference device REH-1 is defined:
- the environment: a plane progressive wave of 100 dB re 20 µPa (2 Pa rms) in air
  at 20 °C, at normal incidence on a rigid wall;
- the collector: a Helmholtz resonator, neck 4 mm in radius and 6 mm long, cavity
  30 mm in radius;
- the resonator: the Electric Bell's brass / PZT-5A unimorph cantilever in the
  cavity's back wall;
- the load: a resistor.

The drive is the cantilever's short-circuit resonance. The cavity's length puts
the lumped Helmholtz resonance there. The resistor is matched to the
transducer's capacitance at the drive.

Every numeric parameter of the device states its basis — assumed, literature,
measured or derived — and where the value comes from. Nothing of REH-1 is
measured, and nothing is presented as measured. Parameters are read and changed
by path, the collector's included. A change returns a new, validated device, and
the collector is always filled with the device's medium.
*Verification:* `EnergyHarvester.EveryParameterHasAStatedBasisAndNoneIsCalledMeasured`, `-TheHelmholtzCollectorIsTunedToTheCantileverAndCompact`.

### RES-REH-004 — The incident field, its intensity and its pressure

From the definition alone the device reports the incident field at the
aperture's centre, with the structure absent:
- the pressure amplitude, its RMS value and its level;
- the active intensity ½ Re(p v*) along the face's inward normal;
- p_rms² / (ρc).

The two agree for a plane progressive wave, and only then is the latter called
the intensity. For another source (a near monopole or dipole) the intensity is
the active one, and the device says that the plane-wave relation does not apply.
*Verification:* `EnergyHarvester.ThePlaneWaveRelationGivesTheIntensityOnlyForAPlaneWave` (100 dB gives 4 / (ρc) W/m²; a dipole at k r = 0.4 has p_rms² / (ρc) = (1 + 1/(k r)²) times its intensity).

### RES-REH-005 — The aperture and the power available to it

The device states its aperture (the neck's mouth, or the exposed face), the
aperture's physical area, its size against the wavelength, and the incident
power on that area as a reference.

For a compact aperture it also states the most power a passive receiver of that
aperture takes from the wave: |p_b|² / (8 R_rad), with R_rad the radiation
resistance of a simple source. That is I λ²/2π in a rigid wall and I λ²/4π over a
housing, and the corresponding effective area. A passive structure redistributes
energy and creates none, so no capture efficiency referred to this limit can
exceed one. For an aperture that is not compact (k a above 1) the limit is not
reported.
*Verification:* `EnergyHarvester.TheAperturesAvailablePowerIsTheSimpleSourcesAbsorptionLimit` (by hand, and from the Electric Bell's own load and radiation resistance of the face).

### RES-REH-006 — The fidelity of every stage and of the device

Results carry labels from one vocabulary, each with a statement of what it
claims: analytical, reduced-order, homogenized, spatially resolved, fully
coupled, partially coupled, experimental, calibrated, independently validated.

Each stage of a device states:
- its kind and the model that computes it;
- its label;
- its coupling with the next stage (prescribed, one-way, two-way, none);
- what it computes and what it leaves out.

The device as a whole is partially coupled while its source is prescribed or a
domain is not resolved in space. "Fully coupled" is used only when every domain
is resolved and every junction is two-way. A device without measurements is
reported as unvalidated against experiment.
*Verification:* `EnergyHarvester.FidelityLabelsSayWhatIsCalculatedAndNothingIsCalledValidated`.

### RES-REH-007 — The control volume before any efficiency

The boundary stage defines the control volume before an efficiency is computed.
- **Inflow surface.** The collector's aperture (the default), or the
  resonator's face with the collector outside.
- **Incident reference.** The capture and overall efficiencies are referred to
  one of two powers:
  - the available power of RES-REH-005: the ratios are bounded by one;
  - the incident power on the physical aperture: the ratios are not efficiencies
    and are not called so.
- **Interval.** The integration interval of a transient.

The device lists the energy pathways inside the boundary with their roles:
- one input and one useful output;
- stored, dissipated and outgoing terms;
- the internal transfers between stages, which no term of the whole counts
  twice.

It also lists the pathways outside the boundary: the source's power, the wave
that passes by, absorption on the way, reflections, and losses the models do not
contain.
*Verification:* `EnergyHarvester.TheControlVolumeIsDefinedBeforeAnyEfficiency`.

### RES-REH-008 — Devices and revisions in the project

A project holds harvester devices and revisions of them in its extension
`energyHarvester`, preserved through save and load. A revision records its
parent and how it was derived. A kept revision is never overwritten, and a
revision that names a parent that is not kept is refused. Damaged data is an
error, never an empty workspace.
*Verification:* `EnergyHarvester.AProjectKeepsItsDevicesAndRevisionsThroughSaveAndLoad`.

## The coupled device (stage 2; REQ-CHAT-20261128-115)

### RES-REH-009 — The coupled response, two-way, with every balance checked

A device is solved from the incident wave to the load in the frequency domain.
- **Behind a baffle or a housing** it is the Electric Bell's coupled chain,
  reduced-order or modal (RES-BELL-011..013).
- **Behind a Helmholtz resonator** the neck's air, the cavity and every
  cantilever in the cavity's back wall are one linear system:
  - each cantilever's swept volume loads the cavity, and the cavity's pressure
    drives every cantilever (two-way);
  - each cantilever's transducer drives its own load, and the voltage acts back.

The solution reports:
- the blocked pressure and the volume velocity at the aperture;
- the cavity's pressure and its gain over the incident pressure;
- each cantilever's tip displacement, velocity and acceleration, its voltage and
  current, its root strain and stress;
- every time-averaged power (the work at the aperture, the re-radiated, the
  neck's viscous loss, the work on the cantilevers, their damping, the
  piezoelectric transfer, the load and other electrical losses) and the stored
  energies.

The chain has four stages (the collector, the resonators, the transducer, the
load). Each stage's balance and each join compares terms computed from
different formulas, and the result is verified only when all close within
their tolerances.

The resonator's radiation and viscous resistances are taken at the solve's
frequency, or at its own resonance as the transient takes them. In the latter
case the solution is the hand bell's cavity chain's steady state.
*Verification:* `EnergyHarvesterResponse.BehindTheHelmholtzResonatorItIsTheCavityChainsSteadyState`, `-EveryStageBalancesAndEveryJoinHolds`.

### RES-REH-010 — Single tones, sweeps, bands and time-dependent excitation

The excitation can be:
- **a single tone:** the steady response at one frequency;
- **a frequency response** over a range (a swept steady response): the curves of
  the aperture's work, the cantilevers' input, the load's power, the tip
  deflection, the voltage, the cavity's gain and the capture efficiency;
- **a band of plane-wave noise:** a flat pressure spectral density between two
  frequencies with a stated total RMS pressure. Its average powers are the
  spectrum-weighted sums of the steady responses (the model is linear). Each line
  carries its share of the mean-square pressure. The band's intensity is that of
  a plane wave of the same RMS pressure. Only a plane wave makes such a band;
- **a waveform in time:** the source's own tone from rest, tone burst or sweep
  (RES-REH-014).
*Verification:* `EnergyHarvesterResponse.ABandOfNoiseDeliversTheSpectrumWeightedPower`.

### RES-REH-011 — Resonance characterization

The device reports:
- the undamped natural frequencies of its coupled system with the terminals
  shorted and open;
- beside them, the uncoupled resonances: the Helmholtz resonator with rigid walls
  and each cantilever alone;
- the frequencies where the load's power has its local maxima, refined between
  grid points, the largest of them, and the frequency of the largest tip
  deflection.

The frequency of the most useful power is found from the coupled response. It is
not assumed to be a natural frequency or the frequency of the largest
displacement. Open terminals stiffen the cantilevers and raise the coupled
modes: the electrical load changes the resonances it is attached to.
*Verification:* `EnergyHarvesterResponse.TheCollectorAndTheCantileverResonateTogetherNotAtTheirOwnFrequencies` (the product of the squared coupled frequencies is the uncoupled one's by hand).

### RES-REH-012 — Collection compared with the physical aperture

Every solution states:
- the incident intensity;
- the power available to its aperture, and the incident power on the aperture's
  physical area;
- the effective collection area of its useful output: the load's power over the
  incident intensity, an area to compare with the aperture's.

No passive device absorbs more than the available power, at any frequency and
with any load. The collector redistributes the wave's energy and creates none.
*Verification:* `EnergyHarvesterResponse.NoPassiveDesignTakesMoreThanTheAvailablePower`, `-TheHelmholtzCollectorDeliversMoreThanTheBareFaceAndTheRatiosSayOfWhat`.

### RES-REH-013 — Load matching

A resistive load (with the load capacitance kept) is swept at one frequency. The
sweep reports:
- for each resistor: the load's power, the cantilevers' input, the work at the
  aperture, the voltage and the conversion efficiency;
- the most powerful and the most efficient point;
- the optimum refined between the grid points;
- the weak-coupling estimate 1/(ωC_p) beside it for comparison;
- the conditions under which the optimum holds. It does not depend on the
  incident level (the power goes with its square), but it moves with the
  frequency, the collector's tuning and the cantilever's damping and coupling. An
  optimum at an end of the swept range is said to possibly lie outside it.

A rectifier has no steady sweep and is refused.
*Verification:* `EnergyHarvesterResponse.TheMostPowerfulLoadIsFoundAndItsValidityIsStated`.

### RES-REH-014 — In time

A device is solved in time from rest under the source's waveform.
- **Behind a Helmholtz resonator** it is the hand bell's cavity chain with one
  cantilever and a linear load. Its driving pressure is twice the incident wave
  at the mouth.
- **Behind a baffle or a housing** it is the Electric Bell's transient, with every
  load including the rectifier into storage.

The run reports:
- its time series: incident and cavity pressure, tip, voltage, load power;
- its energies over the run: the work at the aperture, re-radiated, viscous,
  structural, useful, other electrical, stored at the end;
- the balance's residual and the chain's report.

A tone switched on at t = 0 settles on the steady state. Several cantilevers in
one cavity are solved in the frequency domain only, and their transient is
refused.
*Verification:* `EnergyHarvesterResponse.InTimeTheDeviceSettlesOnItsSteadyStateAndKeepsItsLedger`.

### RES-REH-015 — Cantilevers coupled through one cavity

A device may hold further cantilevers in the Helmholtz cavity's back wall, each
with its own layers, transducer and load, in the device's medium. They are
coupled to each other and to the neck's air through the cavity's pressure, which
is modelled. They are not coupled structurally, and the device says so. Two
identical cantilevers keep the cantilever's own frequency in their antisymmetric
mode, which displaces no net volume.

The following are refused:
- further cantilevers outside a Helmholtz cavity;
- faces larger together than the back wall;
- a cantilever that does not fit;
- a rectifier or a compliant support among them.
*Verification:* `EnergyHarvesterResponse.TwoCantileversInOneCavityAreCoupledThroughItsAir`.

### RES-REH-016 — Ratios that say what they are ratios of

Every solution's ratios name their numerator, their denominator, their interval
and their boundary:
- **capture:** the cantilevers' input over the incident reference;
- **conversion:** the piezoelectric transfer over the cantilevers' input;
- **delivery:** the load's power over the transfer;
- **overall:** the load's power over the incident reference;
- **effective area:** an area, not an efficiency.

Capture × conversion × delivery = overall. Referred to the available power the
capture and overall ratios are efficiencies. Referred to the physical aperture
they are ratios, may exceed one, and are not called efficiencies. They are
unavailable, and the device says so, when the aperture's available power is not
known.
*Verification:* `EnergyHarvesterResponse.TheHelmholtzCollectorDeliversMoreThanTheBareFaceAndTheRatiosSayOfWhat`.

## Structures, architected layers and designs compared (stage 3; REQ-CHAT-20261128-116)

### RES-REH-017 — Acoustic structures in front of the collector

The structure stage places a plane-wave channel between the wall and the
collector. Its mouth opens flush in the wall, and the collector closes its end:
the Helmholtz neck opens in its end wall, or the cantilever's face closes it.

The kinds are two-ports of the existing acoustic models:
- `duct`: a uniform rigid channel;
- `horn`: conical, exponential or hyperbolic, Webster's equation, narrowing to
  the collector;
- `resonator-duct`: a channel loaded by Helmholtz side branches, a locally
  resonant acoustic metamaterial. When its cells' cavities differ it is graded;
- `layered`: fluid layers filling the channel, repeated.

**The aperture.** The channel's mouth is the device's aperture. It meets twice
the incident pressure and radiates as a baffled piston, so its available power
is |p_b|² / (8 Re Z_piston) at any size of a mouth that carries a plane wave.

**What is refused:**
- a structure wider than a plane wave allows at the frequency (k a above 1.84)
  is reported as outside the model;
- a collector that does not fit the channel's end;
- a structure in time;
- kinds that are not implemented (refused by name).
*Verification:* `HarvesterStructures.EachTwoPortIsTheAcousticModelsOwn` (the horn's two-port gives manipulators/Horn's throat impedance; the duct's and the horn's determinants are one), `-AStructureRefusesWhatItCannotRepresent`.

### RES-REH-018 — Energy through the structure

The structure stage of the chain balances three terms:
- the power entering at its mouth;
- the power leaving at its end;
- what it dissipates.

Each side branch's loss, ½ Re(1/Z_b) |p_b|², is computed at the branch from the
pressure there, so the balance is a check. A lossless duct or horn passes the
power on within rounding.

The chain then has six stages: the aperture, the structure, the Helmholtz
resonator (when there is one), the resonator, the transducer and the load. Every
join compares independently computed numbers.
*Verification:* `HarvesterStructures.TheSideBranchesLossesAreWhatTheStructureDoesNotPassOn`, `-EveryStageAndJoinBalancesThroughAStructure`.

### RES-REH-019 — A calculated effect, not an assumed one

Whether a structure raises the useful power is decided by the coupled solution,
never by the field it concentrates:
- a quarter-wave channel closed by the cantilever's face raises REH-1's useful
  power several times;
- a horn or a resonator duct in front of the Helmholtz resonator, without
  retuning, can lower it.

Each is reported against the same conventional reference, with the structure's
geometry and materials.
*Verification:* `HarvesterStructures.AQuarterWaveChannelMatchesTheFaceButAHornNeedsRetuning`.

### RES-REH-020 — Graded layers resolved through the thickness

A `graded` layer has two constituents whose volume fraction follows a power
law through the thickness, from the lower face to the upper. It is resolved as N
sublayers, each mixed at its mid-depth by a named method of matter/Mixing (Voigt,
Reuss, Hill, or the mean of the Hashin-Shtrikman-Walpole bounds). The density is
the exact volume average. This is an explicit discretization through the
thickness, not a homogenization: the section's bending stiffness converges as N
grows. The loss factor is stated with the layer, because no estimator gives it.
A transducer layer is homogeneous.
*Verification:* `HarvesterMaterials.AGradedLayerConvergesWithItsSublayersAndKeepsItsMass`.

### RES-REH-021 — Lattice layers homogenized, within scale separation

A `lattice` layer is a family of matter/Families at a stated relative density:
- its Young's modulus comes from the family's stiffness scaling law along the
  beam's axis;
- its density is the solid's times the relative density;
- its loss factor and Poisson ratio are stated.

It is labelled homogenized, with the law's validity and the scale-separation
condition (cells small against the layer's thickness and the beam's length).
The following are refused:
- cells larger than a fifth of the layer's thickness;
- a family without a stiffness law.
*Verification:* `HarvesterMaterials.ALatticeLayerIsHomogenizedByItsFamilysLawAndSaysSo`.

### RES-REH-022 — Conventional against engineered designs

A comparison takes designs under one incident wave in one medium; others are
refused. Each design is solved at its own power resonance in a stated range.

It reports, for each design:
- the available power, the incident power on the aperture, the absorbed and the
  mechanical power;
- the transferred and the load's power;
- the capture, conversion, delivery and overall efficiencies;
- the useful band at a stated fraction of the peak power, and the total band
  above it;
- the cantilevers' mass and the peak root stress;
- the useful energy over a stated interval;
- every stage's fidelity, the largest stage residual and whether the chain is
  verified.
*Verification:* `HarvesterComparison.DesignsAreComparedUnderOneWaveWithTheSameOutputs`.

### RES-REH-023 — Where a gain comes from

The load's power factors exactly into five ratios:
- availability: the aperture's available power;
- collection: absorbed over available;
- coupling: mechanical input over absorbed;
- conversion: transferred over mechanical input;
- delivery: load over transferred.

A design's gain over the baseline is the product of its factors' ratios to the
baseline's. The comparison names the factors that change by more than 10 % and
attributes nothing else. A gain is never assigned to a component the
decomposition does not isolate.
*Verification:* `HarvesterComparison.TheGainsFactorsMultiplyToTheGainAndNameTheirStage`.

## Energy accounting, bandwidth and arrays (stage 4; REQ-CHAT-20261128-117)

### RES-REH-024 — The device's ledger

A device's solution becomes an accounting ledger in the accounting framework,
with source kind `conversion.energy-harvester`. Its structure:
- **one source:** the incident sound's work at the control volume's inflow
  surface;
- **bodies:** each stage of the chain;
- **joins:** each one an internal transfer counted once;
- **losses:** every loss to the surroundings;
- **useful output:** into the load.

A steady state is a rate ledger. A run is an interval ledger over its duration,
with the stored energy at the end as a term. The source's power, the wave that
passes by and the available power are notes (references), never inputs.
*Verification:* `HarvesterAccounting.TheLedgerHasOneInputAndEveryTransferOnce`.

### RES-REH-025 — Efficiencies defined by their boundary

The device's efficiencies (RES-REH-016) are the prompt's, with their numerators
and denominators taken from the control volume:
- **capture:** the power entering the cantilevers over the incident reference;
- **conversion:** the piezoelectric transfer over the power entering the
  cantilevers;
- **overall:** the load's power over the incident reference;
- **delivery:** the load's power over the transfer, which joins the chain.

The incident reference is the boundary's: the aperture's available power (the
ratios are efficiencies, bounded by one), or the incident power on its physical
area (ratios that are not called efficiencies). A metric whose denominator is
unknown is unavailable, and the solution says so. No unlabelled percentage is
shown: energy, power, energy density and power density are separate
quantities, and so are instantaneous, time-averaged and interval values.
*Verification:* `EnergyHarvesterResponse.TheHelmholtzCollectorDeliversMoreThanTheBareFaceAndTheRatiosSayOfWhat`, `HarvesterAccounting.TheLedgerHasOneInputAndEveryTransferOnce`.

### RES-REH-026 — Conservation diagnostics

Every solution is checked for:
- **energy imbalance:** absolute and normalized against the input;
- **missing pathways:** a stage that declares a contribution it does not compute;
- **double counting:** one external input; the internal transfers are joins;
- **inconsistent intervals:** a run against the boundary's interval;
- **units:** every reported unit parses into SI dimensions;
- **negative dissipation:** beyond the solver's rounding;
- **numerical stability:** the linear solve's backward error, a run's balance.

Each check carries its value, its tolerance and where the tolerance comes
from:
- a steady state: the rounding of one scaled linear solve, 1e-6;
- a linear run: the fourth-order step error, 1e-6;
- a run with a rectifier: its switching resolved to one step, 1e-2.

No universal tolerance is imposed. A result that fails a check is reported as
not to be presented as a validated design result.
*Verification:* `HarvesterAccounting.AFailingCheckStopsTheResultBeingPresented` (a negative loss, a missing pathway, a transfer counted again, an interval that is not the run's).

### RES-REH-027 — The useful operating band

The useful band of a frequency response is the contiguous band around the
largest load power where the power is at least a stated fraction of it. It is
refined linearly between the grid points. The total measure of the swept range
above the threshold is reported beside it, so that two coupled modes are seen.

The band is never given without its threshold and its range. A band that
reaches an end of the range says so. Comparing designs' bands answers whether a
device is a narrowband resonant collector or whether its architecture has
widened its useful range.
*Verification:* `HarvesterAccounting.TheUsefulBandSaysItsThresholdAndTheTwoModesCount`, `HarvesterComparison.DesignsAreComparedUnderOneWaveWithTheSameOutputs`.

### RES-REH-028 — Arrays in one wall, coupled through their sound

Several devices may open their apertures in one rigid wall under one plane
wave: a linear or planar array, or positions of one's own. Each aperture is
compact, so the others' sound at its mouth is the half-space Green's function.
This gives the mutual radiation impedances j ω ρ e^{−jkd} / (2π d), whose real
part is ρck² sin(kd) / (2π kd). The apertures' volume velocities are solved
together, and each device then from the pressure at its own aperture.

The array reports:
- the total incident work, the re-radiated, absorbed, mechanical and useful
  power;
- each element's output and where it sits;
- the elements' minimum, maximum, mean and spread;
- the mass;
- the output of every element alone in the wall, and the interaction (the
  array's useful power over the sum alone).

Outputs are summed only because each device drives its own load; that is
stated. The array's own balance (the apertures' work against the joint
re-radiation and the devices' absorption) and each device's absorption from its
own terms are checks.
*Verification:* `HarvesterArrays.CloseAperturesShadowEachOtherAndDistantOnesDoNot`.

### RES-REH-029 — What an array cannot represent

The following are refused:
- elements outside one wall or under different waves;
- housing collectors (which stand in free space);
- acoustic structures in an array (their mouths are not compact);
- fewer than two elements, or two at one place.

Edge diffraction and electrical or structural coupling between devices are not
modelled, and the array says so.
*Verification:* `HarvesterArrays.AnArrayRefusesWhatItCannotRepresent`.

## Integrated design optimization (stage 5; REQ-CHAT-20261128-118)

### RES-REH-030 — The device in the optimization framework

The adapter `conversion.energy-harvester` (registered in
`coupling/OptimizationRegistry`) offers a project's device to the existing
engines: sweeps, sampling, simplex and gradient methods, differential evolution,
NSGA-II, Bayesian and robust runs.

**Design variables** are the device's parameters by path,
`harvester/<path>`:
- the collector (cavity, neck);
- the cantilever (length, width, layers' thicknesses and constants, damping,
  tip mass);
- the transducer's electrodes;
- the load;
- `harvester/material`, the transducer's tabulated ceramic, as a categorical
  choice.

The incident wave, the medium, the boundary, signs and a transducer's tabulated
constants are not design variables.

**Each candidate** is evaluated at its own power resonance in a stated range,
by the device's coupled solution.

**Quantities**, each its own:
- the load's power and the useful energy over a stated interval;
- the overall, capture and conversion efficiencies, and the absorbed and
  available power;
- the power resonance, the useful band and the band above its threshold;
- the cantilevers' mass and the power per mass;
- the collector's volume and the power density;
- the largest root stress and strain, tip deflection, voltage and current.

Nothing is folded into a score by the adapter. A weighted objective is the
problem's own, with its weights stated there.
*Verification:* `HarvesterOptimization.TheAdapterOffersTheDeviceAndItsFiguresOfMerit`.

### RES-REH-031 — Constraints that reject with the reason

**Stated limits.** A configuration may state:
- the largest root stress or strain, tip deflection, voltage or current;
- the smallest neck radius (a minimum feature) or layer thickness;
- the largest collector volume;
- the range the power resonance must lie in.

In mode `constrain` they become one hard constraint every candidate must hold.
In mode `report` every violating candidate is evaluated and flagged. They are
never relaxed silently. Each violation is named in the candidate's details.

**The model's validity** is always required: a cavity, neck and aperture small
against the wavelength, and plane waves in a structure. A candidate outside it
is not a prediction of the model and is rejected with the reason.
*Verification:* `HarvesterOptimization.AnInvalidCandidateIsRejectedWithTheReason`.

### RES-REH-032 — An optimum verified independently

**Reproducible.** An optimum the engine finds is reproducible: the same problem
gives the same optimum.

**Verified.** It is checked against a separate calculation, which agrees with
it: for the load, the direct load sweep with its refined optimum at the same
power resonance.

**Conflicting objectives.** These give a Pareto front of non-dominated designs,
not one point. Power against the cantilevers' mass is one: a longer cantilever
offers the cavity a larger face and weighs more.

**A prediction.** An optimized design is a prediction of the reduced-order
model, and every evaluation says so.
*Verification:* `HarvesterOptimization.TheOptimumIsFoundAndAnIndependentSweepAgrees`, `-PowerAndMassConflictOnAParetoFront`.

### RES-REH-033 — Robustness and sensitivity, not called robust at one point

**Sensitivity** to a parameter is the framework's local sensitivity on the
adapter's quantities.

**Robustness** is the framework's robust evaluation with uncertain parameters
bound by path (`harvester/<path>`):
- material properties;
- manufacturing tolerances;
- damping;
- the incident level (through a study of several levels);
- the load;
- the frequency of the source (as a range of operating frequencies).

It reports the mean, the spread and the worst case of each objective. A design
is called robust only from such an evaluation over a stated distribution or
range, never from its nominal point. Deterministic and robust optima are reported
as different results.
*Verification:* `HarvesterOptimization.ARobustEvaluationIsNotTheNominalOne`.

**A starting point.** The problem template `harvester.load-and-tuning`
(Optimization panel, and the Energy Harvester workspace from
REQ-CHAT-20261128-119) binds the load and, behind a Helmholtz resonator, the
cavity's length of the project's first device. Its objective is the load
power, scaled by the device's available power and stated in W. A project
without a device is told so.
*Verification:* `HarvesterOptimization.TheTemplateStartsFromTheProjectsDevice`.

## Visualization, the workspace and the interfaces (stage 6; REQ-CHAT-20261128-119)

### RES-REH-034 — One evaluation by name through every interface

Every evaluation of a device is one read-only operation by name
(`coupling/HarvesterOperations` `evaluateHarvester`):
- describe, parameters, stages;
- harmonic, transient, natural-frequencies, frequency-response, load-sweep,
  band;
- ledger, diagnostics, compare, array;
- scene, state.

The same entry point serves:
- `EnergyHarvesterService` (the catalog, the devices and revisions a project
  keeps, evaluations; storing a device and keeping a revision are undoable
  changes);
- the automation interface (`resonant.v1.harvester.EnergyHarvesterService`)
  and its MCP tools;
- the workspace;
- the demonstrations.

A device is named by id, by revision or inline, with parameter changes and
stage replacements applied to a copy.

Every result carries:
- the device and its revision;
- the fidelity of what computed it;
- the **configuration** (the request's settings);
- the definition that was evaluated.

So every result identifies the design revision and the simulation
configuration that made it.
*Verification:* `HarvesterOperations.EveryOperationOfTheCatalogRunsAndNamesItsRevision`.

### RES-REH-035 — Every domain from one state

`harvesterScene` gives the device's results as datasets of the visualization
engine (Milestone 28), grouped by domain on one frequency and one time axis.
Every harmonic dataset comes from **one** steady solution, so linked views show
one state:
- **device:** the cutaway through the aperture: the wall, the structure's
  channel, the neck, the cavity, the beam's layers, the electrode;
- **acoustic:**
  - on a plane in front of the wall: the pressure (the incident wave, its
    reflection, the aperture's re-radiation as a simple source of the
    solution's own volume velocity), the particle velocity and the
    time-averaged intensity;
  - the pressure along the normal (the standing wave);
  - the collector's state;
  - behind a structure: the pressure, the concentration and the power passed
    on along its channel;
  - behind a resonator duct: the unit cell's Bloch phase and attenuation;
- **mechanical:**
  - the deflection, velocity, strain, stress and strain energy along the beam;
  - its deformed geometry in the cutaway;
  - the mode shape and the coupled natural frequencies;
  - the architected layers' moduli;
- **piezoelectric:** the field, the electrode's potential, the strain's charge
  and the electric displacement;
- **electrical:** voltage, current and power against frequency and the load,
  and in time from rest;
- **energy:** the chain's stages, where the sound's work goes, the efficiency's
  factors, the load's energy over a run.

What a device does not have is absent, not drawn. Nothing is animated that was
not calculated.

Quantities of different domains computed separately agree on the one state:
- the velocity with the standing wave by hand;
- j omega times the electrode's free charge with the load current (2 %);
- the beam's strain energy with the solution's elastic energy (2 %);
- the destinations of the work with the work.
*Verification:* `HarvesterScene.EveryDomainIsTheDevicesOwnSolutionOnOneFrequency`,
`HarvesterScene.TheLinkedViewsReadOneStateAcrossTheDomains`.

### RES-REH-036 — The state at a selected instant

A selected phase of the steady state gives every domain's instantaneous value
Re(X e^{j phase}) from the one solution:
- the blocked pressure, the aperture's flow and the work rate on it;
- the cavity's pressure;
- the tip's deflection and velocity;
- the voltage, the current and the resistor's power.

Over a period, the instantaneous powers average to the solution's
time-averaged ones.

A selected time of a run gives the record's values there and the energy the
load has received. A time outside the run is refused.
*Verification:* `HarvesterScene.AnInstantIsEveryDomainAtOnePhaseOrTime`.

### RES-REH-037 — Presentation styles with physical encodings

Four styles: **engineering**, **analytical**, **material science** and
**cinematic**. They change how a dataset is drawn (palette, overlays,
background, emphasis, the deflection's scale), never what it is.

Every dataset of a harvester scene has, in every style:
- an encoding;
- its physical meaning (what a colour, a length, a width or a position
  stands for, and what zero is).

A dataset without a defined meaning is refused, not given a default colour
map. A magnified deflection is always stated with its factor.
*Verification:* `HarvesterScene.EveryStyleGivesEveryDatasetAPhysicalMeaning`.

### RES-REH-038 — The Energy Harvester workspace

One dock, **Energy Harvester** (`src/app/EnergyHarvesterPanel`, a Designer
form), guides the engineering process in nine sections:
1. **Device Architecture:** the stages with their models and fidelity, a
   stage replaced by its form, revisions kept with their parent and
   provenance.
2. **Acoustic Environment:** the source, the medium and the boundary, with
   what follows from them.
3. **Structure and Materials.**
4. **Transducer and Circuit.**

   Sections 2 to 4 hold the parameters of their stages, each with its basis.
   An edit is applied as one undoable change.
5. **Simulation:** the analysis, frequency, range, band level, duration and
   fidelity.
6. **Results:**
   - the result with its device, revision, fidelity and settings;
   - the chain's stages and joins;
   - the scene by domain with each dataset's encoding and meaning in the
     chosen style;
   - the instant at a selected phase across the domains;
   - **Show in Viewport:** the selected dataset drawn in the 3D view (below).
7. **Optimization:** adds the problem template `harvester.load-and-tuning` in
   the Optimization panel and shows each run's candidates in the order
   evaluated (the history). Runs, sensitivity and robustness stay in that
   panel.
8. **Validation:** the conservation diagnostics with their tolerances.
9. **Comparison:** the device against the project's other devices and
   revisions, with the gain's factors.

**In the viewport** (REQ-AUTO-20261206-004). Demo O narrated the standing
wave, the cutaway and the beam's deflection, but the workspace only listed the
scene's datasets: its recording showed the grey solids and nothing else. The
scene is evaluated with its values, and every dataset is registered in the
visualization workspace as `harvester/<id>`, in the device's frame (the frame
of the project's scene objects of the device). The dataset shown is drawn as
its style encodes it:
- planes and the cutaway's cells as colours;
- arrows as vectors;
- the beam's displacement (tens of micrometres on a 30 mm beam) as arrows
  magnified so that the longest is a quarter of the beam, at the instant it
  is largest. The factor and the instant are in the layer's name and in the
  panel's status ("arrows magnified 53.2 times, at the instant of the
  largest, omega t = 287 deg").

A series along the beam or against frequency is plotted in the panel, and
values at a few points are read in its table: neither is drawn, and showing
one says so. Every cell of the cutaway is a surface, which a colour map
draws. The electrode is drawn as the top tenth of its layer, since a colour
map refuses a line cell, and the whole cutaway was refused. The wall lies
beside each part at its radius, not across the cavity. A colour map hides
the workspace's earlier layers it covers: both lie across the same axis and
overlap with an area, as a later device's plane over an earlier one does.
The cutaway behind the wall does not cover the field in front of it. A
dataset shown again replaces its earlier layer.

The device is saved as a project artifact (the extension `energyHarvester`),
with its complete definition, the basis of its values and its revisions.
*Verification:* `EnergyHarvesterPanelTest.TheWorkflowRunsFromTheDeviceToItsComparison`,
`EnergyHarvesterPanelTest.TheSceneAndTheInstantReadOneStateInTheChosenStyle`,
`EnergyHarvesterPanelTest.TheScenesDatasetsAreDrawnInTheViewport` (every layer
shown drawn after a frame, the magnified arrows, a later plane replacing the
earlier), `HarvesterScene.TheLinkedViewsReadOneStateAcrossTheDomains` (the
cutaway's cells and its wall),
`EnergyHarvesterPanelTest.TheOptimizationProblemIsAddedInTheOptimizationPanel`.

## Experimental validation (stage 7; REQ-CHAT-20261128-120)

### RES-REH-039 — The device as a laboratory model

The laboratory model `acoustic.energy-harvester` (`coupling/HarvesterLaboratory`,
registered in `coupling/LaboratoryModels`) predicts a device's measurable outputs
over frequency from its coupled steady solution. The device is the project's (by
id or by revision) or inline, with the measured setup's changes by parameter
path (a load, the incident amplitude).

Outputs:
- the load's voltage, current and power;
- the tip's displacement, velocity and acceleration (an accelerometer);
- the cavity's pressure (a probe microphone);
- the incident pressure (the reference microphone);
- the terminals' electrical impedance, |V_oc / I_sc| of the linear device.

A temperature is refused with the reason: the model has no thermal state, and
the measurement records the temperature as an environmental condition.

Its parameters are the physical properties a measurement can inform: the modal
damping, the transducer's d31 and permittivity, the layers' moduli, and the
Helmholtz cavity's effective length (where the device has one). The setup's
values are the configuration's changes, never calibrated.
*Verification:* `HarvesterLaboratory.TheModelIsTheDevicesCoupledSolution`. The
outputs agree with the coupled solution, the acceleration is omega^2 times the
displacement, and the impedance is the load sweep's optimal resistor within 1 %
(a separate code path).

### RES-REH-040 — Measurements with their acquisition record

Measurements are imported with the laboratory's own importer:
- the original file is kept, with its SHA-256;
- the provenance is stated: measured, or synthetic (generated, never a
  physical measurement);
- the file's statements are kept in the acquisition record: instrument and
  acquisition method, sampling rate, calibration, units, uncertainty, sensor
  location, excitation, environment, time and frequency references.

A comparison with the model gives the residuals and a verdict that weighs both
uncertainties.

The example `examples/conversion/energy-harvester.resonant` holds REH-1 and two
**synthetic** voltage sweeps (`data/harvester-voltage-run1.csv` for
calibration, `run2` for validation), generated by the model with stated
parameters and noise and labelled synthetic in every line that states their
origin.
*Verification:* `HarvesterLaboratory.SyntheticMeasurementsAreComparedCalibratedValidatedAndApplied`.

### RES-REH-041 — Calibration, independent validation, applied as a new revision

- **Calibration.** Parameters are calibrated with the laboratory's workflow
  (their estimates, standard errors and identifiability).
- **Validation.** Validation uses data not used to calibrate. The same
  observations are refused as "not independent".
- **Applying a calibration.** It creates a new device and a kept revision. The
  revision names the calibration, the datasets and the method, and the basis
  of each estimated value becomes *derived* with its source. The original
  device and the measured files stay as they were. Applying is undoable.
*Verification:* as RES-REH-040. The synthetic generator's damping ratio
(0.013) and d31 (-160 pC/N) are recovered within three standard errors.

### RES-REH-042 — The status against experiment

`harvesterValidationStatus` reads the laboratory's records for a device: the
calibrations of the harvester model that name it, and their validations. It
reports, in this order:
- *validated against experiment*: an independent validation on measured data
  passed;
- *not consistent with experiment*: one on measured data did not pass;
- *validated against synthetic data only (not experimental): unvalidated
  against experiment*;
- *calibrated, not independently validated: unvalidated against experiment*;
- *unvalidated against experiment*.

Synthetic or simulated data never make a device validated against experiment.
The workspace's Validation section shows the status and the records.
*Verification:* as RES-REH-040, and
`EnergyHarvesterPanelTest.TheValidationSectionShowsTheStatusAgainstExperiment`.

## The reference study, the report and Demo O (stage 8; REQ-CHAT-20261128-121)

### RES-REH-043 — The REH-1 reference study

`runHarvesterStudy` (`coupling/HarvesterStudy`) runs *REH-1: Resonant Acoustic
Energy Harvester - Baseline and Optimization Study* from the device's
definition alone. It needs no project, so it runs from a clean application
state. Its parts:
1. the acoustic environment;
2. the conventional resonator (the Helmholtz collector and its cantilever);
3. the piezoelectric transducer;
4. the load (1 to 4 with every value's basis);
5. the complete ledger and the conservation diagnostics at the power
   resonance;
6. the frequency-response sweep;
7. a material architecture comparison (homogeneous, graded, lattice
   substrate);
8. an engineered-propagation comparison (the bare face, a quarter-wave
   channel, a locally resonant channel, REH-1);
9. an optimization run of the load, the collector's cavity and neck, and the
   cantilever's length and transducer thickness, by the optimization engine.
   The optimum is verified by a direct load sweep (a separate code path),
   placed against the lumped model's validity, and compared with the baseline;
10. local sensitivities at the baseline and at the optimum, and the optimum's
    robustness over Latin-hypercube samples of stated tolerances;
11. a validation-ready measurement configuration: the laboratory model, the
    sensors with the outputs they compare with, the excitation, the range,
    the parameters to calibrate, the data roles, and the status
    (unvalidated);
12. the report (RES-REH-044).

The run's id is a fingerprint of the definition and the options. The same
inputs give the same id and the same numbers.
*Verification:* `HarvesterStudy.TheReferenceStudyRunsAndIsReproducible`.

### RES-REH-044 — The engineering report and the exports

`harvesterStudyReport` writes the report in markdown or HTML. Its sections:
- device; geometry and material architecture;
- acoustic environment; the mechanical, piezoelectric and electrical models;
- solver configuration and fidelity; assumptions and exclusions;
- frequency response; electrical output and energy accounting;
- the two comparisons; optimization; sensitivity and uncertainty;
- validation status; limitations.

It separates calculated results, assumptions and observations, of which there
are none.

`harvesterStudyExport` gives the sweep, the comparisons and the ledger as
CSV, and the study as JSON. Every export names the device, its revision and
the study run.

The operation `reference-study` (`EnergyHarvesterService`) returns the study,
both reports and the exports.
*Verification:* `HarvesterStudy.TheReportAndTheExportsNameTheRevisionAndTheRun`.

### RES-REH-045 — Demo O, the Resonant Energy Harvester

Demo Studio's demonstration `demo-o-energy-harvester` tells the story in ten
scenes on the Energy Harvester workspace:
1. the energy source;
2. the conventional resonator;
3. engineered propagation;
4. architected matter;
5. mechanical resonance;
6. electromechanical conversion at a chosen instant;
7. the load;
8. the energy followed with its checks;
9. an optimization, its best candidate applied and compared with the kept
   baseline;
10. the reference study's report, and the status against experiment.

It runs on the example `examples/conversion/energy-harvester.resonant`, which
holds REH-1, its bare face, the quarter-wave channel and the graded substrate.
Its initial view frames the device from below the wall, where the neck, the
cavity, the cantilever and the load are: framing the whole scene put the
incident wave's plane in the picture and the wall in front of the device,
which no frame of its recording then showed (REQ-CHAT-20261205-002).

**What it shows** (REQ-AUTO-20261206-004). Each scene step draws the datasets
it names in the viewport (`harvester.scene` with `show`), and a camera cut
frames them (42 steps):
- **Scene 2:** the sound pressure in front of the wall and the device's
  cutaway behind it, side-on to the plane through the opening. The scene's
  solid wall, neck, cavity and cantilever are hidden first: the cutaway shows
  them in that plane.
- **Scene 3:** the quarter-wave channel's cutaway and its pressure, from
  further back.
- **Scene 4:** close on the cantilever's section, its layers through the
  thickness with the graded substrate.
- **Scene 5:** the beam's displacement as magnified arrows growing to the
  tip, the factor in the panel's status.

*Amended 2026-12-06 (REQ-AUTO-20261206-010):* each scene's view is set
before its line is spoken. A narrated step's line plays while the step runs,
and the unnarrated steps after it run once the line has ended. So the steps
that hide the solids and the scene's camera cut come before the narrated
scene step, and nothing changes the view between that step and the scene's
capture. In the recording before this, the standing wave's line played over
the grey cavity, and the standing wave was on screen for under a second.

Every number is computed in the run:
- the demonstration's steps (`run` with `what: harvester.analysis`,
  `harvester.scene`, `harvester.compare`, `harvester.check`,
  `harvester.study`; `show` with `panel: energy-harvester`, which also keeps
  a revision and adds the optimization problem, steps that calculate
  nothing) operate the workspace;
- an unverified steady state, a failed conservation check or a missing
  result fails its step;
- no number is written into a caption or the narration.

The captions say "simulation-based". The study's report and exports go into
the run folder with their SHA-256 in the run manifest, with Demo Studio's
deterministic execution, timeline, captures and video.
*Verification:* `EnergyHarvesterDemoTest.DemoORunsFromACleanStateAndWritesItsReport`,
`DemoCamera.DemonstrationOSetsEachScenesViewBeforeItsLine`,
`DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`,
`EnergyHarvesterPanelTest.TheScenesDatasetsAreDrawnInTheViewport`; the views
checked on 1920 x 1080 frames of its steps.

## Verification and completion (stage 9; REQ-CHAT-20261128-122)

### RES-REH-046 — REH-1 verified against independent values

The device is verified as an engineering system, not as a feature: every item of
the verification plan (the acoustic, mechanical and piezoelectric models, the
integrated chain, the optimization, the laboratory, the workspace and Demo O)
has a test that compares a computed number with a value worked out
independently - a closed form, the model's own stated equations, a second model
or a separate code path - and a test that only finds a non-empty result is not
counted. Beside the earlier tests of the stages:
- the transducer at open terminals gives V = theta x / C and at short-circuited
  terminals I = omega theta x; the power at the load is V^2 / 2R and Re(V I*) / 2;
- the coupling's energy share k^2 = theta^2 / (K C) moves the cantilever's
  resonance from sqrt(K/m) / 2 pi shorted to sqrt((K + theta^2/C)/m) / 2 pi open;
- the cantilever's Euler-Bernoulli frequency scales as 1/L^2 and the Helmholtz
  resonance as 1/sqrt(V);
- reversed poling reverses the voltage and nothing else;
- the structural loss is the damper's work c |v|^2 / 2 with c = 2 zeta sqrt(K m);
- the transient's settled power does not depend on the step asked for;
- a duct ended in its characteristic impedance reflects nothing, a rigid end
  admits nothing, and a lossless duct passes its power;
- a stated limit is enforced by an optimization run (the best candidate kept
  meets it, at a cost in power), not only reported;
- an edited device and its revision survive saving and reopening.
What is not verified is stated (`docs/physics/REH_1_VERIFICATION.md`).
*Verification:* `HarvesterVerification.*` (`tests/core/test_harvester_verification.cpp`), `EnergyHarvesterPanelTest.AnEditedDeviceAndItsRevisionSurviveSavingAndReopening`; `docs/physics/REH_1_VERIFICATION.md`.

### RES-REH-047 — Demo O's numbers checked

Demo O's test reads the reference study the run exported and checks it against
values computed in the test: the incident wave of 100 dB re 20 uPa is
p_rms = 2 Pa and, as a plane wave in air at 20 C, I = p_rms^2 / (rho c); every
check of the ledger passes and its residual is below 1e-12 W; the optimum the
engine kept delivers no more power than the independent sweep of the load at its
power resonance, and the agreement between the two is reported.
*Verification:* `EnergyHarvesterDemoTest.DemoORunsFromACleanStateAndWritesItsReport`.
