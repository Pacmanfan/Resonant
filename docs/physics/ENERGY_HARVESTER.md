# The Resonant Energy Harvester (REH-1)

**Status:** current (REQ-CHAT-20261128-114, RES-REH-001..008, ADR-000276). Milestone 33.
**Code:** `src/core/coupling/EnergyHarvester.{h,cpp}` (the device), `src/core/coupling/EnergyHarvesterWorkspace.{h,cpp}` (in the project)
**Tests:** `tests/core/test_energy_harvester.cpp`
**Audit:** `docs/architecture/ENERGY_HARVESTER_ARCHITECTURE.md`

A harvester device captures energy from an incident sound wave and delivers it to
an electrical load. The question it is built to answer is whether engineering the
collection, the structure, the material and the transducer together delivers more
useful energy from a defined environment than a conventional design. That needs a
defined environment, a defined boundary and models whose fidelity is stated. This
document defines them. The coupled solution is the next stage's
(REQ-CHAT-20261128-115).

## The device: nine stages

| Stage | Kinds | Held as | Computed by |
|---|---|---|---|
| 1 source | monopole, dipole, plane wave; harmonic, burst, sweep | the system's `source` and `medium` | `acoustics/SourceExcitation` |
| 2 collection | `baffle`, `housing`, `helmholtz` | `collector` | `coupling/AcousticLoading`; `manipulators/Helmholtz` with the cavity chain of `coupling/HandBell` |
| 3 structure | `none` | `structure` | — |
| 4 resonator | the layered cantilever | the system's `resonator` | `mechanics/PiezoelectricBeam`, `mechanics/ModalHarvester` |
| 5 material | `homogeneous` per layer | `architecture` | `mechanics/Laminate` |
| 6 transducer | one or two electroded layers, single, series or parallel | the system's `transducers`, `connection` | `mechanics/PiezoelectricMaterials` |
| 7 load | open, short, resistive, capacitive, resistive-capacitive | the system's `circuit` | `conversion/LoadCircuit` |
| 8 conditioning | `none`, `rectifier-storage` | the system's `circuit` | `conversion/LoadCircuit` (in time) |
| 9 boundary | inflow at the `aperture` or the `face` | `boundary` | `accounting/`, `conversion/ConversionStage` |

Stages 1, 4, 6, 7 and 8 are one `ElectricBellSystem`, so every Electric Bell model
solves them as they are (`docs/physics/ELECTRIC_BELL.md`). `harvesterStageJson`
gives one stage's JSON form. `withHarvesterStage` returns a device with one stage
replaced and the others kept; a stage the device cannot take is refused with the
reason. The JSON form is `resonant.energy-harvester`, version 1.

## REH-1, the reference device

A plane wave meets a rigid wall. A Helmholtz resonator opens in the wall, and the
Electric Bell's reference cantilever forms part of the resonator's cavity's back
wall. The cantilever drives a resistor.

| Stage | Value | Basis |
|---|---|---|
| source | plane progressive wave, 100 dB re 20 µPa (2 Pa rms, 2.83 Pa peak), normal incidence | assumed: an illustrative loud environment |
| drive | 224 Hz, the cantilever's short-circuit resonance | derived |
| medium | air at 20 °C: 1.204 kg/m³, 343.2 m/s, 101.325 kPa | literature |
| collection | neck 4 mm radius, 6 mm long, flush in the wall; cavity 30 mm radius | assumed (design) |
| | cavity 86.5 mm long: the lumped Helmholtz resonance at the drive | derived |
| resonator | 30 mm × 10 mm cantilever: brass 0.2 mm (100 GPa, 8500 kg/m³) under PZT-5A 0.2 mm (61 GPa, 7750 kg/m³); modal damping ratio 0.01 | geometry and damping assumed; constants literature |
| transducer | PZT-5A, d31 = −171 pC/N, ε33ᵀ/ε0 = 1700, full-length electrodes | literature (batches differ by 10-20 %) |
| load | 36 kΩ, matched to the capacitance at the drive | derived |
| boundary | inflow at the neck's mouth; efficiencies referred to the available power | assumed |

Every numeric parameter states its basis (`HarvesterDevice::sources`). None is
measured. REH-1 is a reference design, not a description of a built device.

What follows from the definition alone (`describeHarvester`):

