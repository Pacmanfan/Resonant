# Domain Optimization Adapters

Each adapter is bound to a design snapshot and a configuration and states its
variables, quantities, models and limitations (`Capabilities`). Quantity
definitions: `OBJECTIVE_FUNCTIONS.md`.

## Acoustic (`acoustic`, `src/core/acoustic_optimization`)

Configuration: `focus` (target id), `region` (field region id: background,
energy and peak quantities; needed by the full-wave model), `focalRadius`,
`lineHalfLength`, `lineSamples`, `regionSamples`, `lineAxis`, `targetSpacing`.

| Model | Fidelity | Notes |
|---|---|---|
| `acoustic.freefield.analytical` | analytical | point-source superposition; objects do not affect the field |
| `acoustic.reflector.kirchhoff` | reduced | free field + one Kirchhoff reflection per reflector (surface elements per wavelength from the acoustic settings) |
| `acoustic.fdtd.staggered` | high fidelity | the full-wave solver on the configured region with the project's FDTD settings (a plane region is a 2D problem); continuous signals only; refused with the solver's reason when the plan is refused |

Bindings: `acoustics/frequency` (every source follows it), `acoustics/medium/temperature`
(ideal-gas air only); emitters `object/<id>/emitter/{amplitude,phase,delay}`;
arrays `object/<id>/array/{amplitude,spacingX,spacingY,radius,countX,countY}`
and `object/<id>/array/element/<i>/{amplitude,phase,delay,active}`;
manipulators: geometry, position, material; positions of emitters and arrays.
Linear inverse: free-field and reflector models.

Templates: phase focus of an array (L-BFGS-B), several targets (amplitudes and
phases), reflector geometry for a focus (sweep, Kirchhoff), focal pressure
against sidelobes (NSGA-II).

Limits: lenses and waveguides only in the full-wave model; region and line
quantities are sampled; the free-field model ignores the scene.

## Mechanical (`mechanical`, `src/core/mechanics/MechanicalOptimization`)

