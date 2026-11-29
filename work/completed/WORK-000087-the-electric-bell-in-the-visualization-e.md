# WORK-000087: The Electric Bell in the visualization engine

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vii-scientific-visualizat-req-chat-20261128-068.md
**Requirements:** RES-BELL-029, RES-BELL-030
**Evidence:** VER-000084
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T161407-2815226

## Scope

Prompt 30 (the Electric Bell), step 12 of 17: Part VII, scientific
visualization - the bell's simulation data in the Milestone 28
visualization engine, driven by the solvers.

## Implementation

- **`src/core/coupling/ElectricBellVisualization.{h,cpp}`** (new), on the
  visualization data model (`src/core/visualization`) and
  `coupling/VisualizationAdapters`:
  - `bellScene`: every quantity of Part VII as a dataset of the data model,
    grouped by domain - acoustic (the source's pressure on a grid as
    phasors, at instants from switch-on, the intensity vectors), mechanical
    (the undeformed mesh with layers and electrode outline, displacement,
    strain, stress, strain energy density, the modal model's shapes),
    piezoelectric (potential, electric field, electric displacement,
    polarization, the electrode's charge density), electrical (voltage,
    current, instantaneous and average power, stored energy in time; the
    load response), energy (the ledger's terms and residual in time);
  - every dataset states its quantity, unit, frame, time, sampling,
    interpolation, precision, provenance and assumptions; the resonator's
    datasets are carried from its body frame into the world by its rigid
    transform; harmonic datasets share one frequency, records one time
    axis; the scene states the fidelity of each part;
  - `bellSceneGrid`: a grid around the source and the resonator;
  - `handBellScene`: the struck hand bell's scene - its mesh, ringing,
    partials (each at the amplitude the strike gave it, in metres), sound
    around it (its two-resolution uncertainty when computed), the
    resonator's mouth and cavity pressure, the listener's, and the chain's
    records (the input work at the resonator's mouth and its re-radiation
    when the resonator is there).
- **`src/core/coupling/HandBell.{h,cpp}`** (for the demonstration, which
  draws the tuned chain before the ringing is computed): `tunedToPartial`
  (the cantilever's retuning loop, now used by `ringHandBell`) and
  `handBellPrime` (the first mode with two nodal diameters and no nodal
  circle above a frequency).

## Tests

- `tests/core/test_bell_visualization.cpp` (new), three cases (the third:
  the struck bell's scene against its ringing, its field and its chain);
  `tests/core/test_hand_bell.cpp`: the tuning and the prime as functions
  agree with the ringing's own; every domain
  is present and every dataset validates; the acoustic, mechanical,
  piezoelectric and electrical values are the solvers' own (the field, the
  rotated displacement, the potential, the transient's voltage), the records
  close the energy balance, the load response is the harmonic chain's; the
  domains can be taken alone, a scene without the finite-element resonator
  says so, a turned and moved system's geometry lands on its face, and a
  design the finite elements cannot represent is refused.
- The t2 run is linked below.

## Regression impact and documentation

- New files, and two functions added to `coupling/HandBell` (its tuning
  loop moved into one of them, unchanged).
- `docs/physics/ELECTRIC_BELL.md` ("Visualization data"),
  `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- The datasets reach the visualization data model; how each is drawn
  (volume, isosurface, glyphs, deformed geometry, plots) is the engine's
  renderers' work, and the scene names the displays each dataset suits.
- The fields with the structure come from the spatially resolved model,
  the records in time from the reduced-order chain: two fidelities, stated.
- The air is not solved: the pressure shown is the prescribed source's with
  its baffle image.

## Traceability

REQ-CHAT-20261128-068 -> RES-BELL-029, RES-BELL-030 -> WORK-000087 -> evidence (pending)

## Transitions

- 2026-11-29T21:06:41.053603+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T21:28:59.884599+00:00 active -> completed by agent-dev-20261128212938-380e63
