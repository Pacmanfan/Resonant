# Field-programmable computational networks and programmable operations

**Status:** current (REQ-CHAT-20261128-166, RES-PHC-082..086, ADR-000314). Prompt 37 sections 5 and 10.
Code: `src/core/coupling/ComputingReconfiguration.{h,cpp}`, the `program` request in
`src/core/coupling/ComputingRequests.cpp`. Tests: `tests/core/test_computing_reconfiguration.cpp`.
Adaptation (section 12) is in `ADAPTIVE_COMPUTING.md`.

A field-programmable computational network is a device of the physical computing model whose
programmable elements take their parameters from the cells of the project's field-programmable
materials (`PROGRAMMED_NETWORKS.md`). Nothing here adds physics: every figure is computed through the
existing stages, and a range is the element parameter of a temporary configuration programmed with a
state the materials can take - never an assigned value.

## The complete mapping

```text
control input -> material state -> constitutive response -> element parameter -> network response
 (the shunt,      (each cell,        (the mechanism at a      (the strips,            (the resolved network:
  a channel)       its setting)       material point)          k = sum Y_eff w t / L)  modes, largest responses)
```

The `program` request reports every stage, the last one included: the network the configuration's
material state resolves, its modes (natural frequency, damping ratio, quality factor) and, for every
input and output in use, the frequency and magnitude of the largest response. Its `mapping` says for
each stage whether it is calculated and what it approximates (material points, quasi-static strips,
the device's lumped model). A configuration whose state depends on the frequency (a resistive shunt)
has a network only at a stated frequency, and says so.

## What the materials can change (`programmability`)

For a device, the ten changes of section 5 are assessed from the mechanism of each element's material
and the states its cells can take: open, short, the ends of a declared capacitor bank, and the
resistive shunt that dissipates most at the device's lowest mode.

| Change | Supported | How, computed |
|---|---|---|
| local stiffness | yes | the element's parameter from short (Y^E) to open (Y^E / (1 - k31^2)), and on the bank |
| effective stiffness through electromechanical coupling | yes | the same shunt law; c^E is unchanged (an effective change) |
| material anisotropy | no | the implemented mechanisms are transversely isotropic in plane and leave c^E unchanged; the mechanisms that would change it are catalogue interfaces |
| orientation-dependent response | no | the strips' axis is the device's geometry (a new device revision); no mechanism rotates a response |
| local damping | partly | a resistive shunt: loss factor at most k31^2 / (2 sqrt(1 - k31^2)) at omega R C^T = 1 / sqrt(1 - k31^2); frequency dependent, so only in a transfer relationship |
| electromechanical coupling | partly | the effective coupling of the shunted element k31^2 C^T / (C^T + C_s): k31^2 open, 0 short; the material's own k31 (its poling) is not a state |
| resonant frequencies | yes | the modes of the network resolved in each state; the shift between short and open |
| local wave impedance | partly | the strips' A sqrt(rho Y_eff); the strips are quasi-static in the network, so it enters only as stiffness |
| physical coupling paths | partly (when an element sits on a coupling between two nodes) | the path's strength and the model's coupling coefficient K_ab / sqrt(K_aa K_bb) in each state; a path switched off is a structural change, never a material state |
| boundary conditions | partly (when an element is a spring to the ground) | an elastic support's stiffness within its range; a clamped or free end is not a material state |

## Programmable operations (`operation-profile`)

An operation of the task on a device is described by its abstract task, physical mechanism (the
backend's model and the programmable elements' mechanism), required material family, required
structure (the operation's and the device's inputs and outputs, the node kinds, the realizability),
supported input encodings, control variables (the shunts the materials take, the declared bank),
operating range (the channels' limits, the materials' validated ranges, the strips' quasi-static
limit), output measurement (channels and readouts), decoder, digital reference, fidelity and
limitations.

What each configuration of the device performs is **calculated**, not labelled: for every input and
output in use, the class of the transfer magnitude on a grid from a hundredth of the lowest to a
hundred times the highest mode, from its asymptotic slopes over the first and the last half decade -

| Class | Low end | High end |
|---|---|---|
| low-pass | flat (\|s\| < 6 dB per decade) | falling (<= -10) |
| band-pass | rising (>= 10) | falling |
| high-pass | rising | flat |
| band-stop / flat | flat | flat (with / without a dip of more than 10 dB) |

with its largest response and -3 dB band, and, with two or more inputs in use, the weights the
configuration realizes at the operation's frequency (multi-channel interference). One network thus
performs several operations - in the tests, the same two resonators are a low-pass (a receptance), a
band-pass (a mobility) and a two-input interference - and several configurations one operation (the
open and the short-circuited strips are both low-passes, their resonances apart).

## Feasibility before optimization

Before any optimization the operation is assessed on the device:

1. structurally (`computing::realizability`): the backend executes the kind, the device encodes the
   inputs and has the outputs;
2. by running it on the device's configurations against its precision (`compareConfigurations`);
3. for a filter, by the reach of the material states: the frequency of the largest response between
   the elements' extreme states (the shunt law is monotonic in C_s, so every centre between them is
   reached by a capacitance).

| Verdict | Meaning |
|---|---|
| `achieved` | a configuration meets the precision |
| `reachable` | none does yet, but the target lies within the states' reach: inverse design over the states (`INVERSE_DESIGN.md`) can find one |
| `not-reachable` | the target lies outside the reach (stated): inverse design over the structure's other physical variables is the next step |
| `not-realizable` | the structure cannot realize the operation |
| `not-achieved` | no configuration meets it; the reach is not computed for this kind |

No mathematical function is ever assigned to a network.

## Reproducible switching (`switching`)

A sequence of configurations of one device is programmed step by step. Each step reports its
configuration key (which covers the material state), the programmed elements, the modes and the
transfer at stated frequencies; a configuration visited again must give the same key and the same
response, bit for bit (`reproducible`). Each switch states the cells whose shunt changes, the control
energy (a stated energy per cell: the switch is not modelled), the material's transition (a shunt
switches at once, quasi-static) and, on a mechanical network, the transient under the operating drive
(the tunable network of `PROGRAMMABLE_TOPOLOGIES.md` with an instantaneous change: the parametric
work, the settling to the new steady state against its phasor solution).

## Limitations

- Only the implemented mechanisms program a network (a shunted piezoelectric layer); anisotropy,
  orientation and the material's own coupling are not states of them.
- The strips are quasi-static at material points; the wave impedance is reported, not propagated.
- A resistive shunt's damping is frequency dependent: it appears in transfer relationships only.
- The reach of the material states is computed for filters; other kinds are assessed by the
  configurations run.
- Switching transients are computed for mechanical lumped networks; an acoustic device's switching
  reports keys, states and responses only.
- Every result is a computation of the model, labelled reduced-order; nothing was built or measured.
