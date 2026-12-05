# The Electric Bell

**Requirements:** `docs/requirements/electric_bell.md` (RES-BELL-001 and later)
**Decisions:** ADR-000242, ADR-000247
**Code:** `src/core/coupling/ElectricBell.{h,cpp}` and the modules named in each section
**Tests:** `tests/core/test_electric_bell.cpp` and those named in each section

The Electric Bell follows the energy of a sound to an electrical load:

acoustic source → acoustic field → mechanical resonator → piezoelectric
transducer → electrical circuit → useful electrical output.

This document holds the audit made before the model (Prompt 30, Part I), the
definition of the physical system (Part II) and, as the later steps land, the
formulation of each coupling and its limits.

## Audit

The audit was made from the code at the start of the milestone
(REQ-CHAT-20261128-057).

### Physical models that exist and are reused

| Stage | Model | Where | Limits |
|---|---|---|---|
| Acoustic source, free field | point emitters and arrays with directivity, harmonic only | `acoustics/Components`, `acoustics/FieldEvaluator` | no transient waveform; the amplitude is a pressure at 1 m |
| Acoustic field, solved | finite-difference time domain on a grid | `fdtd/` | no structural source and no structure in the grid |
| Acoustic resonance | Helmholtz resonator, closed form and laboratory model | `functional/`, lab model `acoustic.helmholtz-gain` | lumped |
| Structure, beams and plates | Euler-Bernoulli and Kirchhoff finite elements, modal and harmonic analyses | `mechanics/StructuralModel`, `mechanics/Analyses` | thin structures |
| Structure, solids | 20-node layered solids: plates, shells of revolution | `mechanics/LayeredSolid` | small strain |
| Piezoelectric cantilever | lumped single mode, base excitation, resistive load, converse effect | `mechanics/PiezoelectricBeam` | first mode, a resistor only |
| Piezoelectric continuum | stress-charge elements with electrodes and terminals; static, modal, harmonic | `mechanics/PiezoelectricSolid` | no dielectric loss; resistive loads |
| Conversion chain | plane wave in a duct closed by a piezoelectric plate, to a load | `coupling/ConversionChains` | one-dimensional sound |
| Other converters | thermoelectric, magnetostrictive, photovoltaic stages | `thermal/`, `mechanics/`, `conversion/` | see `ENERGY_CONVERSION.md` |

### Coupling mechanisms

| Coupling | State | Note |
|---|---|---|
| `em.piezoelectric` | implemented inside the piezoelectric models | two-way in the continuum and in the lumped cantilever |
| `mechanics.structure-to-acoustic.rayleigh` | external | one-way; baffled flat plates only |
| `acoustic.pressure-to-structure` | planned at the audit; implemented outside the engine by REQ-CHAT-20261128-058 | the missing link of this milestone |
| `fluid.structure-interaction` | planned | not needed for a prescribed source |
| duct plane wave to plate | implemented in the duct chain | through the plate's surface impedance |

Missing for the bell: the load a source's field puts on a structure in a
free field; the structure's radiation back into the air; a load network
other than one resistor; a transient solution of the chain.

### Geometry, materials, accounting, visualization

- **Geometry:** layered bodies (plate, cylinder, cone, sphere, revolved
  profile), beams and plates of the structural model, scene objects with
  transforms. No bell profile exists as a project.
- **Materials:** the material library with elastic, acoustic, thermal and
  electromagnetic properties; piezoelectric constants as full tensors with
  PZT-5A tabulated; plies with a loss factor.
- **Accounting:** `conversion/ConversionStage` (stages, chains, joins),
  `accounting/AccountingLedger` and `accounting/Conservation` (balances,
  tolerances, statuses). One ledger; this milestone fills it and adds none.
- **Visualization:** field grids of the acoustic engine, display meshes of
  the mechanical models, matter views. The milestone 28 visualization data
  model is being built in parallel (REQ-CHAT-20261128-012); the bell
  provides data to it and does not define a renderer.
- **Demonstrations:** Demo Studio profiles and sequences with captions,
  provenance, read-only exports and fixed-rate frames
  (`docs/demos/`). The scenario file `demos/scenarios/electric-bell.json`
  records which stages exist.
- **Laboratory:** imports that leave the original unchanged, comparison,
  calibration with identifiability, validation on independent data
  (`docs/experiments/LABORATORY_ARCHITECTURE.md`). No measured bell or
  harvester exists.

### Numerical limitations of what exists

- The lumped cantilever is 1.5 % above the exact first frequency of a
  uniform beam and knows nothing of higher modes.
- The piezoelectric continuum needs several elements through a bending
  layer; its harmonic loads are resistors.
- The free-field source model is harmonic; the full-wave solver has no
  moving boundary.
- The coupled engine's participants are layered slabs, cavities and lumped
  thermal bodies. It has no acoustic participant.

### Prerequisites

- Milestone 27 (conversion, ledger, laboratory, scenarios): complete.
- Milestone 28 (visualization data model): in progress. The bell's
  visualization step uses what that milestone delivers.
- Milestone 29 (cinematic recording): captions, exports and frames exist;
  camera choreography depends on its remaining requests.

## The physical system

`ElectricBellSystem` holds the nine parts of the reference configuration.
All values are SI.

