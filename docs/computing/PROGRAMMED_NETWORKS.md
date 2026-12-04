# Programmed networks

**Status:** current (REQ-CHAT-20261128-165, RES-PHC-060..063). Code: `src/core/coupling/ComputingProgrammable.{h,cpp}`,
the piston path in `src/core/coupling/ComputingBackends.cpp`. Tests: `tests/core/test_computing_programmable.cpp`.

A programmed network is a device of the physical computing model whose element parameters are
computed from each configuration's material state - never stated, never jumped to from a voltage:

```text
control input -> material state -> constitutive response -> element parameter -> network response
 (setting)        (transition)      (mechanism)              (geometry)          (the device's backend)
```

The `program` request reports all five stages, the network's response included (its modes and
largest responses, REQ-CHAT-20261128-166, `FIELD_PROGRAMMABLE_NETWORKS.md`).

## Axial strips

Each cell of a programmable element is a strip of the programmable layer: its length L along the
element's axis, its width w across it, the region's thickness t, in uniaxial stress along its
length - the 31 mode, the case the shunted layer's relation holds for:

    k_i = Y_eff,i w t / L,      k = sum_i k_i + k_passive

With open, short or capacitive shunts k is real and frequency independent; with a resistive shunt
it is complex, k' (1 + j eta), and depends on the frequency. The strips are quasi-static: valid
below their first longitudinal resonance f_L = (1 / 2L) sqrt(Y_eff / rho), which is reported with
their mass; a transfer above half of f_L is refused. The strips' targets: a spring's stiffness, a
mass-spring resonator's own stiffness, a resonant piston's suspension.

## The resolved network

`resolveMaterialConfiguration` writes each configuration's computed parameters into it and resolves
the elements: the Prompt 36 backends (lumped mechanical network, Helmholtz network) then compute it
unchanged, with their records and energy balances. Without a frequency, a configuration with a
resistive shunt has no network: it is left out (`unresolved`, with the reason). At a frequency its
loss is a damper k''/omega in parallel - exact for the harmonic response at that frequency.

`programmedTransfer` gives H(omega; q, c) as a transfer relationship carrying the configuration's
own key (its material state) and the resolved network's; a frequency-dependent state is resolved at
each frequency. `runProgrammedOperation` runs an operation of the library and reports the material
state, the control conditions and the programmed chain of the configuration it used.

## The resonant piston path

`acoustic-piston` (Helmholtz networks): a rigid piston of radius a and mass m on a suspension of
stiffness k and damping c in the wall between two cavities (or to the outside). Per volume moved it
has the inertance m / (pi a^2)^2 plus the fluid's mass on its faces (the end corrections of an
orifice of its radius), its own stiffness k / (pi a^2)^2 and the resistance c / (pi a^2)^2: a
coupling path that passes volume near its own resonance and whose band moves with k. It is checked
against the three-coordinate closed form and the power balance (the suspension's loss is a
mechanism of its own).

## Resonator networks

Mechanical networks of any graph - pairs, chains, two-dimensional arrays - are the lumped network of
Prompt 36; a 3 x 3 array is checked against the Kronecker sum of its chains. A graph edge is a
physical coupling only when it is one.
