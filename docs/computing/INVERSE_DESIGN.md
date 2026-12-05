# Inverse design of physical computation

**Status:** current (REQ-CHAT-20261128-167, RES-PHC-064..068, ADR-000294). Code:
`src/core/coupling/ComputingInverseDesign.{h,cpp}`. Tests: `tests/core/test_computing_inverse_design.cpp`.

The engineer states what a device should compute - an operation of the design's task, with its
digital or analytical reference - and the optimization framework (`docs/optimization/`) searches
for a physical configuration of the device that performs it. The adapter `computing.inverse-design`
is one more domain adapter of that framework: its engines, robust optimization, Pareto fronts,
caching, jobs and the Optimization Studio are the framework's own. Nothing here is a second
optimizer or a second physics model.

## What the optimizer may change

Only what can be built or commanded:

| Binding | Variable of the request | What it is |
|---|---|---|
| `cell/<element>/<cell>/shunt` | electrode activation, material-state distribution | the shunt across one cell's electrodes: open (disconnected), short or a capacitance |
| `cell/<element>/<cell>/capacitance` | material-state distribution, local constitutive properties | the shunt capacitance on the capacitor bank the device declares (its range and step) |
| `element/<id>/axis` | orientation | the strips' length direction, x or y |
| `node/<id>/<parameter>` | resonator geometry, damping | a resonator's mass, stiffness, damping, cavity and neck dimensions (never a programmed one) |
| `node/<id>/flanged` | boundary conditions | a Helmholtz mouth in a baffle or not |
| `coupling/<id>/<parameter>` | coupling strength, damping | a spring's stiffness, a damper's damping, a neck's or a piston's dimensions |
| `coupling/<id>/active` | physical topology, boundary conditions | a coupling built or left out (to the ground: a boundary condition) |
| `io/input`, `io/output` | input and output locations | the channel the operation uses |

A cell's local constitutive response - its effective modulus and loss - is never a variable: it is
computed from the cell's state through the mechanism, Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)).
The programmed parameter (the strips' stiffness) is computed from the cells, and no binding names an
output, a weight or a transfer function. Structural bounds default to half and twice the device's
value and are stated per binding in the configuration's `bounds`.

## What every candidate goes through

```text
point -> configuration (one material-state setting per cell)
      -> catalog checks (kinds, ranges)            invalid design when they fail
      -> material checks (channels, hard limits, shunts the mechanism takes, revisions)
      -> a physical path from each input to the output through built couplings
      -> the programmed network (control -> state -> constitutive -> element -> network)
      -> the strips' quasi-static range (below half their first longitudinal resonance)
      -> the operation and its reference (the operation library)
      -> the figures below
```

Before any search the operation's feasibility on the device is assessed (the realizability of
RES-PHC-002); an operation the device cannot realize is refused at binding with the reason. A
control outside the material's validated range is counted (`material.outsideValidated`) and the
constraint `material.outsideValidated <= 0` is required of every problem.

## The figures

| Quantity | Objective of the request | Definition |
|---|---|---|
| `accuracy.error` | output accuracy | the operation library's comparison with the reference: a filter's normalized magnitude against the second-order band-pass (relative RMS); a combination's or a cancellation's max \|y - r\| / max \|r\|; a phase shift's \|arg H - phase\| / pi; a linear transform's or a convolution's relative RMS |
| `filter.centerErrorHz`, `filter.bandwidthErrorHz` | output accuracy (filters) | the response's peak and -3 dB width against the operation's |
| `response.gain` | - | \|H\| at the operating frequency |
| `bandwidth.hz` | frequency bandwidth | the half-power band around the largest response in f/4 to 4f |
| `snr.db` | signal-to-noise ratio | 20 log10(A_in \|H\| / sqrt(2) / sigma), sigma the sensor's white noise and quantization (2 range / 2^bits / sqrt(12)) in quadrature |
| `size.mass`, `size.volume` | physical size | a mechanical network's moving mass (with the strips'), an acoustic network's cavity volume (as the benchmark's) |
| `control.energy`, `control.switchedCells` | electrical control energy | the stated switch energy per cell switched from the base configuration's state |
| `switching.time` | switching time | the shunts switch at once (quasi-static), then ln(1 / tol) / sigma_min, sigma_min the slowest mode's decay rate |
| `robustness.sensitivity` | robustness | the largest normalized sensitivity of the operation's headline to +1 % of a network parameter |
| `repeatability.spread` | repeatability | sqrt(sum_i ((h(c_i (1 + r)) - h) / h)^2) over the commanded capacitances, r the stated setting repeatability |
| `manufacturing.components`, `.connectedCells`, `.distinctParts`, `.complexity` | manufacturing complexity | the nodes and built couplings, the connected cells, the distinct shunt parts, and their sum |
| `readout.channels` | readout complexity | the output channels read (one sensor and one converter each) |