Configuration: `structure` (default the first), `modes` (6), `frequency`
(harmonic, default the mechanics settings' target frequency),
`avoidFrequency`, `analyses` (`modal`, `harmonic`, `static`; default modal,
and harmonic and static when there are actuators).

| Model | Fidelity | Notes |
|---|---|---|
| `mechanical.analytical` | analytical | Euler-Bernoulli bending of box and cylinder beams (clamped, pinned, free ends; both principal planes) and simply supported Kirchhoff box plates; frequencies and mass only; unavailable otherwise, with the reason |
| `mechanical.fe.coarse` | reduced | the finite-element study with elements twice the study's size |
| `mechanical.fe` | high fidelity | the finite-element study as configured (its idealization, elements, damping) |

Bindings: structure geometry, `object/<id>/structure/thickness`,
`object/<id>/structure/support/<k>` (free, pinned, clamped), `object/<id>/material`
(library materials with mechanical properties), `object/<id>/material/{youngsModulusScale,densityScale}`
(HYPOTHETICAL: a copy of the material with its own id and a theoretical
provenance; every evaluation notes it), `mechanics/damping/eta`,
`mechanics/frequency`; actuators `object/<id>/actuator/{amplitude,phase,delay,active}`
and positions. Linear inverse: the actuators' transfer to the vibration targets.

Templates: tune the first natural frequency (Nelder-Mead on the analytical
model where it exists, validated with finite elements), suppress vibration at
targets (actuator amplitudes and phases, Nelder-Mead).

Limits: linear, small displacements; free-free structures show rigid-body
modes near 0 Hz in the finite-element frequencies; the analytical model has
no forced response or stress.

## Electromagnetic (`electromagnetic`, `src/core/electromagnetics/EmOptimization`)

Configuration: `object` (array or antenna; default the first array, else the
first antenna), `directions` ([{label, thetaDeg, phiDeg, levelDb?, null?}] in
the object's local frame; the first is the target), `resolutionDeg`,
`distance` (exact-field model, default 100 wavelengths).

| Model | Fidelity | Notes |
|---|---|---|
| `em.arrayfactor` | analytical | element pattern x array factor; identical isolated elements |
| `em.dipoles.exact` | reduced | superposed exact fields of the elements' assumed sinusoidal currents at a finite distance (dipole elements only); no mutual coupling |
| `em.antenna.analytical` | analytical | induced-EMF impedance and the assumed current's pattern (dipole, monopole, small loop) |

Bindings: arrays `object/<id>/array/{frequency,spacingX,spacingY,radius,countX,amplitude}`,
`object/<id>/array/element/<i>/{amplitude,phase,delay,active}`, position;
antennas: geometry, material, `object/<id>/antenna/{frequency,referenceImpedance}`.
Linear inverse: array factor toward directions with wanted levels and nulls.

Templates: steer an array (phases, L-BFGS-B), directivity against sidelobes
(amplitudes, NSGA-II), keep the beam and place a null (hard constraint,
Nelder-Mead), dipole length for zero reactance.

Limits: no mutual coupling in either array model; the Yee solver does not
represent arrays; patch, horn and helix antennas have design-formula
estimates only and no analytical model here.

## Architected matter (`matter`, `src/core/coupling/MatterAdapter`)

Requirements: RES-FAM-014, RES-FAM-023, RES-OPT-026; ADR-000236.

**Variables:**
- `matter/layer/<stack>/<i>/thickness` (m), `/angle` (rad, anisotropic
  layers), `/coverage` (piezoelectric or segmented layers);
- `matter/region/<id>/material` (categorical, among the configured choices);
- `matter/interface/<id>/<model>/<parameter>`;
- `matter/field/<id>/exponent`: a power-law material field's exponent, to
  design a gradation.

**Quantities:**
- the metrics of the configured stack analyses (`laminate`, `modes`,
  `harvester`, `thermal`, `electrical`, `electromagnetic`, `interfaces`,
  `layered-solid`, `layered-solid-thermal`, `piezoelectric-solid`);
- `manufacturing.violations`, `manufacturing.feasible`,
  `manufacturing.residualStressMargin` and `manufacturing.interfaceMargin`.

**Manufacturing modes:**
- `constrain` (default): requires `manufacturing.violations <= 0` of every
  problem.
- `reject`: violating designs are invalid.
- `report`: not enforced; every violating evaluation says so.
- `ignore`: refused.

**Tolerances:** `coupling::manufacturingTolerances(architecture, stack)` gives
each layer's process repeatability as an uncertain thickness for robust
optimization.

**Limits:**
- every candidate is evaluated on its own copy of the design;
- an optimized architecture is a prediction, not a validated design;
- the manufacturing constraints are those the architecture states.


## Physical computing (`computing.inverse-design`, `src/core/coupling/ComputingInverseDesign`)

Requirements: RES-PHC-064..068, RES-OPT-026; ADR-000294. Details:
`docs/computing/INVERSE_DESIGN.md`.

**Variables:** `cell/<element>/<cell>/shunt` (categorical: open, short,
capacitance), `cell/<element>/<cell>/capacitance` (F, on the device's
declared capacitor bank), `element/<id>/axis` (x or y),
`node/<id>/<parameter>`, `node/<id>/flanged`, `coupling/<id>/<parameter>`,
`coupling/<id>/active`, `io/input`, `io/output`. Never an output, a weight,
a transfer function or a programmed parameter.

**Quantities:** `accuracy.error` (the operation against its reference),
`filter.centerErrorHz`, `filter.bandwidthErrorHz`, `response.gain`,
`bandwidth.hz`, `snr.db`, `size.mass` or `size.volume`, `control.energy`,
`control.switchedCells`, `switching.time`, `robustness.sensitivity`,
`repeatability.spread`, `manufacturing.*`, `readout.channels`,
`material.outsideValidated`.

| Model | Fidelity | Notes |
|---|---|---|
| the device's backend: `mechanical.lumped-network` or `acoustic.helmholtz-network` | reduced | programmed elements computed from their material states (quasi-static strips); the operation library and its references |

**Required constraint:** `material.outsideValidated <= 0`.

**Template:** `computing.inverse-design.material-state`, the cells'
capacitances of the project's first programmable device for the least error
against an operation's reference.

**Limits:**
- the operation's feasibility on the device is checked before any search;
- no electrode voltage and no resistive shunt is offered (no implemented
  mechanism programs a network element by a voltage; a resistive shunt has no
  network for an operation);
- the switch energy and the setting repeatability are stated figures;
- an optimized configuration is a prediction, not a validated device.

## Trapping fields (`acoustic.trapping`, `src/core/coupling/TrappingOptimization`)

Requirements: RES-VMF-047..049, RES-OPT-026; ADR-000293. Details:
`docs/physics/TRAPPING_INVERSE_DESIGN.md`.

**Variables:** `array/<i>/amplitude` (Pa at 1 m, each array's elements, up to
the rated drive) and `frequency` (Hz, only with a configured frequency
range). The element phases are designed for the targets inside every
evaluation. No position is a variable.

**Quantities:** `targets.feasible`, `trap.held`, `trap.positionError`,
`trap.offset`, `trap.stiffness`, `trap.holdingRatio`, `trap.depth`,
`trap.sideTraps`, `field.peakPressure`, `power.radiated`; the assembly model
adds `assembly.positionError`, `.meanError`, `.time`, `.placed`, `.lost`,
`.collisions`, `.energy` and `.stiffness`.

| Model | Fidelity | Notes |
|---|---|---|
| `trapping.gorkov` | analytical | the drive designed for the targets (Gor'kov force balance and stiffness eigenvalues), its traps found in the field |
| `trapping.assembly` | reduced | the particles integrated through capture, move and hold, the drive designed at every update |

**Required constraints:** `targets.feasible >= 1` (the targets violate no
binding limit: resolution, region, validity, trap force) and `trap.held >= 1`.

**Template:** `acoustic.trapping.amplitudes`, the radiated power against the
weakest trap's stiffness for two traps of the reference levitator (NSGA-II),
validated by the assembly model.

**Limits:**
- the arrays are two opposed arrays, and per-element amplitudes are not
  variables;
- the model is free-field point sources with Gor'kov's small-sphere force;
- the power is the radiated acoustic power, not the electrical input;
- a design is a prediction, not a built rig.

