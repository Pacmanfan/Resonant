# RAPN-1 in the full-wave solver

**Status:** current (REQ-CHAT-20261128-152, RES-PHC-048..050, ADR-000259). Code:
`src/core/coupling/ComputingFullWave.h`. Recorded runs: `examples/computing/data/rapn-1-full-wave-*.json`
(written by `tools/computing/record_full_wave.py`). Every number below is read from those files by
the script that wrote this page; none is entered by hand.

RAPN-1's lumped network (cavities as compliances, necks as inertances with end corrections) is
checked against the full-wave model of its own geometry: the four cavities, the three coupling
necks and the two mouth necks laid out in three dimensions and written into the acoustic FDTD
grid as rigid walls under a rigid baffle, driven by a point source 10 mm above mouth 1. The solver
is inviscid, so the lumped network is compared without its viscous resistances.

## The reference runs

| | 1.5 mm cells | 1 mm cells |
|---|---|---|
| grid (cells) | 170 x 109 x 92 | 254 x 163 x 137 |
| simulated time (s) | 0.300 | 0.300 |
| computed on | CUDA on NVIDIA GeForce RTX 5070 Laptop GPU, double precision (286 s) | CUDA on NVIDIA GeForce RTX 5070 Laptop GPU, double precision (655 s) |
| created | 2026-11-30T09:37:30Z | 2026-11-30T09:50:01Z |

## Resonances

The cavities' Hann-windowed spectra, their strongest peak within 10 % of each lumped undamped
mode (resolution about 6.7 Hz), against the lumped network of the design and of the
grid's own neck sections and cavity volumes:

| Lumped (Hz) | Lumped, grid geometry (Hz) | FDTD 1.5 mm (Hz) | FDTD 1 mm (Hz) | 1 mm against lumped | 1 mm against lumped of the grid | change 1.5 to 1 mm |
|---|---|---|---|---|---|---|
| 201.9 | 199.8 | 198.2 | 194.9 | -3.5 % | -2.5 % | -1.6 % |
| 258.5 | 257.6 | 251.0 | 250.9 | -2.9 % | -2.6 % | -0.0 % |
| 382.4 | 382.6 | 373.0 | 373.2 | -2.4 % | -2.4 % | +0.0 % |
| 467.3 | 467.0 | 459.2 | 456.2 | -2.4 % | -2.3 % | -0.6 % |

At 1 mm cells the full-wave resonances lie -3.5 % to -2.4 % from the lumped
network's; the change between 1.5 mm and 1 mm cells is at most 1.6 % of the
frequency (the grid's part of the uncertainty). The lumped network of the grid's own neck sections and cavity volumes is closer (-2.6 % to -2.3 %): part of the difference is the staircase, the rest the lumped model's omissions (the cavities' own inertia and higher modes, idealized end corrections).

## The cavities in time

The first 10 ms of the 1 mm run (before a small frequency difference becomes a phase drift):

| Cavity | Correlation | Peak ratio (FDTD / lumped) | Relative RMS difference | ... against the lumped network of the grid |
|---|---|---|---|---|
| h1 (p1) | 0.993 | 1.005 | 0.122 | 0.136 |
| h2 (p2) | 0.963 | 0.782 | 0.268 | 0.263 |
| h3 (p3) | 0.984 | 0.940 | 0.185 | 0.124 |

## The staircase (1 mm)

| Element | Section or volume the grid holds, against the design |
|---|---|
| coupling neck n12 | -0.7 % |
| coupling neck n13 | -4.5 % |
| coupling neck n42 | -0.7 % |
| mouth neck h1 | +3.5 % |
| cavity h1 | +0.0 % |
| cavity h2 | +0.6 % |
| cavity h3 | +0.5 % |
| mouth neck h4 | +1.3 % |
| cavity h4 | +0.0 % |

## Demo R's run

Demo R computes configuration A (and C) on 2 mm cells for 50 ms with 100 frames, for display;
it is coarser than the reference runs (the narrowest neck is four cells across) and is not the
basis of the stated agreement. Without a CUDA device it is read from the recorded run, which the
Studio says.

## Limits

- Inviscid: the viscous and thermal losses are the lumped model's alone.
- Staircased walls; the baffle is as wide as the grid and ends in absorbing layers.
- The layout is one of many a real RAPN-1 could have; the lumped network does not depend on it, the
  full-wave field does slightly (the mouths' mutual radiation, the coupling necks' ends).
- Simulated, not measured: RAPN-1 has not been built.