| Quantity | Value |
|---|---|
| incident intensity, p_rms² / (ρc) | 9.68 mW/m² |
| wavelength | 1.53 m |
| aperture (the neck's mouth) | 50.3 mm², k a = 0.016 |
| incident power on the aperture (a reference) | 0.49 µW |
| available power, I λ²/2π | 3.6 mW |
| largest effective area, λ²/2π | 0.37 m², about 7400 times the mouth |
| Helmholtz resonance, lumped | 224.0 Hz |
| its Q: radiation, viscous, total | 373, 27, 25 |
| cavity size against the wavelength, k × max(2R, L) | 0.35 |
| the cantilever's volume compliance against the cavity's | 1.6 % |

The neck's viscous resistance dominates the resonator's losses. A wider neck
loses less in it but needs a larger cavity for the same tuning. Such trade-offs
are what later stages study.

## The incident field

At the aperture's centre, with the device absent:
- the pressure p;
- the particle velocity v = −∇p / (jωρ);
- the active intensity I = ½ Re(p v*) along the inward normal.

For a plane progressive harmonic wave p and v are in phase, v = p / (ρc), and

    I = p_rms² / (ρc).

The relation does not hold for standing waves, near fields or arbitrary fields.
The device reports p_rms² / (ρc) beside the active intensity, and calls it the
intensity only for a plane wave. Example: a dipole on the face's axis at distance
r has the active intensity A² cos²θ / (2ρc r²), but its pressure carries the near
field, |p|² = A² cos²θ (1 + 1/(kr)²) / r². At kr = 0.4 the plane-wave relation
overstates the intensity seven times. A test computes exactly that.

## The aperture and the available power

The aperture is the control volume's inflow surface:
- the neck's mouth (Helmholtz);
- the exposed face (baffle or housing).

**The physical aperture.** The incident power on its area, I × A, is a reference.
A resonant collector takes more than that.

**The available power.** For an aperture small against the wavelength (k a < 1),
reciprocity bounds the power. The aperture receives the blocked pressure p_b
(2p in a rigid wall, p over a housing) through its own radiation resistance
R_rad. That is ρck²/(2π) in a wall and ρck²/(4π) in free space, for the volume
velocity. No passive load takes more than

    P_avail = |p_b|² / (8 R_rad) = I λ²/2π (in a wall) or I λ²/4π (over a housing).

**The effective area.** λ²/2π, or λ²/4π, is the largest effective area. For
REH-1 it is 0.37 m², against a mouth of 50 mm². The test recovers the limit by
hand and from the Electric Bell's own blocked force and face radiation
resistance, as |F|² / (8 R).

**What it means.** A passive structure cannot raise the energy available. It can
only bring the absorbed share of it closer to this limit. Capture and overall
efficiencies referred to the available power are therefore bounded by one.
Ratios referred to I × A are not efficiencies, and the device says so.

## Fidelity

| Label | Claims |
|---|---|
| analytical | a closed form of the stated idealization |
| reduced-order | lumped or few-mode models; no field solved in space |
| homogenized | effective properties for an unresolved microstructure, within its scale separation |
| spatially resolved | the stage's fields solved in space |
| fully coupled | every domain resolved and every junction two-way |
| partially coupled | a junction one-way or prescribed, or a domain not resolved |
| experimental | measured |
| calibrated | parameters fitted to measurements (agreement with them is not a validation) |
| independently validated | agreement with measurements not used to calibrate |

REH-1's stages:
- **source:** analytical, prescribed;
- **collection:** reduced-order, two-way with the cantilever;
- **structure:** none;
- **resonator:** reduced-order, two-way with the transducer;
- **material:** analytical (homogeneous layers in closed form);
- **transducer:** reduced-order, two-way with the load;
- **load:** analytical (a linear network);
- **conditioning:** none.

Each stage lists what it leaves out. The device as a whole is partially coupled,
because its source is prescribed and no domain is resolved in space. It is
unvalidated against experiment: no measurement of REH-1 exists.

## The control volume

**Inside the boundary** (inflow at the aperture):
- the Helmholtz resonator, the cantilever, its transducer and the circuit.

**Energy enters** as the work of the blocked incident pressure on the air moving
in the mouth.

**Energy leaves** as:
- sound re-radiated by the mouth;
- heat in the neck's boundary layer, in the structure and in the circuit;
- energy in the load.

**Internal transfers.** The work of the cavity's pressure on the cantilever and
the transfer through the piezoelectric coupling are internal. They join stages
and are counted in no term of the whole.

**Outside the boundary:**
- the source's power and the wave that passes by (references);
- absorption on the way;
- reflections by other bodies;
- dielectric loss;
- the leads' resistance.

With the inflow at the face, the collector is outside: energy enters as the work
of the pressure on the cantilever's face. That is the Electric Bell's own
boundary.

## Devices in the project

The project's extension `energyHarvester` holds devices and their revisions.
- A revision names its parent and how it was derived.
- A kept revision is never overwritten.
- Results are not stored; they are recomputed from the definition.

## Limits of this stage

- The device is defined; its coupled response is the next stage's.
- One acoustic structure kind (`none`) and one layer architecture
  (`homogeneous`): metamaterials, focusing structures and architected layers are
  added by REQ-CHAT-20261128-116.
- One resonator per device; arrays are added by REQ-CHAT-20261128-117.
- The Helmholtz collector's chain is linear and rigidly clamped. The rectifier
  into storage needs the baffle or the housing collector.
