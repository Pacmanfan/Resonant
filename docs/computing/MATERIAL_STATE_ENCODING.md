# Material-state encoding

**Status:** current (REQ-CHAT-20261128-164, RES-PHC-057..059). Code: `src/core/coupling/ComputingMaterialState.{h,cpp}`;
catalog kind `material-state` (`src/core/computing/ComputingCatalog.cpp`). Tests:
`tests/core/test_computing_material_state.cpp`.

Prompt 37 asks for information carried by controlled physical configurations, with the supported
range and the physical resolution of every mechanism declared, explicit encoding and decoding, and
round trips with a stated accuracy and uncertainty. Only the mechanisms the field-programmable
materials catalogue marks implemented carry a state: a shunted piezoelectric layer (its shunt) and
a driven one (its voltage).

## The material stage of a cell

```text
setting        the configuration's material-state setting that covers the cell
                 channel values -> the control inputs the channels drive; a shunt; or a commanded snapshot
state          commanded, then actual through the material's transition law
                 first-order electric potential: the drive charges the cell's free capacitance
                 C^T = eps33^T A / t through R = tau / C^T (coupling/FpcmSwitching)
                 a shunt switches at once (quasi-static, labelled so)
constitutive   the mechanism's response for the cell (thickness t, electrode area A, frequency)
                 shunted layer: Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)), complex with a resistor
                 driven layer:  S1 = d31 E3, the restrained prestress
```

`materialCell` and `cellResponse` compute it; `propertyValue` reads one number of the response
(stiffness: component 0 the real modulus, 1 the loss factor).

## The encoding

The device declares the support on a programmable element:

```json
{"kind": "material-state", "channels": ["k12-strips"],
 "limits": {"control": "shunt-capacitance", "minimum": 0, "maximum": 5e-8, "resolution": 1e-10,
            "levels": [0, 2e-9, 8e-9, 5e-8]}}
```

`control` is `shunt-capacitance` (F; 0 is the open circuit) or `electric-potential` (V, with its
`channel`). The range of a voltage must lie inside the material's validated range: nothing is
encoded where the model is unvalidated. The encoding names its base configuration (the state of
every other cell), the mapping, the readout and its uncertainty:

| Parameter | Meaning |
|---|---|
| `base` | the configuration whose material state the encoded one modifies |
| `mapping` | `control`: c(v) linear in v; `property`: the property linear in v, c found by bisection (the property must be monotonic over the range) |
| `readout` | `property`: decode the measured constitutive property; `control`: decode the actual control |
| `property`, `component` | the property read (default `mechanical.stiffness`, component 0) |
| `frequency` | where the property is evaluated (a resistive shunt depends on it) |
| `settlingTime` | the state is read this long after the command (required for a first-order drive) |
| `readoutUncertainty` | the relative standard uncertainty of the measured property or control |

A symbol is the declared level of its index. A value is rounded to the control's step.

## The round trip

`materialStateRoundTrip` encodes each value into a configuration (`<base>~<encoding>=<value>`),
follows the state to its actual value at the read time, computes the property, decodes it, and
reports per value: the mapped, quantized and actual control, the property, the decoded value, the
error, and the decoded value's standard uncertainty from

* the material's parameter uncertainties (Monte Carlo through the mechanism, `propagateUncertainty`,
  a fixed seed), and
* the readout's stated relative uncertainty,

carried through the decoder's local slope. The resolution is the number of levels the readout
separates over its range at the coverage factor (levels 2 k u apart), never more than the
control's steps, and the value step it implies. The result is labelled a reduced-order computation;
it omits the solved field's fringing between cells, drift and aging, and the shunt components' own
tolerances beyond the stated readout uncertainty.

## What it does not do

* A threshold or hysteretic material (ferroelectric switching) has no switching model: refused.
* Anisotropy, orientation fields, magnetostriction and the other interface mechanisms carry no
  state until their physics exists.
* The encoding reads the material; how the network uses the element's state is the programmed
  network's (`PROGRAMMED_NETWORKS.md`).
