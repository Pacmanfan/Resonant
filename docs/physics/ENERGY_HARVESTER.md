# The Resonant Energy Harvester (REH-1)

**Status:** current (REQ-CHAT-20261128-114 to -121; RES-REH-001..045, ADR-000276). Milestone 33.
**Code:** `src/core/coupling/EnergyHarvester.{h,cpp}` (the device), `src/core/coupling/EnergyHarvesterWorkspace.{h,cpp}` (in the project)
**Tests:** `tests/core/test_energy_harvester.cpp`
**Audit:** `docs/architecture/ENERGY_HARVESTER_ARCHITECTURE.md`

A harvester device captures energy from an incident sound wave and delivers it to
an electrical load. The question it is built to answer is whether engineering the
collection, the structure, the material and the transducer together delivers more
useful energy from a defined environment than a conventional design. That needs a
defined environment, a defined boundary and models whose fidelity is stated. This
document defines them, and then the coupled response ("The coupled response").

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

## The coupled response (stage 2)

**Requirements:** RES-REH-009..016 (REQ-CHAT-20261128-115)
**Code:** `src/core/coupling/EnergyHarvesterResponse.{h,cpp}` (the device's solutions and studies), `src/core/coupling/CavityResonators.{h,cpp}` (the Helmholtz cavity with cantilevers in its back wall)
**Tests:** `tests/core/test_energy_harvester_response.cpp`

### Two collectors, one chain

- **Behind a baffle or a housing** the device is the Electric Bell's chain (`solveBellHarmonic`, `solveBellTransient`).
- **Behind a Helmholtz resonator** the neck's air, the cavity and every cantilever
  in its back wall are one linear system:

      (−ω² M + jω (R_rad + R_visc) + 1/C) X + Σ (a_i / C) q_i = p_b
      (a_i / C) X + Σ_j (a_i a_j / C) q_j + (−ω² m_i + jω c_i + k_i) q_i + θ_i V_i = 0
      −jω θ_i q_i + (jω E_i + A_i) V_i = 0

The terms:
- X is the volume through the neck into the cavity;
- q_i is cantilever i's tip deflection into the cavity;
- a_i = 3/8 L_i b_i is its displaced volume per unit tip deflection;
- p_b = 2 p_i is the blocked pressure at the mouth in the rigid wall.

The cavity's pressure p_c = (X + Σ a_i q_i) / C acts on every cantilever. Their
swept volume acts back on the cavity, which makes the coupling two-way.

**Resistances.**
- **At the solve's frequency** (the default): R_rad = ρck²/2π and the neck's
  boundary-layer resistance at that frequency.
- **At the resonator's own resonance**: as the transient takes them. With one
  cantilever the solution is then the hand bell's cavity chain steady state
  (`cavityChainHarmonic`), equal to 1e-9.

### What is checked

| Stage | Input | Output | Other |
|---|---|---|---|
| Helmholtz resonator | ½ Re(p_b U*) at the mouth | ½ Re(p_c U*) at the neck's inner end | re-radiated ½ R_rad \|U\|², viscous ½ R_visc \|U\|² |
| resonators | Σ ½ Re(−a_i p_c v_i*) | Σ ½ Re(θ_i V_i v_i*) | damping Σ ½ c_i \|v_i\|² |
| transducer | the piezoelectric transfer | ½ Re(V I*), I the current into the load network | |
| electrical load | ½ Re(V I*) | ½ A_u \|V\|² | other loss ½ A_o \|V\|² |

Each stage's terms come from different formulas, so its balance is a check, and
each join compares two independently computed numbers. The cavity's continuity
(the neck's inner-end power against the work on the faces) is the first join.
Over frequencies 200-260 Hz and every collector, every stage and join closes
within 1e-9.

### REH-1's response

| Quantity | Value |
|---|---|
| coupled natural frequencies, shorted | 210.3 Hz, 238.8 Hz |
| coupled natural frequencies, open | 212.6 Hz, 241.6 Hz |
| uncoupled: Helmholtz (rigid walls), cantilever (short, open) | 224.0 Hz; 224.2 Hz, 229.3 Hz |
| load's power peaks | 212.1 Hz, 239.4 Hz |
| at 212.1 Hz: load power | 0.14 mW |
| at 224 Hz (the cantilever's own resonance): load power | 0.045 mW |
| at 224 Hz: aperture work, re-radiated, viscous | 101 µW, 1.2 µW, 15.8 µW |
| at 224 Hz: into the cantilever, its damping, transferred, in the load | 84 µW, 39 µW, 45 µW, 45 µW |
| available power at 224 Hz | 3.6 mW |
| the same cantilever flush in the wall at 224 Hz: load power | 5.8 µW |

The air in the cavity couples the neck's air and the cantilever. Tuned to each
other, the two resonances split into two coupled modes, about 6 % below and
above. The most useful power is at the lower coupled mode, not at either
resonance alone. Behind the resonator the cantilever delivers several times
more than flush in the wall. Yet the device absorbs only a few percent of the
available power: the neck's viscous loss is comparable with what the cantilever
takes, and the tuning that equals the two resonances is not the one that matches
the collector to the cantilever. Later stages compare designs and optimize them.

**The product of the squared coupled frequencies.** For the undamped pair it is
that of the uncoupled ones, ω₁² ω₂² = ω_H² k/m, with ω_H² = 1/(MC) and k the
cantilever's own short-circuit stiffness. A test computes it by hand.

### Cantilevers in one cavity

Further cantilevers in the back wall share the cavity's pressure. Each has its
own load, and the air couples them to each other and to the neck. Two identical
cantilevers have three coupled modes. One of them, the antisymmetric motion,
displaces no net volume. It keeps the cantilever's own frequency exactly, which
a test checks.

Not modelled:
- structural coupling between the cantilevers;
- their position in the wall (the cavity is lumped);
- a common load for several of them.

### Load matching

Over resistors at one frequency the load's power has an interior maximum. The
optimum is refined by golden section between the grid points. For REH-1 at
212 Hz it lies at 36 kΩ, close to 1/(ωC_p) because the coupling is weak.

The optimum does not depend on the incident level, since the model is linear
and the power goes with the square of the level. It moves with the frequency,
the collector's tuning and the cantilever's damping and coupling, which the
sweep states with it.

### Bands of noise

A band of plane-wave noise has a flat pressure spectral density S = p_rms² / Δf
between its edges. Each spectral line of width df has the peak amplitude
√(2 S df). The device is linear, so its average powers are the trapezoid sums
of the steady responses weighted by the spectrum, and so is the available power.

For REH-1, 2 Pa RMS spread over 150-300 Hz delivers 23 µW. The capture
efficiency is 1 % and the overall efficiency 0.6 %. The same RMS pressure as one
tone at the power resonance delivers 0.14 mW. The device is a narrowband
collector.

### In time

From rest, the source's tone switched on at t = 0:
- **behind the Helmholtz resonator**, the cavity chain in time (fourth-order
  Runge-Kutta, energies carried along), driven by twice the incident wave at the
  mouth;
- **behind a baffle or a housing**, the bell's transient, with the rectifier into
  storage included.

REH-1 settles within a few tenths of a second (Q about 25). Over the last 0.2 s
of a 1 s run the load's average power is the steady one within 0.1 %, and the
run's balance closes to 1e-12 J.

Several cantilevers in one cavity are solved in the frequency domain only.

### Limits of this stage

- Reduced-order throughout: the lumped Helmholtz resonator (small against the
  wavelength), the cantilevers' first mode, rigid roots, linear loads behind the
  cavity.
- The incident wave is prescribed; the aperture's re-radiation is its only action
  back on the field.
- The resistances at the resonator's own resonance in time (narrow band).

## Structures, architected layers and designs compared (stage 3)

**Requirements:** RES-REH-017..023 (REQ-CHAT-20261128-116)
**Code:**
- `src/core/coupling/HarvesterStructures.{h,cpp}` (structures as plane-wave two-ports);
- `src/core/coupling/HarvesterMaterials.{h,cpp}` (graded and lattice layers);
- `src/core/coupling/HarvesterComparison.{h,cpp}` (designs compared, the gain's factors, the useful band).

**Tests:** `tests/core/test_harvester_designs.cpp`

### Structures as two-ports

The structure is a channel from a mouth in the wall to the collector. Each
element relates its two ends by [p, U]_in = T [p, U]_out, where U is the volume
velocity towards the collector:

| Kind | Two-port | Fidelity |
|---|---|---|
| `duct` | a layer of the medium (acoustics/LayeredAcoustics) on the channel's area | analytical (plane waves) |
| `layered` | fluid layers on the channel's area, repeated | analytical (normal incidence) |
| `horn` | Webster's equation integrated from the mouth to the throat for two mouth states, inverted | reduced-order (one-parameter wave) |
| `resonator-duct` | manipulators/ResonatorDuct's cell: half a segment, the side branch's shunt, half a segment | reduced-order (lumped branches) |

**The aperture.** The channel's mouth meets the blocked pressure p_b = 2p_i and
radiates through the baffled piston's impedance Z_r. Closing the channel with
the collector's input impedance Z_t gives

    U_t = p_b / (T11 Z_t + T12 + Z_r (T21 Z_t + T22)),  p_t = Z_t U_t,  [p_a, U_a] = T [p_t, U_t].

The collector's input impedance Z_t is:
- the Helmholtz resonator's with its cantilevers and no free-field radiation, at
  the neck's mouth in the channel's end wall;
- or the cantilever's face, (−ω²m + jωc + k + jωθ²/(jωE + A)) / (jω a²).

**Checks.** The horn's two-port, closed by the piston at its mouth, gives
manipulators/Horn's own throat impedance. The duct's two-port is cos kL,
jZ_c sin kL, j sin kL / Z_c by hand. Both conserve the flux.

### Energy through a structure

| Stage | Input | Output | Other |
|---|---|---|---|
| aperture | ½ Re(p_b U_a*) | ½ Re(p_a U_a*) | re-radiated ½ Re(Z_r) \|U_a\|² |
| structure | the flux at its mouth | ½ Re(p_t U_t*) | each side branch ½ Re(1/Z_b) \|p_b,i\|² |
| Helmholtz resonator | ½ Re(p_t U*) from its own state | into the cavity | viscous |
| resonator, transducer, load | as without a structure | | |

### What the structures do for REH-1

All values are at each design's power resonance, under REH-1's 100 dB wave:

| Design | Power resonance | Load power | Absorbed / available |
|---|---|---|---|
| A: REH-1, the Helmholtz resonator tuned to the cantilever | 212.1 Hz | 0.14 mW | 13 % |
| the bare face flush in the wall | 226.8 Hz | 7.8 µW | 0.4 % |
| the face closing a quarter-wave channel, 20 mm radius, 0.38 m | 206.9 Hz | 1.2 mW | 51 % |
| A with an exponential horn in front, 0.1 m mouth, not retuned | 160 Hz | 0.08 mW | 21 % |
| A with a resonator duct in front, four cells, not retuned | 161 Hz | 0.10 mW | 26 % |

**The quarter-wave channel.** Closed by the cantilever's face, it is a
resonant collector without a viscous neck. It brings the absorbed power to half
of what its mouth can take, and its load receives eight times REH-1's.

**The horn and the resonator duct.** In front of the tuned Helmholtz resonator
they add mass to the neck's air, and the pair resonates elsewhere. They absorb
more of the wave but lose most of it in the neck's boundary layer: the field
they concentrate does not reach the cantilever. A design with a structure has to
be tuned with it, and the optimization of a later stage does that.

### Architected layers

**Graded layers.** V_upper(s) = sⁿ is resolved as N sublayers. Each is mixed at
its mid-depth by a named method of matter/Mixing (Voigt, Reuss, Hill, or the
Walpole bounds' mean), and its density is the exact volume average. The section's
bending stiffness converges at second order in 1/N. The sublayers' mass is the
midpoint rule of the density's integral, (2700 + 5800 (1/3 − 1/(12N²))) t for
the test's aluminium-to-brass grading, by hand. This is an explicit
discretization through the thickness: nothing is homogenized across it.

**Lattice layers.** A matter family at a relative density ρ̄. Its modulus comes
from the family's stiffness law along the beam (octet truss E*/E_s = ρ̄/9,
Deshpande, Fleck and Ashby). Its density is ρ̄ ρ_s. It is labelled homogenized,
with scale separation as its validity: the cells must be small against the
layer's thickness (at most a fifth) and the beam's length. A family without a
stiffness law (the tetrahedral lattice, bending-dominated) is refused.

A softer or lighter substrate moves the cantilever's resonance. Behind a
Helmholtz resonator tuned to the homogeneous cantilever it detunes the pair, and
the comparison shows the loss. An architected resonator is compared after
retuning, which the optimization stage does.

### Designs compared

Each design is solved at its own power resonance, under the same wave. The
load's power factors exactly:

    P_load = P_avail × (P_abs / P_avail) × (P_mech / P_abs) × (P_transf / P_mech) × (P_load / P_transf)

The five factors are availability, collection, coupling, conversion and
delivery. A design's gain over the baseline is the product of its factors'
ratios to the baseline's. The comparison names the factors that change by more
than 10 % and no others.

For the quarter-wave design against REH-1 the gain is about ×8.6, from
collection (×3.8) and coupling (×2.1). Conversion and delivery do not change,
since it is the same cantilever and load. The bare face loses by collection.

**The useful band** is the contiguous band around the peak where the load's
power is at least a stated fraction of it, refined linearly between the grid
points. The total band above the threshold is given beside it, which matters
for the two coupled modes. At half the peak:
- REH-1's band is 10.3 Hz around 212 Hz, and the total above the threshold 19 Hz;
- the quarter-wave design's is 3.7 Hz.

The quarter-wave design is stronger but narrower.

### Limits of this stage

- Plane waves in the channel. A structure wider than k a = 1.84 is reported
  outside the model.
- The structure's walls are rigid and lossless, apart from the side branches'
  viscous loss and the layers' stated attenuation.
- A structure is solved in the frequency domain only.
- The mass is the cantilevers'; the walls of the collector and the structure are
  not counted.
- Layers are uniform along the beam: grading is through the thickness only.

## Energy accounting, bandwidth and arrays (stage 4)

**Requirements:** RES-REH-024..029 (REQ-CHAT-20261128-117)
**Code:** `src/core/coupling/HarvesterAccounting.{h,cpp}` (the ledger, the diagnostics), `src/core/coupling/HarvesterComparison.{h,cpp}` (`harvesterBandwidth`), `src/core/coupling/HarvesterArrays.{h,cpp}` (arrays in one wall)
**Tests:** `tests/core/test_harvester_accounting.cpp`

### The ledger

The device's chain becomes the accounting framework's ledger
(`conversion::chainLedger`):
- one source, the incident sound's work at the inflow surface;
- each stage a body; each join an internal transfer, counted once;
- the losses to the surroundings;
- the useful output into the load.

A steady state gives a rate ledger, a run an interval ledger. The source's
power, the wave that passes by and the available power are notes, not inputs.

### Efficiencies and their denominators

| Metric | Numerator | Denominator | Bounded by one |
|---|---|---|---|
| capture | work on the cantilevers' faces | the available power (or I × the physical aperture) | yes (no: a ratio) |
| conversion | the piezoelectric transfer | work on the cantilevers' faces | yes |
| delivery | power in the load resistors | the piezoelectric transfer | yes |
| overall | power in the load resistors | the available power (or I × the physical aperture) | yes (no: a ratio) |
| effective area | power in the load resistors | the intensity | an area, m² |

capture × conversion × delivery = overall. With an aperture that is not compact
the available power is unknown, and so are capture and overall, which the
solution says.

### Conservation diagnostics

| Check | Fails when | Tolerance and its basis |
|---|---|---|
| energy imbalance | \|input − outputs − losses − stored change − useful\| / input exceeds the tolerance | steady: 1e-6 (one scaled linear solve, met to about 1e-12); linear run: 1e-6 (fourth-order steps); rectifier: 1e-2 (switching resolved to one step) |
| stage joins | a join's two independently computed numbers differ | the chain's tolerances |
| missing pathways | a stage declares a contribution it does not compute | a warning: the result cannot be verified |
| double counting | more than one external input | exactly one |
| inconsistent interval | a run's duration differs from the boundary's interval | |
| units | a reported unit does not parse into SI dimensions | foundation/Dimensions |
| negative dissipation | a loss below −tolerance × input | |
| numerical stability | the backward error exceeds 1e-10, or a run's balance its tolerance | |

A result with any check not passing is reported as one that must not be
presented as a validated design result. The test breaks each check on purpose:
a negative loss, a missing pathway, a transfer counted again as an input, and a
run shorter than the boundary's interval.

### The useful band

The band is the contiguous range around the largest load power where the power
is at least a stated fraction of it. The total of the range above that
threshold is given beside it. For REH-1, the two coupled modes:

| Threshold | Contiguous band | Total above it |
|---|---|---|
| ½ of the peak | 10.3 Hz around 212 Hz | 19 Hz |
| ⅒ of the peak | wider, and it takes in the second mode | |

### Arrays in one wall

N compact apertures in one rigid wall. Each radiates as a simple source into the
half-space, so the pressure aperture j makes at aperture i is
Z_ij U_j with

    Z_ii = ρck² / 2π,   Z_ij = jωρ e^{−jk d_ij} / (2π d_ij),   Re Z_ij = ρck² sin(k d_ij) / (2π k d_ij).

Every device has an input impedance Z_dev at its aperture: the Helmholtz
resonator with its cantilevers and no free-field radiation, or the face's
lumped cantilever. The volume velocities solve

    Σ_j (δ_ij Z_dev,i + Z_ij) U_j = p_b,i

and each device is then solved from Z_dev,i U_i, the pressure at its aperture.

**Checks.**
- The apertures' work equals ½ Uᴴ Re(Z) U plus Σ ½ Re(Z_dev,i) |U_i|², an
  identity of the symmetric radiation matrix.
- Each device's absorption equals its own viscous, structural and electrical
  losses, computed from its state.
- Alone in the wall, an element is the single device.

**REH-1 in pairs and grids at 212 Hz** (λ = 1.62 m):

| Layout | Useful power over the same elements alone |
|---|---|
| two, 2 cm apart | 0.79 |
| two, 10 cm apart | 0.93 |
| two, 3.2 m apart | 1.00 |
| 3 × 3, 10 cm apart | 0.57 |

Closely spaced apertures draw on the same incident energy: the effective areas
of resonant absorbers, of the order of λ²/2π, overlap. A dense array therefore
delivers less than its elements alone, and the sum of independent outputs would
overstate it. Several wavelengths apart they become independent.

**Not modelled:**
- apertures that are not compact;
- acoustic structures in an array;
- edge diffraction;
- electrical or structural coupling between devices: each drives its own load,
  and the outputs are summed.

## Optimization and robustness (stage 5)

**Requirements:** RES-REH-030..033 (REQ-CHAT-20261128-118), RES-OPT-016 (amended)
**Code:**
- `src/core/coupling/HarvesterOptimization.{h,cpp}` (the adapter `conversion.energy-harvester`, registered in `coupling/OptimizationRegistry`);
- `src/core/optimization/Engine.cpp` (relative tolerances of bindings outside the design).

**Tests:** `tests/core/test_harvester_optimization.cpp`

### What a candidate is

A candidate is a copy of the project's device with its design variables bound
by path (`harvester/<path>`). It is evaluated at its own power resonance in the
stated range: the frequency response finds the peak, and the coupled solution is
solved there. Its quantities are listed in RES-REH-030; each is a quantity of its
own, and the problem combines them only as it states.

### Constraints

- **The model's validity**, always required:
  - k × max(2R, L) of the cavity ≤ 0.5;
  - k L_eff of the neck ≤ 0.5;
  - neck radius ≤ 0.4 cavity radius (Ingard's inner correction);
  - a compact aperture;
  - plane waves in a structure.

  A candidate outside these is not a prediction of the lumped model: it is
  rejected, and the reason is in its details. Unconstrained, REH-1's power
  optimizer would lengthen the cavity to 0.35 m (k L ≈ 1.5), where the lumped
  resonator no longer holds.
- **Stated limits**:
  - stress, strain, tip deflection, voltage, current;
  - the minimum neck radius and layer thickness;
  - the largest collector volume;
  - the range of the power resonance.

  They form one hard constraint in mode `constrain`, or are flagged in mode
  `report`. Each violation is named.

### Verification of an optimum

- **The load.** The engine's optimal load at the device's power resonance
  agrees within 5 % with the refined optimum of a direct load sweep at that
  frequency (`harvesterLoadSweep`), a separate code path. The run is
  reproducible.
- **Power and mass.** These conflict through the cantilever's length (a larger
  face, more mass). NSGA-II gives a front on which heavier designs deliver more.

### The template

`harvester.load-and-tuning` starts a problem on the project's first device:
- the variables are the load resistance and, behind a Helmholtz resonator,
  the cavity's length (each within a quarter to four times its value);
- the objective is the most load power at the device's power resonance, in
  0.7 to 1.3 times the source's frequency, scaled by the available power;
- the algorithm is Nelder-Mead.

For REH-1 it confirms the design: REH-1 is already tuned and matched, and the
optimum is within 0.2 % of its power. The reference study
(REQ-CHAT-20261128-121) adds the neck and the beam and finds more.

### Robustness

Uncertain parameters use the framework's robust settings (uniform or normal,
absolute or relative, with their source), with Latin-hypercube samples common to
all designs. REH-1 with its damping ratio uncertain by ±50 % and PZT-5A's
modulus by ±10 % (the catalog's batch spread):
- the nominal design's power is one value inside the samples' spread;
- the report gives the mean, the standard deviation and the extremes.

A design is called robust only from such a report.

**A defect found and fixed.** A relative tolerance of a parameter outside the
problem's design space (here the damping ratio and the modulus, when only the
cavity and the load are designed) used a value of zero. Every such sample was
silently the nominal design. The engine now takes the parameter's present value,
and the test fails without the fix.

## Visualization, the instant and the workspace (stage 6)

**Requirements:** RES-REH-034..038 (REQ-CHAT-20261128-119)
**Code:**
- `src/core/coupling/HarvesterOperations.{h,cpp}` (every evaluation by name);
- `src/core/coupling/HarvesterVisualization.{h,cpp}` (the scene, the styles, the instant);
- `src/core/coupling/HarvesterStructures.{h,cpp}` (`structureStations`);
- `src/core/services/HarvesterServices.cpp`;
- `proto/resonant/v1/harvester/energy_harvester_service.proto`;
- `src/app/EnergyHarvesterPanel`, `src/app/EnergyHarvesterController`.

**Tests:**
- `tests/core/test_harvester_operations.cpp`;
- `tests/core/test_harvester_scene.cpp`;
- `tests/app/test_energy_harvester_panel.cpp`;
- `python/tests/test_energy_harvester_api.py`.

### One state in every view

A scene is computed at one frequency: the device's power resonance in the
range, or the one asked for. Every harmonic dataset is a part of the one
steady solution there. The curves against frequency and load, and the records
in time, come from the frequency response, the load sweep and the run of the
same device. Nothing is drawn that the device does not compute.

| Domain | Datasets | How |
|---|---|---|
| device | the cutaway | the definition's radii, lengths and thicknesses in the plane through the aperture along the beam |
| acoustic | pressure, particle velocity, intensity on a plane in front of the wall | the incident wave with its reflection (bellPressureField), the aperture's re-radiation as a simple source of the solution's volume velocity; v = -grad p / (j omega rho): the incident part's gradient by second-order differences on and across the plane, the simple source's analytically; I = 1/2 Re(p v*) |
| acoustic | the pressure along the normal | the standing wave 2 p_i cos(k d) with the simple source |
| acoustic | along a structure's channel: pressure, concentration, power passed on | the channel's own two-ports from the collector's input back to the mouth (`structureStations`) |
| acoustic | a resonator duct's unit cell | the Bloch phase and attenuation per cell (`resonatorDuctBloch`) |
| mechanical | deflection, velocity, strain, stress, strain energy along the beam; the deformed beam in the cutaway; the mode shape; the coupled natural frequencies; the architected layers' moduli | the lumped model's static shape scaled by the solution's tip deflection (`bellBeamProfile`); stress = the transducer layer's modulus times its strain; strain energy 1/4 EI abs(kappa)^2 |
| piezoelectric | field, the electrode's potential, the strain's charge, the electric displacement | the bending-layer reduction; D3 = the strain's charge + eps33 E3, the electrode's free charge per area |
| electrical | voltage, current, power against frequency; power and voltage against the load; voltage, current, power in time | the frequency response, the load sweep, the run |
| energy | the chain's stages; where the work goes; the efficiency's factors; the load's energy over a run | the chain, the steady state's powers, the record integrated |

The datasets agree with each other on the one state (REH-1 at its power
resonance, `HarvesterScene.TheLinkedViewsReadOneStateAcrossTheDomains`):
- **The standing wave.** The pressure along the normal, minus the simple
  source, is 2 p_i cos(k d) within 1e-4 of 2 p_i.
- **The particle velocity at the plane's edge.** With the simple source
  removed, it is 2 p_i sin(k d) / (rho c) within 2e-3 (the differences'
  error, (k h)^2 / 6), and nothing lateral.
- **The load current.** j omega times the electrode's free charge (the
  electric displacement integrated over the electrode) is the load current
  within 2 %.
- **The elastic energy.** The strain energy integrated along the beam is the
  solution's elastic energy within 2 %.
- **The work at the aperture.** Re-radiation, the neck's viscous loss, the
  structure, the structural damping, the other electrical losses and the load
  add up to it.

### The instant

At a phase omega t of the steady state, each quantity is Re(X e^{j omega t})
of the solution:
- the blocked pressure, the aperture's flow and the work rate on it;
- the cavity's pressure;
- the tip's deflection and velocity;
- the voltage, the current and the resistor's power v^2 / R.

Their average over a period is the solution's time-averaged power to 1e-9.

A run's instant is its record at that time, with the energy the load has
received. The record's integral agrees with the run's own useful energy within
2 %.

### Styles

The four styles (engineering, analytical, material science, cinematic) share
one table of physical meanings: what a colour, an arrow's length, a width or
a position stands for in each dataset, and what zero is. A style gives each
kind (diverging, sequential, arrows, deformation, line, bars, categories,
flow) its palette and overlays. A coloured kind is drawn with a built-in colour
map of the visualization engine of the matching kind (`visualization/ColorMap`):
blue-white-red or blue-orange (diverging), viridis or grey (sequential), the
categories map.

Signed fields are always diverging and symmetric about zero. Magnitudes are
sequential from zero. A magnified deflection is always stated with its factor:
the cinematic style magnifies it to a tenth of the beam's length. A dataset
without a meaning is refused.

## Experimental validation (stage 7)

**Requirements:** RES-REH-039..042 (REQ-CHAT-20261128-120)
**Code:**
- `src/core/coupling/HarvesterLaboratory.{h,cpp}`;
- `src/core/coupling/LaboratoryModels.cpp` (the model's registration);
- `src/core/services/LaboratoryServices.cpp` (a calibration applied).

**Tests:** `tests/core/test_harvester_laboratory.cpp`, `tests/app/test_energy_harvester_panel.cpp`
**Example:** `examples/conversion/energy-harvester.resonant` with `data/harvester-voltage-run{1,2}.csv` (synthetic)

The harvester is made testable, not validated: the laboratory's one workflow
(import, comparison, calibration, independent validation) applies to it through
the model `acoustic.energy-harvester`. Nothing in the application has measured
REH-1.

### What the model predicts

The coupled steady solution at each frequency gives:

| Output | Measured with | From the solution |
|---|---|---|
| voltage, current, power | the load's terminals | abs(V), abs(I), the time-averaged load power |
| displacement, velocity, acceleration | a vibrometer or an accelerometer at the tip | abs(q), abs(j omega q), omega^2 abs(q) |
| cavity-pressure | a probe microphone in the cavity | abs(p_c) |
| incident-pressure | the reference microphone, device absent | the incident wave's amplitude |
| impedance | an impedance analyzer, sound off | abs(V_oc / I_sc): the open-circuit voltage over the short-circuit current of the same device |

The impedance is checked against a separate solution. A resistive load on a
source of impedance Z draws the most power at R = abs(Z). REH-1's load sweep
finds that resistor within 1 % at 205, 212 and 240 Hz.

### The example's synthetic data

Each file states, line by line:
- provenance *synthetic*;
- the generator: REH-1 with a damping ratio of 0.013 (nominal 0.01) and d31
  = -160 pC/N (nominal -171 pC/N), 1 % relative noise, seeds 1 and 2;
- the instrument and acquisition (a synthetic stepped sine);
- the calibration (none);
- the uncertainty, the sensor, the excitation (100 dB at normal incidence),
  the environment (the model's air) and the frequency reference.

Run 1 (195 to 255 Hz in 0.5 Hz steps) is for calibration. Run 2 (the same
range offset by 0.25 Hz) is for validation.

The laboratory recovers both values within three standard errors, identified,
and validates the calibration on run 2. The device's status then reads:
*validated against synthetic data only (not experimental): unvalidated against
experiment*. Agreement with data the model generated is a test of the
workflow, not of the device.

### Limits

- **Steady harmonic responses only.** A rectifier's output is measured in
  time; the laboratory model refuses it.
- **No thermal state.** Temperature is recorded as a condition, not
  predicted.
- **Lumped parameters.** A calibrated parameter is the reduced-order model's
  effective value, such as the cavity's effective length with its end
  corrections, not a property measured on its own.

## The reference study, its report and Demo O (stage 8)

**Requirements:** RES-REH-043..045 (REQ-CHAT-20261128-121)
**Code:** `src/core/coupling/HarvesterStudy.{h,cpp}`; the operation `reference-study` (`coupling/HarvesterOperations`); Demo O (`demos/*/demo-o-energy-harvester`, the demo controller's `harvester.*` steps)
**Tests:** `tests/core/test_harvester_study.cpp`, `tests/app/test_energy_harvester_demo.cpp`
**Documents:** `docs/physics/REH_1_REFERENCE_STUDY.md` (the study, with a default run's numbers), `docs/demos/ENERGY_HARVESTER_DEMO.md`

The study runs REH-1's baseline and optimization from the definition alone. Its
parts:
- the environment, the resonator, the transducer and the load;
- the ledger at the power resonance and the sweep;
- two comparisons (material architecture, engineered propagation);
- an optimization of the load, the collector and the cantilever;
- sensitivities and robustness;
- the measurement that would validate it.

Its run id fingerprints its inputs, so a run is reproduced by its id.

The optimization is verified by a separate code path: the optimum's load power
is a direct load sweep's within 1 %. The optimum is placed against the lumped
model's validity: a default run ends at the limit k max(2R, L) = 0.5 of the
cavity, which the report states as the model's edge, not as a better design
beyond it.

The report (markdown, HTML) and the exports (CSV of the sweep, the comparisons
and the ledger; JSON of the study) name the device, its revision and the run.
They separate what was calculated from what was assumed; nothing was
observed.

Demo O tells the same story in ten scenes on the workspace. Every number is
computed in the run, no caption or narration states a number, and the study's
files go into the run folder with their SHA-256 in the manifest.

## Limits

- The Helmholtz collector's chain is linear and rigidly clamped. The rectifier
  into storage needs the baffle or the housing collector.
