# The Resonant Energy Harvester (REH-1) — integrated wave-to-electrical conversion

**Owner of:** `RES-REH-001..008`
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
