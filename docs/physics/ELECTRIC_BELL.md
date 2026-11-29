# The Electric Bell

**Requirements:** `docs/requirements/electric_bell.md` (RES-BELL-001 and later)
**Decision:** ADR-000242
**Code:** `src/core/coupling/ElectricBell.{h,cpp}`
**Tests:** `tests/core/test_electric_bell.cpp`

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
| `acoustic.pressure-to-structure` | planned, refused by validation | the missing link of this milestone |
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
| Mechanical resonator | cantilever: length, width, layers (thickness, Young's modulus, Poisson ratio, density, loss factor), tip mass, damping ratio |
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

## State after this request

The definition, its validation, its parameters, the reference configuration
and the lumped properties exist and are tested. The response of the chain
(the field on the face, the coupled solution, the ledger) is added by
REQ-CHAT-20261128-058 and later; until then the chain is defined, not
solved.
