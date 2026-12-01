# Physical computing: fidelity and limitations

**Status:** current (REQ-CHAT-20261128-152, ADR-000259). What each model of physical computing is,
what it leaves out, and how its results are labelled. The catalog (`DescribePhysicalComputing`)
marks every kind `implemented` or `specified`; a specified kind is refused when run, never
approximated, and is not reported as done.

## Computation classes and labels

Every result carries a computation record (`computing/PhysicalComputing.h`): its class -
physical (rests on measured data and names it), simulated (a solver), reduced-order (a model that
states what it omits), digital (a reference implementation) or hybrid (states its split) - and its
data label: synthetic, simulated, imported experimental, live experimental, calibrated model,
independently validated, reference. No physical computation in this application has been measured
on hardware; RAPN-1 is a design.

## The models

| Model | Fidelity | What it represents | What it leaves out |
|---|---|---|---|
| `mechanical.lumped-network` | reduced order | masses, springs, dampers and mass-spring resonators (oscillators::Network); harmonic, transient, modes | distributed modes of the parts; nonlinearity of springs and dampers |
| `mechanical.nonlinear-network` | reduced order | polynomial springs (snap-through, hardening), hysteretic memory, Duffing-type chaos | distributed modes; rate dependence of the materials |
| `acoustic.helmholtz-network` | reduced order | cavities and necks small against the wavelength: inertances with end corrections, compliances, radiation and viscous resistances | higher cavity modes and the cavities' own inertia (their effect on RAPN-1's resonances is stated in `RAPN_1_FULL_WAVE.md`); mutual radiation of the mouths; thermal boundary layers; nonlinear jet losses; the frequency dependence of the resistances in transients (frozen at a reference frequency) |
| `acoustic.free-field` | frequency-domain spatial | point sources superposed in a free medium (acoustics::propagationMatrix) | scattering by any object, boundaries, source size and directivity |
| `acoustic.fdtd` | full wave | the same sources on a three-dimensional FDTD grid (the free field's independent check) | the grid's dispersion (cells per wavelength stated), absorbing-layer reflections |
| full-wave Helmholtz network | full wave | the network's own geometry as rigid walls in the FDTD grid, driven above a mouth on a rigid baffle | viscous and thermal losses (the solver is inviscid); staircased walls (reported per neck and cavity); wall vibration; a baffle only as wide as the grid |
| readout | stated model | sensor gain, offset, noise, quantization, range, bandwidth, latency, jitter; calibration profiles | sensor nonlinearity beyond clipping; microphones' own acoustics |

## The full-wave check of RAPN-1

The lumped network and the full-wave model of the same geometry are compared at the cavities
(`RAPN_1_FULL_WAVE.md`): the resonances, the early cavity pressures, and the same comparison
against the lumped network of the grid's own neck sections and cavity volumes (which separates
the staircase from the lumped physics); two cell sizes give the grid uncertainty.

## What is not claimed

- No result is a measurement of a built physical computer. Imported data are the file's
  statement; synthetic data verify methods.
- Speed and energy comparisons with digital systems are made only inside a stated system
  boundary with stated figures; a boundary with a missing figure gives no comparison.
- Gains in resonant systems are never energy gains: every harmonic run balances the supplied
  power against the dissipation, every transient keeps an energy ledger.