Any of them is an objective or a constraint; several objectives give a Pareto front (NSGA-II).
Uncertainty-aware optimization is the framework's robust optimization: any offered binding (a mass,
a spring, a neck, a capacitor) can be uncertain with a stated distribution and source, and the
designs are compared on common samples by the mean, the mean plus k sigma or the worst case;
`assessRobustness` tests one design both ways.

## Configuration

```json
{"design": "<design id>", "configuration": "<base configuration>", "operation": "<operation id>",
 "inputs": {"a": [0.5], "b": [0.25]}, "frequencies": [], "frequency": 0,
 "shunts": ["open", "short", "capacitance"],
 "bounds": {"node/r/mass": [0.5, 2.0]},
 "inputAmplitude": 1.0,
 "switchEnergy": {"value": 1e-6, "source": "the relay's data sheet"},
 "settlingTolerance": 0.02, "sensitivity": true,
 "repeatability": {"relative": 0.01, "source": "the capacitor bank's setting repeatability"},
 "result": "<configuration id a promoted design is stored under>"}
```

The model is the device's backend (`mechanical.lumped-network` or `acoustic.helmholtz-network`). A
promoted design is a configuration of the device (a new revision when it exists), derived from the
base configuration's key, carrying its material states and no programmed parameter; a changed
orientation is a new revision of the device. The Optimization Studio's template *Physical
computing: material states for an operation* starts a problem on the project's first programmable
device.

## What the tests check against

- the shunt capacitance found for a band-pass centre against k = m w^2 + c^2 / 2m carried by the
  strips and Y_eff inverted for C (within the bank's step);
- the neck length found for a Helmholtz resonator against f = (c / 2 pi) sqrt(S / (V L_eff)) with
  the end corrections;
- the one combination of input, output, boundary spring and coupling whose peak is the centre, and
  no score for a configuration without a physical path;
- every figure of one candidate against its closed form (the gain, the half-power band of the
  displacement response, the SNR, the mass, the switching time, the sensitivities, the
  repeatability, the counts);
- a Pareto front of accuracy against control energy whose three energy levels have the errors the
  closed form gives for no, one and two switched cells;
- the worst-case stiffness under a mass tolerance, solved by bisection over the engine's own
  samples, against the optimizer's, and the nominal optimum shown worse in the worst case.

## Limits

- Electrode voltage is not a variable: no implemented mechanism gives a stiffness from a voltage,
  so no programmable element is made of a voltage-driven region.
- Orientation is the strips' axis only (the implemented mechanisms are transversely isotropic in
  plane); no continuous orientation field of an anisotropic material is modelled.
- Choosing a region's material is not a variable; resistive shunts (material damping) are not
  offered (their stiffness depends on the frequency, RES-PHC-063).
- The lumped mechanical network has no geometry (its size is its mass); the switch energy and the
  setting repeatability are stated, not modelled; the complexities are counts with no cost model.
- Only the lumped backends and the operation kinds with an accuracy against a reference are offered.
- An inverse-designed configuration is a prediction of the model, not a validated device.