| Part | Parameters |
|---|---|
| Acoustic source | model (monopole, dipole, plane wave), waveform (harmonic, tone burst, sweep), frequency, end frequency, pressure amplitude at 1 m, phase, duration, position, direction |
| Propagation region | density, speed of sound, attenuation, ambient pressure |
| Mechanical resonator | cantilever: length, width, layers (thickness, Young's modulus, Poisson ratio, density, loss factor), tip mass, damping ratio, support stiffness |
| Mounting | rigid baffle or small sealed housing; position, axis and face normal |
| Piezoelectric transducer | per layer: d31, relative permittivity at constant stress, poling |
| Electrodes | the span along the length, from the root |
| Connection | single, series or parallel |
| Load | open, short, resistive, capacitive, resistive-capacitive |
| Storage | a rectifier into a storage capacitor, with a diode drop |

### The source is prescribed

The source's strength is given. Its own dynamics are not modelled: the
"bell" is a tone of a given level, not a solved shell. The JSON form states
`"prescribed": true`, and a definition asking otherwise is refused.

### The mounting decides the load

A thin strip open to the same sound on both faces receives no net load to
first order. The resonator's back is therefore shielded, in one of two
ways:
- **baffle:** flush in a large rigid baffle. The face meets the blocked
  pressure, twice the incident one.
- **housing:** over a sealed housing small against the wavelength. The face
  meets the incident pressure. The air sealed behind is taken as too
  compliant to stiffen the beam.

### Parameters by path

Every numeric parameter has a path in the JSON form, such as
`source.frequency`, `resonator.layers.1.thickness` or `circuit.resistance`.
`bellParameters` lists them with unit, group (acoustic, mechanical,
piezoelectric, electrical) and lower bound. `withBellParameter` returns a
changed, validated copy. Studies, optimization and forms use this one
mechanism.

### The reference configuration

| Quantity | Value |
|---|---|
| Source | monopole, harmonic, 1 Pa at 1 m, 0.5 m in front of the face |
| Medium | air at 20 °C: 1.204 kg/m³, 343.2 m/s, 101.325 kPa |
| Resonator | 30 mm × 10 mm cantilever, baffled |
| Layers | brass 0.2 mm (100 GPa, 8500 kg/m³), PZT-5A 0.2 mm (61 GPa, 7750 kg/m³) |
| Damping | modal ratio 0.01 (stated) |
| Transducer | d31 = −171 pC/N, relative permittivity 1700, full-length electrodes |
| Drive | at the short-circuit resonance, 224 Hz |
| Load | a resistor matched to the capacitance, 36 kΩ |

The constants are handbook values, and PZT-5A batches differ by 10-20 %.
The configuration is illustrative; it is not a measured device.

What follows from the definition alone (`describeBell`):

| Quantity | Value |
|---|---|
| Short-circuit resonance (single-mode Rayleigh) | 224.2 Hz |
| Exact Euler-Bernoulli first frequency | 221.0 Hz |
| Open-circuit resonance | 229.3 Hz |
| Coupling k² = θ² / (k C) | 0.046 |
| Capacitance | 19.9 nF |
| Wavelength at the drive | 1.53 m (k L = 0.12) |

### Model fidelity

| Label | Claims |
|---|---|
| reduced-order | one lumped mode, the prescribed source's field on the face, a lumped transducer and circuit; no field solved in space |
| modal | several bending modes with their generalized forces; the field is still the prescribed source's |
| spatially resolved | the structure's fields by finite elements under the source's pressure; the air is not solved around it |
| fully coupled spatial multiphysics | every domain and coupling solved together in space |

The definition and its lumped properties are reduced-order. The last label
is not used by any result of this request.

### Outside the accounting boundary

- the source's own dynamics and the power it draws;
- sound reflected by a room or by bodies other than the mounting;
- dielectric and piezoelectric losses in the transducer;
- the resistance of the electrodes and the leads.

## Acoustic excitation and the load on the face

**Requirements:** RES-BELL-004..006 (REQ-CHAT-20261128-058)
**Code:** `src/core/acoustics/SourceExcitation.{h,cpp}`, `src/core/coupling/AcousticLoading.{h,cpp}`
**Tests:** `tests/core/test_acoustic_loading.cpp`, `tests/core/test_electric_bell.cpp`

### The source's field

Convention e^{+jωt}, peak amplitudes, q = k − jα the complex wavenumber:

| Model | Pressure |
|---|---|
| monopole | P = A e^{−jqr} / r |
| dipole | P = A cos θ (1 + 1/(jqr)) e^{−jqr} / r |
| plane wave | P = A e^{−jqd} |

The particle velocity is V = −∇P / (jωρ), exact for all three. The active
intensity is ½ Re(P V*). A monopole radiates 2πA²/ρc, a dipole a third of
that; both are recovered by integrating the intensity over spheres in the
near and the far field.

In time, s(t) = cos(phase(t)) while the source is on. A monopole's or plane
wave's pressure is s delayed by the travel time. A dipole adds (c/r) times
the running integral of s.

### The load

The face meets the blocked pressure p_b = γ p, with γ = 2 in a rigid baffle
(exact for any source, by its image) and γ = 1 over a small sealed housing.
With the deflection w = q φ(x) along the outward normal, the generalized
force is

F = −∫ p_b φ dA,

integrated by Gauss-Legendre quadrature over the face (16 × 4 points by
default). For the lumped model φ(s) = (3s² − s³)/2 and ∫φ dA = ⅜ b L.

The uniform-pressure force −p_b(centre) ∫φ dA is reported beside it, with
the non-uniformity max|P − P_c| / |P_c|. At the reference distance they
agree to a part in a thousand. For a near source or an oblique wave at high
frequency they do not, and the integral is what the solution uses.

### The radiation back

A face short against the wavelength is a simple source of volume velocity
U = jωq S, S = ∫φ dA:

| Mounting | Radiated power | Resistance at q |
|---|---|---|
| baffle | ρc k² \|U\|² / 4π | ρc k² S² / 2π |
| housing | ρc k² \|U\|² / 8π | ρc k² S² / 4π |

A resonator whose other damping equals this resistance absorbs I λ²/2π
(baffle) or I λ²/4π (housing) from a plane wave of intensity I. This is the
largest absorption cross-section of a simple source, and a test recovers it
from the separately computed load and resistance. It is far larger than the
face: "intensity times face area" is a reference, not a bound.

### Limits

- The source is prescribed.
- A free field in front of the face: no room, no other bodies.
- An infinite baffle, or a housing small against the wavelength; no
  diffraction at a finite baffle.
- The radiation resistance holds for k L < 1 and is reported as unknown
  above.
- The fluid's added mass is estimated from an equal-area piston and not
  applied. For the reference it is about 0.2 % of the modal mass, which would
  lower the resonance by about 0.1 %.
- Transient fields need a lossless medium.

## The mechanical resonator

**Requirements:** RES-BELL-007, -008 (REQ-CHAT-20261128-059)
**Code:** `src/core/mechanics/BeamModes.{h,cpp}`, `src/core/mechanics/ModalHarvester.{h,cpp}`
**Tests:** `tests/core/test_beam_modes.cpp`

The reference structure is a layered cantilever. Its section gives a bending
stiffness EI about the neutral axis and a mass per length m′, with every
layer counted.

### Modes

Rayleigh-Ritz on

V = ½ ∫ EI w″² dx + ½ k_r w′(0)²,  T = ½ ∫ m′ ẇ² dx + ½ M ẇ(L)²,

with the basis ψ_i(s) = s^p P_i(2s − 1), s = x/L. p = 2 satisfies the clamped
root; p = 1 serves a root held by a rotational spring k_r. Each mode is
scaled to unit tip deflection.

| Check | Reference |
|---|---|
| clamped-free frequencies and shapes, four modes | roots of 1 + cos x cosh x = 0, to 1e-6 |
| modal mass with unit tip deflection | m′L/4 for every clamped-free mode |
| tip mass M | 1 + cos x cosh x + (M/m′L) x (cos x sinh x − sin x cosh x) = 0 |
| root spring k_r | (k_r L/EI)(1 + cos x cosh x) = x (sin x cosh x − cos x sinh x) |
| modal truncation | Σ 1/k_n → L³/3EI; one mode carries 97.1 % |

### The modal transducer

For mode n and an electroded layer at distance z − z_n from the neutral axis:

θ_n = e31 p b (z − z_n) [φ_n′(s_1) − φ_n′(s_0)] / L.

The capacitance and the series or parallel connection are those of the
lumped model. The second mode's curvature changes sign at s = 0.2165: a
full-length electrode collects charge of both signs there, and an electrode
that starts at the node couples to that mode more strongly.

### The reference resonator

| Quantity | Lumped (Rayleigh) | Modal |
|---|---|---|
| first resonance, short circuit | 224.2 Hz | 221.0 Hz |
| second, third resonance | — | 1385 Hz, 3878 Hz |

### Limits

- Euler-Bernoulli bending: thin, no shear, no rotary inertia.
- A uniform section; a narrow beam (no plate effects across the width).
- A point tip mass; a rotational root spring only (the root does not
  translate).
- The same modal damping ratio for every mode.

## The piezoelectric transducer

**Requirements:** RES-BELL-009 (REQ-CHAT-20261128-060)
**Code:** `src/core/mechanics/PiezoelectricMaterials.{h,cpp}`, `withTransducerMaterial` in `src/core/coupling/ElectricBell`
**Tests:** `tests/core/test_piezo_materials.cpp`

### Constitutive relations

Stress-charge form, Voigt order xx yy zz xy yz zx, the 3-axis the poling
axis:

T = c^E S − e^T E,  D = e S + ε^S E.

The catalog is tabulated in the strain-charge form (s^E, d, ε^T) and
converted: c^E = (s^E)⁻¹, e = d c^E, ε^S = ε^T − d c^E dᵀ. The converted
constants agree with the separately published stress-charge tables to 2-5 %.

| Material | d31 (pC/N) | 1/s11^E (GPa) | ε33^T/ε0 | k31 |
|---|---|---|---|---|
| PZT-4 (hard) | −123 | 81.3 | 1300 | 0.33 |
| PZT-5A (soft) | −171 | 61.0 | 1700 | 0.34 |
| PZT-5H (soft) | −274 | 60.6 | 3400 | 0.39 |

Commonly tabulated values; batches differ by 10-20 %.

### The bending layer

A thin layer of a narrow beam carries T1 only, with E3 across it. Then

T1 = Y S1 − e31* E3,  D3 = e31* S1 + ε33* E3,

Y = 1/s11^E, e31* = d31/s11^E, ε33* = ε33^T − d31²/s11^E.

The laterally clamped tensor constant c11^E is 1.7 to 2.1 times Y; using it
in a beam would overstate the stiffness by that factor.

### Electrodes, poling and wiring

Each layer is wired with its upper electrode towards the positive terminal.
In a bimorph the two layers strain oppositely, so their voltages add when
their polings are opposite and cancel when they are alike, in series and in
parallel. A "parallel bimorph" poled alike with a centre tap reverses one
layer's wiring instead; that is the opposite poling sign here.

| Bimorph | Capacitance | Force per volt | k² |
|---|---|---|---|
| series, opposite poling | C/2 | θ | same |
| parallel, opposite poling | 2C | 2θ | same |
| either, poled alike | — | 0 | 0 |

### Limits

- Linear piezoelectricity: no hysteresis, no depolarization, no ageing.
- No dielectric or piezoelectric loss.
- Electrodes are equipotential surfaces without thickness or stiffness.
- A narrow beam; a wide plate-like layer would need the plane-strain
  reduction, which is not implemented.

## The electrical load

**Requirements:** RES-BELL-010 (REQ-CHAT-20261128-061)
**Code:** `src/core/conversion/LoadCircuit.{h,cpp}`
**Tests:** `tests/core/test_transduction.cpp` (`LoadCircuit.*`)

The circuit sees the transducer as a current source i_s = θ ẋ in parallel
with its capacitance C_p:

(C_p + C_L) V̇ + V/R = i_s.

| Load | Admittance | Notes |
|---|---|---|
| open | 0 | V = I/(jωC_p) |
| short | ∞ | V = 0; the short carries i_s |
| resistor | 1/R | power largest at R = 1/(ωC_p) for a given current |
| capacitor | jωC | a divider; no average power |
| resistor ∥ capacitor | 1/R + jωC | |
| rectifier and storage | nonlinear | time domain only |

**The rectifier.** Blocked: C_p V̇ = i_s and the storage capacitor discharges
into its resistor. Conducting, while |V| = V_s + 2V_d:
(C_p + C_s) V̇_s = ±i_s − V_s/R. For a sinusoidal current of amplitude I_0
and a large storage capacitor the steady voltage is

V_s = (I_0 − 2ωC_p V_d) R / (ωC_p R + π/2),

which the simulation reaches to 0.3 %. The switching instants are resolved
to one time step, and the energy balance shows the cost (under 1 % at 2000
steps per period).

## The coupled chain

**Requirements:** RES-BELL-011..013 (REQ-CHAT-20261128-062)
**Decision:** ADR-000247
**Code:** `src/core/conversion/Transduction.{h,cpp}`, `src/core/coupling/ElectricBellResponse.{h,cpp}`
**Tests:** `tests/core/test_transduction.cpp`, `tests/core/test_bell_response.cpp`

### One system for every transducer of this kind

M q̈ + D q̇ + K q + G e = f(t),  E ė + A e = Gᵀ q̇

| Mechanism | e | G | E | A |
|---|---|---|---|---|
| piezoelectric | terminal voltage | θ (N/V) | C_p + C_L | 1/R |
| moving coil | coil current | B l (N/A) | L | R_coil + R_load |

With T = ½ q̇ᵀMq̇, U = ½ qᵀKq and W = ½ eᵀEe:

d(T + U)/dt = fᵀq̇ − q̇ᵀDq̇ − q̇ᵀGe,  dW/dt = eᵀGᵀq̇ − eᵀAe.

The same number q̇ᵀGe leaves the structure and enters the circuit.

### The bell's chain

1. Generalized forces: the blocked pressure integrated over the face with
   each mode's shape (see "Acoustic excitation").
2. Radiation: the matrix R_rad s sᵀ / S₁² over the modes' displaced areas.
3. The modes: lumped (reduced-order) or Rayleigh-Ritz (modal).
4. The transducer: θ_n and C_p.
5. The load: E = C_p + C_L, A = 1/R; the rectifier in time.

**Frequency domain.** One complex symmetric solve of size modes + 1, scaled,
with its normwise residual checked.

**Time domain.** Classical fourth-order Runge-Kutta from rest. The energy
integrals (work, structural loss, radiation, transfer, load, circuit loss)
are carried by the same rule, so the balance is an independent check of the
integration. The radiation resistance is evaluated at the source's centre
frequency (narrow band).

**Partitioned iteration.** The structure with the voltage held, then the
circuit with the motion held. One sweep multiplies the error by
T = −Z_e⁻¹ jω Gᵀ Z_m⁻¹ G. Off resonance |T| is small and the iteration
converges in a few sweeps. At the reference's resonance |T| is about 1.6: it
diverges, is detected and refused, and Aitken relaxation recovers the
direct solution.

### The reference result (reduced-order, 224 Hz, 36 kΩ)

| Quantity | Value |
|---|---|
| incident pressure at the face | 2.0 Pa (97 dB) |
| tip deflection | 19.8 µm |
| largest bending strain | 1.5 × 10⁻⁵ |
| voltage, current | 0.457 V, 12.7 µA |
| power delivered by the sound | 5.41 µW |
| radiated by the face | 5.4 nW |
| structural loss | 2.51 µW |
| power in the load | 2.90 µW |
| conversion efficiency | 53.6 % |
| capture ratio | 2.0 |
| fraction of the source's power | 1.9 × 10⁻⁴ |

Computed values of an illustrative design, not measurements.

### Limits

- Linear structure and transducer; the only nonlinearity is the rectifier.
- Reduced-order or modal; no spatially resolved solution of the whole chain.
- The modal model uses one damping ratio for all modes.
- Above k L = 1 the face's radiation is unknown and left out, which the
  result states.
- The rectifier's switching is resolved to one time step.

## Energy accounting

**Requirements:** RES-BELL-014, -015 (REQ-CHAT-20261128-063)
**Code:** the chain, ratios, pathways, ledger and diagnostics in `src/core/coupling/ElectricBellResponse.{h,cpp}`; the ledger in `src/core/conversion/ConversionStage` and `src/core/accounting`; the source kind `electric-bell` in `src/core/coupling/AccountingStudies.cpp`; a project's bell systems in `src/core/coupling/ElectricBellWorkspace.{h,cpp}`
**Tests:** `tests/core/test_bell_accounting.cpp`, `tests/core/test_bell_response.cpp`

### The boundary and the balance

The control volume is the resonator with its transducer and circuit.

E_in = E_stored + E_useful + E_dissipated + E_outgoing + E_residual

| Term | Meaning here |
|---|---|
| E_in | the work of the blocked sound pressure on the moving face, ∫ F q̇ dt |
| E_stored | kinetic and elastic energy of the resonator; ½ C V² of the transducer and the load's capacitors |
| E_useful | the energy in the load resistor |
| E_dissipated | structural damping; diode loss |
| E_outgoing | sound radiated by the face |
| E_residual | what the numerical solution does not account for |

The transfer through the piezoelectric coupling is internal: it joins the
resonator stage to the circuit stage and appears in neither E_in nor
E_useful.

### Every pathway

Each result lists the pathways of Part V.1 (`pathways`), each with its
domain, role, value and how it is computed:

| Pathway | Role | Value |
|---|---|---|
| power the source radiates | outside | 2π A² / (ρc) for a monopole: a reference |
| incident sound on the face | outside | incident intensity × face area: a reference |
| work on the moving face | input | ½ Re(Fᴴ v) |
| reflection by the face held still | outside | in the blocked pressure; does no work; not computed |
| re-radiated by the moving face | outgoing | ½ vᴴ R_rad v |
| transmitted through the face | outside | none: the back is shielded |
| absorption in the medium | outside | lowers the incident pressure; not computed |
| into mechanical motion | internal | work − re-radiated |
| kinetic, elastic | stored | of the modes |
| structural damping | dissipated | ½ c \|v\|² per mode |
| into the piezoelectric coupling | internal | ½ Re(vᴴ θ V) |
| field energy of the transducer | stored | ¼ C_p \|V\|² (½ C_p V² in time) |
| capacitive storage in the load | stored | ¼ C_L \|V\|² (½ C_L V² in time) |
| diode loss | dissipated | the forward drop × the bridge current |
| load | useful | \|V\|² / 2R (V² / R in time) |
| delivered to storage | stored | ½ C_s V_s² at the end of a run |
| dielectric and piezoelectric loss | outside | not modelled |

A steady state's stored energies are time-averaged holdings: they do not
change over a period and are not terms of its rate balance. In a run from
rest they are the change of the stored energy and are terms.

### By domain

The diagnostics give each domain's held energy and its own balance:

| Domain | Receives | Stores | Passes on | Dissipates | Sends out |
|---|---|---|---|---|---|
| acoustic | work on the face | nothing | into mechanical motion | | re-radiated sound |
| mechanical | into mechanical motion | kinetic + elastic | into the piezoelectric coupling | structural damping | |
| electrical | the piezoelectric transfer | field + capacitors | the load | diodes | |

The internal transfers cancel, so the three residuals add up to the whole's.
The electrical domain's residual is the structure-to-circuit transfer
residual. Each join of the chain (`transfers`) gives what one stage passes
on against what the next receives.

### The stages

Steady state (powers): acoustic loading → resonator → transducer →
electrical load. Transient (energies over the run): acoustic loading →
resonator → transducer and circuit. Each stage's terms come from different
formulas, so its balance and its joins are checks, not identities:

| Stage | Input | Output | Other |
|---|---|---|---|
| acoustic loading | ½ Re(Fᴴ v) | structural loss + transfer | radiated ½ vᴴ R_rad v |
| resonator | input − radiated | ½ Re(vᴴ θ V) | dissipated ½ c \|v\|² |
| transducer | ½ Re(vᴴ θ V) | ½ Re(V I*) | |
| electrical load | ½ Re(V I*) | \|V\|² / 2R | |

### Efficiencies

| Ratio | Denominator | Bounded by one |
|---|---|---|
| conversion efficiency | power the sound delivers to the face | yes |
| transduction efficiency | power absorbed (delivered − radiated) | yes |
| capture ratio | incident intensity × face area | no |
| source fraction | power the source radiates | yes |

The interval is a period of the steady state, or the run from t = 0 with the
start at rest. The output's power is given as average and peak, as the
energy over the interval, and, for a run, instantaneous in time
(`loadPower` in the diagnostics). The capture ratio of the reference is 2.0: a resonant
absorber collects from an area of the order of λ², far larger than its face.

### Tolerances

| Solution | Tolerance of the balance | Why |
|---|---|---|
| harmonic | 1e-6 relative (met to 1e-12) | rounding of one linear solve |
| linear transient | 1e-6 relative | fourth-order step error at 100 steps per period |
| rectifier transient | 1e-2 relative | switching resolved to one step |

A result outside its tolerance has `verified = false` and a warning. Its
numbers are those computed; nothing is renormalized.

## The spatially resolved model

**Requirements:** RES-BELL-018, -019 (REQ-CHAT-20261128-065)
**Code:** `src/core/coupling/ElectricBellSpatial.{h,cpp}`, on `mechanics/PiezoelectricSolid` (its element fields) and `acoustics/FieldGrid`
**Tests:** `tests/core/test_bell_spatial.cpp`

| Resolved in space | How |
|---|---|
| displacement in every layer | 20-node elements, harmonic, two-way with the load |
| electric potential, electrodes, terminals | the same coupled elements; equipotential faces |
| strain and stress in every layer | S = B u and T = c^E S − eᵀE at each element's centre |
| electric field, electric displacement, polarization | E = −∇φ, D = e S + ε^S E, P = D − ε₀E in the transducer layer |
| the same fields, static | a static solution with open electrodes under the pressure amplitude |
| the source's pressure in front of the mounting | the source and its baffle image on a grid |

The fields are amplitudes in the resonator's frame (x along the axis from
the root, y across, z along the exposed face's normal from the shielded
back face). The result carries the frame, which places them in the scene
with the source. Checks that the fields and the terminals agree: the mean
E_z times the transducer's thickness is −V to 1e-6; the electric
displacement over the electrode is the terminal's charge to the midpoint
rule's accuracy (5 % with twelve elements along the beam); with open
electrodes its net flux vanishes to the same accuracy.

