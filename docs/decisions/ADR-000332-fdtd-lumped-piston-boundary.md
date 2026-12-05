# ADR-000332: A rigid piston on a suspension in the acoustic FDTD solver

**Status:** ACCEPTED
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261130-008
**Requirements:** RES-FULLWAVE-020 (`docs/requirements/full_wave_acoustics.md`); the full-wave layout of RES-PHC-048..050
**Builds on:** ADR-000209 (full-wave acoustics), ADR-000212 (compute backends: CUDA bit for bit with the CPU), ADR-000259 (the full-wave model of a Helmholtz network), ADR-000307 (Demonstration T: the programmed piston path), ADR-000331 (PAPN-1)

## Context

The acoustic FDTD solver has rigid, pressure-release, impedance and absorbing
walls, and lumped side-branch resonators on one cell (CPU only). A programmed
piston path - a rigid piston on a suspension whose stiffness is set by a
field-programmable material (Demonstration T, PAPN-1) - had no full-wave
counterpart. The lumped network was the only model of it, and Demonstration T
said so: "no full-wave layout of a piston path exists".

The request asks for a reusable solver capability, on the CPU and CUDA backends,
validated before anything uses it: against a closed form, by its energy
balance, CPU against CUDA, and with the change across grids stated as the
uncertainty.

## Decision

1. **The piston is a slab of rigid cells whose two face layers move.** A piston
   (`fdtd::GridPiston`) is a set of rigid cells one cell thick across an axis,
   each with fluid on both sides along it. Every step, the faces on both sides
   of its cells are written with its velocity V. The fluid on each side sees a
   moving wall, and the volume one side loses the other gains. The other faces
   of its cells stay still, as any rigid cell's do.
2. **The suspension is stepped in the field's own leapfrog.** After the
   velocities, using the pressures at t:

       F = A Σ (p_lower − p_upper),
       V' = ((1 − h) V + dt/m (F − k X)) / (1 + h),   h = dt d / (2m).

   The damper acts through the mean of the old and new velocities. After the
   pressures, X is advanced by dt V'. This gives two exact ledgers:
   - The piston's: the work F V̄ dt equals the change of m V²/2 + k X(t) X(t+dt)/2
     plus the damper's d V̄² dt, to rounding.
   - The field's: `energy()` changes by exactly the work through the piston's
     faces with the step's mean pressures.

   The stability limit (the suspension and the cells the piston compresses) is
   checked when the piston is added, and a step beyond it is refused with the
   limit.
3. **CUDA repeats the CPU operation for operation.** One single-thread kernel
   per piston after the velocity kernels, and one after the pressure kernel.
   Each sums the piston's cells in the CPU's order, without fused multiply-add,
   so the two backends give the same numbers. The piston's state lives on the
   device and is read on demand (`fdtdCudaPistonState`).
4. **Audited boxes and pistons do not overlap.** A box's audit counts flux
   through fixed faces only, so a box containing a piston, or a piston inside a
   box, is refused.
5. **The full-wave layout of a Helmholtz network gains pistons and
   volume-given cavities.**
   - A piston coupling is a bore of its radius between the two cavities' side
     walls, its `length` long or 6 mm without one. The piston is a disk of rigid
     cells at the bore's middle.
   - A cavity given only by its volume is a closed cylinder as deep as the open
     cavities' shared depth, of the radius that holds the volume.
   - A programmed piston's stiffness is its material state's, resolved before
     the run as for every other request on a programmed design.
   - The disk's staircased area and the bore's air (counted with the cavity it
     opens into) enter the lumped comparison of the grid's own geometry.
   - Cells too coarse for a cell of air on each side of the disk are refused.

## Validation (`tests/core/test_fdtd_piston.cpp`, `tests/core/test_computing_full_wave.cpp`)

- **Duct transmission.** A piston filling a duct (0.01 kg/m, a 500 Hz
  suspension) transmits as T = 1 / (1 + Z_m/(2Hρc)) from 250 Hz to 1 kHz. The
  largest difference is 0.0075 at 2 mm cells, once the slab's own thickness is
  removed as the phase e^{jω dx/c}.
- **Piston between two closed cavities.** It rings at 268.08 Hz against the
  lumped 268.67 Hz (−0.22 %).
- **Ledgers.** The piston's and the field's close to 1e-14 of the field's
  energy, with and without damping. A point source keeps adding what is left of
  its waveform's integral; an audited box around it gives that work.
- **CPU against CUDA.** The probes and the piston's velocity are identical
  (RTX 5070 Laptop GPU, double precision).
- **Grid resolution.** The transmission error is 0.0150, 0.0075 and 0.0037 at
  4, 2 and 1 mm cells: first order, since the force reads the pressure half a
  cell from the faces. The 2-to-1 mm change (0.0038) bounds the 1 mm error and
  is the stated uncertainty.
- **Demonstration T's programmed piston path, full-wave.** Resonator, piston on
  PZT-5A strips, and a 0.1 L cavity, in both material states (open 295.7 Hz,
  short 277.7 Hz). Against the lumped network over the first 10 ms, the cavity
  pressure agrees to a relative RMS of 0.007 with the grid's own disk and
  volumes, and 0.04 with the design's. The disk of 78 cells holds the piston's
  area to −0.7 %.
- **PAPN-1, full-wave, in two material states** (`docs/computing/PAPN_1_FULL_WAVE.md`;
  display runs at 2 mm, 0.2 s, 24 s each on the GPU). A 296 Hz tone at mouth 1
  gives these results:
  - The combining cavity c2 follows the lumped network to a relative RMS of 0.022
    (open) and 0.020 (short).
  - c2's peak pressure falls by 3.64 times from open to short, against 3.63 in the
    lumped network.
  - Piston 1's peak displacement falls from 0.507 to 0.139 µm.
  - Each piston's ledger closes to 2e-12 of its work.
  - Cavity c3, behind a neck four cells across, is not resolved well enough at
    2 mm to state an agreement: the design's and the grid's lumped networks differ
    by 79 % there.

## Consequences

- PAPN-1's own geometry can be computed full-wave in each material state.
  Demonstration T shows it, with recorded runs for machines without CUDA.
- First-order accuracy at the piston: the cells across the piston's
  displacement are not resolved. The piston is a moving wall in a fixed grid,
  valid while its displacement is far below a cell (nanometres to micrometres
  here, against millimetre cells).
- The coupling to the material stays sequential: the material state sets the
  stiffness before the run, and the field does not act back on it.

## Alternatives considered

- **A one-cell lumped side branch, like `GridResonator`.** Rejected: it couples
  a volume flow into one cell, not a moving face between two regions, so it
  cannot carry the pressure difference across a piston that separates them.
- **An impedance boundary.** Rejected: a frequency-domain impedance needs a
  recursive convolution in the time domain, and it is one-sided.
- **Moving the mesh with the piston.** Rejected: the displacement is a tiny
  fraction of a cell, and a moving grid would break the CUDA backend's bit
  identity and the energy audit.
