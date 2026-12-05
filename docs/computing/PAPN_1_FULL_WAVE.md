# PAPN-1 in the full-wave solver

**Status:** current (REQ-CHAT-20261130-008, RES-PHC-048..050, RES-FULLWAVE-020, ADR-000332). Code:
`src/core/coupling/ComputingFullWave.h`, the piston boundary in `src/core/fdtd/FdtdGrid.h`.
Recorded runs: `examples/computing/data/papn-1-full-wave-open.json` and `-short.json`, written by
`tools/computing/record_full_wave.py` from Demonstration T's requests. Every number below is read
from those two files.

PAPN-1 (`PAPN_1.md`) is computed by its study on the lumped network. Here its own geometry is
computed in the acoustic FDTD solver, in two material states:
- the two open resonators, the three closed cavities and the two necks are rigid walls under a rigid
  baffle;
- each piston is a disk of rigid cells in a bore between r_i and c2, on a mass-spring-damper
  suspension (ADR-000332). Its stiffness is the strips' in the configuration's material state,
  computed before the run.

A tone burst at the open state's band (296 Hz, 30 cycles) from a point source 11 mm above mouth 1
drives the network. The solver is inviscid, so the lumped network is compared without its viscous
resistances.

## The runs

| | open | short |
|---|---|---|
| strips | every strip open-circuited | every strip short-circuited |
| suspension stiffness (N/m), natural frequency | 345 191, 295.70 Hz | 304 549, 277.75 Hz |
| grid | 94 x 106 x 44 cells of 2 mm, 62 573 steps of 3.20 µs (0.2 s) | the same |
| computed on | CUDA on NVIDIA GeForce RTX 5070 Laptop GPU, double precision (24.0 s) | the same (24.2 s) |
| created | 2026-12-05T08:19:52Z | 2026-12-05T08:20:26Z |

Each piston's disk is 78 cells: an area 0.69 % below the design's 10 mm radius. The lumped network
of the grid's own geometry uses that area, with the bores' air counted in the cavities they open into.

## The combining cavity c2 and the pistons

| | open | short | open / short |
|---|---|---|---|
| c2's peak pressure, full wave (Pa) | 0.258 | 0.071 | 3.64 (11.2 dB) |
| c2's peak pressure, lumped network (Pa) | 0.252 | 0.070 | 3.63 |
| c2: relative RMS difference over the run (design; grid's geometry) | 0.022; 0.012 | 0.020; 0.010 | |
| piston 1's peak displacement (µm) | 0.507 | 0.139 | 3.65 |
| piston 2's peak displacement (µm) | 0.045 | 0.013 | |
| piston 1: the pressure's work on it (J) | 5.23e-8 | 5.89e-10 | |
| piston 1's ledger residual (J) | 4.5e-20 | 9.8e-22 | |

With the strips open, piston 1's band holds the tone. The piston rings with it, and the combining
cavity fills to 3.6 times the pressure it reaches with the strips shorted. The full wave and the
lumped network agree on that ratio to 0.3 %. Over the whole run, c2's pressure differs from the
lumped network's by a relative RMS of 2 % (1 % against the grid's own geometry).

Piston 2 moves about a tenth as much as piston 1. The source is above mouth 1: mouth 2 receives
about a ninth of mouth 1's blocked pressure (its mean inverse distance from the source and its image
is 8.46 /m against 73.3 /m).

Each piston's ledger closes to rounding: the pressure's work on it equals its kinetic and spring
energy plus what its damper took, to 2e-12 of the work or better.

## The other cavities

Relative RMS difference over the run, and peak ratio (full wave / lumped), against the lumped network
of the design and of the grid's own geometry. Both states give the same numbers to the precision shown:
c1 and c3 hardly depend on the pistons.

| Cavity | Design: relative RMS, peak ratio | Grid's geometry: relative RMS, peak ratio |
|---|---|---|
| c1 (through neck n1) | 0.047, 0.96 | 0.078, 0.93 |
| c3 (through mouth 2 and neck n3) | 0.239, 1.19 | 0.312, 0.67 |

c3 is not a stated agreement. Its two lumped references differ by 79 %: 3.22 Pa from the design and
5.75 Pa from the grid's own neck section. Neck n3 is four cells across at 2 mm, so the grid holds its
section 11.4 % too large. The full wave gives 3.84 Pa, between the two. A finer grid would be needed
before c3's agreement could be stated. These runs are for display, and RAPN-1's 1 mm and 1.5 mm runs
remain the reference runs of the full-wave network model (`RAPN_1_FULL_WAVE.md`).

## The staircase (2 mm)

| Element | Section, area or volume the grid holds, against the design |
|---|---|
| piston p1, p2 (disk area) | -0.7 % |
| coupling neck n1 | -4.5 % |
| coupling neck n3 | +11.4 % |
| mouth neck r1, r2 | -0.1 %, -1.0 % |
| cavity r1, r2 (each with its piston bore's air) | -4.1 %, -4.7 % |
| cavity c2 (with both bores' air) | -5.3 % |
| cavity c1, c3 | -6.4 %, -6.5 % |

## In Demonstration T

Demonstration T opens PAPN-1 after its two-cavity network (`DEMO_T.md`). For each state it:
- plays the field on the plane through the necks and pistons, seen from above;
- shows piston 1's displacement (the view `piston-p1`);
- shows c2's pressure from the full wave and the lumped network (the view `cavity-c2`), with the
  frame in the viewport marked.

The runs are computed when the machine has a CUDA device. Otherwise the Studio reads these recorded
runs and says so. A recorded run of another revision of the design is refused: after the example
changes, record again (`tools/computing/record_full_wave.py --sequence
demos/sequences/demo-t-programmable-physical-computer.json`).

## Limits

- Inviscid: the viscous and thermal losses are the lumped model's alone; the pistons' damping
  (0.5 N s/m, illustrative) is the only loss in the grid besides radiation.
- Staircased walls at 2 mm; the narrow necks are four cells across.
- The piston is a moving wall in a fixed grid, first-order accurate at its faces and valid while
  its displacement (here under a micrometre) is far below a cell.
- The material coupling is sequential: the strips' stiffness is computed before the run, and the
  field does not act back on the material.
- The layout is one of many a real PAPN-1 could have. The cavities given by their volume are
  cylinders as deep as the open resonators.
- Simulated, not measured: PAPN-1 has not been built.