| Not resolved | Consequence |
|---|---|
| the air around the structure | the field is the prescribed source's, not a scattered one |
| the face's radiation | left out of this solution |
| the pressure's variation over the face | a uniform blocked pressure; refused above 10 % non-uniformity |

### What the comparison with the beam models shows

The reference strip is 25 times wider than it is thick. It bends partly like
a plate, which the narrow-beam models do not represent:

| Quantity | Narrow beam (modal) | Finite elements | Plate bound |
|---|---|---|---|
| first resonance, short circuit | 221.0 Hz | 235.0 Hz (+6.3 %) | +6.7 % (1/√(1 − ν²)) |
| device coupling k² of the first mode | 0.038 | 0.049 (+29 %) | +108 % ((1 + ν)/(1 − ν)) |

The finite-element values lie between the narrow-beam values and the plate
bounds. This is the size of the reduced models' narrow-beam error for this
geometry: about 6 % in frequency and 30 % in coupling. At the same place
between its own short- and open-circuit resonances each model delivers the
same power within 40 %, and the same voltage within 30 %.

A reduced model with a plane-strain (wide-beam) section would lie closer; it
is not implemented.

### Limits

- A uniform pressure on the face; no radiation; no air.
- One transducer layer with a tabulated tensor; a resistor, open or short.
- A clamped root, no tip mass.
- The element fields are evaluated at the elements' centres; a quantity
  summed over them (the electrode's flux) carries the midpoint rule's error.
- The finite-element damping is a loss factor of 2ζ in every layer, which
  equals the modal damping at resonance only.

## Parameter exploration

**Requirements:** RES-BELL-020..022 (REQ-CHAT-20261128-066)
**Code:** `src/core/coupling/ElectricBellStudies.{h,cpp}`, `src/core/coupling/ElectricBellWorkspace.{h,cpp}`
**Tests:** `tests/core/test_bell_studies.cpp`

A study evaluates designs with the coupled solution; it has no model of its
own.

| Study | Gives |
|---|---|
| metrics | one design's figures of merit at one drive frequency |
| frequency response | curves, displacement and power resonance, half-power bandwidth, Q |
| resonance exploration | the response open, shorted and loaded |
| sweep | the metrics over a parameter's values, fixed drive or re-tuned |
| material sweep | the metrics per tabulated ceramic |
| revision and comparison | two designs with their settings, results and differences |

**Fixed drive or re-tuned.** At a fixed drive a design that detunes itself
loses power, which is what would happen. Re-tuned, each design works at its
own power resonance. The reference at 224 Hz with a 27 mm beam instead of
30 mm delivers under 5 % of the power; re-tuned it works at its own
resonance near 277 Hz.

**Power and efficiency.** Over the load resistance the power has an interior
maximum. Re-tuned, the best load reaches the limit |F|² / 8(c + R_rad), half
of what the force can deliver into the structure's own damping. The most
efficient load is a different one.

**The reference's response (no radiation, for the textbook comparison).**
The shorted beam's half-power bandwidth is 2ζf = 4.5 Hz (Q = 50). The loaded
response is wider, and its power resonance lies between the short- and
open-circuit resonances, 5.1 Hz apart.

## Optimization

**Requirements:** RES-BELL-023 (REQ-CHAT-20261128-067)
**Code:** `src/core/coupling/ElectricBellOptimization.{h,cpp}`, registered in `src/core/coupling/OptimizationRegistry.cpp`
**Tests:** `tests/core/test_bell_optimization.cpp`

The adapter `conversion.electric-bell` offers the system's design parameters
as variables (binding `bell/<parameter path>`; the transducer's material as
`bell/material`) and its figures of merit as quantities. The existing
engines do the rest: sweeps, simplex and gradient methods, differential
evolution, NSGA-II, robust runs.

| Question | Result for the reference |
|---|---|
| the load of most power at the fixed drive | found by the engine; equal to a direct sweep |
| the load of best efficiency at the fixed drive | a different load |
| more power for more mass (length and load, re-tuned) | a Pareto front: power rises with mass |
| less piezoelectric material | not in conflict with power at a fixed damping ratio: a thinner, lighter beam loses less |

Stated limits (minimum layer thickness, maximum length, strain, mass) become
a constraint every problem must hold. A design that violates them is kept in
the run and marked infeasible. An optimized design is a prediction of the
reduced-order or modal model.

## The struck hand bell

**Requirements:** RES-BELL-024..027 (REQ-CHAT-20261129-006)
**Code:** `src/core/coupling/HandBell.{h,cpp}` (the bell, its modes, the strike, the ringing), `src/core/coupling/SurfaceRadiation.{h,cpp}` (a vibrating surface's sound by the full-wave solver), `src/core/coupling/ElectricBellResponse.{h,cpp}` (the chain driven by a given pressure)
**Tests:** `tests/core/test_hand_bell.cpp`, `tests/core/test_hand_bell_mesh.cpp`, `tests/core/test_surface_radiation.cpp`, `tests/core/test_bell_response.cpp`

Owner's decisions: the bell is a hand bell struck by its clapper, and its
computed ringing is heard.

| Stage | Model | Check |
|---|---|---|
| the bell | a bronze shell of revolution, 20-node elements (48 around, 2 through the wall, 20 along the meridian graded towards the crown), clamped at the crown by the handle | a thin ring's closed form; every quoted mode within 0.5 % of a finer mesh |
| its modes | the finite-element eigenproblem; kind, n, m, degenerate pairs | classification of the lip's motion |
| the strike | Hertz contact of a steel ball on the lip, through the bell's lowest 24 modes | the rigid-wall contact time; the energy balance |
| the ringing | free decay of every mode with the stated damping | |
| its sound | the full-wave solver with the bell rigid and its surface velocity injected; one harmonic run per kept partial | a pulsating and an oscillating sphere; a monopole on a wall; box flux against surface work |
| the chain | the existing transient driven by the face's pressure; the cantilever retuned to the prime | the same chain driven by a plane wave's sampled pressure |

The reference bell's lowest modes (illustrative profile, typical constants):

| Mode | n, m | Frequency |
|---|---|---|
| rocking pair | 1, 0 | 278 Hz (depends on the handle's clamp, idealized as rigid) |
| prime pair | 2, 0 | 772 Hz |
| torsional | 0, 0 | 1378 Hz |
| axial | 0, 0 | 1861 Hz (depends on the clamp) |
| pair | 3, 0 | 2105 Hz |

**The mesh is converged** (REQ-CHAT-20261130-020). The first reference mesh
(24 around, 10 uniform along, 1 through) was not: the prime read 793 Hz and the
(3, 0) pair 2179 Hz, 2.7 % and 3.6 % above a mesh with 64 elements around. The
rocking pair and the axial mode are set by the crown's rigid clamp, where the
wall's bending changes fast; a uniform meridian converges slowly there (325 Hz
on the first mesh, 284 Hz on 48 × 24 × 2 uniform elements), so the meridian is
graded towards the crown,
each element 0.85 times the one before it (`LayeredBody::gradingU`). The
frequencies in Hz of the same solver on finer meshes (around × along × through,
graded at 0.85):

| Mesh | (1, 0) | (2, 0) | torsional | axial | (3, 0) |
|---|---|---|---|---|---|
| 24 × 10 × 1, uniform (the first reference) | 325.10 | 793.24 | 1382.24 | 2125.13 | 2178.69 |
| 48 × 20 × 2 (the reference) | 278.34 | 772.19 | 1378.15 | 1860.98 | 2104.90 |
| 48 × 20 × 3 | 278.10 | 772.08 | 1378.15 | 1859.88 | 2104.47 |
| 60 × 26 × 2 | 277.93 | 771.24 | 1378.17 | 1859.05 | 2101.42 |
| 64 × 30 × 2 | 277.86 | 771.07 | 1378.17 | 1858.85 | 2100.82 |

The reference lies within 0.2 % of the finest, and
`HandBellMesh.TheReferenceMeshIsWithinHalfAPercentOfAFinerOne` fails when it is
more than 0.5 % from the 60 × 26 mesh. Every degenerate pair is complete. The
finer mesh costs time: the bell's 24 lowest modes take about ten times longer
than on the first mesh (tens of seconds), so the demonstration's ringing reuses
the modes of its first part instead of solving them again. Unit tests that quote
no number from the mesh use the first mesh for speed (`tests/core/HandBellFixture.h`).

Why the first mesh was high (REQ-CHAT-20261130-022, RES-MECH-025,
`../mechanics/LAYERED_SOLIDS.md`): 20-node elements on a curved wall are too
stiff in bending when an edge is long against `sqrt(R t)`, `R` its radius of
curvature and `t` the wall. The first mesh's uniform elements bow out of their
chords at the shoulder by up to `beta = 8 s / t = 1.85` (along the meridian);
the volume-weighted mean of `beta^2` estimates its modes 3.3 % high, as they
were (the prime 2.7 %, the (3, 0) pair 3.6 %). The reference mesh's graded
elements have `beta` 0.40 at most and an estimate of 0.17 %. The bell's modes
state the check in their assumptions and warn from an estimated 1 %: the first
mesh, still used by the unit tests, carries that warning. One element through
the wall or three changes nothing that matters (the table: 48 × 20 × 3 against
× 2 is within 0.1 %).

The clapper (steel, 6 mm radius, 7 g, 1 m/s) is in contact for about 45 µs;
of its 3.5 mJ about 2.4 mJ stay in the bell, the rest is its rebound.

**Where the bell hangs.** A bell's partials with n > 0 radiate nothing straight
down its axis: their pressure is antisymmetric about it. A face right under the
mouth hears only the n = 0 modes. The bell therefore hangs beside the face, its
lip above the wall's plane, struck on the side towards the face.

**How sure the sound is.** The bending modes radiate like multipoles, whose
front and back nearly cancel: the full-wave grid's staircase of the bell makes
a first-order error in the cell size, about 10 % at three cells across the
radius and 5 % at six (Rowan's sphere and dipole checks,
`docs/verification/REFERENCE_RESULTS.md`). The grid resolves the bell's radius
by at least six cells (6 mm cells: 8.3), and every partial is run again on a
grid 1.4 times coarser. The change between the two is stated with every
radiated number. For the reference (six partials, the bell 0.12 m above the
wall and beside the face, four seconds of ringing as in the demonstration): the
face's pressure 12 % (RMS of the change), the listener's 14 %, the radiated
energy 23 %.

**What is a modal sum.** Each partial radiates at its own frequency, through
a transfer computed by a harmonic run; seconds of ringing are the sum of the
partials' decaying oscillations, each from the end of the contact and the
travel time. This holds for lightly damped, separated modes; the transient of
the strike itself is not resolved in the sound.

### The Helmholtz resonator

**Requirement:** RES-BELL-028 (REQ-CHAT-20261129-009, two-way since REQ-CHAT-20261129-011)

Owner's decision: a Helmholtz resonator between the bell and the cantilever.
Its mouth is flush in the wall where the face was; the cantilever forms part
of its cavity's back wall. The lumped resonator (`manipulators/Helmholtz`)
and the reduced-order cantilever are one system, integrated in time from the
bell's blocked pressure at the mouth (`solveCavityChain`). With X the volume
in through the neck, q the cantilever's tip deflection into the cavity and a
its face's displaced volume per unit tip deflection:

M X'' + (R_rad + R_visc) X' + p_c = p_mouth(t),   p_c = (X + a q) / C

m q'' + c q' + k q + θ V = -a p_c,   E V' + A V = θ q'

The cantilever's static volume compliance a²/k is only 0.8 % of the cavity's,
but the two are tuned to the same frequency, so near it they exchange energy
strongly: the coupled pair has two resonances, about 740 and 804 Hz, and at
the prime between them the cavity's pressure is 4.4 times the mouth's, not
the empty cavity's 38. The first version of this resonator (REQ-CHAT-20261129-009)
left out the cantilever's action on the cavity; its cantilever took about
seven times more energy than the sound delivered at the mouth.

| | Reference |
|---|---|
| neck | 5 mm radius, 10 mm long |
| cavity | 15 mm radius, 33.3 mm long (the most load power at the 772 Hz prime; empty, it resonates at 771 Hz) |
| quality, empty | 38 (re-radiation and the neck's viscous loss) |
| cavity over mouth pressure at the prime | 4.4 with the cantilever (38 empty) |
| the cantilever's static volume compliance | 0.8 % of the cavity's |

The reference strike over four seconds (the demonstration's run; the bell
0.12 m above the wall and beside the mouth): the sound does 22.6 nJ of work at
the mouth; the resonator re-radiates 1.2 nJ, loses 1.8 nJ in its neck and
passes 19.6 nJ to the cantilever's face; the load receives 9.5 nJ (peak power
92 nW), about 20 times as much as the cantilever's face open to the air. The chain's report checks both joins: what
the resonator passes on from its own balance against the cavity pressure's
work on the face, and what the cantilever passes on against the work its
transducer receives. The same equations solved steady (`cavityChainHarmonic`)
agree with the time-domain solve driven by a tone within 1 %.

**Limits.**
- The profile and the constants are illustrative; no measured bell exists.
- The damping ratio is assumed (3e-4); the radiation's share of it is
  computed per partial and is far smaller.
- The coupling is one-way: the air does not load the bell, the resonator
  does not take its absorption from the bell's sound.
- The bell's wall is at least one grid cell thick in the full-wave run; a
  wall thinner than a cell is thickened, and the run says so.

## Visualization data

**Requirements:** RES-BELL-029, -030 (REQ-CHAT-20261128-068)
**Code:** `src/core/coupling/ElectricBellVisualization.{h,cpp}`, on the visualization data model (`src/core/visualization`, `docs/visualization/DATA_MODEL.md`) and `coupling/VisualizationAdapters`
**Tests:** `tests/core/test_bell_visualization.cpp`

`bellScene` computes the bell's results and hands them to the
visualization data model, one dataset per quantity, grouped by domain:

| Domain | Datasets | From | Time |
|---|---|---|---|
| acoustic | pressure on a grid; pressure at instants from switch-on; intensity vectors | the source and its baffle image (`coupling/ElectricBellField`) | harmonic; series; time-averaged |
| mechanical | undeformed mesh with layers and electrode outline; displacement; strain; stress; strain energy density; mode shapes | the spatially resolved resonator; the modal model for the shapes | harmonic; time-averaged; shapes |
| piezoelectric | potential; electric field; electric displacement; polarization; electrode charge density | the spatially resolved resonator | harmonic |
| electrical | voltage; current; instantaneous and average power; stored energy; load response | the reduced-order chain in time; the harmonic chain per load | records on the time axis; per load |
| energy | work, re-radiated, structural and diode loss, piezoelectric transfer, useful, stored, residual | the reduced-order chain in time | records on the time axis |

Each dataset states its quantity and unit, its frame, its time (harmonic
with frequency and e^{+jωt}, a series from switch-on, or a static meaning
such as "time-averaged"), its sampling, how values between samples may be
read (element shape functions for nodal values, constant over an element
for element values, linear on the grid, none between swept loads), its
precision and provenance (computed), and its assumptions.

- The displacement is the physical amplitude; the largest is stated. A view
  that exaggerates it must state its scale.
- The mode shapes are normalized to a unit tip deflection: shapes, not
  amplitudes.
- The resonator's datasets are computed in its body frame and carried into
  the world frame by its rigid transform.
- The fields shown with the structure come from the spatially resolved
  model, the records in time from the reduced-order chain. The scene states
  both fidelities. The two models differ by their narrow-beam error (see
  "The spatially resolved model").
- The air is not solved around the structure: the pressure shown is the
  prescribed source's with its baffle image, and the resonator neither
  scatters nor radiates into it.

**The struck hand bell's scene** (`handBellScene`): the bell's mesh where it
hangs, its ringing displacement at chosen instants after the strike, its
partials' shapes, its sound on the ringing's field grid at the same instants
(each point from its travel time from the bell, so the sound is seen leaving
it), the pressure at the Helmholtz resonator's mouth, in its cavity and at the
listener, and the chain's voltage, load power, the work on the face and the
energy in the load. The sound's dataset states the two-resolution uncertainty.

### The bell in the laboratory

**Requirements:** RES-BELL-032, -033 (REQ-CHAT-20261128-072)

The laboratory model `conversion.electric-bell` (`coupling/ElectricBellLaboratory`)
predicts the chain's steady output over frequency for the laboratory's
comparison, calibration and validation. It is tested on synthetic data
(`examples/conversion/data/bell-voltage-run1.csv`, `-run2.csv`, labelled
synthetic): the reference bell's terminal voltage between 200 and 250 Hz
generated with a modal damping ratio of 0.013 (the reference's is 0.010) and
1 % noise. The nominal model is inconsistent with it; the damping calibrated
from the first run recovers 0.013 within its standard error, is identified,
and validates on the second, independent run. The two layer moduli, freed
instead, are reported correlated (-0.999: the data determine a combination of
them, not each one), and their fit does not explain the data (a reduced
chi-square of about 29). Applying the calibration
creates a new bell system and revision; the original and the files stay as
they were. No measured bell exists: the comparison with a real measurement is
still missing from the demonstration scenario.

## State of the chain

| Step | State |
|---|---|
| The definition, its parameters and the reference configuration | tested (REQ-CHAT-20261128-057) |
| The source's field, the load on the face and the face's radiation | tested (REQ-CHAT-20261128-058) |
| The resonator's modes, the support's compliance and the modal transducer | tested (REQ-CHAT-20261128-059) |
| The piezoelectric constitutive model, materials, electrodes and wiring | tested (REQ-CHAT-20261128-060) |
| The electrical load: linear networks and the rectifier with storage | tested (REQ-CHAT-20261128-061) |
| The coupled response in the frequency domain and in time, reduced-order and modal | tested (REQ-CHAT-20261128-062) |
| The ledger through the accounting studies, time-dependent terms, diagnostics | tested (REQ-CHAT-20261128-063) |
| Validation on any design: analytical references, convergence, independent formulations, conservation | tested (REQ-CHAT-20261128-064) |
| The resonator resolved in space and the source's field on a grid | tested (REQ-CHAT-20261128-065) |
| Parameter sweeps, resonance exploration and design revisions | tested (REQ-CHAT-20261128-066) |
| Optimization with the existing framework | tested (REQ-CHAT-20261128-067) |
| The struck hand bell: its modes, the strike, its sound from its surface, the chain it drives | tested (REQ-CHAT-20261129-006) |
| The Helmholtz resonator between the struck bell and the cantilever | tested (REQ-CHAT-20261129-009) |
| The bell's data in the visualization engine, one scene by domain | tested (REQ-CHAT-20261128-068) |
| The Electric Bell in the service, the automation API, MCP and its panel | tested (REQ-CHAT-20261128-069) |
| The bell's measurements compared, calibrated and validated in the laboratory | tested on synthetic data (REQ-CHAT-20261128-072) |
| The acceptance of the milestone, criterion by criterion | tested (REQ-CHAT-20261128-073) |
