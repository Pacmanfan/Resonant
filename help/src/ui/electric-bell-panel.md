---
id: ui.electric-bell-panel
title: The Electric Bell Panel
category: User Interface Reference
order: 126
status: available
summary: Set up the Electric Bell - a sound source, a piezoelectric cantilever and an electrical load - change its parameters, run it, and read its results, energy pathways, validation and visualization data, every number from the model.
keywords: [electric bell, piezoelectric, cantilever, energy harvester, load resistance, efficiency, energy ledger, validation, sweep, fidelity]
related: [ui.electric-bell, concepts.accounting]
---

**Panels > Electric Bell** is the workspace of the Electric Bell: a prescribed
sound source, a cantilever set into a rigid baffle (or over a small housing)
with a piezoelectric layer, and an electrical load on its electrodes. The
model follows the energy from the sound to the load. Open
`examples/conversion/electric-bell.resonant`, or start from an empty project
with **Add Reference System**.

## Setup

The main parameters come first: the source's frequency, its amplitude at one
metre and its height above the face; the resonator's length and width; the
thicknesses of the substrate and of the piezoelectric layer; the
piezoelectric material (a tabulated ceramic, or the system's own constants);
how much of the length the electrode covers; the load and its resistance or
capacitance. **Advanced** holds the mounting, the damping, the fluid and the
poling direction.

**Apply Changes** stores the changed design in the project. It is an
undoable change (**Edit > Undo**). Run the model again to see its effect.

## Solve

Choose the analysis - the steady state, or a transient from switch-on - and
the model: **reduced-order** (one mode) or **modal** (several bending modes),
with or without the face's radiation damping. **Run** shows the tip
deflection, the voltage, the average and peak load power, the sound's work on
the face, and the efficiencies, each with what it is a ratio of. Every result
names the model that computed it.

## Energy

The table lists every energy pathway: where it enters the balance (input,
stored, useful, dissipated, outgoing), whether it is an internal transfer
between domains, or why it lies outside the accounting boundary (the source's
own power, the sound passing by, reflections, transmission, absorption in the
air, dielectric loss). Below it, the balance, its residual against its
tolerance, and the residual at every join of the chain. A balance outside its
tolerance is shown as failed.

## Validation

**Validate** checks the design against closed forms and second
formulations: the forced response, the damped oscillator's free decay, the
charge and open-circuit voltage, the resonance shift, the load power,
reciprocity, the transient against the steady state, a partitioned against
the direct coupling, time-step, quadrature and modal convergence, and the
energy balances. A check that does not apply says why.

## Visualization

**Compute Scene** computes the bell's data for the visualization engine -
the sound pressure, the resonator's deformation, strain and stress, the
electric potential and field, the electrical outputs and the energy terms in
time - and lists each dataset with what it is and how it can be shown. Tick
the domains to show together, or one alone.

## Limits

- The source is prescribed: the resonator does not act back on it, and the air
  is not solved around the structure.
- The results are predictions of the stated models; no real bell has been
  measured.
